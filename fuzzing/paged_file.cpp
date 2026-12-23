// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_catalog_writer.hpp"
#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "scratch_directory.hpp"
#include "storage/paged/file.hpp"
#include "vfs/fault_hook.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
namespace paged = glifistore::storage::paged;
namespace fault = glifistore::vfs::detail::testing;

constexpr std::size_t kMaximumInputBytes = 4096;
constexpr std::size_t kMaximumPairBytes = 384 * 1024;
constexpr std::size_t kAnchorChecksumOffset = 64;
constexpr std::size_t kPageChecksumOffset = 44;
constexpr paged::Identity kFixtureIdentity{0x736565642d736667ULL, 0x66757a7a2d763330ULL};
constexpr paged::Limits kLimits{.main_bytes = kMaximumPairBytes, .wal_bytes = kMaximumPairBytes};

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

/// Checks and returns the physical extent of a harness input file.
[[nodiscard]] std::uintmax_t file_bytes(const std::filesystem::path& path) {
    std::error_code status;
    const auto bytes = std::filesystem::file_size(path, status);
    require(!status, "inspect paged fuzz image size");
    return bytes;
}

/// Reads a complete bounded image for exact comparison after open.
[[nodiscard]] std::vector<std::byte> read_image(const std::filesystem::path& path) {
    const auto bytes = file_bytes(path);
    require(bytes <= kMaximumPairBytes, "paged fuzz seed image exceeds its bound");
    std::vector<std::byte> image(static_cast<std::size_t>(bytes));
    std::ifstream stream(path, std::ios::binary);
    require(stream.is_open(), "open paged fuzz seed image");
    if (!image.empty()) {
        stream.read(reinterpret_cast<char*>(image.data()), static_cast<std::streamsize>(image.size()));
        require(static_cast<bool>(stream), "read complete paged fuzz seed image");
    }
    return image;
}

