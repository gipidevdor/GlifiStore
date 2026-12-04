// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/core/codec.hpp"
#include "glifistore/storage/page_file.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "storage/index/branch_page.hpp"
#include "storage/index/leaf_page.hpp"
#include "storage/paged/wire.hpp"
#include "storage/snapshot_checksum.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::Result;
using glifistore::storage::PageFile;
using glifistore::storage::SnapshotFile;
using glifistore::storage::detail::BranchSeparator;
using glifistore::storage::detail::IndexBranchView;
using glifistore::storage::detail::IndexLeafView;

/// Moves a successful result out or throws with its diagnostic.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Throws with the diagnostic from a failed storage operation.
void check(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

/// Throws when the observed storage bytes differ from the expected fixture.
void require(bool verified) {
    if (!verified) {
        throw std::runtime_error("storage byte-check fixture differs from expected result");
    }
}

struct Scratch {
    std::filesystem::path path;

    /// Reserves exclusive ownership of a scratch directory beneath the supplied parent.
    explicit Scratch(const std::filesystem::path& parent)
        : path(parent / ("storage-byte-checks-" + std::to_string(Clock::now().time_since_epoch().count()))) {
        if (!std::filesystem::create_directory(path)) {
            throw std::runtime_error("create unique storage byte-check scratch directory");
        }
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    /// Retires the owned scratch directory at scope exit.
    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};

/// Warms the operation and measures repeated calls with a monotonic clock.
template <std::invocable Operation>
void measure(std::string_view scenario, std::size_t extent, std::size_t iterations, Operation operation) {
    operation();
    const auto started = Clock::now();
    for (std::size_t index = 0; index < iterations; ++index) {
        operation();
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
    std::cout << scenario << ',' << extent << ',' << iterations << ',' << elapsed.count() << '\n';
}

/// Times page reads across sizes and checks the retained sparse file on reopen.
void pager(const Scratch& scratch) {
    constexpr std::uint64_t kCapacity = 65536;
    for (const std::uint32_t page_bytes : {4096U, 16384U, 32768U}) {
        const auto path = scratch.path / ("pager-" + std::to_string(page_bytes) + ".bin");
        auto file = take(PageFile::open(path, page_bytes, kCapacity));
        const auto id = take(file->allocate());
        std::vector<std::byte> expected(page_bytes);
        for (std::size_t index = 0; index < expected.size(); ++index) {
            expected[index] = static_cast<std::byte>((index * 37) % 251);
        }
        check(file->write(id, expected));
        check(file->sync());
        std::vector<std::byte> output(page_bytes);
        measure("pager-read", page_bytes, 4000, [&] { check(file->read_into(id, output)); });
        require(output == expected);
        file.reset();
        if (page_bytes == 16384) {
            measure("pager-sparse-reopen", kCapacity, 300, [&] {
                const auto owner = take(PageFile::open(path, page_bytes, kCapacity));
                require(owner->page_count() == 1);
            });
        }
    }
}

/// Times snapshot reopen and checks the generation and exact payload.
void snapshot(const Scratch& scratch) {
    const auto path = scratch.path / "snapshot.gsdb";
    const std::array payload{std::byte{1}, std::byte{5}, std::byte{129}};
    auto file = take(SnapshotFile::open(path));
    check(file->commit(payload, 1));
    file.reset();
    measure("snapshot-reopen", payload.size(), 300, [&] {
        const auto owner = take(SnapshotFile::open(path));
        const auto saved = take(owner->read());
        require(saved.generation == 1 && std::ranges::equal(saved.payload, payload));
    });
}

/// Times leaf and branch validation with known key and child locations.
void index_pages() {
    using namespace glifistore::storage::detail;
    const std::array key{std::byte{7}};
    std::array<std::byte, 16384> leaf{};
    check(initialize_index_leaf(leaf));
    check(insert_index_leaf(leaf, {key, 13}));
    measure("index-leaf-validate", leaf.size(), 12000, [&] {
        const auto view = take(IndexLeafView::open(leaf));
        require(view.size() == 1 && view.find(key) == 13);
    });

    std::array<std::byte, 16384> branch{};
    const std::array separators{BranchSeparator{key, 13}};
    check(build_index_branch(branch, 2, separators));
    measure("index-branch-validate", branch.size(), 12000, [&] {
        const auto view = take(IndexBranchView::open(branch));
        require(view.size() == 1 && view.child_for(key) == 13);
    });
}

using glifistore::storage::paged::kWalFrameBytes;
using glifistore::storage::paged::WalHeaderImage;

struct WalCrcFixture {
    static constexpr std::size_t kHeaderVariants = 8;
    std::array<WalHeaderImage, kHeaderVariants> headers{};
    std::vector<std::byte> frames;
    std::array<std::uint32_t, kHeaderVariants> expected{};

    /// Builds seeded WAL frames and portable checksum witnesses for each header.
    explicit WalCrcFixture(std::size_t frame_count) : frames(1 + frame_count * kWalFrameBytes) {
        std::uint64_t generator = 0x4753444243524333ULL;
        const auto fill = [&generator](std::span<std::byte> bytes) {
            for (auto& byte : bytes) {
                generator ^= generator << 13;
                generator ^= generator >> 7;
                generator ^= generator << 17;
                byte = static_cast<std::byte>(generator & 0xffU);
            }
        };
        fill(frames);
        for (std::size_t index = 0; index < headers.size(); ++index) {
            fill(headers[index]);
            glifistore::core::Crc32c reference;
            reference.update(headers[index]);
            reference.update(content());
            expected[index] = reference.checksum();
        }
    }

    /// Borrows the intentionally unaligned frame extent.
    [[nodiscard]] std::span<const std::byte> content() const noexcept {
        return std::span{frames}.subspan(1);
    }
};

/// Times repeated frame checksums with a rotating header and exact reference CRC.
template <typename Checksum>
void measure_wal_crc(std::string_view route, const WalCrcFixture& fixture, std::size_t sample,
                     std::size_t iterations) {
    const auto frames = fixture.content();
    measure(route, frames.size() / kWalFrameBytes, iterations,
            [&, header = sample % fixture.headers.size()]() mutable {
                Checksum checksum;
                checksum.update(fixture.headers[header]);
                for (std::size_t offset = 0; offset < frames.size(); offset += kWalFrameBytes) {
                    checksum.update(frames.subspan(offset, kWalFrameBytes));
                }
                require(checksum.checksum() == fixture.expected[header]);
                header = (header + 1) % fixture.headers.size();
            });
}

/// Alternates portable and selected checksum routes across frame counts.
void wal_crc() {
    using glifistore::core::Crc32c;
    using glifistore::storage::detail::StorageCrc32c;
    constexpr std::size_t kFramesPerSample = 1024;
    std::cout << "route,frames,iterations,elapsed_ns\n";
    for (const std::size_t frame_count : {1U, 32U, 256U}) {
        const WalCrcFixture fixture(frame_count);
        const auto iterations = kFramesPerSample / frame_count;
        for (std::size_t sample = 0; sample < 7; ++sample) {
            if (sample % 2 == 0) {
                measure_wal_crc<Crc32c>("portable", fixture, sample, iterations);
                measure_wal_crc<StorageCrc32c>("selected", fixture, sample, iterations);
            } else {
                measure_wal_crc<StorageCrc32c>("selected", fixture, sample, iterations);
                measure_wal_crc<Crc32c>("portable", fixture, sample, iterations);
            }
        }
    }
}

} // namespace

/// Dispatches the WAL checksum or checked page and snapshot measurements.
int main(int argc, char* argv[]) {
    try {
        if (argc == 2 && std::string_view{argv[1]} == "--wal-crc") {
            wal_crc();
            return 0;
        }
        if (argc != 2) {
            std::cerr
                << "usage: glifistore_storage_byte_checks_benchmark EXISTING_SCRATCH_PARENT|--wal-crc\n";
            return 1;
        }
        const Scratch scratch{argv[1]};
        pager(scratch);
        snapshot(scratch);
        index_pages();
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
