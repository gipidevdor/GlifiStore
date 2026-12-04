// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/snapshot_file.hpp"

#include "glifistore/core/codec.hpp"
#include "vfs/fault_hook.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::storage::SnapshotFile;
namespace fault = glifistore::vfs::detail::testing;

constexpr std::size_t kMaximumInputBytes = 4096;
constexpr std::size_t kPageBytes = 16 * 1024;
constexpr std::size_t kMaximumPairBytes = 256 * 1024;
constexpr std::size_t kRootChecksumOffset = 44;
constexpr std::size_t kWalHeaderBytes = 128;
constexpr std::uint64_t kWalFrameBytes = 16400;
constexpr std::size_t kWalFooterBytes = 32;
constexpr std::uint64_t kFixtureIdentityLow = 0x736565642d736667ULL;
constexpr std::uint64_t kFixtureIdentityHigh = 0x66757a7a2d763230ULL;

/// Throws with the failed invariant so the fuzzer can retain the input.
void require(bool condition, const char* message) {
    if (!condition) {
        throw std::logic_error(message);
    }
}

/// Unwraps a required successful fixture operation before fuzzing continues.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Fails immediately if an operation expected to succeed returns a diagnostic.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

class Scratch {
  public:
    /// Creates bounded private scratch storage for the reusable main and WAL fixtures.
    Scratch() {
        const char* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const char* home = std::getenv("HOME");
        const char* local = std::getenv("LOCALAPPDATA");
        require(configured || home || local, "configure snapshot fuzz scratch directory");
        const auto root = configured ? std::filesystem::path(configured)
                          : home     ? std::filesystem::path(home) / ".cache/glifistore-tests"
                                     : std::filesystem::path(local) / "GlifiStore/tests";
        std::error_code status;
        std::filesystem::create_directories(root, status);
        require(!status, "create snapshot fuzz scratch parent");
        const auto token = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        for (unsigned attempt = 0; attempt != 32; ++attempt) {
            auto candidate = root / ("snapshot-fuzz-" + token + "-" + std::to_string(attempt));
            const auto created = std::filesystem::create_directory(candidate, status);
            require(!status, "create snapshot fuzz scratch child");
            if (created) {
                directory_ = std::move(candidate);
                return;
            }
        }
        throw std::runtime_error("snapshot fuzz scratch names exhausted");
    }

    /// Removes the private harness directory at the end of its lifetime.
    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(directory_, ignored);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    /// Borrows the directory owned by the harness for fixture paths.
    [[nodiscard]] const std::filesystem::path& directory() const noexcept {
        return directory_;
    }

  private:
    std::filesystem::path directory_;
};

/// Checks and returns the physical extent of a harness input file.
[[nodiscard]] std::uintmax_t file_bytes(const std::filesystem::path& path) {
    std::error_code status;
    const auto bytes = std::filesystem::file_size(path, status);
    require(!status, "inspect snapshot fuzz image size");
    return bytes;
}

/// Reads a complete bounded image for exact comparison after open.
[[nodiscard]] std::vector<std::byte> read_image(const std::filesystem::path& path) {
    const auto bytes = file_bytes(path);
    require(bytes <= kMaximumPairBytes, "snapshot fuzz seed image exceeds its bound");
    std::vector<std::byte> image(static_cast<std::size_t>(bytes));
    std::ifstream stream(path, std::ios::binary);
    require(stream.is_open(), "open snapshot fuzz seed image");
    if (!image.empty()) {
        stream.read(reinterpret_cast<char*>(image.data()), static_cast<std::streamsize>(image.size()));
        require(static_cast<bool>(stream), "read complete snapshot fuzz seed image");
    }
    return image;
}

/// Writes a raw fixture image at its exact checked extent.
void write_image(const std::filesystem::path& path, std::span<const std::byte> bytes) {
    require(bytes.size() <= kMaximumPairBytes, "snapshot fuzz output image exceeds its bound");
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    require(stream.is_open(), "open snapshot fuzz output image");
    if (!bytes.empty()) {
        stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    stream.close();
    require(static_cast<bool>(stream), "write complete snapshot fuzz output image");
}

struct Pair {
    std::vector<std::byte> main;
    std::vector<std::byte> wal;
};

struct SeedObserver {
    const std::filesystem::path& main_path;
    const std::filesystem::path& wal_path;
    bool wal_synchronized = false;
    bool hit = false;

    /// Records the WAL sync and interrupts the commit before the first main-file write.
    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& self = *static_cast<SeedObserver*>(context);
        if (event.path == self.wal_path && event.operation == fault::Operation::sync &&
            event.boundary == fault::Boundary::after) {
            self.wal_synchronized = true;
        }
        if (event.path == self.main_path && event.operation == fault::Operation::write &&
            event.boundary == fault::Boundary::before) {
            self.hit = true;
            return {fault::Effect::fail_io, 0};
        }
        return {};
    }
};