/// Writes a raw fixture image at its exact checked extent.
void write_image(const std::filesystem::path& path, std::span<const std::byte> bytes) {
    require(bytes.size() <= kMaximumPairBytes, "paged fuzz output image exceeds its bound");
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    require(stream.is_open(), "open paged fuzz output image");
    if (!bytes.empty()) {
        stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    stream.close();
    require(static_cast<bool>(stream), "write complete paged fuzz output image");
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

/// Builds a little-endian extent selector from three optional input bytes.
[[nodiscard]] std::size_t length_at(std::span<const std::uint8_t> input, std::size_t index) noexcept {
    return static_cast<std::size_t>(byte_at(input, index)) |
           (static_cast<std::size_t>(byte_at(input, index + 1)) << 8) |
           (static_cast<std::size_t>(byte_at(input, index + 2)) << 16);
}

/// Reseal bounded complete pages so deeper role validators can see mutations.
void repair_pages(std::span<std::byte> main) {
    for (std::size_t offset = 0; paged::kPageBytes <= main.size() - offset; offset += paged::kPageBytes) {
        auto page = main.subspan(offset, paged::kPageBytes);
        const auto field = offset < paged::kDataOffset ? kAnchorChecksumOffset : kPageChecksumOffset;
        const auto crc = take(glifistore::core::crc32c_zeroed(page, field, sizeof(std::uint32_t)));
        success(glifistore::core::write_le<std::uint32_t>(page, field, crc));
    }
}

/// Seed the production typed catalog writer without depending on public SQL syntax.
glifistore::detail::CatalogState fixture(std::string_view name, std::int64_t key) {
    using namespace glifistore;
    detail::CatalogState catalog;
    auto& table = catalog.tables[std::string(name)];
    table.storage = StorageMode::row;
    table.columns = {{"id", SqlType::bigint, true, false}, {"label", SqlType::text, false, true}};
    table.delta.push_back(Row{{key, std::string(name)}});
    return catalog;
}

/// A two-member signed tuple with reversed encounter order and an independent TEXT payload.
glifistore::detail::CatalogState pair_fixture() {
    using namespace glifistore;
    detail::CatalogState catalog;
    catalog.generation = 1;
    auto& table = catalog.tables["pair"];
    table.storage = StorageMode::row;
    table.columns = {{"a", SqlType::bigint, false, false},
                     {"b", SqlType::bigint, false, false},
                     {"label", SqlType::text, false, false}};
    table.primary_key_columns = {1, 0};
    table.delta.push_back(Row{{std::int64_t{-4}, std::int64_t{7}, std::string{"first"}}});
    table.delta.push_back(Row{{std::int64_t{5}, std::int64_t{-3}, std::string{"second"}}});
    success(table.row_ids.finish_recovery(0));
    success(table.row_ids.append(2));
    table.revision = 1;
    return catalog;
}

class Harness {
  public:
    /// Seeds representative main and WAL states and verifies their expected generations.
    Harness() : main_path_(scratch_.path() / "input.gsdb"), wal_path_(main_path_) {
        using namespace glifistore::detail;
        wal_path_ += ".wal";
        auto file = take(paged::File::create(main_path_, kFixtureIdentity, kLimits));
        const auto initial = take(plan_catalog_additions(*file, fixture("base", 10)));
        success(publish_paged_catalog(*file, initial));
        healthy_ = capture();
        require(healthy_.wal.empty(), "paged fuzz healthy seed has a WAL");

        // Creation retains the staged inode handle. Reopen binds native observations to the installed path.
        file.reset();
        file = take(paged::File::open(main_path_, kLimits));
        const auto next = take(plan_catalog_additions(*file, fixture("successor", 20)));
        SeedObserver context{main_path_, wal_path_};
        fault::Observer observer{&context, SeedObserver::observe};
        glifistore::Result<void> committed;
        {
            const fault::ObserverScope scope(observer);
            committed = publish_paged_catalog(*file, next);
        }
        require(!committed && committed.error().code == ErrorCode::indeterminate && context.hit &&
                    context.wal_synchronized,
                "paged fuzz committed seed did not reach the intended boundary");
        file.reset();
        successor_ = capture();
        require(successor_.main == healthy_.main && !successor_.wal.empty(),
                "paged fuzz committed seed changed main or omitted its WAL");

        verify_seed(healthy_, 1);
        verify_seed(successor_, 2);
        seed_deferred_pairs();
    }

    /// Mutates a bounded file pair and checks that any accepted recovery stays exact on reopen.
    void inspect(std::span<const std::uint8_t> input) {
        require(fault::current_observer == nullptr, "paged fuzz observer escaped seed setup");
        const auto control = byte_at(input, 0);
        const auto body = input.subspan(std::min<std::size_t>(7, input.size()));
        Pair pair;
        if ((control & 3U) == 2U) {
            const auto split = length_at(input, 1) % (body.size() + 1);
            const auto bytes = std::as_bytes(body);
            pair.main.assign(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(split));
            pair.wal.assign(bytes.begin() + static_cast<std::ptrdiff_t>(split), bytes.end());
        } else {
            if ((control & 32U) == 0U) {
                pair = (control & 3U) == 0U ? healthy_ : successor_;
            } else {
                const auto kind = control & 3U;
                pair = kind == 0U ? deferred_first_ : kind == 1U ? deferred_second_ : installed_pair_;
            }
            for (std::size_t index = 0; index + 4 < body.size(); index += 5) {
                auto& image = (body[index] & 1U) == 0U ? pair.main : pair.wal;
                const auto offset = length_at(body, index + 1);
                if (offset < image.size()) {
                    image[offset] = static_cast<std::byte>(body[index + 4]);
                }
            }
        }
        if ((control & 4U) != 0) {
            pair.main.resize(length_at(input, 1) % (pair.main.size() + 1));
        }
        if ((control & 8U) != 0) {
            pair.wal.resize(length_at(input, 4) % (pair.wal.size() + 1));
        }
        if ((control & 16U) != 0) {
            repair_pages(pair.main);
        }
        require(pair.main.size() <= kMaximumPairBytes &&
                    pair.wal.size() <= kMaximumPairBytes - pair.main.size(),
                "paged fuzz mutated pair exceeds its bound");
        write_image(main_path_, pair.main);
        write_image(wal_path_, pair.wal);

        auto opened = paged::File::open(main_path_, kLimits);
        check_extent();
        if (!opened) {
            require(read_image(main_path_) == pair.main && read_image(wal_path_) == pair.wal,
                    "rejected V3 recovery did not preserve the file pair");
            return;
        }
        auto first_owner = std::move(*opened);
        const auto anchor = take(first_owner->anchor());
        const auto first = glifistore::detail::recover_paged_catalog(*first_owner);
        const auto admitted = read_image(main_path_);
        first_owner.reset();
        auto second_owner = take(paged::File::open(main_path_, kLimits));
        const auto second = glifistore::detail::recover_paged_catalog(*second_owner);
        require(anchor == take(second_owner->anchor()) && admitted == read_image(main_path_) &&
                    first.has_value() == second.has_value(),
                "paged fuzz accepted recovery is not stable");
        if (!first) {
            require(first.error().code == second.error().code &&
                        first.error().message == second.error().message &&
                        first.error().offset == second.error().offset,
                    "the same typed pages returned different checked failures");
        }
        second_owner.reset();
        check_extent();
        require(file_bytes(wal_path_) == 0, "paged fuzz accepted recovery did not retire its WAL");
        require(fault::current_observer == nullptr, "paged fuzz input attached an observer");
    }

  private:
    /// Reopen a known pair generation under the ordinary file owner and check the exact cells.
    void verify_pair_seed(const Pair& pair, std::uint64_t generation) const {
        using namespace glifistore;
        write_image(main_path_, pair.main);
        write_image(wal_path_, pair.wal);
        auto file = take(paged::File::open(main_path_, kLimits));
        const auto recovered = take(detail::recover_paged_catalog(*file));
        const auto& table = recovered.tables.at("pair");
        const std::array<Value, 3> first{std::int64_t{-4}, std::int64_t{7}, std::string{"first"}};
        const std::array<Value, 3> second{std::int64_t{5}, std::int64_t{-3}, std::string{"second"}};
        require(recovered.generation == generation && recovered.tables.size() == 1 &&
                    table.primary_key_columns == std::vector<std::size_t>{1, 0} && table.delta.size() == 2 &&
                    std::ranges::equal(table.delta[0], first) && std::ranges::equal(table.delta[1], second),
                "paged fuzz deferred tuple seed differs from the exact row oracle");
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 1 && !metadata.tables.front().table.primary_index.is_null(),
                "paged fuzz deferred tuple seed is missing its physical index");
        file.reset();
        check_extent();
        require(file_bytes(wal_path_) == 0, "paged fuzz deferred tuple seed did not retire WAL");
    }

    /// Alternate seed: actual pair-index pages followed by a fresh root-only deferred record.
    void seed_deferred_pairs() {
        using namespace glifistore::detail;
        const glifistore::test::ScratchDirectory seed_scratch;
        const auto path = seed_scratch.path() / "tuple.gsdb";
        auto wal = path;
        wal += ".wal";
        auto limits = kLimits;
        limits.enable_deferred_checkpoint = true;
        auto file = take(paged::File::create(path, kFixtureIdentity, limits));
        auto catalog = pair_fixture();
        const auto first = take(plan_catalog_publication(*file, catalog, {"pair"}));
        success(publish_paged_catalog(*file, first));
        const auto capture_pair = [&] {
            Pair pair{read_image(path), read_image(wal)};
            require(pair.main.size() <= kMaximumPairBytes &&
                        pair.wal.size() <= kMaximumPairBytes - pair.main.size(),
                    "paged fuzz deferred pair exceeds 384 KiB");
            return pair;
        };
        deferred_first_ = capture_pair();
        require(deferred_first_.wal.size() >= paged::kWalHeaderBytes,
                "paged fuzz deferred tuple WAL header missing");
        const auto first_header =
            take(paged::decode_wal_header(std::span{deferred_first_.wal}.first(paged::kWalHeaderBytes)));
        require(first_header.deferred_home() && first_header.base.generation == 0 &&
                    first_header.target.generation == 1,
                "paged fuzz tuple fixture did not enter deferred-home mode");
        catalog.generation = 2;
        const auto second = take(plan_catalog_publication(*file, catalog, {}));
        success(publish_paged_catalog(*file, second));
        file.reset();
        deferred_second_ = capture_pair();
        require(deferred_second_.wal.size() >= deferred_first_.wal.size() + paged::kWalHeaderBytes &&
                    std::ranges::equal(deferred_first_.wal,
                                       std::span{deferred_second_.wal}.first(deferred_first_.wal.size())),
                "paged fuzz tuple fixture did not retain the first deferred record");
        const auto second_header = take(paged::decode_wal_header(
            std::span{deferred_second_.wal}.subspan(deferred_first_.wal.size(), paged::kWalHeaderBytes)));
        require(second_header.deferred_home() && second_header.base == first_header.target &&
                    second_header.target.generation == 2,
                "paged fuzz tuple fixture did not append the second deferred record");
        verify_pair_seed(deferred_first_, 1);
        verify_pair_seed(deferred_second_, 2);
        installed_pair_ = capture();
        require(installed_pair_.wal.empty(), "installed pair fuzz seed unexpectedly retained WAL");
    }

    /// Reopen the expected type-checked catalog after actual V3 recovery.
    void verify_seed(const Pair& pair, std::uint64_t generation) const {
        write_image(main_path_, pair.main);
        write_image(wal_path_, pair.wal);
        auto file = take(paged::File::open(main_path_, kLimits));
        const auto recovered = take(glifistore::detail::recover_paged_catalog(*file));
        require(recovered.generation == generation && recovered.tables.size() == generation &&
                    recovered.tables.at("base").delta.size() == 1,
                "paged fuzz canonical seed cannot be recovered completely");
        file.reset();
        check_extent();
        require(file_bytes(wal_path_) == 0, "paged fuzz seed recovery did not retire WAL");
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
                "paged fuzz scratch pair exceeds 384 KiB");
    }

    glifistore::test::ScratchDirectory scratch_;
    std::filesystem::path main_path_;
    std::filesystem::path wal_path_;
    Pair healthy_;
    Pair successor_;
    Pair deferred_first_;
    Pair deferred_second_;
    Pair installed_pair_;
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
