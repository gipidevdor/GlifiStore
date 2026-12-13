// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_identity.hpp"
#include "platform/benchmark_resident_memory.hpp"
#include "storage/paged/file.hpp"
#include "vfs/native_file.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace {

using namespace glifistore;
namespace paged = glifistore::storage::paged;
using Clock = std::chrono::steady_clock;

constexpr auto kSmall = std::uint64_t{1024};
constexpr auto kLarge = std::uint64_t{1} << 24U;
constexpr auto kMaxBlocks = std::int64_t{512};

void require(bool accepted, std::string_view message) {
    if (!accepted) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

std::uint64_t pages(std::string_view argument) {
    std::uint64_t result{};
    const auto parsed = std::from_chars(argument.data(), argument.data() + argument.size(), result);
    require(parsed.ec == std::errc{} && parsed.ptr == argument.data() + argument.size() &&
                (result == kSmall || result == kLarge),
            "unsupported sparse fixture high water");
    return result;
}

paged::PageImage raw_page(const std::filesystem::path& path, paged::PageRef reference) {
    paged::PageImage image;
    vfs::detail::NativeFile file;
    require(take(file.open_existing(path)), "could not read back the sparse fixture");
    success(file.read(take(paged::page_offset(reference.id)), image));
    return image;
}

struct Allocated {
    std::uint64_t extent;
    std::uint64_t blocks;
};

Allocated stats(const std::filesystem::path& path, std::uint64_t high_water) {
    struct stat status{};
    require(::stat(path.c_str(), &status) == 0 && status.st_size >= 0 && status.st_blocks > 0 &&
                status.st_blocks <= kMaxBlocks,
            "sparse fixture exceeded the physical allocation guard");
    const auto logical = static_cast<std::uint64_t>(status.st_size);
    require(logical == paged::kDataOffset + high_water * paged::kPageBytes,
            "unexpected sparse logical extent");
    return {logical, static_cast<std::uint64_t>(status.st_blocks)};
}

std::int64_t duration(Clock::time_point from, Clock::time_point to) noexcept {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(to - from).count();
}

void verify(const paged::File& file, const paged::Anchor& before, paged::PageRef catalog) {
    const auto after = take(file.anchor());
    const auto roots = take(file.root_set());
    require(after.generation == before.generation + 1 && after.high_water == before.high_water + 1 &&
                after.identity == before.identity && after.root == paged::PageRef{after.high_water, 2} &&
                roots.credit_count == 1 && roots.credits[0] == 1 && roots.previous_root == before.root &&
                roots.catalog == catalog,
            "invalid acknowledgment, catalog identity, or Reserve credit");
}

void run(const std::filesystem::path& path, std::uint64_t high_water) {
    const auto wal = std::filesystem::path(path.string() + ".wal");
    require(!std::filesystem::exists(path) && !std::filesystem::exists(wal),
            "the independently synthesized fixture must be fresh");
    constexpr paged::Identity identity{1, 0};
    const paged::Anchor before{1, high_water, identity, {high_water, 1}};
    const paged::PageRef catalog{high_water - 1, 1};
    const auto catalog_bytes = take(detail::encode_catalog_identity_root(catalog, identity, {0, {}}));
    const auto root_bytes =
        take(paged::encode_root_set(before, {.generation = 1, .high_water = high_water, .catalog = catalog}));
    const auto anchor_bytes = take(paged::encode_anchor(before));
    {
        vfs::detail::NativeFile file;
        require(take(file.open(path)), "the sparse checkpoint must have a new owner");
        success(file.resize(paged::kDataOffset + high_water * paged::kPageBytes));
        success(file.write(0, anchor_bytes));
        success(file.write(paged::kPageBytes, anchor_bytes));
        success(file.write(take(paged::page_offset(catalog.id)), catalog_bytes));
        success(file.write(take(paged::page_offset(before.root.id)), root_bytes));
        // Explicitly preserve the unwritten extent as a hole across the final close.
        const auto first_live = take(paged::page_offset(catalog.id));
        fpunchhole_t hole{};
        hole.fp_offset = static_cast<off_t>(paged::kDataOffset);
        hole.fp_length = static_cast<off_t>(first_live - paged::kDataOffset);
        const auto descriptor = ::open(path.c_str(), O_RDWR | O_CLOEXEC | O_NOFOLLOW);
        const bool punched = descriptor >= 0 && ::fcntl(descriptor, F_PUNCHHOLE, &hole) == 0;
        if (descriptor >= 0) {
            static_cast<void>(::close(descriptor));
        }
        if (!punched) {
            success(file.resize(0));
            require(false, "APFS did not preserve the checked sparse range");
        }
    }
    const auto initial = stats(path, high_water);
    paged::Limits limits;
    limits.main_bytes = paged::kDataOffset + (high_water + 1) * paged::kPageBytes;
    limits.wal_bytes = paged::kWalHeaderBytes + 2 * paged::kWalFrameBytes + paged::kWalFooterBytes;
    platform::BenchmarkResidentMemory before_rss;
    platform::BenchmarkResidentMemory after_rss;
    std::int64_t operation_ns{};
    {
        const auto file = take(paged::File::open(path, limits));
        require(take(file->anchor()) == before, "the owner selected a different sparse checkpoint");
        const auto pinned = take(file->pin_root_epoch());
        before_rss = take(platform::benchmark_resident_memory());
        const auto started = Clock::now();
        const auto selected = take(file->reclaim_pages());
        operation_ns = duration(started, Clock::now());
        after_rss = take(platform::benchmark_resident_memory());
        require(selected == 1, "reclamation did not acknowledge exactly one address");
        verify(*file, before, catalog);
        paged::PageImage pinned_catalog;
        success(file->read_snapshot_page(*pinned, catalog, paged::PageKind::catalog, pinned_catalog));
        require(pinned_catalog == catalog_bytes && raw_page(path, before.root) == root_bytes,
                "the old pinned root or its high live catalog was modified");
        require(std::filesystem::file_size(wal) == 0, "reclamation left its WAL active");
    }
    const auto final = stats(path, high_water + 1);
    const auto file = take(paged::File::open(path, limits));
    verify(*file, before, catalog);
    const auto expected = take(paged::encode_page(paged::PageKind::reserve, {1, 2}, identity, {}));
    require(raw_page(path, catalog) == catalog_bytes && raw_page(path, before.root) == root_bytes &&
                raw_page(path, {1, 2}) == expected && std::filesystem::file_size(wal) == 0,
            "reopened sparse publication does not match the exact retained pages");
    std::cout << "{\"operation_ns\":" << operation_ns << ",\"before_rss_bytes\":" << before_rss.current_bytes
              << ",\"end_rss_bytes\":" << after_rss.current_bytes
              << ",\"peak_rss_bytes\":" << after_rss.peak_bytes << ",\"initial_st_blocks\":" << initial.blocks
              << ",\"final_st_blocks\":" << final.blocks << ",\"initial_logical_bytes\":" << initial.extent
              << ",\"final_logical_bytes\":" << final.extent
              << ",\"reserve_id\":1,\"generation\":2,\"pinned_and_reopened_exact\":true}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 3, "usage: reclaim_probe FILE HIGH_WATER");
    run(argv[1], pages(argv[2]));
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