/// Reads one mutation control byte or contributes zero past the input.
[[nodiscard]] std::uint8_t byte_at(std::span<const std::uint8_t> input, std::size_t index) noexcept {
    return index < input.size() ? input[index] : std::uint8_t{0};
}

/// Builds a little-endian extent selector from two optional input bytes.
[[nodiscard]] std::size_t length_at(std::span<const std::uint8_t> input, std::size_t index) noexcept {
    return static_cast<std::size_t>(byte_at(input, index)) |
           (static_cast<std::size_t>(byte_at(input, index + 1)) << 8);
}

/// Recomputes each complete root checksum after a fuzzed byte edit.
void repair_roots(std::span<std::byte> main) {
    for (std::size_t offset = 0; offset != 2 * kPageBytes; offset += kPageBytes) {
        if (offset > main.size() || kPageBytes > main.size() - offset) {
            continue;
        }
        auto root = main.subspan(offset, kPageBytes);
        const auto checksum = take(glifistore::core::crc32c_zeroed(root, kRootChecksumOffset, 4));
        success(glifistore::core::write_le<std::uint32_t>(root, kRootChecksumOffset, checksum));
    }
}

/// Normalizes the fixture identity in both roots and the WAL, then reseals their checksums.
void canonicalize_seed(Pair& pair) {
    require(pair.main.size() >= 2 * kPageBytes, "snapshot fuzz seed lacks complete roots");
    auto main = std::span(pair.main);
    for (std::size_t offset = 0; offset != 2 * kPageBytes; offset += kPageBytes) {
        auto root = main.subspan(offset, kPageBytes);
        success(glifistore::core::write_le<std::uint64_t>(root, 48, kFixtureIdentityLow));
        success(glifistore::core::write_le<std::uint64_t>(root, 56, kFixtureIdentityHigh));
    }
    repair_roots(main);
    if (pair.wal.empty()) {
        return;
    }
    require(pair.wal.size() >= kWalHeaderBytes + kWalFooterBytes,
            "snapshot fuzz seed lacks complete WAL metadata");
    auto wal = std::span(pair.wal);
    auto header = wal.first(kWalHeaderBytes);
    const auto frames = take(glifistore::core::read_le<std::uint64_t>(header, 56));
    const auto frame_bytes = take(glifistore::core::checked_multiply(frames, kWalFrameBytes));
    const auto footer_offset =
        take(glifistore::core::checked_add<std::uint64_t>(kWalHeaderBytes, frame_bytes));
    const auto complete_bytes =
        take(glifistore::core::checked_add<std::uint64_t>(footer_offset, kWalFooterBytes));
    require(complete_bytes == wal.size(), "snapshot fuzz seed WAL frame extent disagrees");
    success(glifistore::core::write_le<std::uint64_t>(header, 64, kFixtureIdentityLow));
    success(glifistore::core::write_le<std::uint64_t>(header, 72, kFixtureIdentityHigh));
    const auto header_checksum = take(glifistore::core::crc32c_zeroed(header, 80, 4));
    success(glifistore::core::write_le<std::uint32_t>(header, 80, header_checksum));
    auto footer = wal.subspan(static_cast<std::size_t>(footer_offset), kWalFooterBytes);
    success(glifistore::core::write_le<std::uint32_t>(footer, 24, header_checksum));
    const auto footer_checksum = take(glifistore::core::crc32c_zeroed(footer, 28, 4));
    success(glifistore::core::write_le<std::uint32_t>(footer, 28, footer_checksum));
}

class Harness {
  public:
    /// Seeds representative main and WAL states and verifies their expected generations.
    Harness() : main_path_(scratch_.directory() / "input.gsdb"), wal_path_(main_path_) {
        wal_path_ += ".wal";
        std::vector<std::byte> old(kPageBytes);
        for (std::size_t index = 0; index != old.size(); ++index) {
            old[index] = static_cast<std::byte>((index * 17 + 3) % 251);
        }
        auto file = take(SnapshotFile::open(main_path_));
        success(file->commit(old, 1));
        const auto first = take(file->read());
        require(first.generation == 1 && first.payload == old, "snapshot fuzz healthy seed disagrees");
        file.reset();
        healthy_ = capture();
        require(healthy_.wal.empty(), "snapshot fuzz healthy seed has a WAL");

        auto next = old;
        next[7] ^= std::byte{0x55};
        next[kPageBytes / 2] ^= std::byte{0xa3};
        next.back() ^= std::byte{0x19};
        file = take(SnapshotFile::open(main_path_));
        SeedObserver context{main_path_, wal_path_};
        fault::Observer observer{&context, SeedObserver::observe};
        glifistore::Result<void> committed;
        {
            const fault::ObserverScope scope(observer);
            committed = file->commit(next, 2);
        }
        require(!committed && committed.error().code == ErrorCode::indeterminate && context.hit &&
                    context.wal_synchronized,
                "snapshot fuzz committed seed did not reach the intended boundary");
        file.reset();
        successor_ = capture();
        require(successor_.main == healthy_.main && !successor_.wal.empty(),
                "snapshot fuzz committed seed changed main or omitted its WAL");

        canonicalize_seed(healthy_);
        canonicalize_seed(successor_);
        verify_seed(healthy_, 1, old);
        verify_seed(successor_, 2, next);
    }

    /// Mutates a bounded file pair and checks that any accepted recovery stays exact on reopen.
    void inspect(std::span<const std::uint8_t> input) {
        require(fault::current_observer == nullptr, "snapshot fuzz observer escaped seed setup");
        const auto control = byte_at(input, 0);
        const auto body = input.subspan(std::min<std::size_t>(5, input.size()));
        Pair pair;
        if ((control & 3U) == 2U) {
            const auto split = length_at(input, 1) % (body.size() + 1);
            const auto bytes = std::as_bytes(body);
            pair.main.assign(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(split));
            pair.wal.assign(bytes.begin() + static_cast<std::ptrdiff_t>(split), bytes.end());
        } else {
            pair = (control & 3U) == 0U ? healthy_ : successor_;
            for (std::size_t index = 0; index + 3 < body.size(); index += 4) {
                auto& image = (body[index] & 1U) == 0U ? pair.main : pair.wal;
                const auto offset = length_at(body, index + 1);
                if (offset < image.size()) {
                    image[offset] = static_cast<std::byte>(body[index + 3]);
                }
            }
        }
        if ((control & 4U) != 0) {
            pair.main.resize(length_at(input, 1) % (pair.main.size() + 1));
        }
        if ((control & 8U) != 0) {
            pair.wal.resize(length_at(input, 3) % (pair.wal.size() + 1));
        }
        if ((control & 16U) != 0) {
            repair_roots(pair.main);
        }
        require(pair.main.size() <= kMaximumPairBytes &&
                    pair.wal.size() <= kMaximumPairBytes - pair.main.size(),
                "snapshot fuzz mutated pair exceeds its bound");
        write_image(main_path_, pair.main);
        write_image(wal_path_, pair.wal);

        auto opened = SnapshotFile::open(main_path_);
        check_extent();
        if (!opened) {
            return;
        }
        auto first_owner = std::move(*opened);
        const auto first = take(first_owner->read());
        first_owner.reset();
        auto second_owner = take(SnapshotFile::open(main_path_));
        const auto second = take(second_owner->read());
        require(first.generation == second.generation && first.payload == second.payload,
                "snapshot fuzz accepted recovery is not byte-for-byte stable");
        second_owner.reset();
        check_extent();
        require(file_bytes(wal_path_) == 0, "snapshot fuzz accepted recovery did not retire its WAL");
        require(fault::current_observer == nullptr, "snapshot fuzz input attached an observer");
    }

  private:
    /// Opens one seed and checks the exact generation and snapshot payload.
    void verify_seed(const Pair& pair, std::uint64_t generation, std::span<const std::byte> payload) const {
        write_image(main_path_, pair.main);
        write_image(wal_path_, pair.wal);
        auto file = take(SnapshotFile::open(main_path_));
        const auto recovered = take(file->read());
        require(recovered.generation == generation && std::ranges::equal(recovered.payload, payload),
                "snapshot fuzz canonical seed cannot be recovered completely");
        file.reset();
        check_extent();
        require(file_bytes(wal_path_) == 0, "snapshot fuzz seed recovery did not retire WAL");
    }

    /// Captures the current main and WAL images as one owning pair.
    [[nodiscard]] Pair capture() const {
        check_extent();
        return {read_image(main_path_), read_image(wal_path_)};
    }

    /// Checks that native operations left both fixture extents within the harness caps.
    void check_extent() const {
        const auto main = file_bytes(main_path_);
        const auto wal = file_bytes(wal_path_);
        require(main <= kMaximumPairBytes && wal <= kMaximumPairBytes - main,
                "snapshot fuzz scratch pair exceeds 256 KiB");
    }

    Scratch scratch_;
    std::filesystem::path main_path_;
    std::filesystem::path wal_path_;
    Pair healthy_;
    Pair successor_;
};

} // namespace

// The fault-enabled variant is linked alone. Observation is used only to create
// the valid committed-WAL seed; arbitrary input never installs an observer.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    if (size > kMaximumInputBytes) {
        return 0;
    }
    static Harness harness;
    harness.inspect(std::span(data, size));
    return 0;
}
