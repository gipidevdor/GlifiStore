// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "catalog/paged_catalog_identity.hpp"
#include "execution/paged_row_spool.hpp"
#include "glifistore/database.hpp"
#include "scratch_directory.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/reachability.hpp"
#include "storage/paged/reclamation_census.hpp"
#include "storage/paged/replay.hpp"
#include "storage/paged/row_cursor.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/schema.hpp"
#include "storage/paged/table_descriptor.hpp"
#include "vfs/native_file.hpp"

#ifdef GLIFISTORE_VFS_FAULT_TESTING
#include "core/group_commit_test_hook.hpp"
#include "platform/benchmark_child_process.hpp"
#include "vfs/fault_hook.hpp"

#endif

#include <algorithm>
#include <array>
#include <barrier>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <semaphore>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
namespace paged = glifistore::storage::paged;
#ifdef GLIFISTORE_VFS_FAULT_TESTING
namespace fault = glifistore::vfs::detail::testing;
#endif

template <typename Pin>
concept BorrowsPage = requires(Pin&& pin) { std::forward<Pin>(pin).bytes(); };

static_assert(BorrowsPage<paged::PagePin&> && BorrowsPage<const paged::PagePin&>);
static_assert(!BorrowsPage<paged::PagePin> && !BorrowsPage<const paged::PagePin>);

constexpr std::size_t kPageBytes = 16384;
constexpr std::size_t kDataStart = 2 * kPageBytes;
constexpr std::size_t kPageHeaderBytes = 64;
constexpr std::size_t kWalHeaderBytes = 128;
constexpr std::size_t kFramePrefixBytes = 24;
constexpr std::size_t kFrameBytes = kFramePrefixBytes + kPageBytes;
constexpr std::size_t kFooterBytes = 32;
using TestImage = std::array<std::byte, kPageBytes>;
using TestIdentity = std::array<std::byte, 16>;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Converts an unexpected failure into a test diagnostic.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

/// Checks a recoverable error when its diagnostic cannot allocate.
template <typename Call>
bool rejects_without_diagnostic(const Call& call, ErrorCode expected, std::size_t allocations = 0) {
    const glifistore::test::AllocationFailure exhausted{allocations};
    const auto result = call();
    return !result && result.error().code == expected && result.error().message.empty();
}

struct Scratch {
    glifistore::test::ScratchDirectory root;

    /// Builds a database path under the fixture’s private directory.
    std::filesystem::path path(std::string_view name) const {
        return root.path() / (std::string(name) + ".gsdb");
    }
};

/// Adds the WAL suffix to address the sidecar of this fixture.
std::filesystem::path wal_path(std::filesystem::path path) {
    path += ".wal";
    return path;
}

/// Loads the persisted image as raw bytes for comparison.
std::vector<std::byte> read_file(const std::filesystem::path& path) {
    const auto length = std::filesystem::file_size(path);
    require(length <= 2 * 1024 * 1024, "paged test files stay bounded");
    std::vector<std::byte> result(static_cast<std::size_t>(length));
    if (!result.empty()) {
        std::ifstream stream{path, std::ios::binary};
        stream.read(reinterpret_cast<char*>(result.data()), static_cast<std::streamsize>(result.size()));
        require(stream.good(), "read complete paged test file");
    }
    return result;
}

/// Writes the exact bytes selected by the fixture.
void write_file(const std::filesystem::path& path, std::span<const std::byte> data) {
    std::ofstream stream{path, std::ios::binary | std::ios::trunc};
    if (!data.empty()) {
        stream.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    }
    stream.close();
    require(stream.good(), "write complete paged test file");
}

/// Stores a little-endian fixture field one byte at a time.
void store(std::span<std::byte> bytes, std::size_t offset, std::uint64_t value, std::size_t width = 8) {
    for (auto& byte : bytes.subspan(offset, width)) {
        byte = static_cast<std::byte>(value & 0xffU);
        value >>= 8;
    }
}

/// Assembles a little-endian fixture field from its bytes.
std::uint64_t load(std::span<const std::byte> bytes, std::size_t offset, std::size_t width = 8) {
    std::uint64_t value = 0;
    for (std::size_t index = 0; index < width; ++index) {
        value |= static_cast<std::uint64_t>(std::to_integer<unsigned char>(bytes[offset + index]))
                 << (8 * index);
    }
    return value;
}

/// Writes the fixture’s fixed ASCII wire signature.
void store_text(std::span<std::byte> bytes, std::string_view text) {
    std::ranges::transform(text, bytes.begin(), [](char value) { return static_cast<std::byte>(value); });
}

/// Computes the independent CRC byte by byte for comparison with the native path.
std::uint32_t checksum(std::span<const std::byte> bytes, std::uint32_t prefix = 0) {
    std::uint32_t value = ~prefix;
    for (const auto byte : bytes) {
        value ^= std::to_integer<std::uint8_t>(byte);
        for (unsigned bit = 0; bit != 8; ++bit) {
            value = (value >> 1) ^ ((value & 1U) != 0 ? 0x82f63b78U : 0U);
        }
    }
    return ~value;
}

/// Compare fixed checksum shifts with the full byte recurrence and every prior state basis bit.
void ordered_wal_crc_matches_full_bytes() {
    std::array<std::byte, kFrameBytes> frame{};
    const auto prefix = std::span{frame}.first<kFramePrefixBytes>();
    std::uint32_t expected = 0;
    std::uint32_t actual = 0;
    for (std::size_t ordinal = 0; ordinal < 9; ++ordinal) {
        for (std::size_t index = 0; index < frame.size(); ++index) {
            frame[index] = static_cast<std::byte>((index * 13U + ordinal * 29U) & 255U);
        }
        store(prefix, 16, 0, 4);
        store(prefix, 16, checksum(frame), 4);
        expected = checksum(frame, expected);
        actual = paged::append_checked_wal_frame_crc(actual, prefix);
        require(actual == expected, "ordered checksum matches every complete frame prefix");
    }
    for (std::size_t bit = 0; bit < 32; ++bit) {
        const auto initial = std::uint32_t{1} << bit;
        require(paged::append_checked_wal_frame_crc(initial, prefix) == checksum(frame, initial),
                "ordered checksum agrees on every preceding CRC basis bit");
    }
}

struct TestRoot {
    std::uint64_t generation;
    std::uint64_t high_water;
    std::uint64_t root;
    std::uint8_t mode = 0;
};

/// Assembles and seals the checkpoint anchor independently of the file encoder.
TestImage anchor(TestIdentity identity, TestRoot root) {
    TestImage image{};
    store_text(image, "GLIFR003");
    store(image, 8, 3, 4);
    store(image, 12, kPageBytes, 4);
    store(image, 16, root.generation);
    store(image, 24, root.high_water);
    std::ranges::copy(identity, image.begin() + 32);
    store(image, 48, root.root);
    store(image, 56, root.generation);
    store(image, 68, root.mode, 1);
    store(image, 64, checksum(image), 4);
    return image;
}

/// Constructs an independently encoded page envelope and payload.
TestImage page(TestIdentity identity, std::uint16_t kind, std::uint64_t id, std::uint64_t birth,
               std::span<const std::byte> payload) {
    TestImage image{};
    store_text(image, "GSP3");
    store(image, 4, kind, 2);
    store(image, 8, id);
    store(image, 16, birth);
    std::ranges::copy(identity, image.begin() + 24);
    store(image, 40, payload.size(), 4);
    std::ranges::copy(payload, image.begin() + kPageHeaderBytes);
    store(image, 44, checksum(image), 4);
    return image;
}

/// Lays out the root-set fields in the independent page body.
TestImage root_set(TestIdentity identity, TestRoot root, std::uint64_t catalog, std::uint64_t birth,
                   paged::PageRef reusable = {}, paged::PageRef previous = {}) {
    std::array<std::byte, 88> body{};
    store(body, 0, root.generation);
    store(body, 8, root.high_water);
    store(body, 16, catalog);
    store(body, 24, birth);
    store(body, 32, reusable.id);
    store(body, 40, reusable.birth);
    if (previous.is_null()) {
        return page(identity, 1, root.root, root.generation, std::span{body}.first<72>());
    }
    store(body, 72, previous.id);
    store(body, 80, previous.birth);
    return page(identity, 1, root.root, root.generation, body);
}

/// Encode an alternating RootSet with no content roots and an exact predecessor descriptor.
TestImage alternating_root_set(TestIdentity identity, TestRoot root, TestRoot previous,
                               paged::PageRef catalog = {}, std::uint64_t reserve_id = 0) {
    std::array<std::byte, 112> body{};
    store(body, 0, root.generation);
    store(body, 8, root.high_water);
    store(body, 16, catalog.id);
    store(body, 24, catalog.birth);
    store(body, 66, root.mode, 1);
    auto extent = std::size_t{72};
    if (reserve_id != 0) {
        store(body, 64, 1, 2);
        store(body, extent, reserve_id);
        extent += 8;
    }
    if (previous.generation == 0) {
        return page(identity, 1, root.root, root.generation, std::span{body}.first(extent));
    }
    store(body, extent, previous.root);
    store(body, extent + 8, previous.generation);
    store(body, extent + 16, previous.high_water);
    store(body, extent + 24, previous.mode, 1);
    return page(identity, 1, root.root, root.generation, std::span{body}.first(extent + 32));
}

/// Builds a checkpoint from two identical root images followed by the supplied pages.
std::vector<std::byte> checkpoint(TestIdentity identity, TestRoot root, std::span<const TestImage> pages) {
    require(root.high_water == pages.size(), "checkpoint oracle has an image for each page");
    std::vector<std::byte> bytes(kDataStart + pages.size() * kPageBytes);
    const auto root_bytes = anchor(identity, root);
    std::ranges::copy(root_bytes, bytes.begin());
    std::ranges::copy(root_bytes, std::span(bytes).subspan(kPageBytes).begin());
    for (std::size_t offset = 0; offset < pages.size(); ++offset) {
        std::ranges::copy(pages[offset], std::span(bytes).subspan(kDataStart + offset * kPageBytes).begin());
    }
    return bytes;
}

/// Independently produce the stable adjacent anchor pair at the canonical parity slots.
std::vector<std::byte> alternating_checkpoint(TestIdentity identity, TestRoot root, TestRoot previous,
                                              std::span<const TestImage> pages) {
    auto bytes = checkpoint(identity, root, pages);
    const auto peer = static_cast<std::size_t>(1 - root.generation % 2);
    std::ranges::copy(anchor(identity, previous), std::span{bytes}.subspan(peer * kPageBytes).begin());
    return bytes;
}

/// Recomputes the footer checksum after a controlled WAL edit.
void seal_footer(std::span<std::byte> bytes) {
    auto footer = bytes.last(kFooterBytes);
    store(footer, 24, checksum(bytes.first(bytes.size() - footer.size())), 4);
    store(footer, 28, 0, 4);
    store(footer, 28, checksum(footer), 4);
}

/// Assembles a redo header, ordered page frames and sealed footer.
std::vector<std::byte> redo(TestIdentity identity, TestRoot base, TestRoot target,
                            std::span<const TestImage> pages, std::uint8_t publication = 0) {
    std::vector<std::byte> bytes(kWalHeaderBytes + pages.size() * kFrameBytes + kFooterBytes);
    auto header = std::span(bytes).first(kWalHeaderBytes);
    store_text(header, "GLIFW003");
    store(header, 8, 3, 4);
    store(header, 12, kPageBytes, 4);
    store(header, 16, base.generation);
    store(header, 24, target.generation);
    store(header, 32, base.high_water);
    store(header, 40, target.high_water);
    store(header, 48, base.root);
    store(header, 56, base.generation);
    store(header, 64, target.root);
    store(header, 72, target.generation);
    store(header, 80, pages.size());
    std::ranges::copy(identity, header.begin() + 88);
    store(header, 108, base.mode, 1);
    store(header, 109, target.mode, 1);
    store(header, 111, publication, 1);
    store(header, 104, checksum(header), 4);
    for (std::size_t index = 0; index < pages.size(); ++index) {
        auto frame = std::span(bytes).subspan(kWalHeaderBytes + index * kFrameBytes, kFrameBytes);
        store(frame, 0, load(pages[index], 8));
        store(frame, 8, load(pages[index], 16));
        std::ranges::copy(pages[index], frame.begin() + kFramePrefixBytes);
        store(frame, 16, checksum(frame), 4);
    }
    auto footer = std::span(bytes).last(kFooterBytes);
    store_text(footer, "GLIFEND3");
    store(footer, 8, target.generation);
    store(footer, 16, pages.size());
    seal_footer(bytes);
    return bytes;
}

/// Build compact bytes independently, sealing the footer over the complete reconstructed frames.
std::vector<std::byte> compact_redo(TestIdentity identity, TestRoot base, TestRoot target,
                                    std::span<const TestImage> pages, std::uint8_t publication = 0) {
    auto logical = redo(identity, base, target, pages, publication);
    std::size_t extent = 0;
    for (const auto& image : pages) {
        extent += kFramePrefixBytes + kPageHeaderBytes + static_cast<std::size_t>(load(image, 40, 4));
    }
    auto header = std::span{logical}.first(kWalHeaderBytes);
    store(header, 110, 1, 1);
    store(header, 112, extent);
    store(header, 104, 0, 4);
    store(header, 104, checksum(header), 4);
    seal_footer(logical);
    std::vector<std::byte> compact;
    compact.reserve(kWalHeaderBytes + extent + kFooterBytes);
    compact.append_range(header);
    for (std::size_t index = 0; index < pages.size(); ++index) {
        const auto size =
            kFramePrefixBytes + kPageHeaderBytes + static_cast<std::size_t>(load(pages[index], 40, 4));
        compact.append_range(std::span{logical}.subspan(kWalHeaderBytes + index * kFrameBytes, size));
    }
    compact.append_range(std::span{logical}.last(kFooterBytes));
    return compact;
}

struct RecoveryFixture {
    TestIdentity identity{std::byte{0x11}, std::byte{0xa5}};
    TestRoot base{1, 3, 1};
    TestRoot target{2, 6, 6};
    std::array<TestImage, 3> original{
        root_set(identity, base, 2, 1),
        page(identity, 3, 2, 1, std::array{std::byte{0x11}}),
        page(identity, 7, 3, 1, std::array{std::byte{0x22}}),
    };
    std::array<TestImage, 3> added{
        page(identity, 7, 4, 2, std::array{std::byte{0x33}}),
        page(identity, 3, 5, 2, std::array{std::byte{0x44}}),
        root_set(identity, target, 5, 2),
    };

    /// Builds the complete main-file image for the base checkpoint.
    std::vector<std::byte> base_main() const {
        return checkpoint(identity, base, original);
    }

    /// Builds the complete main-file image for the target checkpoint.
    std::vector<std::byte> target_main() const {
        const std::array all{original[0], original[1], original[2], added[0], added[1], added[2]};
        return checkpoint(identity, target, all);
    }

    /// Builds the complete redo stream for the fixture’s page transition.
    std::vector<std::byte> complete_wal() const {
        return redo(identity, base, target, added);
    }

    /// Builds the candidate frame set that appends a reserved allocation page.
    std::array<TestImage, 3> append_with_allocator() const {
        return {page(identity, 4, 4, 2, {}), added[1], root_set(identity, target, 5, 2, {4, 2})};
    }
};

/// Reads the two identity words from the independent fixture bytes.
paged::Identity wire_identity(const TestIdentity& identity) {
    return {load(identity, 0), load(identity, 8)};
}

/// Converts the independent checkpoint values to the checked anchor type.
paged::Anchor wire_anchor(const TestIdentity& identity, TestRoot root) {
    return {root.generation,
            root.high_water,
            wire_identity(identity),
            {root.root, root.generation},
            static_cast<paged::AnchorMode>(root.mode)};
}

paged::Anchor wire_anchor(const RecoveryFixture& fixture, TestRoot root) {
    return wire_anchor(fixture.identity, root);
}

/// Checks that main and WAL bytes match the independent oracle.
void expect_pair(const std::filesystem::path& path, const std::vector<std::byte>& main,
                 const std::vector<std::byte>& wal) {
    require(read_file(path) == main && read_file(wal_path(path)) == wal,
            "main and WAL bytes match the independent oracle");
}

/// Compare a larger bounded fixture without growing the ordinary small-file read helper.
void expect_file_exact(const std::filesystem::path& path, std::span<const std::byte> expected) {
    require(std::filesystem::file_size(path) == expected.size(), "exact file extent");
    std::ifstream input(path, std::ios::binary);
    std::array<std::byte, kPageBytes> scratch;
    while (!expected.empty()) {
        const auto count = std::min(expected.size(), scratch.size());
        auto bytes = std::span{scratch}.first(count);
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(count));
        require(input.good() && std::ranges::equal(bytes, expected.first(count)), "exact large file bytes");
        expected = expected.subspan(count);
    }
}

constexpr TestRoot kLargeStagedTarget{2, 260, 260};

/// The large fixture crosses eight 32-frame groups and has a one-frame tail.
std::vector<TestImage> large_staged_images(const RecoveryFixture& fixture) {
    std::vector<TestImage> all;
    all.reserve(kLargeStagedTarget.high_water);
    all.append_range(fixture.original);
    for (auto id = fixture.base.high_water + 1; id < kLargeStagedTarget.root; ++id) {
        all.push_back(id == 5 ? fixture.added[1]
                              : page(fixture.identity, 7, id, 2, std::array{std::byte{0x71}}));
    }
    all.push_back(root_set(fixture.identity, kLargeStagedTarget, 5, 2));
    return all;
}

/// The larger transfer window and its optional-allocation fallback persist identical bytes.
void staged_large_window_equivalence(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto all = large_staged_images(fixture);
    const auto added = std::span{all}.subspan(fixture.original.size());
    auto staged = take(paged::StagedPageImages::create(added.size()));
    success(staged.append(added.subspan(1)));
    const auto rejected = staged.append(added.first(2));
    require(!rejected && rejected.error().code == ErrorCode::limit && staged.size() == added.size() - 1,
            "a whole over-quota resident prefix leaves the acknowledged tail intact");
    success(staged.prepend(added.front()));
    const auto expected = checkpoint(fixture.identity, kLargeStagedTarget, all);
    for (const bool fallback : {false, true}) {
        const auto path = scratch.path(fallback ? "large-staged-fallback" : "large-staged-window");
        write_file(path, fixture.base_main());
        write_file(wal_path(path), {});
        auto file = take(paged::File::open(path));
        if (fallback) {
            glifistore::Result<void> result;
            {
                const glifistore::test::AllocationFailure exhausted{
                    glifistore::test::AllocationLimits{.maximum_bytes = 16 * kPageBytes}};
                result = file->commit(wire_anchor(fixture, kLargeStagedTarget), staged);
            }
            success(std::move(result));
        } else {
            success(file->commit(wire_anchor(fixture, kLargeStagedTarget), staged));
        }
        file.reset();
        file = take(paged::File::open(path));
        require(take(file->anchor()) == wire_anchor(fixture, kLargeStagedTarget),
                "the selected transport acknowledges its exact large target");
        file.reset();
        expect_file_exact(path, expected);
        expect_file_exact(wal_path(path), {});
    }
}

/// Retain a bounded tail across whole, split and prefixed transport windows.
void buffered_staged_tail_equivalence(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto all = large_staged_images(fixture);
    const auto added = std::span{all}.subspan(fixture.original.size());
    const auto tail = added.subspan(1);
    constexpr auto disk_prefix = paged::StagedPageImages::kResidentTailPages + 1;
    auto staged = take(paged::StagedPageImages::create(added.size()));
    success(staged.append(tail.first(disk_prefix)));
    staged.try_buffer_appends();
    for (const auto& image : tail.subspan(disk_prefix)) {
        success(staged.append(image));
    }
    success(staged.prepend(added.front()));
    const auto excess = staged.append(added.front());
    require(!excess && excess.error().code == ErrorCode::limit && staged.size() == added.size(),
            "buffered staged ownership counts both disk and resident images under the same quota");
    const auto path = scratch.path("buffered-staged-tail");
    write_file(path, fixture.base_main());
    write_file(wal_path(path), {});
    auto file = take(paged::File::open(path));
    success(file->commit(wire_anchor(fixture, kLargeStagedTarget), staged));
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == wire_anchor(fixture, kLargeStagedTarget),
            "buffered staged ownership acknowledges the exact large target");
    file.reset();
    expect_file_exact(path, checkpoint(fixture.identity, kLargeStagedTarget, all));
    expect_file_exact(wal_path(path), {});
}

/// Reopens the selected root, checks its catalog link and compares main and retired WAL bytes.
void expect_ready(const std::filesystem::path& path, const RecoveryFixture& fixture, TestRoot root,
                  const std::vector<std::byte>& expected, paged::PageRef catalog = {}) {
    auto file = take(paged::File::open(path));
    require(take(file->anchor()) == wire_anchor(fixture, root), "reopen selects the exact expected root");
    const auto set = take(file->root_set());
    if (catalog.is_null()) {
        catalog = root.generation == fixture.base.generation ? paged::PageRef{2, 1} : paged::PageRef{5, 2};
    }
    require(set.generation == root.generation && set.high_water == root.high_water && set.catalog == catalog,
            "reopen binds the matching catalog root");
    file.reset();
    expect_pair(path, expected, {});
}

/// Stage across more than one native window and preserve exact rejection and installation.
void staged_commit_equivalence(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto path = scratch.path("staged-commit");
    const auto base = fixture.base_main();
    write_file(path, base);
    write_file(wal_path(path), {});
    auto file = take(paged::File::open(path));

    const auto invalid_capacity = paged::StagedPageImages::create(paged::kMaxWalFrames + 1);
    require(!invalid_capacity && invalid_capacity.error().code == ErrorCode::limit,
            "staged commit rejects unrepresentable capacity");
    auto rejected = take(paged::StagedPageImages::create(fixture.added.size()));
    success(rejected.append(fixture.added[0]));
    success(rejected.append(fixture.added[0]));
    success(rejected.append(fixture.added[2]));
    const auto over_quota = rejected.append(fixture.added[1]);
    require(!over_quota && over_quota.error().code == ErrorCode::limit && rejected.size() == 3,
            "staged commit quota preserves the prepared prefix");
    const auto invalid = file->commit(wire_anchor(fixture, fixture.target), rejected);
    require(!invalid && invalid.error().code == ErrorCode::invalid_argument &&
                take(file->anchor()) == wire_anchor(fixture, fixture.base),
            "staged commit rejects the first unordered after-image before arming WAL");
    expect_pair(path, base, {});

    const TestRoot target{2, 24, 24};
    auto prepared = take(paged::StagedPageImages::create(target.high_water - fixture.base.high_water));
    std::vector<TestImage> all(fixture.original.begin(), fixture.original.end());
    for (auto id = fixture.base.high_water + 1; id < target.root; ++id) {
        all.push_back(id == 5 ? fixture.added[1]
                              : page(fixture.identity, 7, id, 2, std::array{std::byte{0x71}}));
        if (id > fixture.base.high_water + 1) {
            success(prepared.append(all.back()));
        }
    }
    all.push_back(root_set(fixture.identity, target, 5, 2));
    success(prepared.append(all.back()));
    success(prepared.prepend(all.at(static_cast<std::size_t>(fixture.base.high_water))));
    const auto duplicate = prepared.prepend(all.back());
    require(!duplicate && duplicate.error().code == ErrorCode::invalid_argument &&
                prepared.size() == target.high_water - fixture.base.high_water,
            "one prefix consumes one staged page within quota");
    auto owner = std::move(prepared);
    // The move leaves an empty descriptor. Exercise its specified closed outcome and zero size.
    // NOLINTBEGIN(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    const auto moved_from = prepared.append(all.back());
    require(!moved_from && moved_from.error().code == ErrorCode::closed && prepared.size() == 0,
            "staged commit transfers an exclusive owner");
    // NOLINTEND(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    success(file->commit(wire_anchor(fixture, target), owner));
    file.reset();
    expect_ready(path, fixture, target, checkpoint(fixture.identity, target, all));
}

/// Installation accepts only the positional destination admitted by the ordered WAL scan.
void replay_binds_admitted_destination(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto path = scratch.path("admitted-replay");
    const auto log = wal_path(path);
    auto expected = fixture.base_main();
    auto frames = fixture.complete_wal();
    write_file(path, expected);
    write_file(log, frames);

    glifistore::vfs::detail::NativeFile main;
    glifistore::vfs::detail::NativeFile wal;
    require(take(main.open_existing(path)) && take(wal.open_existing(log)), "open admitted replay fixture");
    const auto checked = take(paged::inspect_wal(wal, frames.size(), expected.size() + frames.size()));
    require(checked.state == paged::WalState::complete && checked.header.has_value(),
            "admit the complete ordered redo");
    auto data = std::span{frames}.subspan(kWalHeaderBytes);
    const auto displaced = data.subspan(2 * kFrameBytes, kFrameBytes);
    std::ranges::copy(data.first(kFrameBytes), displaced.begin());
    success(wal.write(kWalHeaderBytes + 2 * kFrameBytes, displaced));

#ifdef GLIFISTORE_VFS_FAULT_TESTING
    struct PrefixCut {
        const std::filesystem::path& path;
        std::uint64_t offset;
        std::uint64_t requested = 0;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& cut = *static_cast<PrefixCut*>(context);
            if (event.path == cut.path && event.operation == fault::Operation::write &&
                event.boundary == fault::Boundary::before && event.offset == cut.offset) {
                cut.requested = event.requested;
                return {fault::Effect::fail_no_space, 0};
            }
            return {};
        }
    } cut{path, expected.size()};

    fault::Observer observer{&cut, PrefixCut::observe};
    {
        const fault::ObserverScope scope(observer);
        const auto failure = paged::apply_wal_frames(main, wal, *checked.header, checked.locations);
        require(cut.requested == 2 * kPageBytes && !failure && failure.error().code == ErrorCode::io &&
                    failure.error().message == "injected VFS no-space failure",
                "a failed vector prefix takes precedence over the later invalid destination");
    }
    expect_pair(path, expected, frames);
#endif

    const auto outcome = paged::apply_wal_frames(main, wal, *checked.header, checked.locations);
    require(!outcome && outcome.error().code == ErrorCode::corruption &&
                outcome.error().message == "paged redo frame differs from admitted destination",
            "a self-consistent frame for an earlier address is rejected at the next ordinal");
    for (const auto& image : std::span{fixture.added}.first(2)) {
        expected.insert(expected.end(), image.begin(), image.end());
    }
    expect_pair(path, expected, frames);
}

/// Checks that lazy fault-in checks CRC and retains caller-owned bytes on error.
void create_commit_and_lazy_fault_in(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto path = scratch.path("create-commit");
    const TestRoot initial{0, 0, 0};
    {
        const auto file = take(paged::File::create(path, wire_identity(fixture.identity)));
        require(take(file->anchor()) == wire_anchor(fixture, initial), "create publishes generation zero");
        const auto empty = take(file->root_set());
        require(empty.generation == 0 && empty.high_water == 0 && empty.catalog.is_null(),
                "generation zero has a synthetic empty root set");
        expect_pair(path, checkpoint(fixture.identity, initial, {}), {});
        success(file->commit(wire_anchor(fixture, fixture.base), fixture.original));
        require(take(file->anchor()) == wire_anchor(fixture, fixture.base),
                "acknowledged commit publishes the new root");
    }
    expect_pair(path, fixture.base_main(), {});

    // Reject a second create without replacing the existing checkpoint or its WAL.
    require(!paged::File::create(path, wire_identity(fixture.identity)),
            "create never replaces existing main");
    expect_pair(path, fixture.base_main(), {});
    {
        const auto file = take(paged::File::open(path));
        auto wrong_role = fixture.added;
        wrong_role[1] = page(fixture.identity, 7, 5, 2, std::array{std::byte{0x44}});
        const auto rejected = file->commit(wire_anchor(fixture, fixture.target), wrong_role);
        require(!rejected, "a target catalog page with the wrong role rejects before WAL arm");
        const auto allocation =
            file->commit(wire_anchor(fixture, fixture.target), fixture.append_with_allocator());
        require(!allocation && allocation.error().code == ErrorCode::unsupported,
                "a valid allocator role is deferred before WAL arm");
        require(take(file->anchor()) == wire_anchor(fixture, fixture.base),
                "pre-arm rejection keeps the published generation");
    }
    expect_pair(path, fixture.base_main(), {});
    {
        const auto file = take(paged::File::open(path));
        success(file->commit(wire_anchor(fixture, fixture.target), fixture.added));
        TestImage output{};
        success(file->read_page({3, 1}, paged::PageKind::row, output));
        require(output == fixture.original[2], "new root retains access to an older admitted incarnation");
        success(file->read_page({4, 2}, paged::PageKind::row, output));
        require(output == fixture.added[0], "fault-in copies the exact new image");
        const auto stale = file->read_page({4, 1}, paged::PageKind::row, output);
        require(!stale && stale.error().code == ErrorCode::corruption && output == fixture.added[0],
                "stale incarnation rejects without modifying destination bytes");
        const auto wrong = file->read_page({4, 2}, paged::PageKind::catalog, output);
        require(!wrong && wrong.error().code == ErrorCode::corruption && output == fixture.added[0],
                "wrong requested role rejects without modifying destination bytes");
    }
    expect_pair(path, fixture.target_main(), {});

    auto corrupt = fixture.target_main();
    corrupt[kDataStart + 3 * kPageBytes + kPageHeaderBytes] ^= std::byte{1};
    write_file(path, corrupt);
    {
        const auto file = take(paged::File::open(path));
        require(take(file->anchor()) == wire_anchor(fixture, fixture.target),
                "root-only open succeeds even when an outside page is corrupt");
        TestImage output;
        output.fill(std::byte{0xc7});
        const auto damaged = file->read_page({4, 2}, paged::PageKind::row, output);
        require(!damaged && damaged.error().code == ErrorCode::corruption &&
                    std::ranges::all_of(output, [](std::byte byte) { return byte == std::byte{0xc7}; }),
                "lazy fault-in checks CRC and retains caller-owned bytes on error");
        paged::PageImage private_image;
        const auto direct = file->read_row_page({4, 2}, 1, 1, private_image);
        require(!direct && direct.error().code == damaged.error().code &&
                    direct.error().message == damaged.error().message,
                "private scratch path preserves the envelope error before interpreting row contents");
    }
    expect_pair(path, corrupt, {});

    auto corrupt_catalog = fixture.target_main();
    corrupt_catalog[kDataStart + 4 * kPageBytes + kPageHeaderBytes] ^= std::byte{1};
    write_file(path, corrupt_catalog);
    const auto rejected = paged::File::open(path);
    require(!rejected && rejected.error().code == ErrorCode::corruption,
            "the directly named catalog page is checked during open");
    expect_pair(path, corrupt_catalog, {});
}

/// Check retained generations, scoped admission and bounded publication before WAL arm.
void owned_root_epochs(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto path = scratch.path("owned-root-epochs");
    const auto base = fixture.base_main();
    write_file(path, base);
    write_file(wal_path(path), {});
    const auto invalid = paged::File::open(path, {.snapshot_epochs = 1});
    require(!invalid && invalid.error().code == ErrorCode::invalid_argument,
            "epoch capacity must accommodate the current and prepared generations");
    expect_pair(path, base, {});

    auto file = take(paged::File::open(path, {.snapshot_epochs = 2}));
    require(rejects_without_diagnostic([&] { return file->pin_root_epoch(); }, ErrorCode::limit),
            "failed first enrollment leaves the checked file available for retry");
    auto old = take(file->pin_root_epoch());
    require(take(file->pin_root_epoch()) == old && old->anchor() == wire_anchor(fixture, fixture.base),
            "repeated acquisition shares the same checked owner");
    const auto target = wire_anchor(fixture, fixture.target);
    require(rejects_without_diagnostic([&] { return file->commit(target, fixture.added); }, ErrorCode::limit),
            "allocation failure during target enrollment rejects before publication");
    require(take(file->pin_root_epoch()) == old, "failed enrollment keeps the current owner");
    expect_pair(path, base, {});
    success(file->commit(target, fixture.added));
    const auto current = [&] {
        const glifistore::test::AllocationFailure exhausted;
        return take(file->pin_root_epoch());
    }();
    const auto roots = take(file->root_set());
    require(current != old && current == file->published_epoch_for_writer() && current->anchor() == target &&
                current->roots().generation == roots.generation && current->roots().catalog == roots.catalog,
            "the installed generation has a preallocated owner");
    TestImage output{};
    success(file->read_snapshot_page(*old, {3, 1}, paged::PageKind::row, output));
    require(output == fixture.original[2], "old snapshot reads its exact original image");
    const auto future = file->read_snapshot_page(*old, {4, 2}, paged::PageKind::row, output);
    require(!future && future.error().code == ErrorCode::invalid_argument && output == fixture.original[2],
            "an older epoch excludes newer coordinates and preserves the destination");
    success(file->read_snapshot_page(*current, {4, 2}, paged::PageKind::row, output));
    require(output == fixture.added[0], "current snapshot reads its checked successor image");

    const TestRoot third{3, 7, 7};
    const auto third_anchor = wire_anchor(fixture, third);
    const std::array<TestImage, 1> third_pages{root_set(fixture.identity, third, 5, 2)};
    const auto busy = file->commit(third_anchor, third_pages);
    require(!busy && busy.error().code == ErrorCode::busy && take(file->pin_root_epoch()) == current,
            "retained owners exhaust capacity without publishing the private target");
    require(
        rejects_without_diagnostic([&] { return file->commit(third_anchor, third_pages); }, ErrorCode::busy),
        "capacity rejection survives exhaustion of its diagnostic allocation");
    expect_pair(path, fixture.target_main(), {});
    old.reset();
    success(file->commit(third_anchor, third_pages));
    const auto latest = take(file->pin_root_epoch());
    require(latest->anchor() == third_anchor, "releasing the older snapshot lets the writer retry");

    file.reset();
    file = take(paged::File::open(path));
    const auto reopened = take(file->pin_root_epoch());
    require(reopened->anchor() == latest->anchor() && reopened != latest,
            "reopen issues a new scope even for the same file and generation");
    const auto foreign = file->read_snapshot_page(*latest, {4, 2}, paged::PageKind::row, output);
    require(!foreign && foreign.error().code == ErrorCode::invalid_argument && output == fixture.added[0],
            "a descriptor from an earlier file lifetime cannot authorize a read");
    success(file->read_snapshot_page(*reopened, {4, 2}, paged::PageKind::row, output));
    require(output == fixture.added[0], "reopened ownership reads the exact retained content");
}

/// Compare a direct private row fault with the ordinary snapshot copying path.
void owned_epoch_row_scratch(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto path = scratch.path("owned-row-scratch");
    const std::array bytes{std::byte{0x71}, std::byte{0x02}};
    const std::array records{paged::RowRecordImage{19, 1, bytes}};
    const auto identity = wire_identity(fixture.identity);
    auto old_pages = fixture.original;
    old_pages[2] = take(paged::encode_row_page({3, 1}, identity, 11, 2, records));
    const auto file = take(paged::File::create(path, identity));
    success(file->commit(wire_anchor(fixture, fixture.base), old_pages));
    const auto epoch = take(file->pin_root_epoch());
    success(file->commit(wire_anchor(fixture, fixture.target), fixture.added));
    TestImage copied{};
    success(file->read_snapshot_page(*epoch, {3, 1}, paged::PageKind::row, copied));
    const auto reference = take(paged::RowPageView::open(copied, {3, 1}, identity, 11, 2));
    TestImage direct{};
    const auto actual = take(file->read_snapshot_row_page(*epoch, {3, 1}, 11, 2, direct));
    const auto first = reference.record(1);
    const auto second = actual.record(1);
    require(copied == direct && first && second && first->row_id == second->row_id &&
                first->version == second->version && std::ranges::equal(first->bytes, second->bytes),
            "retained direct row view decodes the same record as the copy and check path");
    const auto bad_copy = paged::RowPageView::open(copied, {3, 1}, identity, 10, 2);
    const auto bad_direct = file->read_snapshot_row_page(*epoch, {3, 1}, 10, 2, direct);
    require(!bad_copy && !bad_direct && bad_copy.error().code == bad_direct.error().code &&
                bad_copy.error().message == bad_direct.error().message,
            "retained direct row view preserves the checked table diagnostic");
}

/// Compare native directory faults and traversal with the full copying reader.
void owned_epoch_directory_scratch(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto path = scratch.path("owned-directory-scratch");
    const auto identity = wire_identity(fixture.identity);
    constexpr TestRoot base{1, 7, 1};
    constexpr TestRoot target{2, 10, 10};
    const std::array bytes{std::byte{0x71}};
    const std::array records{paged::RowRecordImage{2, 1, bytes}, paged::RowRecordImage{3, 1, bytes}};
    const std::array left{paged::RowDirectoryEntry{1, 1, paged::RowTombstone{}},
                          paged::RowDirectoryEntry{2, 1, paged::RowRecordLocation{{3, 1}, 1}}};
    const std::array right{paged::RowDirectoryEntry{3, 1, paged::RowRecordLocation{{3, 1}, 2}}};
    const std::array children{paged::RowDirectoryChild{1, {4, 1}}, paged::RowDirectoryChild{3, {5, 1}}};
    const auto old_pages = std::array{
        root_set(fixture.identity, base, 2, 1),
        fixture.original[1],
        take(paged::encode_row_page({3, 1}, identity, 11, 2, records)),
        take(paged::encode_row_directory_leaf({4, 1}, identity, 11, left)),
        take(paged::encode_row_directory_leaf({5, 1}, identity, 11, right)),
        take(paged::encode_row_directory_branch({6, 1}, identity, 11, 1, children)),
        page(fixture.identity, static_cast<std::uint16_t>(paged::PageKind::row_directory), 7, 1, bytes)};
    auto file = take(paged::File::create(path, identity));
    success(file->commit(wire_anchor(fixture, base), old_pages));
    const auto epoch = take(file->pin_root_epoch());
    paged::RootSet roots{.generation = target.generation, .high_water = target.high_water, .catalog = {9, 2}};
    roots.credits[0] = 8;
    roots.credit_count = 1;
    const auto successor =
        std::array{page(fixture.identity, 2, 8, 2, {}), page(fixture.identity, 3, 9, 2, bytes),
                   take(paged::encode_root_set(wire_anchor(fixture, target), roots))};
    success(file->commit(wire_anchor(fixture, target), successor));
    const auto current = take(file->pin_root_epoch());

    TestImage copied;
    TestImage direct;
    const auto copy_view = [&](const paged::RootEpoch& owner, paged::PageRef ref,
                               std::uint64_t table) -> glifistore::Result<paged::RowDirectoryView> {
        if (auto loaded = file->read_snapshot_page(owner, ref, paged::PageKind::row_directory, copied);
            !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return paged::RowDirectoryView::open(copied, ref, owner.anchor().identity, table);
    };
    for (const auto ref : {paged::PageRef{4, 1}, paged::PageRef{5, 1}, paged::PageRef{6, 1}}) {
        const auto expected = take(copy_view(*epoch, ref, 11));
        const auto actual = take(file->read_snapshot_row_directory(*epoch, ref, 11, direct));
        require(direct == copied && actual.height() == expected.height() &&
                    actual.size() == expected.size() && actual.minimum() == expected.minimum() &&
                    actual.maximum_fence() == expected.maximum_fence(),
                "private directory fault matches the complete retained image and fences");
        for (std::size_t index = 0; index < actual.size(); ++index) {
            require(actual.entry(index) == expected.entry(index) &&
                        actual.child(index) == expected.child(index),
                    "checked native node preserves every decoded coordinate");
        }
    }
    const auto require_same_error = [&](const paged::RootEpoch& owner, paged::PageRef ref,
                                        std::uint64_t table, ErrorCode code) {
        const auto expected = copy_view(owner, ref, table);
        const auto actual = file->read_snapshot_row_directory(owner, ref, table, direct);
        require(!expected && !actual && expected.error().code == code && actual.error().code == code &&
                    actual.error().message == expected.error().message &&
                    actual.error().offset == expected.error().offset,
                "private directory faults preserve the first complete diagnostic");
    };
    require_same_error(*epoch, {4, 1}, 12, ErrorCode::corruption);
    require_same_error(*epoch, {4, 1}, 0, ErrorCode::invalid_argument);
    require_same_error(*epoch, {3, 1}, 0, ErrorCode::corruption);
    require_same_error(*epoch, {7, 1}, 11, ErrorCode::corruption);
    require_same_error(*epoch, {8, 2}, 11, ErrorCode::invalid_argument);
    require_same_error(*current, {8, 2}, 11, ErrorCode::corruption);

    const paged::TableDescriptor table{11, 2, 1, 3, glifistore::StorageMode::hybrid, {2, 1}, {6, 1}, {}, {}};
    std::vector<paged::PageRef> ordinary_requests;
    std::vector<paged::PageRef> native_requests;
    bool reject_right = false;
    const auto admit = [&](std::vector<paged::PageRef>& requests, paged::PageRef ref,
                           std::size_t extent) -> glifistore::Result<void> {
        require(extent == kPageBytes, "directory traversal charges a complete page");
        requests.push_back(ref);
        if (reject_right && ref == paged::PageRef{5, 1}) {
            return std::unexpected(
                glifistore::Error{ErrorCode::limit, "shared page allowance exhausted", 17});
        }
        return {};
    };
    const paged::RowDirectoryCursor::Reader reader =
        [&](paged::PageRef ref, paged::PageKind kind,
            std::span<std::byte> image) -> glifistore::Result<void> {
        if (auto charged = admit(ordinary_requests, ref, image.size()); !charged) {
            return charged;
        }
        return file->read_snapshot_page(*epoch, ref, kind, image);
    };
    const paged::RowDirectoryCursor::PageAdmission native_admission =
        [&](paged::PageRef ref, std::size_t extent) { return admit(native_requests, ref, extent); };
    for (const auto test_rejection : {false, true}) {
        reject_right = test_rejection;
        ordinary_requests.clear();
        native_requests.clear();
        auto ordinary = take(paged::RowDirectoryCursor::open(epoch, table, reader, {3, 3}));
        auto native =
            take(paged::RowDirectoryCursor::open_native(epoch, table, *file, native_admission, {3, 3}));
        require(take(ordinary.next()) == left.back() && take(native.next()) == left.back() &&
                    native_requests == ordinary_requests && native_requests.size() == 2,
                "first live locator settles after the root and left leaf with the tombstone charged");
        const auto expected = ordinary.next();
        const auto actual = native.next();
        require(native_requests == ordinary_requests && native_requests.size() == 3,
                "both bindings request the right leaf only after advancing");
        if (reject_right) {
            require(!expected && !actual && expected.error().code == ErrorCode::limit &&
                        actual.error().code == expected.error().code &&
                        actual.error().message == expected.error().message && actual.error().offset == 17,
                    "shared allowance rejection precedes native page read");
            const auto closed = native.next();
            require(!closed && closed.error().code == ErrorCode::closed, "failed native cursor closes");
        } else {
            require(expected && actual && *expected == right.front() && *actual == *expected &&
                        !take(ordinary.next()) && !take(native.next()),
                    "both bindings finish at the exact page and row limits");
        }
    }

    file.reset();
    auto damaged = read_file(path);
    damaged[kDataStart + 3 * kPageBytes + kPageHeaderBytes] ^= std::byte{1};
    write_file(path, damaged);
    file = take(paged::File::open(path));
    const auto reopened = take(file->pin_root_epoch());
    require_same_error(*epoch, {4, 1}, 11, ErrorCode::invalid_argument);
    require_same_error(*reopened, {4, 1}, 0, ErrorCode::corruption);
}

/// Checks that the replaced page misses while the new resident is pinned.
void cached_page_pins(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto path = scratch.path("bounded-clean-cache");
    const auto original = fixture.base_main();
    write_file(path, original);

    const auto invalid = paged::File::open(path, {.cache_frames = 0});
    require(!invalid && invalid.error().code == ErrorCode::invalid_argument && read_file(path) == original &&
                !std::filesystem::exists(wal_path(path)),
            "invalid cache configuration rejects before touching either file");

    auto file = take(paged::File::open(path, {.cache_frames = 1, .cache_pins = 2}));
    auto first = std::optional{take(file->pin_page({3, 1}, paged::PageKind::row))};
    require(std::ranges::equal(first->bytes(), fixture.original[2]), "miss pins a complete checked image");
    success(file->commit(wire_anchor(fixture, fixture.target), fixture.added));

    const auto wrong = file->pin_page({3, 1}, paged::PageKind::catalog);
    require(!wrong && wrong.error().code == ErrorCode::corruption, "hit checks the requested role");

    auto duplicate = std::optional{take(file->pin_page({3, 1}, paged::PageKind::row))};
    require(first->bytes().data() == duplicate->bytes().data(),
            "the previous incarnation stays resident across an append commit");
    const auto pin_limit = file->pin_page({3, 1}, paged::PageKind::row);
    require(!pin_limit && pin_limit.error().code == ErrorCode::busy,
            "a hit counts against the live pin limit");

    std::barrier release_start(2);
    std::jthread release_elsewhere([&release_start, pin = std::move(duplicate)]() mutable {
        release_start.arrive_and_wait();
        pin.reset();
    });
    release_start.arrive_and_wait();
    {
        const auto concurrent = file->pin_page({3, 1}, paged::PageKind::row);
        require(concurrent ? concurrent->bytes().data() == first->bytes().data()
                           : concurrent.error().code == ErrorCode::busy,
                "admission during concurrent release pins the same image or observes exhaustion");
    }
    release_elsewhere.join();
    // C.64: optional move preserves engagement and the moved pin has an empty view.
    // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    require(duplicate->bytes().empty(), "moving a pin clears its borrowed view");

    const auto pinned_frame = file->pin_page({4, 2}, paged::PageKind::row);
    require(!pinned_frame && pinned_frame.error().code == ErrorCode::busy,
            "a miss with a spare pin but all frames pinned returns busy");
    {
        const auto restored = take(file->pin_page({3, 1}, paged::PageKind::row));
        require(restored.bytes().data() == first->bytes().data(),
                "the pin released by the other thread returns admission to this owner");
    }
    first.reset();

    const auto stale = file->pin_page({3, 2}, paged::PageKind::row);
    require(!stale && stale.error().code == ErrorCode::corruption,
            "a mismatched birth cannot use a cached ID");
    {
        const auto retry = take(file->pin_page({3, 1}, paged::PageKind::row));
        require(std::ranges::equal(retry.bytes(), fixture.original[2]),
                "failed staging leaves the old image usable");
    }
    auto next = take(file->pin_page({4, 2}, paged::PageKind::row));
    auto same = take(file->pin_page({4, 2}, paged::PageKind::row));
    require(next.bytes().data() == same.bytes().data(), "successful replacement becomes a cache hit");
    next = std::move(same);
    // C.64: PagePin move assignment transfers the image owner and leaves an empty source view.
    // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    require(same.bytes().empty(), "move assignment leaves one live pin");
    const auto evicted = file->pin_page({3, 1}, paged::PageKind::row);
    require(!evicted && evicted.error().code == ErrorCode::busy,
            "the replaced page misses while the new resident is pinned");

    file.reset();
    require(std::ranges::equal(next.bytes(), fixture.added[0]),
            "pin retains validated bytes after File closes");
    expect_pair(path, fixture.target_main(), {});
}

/// Checks diagnostic and staging failures on an ordinary committed file.
void cached_page_allocation_failure(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto path = scratch.path("clean-cache-exhaustion");
    auto file = take(
        paged::File::create(path, wire_identity(fixture.identity), {.cache_frames = 1, .cache_pins = 2}));
    success(file->commit(wire_anchor(fixture, fixture.base), fixture.original));
    success(file->commit(wire_anchor(fixture, fixture.target), fixture.added));
    using enum paged::PageKind;
    auto output = fixture.original[0];
    require(rejects_without_diagnostic([&] { return file->pin_page({0, 1}, row); },
                                       ErrorCode::invalid_argument) &&
                rejects_without_diagnostic([&] { return file->read_page({0, 1}, row, output); },
                                           ErrorCode::invalid_argument) &&
                output == fixture.original[0] &&
                rejects_without_diagnostic([&] { return file->pin_page({3, 1}, row); }, ErrorCode::limit),
            "exhaustion preserves read and pin preflight rejection and first staging failure");
    {
        const auto first = take(file->pin_page({3, 1}, row));
        require(rejects_without_diagnostic([&] { return file->pin_page({3, 1}, catalog); },
                                           ErrorCode::corruption) &&
                    rejects_without_diagnostic([&] { return file->pin_page({4, 2}, row); }, ErrorCode::busy),
                "exhaustion preserves cache-hit role and pinned-frame rejection");
        const auto duplicate = take(file->pin_page({3, 1}, row));
        require(rejects_without_diagnostic([&] { return file->pin_page({3, 1}, row); }, ErrorCode::busy) &&
                    first.bytes().data() == duplicate.bytes().data(),
                "pin budget rejection preserves both issued pins");
    }
    require(rejects_without_diagnostic([&] { return file->pin_page({4, 2}, catalog); }, ErrorCode::corruption,
                                       1) &&
                rejects_without_diagnostic([&] { return file->pin_page({4, 2}, row); }, ErrorCode::limit, 1),
            "role rejection and cache-node allocation failure survive exhaustion on a checked miss");
    {
        const auto retained = [&] {
            const glifistore::test::AllocationFailure exhausted;
            return file->pin_page({3, 1}, row);
        }();
        require(retained && std::ranges::equal(retained->bytes(), fixture.original[2]),
                "failed misses preserve the old resident as an allocation-free hit");
    }
    const auto recovered = take(file->pin_page({4, 2}, row));
    require(std::ranges::equal(recovered.bytes(), fixture.added[0]),
            "the rejected miss succeeds once allocation is available");
    expect_pair(path, fixture.target_main(), {});
}

/// Checks that indexed cache returns the checked page bytes.
void indexed_cache_eviction(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto path = scratch.path("indexed-clean-cache");
    const TestRoot root{2, 20, 1};
    std::vector<TestImage> pages;
    pages.push_back(root_set(fixture.identity, root, 2, 2));
    pages.push_back(page(fixture.identity, std::to_underlying(paged::PageKind::catalog), 2, 2, {}));
    for (std::uint64_t id = 3; id <= root.high_water; ++id) {
        pages.push_back(page(fixture.identity, std::to_underlying(paged::PageKind::row), id, 2, {}));
    }
    const auto original = checkpoint(fixture.identity, root, pages);
    write_file(path, original);
    auto file = take(paged::File::open(path, {.cache_frames = 17, .cache_pins = 18}));
    std::vector<std::optional<paged::PagePin>> residents;
    for (std::uint64_t id = 3; id < root.high_water; ++id) {
        residents.emplace_back(take(file->pin_page({id, 2}, paged::PageKind::row)));
    }
    residents[0].reset();
    residents[1].reset();
    {
        const auto recent = take(file->pin_page({3, 2}, paged::PageKind::row));
        require(std::ranges::equal(recent.bytes(), pages[2]), "a hit moves the oldest unpinned frame");
    }
    const auto wrong_role = file->pin_page({4, 2}, paged::PageKind::catalog);
    require(!wrong_role && wrong_role.error().code == ErrorCode::corruption,
            "wrong role does not move the remaining oldest frame");
    const auto wrong_birth = file->pin_page({20, 1}, paged::PageKind::row);
    require(!wrong_birth && wrong_birth.error().code == ErrorCode::corruption,
            "failed staging leaves the selected victim resident");
    const auto newest = take(file->pin_page({20, 2}, paged::PageKind::row));
    const auto recent = take(file->pin_page({3, 2}, paged::PageKind::row));
    const auto evicted = file->pin_page({4, 2}, paged::PageKind::row);
    require(!evicted && evicted.error().code == ErrorCode::busy,
            "the successful addition replaced the oldest unpinned resident");
    require(std::ranges::equal(newest.bytes(), pages[19]) && std::ranges::equal(recent.bytes(), pages[2]),
            "indexed cache returns the checked page bytes");
    expect_pair(path, original, {});
}

/// Checks that a second open reports busy while the first owner remains valid.
void namespace_and_exclusive_open(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto identity = wire_identity(fixture.identity);
    const auto base = fixture.base_main();
    const auto existing = scratch.path("existing-main-only");
    const auto staged = existing.parent_path() / (".glifistore-paged-stage-" + std::to_string(identity.low) +
                                                  "-" + std::to_string(identity.high));
    {
        const Scratch isolated;
        const auto target = isolated.root.path() / staged.filename();
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        struct FirstAnchorCut {
            const std::filesystem::path& target;
            bool fired = false;
            bool wrote_target = false;

            static fault::Decision observe(void* context, const fault::Event& event) noexcept {
                auto& cut = *static_cast<FirstAnchorCut*>(context);
                if (!cut.fired && event.operation == fault::Operation::write &&
                    event.boundary == fault::Boundary::before) {
                    cut.fired = true;
                    cut.wrote_target = event.path == cut.target;
                    return {fault::Effect::fail_io};
                }
                return {};
            }
        } cut{target};

        fault::Observer observer{&cut, FirstAnchorCut::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto rejected = paged::File::create(target, identity);
            require(cut.fired && !cut.wrote_target && !rejected && rejected.error().code == ErrorCode::io,
                    "the first private anchor must never be written through the requested name");
        }
        require(std::filesystem::is_empty(isolated.root.path()),
                "a rejected first anchor leaves the requested namespace vacant");
#endif
        {
            const auto created = take(paged::File::create(target, identity));
            require(take(created->anchor()).generation == 0 && read_file(wal_path(target)).empty(),
                    "a stage-shaped destination publishes two anchors and its own empty WAL");
        }
        const auto reopened = take(paged::File::open(target));
        require(take(reopened->anchor()).identity == identity,
                "the private name cleanup retains the installed stage-shaped database");
    }

    write_file(existing, base);
    const auto conflict = paged::File::create(existing, identity);
    require(!conflict && conflict.error().code == ErrorCode::conflict && read_file(existing) == base &&
                !std::filesystem::exists(wal_path(existing)) && !std::filesystem::exists(staged),
            "no-replace install preserves the existing main and removes its own stage");

    const auto long_name = scratch.path(std::string(220, 'x'));
    const auto long_file = take(paged::File::create(long_name, identity));
    require(take(long_file->anchor()).generation == 0 && !std::filesystem::exists(staged),
            "staging admits a long main basename whose WAL name fits");

    const auto reserved = scratch.path("reserved-stage");
    const std::vector sentinel{std::byte{0xab}, std::byte{0x32}};
    write_file(staged, sentinel);
    const auto reserved_create = paged::File::create(reserved, identity);
    require(!reserved_create && reserved_create.error().code == ErrorCode::busy &&
                read_file(staged) == sentinel && !std::filesystem::exists(reserved) &&
                !std::filesystem::exists(wal_path(reserved)),
            "create leaves another owner's staging file untouched");

    const auto exclusive = scratch.path("exclusive-open");
    write_file(exclusive, base);
    write_file(wal_path(exclusive), {});
    {
        const auto first = take(paged::File::open(exclusive));
        const auto second = paged::File::open(exclusive);
        require(!second && second.error().code == ErrorCode::busy &&
                    take(first->anchor()) == wire_anchor(fixture, fixture.base),
                "a second open reports busy while the first owner remains valid");
    }
    expect_pair(exclusive, base, {});
}

/// Opens, creates and recovers only through the disposition reported by the native owner.
void open_or_create_admission(const RecoveryFixture& fixture) {
    const Scratch scratch;
    const auto identity = wire_identity(fixture.identity);
    const paged::Identity other{identity.low ^ 1U, identity.high};
    const paged::Limits limits{
        .main_bytes = 8 * kPageBytes, .wal_bytes = 4 * kPageBytes, .cache_frames = 2, .cache_pins = 3};
    const auto fresh = scratch.path("open-or-create");
    const auto missing = paged::File::open(fresh);
    require(!missing && missing.error().code == ErrorCode::io && !std::filesystem::exists(fresh) &&
                !std::filesystem::exists(wal_path(fresh)),
            "existing-only admission preserves an absent namespace");
    const auto invalid = paged::File::open_or_create(fresh, identity, {.cache_frames = 0});
    require(!invalid && invalid.error().code == ErrorCode::invalid_argument &&
                !std::filesystem::exists(fresh) && !std::filesystem::exists(wal_path(fresh)),
            "invalid creation limits preserve an absent namespace");
    {
        const auto created = take(paged::File::open_or_create(fresh, identity, limits));
        const TestRoot initial{0, 0, 0};
        const auto admitted = created->limits();
        require(take(created->anchor()) == wire_anchor(fixture, initial) &&
                    admitted.main_bytes == limits.main_bytes && admitted.wal_bytes == limits.wal_bytes &&
                    admitted.cache_frames == limits.cache_frames && admitted.cache_pins == limits.cache_pins,
                "creation installs the requested identity and retains admitted owner limits");
        expect_pair(fresh, checkpoint(fixture.identity, initial, {}), {});
        const auto busy = paged::File::open_or_create(fresh, other);
        require(!busy && busy.error().code == ErrorCode::busy,
                "a locked main never falls through to creation");
        success(created->commit(wire_anchor(fixture, fixture.base), fixture.original));
    }
    expect_pair(fresh, fixture.base_main(), {});
    write_file(wal_path(fresh), fixture.complete_wal());
    {
        const auto reopened = take(paged::File::open_or_create(fresh, other, limits));
        require(take(reopened->anchor()) == wire_anchor(fixture, fixture.target),
                "existing-file recovery retains the durable identity and replays its WAL");
    }
    expect_pair(fresh, fixture.target_main(), {});

    // Independent, checksummed generation-zero roots of the preceding file format.
    TestImage prior_root{};
    store_text(prior_root, "GLIFR002");
    store(prior_root, 8, 2, 4);
    store(prior_root, 12, kPageBytes, 4);
    store(prior_root, 24, kDataStart);
    std::ranges::copy(fixture.identity, prior_root.begin() + 48);
    store(prior_root, 44, checksum(prior_root), 4);
    std::vector<std::byte> prior(prior_root.begin(), prior_root.end());
    prior.insert(prior.end(), prior_root.begin(), prior_root.end());
    const auto incompatible = scratch.path("open-or-create-incompatible");
    write_file(incompatible, prior);
    const auto rejected_main = paged::File::open_or_create(incompatible, other);
    require(!rejected_main && rejected_main.error().code == ErrorCode::corruption &&
                rejected_main.error().message == "paged main has no valid anchor" &&
                read_file(incompatible) == prior && !std::filesystem::exists(wal_path(incompatible)),
            "a non-V3 main leaves both its bytes and absent WAL unchanged");

    const std::vector sentinel{std::byte{0xab}, std::byte{0x32}};
    write_file(wal_path(incompatible), sentinel);
    const auto rejected_pair = paged::File::open_or_create(incompatible, other);
    require(!rejected_pair && rejected_pair.error().code == ErrorCode::corruption &&
                rejected_pair.error().message == rejected_main.error().message,
            "an incompatible main is rejected before examining a sidecar");
    expect_pair(incompatible, prior, sentinel);

    const auto orphan = scratch.path("open-or-create-orphan-wal");
    write_file(wal_path(orphan), sentinel);
    const auto rejected_wal = paged::File::open_or_create(orphan, identity);
    require(!rejected_wal && rejected_wal.error().code == ErrorCode::conflict &&
                !std::filesystem::exists(orphan) && read_file(wal_path(orphan)) == sentinel,
            "an absent main does not authorize replacing an existing WAL");
}

/// Contending creators can install only one identity under one live owner.
void competing_open_or_create(const RecoveryFixture& fixture) {
    const Scratch scratch;
    const auto path = scratch.path("competing-open-or-create");
    auto other_bytes = fixture.identity;
    other_bytes.front() ^= std::byte{1};
    const auto identity = wire_identity(fixture.identity);
    const auto other = wire_identity(other_bytes);
    std::barrier start(2);
    glifistore::Result<std::unique_ptr<paged::File>> concurrent;
    std::jthread contender([&] {
        start.arrive_and_wait();
        concurrent = paged::File::open_or_create(path, other);
    });
    start.arrive_and_wait();
    const auto current = paged::File::open_or_create(path, identity);
    contender.join();
    require(current.has_value() != concurrent.has_value(), "one contending creator acquires the owner");
    const auto& rejection = current ? concurrent.error() : current.error();
    require(rejection.code == ErrorCode::busy || rejection.code == ErrorCode::conflict,
            "the other contender receives a checked contention or namespace rejection");
    const auto& file = current ? **current : **concurrent;
    const auto& installed = current ? fixture.identity : other_bytes;
    const TestRoot initial{0, 0, 0};
    require(take(file.anchor()).identity == wire_identity(installed),
            "the live owner retains the identity that it installed");
    expect_pair(path, checkpoint(installed, initial, {}), {});
}

/// Checks that a second main must not admit a WAL owned through an alias.
void exclusive_wal_open(const Scratch& scratch) {
    const auto first_path = scratch.path("primary-wal-owner-paged");
    const auto second_path = scratch.path("aliased-wal-owner-paged");
    auto first = take(paged::File::create(first_path, {31, 41}));
    take(paged::File::create(second_path, {59, 26})).reset();
    const auto first_main = read_file(first_path);
    const auto second_main = read_file(second_path);
    require(std::filesystem::remove(wal_path(second_path)), "remove owned WAL fixture");
    std::filesystem::create_hard_link(wal_path(first_path), wal_path(second_path));

    const auto contender = paged::File::open(second_path);
    require(!contender && contender.error().code == ErrorCode::busy,
            "a second main must not admit a WAL owned through an alias");
    expect_pair(first_path, first_main, {});
    expect_pair(second_path, second_main, {});
    first.reset();
    const auto next = take(paged::File::open(second_path));
    require(take(next->anchor()).identity == paged::Identity{59, 26},
            "released WAL is available to the contending owner");
    expect_pair(first_path, first_main, {});
    expect_pair(second_path, second_main, {});
    std::cout << "Paged WAL ownership admission preserves a shared empty sidecar\n";
}

/// Exercises each incomplete WAL prefix before checking complete replay.
void recover_prefix_and_replay(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto base = fixture.base_main();
    const auto target = fixture.target_main();
    const auto wal = fixture.complete_wal();
    const auto pre_footer = scratch.path("pre-footer");
    write_file(pre_footer, base);
    write_file(wal_path(pre_footer), std::span(wal).first(wal.size() - kFooterBytes));
    expect_ready(pre_footer, fixture, fixture.base, base);

    const auto short_header = scratch.path("short-header");
    write_file(short_header, base);
    write_file(wal_path(short_header), std::span(wal).first(79));
    expect_ready(short_header, fixture, fixture.base, base);

    const auto torn_data = scratch.path("torn-data");
    // Keep both base anchors while only the first data-page prefix reached main.
    const auto prefix = std::span(target).first(base.size() + 23);
    auto torn_main = std::vector(prefix.begin(), prefix.end());
    std::ranges::copy(std::span(base).first(kDataStart), torn_main.begin());
    write_file(torn_data, torn_main);
    write_file(wal_path(torn_data), wal);
    expect_ready(torn_data, fixture, fixture.target, target);

    const auto torn_anchor = scratch.path("torn-anchor");
    auto half_anchor = target;
    std::ranges::copy(std::span(base).subspan(51, kDataStart - 51), half_anchor.begin() + 51);
    write_file(torn_anchor, half_anchor);
    write_file(wal_path(torn_anchor), wal);
    expect_ready(torn_anchor, fixture, fixture.target, target);

    const auto one_target = scratch.path("one-target-anchor");
    auto partial_second = target;
    std::ranges::copy(std::span(base).subspan(kPageBytes + 51, kPageBytes - 51),
                      partial_second.begin() + kPageBytes + 51);
    write_file(one_target, partial_second);
    write_file(wal_path(one_target), wal);
    expect_ready(one_target, fixture, fixture.target, target);

    const auto already_applied = scratch.path("already-applied");
    write_file(already_applied, target);
    write_file(wal_path(already_applied), wal);
    expect_ready(already_applied, fixture, fixture.target, target);
    expect_ready(already_applied, fixture, fixture.target, target);

    const auto retained_catalog = scratch.path("retained-catalog");
    const auto catalog_ref = paged::PageRef{2, 1};
    auto replacement = fixture.added;
    replacement[2] = root_set(fixture.identity, fixture.target, catalog_ref.id, catalog_ref.birth);
    auto with_old_catalog = target;
    std::ranges::copy(replacement[2], with_old_catalog.end() - static_cast<std::ptrdiff_t>(kPageBytes));
    write_file(retained_catalog, base);
    write_file(wal_path(retained_catalog), redo(fixture.identity, fixture.base, fixture.target, replacement));
    expect_ready(retained_catalog, fixture, fixture.target, with_old_catalog, catalog_ref);

    const auto middle_root = scratch.path("middle-root");
    const TestRoot middle{2, 6, 5};
    const std::array middle_frames{fixture.added[0], root_set(fixture.identity, middle, 6, 2),
                                   page(fixture.identity, 3, 6, 2, std::array{std::byte{0x55}})};
    const std::array middle_pages{fixture.original[0], fixture.original[1], fixture.original[2],
                                  middle_frames[0],    middle_frames[1],    middle_frames[2]};
    write_file(middle_root, base);
    write_file(wal_path(middle_root), redo(fixture.identity, fixture.base, middle, middle_frames));
    expect_ready(middle_root, fixture, middle, checkpoint(fixture.identity, middle, middle_pages), {6, 2});
}

/// Checks cross-group frame ordering and rejects a damaged final frame before mutation.
void inspection_groups_preserve_order(const Scratch& scratch, const RecoveryFixture& fixture) {
    constexpr TestRoot target{2, 12, 12};
    std::array<TestImage, 9> added{};
    for (std::size_t index = 0; index + 2 < added.size(); ++index) {
        added[index] = page(fixture.identity, 7, fixture.base.high_water + index + 1, target.generation,
                            std::array{static_cast<std::byte>(index)});
    }
    added[7] = page(fixture.identity, 3, 11, target.generation, {});
    added[8] = root_set(fixture.identity, target, 11, target.generation);
    auto all_pages = std::vector<TestImage>(fixture.original.begin(), fixture.original.end());
    all_pages.insert(all_pages.end(), added.begin(), added.end());
    const auto base = fixture.base_main();
    const auto archive = redo(fixture.identity, fixture.base, target, added);
    const auto path = scratch.path("grouped-inspection");

    write_file(path, base);
    auto damaged_tail = archive;
    damaged_tail[kWalHeaderBytes + 8 * kFrameBytes + kFramePrefixBytes + kPageHeaderBytes] ^= std::byte{1};
    write_file(wal_path(path), damaged_tail);
    const auto damaged = paged::File::open(path);
    require(!damaged && damaged.error().code == ErrorCode::corruption &&
                damaged.error().message == "invalid paged WAL frame prefix or checksum",
            "a damaged final frame rejects before replay writes");
    expect_pair(path, base, damaged_tail);

    auto repeated = added;
    repeated[4] = repeated[3];
    const auto duplicate = redo(fixture.identity, fixture.base, target, repeated);
    write_file(wal_path(path), duplicate);
    const auto unordered = paged::File::open(path);
    require(!unordered && unordered.error().code == ErrorCode::corruption &&
                unordered.error().message == "paged WAL frames are not strictly ordered",
            "strict frame order crosses inspection group boundaries");
    expect_pair(path, base, duplicate);

    write_file(wal_path(path), archive);
    expect_ready(path, fixture, target, checkpoint(fixture.identity, target, all_pages), {11, 2});
}

/// Builds a root set carrying the fixture’s explicit reserved-page credits.
TestImage credit_root(TestIdentity identity, TestRoot root, paged::PageRef catalog,
                      std::span<const std::uint64_t> credits, paged::PageRef previous = {}) {
    paged::RootSet roots{.generation = root.generation, .high_water = root.high_water, .catalog = catalog};
    roots.credit_count = credits.size();
    roots.previous_root = previous;
    std::ranges::copy(credits, roots.credits.begin());
    return take(paged::encode_root_set(
        {root.generation, root.high_water, wire_identity(identity), {root.root, root.generation}}, roots));
}

struct CreditFixture {
    TestIdentity identity{std::byte{0x49}, std::byte{0x57}};
    TestRoot base{1, 4, 4};
    TestRoot target{2, 6, 6};
    std::array<TestImage, 4> base_pages{
        page(identity, 3, 1, 1, std::array{std::byte{0x81}}), page(identity, 2, 2, 1, {}),
        page(identity, 2, 3, 1, {}), credit_root(identity, base, {1, 1}, std::array<std::uint64_t, 2>{2, 3})};
    std::array<TestImage, 3> target_frames{
        page(identity, 3, 2, 2, std::array{std::byte{0x75}}), page(identity, 2, 5, 2, {}),
        credit_root(identity, target, {2, 2}, std::array<std::uint64_t, 2>{3, 5})};

    /// Binds the fixture checkpoint and identity to an admitted anchor shape.
    [[nodiscard]] paged::Anchor as_anchor(TestRoot root) const {
        return {root.generation, root.high_water, wire_identity(identity), {root.root, root.generation}};
    }

    /// Builds the complete main-file image for the base checkpoint.
    [[nodiscard]] std::vector<std::byte> base_main() const {
        return checkpoint(identity, base, base_pages);
    }

    /// Builds the complete main-file image for the target checkpoint.
    [[nodiscard]] std::vector<std::byte> target_main() const {
        return checkpoint(identity, target,
                          std::array{base_pages[0], target_frames[0], base_pages[2], base_pages[3],
                                     target_frames[1], target_frames[2]});
    }
};

/// Checks reserve-credit admission, page reuse and exact bytes across reopen.
void durable_reserve_credits(const Scratch& scratch) {
    const CreditFixture fixture;
    const auto path = scratch.path("reserve-credit-lifecycle");
    auto file = take(paged::File::create(path, wire_identity(fixture.identity)));
    success(file->commit(fixture.as_anchor(fixture.base), fixture.base_pages));
    expect_pair(path, fixture.base_main(), {});
    const auto old_root = take(file->pin_root_epoch());
    auto reserve_pin = take(file->pin_page({2, 1}, paged::PageKind::reserve));
    auto output = fixture.base_pages[0];
    require(rejects_without_diagnostic([&] { return file->pin_page({2, 1}, paged::PageKind::catalog); },
                                       ErrorCode::corruption) &&
                rejects_without_diagnostic(
                    [&] { return file->read_page({2, 1}, paged::PageKind::catalog, output); },
                    ErrorCode::corruption) &&
                output == fixture.base_pages[0],
            "exhaustion preserves the Reserve content rejection");

    auto invalid = fixture.target_frames;
    invalid[2] = credit_root(fixture.identity, fixture.target, {2, 2}, std::array<std::uint64_t, 1>{5});
    require(!file->commit(fixture.as_anchor(fixture.target), invalid),
            "an unconsumed credit cannot disappear");
    expect_pair(path, fixture.base_main(), {});
    invalid[2] = credit_root(fixture.identity, fixture.target, {2, 1}, std::array<std::uint64_t, 2>{3, 5});
    require(!file->commit(fixture.as_anchor(fixture.target), invalid),
            "stale credit birth cannot bind target");
    expect_pair(path, fixture.base_main(), {});

    success(file->commit(fixture.as_anchor(fixture.target), fixture.target_frames));
    expect_pair(path, fixture.target_main(), {});
    require(!file->pin_page({2, 1}, paged::PageKind::reserve) &&
                std::ranges::equal(reserve_pin.bytes(), fixture.base_pages[1]),
            "an older pin keeps its bytes while a stale ref cannot be reacquired");
    const auto live = take(file->pin_page({2, 2}, paged::PageKind::catalog));
    require(std::ranges::equal(live.bytes(), fixture.target_frames[0]), "reused page has exact new bytes");
    const auto old_credit = file->read_snapshot_page(*old_root, {2, 1}, paged::PageKind::catalog, output);
    require(!old_credit && old_credit.error().code == ErrorCode::corruption &&
                old_credit.error().message == "paged content cannot reference a Reserve credit" &&
                output == fixture.base_pages[0],
            "old content authorization checks the retained credits even after address reuse");
    const auto current_root = take(file->pin_root_epoch());
    success(file->read_snapshot_page(*current_root, {2, 2}, paged::PageKind::catalog, output));
    require(output == fixture.target_frames[0], "new root authorizes the checked replacement");

    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.as_anchor(fixture.target), "reopen exact reserved generation");
    const TestRoot same_extent{3, 6, 3};
    const std::array<TestImage, 1> next{
        credit_root(fixture.identity, same_extent, {2, 2}, std::array<std::uint64_t, 1>{5})};
    success(file->commit(fixture.as_anchor(same_extent), next));
    const auto roots = take(file->root_set());
    require(roots.credit_count == 1 && roots.credits[0] == 5 && roots.catalog == paged::PageRef{2, 2} &&
                take(file->anchor()) == fixture.as_anchor(same_extent),
            "a reserved address can become the target root without extending the file");
    file.reset();
    require(take(take(paged::File::open(path))->anchor()) == fixture.as_anchor(same_extent),
            "reopen after a commit with no tail");

    const auto corrupt = scratch.path("retained-reserve-corruption");
    auto base = fixture.base_main();
    base[kDataStart + 2 * kPageBytes + 44] ^= std::byte{1};
    const auto wal = redo(fixture.identity, fixture.base, fixture.target, fixture.target_frames);
    write_file(corrupt, base);
    write_file(wal_path(corrupt), wal);
    const auto rejected = paged::File::open(corrupt);
    require(!rejected && rejected.error().code == ErrorCode::corruption,
            "validate retained Reserve before I/O");
    expect_pair(corrupt, base, wal);
}

/// Checks interleaved credit subtraction and replay across partially installed old frames.
void interleaved_reserve_credits(const Scratch& scratch) {
    const TestIdentity identity{std::byte{0x6a}, std::byte{0x41}};
    const TestRoot base{1, 8, 8};
    const TestRoot target{2, 11, 11};
    const auto anchor = [&](TestRoot root) {
        return paged::Anchor{
            root.generation, root.high_water, wire_identity(identity), {root.root, root.generation}};
    };
    std::array<TestImage, 8> base_pages;
    base_pages.front() = page(identity, 3, 1, 1, {});
    for (std::size_t id = 2; id <= 7; ++id) {
        base_pages[id - 1] = page(identity, 2, id, 1, {});
    }
    constexpr std::array<std::uint64_t, 6> initial{2, 3, 4, 5, 6, 7};
    constexpr std::array<std::uint64_t, 5> next{2, 4, 6, 9, 10};
    base_pages.back() = credit_root(identity, base, {1, 1}, initial);
    const std::array frames{page(identity, 7, 3, 2, {}),  page(identity, 7, 5, 2, {}),
                            page(identity, 3, 7, 2, {}),  page(identity, 2, 9, 2, {}),
                            page(identity, 2, 10, 2, {}), credit_root(identity, target, {7, 2}, next)};
    const auto before = checkpoint(identity, base, base_pages);
    const std::array installed{base_pages[0], base_pages[1], frames[0], base_pages[3],
                               frames[1],     base_pages[5], frames[2], base_pages[7],
                               frames[3],     frames[4],     frames[5]};
    const auto after = checkpoint(identity, target, installed);

    const auto path = scratch.path("interleaved-credits");
    auto file = take(paged::File::create(path, wire_identity(identity)));
    success(file->commit(anchor(base), base_pages));
    auto invalid = frames;
    constexpr std::array<std::uint64_t, 5> wrong{2, 3, 6, 9, 10};
    invalid.back() = credit_root(identity, target, {7, 2}, wrong);
    const auto rejected = file->commit(anchor(target), invalid);
    require(!rejected && rejected.error().code == ErrorCode::invalid_argument &&
                rejected.error().message == "paged target credits differ from the checked Reserve frames",
            "credit membership mismatch rejects even with exact cardinality");
    expect_pair(path, before, {});
    success(file->commit(anchor(target), frames));
    expect_pair(path, after, {});
    file.reset();

    auto interrupted = before;
    std::ranges::copy(std::span{frames[0]}.first(133), interrupted.begin() + kDataStart + 2 * kPageBytes);
    std::ranges::copy(frames[1], interrupted.begin() + kDataStart + 4 * kPageBytes);
    write_file(path, interrupted);
    write_file(wal_path(path), redo(identity, base, target, frames));
    file = take(paged::File::open(path));
    const auto roots = take(file->root_set());
    require(take(file->anchor()) == anchor(target) && roots.credit_count == next.size() &&
                std::ranges::equal(std::span{roots.credits}.first(next.size()), next),
            "redo preserves the exact retained and fresh credit order");
    expect_pair(path, after, {});
}

/// Checks committed archive admission errors preserve both files byte for byte.
struct RetiredRootFixture {
    TestIdentity identity{std::byte{0x41}, std::byte{0x73}};
    TestRoot first{1, 1, 1};
    TestRoot base{2, 3, 3};
    TestRoot target{3, 3, 1};
    std::array<TestImage, 3> original{
        root_set(identity, first, 0, 0),
        page(identity, 7, 2, base.generation, {}),
        root_set(identity, base, 0, 0, {}, {first.root, first.generation}),
    };
    std::array<TestImage, 1> successor{root_set(identity, target, 0, 0, {}, {base.root, base.generation})};

    [[nodiscard]] paged::Anchor descriptor(TestRoot root) const {
        return {root.generation,
                root.high_water,
                {load(identity, 0), load(identity, 8)},
                {root.root, root.generation}};
    }

    [[nodiscard]] std::vector<std::byte> target_main() const {
        auto pages = original;
        pages.front() = successor.front();
        return checkpoint(identity, target, pages);
    }
};

/// Proves that old owners block address reuse and that a live reuse retains the base RootSet image.
void reuse_retired_root(const Scratch& scratch) {
    const RetiredRootFixture fixture;
    const auto path = scratch.path("retired-root-live");
    const auto base = fixture.descriptor(fixture.base);
    const auto target = fixture.descriptor(fixture.target);
    auto file = take(paged::File::create(path, base.identity));
    success(file->commit(fixture.descriptor(fixture.first), std::span{fixture.original}.first<1>()));
    auto historical = take(file->pin_root_epoch());
    success(file->commit(base, std::span{fixture.original}.subspan<1>()));
    const auto unmodified = checkpoint(fixture.identity, fixture.base, fixture.original);
    require(!file->reusable_root_destination(), "previous RootSet epoch is still owned");
    TestImage historical_bytes{};
    success(file->read_snapshot_page(*historical, historical->anchor().root, paged::PageKind::root_set,
                                     historical_bytes));
    require(historical_bytes == fixture.original.front(), "old epoch retains its exact RootSet");
    auto current = take(file->pin_root_epoch());
    const auto own_only = file->read_snapshot_page(*current, historical->anchor().root,
                                                   paged::PageKind::root_set, historical_bytes);
    require(!own_only && own_only.error().code == ErrorCode::invalid_argument &&
                historical_bytes == fixture.original.front(),
            "a snapshot cannot use its predecessor witness as a RootSet read authority");
    const auto blocked_epoch = file->commit(target, fixture.successor);
    require(!blocked_epoch && blocked_epoch.error().code == ErrorCode::busy,
            "live historical epoch blocks publication before arm");
    historical.reset();
    {
        const auto first_pin =
            take(file->pin_page(fixture.descriptor(fixture.first).root, paged::PageKind::root_set));
        require(std::ranges::equal(first_pin.bytes(), fixture.original.front()) &&
                    !file->reusable_root_destination(),
                "outstanding cache pin also blocks reuse");
        const auto blocked_pin = file->commit(target, fixture.successor);
        require(!blocked_pin && blocked_pin.error().code == ErrorCode::busy,
                "outstanding cache pin blocks publication before arm");
    }
    require(file->reusable_root_destination() == target.root, "released owners allow the qualified reuse");
    const std::array<TestImage, 1> false_root{root_set(fixture.identity, fixture.target, 0, 0, {}, {2, 2})};
    const auto wrong = file->commit(target, false_root);
    require(!wrong && wrong.error().code == ErrorCode::invalid_argument,
            "a reused RootSet must retain the exact base anchor's root");
    expect_pair(path, unmodified, {});
    success(file->commit(target, fixture.successor));
    expect_pair(path, fixture.target_main(), {});
    success(file->read_snapshot_page(*current, base.root, paged::PageKind::root_set, historical_bytes));
    require(historical_bytes == fixture.original.back(),
            "reuse preserves the immediately preceding snapshot");
    current.reset();
    const auto stale = file->pin_page(fixture.descriptor(fixture.first).root, paged::PageKind::root_set);
    require(!stale && stale.error().code == ErrorCode::corruption, "cache drops the old incarnation");
    file.reset();

    file = take(paged::File::open(path));
    require(take(file->anchor()) == target && take(file->root_set()).previous_root == base.root,
            "reopen retains the previous-root allocation proof");
    const TestRoot fourth{4, fixture.target.high_water, fixture.base.root};
    const auto fourth_anchor = fixture.descriptor(fourth);
    const std::array<TestImage, 1> fourth_image{root_set(fixture.identity, fourth, 0, 0, {}, target.root)};
    require(file->reusable_root_destination() == fourth_anchor.root, "retired addresses can alternate");
    success(file->commit(fourth_anchor, fourth_image));
    require(read_file(path).size() == unmodified.size(), "root-only successor commits do not grow the file");
}

/// Reconciles independent redo bytes against each publication boundary and rejects a forged proof.
void recover_retired_root(const Scratch& scratch) {
    const RetiredRootFixture fixture;
    const auto path = scratch.path("retired-root-replay");
    const auto wal = wal_path(path);
    const auto stable = checkpoint(fixture.identity, fixture.base, fixture.original);
    const auto complete = redo(fixture.identity, fixture.base, fixture.target, fixture.successor);
    const auto installed = fixture.target_main();
    auto torn = stable;
    std::ranges::copy(std::span{fixture.successor.front()}.first<40>(),
                      std::span(torn).subspan(kDataStart).begin());
    auto split_anchors = installed;
    std::ranges::copy(std::span(stable).first(kPageBytes), split_anchors.begin());
    const std::array<const std::vector<std::byte>*, 4> checkpoints{&stable, &torn, &split_anchors,
                                                                   &installed};
    for (const auto* main : checkpoints) {
        write_file(path, *main);
        write_file(wal, complete);
        const auto file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.descriptor(fixture.target),
                "complete WAL recovers the successor through each publication boundary");
        expect_pair(path, installed, {});
    }

    write_file(path, stable);
    write_file(wal, std::span(complete).first(complete.size() - 1));
    {
        const auto file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.descriptor(fixture.base),
                "a valid incomplete WAL retains the base generation");
    }
    expect_pair(path, stable, {});

    auto foreign = stable;
    const auto unrelated = page(fixture.identity, 7, fixture.first.root, fixture.first.generation, {});
    std::ranges::copy(unrelated, std::span(foreign).subspan(kDataStart).begin());
    write_file(path, foreign);
    write_file(wal, complete);
    const auto false_preimage = paged::File::open(path);
    require(!false_preimage && false_preimage.error().code == ErrorCode::corruption,
            "complete WAL cannot overwrite a valid page of a different role");
    expect_pair(path, foreign, complete);

    const auto incomplete = std::vector(complete.begin(), std::prev(complete.end()));
    write_file(wal, incomplete);
    const auto corrupt_stable = paged::File::open(path);
    require(!corrupt_stable && corrupt_stable.error().code == ErrorCode::corruption,
            "an incomplete WAL has no authority to repair a predecessor");
    expect_pair(path, foreign, incomplete);

    const std::array<TestImage, 1> false_root{root_set(fixture.identity, fixture.target, 0, 0, {}, {2, 2})};
    const auto false_wal = redo(fixture.identity, fixture.base, fixture.target, false_root);
    write_file(path, stable);
    write_file(wal, false_wal);
    const auto wrong_target = paged::File::open(path);
    require(!wrong_target && wrong_target.error().code == ErrorCode::corruption,
            "complete WAL cannot publish a contradictory successor witness");
    expect_pair(path, stable, false_wal);
}

struct AlternatingFixture {
    TestIdentity identity{std::byte{0x49}, std::byte{0x17}};
    TestRoot first{1, 1, 1};
    TestRoot base{2, 2, 2, 1};
    TestRoot target{3, 2, 1, 1};
    std::array<TestImage, 1> original{root_set(identity, first, 0, 0)};
    std::array<TestImage, 1> migrated{alternating_root_set(identity, base, first)};
    std::array<TestImage, 1> successor{alternating_root_set(identity, target, base)};

    [[nodiscard]] paged::Anchor descriptor(TestRoot root) const {
        return wire_anchor(identity, root);
    }

    [[nodiscard]] std::vector<std::byte> base_main() const {
        const std::array pages{original.front(), migrated.front()};
        return alternating_checkpoint(identity, base, first, pages);
    }

    [[nodiscard]] std::vector<std::byte> target_main(bool mirrored) const {
        const std::array pages{successor.front(), migrated.front()};
        return mirrored ? checkpoint(identity, target, pages)
                        : alternating_checkpoint(identity, target, base, pages);
    }

    [[nodiscard]] std::vector<std::byte> complete_wal() const {
        return redo(identity, base, target, successor);
    }
};

/// Retained records have an independently derived aligned zero extension after their complete footer.
std::vector<std::byte> aligned_redo(std::vector<std::byte> record) {
    const auto remainder = record.size() % kPageBytes;
    if (remainder != 0) {
        record.resize(record.size() + kPageBytes - remainder);
    }
    return record;
}

/// Full and compact successive archives have exact aligned geometry and recover the same installed root.
void retained_redo_prefix(const Scratch& scratch) {
    const AlternatingFixture fixture;
    const auto path = scratch.path("retained-redo");
    const auto log = wal_path(path);
    const auto base = fixture.base_main();
    const auto first =
        aligned_redo(redo(fixture.identity, fixture.base, fixture.target, fixture.successor, 1));
    const TestRoot fourth{4, 2, 2, 1};
    const std::array<TestImage, 1> fourth_images{
        alternating_root_set(fixture.identity, fourth, fixture.target)};
    const auto second_record = redo(fixture.identity, fixture.target, fourth, fourth_images, 1);
    auto complete = first;
    complete.append_range(aligned_redo(second_record));
    const std::array fourth_pages{fixture.successor.front(), fourth_images.front()};
    const auto fourth_main = alternating_checkpoint(fixture.identity, fourth, fixture.target, fourth_pages);
    const auto fourth_recovered = checkpoint(fixture.identity, fourth, fourth_pages);
    const paged::Limits limits{.retain_small_redo = true};

    write_file(path, base);
    write_file(log, {});
    auto file = take(paged::File::open(path, limits));
    success(file->commit(fixture.descriptor(fixture.target), fixture.successor));
    expect_pair(path, fixture.target_main(false), first);
    auto staged = take(paged::StagedPageImages::create(1));
    success(staged.append(fourth_images.front()));
    success(file->commit(fixture.descriptor(fourth), staged));
    expect_pair(path, fourth_main, complete);
    // Expensive home installation is already durable and visible before retirement.
    TestImage observed;
    success(file->read_page(fixture.descriptor(fourth).root, paged::PageKind::root_set, observed));
    require(observed == fourth_images.front(), "retained redo still resolves the installed page");
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.descriptor(fourth), "latest retained record governs reopen");
    file.reset();
    expect_pair(path, fourth_recovered, {});

    for (const auto size : {std::size_t{0}, std::size_t{17}, kWalHeaderBytes, second_record.size() - 1}) {
        auto interrupted = first;
        interrupted.append_range(std::span{second_record}.first(size));
        write_file(path, fixture.target_main(false));
        write_file(log, interrupted);
        file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.descriptor(fixture.target),
                "a short suffix keeps the preceding complete retained record");
        file.reset();
        expect_pair(path, fixture.target_main(true), {});
    }
    // A previous record's completed footer is authoritative even when its zero extension was interrupted.
    write_file(path, fixture.target_main(false));
    write_file(log, std::span{first}.first(kWalHeaderBytes + kFrameBytes + kFooterBytes));
    file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.descriptor(fixture.target), "complete footer precedes padding");
    file.reset();
    expect_pair(path, fixture.target_main(true), {});

    const auto rejects = [&](const std::vector<std::byte>& main, const std::vector<std::byte>& archive) {
        write_file(path, main);
        write_file(log, archive);
        const auto opened = paged::File::open(path);
        require(!opened && opened.error().code == ErrorCode::corruption,
                "malformed retained chain rejects before changing either file");
        expect_pair(path, main, archive);
    };
    auto damaged = complete;
    damaged[kWalHeaderBytes + kFramePrefixBytes + 42] ^= std::byte{1};
    rejects(fourth_main, damaged);
    damaged = complete;
    damaged[first.size() - 1] = std::byte{1};
    rejects(fourth_main, damaged);
    damaged = complete;
    damaged[first.size() + second_record.size() - 1] ^= std::byte{1};
    rejects(fourth_main, damaged);
    // Even a checksummed complete root witness in an earlier record must agree with its own base.
    auto false_base = fixture.base;
    false_base.mode = 0;
    const std::array<TestImage, 1> wrong_witness{
        alternating_root_set(fixture.identity, fixture.target, false_base)};
    damaged = aligned_redo(redo(fixture.identity, fixture.base, fixture.target, wrong_witness, 1));
    damaged.append_range(aligned_redo(second_record));
    rejects(fourth_main, damaged);
    damaged = first;
    auto wrong_header = second_record;
    store(wrong_header, 48, 2);
    store(wrong_header, 104, 0, 4);
    store(wrong_header, 104, checksum(std::span{wrong_header}.first(kWalHeaderBytes)), 4);
    seal_footer(wrong_header);
    damaged.append_range(aligned_redo(wrong_header));
    rejects(fourth_main, damaged);
    damaged = first;
    damaged.push_back(std::byte{0x41});
    rejects(fixture.target_main(false), damaged);
    rejects(fourth_main, first); // A retained older footer cannot roll back a newer home anchor.

    // A second record with compact geometry uses its own relative offsets at a nonzero record start.
    const TestRoot extended{4, 4, 4, 1};
    const std::array extended_images{
        page(fixture.identity, 3, 3, 4, std::array{std::byte{0x73}}),
        alternating_root_set(fixture.identity, extended, fixture.target, {3, 4})};
    const std::array extended_pages{fixture.successor.front(), fixture.migrated.front(), extended_images[0],
                                    extended_images[1]};
    auto extended_wal = first;
    extended_wal.append_range(
        aligned_redo(compact_redo(fixture.identity, fixture.target, extended, extended_images, 1)));
    write_file(path, base);
    write_file(log, {});
    file = take(paged::File::open(path, limits));
    success(file->commit(fixture.descriptor(fixture.target), fixture.successor));
    success(file->commit(fixture.descriptor(extended), extended_images));
    expect_pair(path, alternating_checkpoint(fixture.identity, extended, fixture.target, extended_pages),
                extended_wal);
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.descriptor(extended),
            "compact suffix replays at admitted offset");
    file.reset();
    expect_pair(path, checkpoint(fixture.identity, extended, extended_pages), {});

    // A wide successor retires the installed small prefix, then uses ordinary byte geometry.
    const TestRoot wide{4, 68, 68, 1};
    std::vector<TestImage> many;
    for (std::uint64_t id = 3; id < wide.root; ++id) {
        many.push_back(page(fixture.identity, 7, id, 4, std::array{std::byte{0x75}}));
    }
    many.push_back(alternating_root_set(fixture.identity, wide, fixture.target));
    write_file(path, base);
    write_file(log, {});
    file = take(paged::File::open(path, limits));
    success(file->commit(fixture.descriptor(fixture.target), fixture.successor));
    success(file->commit(fixture.descriptor(wide), many));
    require(read_file(log).empty() && take(file->anchor()) == fixture.descriptor(wide),
            "large ordinary successor drains the retained prefix and retires its own redo");
    file.reset();

    // Explicit checkpoint and record-count/byte-cap drain retain a bounded prefix.
    for (const auto quota : {limits.wal_bytes, static_cast<std::uint64_t>(2 * second_record.size())}) {
        write_file(path, base);
        write_file(log, {});
        file = take(paged::File::open(path, {.wal_bytes = quota, .retain_small_redo = true}));
        auto prior = fixture.base;
        const auto count_cap = quota == limits.wal_bytes ? paged::kRetainedWalRecords : std::size_t{1};
        for (std::size_t i = 0; i <= count_cap; ++i) {
            const TestRoot next{prior.generation + 1, 2, 3 - prior.root, 1};
            const std::array<TestImage, 1> images{alternating_root_set(fixture.identity, next, prior)};
            success(file->commit(fixture.descriptor(next), images));
            const auto records = i == count_cap ? 1 : i + 1;
            require(read_file(log).size() == records * first.size(), "retained prefix drains at its bound");
            prior = next;
        }
        success(file->checkpoint());
        require(take(file->anchor()) == fixture.descriptor(prior) && read_file(log).empty(),
                "explicit retirement preserves the installed anchor and empties the log");
        file.reset();
    }
}

/// Bind independent canonical full-image frames into the exact metadata-only record.
std::vector<std::byte> intent_metadata(TestIdentity identity, TestRoot base, TestRoot target,
                                       std::span<const TestImage> pages, std::uint8_t publication) {
    auto logical = redo(identity, base, target, pages);
    auto header = std::span{logical}.first(kWalHeaderBytes);
    store(header, 111, publication, 1);
    store(header, 104, 0, 4);
    store(header, 104, checksum(header), 4);
    seal_footer(logical);
    const auto footer = std::span{logical}.last(kFooterBytes);
    std::vector<std::byte> result;
    result.append_range(header);
    result.append_range(footer);
    return result;
}

/// Construct the aligned intent and complete seal from independent canonical full-image frames.
std::vector<std::byte> tail_intent_archive(TestIdentity identity, TestRoot base, TestRoot target,
                                           std::span<const TestImage> pages) {
    auto result = intent_metadata(identity, base, target, pages, 2);
    const auto ordered_crc = load(std::span{result}.last(kFooterBytes), 24, 4);
    const auto prepared_crc = checksum(result);
    result.resize(kPageBytes);
    std::array<std::byte, 48> seal{};
    store_text(seal, "GLIFCOM3");
    store(seal, 8, target.generation);
    store(seal, 16, pages.size());
    store(seal, 24, target.high_water);
    store(seal, 32, ordered_crc, 4);
    store(seal, 36, prepared_crc, 4);
    store(seal, 40, checksum(seal), 4);
    result.append_range(seal);
    return result;
}

struct TailIntentFixture {
    AlternatingFixture original;
    TestRoot target{3, 5, 5, 1};
    std::array<TestImage, 3> images{page(original.identity, 7, 3, 3, std::array{std::byte{0x76}}),
                                    page(original.identity, 3, 4, 3, std::array{std::byte{0x64}}),
                                    alternating_root_set(original.identity, target, original.base, {4, 3})};

    [[nodiscard]] std::vector<std::byte> base_main() const {
        return original.base_main();
    }

    [[nodiscard]] std::vector<std::byte> target_main(bool mirrored) const {
        const std::array pages{original.original.front(), original.migrated.front(), images[0], images[1],
                               images[2]};
        return mirrored ? checkpoint(original.identity, target, pages)
                        : alternating_checkpoint(original.identity, target, original.base, pages);
    }

    [[nodiscard]] std::vector<std::byte> provisional_main() const {
        auto result = base_main();
        result.append_range(std::as_bytes(std::span{images}));
        return result;
    }

    [[nodiscard]] std::vector<std::byte> sealed_wal() const {
        return tail_intent_archive(original.identity, original.base, target, images);
    }

    [[nodiscard]] std::vector<std::byte> cow_wal() const {
        return intent_metadata(original.identity, original.base, target, images, 3);
    }

    [[nodiscard]] std::vector<std::byte> equal_base() const {
        const std::array pages{original.original.front(), original.migrated.front()};
        return checkpoint(original.identity, original.base, pages);
    }

    [[nodiscard]] paged::Anchor descriptor() const {
        return original.descriptor(target);
    }
};

/// Two fresh generations; the final catalog reference resolves into the preceding WAL record.
struct DeferredHomeFixture {
    TailIntentFixture first;
    TestRoot latest{4, 6, 6, 1};
    std::array<TestImage, 1> images{
        alternating_root_set(first.original.identity, latest, first.target, {4, 3})};

    [[nodiscard]] paged::Anchor descriptor() const {
        return first.original.descriptor(latest);
    }

    [[nodiscard]] std::vector<std::byte> provisional() const {
        auto bytes = first.provisional_main();
        bytes.append_range(std::as_bytes(std::span{images}));
        return bytes;
    }

    [[nodiscard]] std::vector<std::byte> installed() const {
        auto bytes = provisional();
        const auto image = anchor(first.original.identity, latest);
        std::ranges::copy(image, bytes.begin());
        std::ranges::copy(image, bytes.begin() + kPageBytes);
        return bytes;
    }

    [[nodiscard]] std::vector<std::byte> first_archive(bool compact = false) const {
        const auto& base = first.original;
        return aligned_redo(compact ? compact_redo(base.identity, base.base, first.target, first.images, 4)
                                    : redo(base.identity, base.base, first.target, first.images, 4));
    }

    [[nodiscard]] std::vector<std::byte> second_record() const {
        return redo(first.original.identity, first.target, latest, images, 4);
    }

    [[nodiscard]] std::vector<std::byte> archive(bool compact = false) const {
        auto bytes = first_archive(compact);
        bytes.append_range(aligned_redo(second_record()));
        return bytes;
    }
};

void deferred_home_recovery(const Scratch& scratch, bool automatic) {
    const DeferredHomeFixture fixture;
    const auto path = scratch.path("deferred-home-recovery");
    const auto log = wal_path(path);
    const auto base = fixture.first.base_main();
    const auto target = fixture.installed();
    const auto provisional = fixture.provisional();
    const auto archive = fixture.archive();
    const paged::Limits limits{.enable_deferred_checkpoint = !automatic,
                               .enable_small_deferred_commit = automatic};
    auto staged = take(paged::StagedPageImages::create(fixture.first.images.size()));
    success(staged.append(std::span{fixture.first.images}));

    const auto prepare = [&] {
        write_file(path, base);
        write_file(log, {});
        return take(paged::File::open(path, limits));
    };
    auto file = prepare();
    auto old = take(file->pin_root_epoch());
    success(file->commit(fixture.first.descriptor(), staged));
    expect_pair(path, fixture.first.provisional_main(), fixture.first_archive());
    auto middle = take(file->pin_root_epoch());
    success(file->commit(fixture.descriptor(), fixture.images));
    expect_pair(path, provisional, archive);
    TestImage observed;
    success(file->read_snapshot_page(*old, old->anchor().root, paged::PageKind::root_set, observed));
    require(observed == fixture.first.original.migrated.front(), "deferred base snapshot remains exact");
    success(file->read_snapshot_page(*middle, middle->anchor().root, paged::PageKind::root_set, observed));
    require(observed == fixture.first.images.back(), "deferred middle snapshot remains exact");
    success(file->read_page(fixture.descriptor().root, paged::PageKind::root_set, observed));
    require(observed == fixture.images.front(), "live deferred target resolves transferred pages");
    success(file->checkpoint());
    expect_pair(path, target, {});
    file.reset();

    const auto recover = [&](std::span<const std::byte> main, std::span<const std::byte> wal,
                             paged::Anchor expected, std::span<const std::byte> expected_main) {
        write_file(path, main);
        write_file(log, wal);
        const auto opened = take(paged::File::open(path));
        require(take(opened->anchor()) == expected, "deferred recovery publishes the complete chain");
        require(std::ranges::equal(read_file(path), expected_main) && read_file(log).empty(),
                "deferred recovery installs exact home bytes and retires its complete chain");
    };
    for (const auto& complete : {archive, fixture.archive(true)}) {
        recover(base, complete, fixture.descriptor(), target);
        recover(std::span{provisional}.first(base.size() + kPageBytes + 19), complete, fixture.descriptor(),
                target);
        recover(provisional, complete, fixture.descriptor(), target);
        auto partial_anchor = provisional;
        std::ranges::copy(std::span{target}.first(kPageBytes), partial_anchor.begin() + kPageBytes);
        partial_anchor[63] ^= std::byte{1};
        recover(partial_anchor, complete, fixture.descriptor(), target);
    }
    const auto second = fixture.second_record();
    for (const auto count : {std::size_t{1}, kWalHeaderBytes - 1, kWalHeaderBytes, second.size() - 1}) {
        auto interrupted = fixture.first_archive();
        interrupted.append_range(std::span{second}.first(count));
        recover(base, interrupted, fixture.first.descriptor(), fixture.first.target_main(true));
    }
    const auto rejects = [&](std::span<const std::byte> main, const std::vector<std::byte>& wal) {
        write_file(path, main);
        write_file(log, wal);
        const auto rejected = paged::File::open(path);
        require(!rejected && rejected.error().code == ErrorCode::corruption,
                "invalid deferred prefix rejects before mutation");
        require(std::ranges::equal(read_file(path), main) && read_file(log) == wal,
                "deferred rejection preserves both files");
    };
    auto damaged = archive;
    damaged[kWalHeaderBytes + kFramePrefixBytes + 48] ^= std::byte{1};
    rejects(provisional, damaged);
    rejects(target, fixture.first_archive());
    auto wrong_role = fixture.first_archive();
    const std::array<TestImage, 1> wrong_image{
        alternating_root_set(fixture.first.original.identity, fixture.latest, fixture.first.target, {3, 3})};
    wrong_role.append_range(aligned_redo(
        redo(fixture.first.original.identity, fixture.first.target, fixture.latest, wrong_image, 4)));
    rejects(base, wrong_role);
    auto mixed_mode = fixture.first_archive();
    mixed_mode.append_range(aligned_redo(
        redo(fixture.first.original.identity, fixture.first.target, fixture.latest, fixture.images, 1)));
    rejects(base, mixed_mode);
    for (const auto offset : {64U, 72U, 80U}) {
        auto interrupted = fixture.first_archive();
        auto wrong = fixture.second_record();
        wrong[offset] ^= std::byte{1};
        interrupted.append_range(std::span{wrong}.first(offset + 1));
        rejects(base, interrupted);
    }

    // Both compact resident records and full staged records use the same complete-prefix authority.
    file = prepare();
    success(file->commit(fixture.first.descriptor(), fixture.first.images));
    expect_pair(path, fixture.first.provisional_main(), fixture.first_archive(true));
    success(file->commit(fixture.descriptor(), fixture.images));
    file.reset();
    expect_pair(path, provisional, fixture.archive(true));
    file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.descriptor(), "compact deferred chain survives owner close");
    file.reset();
    expect_pair(path, target, {});

    // Rollover retains only a new prefix after synchronizing all earlier acknowledged roots.
    file = prepare();
    auto previous = fixture.first.original.base;
    for (std::size_t step = 0; step < paged::kRetainedWalRecords + 1; ++step) {
        const TestRoot next{previous.generation + 1, previous.high_water + 1, previous.high_water + 1, 1};
        const std::array<TestImage, 1> image{
            alternating_root_set(fixture.first.original.identity, next, previous)};
        success(file->commit(fixture.first.original.descriptor(next), image));
        if (step == paged::kRetainedWalRecords) {
            require(read_file(log) ==
                        aligned_redo(redo(fixture.first.original.identity, previous, next, image, 4)),
                    "deferred prefix bound checkpoints before starting the next record");
        }
        previous = next;
    }
    success(file->checkpoint());
    require(read_file(log).empty(), "explicit checkpoint drains the rolled-over prefix");
    file.reset();

    // A reused predecessor is incompatible with deferred fresh writes. Drain before ordinary arm.
    file = prepare();
    success(file->commit(fixture.first.descriptor(), staged));
    const TestRoot reused{4, fixture.first.target.high_water, fixture.first.original.base.root, 1};
    const std::array<TestImage, 1> reused_images{
        alternating_root_set(fixture.first.original.identity, reused, fixture.first.target, {4, 3})};
    require(file->reusable_root_destination() == fixture.first.original.descriptor(reused).root,
            "ordinary predecessor reuse remains admitted with a deferred prefix");
    success(file->commit(fixture.first.original.descriptor(reused), reused_images));
    auto installed_prefix =
        aligned_redo(redo(fixture.first.original.identity, fixture.first.target, reused, reused_images, 1));
    require(read_file(log) == installed_prefix,
            "reused publication drains deferred home and starts an installed redo prefix");
    const TestRoot next_reused{5, reused.high_water, fixture.first.target.root, 1};
    const std::array<TestImage, 1> next_images{
        alternating_root_set(fixture.first.original.identity, next_reused, reused, {4, 3})};
    require(file->reusable_root_destination() == fixture.first.original.descriptor(next_reused).root,
            "the next reused predecessor remains compatible with installed redo");
    success(file->commit(fixture.first.original.descriptor(next_reused), next_images));
    installed_prefix.append_range(
        aligned_redo(redo(fixture.first.original.identity, reused, next_reused, next_images, 1)));
    require(read_file(log) == installed_prefix,
            "compatible installed-redo fallback retains its preceding complete record");
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.first.original.descriptor(next_reused) && read_file(log).empty(),
            "installed redo after deferred checkpoint reopens exactly");
    file.reset();

    write_file(path, base);
    write_file(log, {});
    file = take(paged::File::open(path, {.enable_cow_commit = true, .enable_deferred_checkpoint = true}));
    success(file->commit(fixture.first.descriptor(), staged));
    constexpr auto frames = paged::kRetainedWalBytes / paged::kPageBytes;
    const TestRoot large{4, fixture.first.target.high_water + frames,
                         fixture.first.target.high_water + frames, 1};
    std::vector<TestImage> many;
    many.reserve(frames);
    for (std::size_t step = 1; step < frames; ++step) {
        many.push_back(
            page(fixture.first.original.identity, 7, fixture.first.target.high_water + step, 4, {}));
    }
    many.push_back(
        alternating_root_set(fixture.first.original.identity, large, fixture.first.target, {4, 3}));
    success(file->commit(fixture.first.original.descriptor(large), many));
    require(read_file(log) ==
                intent_metadata(fixture.first.original.identity, fixture.first.target, large, many, 3),
            "large COW fallback settles deferred home, then retains just its installed marker");
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.first.original.descriptor(large),
            "large COW successor reopens after draining the deferred prefix");
}

/// Independently check rollback, sealed repair, exact rejection, quota and ordinary fallback.
void tail_intent_recovery(const Scratch& scratch) {
    const TailIntentFixture fixture;
    const auto path = scratch.path("tail-intent-recovery");
    const auto log = wal_path(path);
    const auto base = fixture.base_main();
    const auto provisional = fixture.provisional_main();
    const auto sealed = fixture.sealed_wal();
    const auto prepared = std::span{sealed}.first(kPageBytes);
    const paged::Limits limits{.enable_tail_intent = true, .tail_intent_min_frames = 3};

    write_file(path, base);
    write_file(log, {});
    auto file = take(paged::File::open(path, limits));
    auto staged = take(paged::StagedPageImages::create(fixture.images.size()));
    success(staged.append(std::span{fixture.images}));
    success(file->commit(fixture.descriptor(), staged));
    require(take(file->anchor()) == fixture.descriptor(), "live tail intent installs its exact target");
    file.reset();
    expect_pair(path, fixture.target_main(false), {});

    // All exact short seal prefixes retain the old base, even after the full data transfer.
    for (std::size_t count = 0; count < paged::kTailCommitSealBytes; ++count) {
        write_file(path, provisional);
        write_file(log, std::span{sealed}.first(kPageBytes + count));
        file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.original.descriptor(fixture.original.base),
                "an unsealed complete tail remains provisional");
        file.reset();
        expect_pair(path, base, {});
    }
    write_file(path, std::span{provisional}.first(base.size() + kPageBytes + 49));
    write_file(log, prepared);
    file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.original.descriptor(fixture.original.base),
            "an exact prepared intent rolls back only its partially transferred fresh extent");
    file.reset();
    expect_pair(path, base, {});
    for (const auto count : {kWalHeaderBytes + 17, kWalHeaderBytes + kFooterBytes + 17, kPageBytes - 1}) {
        write_file(path, base);
        write_file(log, std::span{sealed}.first(count));
        file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.original.descriptor(fixture.original.base),
                "short prepared metadata or padding admits only the unchanged base extent");
        file.reset();
        expect_pair(path, base, {});
    }
    for (const auto& main : {provisional, fixture.target_main(false), fixture.target_main(true)}) {
        write_file(path, main);
        write_file(log, sealed);
        file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.descriptor(),
                "complete sealed intent repairs its durable target");
        file.reset();
        expect_pair(path, fixture.target_main(true), {});
    }
    const auto rejects = [&](const std::vector<std::byte>& main, std::span<const std::byte> archive) {
        write_file(path, main);
        write_file(log, archive);
        const auto opened = paged::File::open(path);
        require(!opened && opened.error().code == ErrorCode::corruption,
                "contradictory intent rejects before any file mutation");
        require(read_file(path) == main && std::ranges::equal(read_file(log), archive),
                "rejected tail intent preserves the exact main and archive bytes");
    };
    rejects(fixture.target_main(false), prepared);
    rejects(base, sealed);
    rejects(provisional, prepared.first(kPageBytes - 1));
    auto damaged = sealed;
    damaged[kWalHeaderBytes + kFooterBytes] = std::byte{1};
    rejects(base, damaged);
    damaged = sealed;
    damaged[kPageBytes + 1] ^= std::byte{1};
    rejects(provisional, std::span{damaged}.first(kPageBytes + 2));
    rejects(provisional, damaged);
    damaged = sealed;
    damaged.push_back(std::byte{});
    rejects(provisional, damaged);
    auto wrong_data = provisional;
    const auto another = page(fixture.original.identity, 7, 3, 3, std::array{std::byte{0x41}});
    std::ranges::copy(another, std::span{wrong_data}.subspan(base.size()).begin());
    rejects(wrong_data, sealed); // Valid independent page CRC, mismatched ordered intent digest.
    wrong_data = provisional;
    wrong_data[kDataStart + kPageBytes + 12] ^= std::byte{1};
    rejects(wrong_data, prepared); // The actual committed base RootSet is damaged.
    wrong_data = provisional;
    wrong_data.resize(provisional.size() + 1);
    rejects(wrong_data, prepared);

    write_file(path, provisional);
    write_file(log, sealed);
    const auto logical_quota = kWalHeaderBytes + fixture.images.size() * kFrameBytes + kFooterBytes - 1;
    const auto limited = paged::File::open(path, {.wal_bytes = logical_quota});
    require(!limited && limited.error().code == ErrorCode::limit,
            "the small physical intent does not bypass complete logical quota");
    expect_pair(path, provisional, sealed);

    write_file(path, base);
    write_file(log, {});
    file = take(paged::File::open(path, {.enable_tail_intent = true, .tail_intent_min_frames = 4}));
    success(file->commit(fixture.descriptor(), fixture.images));
    file.reset();
    expect_pair(path, fixture.target_main(false), {});
}

/// Verify provisional rollback, exact roll-forward and strict post-retirement corruption admission.
void cow_intent_recovery(const Scratch& scratch) {
    const TailIntentFixture fixture;
    const auto path = scratch.path("cow-intent-recovery");
    const auto log = wal_path(path);
    const auto base = fixture.base_main();
    const auto equal_base = fixture.equal_base();
    const auto provisional = fixture.provisional_main();
    const auto target = fixture.target_main(false);
    const auto marker = fixture.cow_wal();
    const auto base_descriptor = fixture.original.descriptor(fixture.original.base);
    const auto recover = [&](std::span<const std::byte> reached, std::span<const std::byte> wal,
                             const paged::Anchor& expected, const std::vector<std::byte>& expected_main) {
        write_file(path, reached);
        write_file(log, wal);
        const auto opened = take(paged::File::open(path));
        require(take(opened->anchor()) == expected,
                "COW intent selects its independently checked generation");
        expect_pair(path, expected_main, {});
    };
    const auto reject = [&](std::span<const std::byte> reached, std::span<const std::byte> wal,
                            ErrorCode error = ErrorCode::corruption) {
        write_file(path, reached);
        write_file(log, wal);
        const auto opened = paged::File::open(path);
        require(!opened && opened.error().code == error, "contradictory COW authority must reject");
        require(std::ranges::equal(read_file(path), reached) && std::ranges::equal(read_file(log), wal),
                "rejected COW authority preserves both files");
    };

    require(marker.size() == kWalHeaderBytes + kFooterBytes, "independent COW marker has no image frames");
    write_file(path, base);
    write_file(log, {});
    auto file = take(paged::File::open(path, {.enable_cow_commit = true}));
    auto historical = take(file->pin_root_epoch());
    success(file->commit(fixture.descriptor(), fixture.images));
    TestImage historical_bytes{};
    success(file->read_snapshot_page(*historical, historical->anchor().root, paged::PageKind::root_set,
                                     historical_bytes));
    require(historical_bytes == fixture.original.migrated.front() &&
                take(file->anchor()) == fixture.descriptor(),
            "live COW publication preserves the exact older snapshot root");
    file.reset();
    expect_pair(path, target, {});

    // Neither a short header nor a short footer can authorize an extra physical extent.
    for (const auto count :
         {std::size_t{0}, std::size_t{27}, kWalHeaderBytes - 1, kWalHeaderBytes, marker.size() - 1}) {
        recover(base, std::span{marker}.first(count), base_descriptor, base);
        reject(provisional, std::span{marker}.first(count));
    }
    recover(base, marker, base_descriptor, base);
    recover(std::span{provisional}.first(base.size() + kPageBytes + 49), marker, base_descriptor, base);
    recover(provisional, marker, fixture.descriptor(), target);
    recover(target, marker, fixture.descriptor(), target);
    // The marker remains provisional until retirement: a complete-looking target anchor is not enough.
    auto short_home = target;
    short_home.resize(base.size() + kPageBytes + 49);
    recover(short_home, marker, base_descriptor, equal_base);
    auto bad_home = target;
    bad_home[base.size() + 11] ^= std::byte{1};
    recover(bad_home, marker, base_descriptor, equal_base);
    auto wrong_digest = provisional;
    const auto different = page(fixture.original.identity, 7, 3, 3, std::array{std::byte{0x41}});
    std::ranges::copy(different, std::span{wrong_digest}.subspan(base.size()).begin());
    recover(wrong_digest, marker, base_descriptor, base);
    auto torn_peer = target;
    torn_peer[kPageBytes + 64] ^= std::byte{1};
    recover(torn_peer, marker, fixture.descriptor(), target);
    torn_peer.resize(base.size() + 51);
    recover(torn_peer, marker, base_descriptor, equal_base);

    auto damaged_marker = marker;
    damaged_marker[104] ^= std::byte{1};
    reject(provisional, damaged_marker);
    damaged_marker = marker;
    damaged_marker.back() ^= std::byte{1};
    reject(provisional, damaged_marker);
    damaged_marker = marker;
    damaged_marker.push_back(std::byte{});
    reject(provisional, damaged_marker);
    auto bad_base = provisional;
    bad_base[64] ^= std::byte{1}; // The exact preserved base parity anchor must survive.
    reject(bad_base, marker);
    bad_base = provisional;
    bad_base[kDataStart + kPageBytes + 12] ^= std::byte{1};
    reject(bad_base, marker);
    bad_base = provisional;
    const auto unrelated = anchor(fixture.original.identity, {8, 2, 2, 1});
    std::ranges::copy(unrelated, std::span{bad_base}.subspan(kPageBytes).begin());
    reject(bad_base, marker);
    bad_base = provisional;
    bad_base.push_back(std::byte{});
    reject(bad_base, marker);
    // A checked full digest cannot authorize a contradictory typed target boundary.
    auto wrong_pages = fixture.images;
    wrong_pages.back() =
        alternating_root_set(fixture.original.identity, fixture.target, {2, 1, 1, 1}, {4, 3});
    auto wrong_boundary = base;
    wrong_boundary.append_range(std::as_bytes(std::span{wrong_pages}));
    const auto wrong_marker =
        intent_metadata(fixture.original.identity, fixture.original.base, fixture.target, wrong_pages, 3);
    reject(wrong_boundary, wrong_marker);

    // An acknowledged, retired commit cannot be silently rolled back after anchor damage.
    auto acknowledged_damage = target;
    acknowledged_damage[kPageBytes + 64] ^= std::byte{1};
    reject(acknowledged_damage, {});
    write_file(path, provisional);
    write_file(log, marker);
    const auto quota = kWalHeaderBytes + fixture.images.size() * kFrameBytes + kFooterBytes - 1;
    const auto limited = paged::File::open(path, {.wal_bytes = quota});
    require(!limited && limited.error().code == ErrorCode::limit,
            "COW metadata does not bypass complete logical quota");
    expect_pair(path, provisional, marker);
}

struct CompactWalFixture {
    TestIdentity identity{std::byte{0x82}, std::byte{0x16}};
    TestRoot base{1, 1, 1};
    TestRoot target{2, 4, 4, 1};
    std::array<TestImage, 1> original{root_set(identity, base, 0, 0)};
    std::array<TestImage, 3> added{
        page(identity, 3, 2, 2, std::array{std::byte{0x54}, std::byte{0x37}}),
        page(identity, 7, 3, 2,
             [] {
                 std::array<std::byte, kPageBytes - kPageHeaderBytes> payload{};
                 payload.front() = std::byte{0x85};
                 payload.back() = std::byte{0x63};
                 return payload;
             }()),
        alternating_root_set(identity, target, base, {2, 2}),
    };

    [[nodiscard]] std::vector<std::byte> base_main() const {
        return checkpoint(identity, base, original);
    }

    [[nodiscard]] std::vector<std::byte> target_main(bool recovered) const {
        const std::array all{original.front(), added[0], added[1], added[2]};
        return recovered ? checkpoint(identity, target, all)
                         : alternating_checkpoint(identity, target, base, all);
    }

    [[nodiscard]] std::vector<std::byte> complete_wal() const {
        return compact_redo(identity, base, target, added);
    }
};

/// Verify compact and ordinary redo recover the same full main bytes; reject malformed geometry.
void compact_wal_recovery(const Scratch& scratch) {
    const CompactWalFixture fixture;
    const auto path = scratch.path("compact-wal-recovery");
    const auto log = wal_path(path);
    const auto base = fixture.base_main();
    const auto compact = fixture.complete_wal();
    const auto ordinary = redo(fixture.identity, fixture.base, fixture.target, fixture.added);
    require(compact.size() + kPageBytes <= ordinary.size(), "compact redo removes its exact zero suffixes");
    write_file(path, base);
    write_file(log, {});
    auto file = take(paged::File::open(path));
    success(file->commit(wire_anchor(fixture.identity, fixture.target), fixture.added));
    file.reset();
    expect_pair(path, fixture.target_main(false), {});
    for (const auto* archive : {&compact, &ordinary}) {
        write_file(path, base);
        write_file(log, *archive);
        file = take(paged::File::open(path));
        require(take(file->anchor()) == wire_anchor(fixture.identity, fixture.target),
                "either complete redo mode recovers the exact target");
        file.reset();
        expect_pair(path, fixture.target_main(true), {});
    }
    for (const auto length : {std::size_t{79}, std::size_t{kWalHeaderBytes}, compact.size() - 1}) {
        write_file(path, base);
        write_file(log, std::span{compact}.first(length));
        file = take(paged::File::open(path));
        require(take(file->anchor()) == wire_anchor(fixture.identity, fixture.base),
                "incomplete compact redo cannot install a target");
        file.reset();
        expect_pair(path, base, {});
    }
    const auto reject = [&](const std::vector<std::byte>& malformed) {
        write_file(path, base);
        write_file(log, malformed);
        const auto opened = paged::File::open(path);
        require(!opened && opened.error().code == ErrorCode::corruption,
                "malformed complete compact redo rejects before replay");
        expect_pair(path, base, malformed);
    };
    auto malformed = compact;
    store(malformed, kWalHeaderBytes + kFramePrefixBytes + 40, kPageBytes, 4);
    reject(malformed);
    malformed = compact;
    malformed[kWalHeaderBytes + kFramePrefixBytes + kPageHeaderBytes] ^= std::byte{1};
    reject(malformed);
    malformed = compact;
    malformed.insert(malformed.end() - static_cast<std::ptrdiff_t>(kFooterBytes), std::byte{});
    store(malformed, 112, load(compact, 112) + 1);
    store(malformed, 104, 0, 4);
    store(malformed, 104, checksum(std::span{malformed}.first(kWalHeaderBytes)), 4);
    reject(malformed);
    write_file(path, base);
    write_file(log, compact);
    paged::Limits quota;
    quota.wal_bytes = ordinary.size() - 1;
    const auto limited = paged::File::open(path, quota);
    require(!limited && limited.error().code == ErrorCode::limit,
            "compact physical extent does not bypass the ordinary logical WAL quota");
    expect_pair(path, base, compact);
    write_file(log, {});
    file = take(paged::File::open(path, quota));
    const auto rejected = file->commit(wire_anchor(fixture.identity, fixture.target), fixture.added);
    require(!rejected && rejected.error().code == ErrorCode::limit,
            "compact writer preserves the ordinary pre-arm quota rejection");
    file.reset();
    expect_pair(path, base, {});
}

/// A compact complete redo may reuse only the exact alternating base's witnessed predecessor.
void compact_wal_alternating_peer(const Scratch& scratch) {
    const AlternatingFixture fixture;
    const TestRoot target{3, 4, 1, 1};
    const std::array frames{
        alternating_root_set(fixture.identity, target, fixture.base, {3, 3}, 4),
        page(fixture.identity, 3, 3, 3, std::array{std::byte{0x17}}),
        page(fixture.identity, 2, 4, 3, {}),
    };
    const auto base = fixture.base_main();
    const auto archive = compact_redo(fixture.identity, fixture.base, target, frames);
    const std::array all{frames[0], fixture.migrated.front(), frames[1], frames[2]};
    const auto expected = checkpoint(fixture.identity, target, all);
    const auto path = scratch.path("compact-wal-alternating-peer");
    const auto log = wal_path(path);
    write_file(path, base);
    write_file(log, std::span{archive}.first(archive.size() - 1));
    auto file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.descriptor(fixture.base),
            "incomplete compact redo retains the exact alternating pair");
    file.reset();
    expect_pair(path, base, {});

    auto damaged = base;
    std::ranges::copy(std::span{frames.front()}.first<101>(), std::span{damaged}.subspan(kDataStart).begin());
    write_file(path, damaged);
    write_file(log, archive);
    file = take(paged::File::open(path));
    require(take(file->anchor()) == wire_anchor(fixture.identity, target),
            "complete compact redo authorizes the exact torn predecessor replacement");
    file.reset();
    expect_pair(path, expected, {});

    auto forged = base;
    const TestRoot wrong{1, 2, 1};
    std::ranges::copy(anchor(fixture.identity, wrong), std::span{forged}.subspan(kPageBytes).begin());
    write_file(path, forged);
    write_file(log, archive);
    const auto rejected = paged::File::open(path);
    require(!rejected && rejected.error().code == ErrorCode::corruption,
            "complete compact redo rejects a stale peer differing from the exact predecessor witness");
    expect_pair(path, forged, archive);
}

/// Check legacy migration, parity alternation, physical predecessor reuse and exact old owners.
void alternating_anchor_protocol(const Scratch& scratch) {
    const AlternatingFixture fixture;
    const auto path = scratch.path("alternating-anchor-live");
    auto file = take(paged::File::create(path, wire_identity(fixture.identity)));
    success(file->commit(fixture.descriptor(fixture.first), fixture.original));
    auto historical = take(file->pin_root_epoch());
    success(file->commit(fixture.descriptor(fixture.base), fixture.migrated));
    expect_pair(path, fixture.base_main(), {});
    TestImage bytes{};
    success(
        file->read_snapshot_page(*historical, historical->anchor().root, paged::PageKind::root_set, bytes));
    require(bytes == fixture.original.front() && !file->reusable_root_destination(),
            "alternation retains a pinned mirrored predecessor");
    const auto busy = file->commit(fixture.descriptor(fixture.target), fixture.successor);
    require(!busy && busy.error().code == ErrorCode::busy,
            "alternation cannot overwrite a retained predecessor");
    expect_pair(path, fixture.base_main(), {});
    historical.reset();
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.descriptor(fixture.base) &&
                file->reusable_root_destination() == fixture.descriptor(fixture.target).root,
            "reopen binds the exact unequal pair and releases the retired address");
    auto base_epoch = take(file->pin_root_epoch());
    success(file->commit(fixture.descriptor(fixture.target), fixture.successor));
    expect_pair(path, fixture.target_main(false), {});
    success(
        file->read_snapshot_page(*base_epoch, base_epoch->anchor().root, paged::PageKind::root_set, bytes));
    require(bytes == fixture.migrated.front(), "a reused predecessor preserves the base RootSet");
    base_epoch.reset();
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.descriptor(fixture.target),
            "reopen selects the exact alternate target");
    const TestRoot fourth{4, fixture.target.high_water, fixture.base.root, 1};
    const std::array<TestImage, 1> next{alternating_root_set(fixture.identity, fourth, fixture.target)};
    success(file->commit(fixture.descriptor(fourth), next));
    const std::array pages{fixture.successor.front(), next.front()};
    expect_pair(path, alternating_checkpoint(fixture.identity, fourth, fixture.target, pages), {});
    file.reset();
    require(take(take(paged::File::open(path))->anchor()) == fixture.descriptor(fourth),
            "both anchor slots support repeated reuse");
}

/// A checked stale anchor is admitted only by the exact surviving base RootSet.
void alternating_anchor_recovery(const Scratch& scratch) {
    const AlternatingFixture fixture;
    const auto path = scratch.path("alternating-anchor-recovery");
    const auto stable = fixture.base_main();
    const auto complete = fixture.complete_wal();
    const auto reject = [&](const std::vector<std::byte>& main, const std::vector<std::byte>& wal) {
        write_file(path, main);
        write_file(wal_path(path), wal);
        const auto opened = paged::File::open(path);
        require(!opened && opened.error().code == ErrorCode::corruption,
                "contradictory alternate anchor pair is rejected");
        expect_pair(path, main, wal);
    };
    auto forged = stable;
    auto false_previous = fixture.first;
    false_previous.high_water = fixture.base.high_water;
    std::ranges::copy(anchor(fixture.identity, false_previous), forged.begin() + kPageBytes);
    reject(forged, {});
    // Even when the predecessor page was replaced by a checked after-image, its anchor must
    // match the persisted base witness rather than merely the allowed physical reuse address.
    std::ranges::copy(fixture.successor.front(), forged.begin() + kDataStart);
    reject(forged, complete);
    forged = stable;
    false_previous = fixture.first;
    false_previous.mode = 1;
    std::ranges::copy(anchor(fixture.identity, false_previous), forged.begin() + kPageBytes);
    reject(forged, {});
    forged = stable;
    std::ranges::copy(anchor(fixture.identity, fixture.base), forged.begin() + kPageBytes);
    std::ranges::copy(anchor(fixture.identity, fixture.first), forged.begin());
    reject(forged, {});
    forged = stable;
    forged[kPageBytes + 64] ^= std::byte{1};
    reject(forged, {});
    forged = stable;
    forged[64] ^= std::byte{1};
    reject(forged, complete);
    write_file(path, stable);
    require(std::filesystem::remove(wal_path(path)), "remove only this test fixture's empty sidecar");
    const auto missing = paged::File::open(path);
    require(!missing && missing.error().code == ErrorCode::corruption &&
                !std::filesystem::exists(wal_path(path)) && read_file(path) == stable,
            "an unequal stable pair requires its existing WAL sidecar");

    write_file(wal_path(path), std::span{complete}.first(complete.size() - 1));
    require(take(take(paged::File::open(path))->anchor()) == fixture.descriptor(fixture.base),
            "an incomplete matching WAL retains the exact alternate base");
    expect_pair(path, stable, {});
    auto torn = stable;
    std::ranges::copy(std::span{fixture.successor.front()}.first<40>(), torn.begin() + kDataStart);
    const auto installed = fixture.target_main(false);
    const std::array<const std::vector<std::byte>*, 3> mains{&stable, &torn, &installed};
    for (const auto* main : mains) {
        write_file(path, *main);
        write_file(wal_path(path), complete);
        require(take(take(paged::File::open(path))->anchor()) == fixture.descriptor(fixture.target),
                "complete WAL repairs the stale peer and any partial predecessor replacement");
        expect_pair(path, fixture.target_main(true), {});
    }
}

/// Checks live reclamation and redo without reading the overwritten dead preimage.
void recover_reclaimed_pages(const Scratch& scratch) {
    const RetiredRootFixture fixture;
    const auto path = scratch.path("dead-page-reserve");
    const auto wal = wal_path(path);
    const auto stable = checkpoint(fixture.identity, fixture.base, fixture.original);
    const auto base = fixture.descriptor(fixture.base);
    const auto target = fixture.descriptor(fixture.target);
    const std::array<std::uint64_t, 1> credits{2};
    const std::array frames{credit_root(fixture.identity, fixture.target, {}, credits, base.root),
                            page(fixture.identity, 2, credits.front(), target.generation, {})};
    const std::array homes{frames.front(), frames.back(), fixture.original.back()};
    const auto expected = checkpoint(fixture.identity, fixture.target, homes);
    write_file(path, stable);
    {
        const auto file = take(paged::File::open(path));
        require(take(file->reclaim_pages()) == 1 && take(file->anchor()) == target,
                "reclaim the one unreachable address without replacing the base root");
        expect_pair(path, expected, {});
    }

    auto torn = stable;
    std::ranges::copy(std::span(frames.back()).first<20>(),
                      std::span(torn).subspan(kDataStart + kPageBytes).begin());
    const auto complete = redo(fixture.identity, fixture.base, fixture.target, frames);
    write_file(path, torn);
    write_file(wal, complete);
    {
        const auto file = take(paged::File::open(path));
        require(take(file->anchor()) == target, "the dead preimage has no authority during recovery");
        expect_pair(path, expected, {});
    }

    const TestRoot catalog_base{1, 4, 4};
    const TestRoot catalog_target{2, 5, 5};
    const paged::PageRef catalog{3, 1};
    const std::array original{
        page(fixture.identity, 7, 1, 1, {}),
        page(fixture.identity, 3, 2, 1, {}),
        take(glifistore::detail::encode_catalog_identity_root(catalog, base.identity, {1, {2, 1}})),
        root_set(fixture.identity, catalog_base, catalog.id, catalog.birth),
    };
    const std::array forged_frames{
        page(fixture.identity, 2, 2, 2, {}),
        credit_root(fixture.identity, catalog_target, catalog, credits, {catalog_base.root, 1}),
    };
    const auto protected_main = checkpoint(fixture.identity, catalog_base, original);
    const auto forged_wal = redo(fixture.identity, catalog_base, catalog_target, forged_frames);
    write_file(path, protected_main);
    write_file(wal, {});
    {
        const auto file = take(paged::File::open(path));
        const auto forged_live = file->commit(fixture.descriptor(catalog_target), forged_frames);
        require(!forged_live && forged_live.error().code == ErrorCode::invalid_argument &&
                    forged_live.error().message == "paged reclamation overlaps the committed content graph" &&
                    take(file->anchor()) == fixture.descriptor(catalog_base),
                "untrusted raw maintenance must independently reject a reached Reserve address");
        expect_pair(path, protected_main, {});
    }
    write_file(path, protected_main);
    write_file(wal, forged_wal);
    const auto forged = paged::File::open(path);
    require(!forged && forged.error().code == ErrorCode::corruption &&
                forged.error().message == "paged reclamation overlaps the committed content graph",
            "replay rejects a purported Reserve that would overwrite a reached catalog child");
    expect_pair(path, protected_main, forged_wal);
}

/// A checked live census selects exactly the same bytes as independently admitted raw maintenance.
void live_reclamation_selection(const Scratch& scratch) {
    const RetiredRootFixture fixture;
    const auto path = scratch.path("census-selection");
    const auto wal = wal_path(path);
    const TestRoot base{1, 4, 4};
    const TestRoot target{2, 5, 5};
    const paged::PageRef catalog{2, 1};
    const auto identity = fixture.descriptor(base).identity;
    const std::array original{
        page(fixture.identity, 7, 1, 1, {}),
        take(glifistore::detail::encode_catalog_identity_root(catalog, identity, {1, {}})),
        page(fixture.identity, 7, 3, 1, {}),
        root_set(fixture.identity, base, catalog.id, catalog.birth),
    };
    const std::array<std::uint64_t, 2> absent{1, 3};
    const std::array frames{
        page(fixture.identity, 2, absent[0], target.generation, {}),
        page(fixture.identity, 2, absent[1], target.generation, {}),
        credit_root(fixture.identity, target, catalog, absent, {base.root, base.generation}),
    };
    const auto stable = checkpoint(fixture.identity, base, original);
    const std::array installed{frames[0], original[1], frames[1], original[3], frames[2]};
    const auto expected = checkpoint(fixture.identity, target, installed);
    for (const auto raw : {false, true}) {
        write_file(path, stable);
        write_file(wal, {});
        const auto file = take(paged::File::open(path));
        if (raw) {
            success(file->commit(fixture.descriptor(target), frames));
        } else {
            require(take(file->reclaim_pages()) == absent.size(),
                    "the complete census selects precisely the absent addresses");
        }
        require(take(file->anchor()) == fixture.descriptor(target),
                "both maintenance routes publish exactly the same target");
        expect_pair(path, expected, {});
    }

    // The catalog boundary still admits an untrusted, well-enveloped but malformed typed page.
    auto corrupt = original;
    corrupt[1] = page(fixture.identity, 3, catalog.id, catalog.birth, {});
    const auto damaged = checkpoint(fixture.identity, base, corrupt);
    write_file(path, damaged);
    write_file(wal, {});
    const auto file = take(paged::File::open(path));
    const auto rejected = file->reclaim_pages();
    require(!rejected && rejected.error().code == ErrorCode::corruption &&
                rejected.error().message == "paged catalog identity envelope does not match" &&
                take(file->anchor()) == fixture.descriptor(base),
            "a failed typed census admits no live selection or writes");
    expect_pair(path, damaged, {});
}

/// Admit the exact absent complement of the stable anchor pair, with no new allocation credits.
void release_physical_ranges(const Scratch& scratch) {
    const RetiredRootFixture fixture;
    const auto path = scratch.path("sparse-space-release");
    const auto wal = wal_path(path);
    const auto original = checkpoint(fixture.identity, fixture.base, fixture.original);
    const auto base = fixture.descriptor(fixture.base);
    write_file(path, original);
    write_file(wal, {});
    auto file = take(paged::File::open(path));
    {
        const auto pinned = take(file->pin_page(base.root, paged::PageKind::root_set));
        const auto rejected = file->release_unreachable_space();
        require(!rejected && rejected.error().code == ErrorCode::busy &&
                    std::ranges::equal(pinned.bytes(), fixture.original.back()),
                "physical maintenance observes the raw pin horizon before native mutation");
        expect_pair(path, original, {});
    }
    auto expected = original;
    std::ranges::fill(std::span(expected).subspan(kDataStart + kPageBytes, kPageBytes), std::byte{});
    const auto released = file->release_unreachable_space();
    if (!released && released.error().code == ErrorCode::unsupported) {
        expect_pair(path, original, {});
        return;
    }
    require(take(released) == 1 && take(file->anchor()) == base && take(file->root_set()).credit_count == 0,
            "sparse release preserves root witnesses and grants no reuse authority");
    expect_pair(path, expected, {});
    require(take(file->release_unreachable_space()) == 1,
            "already empty ranges have identical authorization");
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == base && take(file->reclaim_pages()) == 1,
            "a reopened sparse hole can only become reusable through ordinary reclamation");
    const auto installed = read_file(path);
    require(take(file->release_unreachable_space()) == 0, "Reserve and predecessor images remain occupied");
    expect_pair(path, installed, {});
    file.reset();

    const TestRoot first{1, 4, 4};
    const TestRoot current{2, 6, 6, 1};
    const paged::PageRef old_catalog{2, 1};
    const paged::PageRef live_catalog{5, 2};
    const auto identity = base.identity;
    std::array pages{
        page(fixture.identity, 7, 1, 1, {}),
        take(glifistore::detail::encode_catalog_identity_root(old_catalog, identity, {1, {}})),
        page(fixture.identity, 7, 3, 1, {}),
        root_set(fixture.identity, first, old_catalog.id, old_catalog.birth),
        take(glifistore::detail::encode_catalog_identity_root(live_catalog, identity, {1, {}})),
        alternating_root_set(fixture.identity, current, first, live_catalog),
    };
    const auto stable = alternating_checkpoint(fixture.identity, current, first, pages);
    write_file(path, stable);
    file = take(paged::File::open(path));
    require(take(file->release_unreachable_space()) == 2,
            "current and peer content and both physical roots exclude only the two dead images");
    file.reset();
    pages[0].fill(std::byte{});
    pages[2].fill(std::byte{});
    expect_pair(path, alternating_checkpoint(fixture.identity, current, first, pages), {});
    require(take(take(paged::File::open(path))->anchor()) == wire_anchor(fixture.identity, current),
            "the physically sparse alternating checkpoint reopens under its exact predecessor");

    for (const auto retained : {old_catalog, live_catalog}) {
        const auto malformed = page(fixture.identity, 3, retained.id, retained.birth, {});
        auto broken = stable;
        std::ranges::copy(malformed,
                          std::span{broken}.subspan(kDataStart + (retained.id - 1) * kPageBytes).begin());
        write_file(path, broken);
        file = take(paged::File::open(path));
        const auto corrupt = file->release_unreachable_space();
        require(!corrupt && corrupt.error().code == ErrorCode::corruption,
                "a malformed reached graph on either owner rejects before the first release");
        expect_pair(path, broken, {});
        file.reset();
    }
}

/// A checked table proof can only survive publications that leave every named address intact.
void checked_table_reachability_cache() {
    const RetiredRootFixture fixture;
    const auto anchor = fixture.descriptor(TestRoot{1, 4, 4});
    const paged::PageRef descriptor{1, 1};
    paged::TableReachabilityCache cache;
    const auto remember = [&] {
        auto marks = std::make_unique_for_overwrite<paged::TableReachabilityCache::Marks>();
        (*marks)[0] = 2;
        (*marks)[1] = 3;
        cache.remember({anchor, descriptor, 1, std::move(marks), 3, 2});
    };
    remember();
    const auto later = fixture.descriptor(TestRoot{2, 5, 5});
    require(cache.find(later, descriptor, 1) != nullptr &&
                cache.find(later, {descriptor.id, 2}, 1) == nullptr &&
                cache.find(later, descriptor, 2) == nullptr,
            "incremental reachability is bound to the exact table and descriptor incarnation");
    cache.invalidate(std::array<std::uint64_t, 1>{4});
    require(cache.find(later, descriptor, 1) != nullptr,
            "disjoint address replacement retains the immutable table graph");
    cache.invalidate(std::array<std::uint64_t, 1>{3});
    require(cache.find(later, descriptor, 1) == nullptr, "content address reuse retires the witness");
    remember();
    cache.invalidate(std::array<std::uint64_t, 1>{descriptor.id});
    require(cache.find(later, descriptor, 1) == nullptr, "descriptor address reuse retires the witness");
}

/// Verify qualified page/schema ownership, exact dense locators and the retained entry cap.
void checked_row_page_reachability_cache() {
    constexpr auto capacity = paged::TableReachabilityCache::kMaxRowPages;
    const RetiredRootFixture fixture;
    const auto anchor = fixture.descriptor(TestRoot{1, capacity + 4, capacity + 4});
    const auto later = fixture.descriptor(TestRoot{2, capacity + 5, capacity + 5});
    const paged::PageRef schema{1, 1};
    const paged::PageRef record{2, 1};
    paged::TableReachabilityCache cache;
    const auto remember = [&](paged::PageRef ref) {
        cache.remember_row_page({anchor, ref, schema, 1, 1, 100, 1, 3, 4});
    };
    remember(record);
    const auto* proof = cache.find_row_page(later, record, schema, 1, 1, 3);
    require(proof && proof->matches(1, 100, 1) && proof->matches(4, 103, 1) && !proof->matches(0, 100, 1) &&
                !proof->matches(5, 104, 1) && !proof->matches(2, 100, 1) && !proof->matches(4, 103, 2),
            "complete dense page proof admits only its exact slot, RowId and version relation");
    auto foreign = later;
    ++foreign.identity.high;
    require(!cache.find_row_page(foreign, record, schema, 1, 1, 3) &&
                !cache.find_row_page(later, {record.id, 2}, schema, 1, 1, 3) &&
                !cache.find_row_page(later, record, {schema.id, 2}, 1, 1, 3) &&
                !cache.find_row_page(later, record, schema, 1, 2, 3) &&
                !cache.find_row_page(later, record, schema, 1, 1, 4),
            "page witness remains bound to actual owner, schema incarnation and width");
    cache.invalidate(std::array<std::uint64_t, 1>{3});
    require(cache.find_row_page(later, record, schema, 1, 1, 3),
            "disjoint address reuse preserves the immutable page relation");
    cache.invalidate(std::array<std::uint64_t, 1>{record.id});
    require(!cache.find_row_page(later, record, schema, 1, 1, 3),
            "physical record reuse retires its exact page witness");
    for (std::uint64_t id = 2; id < capacity + 2; ++id) {
        remember({id, 1});
    }
    const paged::PageRef extra{capacity + 2, 1};
    remember(extra);
    require(!cache.find_row_page(later, extra, schema, 1, 1, 3) &&
                cache.find_row_page(later, record, schema, 1, 1, 3),
            "bounded page cache declines a new address without evicting an existing proof");
    cache.invalidate(std::array<std::uint64_t, 1>{record.id});
    remember(extra);
    require(cache.find_row_page(later, extra, schema, 1, 1, 3),
            "retiring an address returns one bounded page-witness slot");
    cache.invalidate(std::array<std::uint64_t, 1>{schema.id});
    require(!cache.find_row_page(later, extra, schema, 1, 1, 3) &&
                !cache.find_row_page(later, {3, 1}, schema, 1, 1, 3),
            "schema root reuse retires the associated bounded page-witness set");
}

/// Compare reached errors, logical page debits and occupied sets across actual encoded graph snapshots.
void dense_row_reachability_graph() {
    using glifistore::Column;
    using glifistore::SqlType;
    constexpr std::size_t unlimited = 64;
    const RetiredRootFixture fixture;
    const auto identity = fixture.descriptor(fixture.first).identity;
    const paged::PageRef schema{1, 1};
    const paged::PageRef row{2, 1};
    const std::array columns{Column{"a", SqlType::bigint, false, false},
                             Column{"b", SqlType::bigint, false, false},
                             Column{"c", SqlType::bigint, false, false}};
    const auto definition = take(paged::encode_schema_definition("sample", columns, kPageBytes));
    const auto bytes = take(paged::encode_inline_bigint_row(std::array<std::int64_t, 3>{1, 2, 3}));
    const std::array records{paged::RowRecordImage{4095, 1, bytes}, paged::RowRecordImage{4096, 1, bytes}};
    std::vector<paged::PageImage> pages{
        take(paged::encode_schema_chunk(schema, identity, {1, 1}, definition.size(), 0, {}, definition)),
        take(paged::encode_row_page(row, identity, 1, 1, records)),
    };

    struct Snapshot {
        paged::Anchor anchor;
        paged::RootSet roots;
    };

    const auto snapshot = [&](std::uint64_t generation, std::span<const paged::RowDirectoryEntry> entries) {
        const paged::PageRef directory{pages.size() + 1, generation};
        const paged::PageRef descriptor{directory.id + 1, generation};
        const paged::PageRef names{descriptor.id + 1, generation};
        const paged::PageRef catalog{names.id + 1, generation};
        const paged::PageRef root{catalog.id + 1, generation};
        pages.push_back(take(paged::encode_row_directory_leaf(directory, identity, 1, entries)));
        pages.push_back(take(paged::encode_table_descriptor(
            descriptor, identity,
            {1, 1, generation, 4096, glifistore::StorageMode::row, schema, directory, {}, {}})));
        const std::array named{paged::CatalogNameEntry{"sample", 1, descriptor}};
        pages.push_back(take(paged::encode_catalog_name_leaf(names, identity, named)));
        pages.push_back(
            take(glifistore::detail::encode_catalog_identity_root(catalog, identity, {1, names})));
        const paged::Anchor anchor{generation, root.id, identity, root};
        const paged::RootSet roots{.generation = generation, .high_water = root.id, .catalog = catalog};
        pages.push_back(take(paged::encode_root_set(anchor, roots)));
        return Snapshot{anchor, roots};
    };
    const std::array entries{paged::RowDirectoryEntry{4095, 1, paged::RowRecordLocation{row, 1}},
                             paged::RowDirectoryEntry{4096, 1, paged::RowRecordLocation{row, 2}}};
    const auto initial = snapshot(1, entries);
    auto forged = entries;
    forged.front().location = paged::RowRecordLocation{row, 2};
    const auto invalid = snapshot(2, forged);
    const auto valid = snapshot(3, entries);
    auto malformed = bytes;
    malformed[8] = std::byte{0};
    const paged::PageRef damaged_row{pages.size() + 1, 4};
    const std::array damaged_records{paged::RowRecordImage{4095, 1, malformed}, records.back()};
    pages.push_back(take(paged::encode_row_page(damaged_row, identity, 1, 1, damaged_records)));
    auto damaged_entries = entries;
    damaged_entries.front().location = paged::RowRecordLocation{damaged_row, 1};
    const auto damaged = snapshot(4, damaged_entries);

    struct Observation {
        glifistore::Result<void> result;
        std::vector<std::uint64_t> occupied;
        std::size_t logical{};
        std::size_t physical{};
    };

    const auto observe = [&](const Snapshot& owner, paged::TableReachabilityCache* cache,
                             std::size_t budget) {
        Observation observed;
        const paged::ReachablePageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                                    std::span<std::byte> output) -> glifistore::Result<void> {
            if (!paged::valid_content_ref(owner.anchor, ref)) {
                return paged::page_error(ErrorCode::corruption, "test graph reference escapes its root");
            }
            if (observed.logical == budget) {
                return paged::page_error(ErrorCode::limit, "test graph read budget exhausted");
            }
            ++observed.logical;
            ++observed.physical;
            observed.occupied.push_back(ref.id);
            const auto& image = pages.at(ref.id - 1);
            const auto decoded = paged::decode_page(image);
            if (!decoded || decoded->ref != ref || decoded->kind != kind || decoded->identity != identity) {
                return paged::page_error(ErrorCode::corruption, "test graph page owner differs");
            }
            std::ranges::copy(image, output.begin());
            return {};
        };
        const paged::ReachableContentReplay replay = [&](std::span<const std::uint32_t> ids,
                                                         std::size_t reads) -> glifistore::Result<bool> {
            if (reads > budget - observed.logical) {
                return false;
            }
            observed.logical += reads;
            observed.occupied.insert(observed.occupied.end(), ids.begin(), ids.end());
            return true;
        };
        observed.result = paged::walk_reachable_content(owner.anchor, owner.roots, read, cache, replay);
        std::ranges::sort(observed.occupied);
        const auto duplicates = std::ranges::unique(observed.occupied);
        observed.occupied.erase(duplicates.begin(), duplicates.end());
        return observed;
    };
    const auto same_failure = [](const Observation& left, const Observation& right, ErrorCode code) {
        return !left.result && !right.result && left.result.error().code == code &&
               left.result.error().code == right.result.error().code &&
               left.result.error().message == right.result.error().message && left.logical == right.logical &&
               left.occupied == right.occupied;
    };
    paged::TableReachabilityCache cache;
    success(observe(initial, &cache, unlimited).result);
    require(cache.find_row_page(initial.anchor, row, schema, 1, 1, columns.size()),
            "complete reached inline page established a dense proof");
    const auto cold_invalid = observe(invalid, nullptr, unlimited);
    const auto warm_invalid = observe(invalid, &cache, unlimited);
    require(same_failure(cold_invalid, warm_invalid, ErrorCode::corruption) &&
                cold_invalid.physical == warm_invalid.physical + 1 &&
                warm_invalid.result.error().message == "paged row graph locator differs from its record",
            "cached immutable page rejects a forged later locator with the same exact graph error and debit");
    const auto cold_limit = observe(invalid, nullptr, 5);
    const auto warm_limit = observe(invalid, &cache, 5);
    require(same_failure(cold_limit, warm_limit, ErrorCode::limit),
            "declined page replay preserves the preceding read-limit diagnostic over a bad locator");
    const auto cold_valid = observe(valid, nullptr, unlimited);
    const auto warm_valid = observe(valid, &cache, unlimited);
    const auto table_replay = observe(valid, &cache, unlimited);
    require(cold_valid.result && warm_valid.result && table_replay.result &&
                cold_valid.logical == warm_valid.logical && cold_valid.logical == table_replay.logical &&
                cold_valid.occupied == warm_valid.occupied && cold_valid.occupied == table_replay.occupied &&
                cold_valid.physical == warm_valid.physical + 1 && table_replay.physical < warm_valid.physical,
            "a containing table captured using page replay preserves every logical address and read");
    const auto cold_damaged = observe(damaged, nullptr, unlimited);
    const auto warm_damaged = observe(damaged, &cache, unlimited);
    require(same_failure(cold_damaged, warm_damaged, ErrorCode::corruption) &&
                cold_damaged.physical == warm_damaged.physical &&
                !cache.find_row_page(damaged.anchor, damaged_row, schema, 1, 1, columns.size()),
            "new malformed inline carrier uses its ordinary reached decoder and establishes no proof");
}

#ifdef GLIFISTORE_VFS_FAULT_TESTING
/// Separate real preview admission from an equivalent nested-loop result.
void observe_join_windows(const std::filesystem::path& path, bool enabled) {
    namespace hooks = glifistore::detail::group_commit_testing;
    auto db =
        take(glifistore::Database::open(path, {.max_workers = 1, .enable_join_window_pruning = enabled}));
    take(db.execute("CREATE TABLE tied (k BIGINT NOT NULL, x BIGINT NOT NULL) STORAGE ROW"));
    std::string sql = "INSERT INTO tied VALUES (1,5)";
    for (std::size_t i = 1; i < 320; ++i) {
        sql += ",(1,5)";
    }
    take(db.execute(sql));

    struct Trace {
        std::size_t calls = 0;
        std::size_t candidates = 0;
    } trace;

    const hooks::Observer witness{.context = &trace,
                                  .queued = nullptr,
                                  .collect = nullptr,
                                  .join_preview = [](void* context, std::size_t count) noexcept {
                                      auto& observed = *static_cast<Trace*>(context);
                                      ++observed.calls;
                                      observed.candidates = count;
                                  }};
    const hooks::ObserverScope scope(witness);
    const auto answer = take(db.query("SELECT a.x FROM tied a JOIN tied b ON a.k=b.k AND a.x<b.x"));
    require(answer.rows.empty(), "the strict residual rejects all tied pairs");
    require(trace.calls == static_cast<std::size_t>(enabled), !enabled ? "default preview must decline skew"
                                                              : path == ":memory:"
                                                                  ? "resident preview must recover skew"
                                                                  : "file preview must recover skew");
    require(trace.candidates == 0, "the admitted preview skips the entire tied class");
}

/// Compare an exact live-owner subgraph reuse with an independent reopened graph walk.
void incremental_reclamation_selection(const Scratch& scratch) {
    using glifistore::Database;
    using glifistore::Value;
    const auto seed = scratch.path("reclamation-incremental-seed");
    constexpr std::int64_t rows = 8'192;
    {
        auto db = take(Database::open(seed));
        take(db.execute("CREATE TABLE retained_data (id BIGINT PRIMARY KEY,v BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("CREATE TABLE small_data (id BIGINT PRIMARY KEY,v BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("INSERT INTO small_data VALUES (1,0)"));
        auto transaction = take(db.begin_transaction());
        std::string statement = "INSERT INTO retained_data VALUES ";
        std::vector<Value> values;
        constexpr std::int64_t batch = 512;
        for (std::int64_t slot = 0; slot < batch; ++slot) {
            statement += slot == 0 ? "(?,?)" : ",(?,?)";
        }
        for (std::int64_t first = 1; first <= rows; first += batch) {
            values.clear();
            for (std::int64_t slot = 0; slot < batch; ++slot) {
                const auto id = first + slot;
                values.emplace_back(id);
                values.emplace_back(id * 3);
            }
            require(take(transaction.execute(statement, std::span<const Value>{values})).affected_rows ==
                        batch,
                    "seed batch inserts the exact retained data");
        }
        success(transaction.commit());
    }
    const auto warm = scratch.path("reclamation-incremental-warm");
    const auto cold = scratch.path("reclamation-incremental-cold");
    for (const auto& path : {warm, cold}) {
        std::filesystem::copy_file(seed, path);
        std::filesystem::copy_file(wal_path(seed), wal_path(path));
    }

    struct ReadCount {
        const std::filesystem::path& path;
        std::size_t count{};

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& counter = *static_cast<ReadCount*>(context);
            if (event.operation == fault::Operation::read && event.boundary == fault::Boundary::before &&
                event.path == counter.path) {
                ++counter.count;
            }
            return {};
        }
    };

    struct Observation {
        std::size_t initial{};
        std::size_t reclaimed{};
        std::size_t reads{};
        std::size_t changed_reclaimed{};
        std::size_t changed_reads{};
        std::size_t replayed_reclaimed{};
        std::size_t replayed_reads{};
    };

    const auto run = [&](const std::filesystem::path& path, bool reopen) {
        std::optional<Database> db{take(Database::open(path))};
        Observation observed;
        observed.initial = take(db->reclaim_pages());
        take(db->execute("UPDATE small_data SET v=v+1 WHERE id=1"));
        const auto measure = [&](std::size_t& reclaimed, std::size_t& reads) {
            if (reopen) {
                db.reset();
                db.emplace(take(Database::open(path)));
            }
            ReadCount counter{path};
            fault::Observer observer{&counter, ReadCount::observe, true};
            const fault::ObserverScope scope(observer);
            reclaimed = take(db->reclaim_pages());
            reads = counter.count;
        };
        measure(observed.reclaimed, observed.reads);
        take(db->execute("UPDATE retained_data SET v=v+1 WHERE id=8192"));
        measure(observed.changed_reclaimed, observed.changed_reads);
        take(db->execute("UPDATE small_data SET v=v+1 WHERE id=1"));
        measure(observed.replayed_reclaimed, observed.replayed_reads);
        const auto result = take(db->query("SELECT COUNT(*),SUM(v) FROM retained_data"));
        const std::vector<Value> expected{rows, rows * (rows + 1) / 2 * 3 + 1};
        require(result.rows.size() == 1 && result.rows.front().values == expected,
                "the independent census preserves all logical values and the later mutation");
        return observed;
    };
    const auto in_owner = run(warm, false);
    const auto independent = run(cold, true);
    require(in_owner.initial == independent.initial && in_owner.reclaimed == independent.reclaimed &&
                in_owner.changed_reclaimed == independent.changed_reclaimed &&
                in_owner.replayed_reclaimed == independent.replayed_reclaimed,
            "both maintenance schedules reclaim identical address counts");
    require(
        in_owner.reads < independent.reads && in_owner.changed_reads < independent.changed_reads &&
            in_owner.replayed_reads < independent.replayed_reads,
        "changed-table dense page proof and its containing whole-table capture both reduce physical reads");
    require(read_file(warm) == read_file(cold) && read_file(wal_path(warm)) == read_file(wal_path(cold)),
            "incremental and independent census publish identical canonical database and WAL bytes");
    std::cout << "Paged incremental reclamation exact-byte witness: unchanged table " << independent.reads
              << " -> " << in_owner.reads << " main reads; changed table " << independent.changed_reads
              << " -> " << in_owner.changed_reads << " reads; reconstructed table "
              << independent.replayed_reads << " -> " << in_owner.replayed_reads << " reads\n";
}
#endif

/// Compare bitmap boundaries and interleaved scratch bands with known absent addresses.
void reclamation_census_windows() {
    constexpr std::uint64_t bitmap_addresses = 8 * kPageBytes;
    const auto outside = paged::ReclamationCensus::create(paged::kMaxMaintenancePageIds + 1);
    require(!outside && outside.error().code == ErrorCode::limit, "census must admit its physical extent");

    auto direct = take(paged::ReclamationCensus::create(65));
    for (std::uint64_t id = 1; id <= 65; ++id) {
        if (id == 2 || id == 62 || id == 64) {
            continue;
        }
        success(direct.mark(id));
    }
    const auto bad_mark = direct.mark(66);
    require(!bad_mark && bad_mark.error().code == ErrorCode::corruption, "census rejects an escaped mark");
    std::array<std::uint64_t, 4> selected{};
    const paged::RootSet empty{};
    require(take(direct.select({2, 1}, empty, selected)) == 2 &&
                selected == std::array<std::uint64_t, 4>{62, 64, 0, 0},
            "one memory window keeps the lowest absent addresses in order");

    auto census = take(paged::ReclamationCensus::create(bitmap_addresses + 5));
    for (auto id = bitmap_addresses - 1; id != 0; --id) {
        if (id != 2 && id != 64 && id != 65) {
            success(census.mark(id));
        }
        success(census.mark(bitmap_addresses + 1));
    }
    success(census.mark(bitmap_addresses + 5));
    paged::RootSet roots{};
    roots.previous_root = {64, 1};
    roots.credits[0] = 65;
    roots.credits[1] = bitmap_addresses + 2;
    roots.credit_count = 2;
    selected.fill(0);
    require(take(census.select({2, 2}, roots, selected)) == 3 &&
                selected == std::array<std::uint64_t, 4>{bitmap_addresses, bitmap_addresses + 3,
                                                         bitmap_addresses + 4, 0},
            "interleaved scratch chains match a complete bitmap after excluding protected coordinates");

    auto gaps = take(paged::ReclamationCensus::create(bitmap_addresses + 5));
    success(gaps.mark(2));
    success(gaps.mark(2));
    success(gaps.mark(bitmap_addresses + 3));
    std::vector<std::pair<std::uint64_t, std::uint64_t>> runs;
    const auto record = [&](std::uint64_t start, std::uint64_t count) -> glifistore::Result<void> {
        runs.emplace_back(start, count);
        return {};
    };
    const std::vector<std::pair<std::uint64_t, std::uint64_t>> oracle{
        {1, 1}, {3, bitmap_addresses}, {bitmap_addresses + 4, 2}};
    require(take(gaps.visit_absent_runs(record)) == bitmap_addresses + 3 && runs == oracle,
            "absent intervals cross words and bands in exact order and clip the last band");
    runs.clear();
    require(take(take(paged::ReclamationCensus::create(0)).visit_absent_runs(record)) == 0 && runs.empty(),
            "an empty address space never dispatches a sparse interval");
    const auto rejected_runs =
        gaps.visit_absent_runs([&](std::uint64_t first, std::uint64_t count) -> glifistore::Result<void> {
            if (first == 3) {
                return paged::page_error(ErrorCode::io, "injected range rejection");
            }
            return record(first, count);
        });
    require(!rejected_runs && rejected_runs.error().code == ErrorCode::io && runs.size() == 1 &&
                runs.front() == oracle.front(),
            "a reached sparse range rejection retains exactly its accepted prefix");

    auto wide = take(paged::ReclamationCensus::create(paged::kMaxMaintenancePageIds));
    success(wide.mark(1));
    success(wide.mark(3));
    success(wide.mark(paged::kMaxMaintenancePageIds));
    require(take(wide.select({}, empty, std::span{selected}.first<2>())) == 2 && selected[0] == 2 &&
                selected[1] == 4,
            "the final admitted band can be marked without allocating a proportional bitmap");
}

void rejected_archives_preserve_files(const Scratch& scratch, const RecoveryFixture& fixture) {
    const auto base = fixture.base_main();
    const auto target = fixture.target_main();
    const auto complete = fixture.complete_wal();
    const auto reject = [&](std::string_view name, const std::vector<std::byte>& main,
                            const std::vector<std::byte>& wal, paged::Limits limits = {},
                            ErrorCode code = ErrorCode::corruption) {
        const auto path = scratch.path(name);
        write_file(path, main);
        write_file(wal_path(path), wal);
        const auto opened = paged::File::open(path, limits);
        require(!opened && opened.error().code == code, name);
        expect_pair(path, main, wal);
    };

    auto broken_image = complete;
    broken_image[kWalHeaderBytes + kFramePrefixBytes + kPageHeaderBytes] ^= std::byte{1};
    auto first_frame = std::span(broken_image).subspan(kWalHeaderBytes, kFrameBytes);
    store(first_frame, 16, 0, 4);
    store(first_frame, 16, checksum(first_frame), 4);
    seal_footer(broken_image);
    reject("replay verifies the image CRC inside a valid frame", base, broken_image);

    auto wrong_ordered_crc = complete;
    auto footer = std::span(wrong_ordered_crc).last(kFooterBytes);
    footer[24] ^= std::byte{1};
    store(footer, 28, 0, 4);
    store(footer, 28, checksum(footer), 4);
    reject("replay verifies the whole ordered checksum even with a valid footer", base, wrong_ordered_crc);

    const std::array unordered{fixture.added[1], fixture.added[0], fixture.added[2]};
    reject("unordered frames reject with every checksum valid", base,
           redo(fixture.identity, fixture.base, fixture.target, unordered));

    const std::array hole{fixture.added[0], root_set(fixture.identity, fixture.target, 2, 1)};
    reject("missing an intervening new page rejects", base,
           redo(fixture.identity, fixture.base, fixture.target, hole));

    auto wrong_role = fixture.added;
    wrong_role[2] = root_set(fixture.identity, fixture.target, 4, 2);
    reject("a complete log's target boundary is validated through its overlay", base,
           redo(fixture.identity, fixture.base, fixture.target, wrong_role));

    reject("a valid allocator role is deferred without rewriting its complete WAL", base,
           redo(fixture.identity, fixture.base, fixture.target, fixture.append_with_allocator()), {},
           ErrorCode::unsupported);
    const std::array reuse{page(fixture.identity, 7, 3, 2, {}), fixture.added[0], fixture.added[1],
                           fixture.added[2]};
    reject("an old frame outside the base credit set is rejected before any write", base,
           redo(fixture.identity, fixture.base, fixture.target, reuse));

    const std::array reserve{page(fixture.identity, 2, 4, 2, {}), fixture.added[1], fixture.added[2]};
    auto reserve_wal = redo(fixture.identity, fixture.base, fixture.target, reserve);
    reject("a complete log cannot create an unlisted Reserve page", base, reserve_wal);
    auto reserve_footer = std::span{reserve_wal}.last(kFooterBytes);
    reserve_footer[24] ^= std::byte{1};
    store(reserve_footer, 28, 0, 4);
    store(reserve_footer, 28, checksum(reserve_footer), 4);
    reject("Reserve detection cannot bypass validation of the ordered checksum", base, reserve_wal);

    auto invalid_peer = base;
    invalid_peer[kPageBytes + 64] ^= std::byte{1};
    reject("a broken peer with no complete WAL fails closed", invalid_peer, {});
    const auto missing_wal = scratch.path("invalid-peer-no-wal");
    write_file(missing_wal, invalid_peer);
    const auto no_wal = paged::File::open(missing_wal);
    require(!no_wal && no_wal.error().code == ErrorCode::corruption &&
                read_file(missing_wal) == invalid_peer && !std::filesystem::exists(wal_path(missing_wal)),
            "root rejection preserves main and leaves a missing WAL absent");

    auto divergent = target;
    std::ranges::copy(std::span(base).subspan(kPageBytes, kPageBytes), divergent.begin() + kPageBytes);
    reject("two individually valid but unequal roots need complete redo", divergent, {});

    paged::Limits quota;
    quota.wal_bytes = complete.size() - 1;
    reject("an otherwise valid complete WAL above the recovery quota is deferred", base, complete, quota,
           ErrorCode::limit);
    quota.wal_bytes = 1;
    const auto short_header = std::span{complete}.first(79);
    reject("a short WAL above the recovery quota is preserved", base,
           {short_header.begin(), short_header.end()}, quota, ErrorCode::limit);
}

#ifdef GLIFISTORE_VFS_FAULT_TESTING
/// An indexed relational frame can stay in its tail across a torn physical transfer.
void interrupted_relational_row_window() {
    using glifistore::Row;
    using glifistore::detail::PagedRowSpool;
    auto spool = take(PagedRowSpool::open(64 * 1024, PagedRowSpool::IdentityMode::values_only,
                                          PagedRowSpool::TransferMode::windowed));
    {
        auto split = take(PagedRowSpool::open(64 * 1024, PagedRowSpool::IdentityMode::values_only,
                                              PagedRowSpool::TransferMode::windowed));
        const Row embedded{{std::string(12000, 'x')}};
        const Row crossed{{std::string(6000, 'y')}};
        const auto start = take(split.append(embedded));
        const auto middle = take(split.append(crossed));
        const auto end = take(split.append(embedded));
        std::uint64_t next = 0;
        require(take(split.read(middle, &next)).values == crossed.values && next == end &&
                    take(split.read(start, &next)).values == embedded.values && next == middle &&
                    take(split.read(end)).values == embedded.values,
                "split, cached and pending bodies share checked extent and payload semantics");
    }
    const Row first{{std::string(12'000, 'a')}};
    const Row second{{std::string(6'000, 'b')}};
    const Row oversized{{std::string(19'000, 'c')}};
    const Row last{{std::int64_t{-5}}};
    const auto first_offset = take(spool.append(first));
    require(first_offset == 0, "windowed relational frames start at the same admitted extent");
    std::uint64_t next = 0;
    require(take(spool.read(first_offset, &next)).values == first.values,
            "an admitted frame is immediately readable in the private encoded tail");

    struct ScratchCut {
        bool fired = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& cut = *static_cast<ScratchCut*>(context);
            if (!cut.fired && event.path.native().ends_with("/payload") &&
                event.operation == fault::Operation::write && event.boundary == fault::Boundary::before) {
                cut.fired = true;
                return {fault::Effect::write_prefix, 37};
            }
            return {};
        }
    } scratch_cut;

    fault::Observer observer{&scratch_cut, ScratchCut::observe};
    {
        const fault::ObserverScope scope(observer);
        const auto interrupted = spool.append(second);
        require(scratch_cut.fired && !interrupted && interrupted.error().code == ErrorCode::io,
                "a failed tail flush rejects the reached append");
    }
    require(!spool.read(next) && take(spool.read(first_offset)).values == first.values,
            "the failed transfer admits no new locator and preserves the earlier tail image");

    const auto second_offset = take(spool.append(second));
    require(second_offset == next, "retry accepts the same next frame extent");
    const auto oversized_offset = take(spool.append(oversized));
    const auto last_offset = take(spool.append(last));
    require(take(spool.read(last_offset)).values == last.values &&
                take(spool.read(oversized_offset, &next)).values == oversized.values && next == last_offset &&
                take(spool.read(second_offset, &next)).values == second.values && next == oversized_offset &&
                take(spool.read(first_offset, &next)).values == first.values && next == second_offset,
            "transferred, oversized and pending frames preserve every value and successor on reverse replay");
}

/// A due checkpoint retries under the same owner until a full census and native barrier succeed.
void scheduled_physical_release(const Scratch& scratch) {
    const RetiredRootFixture fixture;
    const auto path = scratch.path("scheduled-sparse-release");
    const auto original = checkpoint(fixture.identity, fixture.base, fixture.original);
    write_file(path, original);
    write_file(wal_path(path), {});

    struct Attempts {
        std::size_t calls = 0;
        bool fail = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& target = *static_cast<Attempts*>(context);
            if (event.operation == fault::Operation::punch_hole &&
                event.boundary == fault::Boundary::before) {
                ++target.calls;
                if (target.fail) {
                    return {fault::Effect::fail_io};
                }
            }
            return {};
        }
    } attempts;

    fault::Observer observer{&attempts, Attempts::observe};
    const fault::ObserverScope scope(observer);
    for (const auto distance : {std::uint64_t{0}, std::numeric_limits<std::uint64_t>::max()}) {
        auto file = take(paged::File::open(path, {.checkpoint_release_interval = distance}));
        success(file->checkpoint());
        require(attempts.calls == 0, "disabled and below-threshold checkpoints avoid sparse calls");
    }
    const paged::Limits limits{.checkpoint_release_interval = fixture.base.generation};
    auto file = take(paged::File::open(path, limits));
    {
        const auto pinned =
            take(file->pin_page(fixture.descriptor(fixture.base).root, paged::PageKind::root_set));
        success(file->checkpoint());
        require(attempts.calls == 0 && std::ranges::equal(pinned.bytes(), fixture.original.back()),
                "pin defers the due traversal without invalidating the retained page");
    }
    attempts.fail = true;
    const auto interrupted = file->checkpoint();
    require(!interrupted && interrupted.error().code == ErrorCode::io && attempts.calls == 1,
            "a failed physical submission remains observable after checkpoint");
    expect_pair(path, original, {});
    attempts.fail = false;
    const auto retry = file->checkpoint();
    if (!retry && retry.error().code == ErrorCode::unsupported) {
        expect_pair(path, original, {});
        return;
    }
    success(retry);
    success(file->checkpoint());
    require(attempts.calls == 2, "successful retry consumes the due generation exactly once");
    require(take(file->release_unreachable_space()) == 1 && attempts.calls == 3,
            "explicit release bypasses the scheduler without recursive admission");
    success(file->checkpoint());
    require(attempts.calls == 3, "a completed census leaves the same generation idle");
    success(file->commit(fixture.descriptor(fixture.target), fixture.successor));
    success(file->checkpoint());
    require(attempts.calls == 3 && take(file->anchor()) == fixture.descriptor(fixture.target),
            "one successor is below the interval of two even on a previously admitted owner");
    file.reset();
    file = take(paged::File::open(path, limits));
    success(file->checkpoint());
    require(attempts.calls == 4 && take(file->anchor()) == fixture.descriptor(fixture.target),
            "reopen recomputes from the retained authority even when the range is already sparse");
}

/// A fresh alternating horizon rechecks authority and skips only owner-synchronized native ranges.
void synchronized_sparse_ranges(const Scratch& scratch) {
    const RetiredRootFixture fixture;
    const auto path = scratch.path("synchronized-absent-ranges");
    const auto original = checkpoint(fixture.identity, fixture.base, fixture.original);
    const paged::Limits limits{.checkpoint_release_interval = 1};

    struct Events {
        std::size_t holes = 0;
        std::size_t barriers = 0;
        std::uint64_t offset = 0;
        std::uint64_t length = 0;
        bool reject_barrier = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& target = *static_cast<Events*>(context);
            if (event.boundary == fault::Boundary::before) {
                if (event.operation == fault::Operation::punch_hole) {
                    ++target.holes;
                    target.offset = event.offset;
                    target.length = event.requested;
                } else if (event.operation == fault::Operation::sync &&
                           !event.path.native().ends_with(".wal")) {
                    ++target.barriers;
                    if (target.reject_barrier) {
                        return {fault::Effect::fail_io};
                    }
                }
            }
            return {};
        }
    } observed;

    const auto opened = [&] {
        write_file(path, original);
        write_file(wal_path(path), {});
        return take(paged::File::open(path, limits));
    };
    auto file = opened();
    const auto run = [&](bool reject_barrier = false) {
        observed = {};
        observed.reject_barrier = reject_barrier;
        fault::Observer observer{&observed, Events::observe};
        const fault::ObserverScope scope(observer);
        return file->checkpoint();
    };
    const auto first = run();
    if (!first && first.error().code == ErrorCode::unsupported) {
        expect_pair(path, original, {});
        return;
    }
    success(first);
    require(observed.holes == 1 && observed.offset == kDataStart + kPageBytes &&
                observed.length == kPageBytes && observed.barriers == 1,
            "first maintenance submits the single absent page and synchronizes its physical owner");
    success(file->commit(fixture.descriptor(fixture.target), fixture.successor));
    success(run());
    require(observed.holes == 0 && observed.barriers == 0,
            "root rotation with an unchanged absent page needs neither a punch nor a main barrier");

    const TestRoot fourth{4, 4, 4};
    const std::array<TestImage, 1> appended{root_set(fixture.identity, fourth, 0, 0, {}, {1, 3})};
    success(file->commit(fixture.descriptor(fourth), appended));
    const auto failed_barrier = run(true);
    require(!failed_barrier && failed_barrier.error().code == ErrorCode::io && observed.holes == 1 &&
                observed.offset == kDataStart + 2 * kPageBytes && observed.length == kPageBytes &&
                observed.barriers == 1,
            "the earlier synchronized prefix is clipped but the newly reached interval needs a barrier");
    success(run());
    require(observed.holes == 1 && observed.offset == kDataStart + 2 * kPageBytes &&
                observed.length == kPageBytes && observed.barriers == 1,
            "an interrupted barrier never installs the new native witness");
    {
        observed = {};
        fault::Observer observer{&observed, Events::observe};
        const fault::ObserverScope scope(observer);
        require(take(file->release_unreachable_space()) == 2 && observed.holes == 1 &&
                    observed.offset == kDataStart + kPageBytes && observed.length == 2 * kPageBytes &&
                    observed.barriers == 1,
                "manual maintenance always submits the entire proved run and returns its original count");
    }
    const TestRoot fifth{5, 5, 5};
    const std::array<TestImage, 1> newest{root_set(fixture.identity, fifth, 0, 0, {}, {4, 4})};
    success(file->commit(fixture.descriptor(fifth), newest));
    success(run());
    require(observed.holes == 1 && observed.offset == kDataStart && observed.length == kPageBytes &&
                observed.barriers == 1,
            "a newly absent prefix precedes the retained already synchronized suffix");
    file.reset();
    file = take(paged::File::open(path, limits));
    success(run());
    require(observed.holes == 1 && observed.offset == kDataStart && observed.length == 3 * kPageBytes &&
                observed.barriers == 1,
            "reopen forgets every native range receipt and repeats the whole independent proof");
    file.reset();

    file = opened();
    success(run());
    require(take(file->reclaim_pages()) == 1 && take(file->root_set()).credits[0] == 2,
            "ordinary durable reclamation writes a Reserve over the previous physical hole");
    const std::array consumed{page(fixture.identity, 7, 2, 4, std::array{std::byte{0x6B}}), appended.front()};
    success(file->commit(fixture.descriptor(fourth), consumed));
    success(run());
    require(observed.holes == 1 && observed.offset == kDataStart + kPageBytes &&
                observed.length == 2 * kPageBytes && observed.barriers == 1,
            "an intervening old image invalidates the historical sparse address before it dies again");
    const auto main = read_file(path);
    require(std::ranges::all_of(std::span(main).subspan(kDataStart + kPageBytes, 2 * kPageBytes),
                                [](std::byte cell) { return cell == std::byte{}; }) &&
                take(file->anchor()) == fixture.descriptor(fourth),
            "the checked retired Reserve successor is absent again under exactly the new pair");
}

/// A sparse call can fail around any effective prefix without introducing a private generation.
void interrupted_physical_release(const Scratch& scratch) {
    const RetiredRootFixture fixture;
    const auto path = scratch.path("sparse-maintenance-cut");
    const auto stable = checkpoint(fixture.identity, fixture.base, fixture.original);
    auto sparse = stable;
    std::ranges::fill(std::span(sparse).subspan(kDataStart + kPageBytes, kPageBytes), std::byte{});

    struct Cut {
        fault::Operation operation;
        fault::Boundary boundary;
        bool reached = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& target = *static_cast<Cut*>(context);
            if (event.operation == target.operation && event.boundary == target.boundary) {
                target.reached = true;
                return {fault::Effect::fail_io};
            }
            return {};
        }
    };

    for (const auto operation : {fault::Operation::punch_hole, fault::Operation::sync}) {
        for (const auto boundary : {fault::Boundary::before, fault::Boundary::after}) {
            write_file(path, stable);
            write_file(wal_path(path), {});
            auto file = take(paged::File::open(path));
            success(file->checkpoint());
            Cut cut{operation, boundary};
            fault::Observer observer{&cut, Cut::observe};
            {
                const fault::ObserverScope scope(observer);
                const auto failed = file->release_unreachable_space();
                if (!failed && failed.error().code == ErrorCode::unsupported) {
                    expect_pair(path, stable, {});
                    return;
                }
                require(cut.reached && !failed && failed.error().code == ErrorCode::io &&
                            take(file->anchor()) == fixture.descriptor(fixture.base),
                        "a physical maintenance failure retains definite authority");
            }
            const bool before_release =
                operation == fault::Operation::punch_hole && boundary == fault::Boundary::before;
            expect_pair(path, before_release ? stable : sparse, {});
            file.reset();
            file = take(paged::File::open(path));
            require(take(file->anchor()) == fixture.descriptor(fixture.base),
                    "every deallocation cut reopens the exact acknowledged generation");
            const auto retry = file->release_unreachable_space();
            if (!retry && retry.error().code == ErrorCode::unsupported) {
                expect_pair(path, stable, {});
                return;
            }
            require(take(retry) == 1, "fresh independent census retries the failed range");
            expect_pair(path, sparse, {});
        }
    }
}

/// A torn private window preserves its admitted marks and can retry the same slot.
void interrupted_reclamation_census() {
    constexpr std::uint64_t bitmap_addresses = 8 * kPageBytes;
    constexpr std::uint64_t window_marks = (kPageBytes - 3 * sizeof(std::uint32_t)) / sizeof(std::uint32_t);
    auto census = take(paged::ReclamationCensus::create(bitmap_addresses + 1));
    for (std::uint64_t id = 1; id <= window_marks; ++id) {
        success(census.mark(id));
    }

    struct ScratchCut {
        std::size_t writes = 0;
        bool unlinked = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& cut = *static_cast<ScratchCut*>(context);
            if (event.operation == fault::Operation::write && event.boundary == fault::Boundary::before &&
                event.path.native().ends_with("/payload")) {
                ++cut.writes;
                std::error_code error;
                cut.unlinked = !std::filesystem::exists(event.path, error) && !error;
                return {fault::Effect::write_prefix, 37};
            }
            return {};
        }
    } scratch_cut;

    fault::Observer observer{&scratch_cut, ScratchCut::observe};
    {
        const fault::ObserverScope scope(observer);
        const auto interrupted = census.mark(window_marks + 1);
        require(scratch_cut.writes == 1 && scratch_cut.unlinked && !interrupted &&
                    interrupted.error().code == ErrorCode::io,
                "one full native window can fail after a private partial transfer");
    }
    std::array<std::uint64_t, 2> selected{};
    require(take(census.select({}, {}, selected)) == selected.size() &&
                selected == std::array<std::uint64_t, 2>{window_marks + 1, window_marks + 2},
            "failed window does not consume any marks or publish a short page");
    success(census.mark(window_marks + 1));
    require(take(census.select({}, {}, selected)) == selected.size() &&
                selected == std::array<std::uint64_t, 2>{window_marks + 2, window_marks + 3},
            "retry replaces the partial append and keeps the same ordered census");
}

struct CutPoint {
    std::string_view name;
    bool wal;
    fault::Operation operation;
    fault::Boundary boundary;
    std::uint64_t offset;
    std::size_t occurrence;
    std::size_t prefix_bytes;
    bool recovers_target;
    bool exhaust_diagnostic = false;
};

struct Injection {
    const CutPoint& cut;
    const std::filesystem::path& path;
    std::size_t remaining = cut.occurrence;
    bool fired = false;
    bool wrote_prefix = false;
    std::optional<glifistore::test::AllocationFailure> exhausted{};
    bool after_wal_arm = false;
    bool log_write_started = false;
    bool no_space = false;

    /// Matches the file, operation and occurrence before injecting a single I/O cut.
    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& injection = *static_cast<Injection*>(context);
        const auto& cut = injection.cut;
        if (event.path != injection.path) {
            return {};
        }
        if (event.operation == fault::Operation::write && event.boundary == fault::Boundary::before) {
            injection.log_write_started = true;
        }
        if ((injection.after_wal_arm && event.operation == fault::Operation::sync &&
             !injection.log_write_started) ||
            event.operation != cut.operation || event.offset != cut.offset) {
            return {};
        }
        if (injection.fired) {
            if (event.boundary == fault::Boundary::partial && event.completed == cut.prefix_bytes) {
                injection.wrote_prefix = true;
            }
            return {};
        }
        if (event.boundary != cut.boundary || --injection.remaining != 0) {
            return {};
        }
        injection.fired = true;
        if (cut.prefix_bytes != 0) {
            return {fault::Effect::write_prefix, cut.prefix_bytes};
        }
        if (cut.exhaust_diagnostic) {
            injection.exhausted.emplace();
            return {fault::Effect::fail_diagnostic_allocation};
        }
        return {injection.no_space ? fault::Effect::fail_no_space : fault::Effect::fail_io, 0};
    }
};

enum class PrefixStop { frame, no_space, before_sync, after_sync, home, acknowledged };

constexpr std::array prefix_stops{std::pair{"frame", PrefixStop::frame},
                                  std::pair{"full", PrefixStop::no_space},
                                  std::pair{"before-sync", PrefixStop::before_sync},
                                  std::pair{"after-sync", PrefixStop::after_sync},
                                  std::pair{"home", PrefixStop::home},
                                  std::pair{"acknowledged", PrefixStop::acknowledged}};
constexpr std::size_t kTornFrameBytes = kFramePrefixBytes + 53;
constexpr std::size_t kTornHomeBytes = 71;

/// Stop inside native transport, before the doomed statement can unwind or the owner can close.
struct PrefixStopObserver {
    const std::filesystem::path& main;
    const std::filesystem::path& wal;
    PrefixStop point;
    std::uint64_t frame;
    std::uint64_t home;
    bool refused = false;

    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& cut = *static_cast<PrefixStopObserver*>(context);
        const bool at_log = event.path == cut.wal;
        const bool at_frame = cut.point == PrefixStop::frame && at_log && event.offset == cut.frame;
        const bool at_home =
            cut.point == PrefixStop::home && event.path == cut.main && event.offset == cut.home;
        if (event.operation == fault::Operation::write) {
            if (cut.point == PrefixStop::no_space && at_log && event.offset == cut.frame + kFrameBytes &&
                event.boundary == fault::Boundary::before) {
                cut.refused = true;
                return {fault::Effect::fail_no_space};
            }
            if ((at_frame || at_home) && event.boundary == fault::Boundary::before) {
                return {fault::Effect::write_prefix, at_frame ? kTornFrameBytes : kTornHomeBytes};
            }
        }
        const bool torn = event.operation == fault::Operation::write &&
                          event.boundary == fault::Boundary::partial &&
                          ((at_frame && event.completed == kTornFrameBytes) ||
                           (at_home && event.completed == kTornHomeBytes));
        const bool barrier =
            at_log && event.operation == fault::Operation::sync &&
            ((cut.point == PrefixStop::before_sync && event.boundary == fault::Boundary::before) ||
             (cut.point == PrefixStop::after_sync && event.boundary == fault::Boundary::after));
        if (torn || barrier) {
            // The owned parent reaps this stopped process. Any return must fail the child witness.
            static_cast<void>(glifistore::platform::benchmark_process_loss_stop());
            return {fault::Effect::fail_io};
        }
        return {};
    }
};

/// Operate exclusively on the exact empty-redo fixture supplied by the owning parent.
void stop_deferred_successor(const std::filesystem::path& path, std::string_view name) {
    const auto selected = std::ranges::find(prefix_stops, name,
                                            [](const auto& entry) { return std::string_view{entry.first}; });
    require(selected != prefix_stops.end(), "unknown automatic prefix stop");
    const DeferredHomeFixture fixture;
    const auto log = wal_path(path);
    expect_pair(path, fixture.first.base_main(), {});
    auto file = take(paged::File::open(path, {.enable_small_deferred_commit = true}));
    success(file->commit(fixture.first.descriptor(), fixture.first.images));
    const auto prefix = fixture.first_archive(true);
    const auto provisional = fixture.first.provisional_main();
    expect_pair(path, provisional, prefix);
    PrefixStopObserver cut{path, log, selected->second, prefix.size() + kWalHeaderBytes, provisional.size()};
    fault::Observer observer{&cut, PrefixStopObserver::observe};
    const fault::ObserverScope scope(observer);
    const auto outcome = file->commit(fixture.descriptor(), fixture.images);
    if (cut.point == PrefixStop::acknowledged) {
        require(outcome && take(file->anchor()) == fixture.descriptor(),
                "the successor acknowledgement precedes the final stop");
    } else {
        require(cut.refused && !outcome && outcome.error().code == ErrorCode::indeterminate &&
                    !file->anchor(),
                "the injected no-space error reaches the armed owner");
    }
    success(glifistore::platform::benchmark_process_loss_stop());
}

/// Kill a real stopped child, inspect the raw storage pair and require exact idempotent native replay.
void deferred_process_loss(const Scratch& scratch, const std::filesystem::path& executable) {
    const DeferredHomeFixture fixture;
    const auto path = scratch.path("deferred-process-loss");
    const auto prior = fixture.first.provisional_main();
    const auto full = fixture.archive(true);
    const auto frame = fixture.first_archive(true).size() + kWalHeaderBytes;
    for (const auto& [name, point] : prefix_stops) {
        write_file(path, fixture.first.base_main());
        write_file(wal_path(path), {});
        std::array<std::string, 4> arguments{executable.string(), "--interrupt-deferred", path.string(),
                                             name};
        success(glifistore::platform::benchmark_interrupt_child_process(arguments));
        const bool complete = point != PrefixStop::frame && point != PrefixStop::no_space;
        const auto size =
            complete ? full.size() : frame + (point == PrefixStop::frame ? kTornFrameBytes : kFrameBytes);
        expect_file_exact(wal_path(path), std::span{full}.first(size));
        auto visible = prior;
        if (point == PrefixStop::home || point == PrefixStop::acknowledged) {
            const auto payload = std::as_bytes(std::span{fixture.images});
            visible.append_range(payload.first(point == PrefixStop::home ? kTornHomeBytes : payload.size()));
        }
        expect_file_exact(path, visible);
        const auto installed = complete ? fixture.installed() : fixture.first.target_main(true);
        for (int attempt = 0; attempt < 2; ++attempt) {
            const auto reopened = take(paged::File::open(path));
            require(take(reopened->anchor()) ==
                        (complete ? fixture.descriptor() : fixture.first.descriptor()),
                    name);
            expect_pair(path, installed, {});
        }
    }
    std::cout << "V3 native process loss: " << prefix_stops.size()
              << " stopped children killed and reaped, exact deferred bytes and two opens each\n";
}

/// Stop the copying owner without unwinding either target cleanup guard.
void stop_backup_installation(const std::filesystem::path& source, const std::filesystem::path& target,
                              std::string_view mode) {
    const auto file = take(paged::File::open(source));
    if (mode == "--interrupt-backup-linked") {
        paged::backup_testing::after_link = []() noexcept {
            static_cast<void>(glifistore::platform::benchmark_process_loss_stop());
        };
        success(file->backup_to(target));
        return;
    }
    const bool installed = mode == "--interrupt-backup-installed";

    struct Stop {
        std::filesystem::path member;
        fault::Boundary boundary;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            const auto& stop = *static_cast<Stop*>(context);
            if (event.operation == fault::Operation::sync_parent && event.boundary == stop.boundary &&
                event.path == stop.member) {
                static_cast<void>(glifistore::platform::benchmark_process_loss_stop());
                return {fault::Effect::fail_io};
            }
            return {};
        }
    } stop{installed ? target : wal_path(target),
           installed ? fault::Boundary::before : fault::Boundary::after};

    fault::Observer observer{&stop, Stop::observe};
    const fault::ObserverScope scope(observer);
    success(file->backup_to(target));
}

/// Keep all abandoned destinations isolated across successive losses of the same source owner.
void backup_process_loss(const Scratch& scratch, const std::filesystem::path& executable) {
    const DeferredHomeFixture fixture;
    const auto source = scratch.path("copy-loss-source");
    const auto orphan = scratch.path("copy-loss-private");
    const auto linked = scratch.path("copy-loss-linked");
    const auto uncertain = scratch.path("copy-loss-installed");
    const auto clean = scratch.path("copy-loss-clean");
    const auto restore_directory = source.parent_path() / "copy-loss-restore";
    const auto restored = restore_directory / linked.filename();
    const auto expected = fixture.first.target_main(false);
    auto private_image = orphan;
    private_image += ".tmp";
    auto retired = uncertain;
    retired += ".tmp";
    auto alias = linked;
    alias += ".tmp";
    write_file(source, expected);
    write_file(wal_path(source), {});
    const auto inspect_orphan = [&] {
        require(!std::filesystem::exists(orphan) && read_file(wal_path(orphan)).empty(),
                "a synchronized orphan WAL cannot promote its private sibling");
        expect_file_exact(private_image, expected);
    };
    const auto inspect_alias = [&] {
        expect_pair(linked, expected, {});
        expect_file_exact(alias, expected);
        require(std::filesystem::equivalent(linked, alias) && !std::filesystem::equivalent(source, linked) &&
                    !std::filesystem::equivalent(wal_path(source), wal_path(linked)) &&
                    !std::filesystem::exists(wal_path(alias)),
                "the private alias lends no second database or independent WAL authority");
    };
    const auto cut = [&](std::string_view mode, const std::filesystem::path& target) {
        std::array<std::string, 4> arguments{executable.string(), std::string(mode), source.string(),
                                             target.string()};
        success(glifistore::platform::benchmark_interrupt_child_process(arguments));
        expect_pair(source, expected, {});
        inspect_orphan();
    };
    cut("--interrupt-backup-sidecar", orphan);
    const auto missing = paged::File::open(orphan);
    require(!missing && missing.error().code == ErrorCode::io, "existing-only open needs an installed main");
    {
        const auto owner = take(paged::File::open(source));
        const auto declined = owner->backup_to(orphan);
        require(!declined && declined.error().code == ErrorCode::conflict,
                "the first private target stays quarantined on retry");
    }
    inspect_orphan();
    cut("--interrupt-backup-linked", linked);
    inspect_alias();
    {
        const auto owner = take(paged::File::open(source));
        for (const auto& occupied : {linked, alias}) {
            const auto retry = owner->backup_to(occupied);
            require(!retry && retry.error().code == ErrorCode::conflict &&
                        take(owner->anchor()) == fixture.first.descriptor(),
                    "neither surviving name may be reused after interrupted publication");
            inspect_alias();
        }
    }
    cut("--interrupt-backup-installed", uncertain);
    inspect_alias();
    require(!std::filesystem::exists(retired), "the installed main has retired its temporary alias");
    expect_pair(uncertain, expected, {});
    {
        const auto owner = take(paged::File::open(source));
        const auto occupied = owner->backup_to(uncertain);
        require(!occupied && occupied.error().code == ErrorCode::conflict &&
                    take(owner->anchor()) == fixture.first.descriptor(),
                "an unacknowledged installation is distinct from source uncertainty");
        success(owner->backup_to(clean));
    }
    inspect_orphan();
    inspect_alias();
    require(std::filesystem::create_directory(restore_directory), "restore uses a vacant directory");
    std::filesystem::copy_file(linked, restored);
    std::filesystem::copy_file(wal_path(linked), wal_path(restored));
    expect_pair(restored, expected, {});
    require(!std::filesystem::equivalent(linked, restored) &&
                !std::filesystem::equivalent(wal_path(linked), wal_path(restored)),
            "restore validates an independent copy of the canonical pair");
    require(!std::filesystem::equivalent(source, uncertain) && !std::filesystem::equivalent(source, clean) &&
                !std::filesystem::equivalent(uncertain, clean) &&
                !std::filesystem::equivalent(linked, clean) &&
                !std::filesystem::equivalent(linked, uncertain),
            "each installed image has its own file authority");
    for (const auto& member : {source, uncertain, clean, restored}) {
        for (int attempt = 0; attempt < 2; ++attempt) {
            const auto reopened = take(paged::File::open(member));
            require(take(reopened->anchor()) == fixture.first.descriptor(),
                    "clean reopen preserves both alternating slots after repeated process loss");
        }
        expect_pair(member, expected, {});
    }
    inspect_alias();
}

/// Refuse destination work for lack of space without changing the quota or filling the native volume.
void backup_no_space(const Scratch& scratch, const RecoveryFixture& fixture) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const auto source = scratch.path("copy-no-space-source");
    const auto expected = checkpoint(fixture.identity, kLargeStagedTarget, large_staged_images(fixture));
    const auto descriptor = wire_anchor(fixture, kLargeStagedTarget);
    write_file(source, expected);
    write_file(wal_path(source), {});
    const auto checked_copy = [&](const std::filesystem::path& member) {
        expect_file_exact(member, expected);
        expect_file_exact(wal_path(member), {});
    };
    constexpr std::size_t window = 256 * 1024;
    require(expected.size() > window, "the image spans multiple backup transfers");
    const std::array cuts{CutPoint{"copy-space-second-transfer", false, write, before, window, 1, 0, false},
                          CutPoint{"copy-space-wal-sync", true, sync, before, 0, 1, 0, false},
                          CutPoint{"copy-space-wal-parent", true, sync_parent, before, 0, 1, 0, false},
                          CutPoint{"copy-space-installed-parent", false, sync_parent, before, 0, 1, 0, true}};

    struct Transfer {
        const std::filesystem::path& stage;
        Injection& refusal;
        std::uint64_t written = 0;
        std::uint64_t verified = 0;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& attempt = *static_cast<Transfer*>(context);
            if (event.path == attempt.stage && event.boundary == fault::Boundary::after) {
                if (event.operation == fault::Operation::write) {
                    attempt.written += event.completed;
                } else if (event.operation == fault::Operation::read) {
                    attempt.verified += event.completed;
                }
            }
            return Injection::observe(&attempt.refusal, event);
        }
    };

    auto file = take(paged::File::open(source));
    for (const auto& cut : cuts) {
        const auto target = scratch.path(cut.name);
        const auto log = wal_path(target);
        auto stage = target;
        stage += ".tmp";
        const auto& member = cut.wal ? log : cut.operation == write ? stage : target;
        Injection refusal{cut, member};
        refusal.no_space = true;
        Transfer trace{stage, refusal};
        fault::Observer observer{&trace, Transfer::observe, true};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->backup_to(target);
            const auto code = cut.recovers_target ? ErrorCode::indeterminate : ErrorCode::io;
            require(refusal.fired && !outcome && outcome.error().code == code &&
                        outcome.error().message ==
                            fault::injected_error(fault::Effect::fail_no_space).message,
                    cut.name);
        }
        const bool prefix = cut.operation == write;
        require(trace.written == (prefix ? window : expected.size()) &&
                    trace.verified == (prefix ? 0 : expected.size()),
                "the refused request follows exactly the admitted target prefix and verification");
        require(take(file->anchor()) == descriptor && file->checkpoint_records_for_writer() == 0 &&
                    !std::filesystem::exists(stage),
                "no destination failure poisons the settled source or preserves a normal private stage");
        checked_copy(source);
        if (cut.recovers_target) {
            checked_copy(target);
            const auto conflict = file->backup_to(target);
            require(!conflict && conflict.error().code == ErrorCode::conflict,
                    "an uncertain installed pair cannot be replaced");
        } else {
            require(!std::filesystem::exists(target) && !std::filesystem::exists(log),
                    "unwinding before installation frees both reserved target names");
        }
        const auto retry = cut.recovers_target ? scratch.path("copy-space-fresh") : target;
        success(file->backup_to(retry));
        checked_copy(retry);
        const auto reopened = take(paged::File::open(retry));
        require(take(reopened->anchor()) == descriptor, "the retry confirms the entire original snapshot");
        if (cut.recovers_target) {
            const auto installed = take(paged::File::open(target));
            require(take(installed->anchor()) == descriptor, "the quarantined pair independently reopens");
            checked_copy(target);
        }
    }
    file.reset();
    checked_copy(source);
    const auto original = take(paged::File::open(source));
    require(take(original->anchor()) == descriptor,
            "repeated destination refusal preserves the original authority on reopen");
}

/// Source checkpoint debt must settle before a retry can transfer even one private backup byte.
void interrupted_backup_settlement(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const DeferredHomeFixture fixture;
    const auto source = scratch.path("copy-prefix");
    const auto log = wal_path(source);
    const auto installed = fixture.installed();
    const auto archive = fixture.archive(true);
    const paged::Limits limits{.enable_small_deferred_commit = true};
    const std::array cuts{CutPoint{"backup-source-mirror", false, sync, before, 0, 2, 0, true},
                          CutPoint{"backup-source-retirement", true, sync, before, 0, 1, 0, true}};
    for (const auto& cut : cuts) {
        const auto target = scratch.path(cut.name);
        auto stage = target;
        stage += ".tmp";
        write_file(source, fixture.first.base_main());
        write_file(log, {});
        auto file = take(paged::File::open(source, limits));
        success(file->commit(fixture.first.descriptor(), fixture.first.images));
        success(file->commit(fixture.descriptor(), fixture.images));
        expect_pair(source, fixture.provisional(), archive);
        Injection injection{cut, cut.wal ? log : source};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->backup_to(target);
            require(injection.fired && !outcome && outcome.error().code == ErrorCode::io, cut.name);
        }
        require(!std::filesystem::exists(target) && !std::filesystem::exists(stage) &&
                    !std::filesystem::exists(wal_path(target)) &&
                    take(file->anchor()) == fixture.descriptor(),
                "failure to settle a prior acknowledgement cannot install any backup name");
        expect_file_exact(source, installed);
        expect_file_exact(log, cut.wal ? std::span<const std::byte>{} : std::span<const std::byte>{archive});

        struct Retry {
            const std::filesystem::path& wal;
            const std::filesystem::path& stage;
            bool retired = false;
            bool transferred = false;
            bool premature = false;

            static fault::Decision observe(void* context, const fault::Event& event) noexcept {
                auto& trace = *static_cast<Retry*>(context);
                if (event.path == trace.wal && event.operation == fault::Operation::sync &&
                    event.boundary == fault::Boundary::after) {
                    trace.retired = true;
                }
                if (event.path == trace.stage && event.operation == fault::Operation::write &&
                    event.boundary == fault::Boundary::before) {
                    trace.transferred = true;
                    trace.premature = trace.premature || !trace.retired;
                }
                return {};
            }
        } trace{log, stage};

        fault::Observer witness{&trace, Retry::observe};
        {
            const fault::ObserverScope scope(witness);
            success(file->backup_to(target));
        }
        require(trace.retired && trace.transferred && !trace.premature && !std::filesystem::exists(stage),
                "a same-owner retry settles pending WAL retirement before staging the verified extent");
        expect_pair(source, installed, {});
        expect_pair(target, installed, {});
        const auto copy = take(paged::File::open(target));
        require(take(copy->anchor()) == fixture.descriptor(),
                "the retry independently reopens the entire acknowledged chain");
    }
}

/// A lost return after a successful target directory barrier leaves the source independently reusable.
void interrupted_backup_parent_acknowledgement(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const DeferredHomeFixture fixture;
    const auto source = scratch.path("copy-parent-source");
    const auto target = scratch.path("copy-parent-installed");
    const auto next = scratch.path("copy-parent-retry");
    const auto installed = fixture.installed();
    write_file(source, fixture.first.base_main());
    write_file(wal_path(source), {});
    auto file = take(paged::File::open(source, {.enable_small_deferred_commit = true}));
    success(file->commit(fixture.first.descriptor(), fixture.first.images));
    success(file->commit(fixture.descriptor(), fixture.images));
    const CutPoint cut{"backup-parent-after", false, sync_parent, after, 0, 1, 0, true};
    Injection injection{cut, target};
    fault::Observer observer{&injection, Injection::observe};
    {
        const fault::ObserverScope scope(observer);
        const auto copied = file->backup_to(target);
        require(injection.fired && !copied && copied.error().code == ErrorCode::indeterminate,
                "loss after the destination parent barrier requires target reconciliation");
    }
    require(take(file->anchor()) == fixture.descriptor() && file->checkpoint_records_for_writer() == 0,
            "uncertain target acknowledgement leaves the source settled and usable");
    expect_pair(source, installed, {});
    expect_pair(target, installed, {});
    success(file->backup_to(next));
    file.reset();
    for (const auto& member : {source, target, next}) {
        const auto reopened = take(paged::File::open(member));
        require(take(reopened->anchor()) == fixture.descriptor(),
                "the source, uncertain target and independent retry each retain the same checked owner");
        expect_pair(member, installed, {});
    }
}

/// Check each native barrier against the exact recoverable generation.
void interrupted_deferred_home(const Scratch& scratch, bool automatic) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const DeferredHomeFixture fixture;
    const auto path = scratch.path("deferred-home-cuts");
    const auto log = wal_path(path);
    const auto base = fixture.first.base_main();
    const auto target = fixture.installed();
    const auto archive = fixture.archive();
    const paged::Limits limits{.enable_deferred_checkpoint = !automatic,
                               .enable_small_deferred_commit = automatic};
    auto staged = take(paged::StagedPageImages::create(fixture.first.images.size()));
    success(staged.append(std::span{fixture.first.images}));
    const auto prepare = [&] {
        write_file(path, base);
        write_file(log, {});
        auto file = take(paged::File::open(path, limits));
        success(file->commit(fixture.first.descriptor(), staged));
        return file;
    };

    struct Trace {
        const std::filesystem::path& path;
        const std::filesystem::path& log;
        std::array<char, 8> order{};
        std::size_t count = 0;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& state = *static_cast<Trace*>(context);
            if (event.operation == sync && event.boundary == before &&
                (event.path == state.path || event.path == state.log)) {
                if (state.count < state.order.size()) {
                    state.order[state.count] = event.path == state.path ? 'M' : 'W';
                }
                ++state.count;
            }
            return {};
        }
    };

    auto file = prepare();
    Trace trace{path, log};
    fault::Observer trace_observer{&trace, Trace::observe};
    {
        const fault::ObserverScope scope(trace_observer);
        success(file->commit(fixture.descriptor(), fixture.images));
        require(trace.count == 1 && trace.order.front() == 'W',
                "deferred acknowledgement synchronizes only its complete redo");
        expect_pair(path, fixture.provisional(), archive);
        success(file->checkpoint());
    }
    require(trace.count == 4 && std::string_view{trace.order.data(), trace.count} == "WMMW",
            "deferred multi-generation checkpoint installs both anchors before retirement");
    std::cout
        << "V3 " << (automatic ? "automatic small" : "explicit")
        << " deferred checkpoint witness: one WAL sync per fresh append; WMMW for append plus checkpoint\n";
    file.reset();
    expect_pair(path, target, {});

    const auto second_offset = static_cast<std::uint64_t>(fixture.first_archive().size());
    const auto second_home = static_cast<std::uint64_t>(fixture.first.provisional_main().size());
    const std::array append_cuts{
        CutPoint{"deferred-header-prefix", true, write, before, second_offset, 1, 23, false},
        CutPoint{"deferred-wal-sync", true, sync, before, 0, 1, 0, true},
        CutPoint{"deferred-home-prefix", false, write, before, second_home, 1, 49, true},
    };
    for (const auto& cut : append_cuts) {
        file = prepare();
        Injection injection{cut, cut.wal ? log : path};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->commit(fixture.descriptor(), fixture.images);
            require(injection.fired && !outcome && outcome.error().code == ErrorCode::indeterminate,
                    "armed deferred successor failure is indeterminate");
        }
        file.reset();
        file = take(paged::File::open(path));
        require(take(file->anchor()) ==
                    (cut.recovers_target ? fixture.descriptor() : fixture.first.descriptor()),
                "interrupted deferred append recovers the complete redo prefix");
        file.reset();
        expect_pair(path, cut.recovers_target ? target : fixture.first.target_main(true), {});
    }

    // Keep the actual pair from each failed attempt. Never reseed between recovery cuts.
    const auto interrupt_repairs = [&](const CutPoint& torn_slot) {
        auto interrupted = fixture.provisional();
        // The odd slot is installed first. A torn even slot therefore has a complete odd peer.
        if (torn_slot.offset == 0) {
            std::ranges::copy(std::span{target}.first(kPageBytes), interrupted.begin() + kPageBytes);
        }
        const auto slot = std::span{interrupted}.subspan(torn_slot.offset, torn_slot.prefix_bytes);
        std::ranges::copy(std::span{target}.first(torn_slot.prefix_bytes), slot.begin());
        expect_pair(path, interrupted, archive);
        const CutPoint full{"deferred-replay-full", false, write, before, second_home, 1, 0, true};
        const CutPoint retire{"deferred-replay-retire", true, resize, before, 0, 1, 0, true};
        const auto reject_open = [&](const CutPoint& point, bool no_space) {
            Injection repair{point, point.wal ? log : path};
            repair.no_space = no_space;
            fault::Observer observer{&repair, Injection::observe};
            const fault::ObserverScope scope(observer);
            const auto opened = paged::File::open(path);
            require(repair.fired && repair.wrote_prefix == (point.prefix_bytes != 0) && !opened &&
                        opened.error().code == ErrorCode::indeterminate,
                    point.name);
        };
        reject_open(full, true);
        expect_pair(path, interrupted, archive);
        reject_open(torn_slot, false);
        expect_pair(path, interrupted, archive);
        reject_open(retire, false);
        expect_pair(path, target, archive);
    };

    const std::array checkpoint_cuts{
        CutPoint{"deferred-first-anchor", false, write, before, kPageBytes, 1, 51, true},
        CutPoint{"deferred-first-sync", false, sync, before, 0, 1, 0, true},
        CutPoint{"deferred-second-anchor", false, write, before, 0, 1, 51, true},
        CutPoint{"deferred-second-sync", false, sync, before, 0, 2, 0, true},
        CutPoint{"deferred-retire", true, resize, before, 0, 1, 0, true},
        CutPoint{"deferred-retire-sync", true, sync, before, 0, 1, 0, true},
    };
    for (const auto& cut : checkpoint_cuts) {
        for (const bool retry_in_place : {true, false}) {
            file = prepare();
            success(file->commit(fixture.descriptor(), fixture.images));
            require(file->checkpoint_records_for_writer() == 2,
                    "both acknowledged deferred records count before checkpoint");
            Injection injection{cut, cut.wal ? log : path};
            fault::Observer observer{&injection, Injection::observe};
            {
                const fault::ObserverScope scope(observer);
                const auto outcome = file->checkpoint();
                require(injection.fired && !outcome && outcome.error().code == ErrorCode::io &&
                            take(file->anchor()) == fixture.descriptor(),
                        "checkpoint failure retains acknowledged logical target and retry authority");
            }
            require(file->checkpoint_records_for_writer() == 2,
                    "an interrupted deferred retirement keeps the exact count even after truncation");
            const bool repeated_repair = !retry_in_place && cut.prefix_bytes != 0;
            if (retry_in_place) {
                success(file->checkpoint());
            } else {
                file.reset();
                if (repeated_repair) {
                    require(injection.wrote_prefix, "checkpoint tore the selected anchor slot");
                    interrupt_repairs(cut);
                }
                file = take(paged::File::open(path));
            }
            require(take(file->anchor()) == fixture.descriptor() &&
                        file->checkpoint_records_for_writer() == 0,
                    "checkpoint retry or reopen settles the acknowledged generation exactly once");
            file.reset();
            expect_pair(path, target, {});
            if (repeated_repair) {
                const auto clean = take(paged::File::open(path));
                require(take(clean->anchor()) == fixture.descriptor() &&
                            clean->checkpoint_records_for_writer() == 0,
                        "another ordinary reopen retains the latest descriptor without retry debt");
                expect_pair(path, target, {});
            }
        }
    }

    // A reused successor needs the preceding fresh prefix settled before it arms.
    // Failure in that checkpoint retains the already acknowledged epoch and the retry obligation.
    file = prepare();
    const TestRoot reused{4, fixture.first.target.high_water, fixture.first.original.base.root, 1};
    const auto reused_anchor = fixture.first.original.descriptor(reused);
    const std::array<TestImage, 1> reused_images{
        alternating_root_set(fixture.first.original.identity, reused, fixture.first.target, {4, 3})};
    CutPoint drain_cut{"deferred-next-arm-checkpoint-sync", false, sync, before, 0, 1, 0, true};
    Injection drain_injection{drain_cut, path};
    fault::Observer drain_observer{&drain_injection, Injection::observe};
    {
        const fault::ObserverScope scope(drain_observer);
        const auto rejected = file->commit(reused_anchor, reused_images);
        require(drain_injection.fired && !rejected && rejected.error().code == ErrorCode::io &&
                    take(file->anchor()) == fixture.first.descriptor(),
                "failed prior checkpoint remains definite and leaves the acknowledged epoch readable");
    }
    expect_file_exact(log, fixture.first_archive());
    TestImage prior_root;
    success(file->read_page(fixture.first.descriptor().root, paged::PageKind::root_set, prior_root));
    require(prior_root == fixture.first.images.back(), "prior deferred epoch keeps exact transferred data");
    success(file->commit(reused_anchor, reused_images));
    expect_file_exact(log, aligned_redo(redo(fixture.first.original.identity, fixture.first.target, reused,
                                             reused_images, 1)));
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == reused_anchor && read_file(log).empty(),
            "same successor retries after settling the earlier checkpoint and recovers exactly");
    file.reset();

    for (const auto& cut : {CutPoint{"deferred-recovery-home", false, write, before, base.size(), 1, 7, true},
                            CutPoint{"deferred-recovery-anchor", false, write, before, 0, 1, 45, true},
                            CutPoint{"deferred-recovery-sync", false, sync, before, 0, 2, 0, true}}) {
        write_file(path, base);
        write_file(log, archive);
        Injection injection{cut, path};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto reopened = paged::File::open(path);
            require(injection.fired && !reopened && reopened.error().code == ErrorCode::indeterminate,
                    "interrupted deferred recovery retains all replay authority");
        }
        file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.descriptor(), "recovery cut retries the complete prefix");
        file.reset();
        expect_pair(path, target, {});
    }

    // Binding the original WAL takes its first barrier. The second retires the replayed chain.
    const std::array retirement{CutPoint{"replay-retire-before", true, resize, before, 0, 1, 0, true},
                                CutPoint{"replay-retire-after", true, resize, after, 0, 1, 0, true},
                                CutPoint{"replay-retire-sync-before", true, sync, before, 0, 2, 0, true},
                                CutPoint{"replay-retire-sync-after", true, sync, after, 0, 2, 0, true}};
    const auto reopen_latest = [&] {
        for (int attempt = 0; attempt < 2; ++attempt) {
            const auto checked = take(paged::File::open(path, limits));
            require(take(checked->anchor()) == fixture.descriptor(),
                    "interrupted replay and a second clean open both select the latest generation");
            expect_pair(path, target, {});
        }
    };

    // Distinguish the scan from the later replay by actual home progress, not the number of WAL reads.
    struct SuccessorReadCut {
        const std::filesystem::path& main;
        const std::filesystem::path& wal;
        std::uint64_t successor;
        fault::Boundary boundary;
        bool during_replay;
        bool installed_prefix = false;
        bool fired = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& cut = *static_cast<SuccessorReadCut*>(context);
            if (event.path == cut.main && event.operation == fault::Operation::write &&
                event.boundary == fault::Boundary::after) {
                cut.installed_prefix = true;
            }
            if (!cut.fired && cut.installed_prefix == cut.during_replay && event.path == cut.wal &&
                event.operation == fault::Operation::read && event.boundary == cut.boundary &&
                event.offset >= cut.successor) {
                cut.fired = true;
                return {fault::Effect::fail_io};
            }
            return {};
        }
    };

    const auto first_extent = fixture.first_archive().size();
    for (const bool replay : {false, true}) {
        for (const auto boundary : {before, after}) {
            write_file(path, base);
            write_file(log, archive);
            SuccessorReadCut cut{path, log, first_extent, boundary, replay};
            fault::Observer observer{&cut, SuccessorReadCut::observe, true};
            {
                const fault::ObserverScope scope(observer);
                const auto interrupted = paged::File::open(path, limits);
                require(cut.fired && !interrupted &&
                            interrupted.error().code == (replay ? ErrorCode::indeterminate : ErrorCode::io),
                        "a second-record transport failure retains the diagnostic of its recovery phase");
            }
            expect_pair(path, replay ? fixture.first.provisional_main() : base, archive);
            reopen_latest();
        }
    }
    for (const auto& cut : retirement) {
        write_file(path, base);
        write_file(log, archive);
        Injection injection{cut, log};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto interrupted = paged::File::open(path, limits);
            require(injection.fired && !interrupted && interrupted.error().code == ErrorCode::indeterminate,
                    cut.name);
        }
        const bool intact = cut.operation == resize && cut.boundary == before;
        expect_file_exact(path, target);
        expect_file_exact(log, intact ? std::span<const std::byte>{archive} : std::span<const std::byte>{});
        reopen_latest();
        // An unsynchronized truncation can also leave the complete earlier WAL visible on restart.
        if ((cut.operation == resize && cut.boundary == after) ||
            (cut.operation == sync && cut.boundary == before)) {
            write_file(log, archive);
            reopen_latest();
        }
    }
}

/// Verify automatic small-prefix dispatch at its actual byte bounds and explicit preferences.
void automatic_small_checkpoint_dispatch(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    using paged::Limits;
    constexpr auto frames = (paged::kRetainedWalBytes - kWalHeaderBytes - kFooterBytes) / kFrameBytes;
    static_assert(frames == 63);
    const Limits automatic{.enable_small_deferred_commit = true};
    require(
        Limits{}.deferred_frame_limit() == 0 && automatic.deferred_frame_limit() == frames &&
            Limits{.retain_small_redo = true, .enable_small_deferred_commit = true}.deferred_frame_limit() ==
                0 &&
            Limits{.enable_cow_commit = true, .enable_small_deferred_commit = true}.deferred_frame_limit() ==
                0 &&
            Limits{.enable_tail_intent = true, .enable_small_deferred_commit = true}.deferred_frame_limit() ==
                0 &&
            Limits{.enable_cow_commit = true,
                   .enable_deferred_checkpoint = true,
                   .enable_small_deferred_commit = true}
                    .deferred_frame_limit() == frames,
        "automatic prefix policy preserves the exact explicit dispatch priorities");

    const AlternatingFixture fixture;
    const auto path = scratch.path("automatic-small-checkpoint");
    const auto log = wal_path(path);
    const auto base = fixture.base_main();
    const auto prepare = [&](const Limits& limits) {
        write_file(path, base);
        write_file(log, {});
        return take(paged::File::open(path, limits));
    };

    struct Trace {
        const std::filesystem::path& path;
        const std::filesystem::path& log;
        std::uint64_t bytes = 0;
        std::array<char, 8> order{};
        std::size_t count = 0;
        bool armed = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& trace = *static_cast<Trace*>(context);
            if (event.boundary != before) {
                return {};
            }
            if (event.operation == write && event.path == trace.log) {
                trace.armed = true;
                trace.bytes += event.requested;
            } else if (trace.armed && event.operation == sync &&
                       (event.path == trace.log || event.path == trace.path)) {
                if (trace.count < trace.order.size()) {
                    trace.order[trace.count] = event.path == trace.log ? 'W' : 'M';
                }
                ++trace.count;
            }
            return {};
        }
    };

    const auto exercise = [&](TestRoot target, std::span<const TestImage> images, const Limits& limits,
                              std::span<const std::byte> archive, std::uint64_t bytes,
                              std::string_view order) {
        auto source = take(paged::StagedPageImages::create(images.size()));
        success(source.append(images));
        auto file = prepare(limits);
        Trace trace{path, log};
        fault::Observer observer{&trace, Trace::observe};
        {
            const fault::ObserverScope scope(observer);
            success(file->commit(fixture.descriptor(target), source));
        }
        require(trace.bytes == bytes && trace.count == order.size() &&
                    std::string_view{trace.order.data(), trace.count} == order,
                "small policy chooses exact bytes and acknowledgement synchronization order");
        expect_file_exact(log, archive);
        // Close without checkpoint. An ordinary owner recovers the exact retained generation.
        file.reset();
        expect_file_exact(log, archive);
        file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.descriptor(target) && read_file(log).empty(),
                "small automatic prefix reopens under the original low-level defaults");
        TestImage observed;
        success(file->read_page(fixture.descriptor(target).root, paged::PageKind::root_set, observed));
        require(observed == images.back(), "reopen preserves exact automatic target RootSet bytes");
    };

    for (const auto count : {frames, frames + 1}) {
        const TestRoot target{3, fixture.base.high_water + count, fixture.base.high_water + count, 1};
        std::vector<TestImage> images;
        images.reserve(static_cast<std::size_t>(count));
        for (auto id = fixture.base.high_water + 1; id < target.root; ++id) {
            const std::array payload{static_cast<std::byte>(id & 255U)};
            images.push_back(take(
                paged::encode_page(paged::PageKind::row, {id, 3}, wire_identity(fixture.identity), payload)));
        }
        images.push_back(alternating_root_set(fixture.identity, target, fixture.base));
        const auto full_extent = take(paged::wal_extent(count));
        if (count == frames) {
            const auto prefix = aligned_redo(redo(fixture.identity, fixture.base, target, images, 4));
            require(prefix.size() == paged::kRetainedWalBytes,
                    "maximum full-frame small prefix occupies exactly the retained bound");
            exercise(target, images, automatic, prefix, full_extent, "W");
        } else {
            exercise(target, images, automatic, {}, full_extent, "WMW");
        }
    }

    const TailIntentFixture small;
    const auto full_extent = take(paged::wal_extent(small.images.size()));
    const auto prefix =
        aligned_redo(redo(small.original.identity, small.original.base, small.target, small.images, 4));
    const auto installed =
        aligned_redo(redo(small.original.identity, small.original.base, small.target, small.images, 1));
    exercise(small.target, small.images, {}, {}, full_extent, "WMW");
    exercise(small.target, small.images, {.retain_small_redo = true, .enable_small_deferred_commit = true},
             installed, full_extent, "WM");
    exercise(small.target, small.images, {.enable_cow_commit = true, .enable_small_deferred_commit = true},
             {}, paged::kTailIntentMetadataBytes, "WMW");
    exercise(small.target, small.images,
             {.enable_tail_intent = true, .tail_intent_min_frames = 1, .enable_small_deferred_commit = true},
             {}, paged::kTailIntentMetadataBytes + paged::kTailCommitSealBytes, "WMWMW");
    exercise(
        small.target, small.images,
        {.enable_cow_commit = true, .enable_deferred_checkpoint = true, .enable_small_deferred_commit = true},
        prefix, full_extent, "W");
    auto file = prepare({.wal_bytes = full_extent - 1, .enable_small_deferred_commit = true});
    const auto rejected = file->commit(fixture.descriptor(small.target), small.images);
    require(!rejected && rejected.error().code == ErrorCode::limit,
            "automatic small policy preserves the logical quota before arm");
    expect_pair(path, base, {});
    std::cout
        << "V3 automatic small checkpoint witness: 63 frames W, 64 WMW; explicit mode priorities exact\n";
}

/// A fully synchronized fallback can defer just its existing single-record retirement.
void interrupted_installed_retirement(const Scratch& scratch, const RecoveryFixture& mirrored) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const TailIntentFixture fixture;
    const auto path = scratch.path("installed-retirement-cuts");
    const auto log = wal_path(path);
    const auto base = fixture.base_main();
    const auto target = fixture.target_main(false);
    const auto descriptor = fixture.descriptor();
    const auto ordinary =
        redo(fixture.original.identity, fixture.original.base, fixture.target, fixture.images);
    const auto marker = fixture.cow_wal();
    const auto sealed = fixture.sealed_wal();
    // The logical record fits exactly, while its required retained-mode alignment cannot fit.
    const auto quota = static_cast<std::uint64_t>(ordinary.size());
    const paged::Limits ordinary_limits{.wal_bytes = quota, .enable_deferred_checkpoint = true};
    const paged::Limits cow_limits{
        .wal_bytes = quota, .enable_cow_commit = true, .enable_deferred_checkpoint = true};
    const paged::Limits sealed_limits{.wal_bytes = quota,
                                      .enable_tail_intent = true,
                                      .tail_intent_min_frames = 1,
                                      .enable_deferred_checkpoint = true};
    auto staged = take(paged::StagedPageImages::create(fixture.images.size()));
    success(staged.append(std::span{fixture.images}));
    const auto prepare = [&](const paged::Limits& selected) {
        write_file(path, base);
        write_file(log, {});
        return take(paged::File::open(path, selected));
    };

    struct Trace {
        const std::filesystem::path& path;
        const std::filesystem::path& log;
        bool armed = false;
        std::array<char, 8> order{};
        std::size_t count = 0;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& trace = *static_cast<Trace*>(context);
            if (event.boundary == before) {
                if (event.operation == write && event.path == trace.log) {
                    trace.armed = true;
                }
                if (event.operation == sync && trace.armed &&
                    (event.path == trace.path || event.path == trace.log)) {
                    if (trace.count < trace.order.size()) {
                        trace.order[trace.count] = event.path == trace.path ? 'M' : 'W';
                    }
                    ++trace.count;
                }
            }
            return {};
        }
    };

    // Carry the actual pair across both failed opens. A short WAL after a visible truncation
    // still requires a barrier on this descriptor before any later arm can reuse the sidecar.
    const auto repeat_repair = [&](const std::vector<std::byte>& record, bool cow) {
        const auto repaired = fixture.target_main(!cow);
        const auto interrupt = [&](const CutPoint& point) {
            Injection repair{point, log};
            fault::Observer observer{&repair, Injection::observe};
            const fault::ObserverScope scope(observer);
            const auto failed = paged::File::open(path);
            require(repair.fired && !failed && failed.error().code == ErrorCode::indeterminate, point.name);
        };
        interrupt(CutPoint{"installed-replay-retire", true, resize, before, 0, 1, 0, true});
        expect_pair(path, repaired, record);
        // The first WAL barrier binds the existing record. The second retires the truncated log.
        interrupt(CutPoint{"installed-replay-sync", true, sync, before, 0, 2, 0, true});
        expect_pair(path, repaired, {});
        const auto retry = take(paged::File::open(path));
        require(take(retry->anchor()) == descriptor && retry->checkpoint_records_for_writer() == 0,
                "reopen after repeated cuts selects the acknowledged home generation");
        const CutPoint binding{"installed-empty-binding", true, sync, before, 0, 1, 0, true};
        Injection failure{binding, log};
        fault::Observer observer{&failure, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto failed = retry->settle_checkpoint();
            require(failure.fired && !failed && failed.error().code == ErrorCode::io &&
                        take(retry->anchor()) == descriptor && retry->checkpoint_records_for_writer() == 0,
                    "empty WAL barrier failure is definite and does not invent a record");
        }
        Trace trace{path, log, true};
        fault::Observer count{&trace, Trace::observe};
        {
            const fault::ObserverScope scope(count);
            success(retry->settle_checkpoint());
            success(retry->settle_checkpoint());
        }
        require(trace.count == 1 && trace.order.front() == 'W',
                "the retry synchronizes the empty binding exactly once");
        expect_pair(path, repaired, {});
    };

    const auto exercise = [&](const paged::Limits& limits, const std::vector<std::byte>& record,
                              std::string_view commit_order, bool cow) {
        auto file = prepare(limits);
        const auto snapshot = take(file->pin_root_epoch());
        Trace trace{path, log};
        fault::Observer observer{&trace, Trace::observe};
        {
            const fault::ObserverScope scope(observer);
            success(file->commit(descriptor, staged));
            require(trace.count == commit_order.size() &&
                        std::string_view{trace.order.data(), trace.count} == commit_order,
                    "fallback acknowledges only after its complete home synchronization sequence");
            expect_pair(path, target, record);
            TestImage observed;
            success(file->read_snapshot_page(*snapshot, snapshot->anchor().root, paged::PageKind::root_set,
                                             observed));
            require(observed == fixture.original.migrated.front(),
                    "retained installed fallback preserves the preceding root epoch");
            success(file->checkpoint());
        }
        require(trace.count == commit_order.size() + 1 && trace.order[commit_order.size()] == 'W',
                "checkpoint only synchronizes retirement of the already durable fallback");
        expect_pair(path, target, {});
        file.reset();

        for (const auto& cut : {CutPoint{"installed-retire-before", true, resize, before, 0, 1, 0, true},
                                CutPoint{"installed-retire-after", true, resize, after, 0, 1, 0, true},
                                CutPoint{"installed-sync-before", true, sync, before, 0, 1, 0, true},
                                CutPoint{"installed-sync-after", true, sync, after, 0, 1, 0, true}}) {
            for (const bool reopen : {false, true}) {
                file = prepare(limits);
                success(file->commit(descriptor, staged));
                require(file->checkpoint_records_for_writer() == 1,
                        "one synchronized standalone record still needs retirement");
                Injection injection{cut, log};
                fault::Observer cut_observer{&injection, Injection::observe};
                {
                    const fault::ObserverScope scope(cut_observer);
                    const auto failed = file->checkpoint();
                    require(injection.fired && !failed && failed.error().code == ErrorCode::io &&
                                take(file->anchor()) == descriptor,
                            "failed retirement rejects definitely while preserving the acknowledged epoch");
                }
                require(file->checkpoint_records_for_writer() == 1,
                        "the standalone obligation survives every retirement cut");
                const bool record_present = !read_file(log).empty();
                require(record_present == (cut.operation == resize && cut.boundary == before),
                        "only the refused truncation leaves the standalone record visible");
                expect_pair(path, target, record_present ? record : std::vector<std::byte>{});
                if (reopen) {
                    file.reset();
                    if (record_present) {
                        repeat_repair(record, cow);
                    }
                    file = take(paged::File::open(path));
                } else {
                    success(file->checkpoint());
                }
                require(take(file->anchor()) == descriptor && file->checkpoint_records_for_writer() == 0,
                        "retry or reopen discharges the installed record without regressing the target");
                file.reset();
                expect_pair(path, reopen && record_present && !cow ? fixture.target_main(true) : target, {});
            }
        }
    };
    exercise(ordinary_limits, ordinary, "WM", false);
    exercise(cow_limits, marker, "WM", true);
    exercise(sealed_limits, sealed, "WMWM", false);

    // Mirrored ordinary transport keeps both home synchronization barriers and exact full redo.
    write_file(path, mirrored.base_main());
    write_file(log, {});
    auto file = take(paged::File::open(path, ordinary_limits));
    Trace mirrored_trace{path, log};
    fault::Observer mirrored_observer{&mirrored_trace, Trace::observe};
    {
        const fault::ObserverScope scope(mirrored_observer);
        success(file->commit(wire_anchor(mirrored, mirrored.target), mirrored.added));
        require(mirrored_trace.count == 3 &&
                    std::string_view{mirrored_trace.order.data(), mirrored_trace.count} == "WMM",
                "mirrored fallback retains both home barriers before acknowledgement");
        expect_pair(path, mirrored.target_main(), mirrored.complete_wal());
        success(file->checkpoint());
    }
    require(mirrored_trace.count == 4 && mirrored_trace.order[3] == 'W',
            "mirrored fallback defers only retirement");
    file.reset();

    // A later COW arm may not reuse any byte while the previous marker's retirement is pending.
    file = prepare(cow_limits);
    success(file->commit(descriptor, staged));
    const TestRoot fourth{4, 8, 8, 1};
    const std::array<TestImage, 3> next{
        page(fixture.original.identity, 7, 6, 4, std::array{std::byte{0x76}}),
        page(fixture.original.identity, 3, 7, 4, std::array{std::byte{0x64}}),
        alternating_root_set(fixture.original.identity, fourth, fixture.target, {7, 4})};
    const auto next_descriptor = fixture.original.descriptor(fourth);
    const CutPoint drain_cut{"installed-next-arm", true, sync, before, 0, 1, 0, false};
    Injection failed_drain{drain_cut, log};
    fault::Observer drain_observer{&failed_drain, Injection::observe};
    {
        const fault::ObserverScope scope(drain_observer);
        const auto rejected = file->commit(next_descriptor, next);
        require(failed_drain.fired && !rejected && rejected.error().code == ErrorCode::io &&
                    take(file->anchor()) == descriptor,
                "a later COW arm waits for the previous marker's retirement sync");
    }
    expect_pair(path, target, {});
    success(file->commit(next_descriptor, next));
    require(read_file(log) == intent_metadata(fixture.original.identity, fixture.target, fourth, next, 3),
            "the next marker is installed only after successful prior retirement");
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == next_descriptor && read_file(log).empty(),
            "ordinary reopen recovers the later fully synchronized COW marker");
    std::cout
        << "V3 installed retirement witness: WM ordinary/COW, WMM mirrored, WMWM sealed; W checkpoint\n";
}

/// A consumed staging owner is released exactly after its last synchronous byte use.
void consuming_staged_publication(const Scratch& scratch, const RecoveryFixture& fixture) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const auto path = scratch.path("consuming-stage");
    const auto log = wal_path(path);
    const auto all = large_staged_images(fixture);
    const auto added = std::span{all}.subspan(fixture.original.size());
    const auto target = wire_anchor(fixture, kLargeStagedTarget);
    const auto expected = checkpoint(fixture.identity, kLargeStagedTarget, all);
    const auto record = redo(fixture.identity, fixture.base, kLargeStagedTarget, added);
    const auto prepare = [&](const paged::Limits& limits, std::span<const std::byte> base) {
        write_file(path, base);
        write_file(log, {});
        return take(paged::File::open(path, limits));
    };
    const auto stage = [&](std::span<const TestImage> images) {
        auto source = take(paged::StagedPageImages::create(images.size()));
        success(source.append(images));
        return source;
    };

    struct Trace {
        const std::filesystem::path& path;
        const std::filesystem::path& log;
        const paged::StagedPageImages& source;
        bool intent = false;
        bool fail_prearm_read = false;
        bool fail_release_sync = false;
        bool armed = false;
        bool fired = false;
        bool saw_marker = false;
        bool saw_released = false;
        bool lifetime_ok = true;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& trace = *static_cast<Trace*>(context);
            if (event.boundary != before) {
                return {};
            }
            if (event.path.native().ends_with("/payload") && event.operation == read) {
                trace.lifetime_ok &= trace.source.size() != 0;
                if (trace.fail_prearm_read && !trace.fired) {
                    trace.fired = true;
                    return {fault::Effect::fail_io, 0};
                }
            }
            if (event.path == trace.log && event.operation == write) {
                trace.armed = true;
            }
            if (!trace.armed || event.operation != sync) {
                return {};
            }
            if (trace.intent && event.path == trace.log && !trace.saw_marker) {
                trace.saw_marker = true;
                trace.lifetime_ok &= trace.source.size() != 0;
                return {};
            }
            const bool after_source = trace.intent ? event.path == trace.path : event.path == trace.log;
            if (after_source && !trace.saw_released) {
                trace.saw_released = true;
                trace.lifetime_ok &= trace.source.size() == 0;
                if (trace.fail_release_sync && !trace.fired) {
                    trace.fired = true;
                    return {fault::Effect::fail_io, 0};
                }
            }
            return {};
        }
    };

    auto file = prepare({}, fixture.base_main());
    auto source = stage(added);
    Trace prearm{path, log, source};
    prearm.fail_prearm_read = true;
    fault::Observer rejection_observer{&prearm, Trace::observe, true};
    {
        const fault::ObserverScope scope(rejection_observer);
        const auto rejected = file->commit(target, std::move(source));
        // C.64: consuming commit preserves its owner on a definite pre-arm failure.
        // NOLINTBEGIN(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        require(prearm.fired && !prearm.armed && !rejected && rejected.error().code == ErrorCode::io &&
                    source.size() == added.size() &&
                    take(file->anchor()) == wire_anchor(fixture, fixture.base),
                "consuming pre-arm scratch rejection preserves the exact reusable owner and base");
        // NOLINTEND(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    }
    expect_pair(path, fixture.base_main(), {});
    auto snapshot = take(file->pin_root_epoch());
    Trace release{path, log, source};
    release.fail_release_sync = true;
    fault::Observer release_observer{&release, Trace::observe, true};
    {
        const fault::ObserverScope scope(release_observer);
        const auto interrupted = file->commit(target, std::move(source));
        // C.64: after release the consuming commit leaves an empty staged descriptor.
        // NOLINTBEGIN(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        require(release.armed && release.fired && release.saw_released && release.lifetime_ok &&
                    !interrupted && interrupted.error().code == ErrorCode::indeterminate &&
                    source.size() == 0,
                "complete ordinary record releases the consumed scratch before the WAL sync");
        // NOLINTEND(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    }
    expect_file_exact(path, fixture.base_main());
    expect_file_exact(log, record);
    snapshot.reset();
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == target, "ordinary WAL recovery is independent of the released source");
    expect_file_exact(path, expected);
    expect_file_exact(log, {});
    file.reset();

    // Both borrowed and consuming calls retain their independent contracts when successful.
    file = prepare({}, fixture.base_main());
    source = stage(fixture.added);
    success(file->commit(wire_anchor(fixture, fixture.target), source));
    require(source.size() == fixture.added.size(), "borrowed staged commit leaves the owner available");
    file.reset();
    file = prepare({}, fixture.base_main());
    Trace small{path, log, source};
    fault::Observer small_observer{&small, Trace::observe, true};
    {
        const fault::ObserverScope scope(small_observer);
        success(file->commit(wire_anchor(fixture, fixture.target), std::move(source)));
    }
    // C.64: successful consuming commit leaves an empty staged descriptor.
    // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    require(small.saw_released && small.lifetime_ok && source.size() == 0,
            "short consuming transport also releases before synchronization without borrowing its scratch");
    expect_pair(path, fixture.target_main(), {});
    file.reset();

    // A provisional metadata record still needs its live source at the first WAL sync.
    const TailIntentFixture intent;
    for (const bool cow : {true, false}) {
        const paged::Limits limits{
            .enable_tail_intent = !cow, .tail_intent_min_frames = 1, .enable_cow_commit = cow};
        file = prepare(limits, intent.base_main());
        source = stage(intent.images);
        Trace trace{path, log, source, true};
        fault::Observer observer{&trace, Trace::observe, true};
        {
            const fault::ObserverScope scope(observer);
            success(file->commit(intent.descriptor(), std::move(source)));
        }
        // C.64: successful consuming commit leaves an empty staged descriptor.
        // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        require(trace.saw_marker && trace.saw_released && trace.lifetime_ok && source.size() == 0,
                "metadata transport retains its source until the complete checked home transfer");
        expect_pair(path, intent.target_main(false), {});
        file.reset();
    }
    file = prepare({.enable_cow_commit = true}, intent.base_main());
    source = stage(intent.images);
    Trace cow_cut{path, log, source, true};
    cow_cut.fail_release_sync = true;
    fault::Observer cow_observer{&cow_cut, Trace::observe, true};
    {
        const fault::ObserverScope scope(cow_observer);
        const auto interrupted = file->commit(intent.descriptor(), std::move(source));
        // C.64: the post-release failure leaves an empty staged descriptor.
        // NOLINTBEGIN(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        require(cow_cut.fired && cow_cut.saw_marker && cow_cut.saw_released && cow_cut.lifetime_ok &&
                    !interrupted && interrupted.error().code == ErrorCode::indeterminate &&
                    source.size() == 0,
                "COW synchronization fails after release with complete original marker authority");
        // NOLINTEND(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    }
    expect_pair(path, intent.target_main(false), intent.cow_wal());
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == intent.descriptor(),
            "COW marker recovers independently of released scratch");
    expect_pair(path, intent.target_main(false), {});
    file.reset();

    const DeferredHomeFixture deferred;
    file = prepare({.enable_deferred_checkpoint = true}, deferred.first.base_main());
    source = stage(deferred.first.images);
    Trace deferred_trace{path, log, source};
    fault::Observer deferred_observer{&deferred_trace, Trace::observe, true};
    {
        const fault::ObserverScope scope(deferred_observer);
        success(file->commit(deferred.first.descriptor(), std::move(source)));
    }
    // C.64: successful consuming commit leaves an empty staged descriptor.
    // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    require(deferred_trace.saw_released && deferred_trace.lifetime_ok && source.size() == 0,
            "deferred redo installation does not retain private staged bytes");
    expect_pair(path, deferred.first.provisional_main(), deferred.first_archive());
    success(file->checkpoint());
    expect_pair(path, deferred.first.target_main(false), {});
    std::cout << "V3 consuming staged witness: full redo releases before WAL sync, intent before home sync\n";
}

/// Exercise the actual large COW threshold without allocating all page images in memory.
void automatic_large_cow_dispatch(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    using paged::Limits;
    constexpr auto frames = Limits::kLargeCowCommitMinFrames;
    const AlternatingFixture fixture;
    const auto path = scratch.path("automatic-large-cow");
    const auto log = wal_path(path);
    const auto base = fixture.base_main();
    const auto prepare = [&](const Limits& limits) {
        write_file(path, base);
        write_file(log, {});
        return take(paged::File::open(path, limits));
    };
    const auto native_page = [&](std::uint64_t id) {
        const std::array payload{static_cast<std::byte>(id & 255U)};
        return take(
            paged::encode_page(paged::PageKind::row, {id, 3}, wire_identity(fixture.identity), payload));
    };
    const auto stage = [&](TestRoot target) {
        const auto count = target.high_water - fixture.base.high_water +
                           static_cast<std::uint64_t>(target.root <= fixture.base.high_water);
        auto source = take(paged::StagedPageImages::create(count));
        source.try_buffer_appends();
        const auto root = alternating_root_set(fixture.identity, target, fixture.base);
        if (target.root <= fixture.base.high_water) {
            success(source.append(root));
        }
        for (auto id = fixture.base.high_water + 1; id <= target.high_water; ++id) {
            success(source.append(id == target.root ? root : native_page(id)));
        }
        require(source.size() == count, "large dispatch source has exact frame count");
        return source;
    };

    struct Trace {
        const std::filesystem::path& path;
        const std::filesystem::path& log;
        std::uint64_t wal_bytes = 0;
        std::uint64_t main_bytes = 0;
        std::array<char, 8> order{};
        std::size_t count = 0;
        std::uint64_t binding_syncs = 0;
        bool armed = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& trace = *static_cast<Trace*>(context);
            if (event.boundary != before) {
                return {};
            }
            if (event.operation == write) {
                if (event.path == trace.log) {
                    trace.armed = true;
                    trace.wal_bytes += event.requested;
                } else if (event.path == trace.path) {
                    trace.main_bytes += event.requested;
                }
            } else if (!trace.armed && event.operation == sync && event.path == trace.log) {
                ++trace.binding_syncs;
            } else if (trace.armed && event.operation == sync &&
                       (event.path == trace.log || event.path == trace.path)) {
                if (trace.count < trace.order.size()) {
                    trace.order[trace.count] = event.path == trace.log ? 'W' : 'M';
                }
                ++trace.count;
            }
            return {};
        }
    };

    const auto exercise = [&](TestRoot target, const paged::StagedPageImages& source, const Limits& limits,
                              std::uint64_t wal_bytes, std::string_view order, bool decline_wide = false) {
        auto measured = limits;
        measured.collect_commit_metrics = true;
        auto file = prepare(measured);
        require(!file->last_commit_metrics(), "new file has no history receipt");
        Trace trace{path, log};
        fault::Observer observer{&trace, Trace::observe};
        {
            const fault::ObserverScope scope(observer);
            if (decline_wide) {
                glifistore::Result<void> committed;
                {
                    const glifistore::test::AllocationFailure smaller{
                        glifistore::test::AllocationLimits{.maximum_bytes = 33 * kPageBytes}};
                    committed = file->commit(fixture.descriptor(target), source);
                }
                success(std::move(committed));
            } else {
                success(file->commit(fixture.descriptor(target), source));
            }
        }
        require(trace.wal_bytes == wal_bytes && trace.main_bytes == (source.size() + 1) * kPageBytes &&
                    trace.count == order.size() && std::string_view{trace.order.data(), trace.count} == order,
                "large policy selects the exact existing WAL bytes and synchronization sequence");
        const auto report = file->last_commit_metrics();
        const auto expected = limits.enable_tail_intent ? glifistore::CommitProtocol::sealed_tail
                              : wal_bytes == paged::kTailIntentMetadataBytes
                                  ? glifistore::CommitProtocol::cow_intent
                                  : glifistore::CommitProtocol::ordinary_redo;
        const auto exclusion =
            expected != glifistore::CommitProtocol::ordinary_redo ? glifistore::CommitFallback::none
            : !limits.enable_large_cow_commit                     ? glifistore::CommitFallback::no_preference
            : target.root != target.high_water                    ? glifistore::CommitFallback::non_fresh_tail
                                               : glifistore::CommitFallback::frame_threshold;
        require(report && report->protocol == expected && report->fallback == exclusion &&
                    report->frames == source.size() && report->generation == target.generation &&
                    report->wal.write_bytes == trace.wal_bytes &&
                    report->main.write_bytes == trace.main_bytes &&
                    report->wal.syncs ==
                        trace.binding_syncs + static_cast<std::uint64_t>(std::ranges::count(order, 'W')) &&
                    report->main.syncs == static_cast<std::uint64_t>(std::ranges::count(order, 'M')) &&
                    report->main.sync_wait_ns <= report->publication_ns &&
                    report->wal.sync_wait_ns <= report->publication_ns,
                "acknowledged large dispatch agrees with native bytes, exclusions and barriers");
        if (wal_bytes == paged::kTailIntentMetadataBytes) {
            const auto width = decline_wide ? 32U : 64U;
            require(report->main.writes == (source.size() + width - 1) / width + 1,
                    "large intent issues one home transfer per admitted window and one parity anchor");
        }
        file.reset();
        file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.descriptor(target) && read_file(log).empty(),
                "large policy reopens in the ordinary low-level owner");
        TestImage observed;
        const auto first = fixture.base.high_water + 1;
        success(file->read_page({first, 3}, paged::PageKind::row, observed));
        require(observed == native_page(first), "large policy preserves the first fresh page exactly");
        const auto last = target.root == target.high_water ? target.high_water - 1 : target.high_water;
        success(file->read_page({last, 3}, paged::PageKind::row, observed));
        require(observed == native_page(last), "large policy preserves the final content page exactly");
    };
    require(!Limits{}.cow_frame_threshold() &&
                Limits{.enable_large_cow_commit = true}.cow_frame_threshold() == frames &&
                !Limits{.enable_tail_intent = true, .enable_large_cow_commit = true}.cow_frame_threshold() &&
                Limits{.enable_cow_commit = true, .enable_large_cow_commit = true}.cow_frame_threshold() == 1,
            "automatic policy and explicit preferences retain their exact admission thresholds");
    const Limits automatic{.enable_large_cow_commit = true, .enable_small_deferred_commit = true};
    const TestRoot large{3, fixture.base.high_water + frames, fixture.base.high_water + frames, 1};
    const auto full_extent = take(paged::wal_extent(frames));
    {
        const auto source = stage(large);
        exercise(large, source, automatic, paged::kTailIntentMetadataBytes, "WMW");
        exercise(large, source, automatic, paged::kTailIntentMetadataBytes, "WMW", true);
        exercise(large, source, {}, full_extent, "WMW");
        exercise(large, source, {.enable_tail_intent = true, .enable_large_cow_commit = true},
                 paged::kTailIntentMetadataBytes + paged::kTailCommitSealBytes, "WMWMW");
        {
            auto interrupted = prepare(automatic);
            const CutPoint cut{"wide-intent-home",   false, write, before, base.size(), 1,
                               33 * kPageBytes + 11, false};
            Injection injection{cut, path};
            fault::Observer observer{&injection, Injection::observe};
            {
                const fault::ObserverScope scope(observer);
                const auto result = interrupted->commit(fixture.descriptor(large), source);
                require(injection.fired && injection.wrote_prefix && !result &&
                            result.error().code == ErrorCode::indeterminate,
                        "an armed home cut in the second half of a wide window is indeterminate");
            }
            interrupted.reset();
            auto recovered = take(paged::File::open(path));
            require(take(recovered->anchor()) == fixture.descriptor(fixture.base),
                    "a short fresh tail rolls back to its exact predecessor");
            recovered.reset();
            expect_pair(path, base, {});
        }
        auto file = prepare({.wal_bytes = full_extent - 1, .enable_large_cow_commit = true});
        const auto rejected = file->commit(fixture.descriptor(large), source);
        require(!rejected && rejected.error().code == ErrorCode::limit &&
                    take(file->anchor()) == fixture.descriptor(fixture.base),
                "metadata-only large WAL may not bypass its complete logical frame quota");
        expect_pair(path, base, {});
    }
    const TestRoot below{3, large.high_water - 1, large.root - 1, 1};
    {
        const auto source = stage(below);
        exercise(below, source, automatic, take(paged::wal_extent(frames - 1)), "WMW");
    }
    const TestRoot reused{3, large.high_water - 1, fixture.first.root, 1};
    {
        const auto source = stage(reused);
        exercise(reused, source, automatic, full_extent, "WMW");
    }
    // Avoid retaining a large completed fixture through the remaining native fault inventory.
    write_file(path, base);
    write_file(log, {});
    std::cout << "V3 automatic large COW witness: " << frames << " frames, 160 WAL bytes vs " << full_extent
              << ", WMW; threshold-1, reuse and explicit opt-out ordinary; sealed WMWMW\n";
}

/// A two-record checkpoint must survive replacement of its predecessor page and interrupted replay.
void automatic_deferred_reuse_recovery(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const DeferredHomeFixture prefix;
    const auto& original = prefix.first.original;
    const auto path = scratch.path("automatic-deferred-reuse");
    const auto log = wal_path(path);
    const auto stable = prefix.installed();
    const TestRoot fifth{5, prefix.latest.high_water, prefix.first.target.root, 1};
    const auto target = original.descriptor(fifth);
    const std::array<TestImage, 1> images{
        alternating_root_set(original.identity, fifth, prefix.latest, {4, 3})};
    const auto installed = aligned_redo(redo(original.identity, prefix.latest, fifth, images, 1));
    const auto offset = kDataStart + (fifth.root - 1) * kPageBytes;
    auto recovered = stable;
    const auto encoded = anchor(original.identity, fifth);
    std::ranges::copy(encoded, recovered.begin());
    std::ranges::copy(encoded, recovered.begin() + kPageBytes);
    std::ranges::copy(images.front(), std::span{recovered}.subspan(offset, kPageBytes).begin());
    auto staged = take(paged::StagedPageImages::create(1));
    success(staged.append(images));
    const auto prepare = [&] {
        write_file(path, prefix.first.base_main());
        write_file(log, {});
        auto file = take(paged::File::open(path, {.enable_small_deferred_commit = true}));
        success(file->commit(prefix.first.descriptor(), prefix.first.images));
        success(file->commit(prefix.descriptor(), prefix.images));
        expect_pair(path, prefix.provisional(), prefix.archive(true));
        require(file->reusable_root_destination() == target.root,
                "the third publication reuses the first deferred root address");
        return file;
    };
    const std::array cuts{
        CutPoint{"reuse-second-checkpoint-anchor", false, write, before, 0, 1, 49, false},
        CutPoint{"reuse-new-footer", true, write, before, kWalHeaderBytes + kFrameBytes, 1, 11, false},
        CutPoint{"reuse-retired-page", false, write, before, offset, 1, 71, true},
        CutPoint{"reuse-new-anchor", false, write, before, kPageBytes, 2, 45, true},
    };
    for (const auto& cut : cuts) {
        auto file = prepare();
        Injection injection{cut, cut.wal ? log : path};
        fault::Observer observer{&injection, Injection::observe};
        const auto result = [&] {
            const fault::ObserverScope scope(observer);
            return file->commit(target, staged);
        }();
        const bool settling = cut.offset == 0;
        require(injection.fired && injection.wrote_prefix && !result &&
                    result.error().code == (settling ? ErrorCode::io : ErrorCode::indeterminate),
                cut.name);
        if (settling) {
            require(take(file->anchor()) == prefix.descriptor(), "the deferred generation remains usable");
            expect_file_exact(log, prefix.archive(true));
        } else if (cut.recovers_target) {
            expect_file_exact(log, installed);
        } else {
            expect_file_exact(log, std::span{installed}.first(cut.offset + cut.prefix_bytes));
        }
        file.reset();
        if (cut.offset == offset) {
            // Replay must replace the torn reused page before installing the second anchor.
            const CutPoint repair{"reuse-replay-second-anchor", false, write, before, 0, 1, 41, true};
            Injection replay{repair, path};
            fault::Observer hook{&replay, Injection::observe};
            {
                const fault::ObserverScope scope(hook);
                const auto opened = paged::File::open(path);
                require(replay.fired && replay.wrote_prefix && !opened &&
                            opened.error().code == ErrorCode::indeterminate,
                        repair.name);
            }
            expect_file_exact(log, installed);
        }
        for (int attempt = 0; attempt < 2; ++attempt) {
            const auto opened = take(paged::File::open(path));
            require(take(opened->anchor()) == (cut.recovers_target ? target : prefix.descriptor()), cut.name);
            expect_pair(path, cut.recovers_target ? recovered : stable, {});
        }
    }
}

/// A durable reused root must leave the log before a fresh deferred successor can arm.
void automatic_retained_deferred_transition(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const AlternatingFixture fixture;
    const auto path = scratch.path("automatic-retained-deferred");
    const auto log = wal_path(path);
    const auto installed = fixture.descriptor(fixture.target);
    const auto retained =
        aligned_redo(redo(fixture.identity, fixture.base, fixture.target, fixture.successor, 1));
    const TestRoot fourth{4, 3, 3, 1};
    const auto target = fixture.descriptor(fourth);
    const std::array<TestImage, 1> images{alternating_root_set(fixture.identity, fourth, fixture.target)};
    const auto deferred = aligned_redo(redo(fixture.identity, fixture.target, fourth, images, 4));
    const std::array pages{fixture.successor.front(), fixture.migrated.front(), images.front()};
    const auto recovered = checkpoint(fixture.identity, fourth, pages);
    const auto stable = fixture.target_main(false);
    auto staged = take(paged::StagedPageImages::create(1));
    success(staged.append(images));
    const auto prepare = [&] {
        write_file(path, fixture.base_main());
        write_file(log, {});
        auto file = take(
            paged::File::open(path, {.enable_small_deferred_commit = true, .collect_commit_metrics = true}));
        success(file->commit(installed, fixture.successor));
        expect_pair(path, stable, retained);
        const auto prior = file->last_commit_metrics();
        require(prior && prior->protocol == glifistore::CommitProtocol::retained_redo,
                "reusing the retired root installs the first record before acknowledgement");
        return file;
    };
    const auto reopen = [&](const paged::Anchor& expected, const std::vector<std::byte>& main) {
        for (int attempt = 0; attempt < 2; ++attempt) {
            const auto file = take(paged::File::open(path));
            require(take(file->anchor()) == expected,
                    "recovery and clean reopen agree on the acknowledged boundary");
            expect_pair(path, main, {});
        }
    };
    const auto interrupt = [&](paged::File& file, const CutPoint& cut) {
        Injection injection{cut, cut.wal ? log : path};
        fault::Observer observer{&injection, Injection::observe};
        const fault::ObserverScope scope(observer);
        const auto result = file.commit(target, staged);
        require(injection.fired && injection.wrote_prefix == (cut.prefix_bytes != 0) && !result, cut.name);
        return result.error().code;
    };
    const std::array settlement{
        CutPoint{"profile-truncate", true, resize, before, 0, 1, 0, false},
        CutPoint{"profile-sync", true, sync, before, 0, 1, 0, false},
    };
    for (const auto& cut : settlement) {
        auto file = prepare();
        require(interrupt(*file, cut) == ErrorCode::io && take(file->anchor()) == installed, cut.name);
        expect_file_exact(log, cut.operation == resize ? std::span<const std::byte>{retained}
                                                       : std::span<const std::byte>{});
        file.reset();
        reopen(installed, cut.operation == resize ? fixture.target_main(true) : stable);
    }
    const std::array armed{
        CutPoint{"profile-header", true, write, before, 0, 1, 23, false},
        CutPoint{"profile-footer", true, write, before, kWalHeaderBytes + kFrameBytes, 1, 13, false},
        CutPoint{"profile-wal-sync", true, sync, after, 0, 2, 0, true},
        CutPoint{"profile-home", false, write, before, stable.size(), 1, 51, true},
    };
    for (const auto& cut : armed) {
        auto file = prepare();
        require(interrupt(*file, cut) == ErrorCode::indeterminate, cut.name);
        const auto rejected = file->anchor();
        require(!rejected && rejected.error().code == ErrorCode::indeterminate,
                "the armed successor prevents further use of its owner");
        const auto prefix = cut.recovers_target ? deferred.size() : cut.offset + cut.prefix_bytes;
        expect_file_exact(log, std::span{deferred}.first(prefix));
        file.reset();
        reopen(cut.recovers_target ? target : installed, cut.recovers_target ? recovered : stable);
    }
    for (const bool retry : {false, true}) {
        auto file = prepare();
        if (retry) {
            require(interrupt(*file, settlement.back()) == ErrorCode::io, "retry the failed retirement sync");
        }
        success(file->commit(target, staged));
        const auto receipt = file->last_commit_metrics();
        require(receipt && receipt->protocol == glifistore::CommitProtocol::deferred_home &&
                    receipt->retirement == (retry ? glifistore::CommitRetirement::pending_retirement
                                                  : glifistore::CommitRetirement::profile_change) &&
                    receipt->prior_records == 1 && receipt->prior_wal_bytes == retained.size() &&
                    receipt->wal.syncs == 2 && receipt->main.syncs == 0,
                "installed retirement and fresh publication use distinct WAL barriers");
        auto provisional = stable;
        provisional.append_range(std::as_bytes(std::span{images}));
        expect_pair(path, provisional, deferred);
        file.reset();
        reopen(target, recovered);
    }
}

/// A checked small prefix must settle before an exact-threshold automatic COW intent can arm.
void automatic_deferred_cow_transition(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    constexpr auto frames = paged::Limits::kLargeCowCommitMinFrames;
    static_assert(frames == 4096);
    const paged::Limits automatic{.enable_large_cow_commit = true,
                                  .enable_small_deferred_commit = true,
                                  .collect_commit_metrics = true};
    const DeferredHomeFixture prefix;
    const auto& small = prefix.first;
    const auto& original = small.original;
    const auto path = scratch.path("automatic-deferred-cow");
    const auto log = wal_path(path);
    const auto stable = small.target_main(false);
    const auto archive = prefix.first_archive(true);
    const auto end = small.target.high_water + frames;
    const TestRoot large{4, end, end, 1};
    const auto descriptor = original.descriptor(large);
    const auto root = alternating_root_set(original.identity, large, small.target, {4, 3});
    const auto fresh = [&](std::uint64_t id) {
        const std::array payload{static_cast<std::byte>(id & 255U)};
        return take(paged::encode_page(paged::PageKind::row, {id, large.generation},
                                       wire_identity(original.identity), payload));
    };
    auto source = take(paged::StagedPageImages::create(frames));
    source.try_buffer_appends();
    for (auto id = small.target.high_water + 1; id < large.root; ++id) {
        success(source.append(fresh(id)));
    }
    success(source.append(root));
    const auto prepare = [&] {
        write_file(path, small.base_main());
        write_file(log, {});
        auto file = take(paged::File::open(path, automatic));
        success(file->commit(small.descriptor(), small.images));
        require(read_file(path) == small.provisional_main(), "small prefix retains the two stable anchors");
        require(read_file(log) == archive, "small prefix retains its aligned compact WAL");
        return file;
    };
    const auto verify = [&](TestRoot expected, const TestImage& expected_root) {
        const auto file = take(paged::File::open(path));
        const auto selected = take(file->anchor());
        require(selected == original.descriptor(expected) && read_file(log).empty() &&
                    std::filesystem::file_size(path) == take(paged::main_extent(expected.high_water)),
                "ordinary reopening settles exactly the selected automatic generation");
        TestImage image;
        success(file->read_page(selected.root, paged::PageKind::root_set, image));
        require(image == expected_root, "the recovered root retains its exact predecessor");
        success(file->read_page({4, 3}, paged::PageKind::catalog, image));
        require(image == small.images[1], "the acknowledged deferred catalog survives every cut");
        if (expected.generation >= large.generation) {
            for (const auto id : {small.target.high_water + 1, large.root - 1}) {
                success(file->read_page({id, large.generation}, paged::PageKind::row, image));
                require(image == fresh(id), "both ends of the admitted COW data are exact");
            }
        }
    };
    const auto interrupt = [&](paged::File& file, const CutPoint& cut) {
        Injection injection{cut, cut.wal ? log : path};
        fault::Observer observer{&injection, Injection::observe};
        const fault::ObserverScope scope(observer);
        const auto outcome = file.commit(descriptor, source);
        require(injection.fired && injection.wrote_prefix == (cut.prefix_bytes != 0) && !outcome, cut.name);
        return outcome.error().code;
    };

    // The first synchronization on each file belongs to the acknowledged predecessor.
    const std::array settlement{
        CutPoint{"transition-anchor", false, write, before, kPageBytes, 1, 53, false},
        CutPoint{"transition-main-sync", false, sync, before, 0, 1, 0, false},
        CutPoint{"transition-wal-truncate", true, resize, before, 0, 1, 0, false},
        CutPoint{"transition-wal-sync", true, sync, before, 0, 1, 0, false},
    };
    for (const auto& cut : settlement) {
        auto file = prepare();
        require(interrupt(*file, cut) == ErrorCode::io && take(file->anchor()) == small.descriptor() &&
                    source.size() == frames,
                "predecessor checkpoint failure precedes COW arm and preserves its staged caller");
        TestImage observed;
        success(file->read_page(small.descriptor().root, paged::PageKind::root_set, observed));
        require(observed == small.images.back(),
                "definite checkpoint failure leaves the prior root readable");
        expect_file_exact(log, cut.wal && cut.operation == sync ? std::span<const std::byte>{}
                                                                : std::span<const std::byte>{archive});
        file.reset();
        verify(small.target, small.images.back());
    }
    const auto tail_begin = static_cast<std::uint64_t>(stable.size());
    const std::array armed{
        CutPoint{"transition-header", true, write, before, 0, 1, 23, false},
        CutPoint{"transition-footer", true, write, before, kWalHeaderBytes, 1, 11, false},
        CutPoint{"transition-marker-sync", true, sync, after, 0, 2, 0, false},
        CutPoint{"transition-tail", false, write, before, tail_begin, 1, kPageBytes + 13, false},
        CutPoint{"transition-target-anchor", false, write, before, 0, 1, 53, true},
        CutPoint{"transition-target-sync", false, sync, before, 0, 2, 0, true},
        CutPoint{"transition-retirement", true, resize, before, 0, 3, 0, true},
        CutPoint{"transition-retirement-sync", true, sync, before, 0, 3, 0, true},
    };
    for (const auto& cut : armed) {
        auto file = prepare();
        require(interrupt(*file, cut) == ErrorCode::indeterminate, cut.name);
        const auto poisoned = file->anchor();
        require(!poisoned && poisoned.error().code == ErrorCode::indeterminate,
                "an armed transition requires reopening");
        const auto marker = read_file(log);
        if (cut.wal && cut.operation == write) {
            require(marker.size() == cut.offset + cut.prefix_bytes, "torn COW marker starts at offset zero");
        } else if (cut.wal && cut.operation == sync && cut.occurrence == 3) {
            require(marker.empty(), "retirement truncates the COW marker before its last barrier");
        } else {
            require(marker.size() == paged::kTailIntentMetadataBytes, "only the fixed COW marker survives");
            const auto header = take(paged::decode_wal_header(std::span{marker}.first(kWalHeaderBytes)));
            require(header.cow_intent() && header.base == small.descriptor() && header.target == descriptor &&
                        header.frame_count == frames,
                    "the armed marker starts from the acknowledged deferred target");
        }
        file.reset();
        if (cut.recovers_target) {
            verify(large, root);
        } else {
            verify(small.target, small.images.back());
        }
    }

    struct Barriers {
        const std::filesystem::path& path;
        const std::filesystem::path& log;
        std::array<char, 5> observed{};
        std::size_t count = 0;
        std::size_t wal_bytes = 0;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& trace = *static_cast<Barriers*>(context);
            if (event.boundary != before) {
                return {};
            }
            if (event.operation == write && event.path == trace.log) {
                trace.wal_bytes += event.requested;
            }
            if (event.operation == sync && (event.path == trace.path || event.path == trace.log)) {
                if (trace.count < trace.observed.size()) {
                    trace.observed[trace.count] = event.path == trace.path ? 'M' : 'W';
                }
                ++trace.count;
            }
            return {};
        }
    };

    auto file = prepare();
    Barriers trace{path, log};
    fault::Observer observer{&trace, Barriers::observe};
    {
        const fault::ObserverScope scope(observer);
        success(file->commit(descriptor, source));
    }
    require(trace.count == trace.observed.size() &&
                std::string_view{trace.observed.data(), trace.observed.size()} == "MWWMW" &&
                trace.wal_bytes == paged::kTailIntentMetadataBytes,
            "durable prefix settlement precedes the three-barrier automatic COW publication");
    const auto receipt = file->last_commit_metrics();
    require(receipt && receipt->protocol == glifistore::CommitProtocol::cow_intent &&
                receipt->retirement == glifistore::CommitRetirement::incompatible_successor &&
                receipt->prior_records == 1 && receipt->prior_wal_bytes == archive.size() &&
                receipt->main.syncs == 2 && receipt->wal.syncs == 3 &&
                receipt->wal.write_bytes == trace.wal_bytes,
            "owner includes acknowledged predecessor retirement in the COW receipt");
    file.reset();
    verify(large, root);

    file = prepare();
    require(interrupt(*file, settlement.front()) == ErrorCode::io, "retry starts at pending retirement");
    const auto prior = file->last_commit_metrics();
    require(prior && prior->generation == small.target.generation &&
                prior->protocol == glifistore::CommitProtocol::deferred_home && prior->wal.syncs == 2 &&
                prior->main.syncs == 0,
            "a declined successor retains the deferred receipt including the initial empty sidecar barrier");
    success(file->commit(descriptor, std::move(source)));
    // C.64: this consuming overload guarantees an empty stage after acknowledged adoption.
    // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    require(source.size() == 0 && take(file->anchor()) == descriptor && read_file(log).empty(),
            "retry retires the prior checkpoint and consumes the exact threshold source");
    const auto retried = file->last_commit_metrics();
    require(retried && retried->retirement == glifistore::CommitRetirement::pending_retirement,
            "an interrupted anchor installation keeps retirement precedence on retry");
    const TestRoot next{5, end + 1, end + 1, 1};
    const std::array<TestImage, 1> next_images{alternating_root_set(original.identity, next, large, {4, 3})};
    success(file->commit(original.descriptor(next), next_images));
    expect_file_exact(log, aligned_redo(redo(original.identity, large, next, next_images, 4)));
    file.reset();
    verify(next, next_images.front());
    write_file(path, stable);
    std::cout << "V3 automatic deferred/COW handoff: " << settlement.size() << " definite and "
              << armed.size() << " armed cuts, checked retry and next deferred successor\n";
}

/// An interrupted private append remains retryable; an interrupted install replays the canonical WAL.
void interrupted_staged_commit(const Scratch& scratch, const RecoveryFixture& fixture) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const auto path = scratch.path("interrupted-staged-commit");
    const auto base = fixture.base_main();
    write_file(path, base);
    write_file(wal_path(path), {});
    auto file = take(paged::File::open(path));
    auto staged = take(paged::StagedPageImages::create(fixture.added.size()));

    struct ScratchCut {
        fault::Effect effect;
        std::size_t prefix = 37;
        bool fired = false;
        bool unlinked = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& cut = *static_cast<ScratchCut*>(context);
            if (!cut.fired && event.path.native().ends_with("/payload") && event.operation == write &&
                event.boundary == before) {
                cut.fired = true;
                std::error_code error;
                cut.unlinked = !std::filesystem::exists(event.path, error) && !error;
                return {cut.effect, cut.effect == fault::Effect::write_prefix ? cut.prefix : 0U};
            }
            return {};
        }
    };

    auto ordinary = take(paged::StagedPageImages::create(fixture.added.size()));
    {
        const glifistore::test::AllocationFailure exhausted{
            glifistore::test::AllocationLimits{.maximum_bytes = 16 * kPageBytes}};
        ordinary.try_buffer_appends();
    }
    {
        ScratchCut scratch_cut{fault::Effect::write_prefix};
        fault::Observer prepare_observer{&scratch_cut, ScratchCut::observe};
        const fault::ObserverScope scope(prepare_observer);
        const auto failure = ordinary.append(fixture.added.front());
        require(scratch_cut.fired && !failure && failure.error().code == ErrorCode::io &&
                    ordinary.size() == 0,
                "optional resident-tail allocation refusal retains immediate scratch transfers");
    }

    for (const auto effect : {fault::Effect::write_prefix, fault::Effect::fail_diagnostic_allocation}) {
        ScratchCut scratch_cut{effect};
        fault::Observer prepare_observer{&scratch_cut, ScratchCut::observe};
        const fault::ObserverScope scope(prepare_observer);
        const auto failure = staged.append(fixture.added.front());
        require(scratch_cut.fired && scratch_cut.unlinked && !failure &&
                    failure.error().code == ErrorCode::io && staged.size() == 0,
                "private prefix failure on an unlinked file does not consume quota");
    }
    expect_pair(path, base, {});
    {
        ScratchCut scratch_cut{fault::Effect::write_prefix, kPageBytes + 37};
        fault::Observer prepare_observer{&scratch_cut, ScratchCut::observe};
        const fault::ObserverScope scope(prepare_observer);
        const auto failure = staged.append(std::span<const TestImage>{fixture.added});
        require(scratch_cut.fired && scratch_cut.unlinked && !failure &&
                    failure.error().code == ErrorCode::io && staged.size() == 0,
                "a partially transferred contiguous prefix across page boundaries consumes no quota");
    }
    success(staged.append(std::span<const TestImage>{fixture.added}));

    constexpr CutPoint cut{"staged-install-recovery",   false, write,           before,
                           kDataStart + 3 * kPageBytes, 1,     kPageBytes + 19, true};
    Injection injection{cut, path};
    fault::Observer install_observer{&injection, Injection::observe};
    {
        const fault::ObserverScope scope(install_observer);
        const auto outcome = file->commit(wire_anchor(fixture, fixture.target), staged);
        require(injection.fired && injection.wrote_prefix && !outcome &&
                    outcome.error().code == ErrorCode::indeterminate,
                "a torn replay run crosses a page boundary and poisons the durable owner");
    }
    const auto poisoned = file->anchor();
    require(!poisoned && poisoned.error().code == ErrorCode::indeterminate,
            "interrupted staged install cannot expose an anchor");
    const auto retry = file->commit(wire_anchor(fixture, fixture.target), staged);
    require(!retry && retry.error().code == ErrorCode::indeterminate, "staged retry requires reopen");
    file.reset();
    const auto target = fixture.target_main();
    const auto prefix = std::span{target}.subspan(base.size(), cut.prefix_bytes);
    auto torn = base;
    torn.insert(torn.end(), prefix.begin(), prefix.end());
    expect_pair(path, torn, fixture.complete_wal());
    expect_ready(path, fixture, fixture.target, target);
}

/// Native byte cuts beyond the old window recover the exact large base or target.
void interrupted_large_staged_commit(const Scratch& scratch, const RecoveryFixture& fixture) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const auto all = large_staged_images(fixture);
    const auto added = std::span{all}.subspan(fixture.original.size());
    const auto base = fixture.base_main();
    const auto target = checkpoint(fixture.identity, kLargeStagedTarget, all);
    const auto wal = redo(fixture.identity, fixture.base, kLargeStagedTarget, added);
    auto staged = take(paged::StagedPageImages::create(added.size()));
    constexpr auto tail_pages = paged::StagedPageImages::kResidentTailPages;
    constexpr auto disk_prefix = tail_pages + 1;
    success(staged.append(added.first(disk_prefix)));
    staged.try_buffer_appends();
    success(staged.append(added.subspan(disk_prefix, tail_pages)));

    struct BufferedCut {
        fault::Effect effect;
        bool fired = false;
        bool matched_extent = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& cut = *static_cast<BufferedCut*>(context);
            if (!cut.fired && event.path.native().ends_with("/payload") &&
                event.operation == fault::Operation::write && event.boundary == fault::Boundary::before) {
                cut.fired = true;
                cut.matched_extent =
                    event.offset == disk_prefix * kPageBytes && event.requested == tail_pages * kPageBytes;
                return {cut.effect, cut.effect == fault::Effect::write_prefix ? kPageBytes + 37 : 0U};
            }
            return {};
        }
    };

    for (const auto effect : {fault::Effect::write_prefix, fault::Effect::fail_diagnostic_allocation}) {
        BufferedCut cut{effect};
        fault::Observer observer{&cut, BufferedCut::observe};
        const fault::ObserverScope scope(observer);
        const auto excess = staged.append(added);
        require(!excess && excess.error().code == ErrorCode::limit && !cut.fired,
                "over-quota append rejects before promoting a full resident tail");
        const auto failure = staged.append(added[disk_prefix + tail_pages]);
        require(cut.fired && cut.matched_extent && !failure && failure.error().code == ErrorCode::io &&
                    staged.size() == disk_prefix + tail_pages,
                "a failed group promotion preserves all previously admitted resident ordinals");
    }
    for (const auto& image : added.subspan(disk_prefix + tail_pages)) {
        success(staged.append(image));
    }
    require(staged.size() == added.size(),
            "retry rewrites the same staged extent and admits the remaining images");
    constexpr std::array<CutPoint, 2> cuts{{
        {"large-staged-wal", true, write, before, kWalHeaderBytes, 1, 17 * kFrameBytes + 19, false},
        {"large-staged-main", false, write, before, kDataStart + 3 * kPageBytes, 1, 17 * kPageBytes + 19,
         true},
    }};
    for (const auto& cut : cuts) {
        const auto path = scratch.path(cut.name);
        write_file(path, base);
        write_file(wal_path(path), {});
        auto file = take(paged::File::open(path));
        const auto observed = cut.wal ? wal_path(path) : path;
        Injection injection{cut, observed};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->commit(wire_anchor(fixture, kLargeStagedTarget), staged);
            require(injection.fired && injection.wrote_prefix && !outcome &&
                        outcome.error().code == ErrorCode::indeterminate,
                    "the large transfer accepts an exact byte cut beyond the former window");
        }
        file.reset();
        if (cut.wal) {
            expect_file_exact(path, base);
            expect_file_exact(wal_path(path), std::span{wal}.first(kWalHeaderBytes + cut.prefix_bytes));
        } else {
            auto torn = base;
            torn.append_range(std::span{target}.subspan(base.size(), cut.prefix_bytes));
            expect_file_exact(path, torn);
            expect_file_exact(wal_path(path), wal);
        }
        file = take(paged::File::open(path));
        require(take(file->anchor()) ==
                    wire_anchor(fixture, cut.recovers_target ? kLargeStagedTarget : fixture.base),
                "the failed large transfer recovers the prescribed generation");
        file.reset();
        expect_file_exact(path, cut.recovers_target ? std::span{target} : std::span{base});
        expect_file_exact(wal_path(path), {});
    }
}

/// Checks that interrupted create preserves exact anchors and the observed WAL namespace.
void interrupted_native_create(const RecoveryFixture& fixture) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const Scratch scratch;
    constexpr std::array<CutPoint, 3> cuts{{
        {"create-main-directory", false, sync_parent, before, 0, 1, 0, false},
        {"create-wal-directory", true, sync_parent, before, 0, 1, 0, false},
        {"create-diagnostic", false, sync_parent, before, 0, 1, 0, false, true},
    }};
    const TestRoot initial{0, 0, 0};
    const auto main = checkpoint(fixture.identity, initial, {});
    for (const auto& cut : cuts) {
        const auto path = scratch.path(cut.name);
        const auto log_path = wal_path(path);
        const auto identity = wire_identity(fixture.identity);
        require(rejects_without_diagnostic([&] { return paged::File::create(path, identity); },
                                           ErrorCode::limit) &&
                    !std::filesystem::exists(path) && !std::filesystem::exists(log_path),
                "factory allocation failure leaves the destination uninstalled");
        Injection injection{cut, cut.wal ? log_path : path};
        fault::Observer observer{&injection, Injection::observe};
        const auto created = [&] {
            const fault::ObserverScope scope(observer);
            return paged::File::create(path, identity);
        }();
        injection.exhausted.reset();
        require(injection.fired && !created && created.error().code == ErrorCode::indeterminate &&
                    (!cut.exhaust_diagnostic || created.error().message.empty()),
                "a directory failure after installing main leaves an indeterminate create");
        require(read_file(path) == main && std::filesystem::exists(log_path) == cut.wal,
                "interrupted create preserves exact anchors and the observed WAL namespace");
        const auto reopened = take(paged::File::open(path));
        require(take(reopened->anchor()) == wire_anchor(fixture, initial),
                "reopen binds the exact generation-zero anchor after interruption");
        expect_pair(path, main, {});
    }
    std::cout << "Paged create directory retry and allocation failure witnesses passed\n";
}

/// Carries an indeterminate new installation through open-or-create unchanged.
void interrupted_open_or_create(const RecoveryFixture& fixture) {
    const Scratch scratch;
    constexpr CutPoint cut{"open-or-create-directory",
                           false,
                           fault::Operation::sync_parent,
                           fault::Boundary::before,
                           0,
                           1,
                           0,
                           false};
    const auto path = scratch.path(cut.name);
    const auto identity = wire_identity(fixture.identity);
    Injection injection{cut, path};
    fault::Observer observer{&injection, Injection::observe};
    const auto interrupted = [&] {
        const fault::ObserverScope scope(observer);
        return paged::File::open_or_create(path, identity);
    }();
    const TestRoot initial{0, 0, 0};
    const auto expected = checkpoint(fixture.identity, initial, {});
    require(injection.fired && !interrupted && interrupted.error().code == ErrorCode::indeterminate &&
                read_file(path) == expected && !std::filesystem::exists(wal_path(path)),
            "a post-install failure keeps the new main for explicit reconciliation");
    const auto reopened = take(paged::File::open_or_create(path, {identity.low ^ 1U, identity.high}));
    require(take(reopened->anchor()) == wire_anchor(fixture, initial),
            "reconciliation opens the previously installed identity");
    expect_pair(path, expected, {});
}

/// An existing empty WAL needs its file synchronization only before the first admitted writer.
void deferred_empty_wal_sync(const Scratch& scratch, const RecoveryFixture& fixture) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const auto path = scratch.path("deferred-empty-wal-sync");
    const auto wal = wal_path(path);
    const auto stable = fixture.base_main();
    const auto base = wire_anchor(fixture, fixture.base);
    const auto target = wire_anchor(fixture, fixture.target);
    write_file(path, stable);
    write_file(wal, {});
    constexpr CutPoint directory_failure{
        "existing-empty-wal-directory", true, sync_parent, before, 0, 1, 0, false};
    Injection directory_cut{directory_failure, wal};
    fault::Observer directory_observer{&directory_cut, Injection::observe};
    {
        const fault::ObserverScope scope(directory_observer);
        const auto rejected = paged::File::open(path);
        require(directory_cut.fired && !rejected && rejected.error().code == ErrorCode::io,
                "existing empty WAL open still rejects a directory synchronization failure");
    }
    expect_pair(path, stable, {});

    struct ObserveBinding {
        const std::filesystem::path& wal;
        std::optional<fault::Boundary> reject;
        std::size_t directory_syncs = 0;
        std::size_t empty_file_syncs = 0;
        std::size_t armed_syncs = 0;
        bool mutated = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& observed = *static_cast<ObserveBinding*>(context);
            if (event.path != observed.wal) {
                return {};
            }
            if (event.boundary == before) {
                if (event.operation == sync_parent) {
                    ++observed.directory_syncs;
                }
                if (event.operation == resize || event.operation == write) {
                    observed.mutated = true;
                }
                if (event.operation == sync) {
                    if (observed.mutated) {
                        ++observed.armed_syncs;
                    } else {
                        ++observed.empty_file_syncs;
                    }
                }
            }
            if (!observed.mutated && event.operation == sync && observed.reject == event.boundary) {
                return {fault::Effect::fail_io};
            }
            return {};
        }
    } opened{wal, before};

    fault::Observer open_observer{&opened, ObserveBinding::observe};
    auto file = [&] {
        const fault::ObserverScope scope(open_observer);
        return take(paged::File::open(path));
    }();
    require(opened.directory_syncs == 1 && opened.empty_file_syncs == 0 && !opened.mutated &&
                take(file->anchor()) == base,
            "read-only open retains the directory synchronization and defers the empty file sync");
    const auto pin = take(file->pin_page({3, 1}, paged::PageKind::row));
    const auto epoch = take(file->pin_root_epoch());
    require(std::ranges::equal(pin.bytes(), fixture.original[2]) && epoch->anchor() == base,
            "the admitted read owner retains exact old page and root pins");

    for (const auto cut : {before, after}) {
        ObserveBinding observed{wal, cut};
        fault::Observer observer{&observed, ObserveBinding::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto invalid = file->commit(base, fixture.added);
            require(!invalid && invalid.error().code == ErrorCode::conflict &&
                        observed.empty_file_syncs == 0 && !observed.mutated,
                    "the stale target rejects before the pending binding obligation");
            const auto failed = file->commit(target, fixture.added);
            require(!failed && failed.error().code == ErrorCode::io && observed.empty_file_syncs == 1 &&
                        !observed.mutated,
                    "the failed deferred file sync is a definite pre-arm rejection");
        }
        require(take(file->anchor()) == base && take(file->root_set()).generation == base.generation &&
                    take(file->pin_root_epoch()).get() == epoch.get() &&
                    std::ranges::equal(pin.bytes(), fixture.original[2]),
                "failed deferred synchronization retains the same healthy root and borrowed pins");
        expect_pair(path, stable, {});
    }

    ObserveBinding retried{wal, std::nullopt};
    fault::Observer retry_observer{&retried, ObserveBinding::observe};
    {
        const fault::ObserverScope scope(retry_observer);
        success(file->commit(target, fixture.added));
    }
    require(retried.empty_file_syncs == 1 && retried.armed_syncs == 2 && take(file->anchor()) == target,
            "retry settles the pending sync once before the ordinary armed WAL and retirement syncs");
    expect_pair(path, fixture.target_main(), {});
    const TestRoot third{3, 7, 7};
    const std::array<TestImage, 1> next{root_set(fixture.identity, third, 5, 2)};
    ObserveBinding later{wal, std::nullopt};
    fault::Observer later_observer{&later, ObserveBinding::observe};
    {
        const fault::ObserverScope scope(later_observer);
        success(file->commit(wire_anchor(fixture, third), next));
    }
    require(later.empty_file_syncs == 0 && later.armed_syncs == 2 &&
                take(file->anchor()) == wire_anchor(fixture, third) &&
                std::ranges::equal(pin.bytes(), fixture.original[2]) && epoch->anchor() == base,
            "later commits keep their original barriers and older retained owners");
    file.reset();
    ObserveBinding read_only{wal, before};
    fault::Observer read_only_observer{&read_only, ObserveBinding::observe};
    {
        const fault::ObserverScope scope(read_only_observer);
        const auto reopened = take(paged::File::open(path));
        require(take(reopened->anchor()) == wire_anchor(fixture, third) && read_file(wal).empty(),
                "reopening the successor retains exact acknowledged generation and empty WAL");
    }
    require(read_only.empty_file_syncs == 0 && read_only.directory_syncs == 1 && !read_only.mutated,
            "closing a read-only reopened owner performs no deferred file synchronization");
}

/// Injects commit cuts and checks the exact old or target state while existing pins retain their bytes.
void interrupted_native_commit(const Scratch& scratch, const RecoveryFixture& fixture) {
    using enum fault::Boundary;
    using enum fault::Operation;
    constexpr auto footer_offset = kWalHeaderBytes + 3 * kFrameBytes;
    constexpr auto first_data_offset = kDataStart + 3 * kPageBytes;
    constexpr std::array<CutPoint, 16> cuts{{
        {"arm", true, resize, before, 0, 1, 0, false},
        {"wal-header", true, write, before, 0, 1, 79, false},
        {"wal-frame", true, write, before, kWalHeaderBytes, 1, 105, false},
        {"wal-footer", true, write, before, footer_offset, 1, 19, false},
        {"wal-sync-before", true, sync, before, 0, 1, 0, true},
        {"wal-sync-after", true, sync, after, 0, 1, 0, true},
        {"wal-sync-diagnostic", true, sync, after, 0, 1, 0, true, true},
        {"main-page", false, write, before, first_data_offset, 1, 101, true},
        {"first-anchor", false, write, before, 0, 1, 51, true},
        {"first-anchor-sync", false, sync, after, 0, 1, 0, true},
        {"peer-anchor", false, write, before, kPageBytes, 1, 51, true},
        {"peer-anchor-sync", false, sync, after, 0, 2, 0, true},
        {"retire-before", true, resize, before, 0, 2, 0, true},
        {"retire-after", true, resize, after, 0, 2, 0, true},
        {"retire-sync-before", true, sync, before, 0, 2, 0, true},
        {"retire-sync-after", true, sync, after, 0, 2, 0, true},
    }};
    const auto base = fixture.base_main();
    const auto target = fixture.target_main();
    const auto complete = fixture.complete_wal();
    const auto target_anchor = wire_anchor(fixture, fixture.target);
    for (const auto& cut : cuts) {
        const auto path = scratch.path(cut.name);
        const auto log_path = wal_path(path);
        write_file(path, base);
        write_file(log_path, {});
        if (cut.exhaust_diagnostic) {
            require(rejects_without_diagnostic([&] { return paged::File::open(path); }, ErrorCode::limit),
                    "open allocation failure returns a definite limit before recovery");
            expect_pair(path, base, {});
        }
        auto file = take(paged::File::open(path));
        const auto pinned = take(file->pin_page({3, 1}, paged::PageKind::row));
        const auto snapshot = take(file->pin_root_epoch());
        Injection injection{cut, cut.wal ? log_path : path};
        injection.after_wal_arm = cut.wal;
        fault::Observer observer{&injection, Injection::observe};
        const auto interrupted = [&] {
            const fault::ObserverScope scope(observer);
            return file->commit(target_anchor, fixture.added);
        }();
        injection.exhausted.reset();
        require(injection.fired && injection.wrote_prefix == (cut.prefix_bytes != 0) && !interrupted &&
                    interrupted.error().code == ErrorCode::indeterminate &&
                    (!cut.exhaust_diagnostic || interrupted.error().message.empty()),
                cut.name);
        const auto poisoned = []<typename T>(const glifistore::Result<T>& result) {
            return !result && result.error().code == ErrorCode::indeterminate;
        };
        auto output = fixture.original[0];
        require(poisoned(file->anchor()) && poisoned(file->root_set()) && poisoned(file->pin_root_epoch()) &&
                    poisoned(file->read_snapshot_page(*snapshot, {3, 1}, paged::PageKind::row, output)) &&
                    poisoned(file->read_page({3, 1}, paged::PageKind::row, output)) &&
                    poisoned(file->pin_page({3, 1}, paged::PageKind::row)) && output == fixture.original[0] &&
                    poisoned(file->commit(target_anchor, fixture.added)),
                "indeterminate owner rejects reads and retries without modifying caller memory");
        require(rejects_without_diagnostic([&] { return file->anchor(); }, ErrorCode::indeterminate) &&
                    rejects_without_diagnostic([&] { return file->root_set(); }, ErrorCode::indeterminate) &&
                    rejects_without_diagnostic([&] { return file->pin_page({3, 1}, paged::PageKind::row); },
                                               ErrorCode::indeterminate) &&
                    rejects_without_diagnostic(
                        [&] { return file->read_page({3, 1}, paged::PageKind::row, output); },
                        ErrorCode::indeterminate) &&
                    rejects_without_diagnostic([&] { return file->commit(target_anchor, fixture.added); },
                                               ErrorCode::indeterminate) &&
                    output == fixture.original[0],
                "the poisoned owner keeps its checked outcome under sustained exhaustion");
        const auto expected = file->anchor();
        const auto forwarded_pin = [&] {
            const glifistore::test::AllocationFailure one_diagnostic{1};
            return file->pin_page({3, 1}, paged::PageKind::row);
        }();
        const auto forwarded_read = [&] {
            const glifistore::test::AllocationFailure one_diagnostic{1};
            return file->read_page({3, 1}, paged::PageKind::row, output);
        }();
        require(poisoned(expected) && poisoned(forwarded_pin) && poisoned(forwarded_read) &&
                    forwarded_pin.error().message == expected.error().message &&
                    forwarded_read.error().message == expected.error().message &&
                    output == fixture.original[0],
                "read and pin forward the anchor's diagnostic without allocating a copy");
        file.reset();
        require(std::ranges::equal(pinned.bytes(), fixture.original[2]) &&
                    snapshot->anchor() == wire_anchor(fixture, fixture.base),
                "owned pages and roots survive an indeterminate commit and owner close");
        if (!cut.recovers_target) {
            const auto logged_bytes = static_cast<std::size_t>(cut.offset) + cut.prefix_bytes;
            const auto prefix = std::span(complete).first(logged_bytes);
            require(read_file(path) == base && std::ranges::equal(read_file(log_path), prefix),
                    "incomplete WAL matches its independent ordered prefix with exact base main");
            expect_ready(path, fixture, fixture.base, base);
        } else {
            const bool retired =
                cut.wal && cut.occurrence == 2 &&
                (cut.operation == sync || (cut.operation == resize && cut.boundary == after));
            require(read_file(log_path) == (retired ? std::vector<std::byte>{} : complete),
                    "armed WAL matches the independent complete archive or has been retired");
            if (cut.exhaust_diagnostic) {
                Injection recovery_cut{cut, log_path};
                fault::Observer recovery_observer{&recovery_cut, Injection::observe};
                const auto opened = [&] {
                    const fault::ObserverScope scope(recovery_observer);
                    return paged::File::open(path);
                }();
                recovery_cut.exhausted.reset();
                require(recovery_cut.fired && poisoned(opened) && opened.error().message.empty(),
                        "allocation failure during armed recovery returns indeterminate");
                expect_pair(path, base, complete);
            }
            expect_ready(path, fixture, fixture.target, target);
        }
    }
    std::cout << "Paged exact old or target recovery passed at " << cuts.size() << " native failure points\n";
}

/// Cut an alternating commit at its actual three synchronization boundaries and ordered writes.
void interrupted_alternating_commit(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const AlternatingFixture fixture;
    constexpr std::array<CutPoint, 13> cuts{{
        {"alternate-arm", true, resize, before, 0, 1, 0, false},
        {"alternate-header", true, write, before, 0, 1, 79, false},
        {"alternate-frame", true, write, before, kWalHeaderBytes, 1, 105, false},
        {"alternate-footer", true, write, before, kWalHeaderBytes + kFrameBytes, 1, 19, false},
        {"alternate-wal-sync-before", true, sync, before, 0, 1, 0, true},
        {"alternate-wal-sync-after", true, sync, after, 0, 1, 0, true},
        {"alternate-home", false, write, before, kDataStart, 1, 101, true},
        {"alternate-anchor", false, write, before, kPageBytes, 1, 51, true},
        {"alternate-main-sync", false, sync, after, 0, 1, 0, true},
        {"alternate-retire-before", true, resize, before, 0, 2, 0, true},
        {"alternate-retire-after", true, resize, after, 0, 2, 0, true},
        {"alternate-retire-sync-before", true, sync, before, 0, 2, 0, true},
        {"alternate-retire-sync-after", true, sync, after, 0, 2, 0, true},
    }};
    const auto base = fixture.base_main();
    const auto complete = fixture.complete_wal();
    const auto target = fixture.descriptor(fixture.target);
    for (const auto& cut : cuts) {
        const auto path = scratch.path(cut.name);
        const auto log = wal_path(path);
        write_file(path, base);
        write_file(log, {});
        auto file = take(paged::File::open(path));
        auto pinned = take(file->pin_root_epoch());
        Injection injection{cut, cut.wal ? log : path};
        injection.after_wal_arm = cut.wal;
        fault::Observer observer{&injection, Injection::observe};
        const auto interrupted = [&] {
            const fault::ObserverScope scope(observer);
            return file->commit(target, fixture.successor);
        }();
        require(injection.fired && injection.wrote_prefix == (cut.prefix_bytes != 0) && !interrupted &&
                    interrupted.error().code == ErrorCode::indeterminate,
                cut.name);
        const auto poisoned = file->anchor();
        require(!poisoned && poisoned.error().code == ErrorCode::indeterminate &&
                    pinned->anchor() == fixture.descriptor(fixture.base),
                "an armed alternate failure poisons live access and retains its issued owner");
        file.reset();
        pinned.reset();
        const bool retired = cut.wal && cut.occurrence == 2 &&
                             (cut.operation == sync || (cut.operation == resize && cut.boundary == after));
        if (cut.recovers_target) {
            require(read_file(log) == (retired ? std::vector<std::byte>{} : complete),
                    "the armed alternate archive is complete or already retired");
        } else {
            const auto prefix =
                std::span{complete}.first(static_cast<std::size_t>(cut.offset) + cut.prefix_bytes);
            require(read_file(path) == base && std::ranges::equal(read_file(log), prefix),
                    "incomplete alternate archive is an exact ordered prefix of redo");
        }
        file = take(paged::File::open(path));
        require(take(file->anchor()) == (cut.recovers_target ? target : fixture.descriptor(fixture.base)),
                "native alternate recovery selects the exact expected owner");
        expect_pair(path, cut.recovers_target ? fixture.target_main(!retired) : base, {});
    }

    // Interrupt recovery while the stale parity slot is replaced. Its only exact base anchor
    // cannot be touched until the target is durable.
    const auto path = scratch.path("alternate-repair-cut");
    const auto log = wal_path(path);
    write_file(path, base);
    write_file(log, complete);
    const CutPoint repair{"alternate-repair-cut", false, write, before, kPageBytes, 1, 51, true};
    Injection injection{repair, path};
    fault::Observer observer{&injection, Injection::observe};
    const auto interrupted = [&] {
        const fault::ObserverScope scope(observer);
        return paged::File::open(path);
    }();
    const auto interrupted_main = read_file(path);
    require(injection.fired && !interrupted && interrupted.error().code == ErrorCode::indeterminate &&
                std::ranges::equal(std::span{interrupted_main}.first(kPageBytes),
                                   std::span{base}.first(kPageBytes)) &&
                read_file(log) == complete,
            "recovery cuts leave the exact base anchor and redo intact");
    require(take(take(paged::File::open(path))->anchor()) == target,
            "recovery retries without needing the stale peer");
    expect_pair(path, fixture.target_main(true), {});

    // The setup sync at reopen remains outside the armed transport. Count actual synchronization
    // calls after the first WAL write, with native durability enabled.
    write_file(path, base);
    write_file(log, {});
    auto file = take(paged::File::open(path));

    struct SyncTrace {
        const std::filesystem::path& main;
        const std::filesystem::path& wal;
        bool armed = false;
        std::size_t main_syncs = 0;
        std::size_t wal_syncs = 0;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& trace = *static_cast<SyncTrace*>(context);
            if (event.boundary != before) {
                return {};
            }
            if (event.path == trace.wal && event.operation == write) {
                trace.armed = true;
            }
            if (trace.armed && event.operation == sync) {
                trace.main_syncs += static_cast<std::size_t>(event.path == trace.main);
                trace.wal_syncs += static_cast<std::size_t>(event.path == trace.wal);
            }
            return {};
        }
    } trace{path, log};

    fault::Observer trace_observer{&trace, SyncTrace::observe};
    {
        const fault::ObserverScope scope(trace_observer);
        success(file->commit(target, fixture.successor));
    }
    require(trace.main_syncs == 1 && trace.wal_syncs == 2,
            "successful alternate transport has three armed syncs");
    expect_pair(path, fixture.target_main(false), {});
}

/// Cut a second retained append at each native boundary and retry a failed retirement before arm.
void interrupted_retained_redo(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const AlternatingFixture fixture;
    const TestRoot fourth{4, 2, 2, 1};
    const std::array<TestImage, 1> images{alternating_root_set(fixture.identity, fourth, fixture.target)};
    const std::array pages{fixture.successor.front(), images.front()};
    const auto first =
        aligned_redo(redo(fixture.identity, fixture.base, fixture.target, fixture.successor, 1));
    const auto record = redo(fixture.identity, fixture.target, fourth, images, 1);
    const auto start = static_cast<std::uint64_t>(first.size());
    const auto end = start + record.size();
    const auto path = scratch.path("retained-redo-cuts");
    const auto log = wal_path(path);
    const paged::Limits limits{.retain_small_redo = true};
    const auto prepare = [&] {
        write_file(path, fixture.base_main());
        write_file(log, {});
        auto file = take(paged::File::open(path, limits));
        success(file->commit(fixture.descriptor(fixture.target), fixture.successor));
        expect_pair(path, fixture.target_main(false), first);
        return file;
    };

    const std::array cuts{
        CutPoint{"retained-header", true, write, before, start, 1, 21, false},
        CutPoint{"retained-frame", true, write, before, start + kWalHeaderBytes, 1, 67, false},
        CutPoint{"retained-footer", true, write, before, end - kFooterBytes, 1, 19, false},
        CutPoint{"retained-padding-before", true, resize, before, 0, 1, 0, true},
        CutPoint{"retained-padding-after", true, resize, after, 0, 1, 0, true},
        CutPoint{"retained-wal-sync-before", true, sync, before, 0, 1, 0, true},
        CutPoint{"retained-wal-sync-after", true, sync, after, 0, 1, 0, true},
        CutPoint{"retained-home-page", false, write, before, kDataStart + kPageBytes, 1, 51, true},
        CutPoint{"retained-home-anchor", false, write, before, 0, 1, 51, true},
        CutPoint{"retained-home-sync-before", false, sync, before, 0, 1, 0, true},
        CutPoint{"retained-home-sync-after", false, sync, after, 0, 1, 0, true}};
    for (const auto& cut : cuts) {
        auto file = prepare();
        Injection injection{cut, cut.wal ? log : path};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->commit(fixture.descriptor(fourth), images);
            require(injection.fired && !outcome && outcome.error().code == ErrorCode::indeterminate,
                    "an armed retained append failure poisons the owner");
        }
        const auto archived = read_file(log);
        require(archived.size() >= first.size() &&
                    std::ranges::equal(first, std::span{archived}.first(first.size())),
                "a later retained append never modifies the synchronized earlier record");
        file.reset();
        const auto selected = fixture.descriptor(cut.recovers_target ? fourth : fixture.target);
        const auto repaired =
            cut.recovers_target ? checkpoint(fixture.identity, fourth, pages) : fixture.target_main(true);
        // The newest complete record remains authoritative across interrupted mirrored repair.
        // Exercise both an incomplete append and a complete record with a torn home transfer.
        const CutPoint retry{"retained-replay-truncate", true, resize, before, 0, 1, 0, true};
        Injection second_cut{retry, log};
        fault::Observer during_repair{&second_cut, Injection::observe};
        {
            const fault::ObserverScope scope(during_repair);
            const auto failed = paged::File::open(path);
            require(second_cut.fired && !failed && failed.error().code == ErrorCode::indeterminate,
                    "retained repair can fail after both home barriers and before WAL truncation");
        }
        expect_pair(path, repaired, archived);
        for (int attempt = 0; attempt < 2; ++attempt) {
            const auto reopened = take(paged::File::open(path));
            require(take(reopened->anchor()) == selected,
                    "repeated retained recovery selects exactly the newest complete record");
            expect_pair(path, repaired, {});
        }
    }

    // All acknowledged data is already home-durable. Retirement failure leaves a definite outcome,
    // and a later write cannot reuse bytes until that same retirement obligation completes.
    for (const auto& cut : {CutPoint{"retire-before", true, resize, before, 0, 1, 0, false},
                            CutPoint{"retire-after", true, resize, after, 0, 1, 0, false},
                            CutPoint{"retire-sync-before", true, sync, before, 0, 1, 0, false},
                            CutPoint{"retire-sync-after", true, sync, after, 0, 1, 0, false}}) {
        auto file = prepare();
        require(file->checkpoint_records_for_writer() == 1,
                "one complete installed prefix record awaits checkpoint");
        Injection injection{cut, log};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto retired = file->checkpoint();
            require(injection.fired && !retired && retired.error().code == ErrorCode::io,
                    "retained retirement failure is a definite I/O rejection");
        }
        require(take(file->anchor()) == fixture.descriptor(fixture.target) &&
                    file->checkpoint_records_for_writer() == 1,
                "a failed prefix retirement keeps the durable anchor and its exact debt");
        success(file->commit(fixture.descriptor(fourth), images));
        require(file->checkpoint_records_for_writer() == 1,
                "successful prior settlement leaves only the acknowledged successor outstanding");
        expect_pair(path, alternating_checkpoint(fixture.identity, fourth, fixture.target, pages),
                    aligned_redo(record));
        success(file->checkpoint());
        require(read_file(log).empty() && file->checkpoint_records_for_writer() == 0,
                "retry retires the exact complete record and clears its debt");
        file.reset();
    }

    auto file = prepare();

    struct SyncTrace {
        const std::filesystem::path& path;
        const std::filesystem::path& log;
        std::size_t main_syncs = 0;
        std::size_t wal_syncs = 0;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& trace = *static_cast<SyncTrace*>(context);
            if (event.operation == sync && event.boundary == before) {
                trace.main_syncs += static_cast<std::size_t>(event.path == trace.path);
                trace.wal_syncs += static_cast<std::size_t>(event.path == trace.log);
            }
            return {};
        }
    } trace{path, log};

    fault::Observer observer{&trace, SyncTrace::observe};
    {
        const fault::ObserverScope scope(observer);
        success(file->commit(fixture.descriptor(fourth), images));
        require(trace.main_syncs == 1 && trace.wal_syncs == 1, "retained append needs two full syncs");
        success(file->checkpoint());
    }
    require(trace.main_syncs == 1 && trace.wal_syncs == 2, "one full sync retires the installed prefix");
}

/// Cut every authority boundary of the live tail-intent protocol and retry interrupted recovery.
void interrupted_tail_intent(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const TailIntentFixture fixture;
    const auto base = fixture.base_main();
    const auto sealed = fixture.sealed_wal();
    const auto begin = static_cast<std::uint64_t>(base.size());
    const paged::Limits limits{.enable_tail_intent = true, .tail_intent_min_frames = 3};
    const auto path = scratch.path("tail-intent-cuts");
    const auto log = wal_path(path);
    const auto prepare = [&] {
        write_file(path, base);
        write_file(log, {});
        return take(paged::File::open(path, limits));
    };
    const std::array cuts{
        CutPoint{"intent-header", true, write, before, 0, 1, 21, false},
        CutPoint{"intent-footer", true, write, before, kWalHeaderBytes, 1, 19, false},
        CutPoint{"intent-pad-before", true, resize, before, 0, 2, 0, false},
        CutPoint{"intent-pad-after", true, resize, after, 0, 2, 0, false},
        CutPoint{"intent-sync-before", true, sync, before, 0, 1, 0, false},
        CutPoint{"intent-sync-after", true, sync, after, 0, 1, 0, false},
        CutPoint{"intent-home-prefix", false, write, before, begin, 1, kPageBytes + 19, false},
        CutPoint{"intent-home-write-after", false, write, after, begin, 1, 0, false},
        CutPoint{"intent-data-sync-before", false, sync, before, 0, 1, 0, false},
        CutPoint{"intent-data-sync-after", false, sync, after, 0, 1, 0, false},
        CutPoint{"intent-seal-prefix", true, write, before, kPageBytes, 1, 23, false},
        CutPoint{"intent-seal-complete", true, write, after, kPageBytes, 1, 0, true},
        CutPoint{"intent-seal-sync-before", true, sync, before, 0, 2, 0, true},
        CutPoint{"intent-seal-sync-after", true, sync, after, 0, 2, 0, true},
        CutPoint{"intent-anchor-prefix", false, write, before, kPageBytes, 1, 51, true},
        CutPoint{"intent-anchor-sync-before", false, sync, before, 0, 2, 0, true},
        CutPoint{"intent-anchor-sync-after", false, sync, after, 0, 2, 0, true},
        CutPoint{"intent-retire-before", true, resize, before, 0, 3, 0, true},
        CutPoint{"intent-retire-after", true, resize, after, 0, 3, 0, true},
        CutPoint{"intent-retire-sync", true, sync, before, 0, 3, 0, true}};
    auto staged = take(paged::StagedPageImages::create(fixture.images.size()));
    success(staged.append(std::span{fixture.images}));
    for (const auto& cut : cuts) {
        auto file = prepare();
        Injection injection{cut, cut.wal ? log : path};
        injection.after_wal_arm = cut.wal;
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->commit(fixture.descriptor(), staged);
            require(injection.fired && !outcome && outcome.error().code == ErrorCode::indeterminate,
                    "an armed tail intent failure poisons the owner");
        }
        const auto archive = read_file(log);
        require(archive.size() <= sealed.size() &&
                    std::ranges::equal(archive, std::span{sealed}.first(archive.size())),
                "tail-intent fault leaves only the exact independently checked WAL prefix");
        const auto retired = archive.empty() && cut.recovers_target;
        file.reset();
        file = take(paged::File::open(path));
        require(take(file->anchor()) == (cut.recovers_target
                                             ? fixture.descriptor()
                                             : fixture.original.descriptor(fixture.original.base)),
                "tail intent seal is the exact rollback/roll-forward boundary");
        file.reset();
        expect_pair(path, cut.recovers_target ? fixture.target_main(!retired) : base, {});
    }

    // Interrupted rollback always retains exact base authority and the prepared intent until sync.
    const auto prepared = std::span{sealed}.first(kPageBytes);
    for (const auto& cut : {CutPoint{"rollback-truncate", false, resize, after, 0, 1, 0, false},
                            CutPoint{"rollback-data-sync", false, sync, before, 0, 1, 0, false},
                            CutPoint{"rollback-retire", true, resize, before, 0, 1, 0, false}}) {
        write_file(path, fixture.provisional_main());
        write_file(log, prepared);
        Injection injection{cut, cut.wal ? log : path};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto reopened = paged::File::open(path);
            require(injection.fired && !reopened && reopened.error().code == ErrorCode::indeterminate,
                    "interrupted provisional truncation requires retry through its exact prepared authority");
        }
        auto file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.original.descriptor(fixture.original.base),
                "rollback recovery retries to the exact durable base");
        file.reset();
        expect_pair(path, base, {});
    }

    // Sealed anchor repair retries without rewriting a single data image.
    write_file(path, fixture.provisional_main());
    write_file(log, sealed);
    const CutPoint repair{"sealed-anchor-repair", false, write, before, kPageBytes, 1, 51, true};
    Injection recovery{repair, path};
    fault::Observer recovery_observer{&recovery, Injection::observe};
    {
        const fault::ObserverScope scope(recovery_observer);
        const auto reopened = paged::File::open(path);
        require(recovery.fired && !reopened && reopened.error().code == ErrorCode::indeterminate,
                "sealed intent retains authority across torn recovery anchors");
    }
    auto file = take(paged::File::open(path));
    require(take(file->anchor()) == fixture.descriptor(), "sealed intent repairs a torn target slot");
    file.reset();
    expect_pair(path, fixture.target_main(true), {});

    file = prepare();

    struct SyncTrace {
        const std::filesystem::path& path;
        const std::filesystem::path& log;
        bool armed = false;
        std::size_t main_syncs = 0;
        std::size_t wal_syncs = 0;
        std::uint64_t wal_written = 0;
        std::uint64_t main_written = 0;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& trace = *static_cast<SyncTrace*>(context);
            if (event.boundary != before) {
                return {};
            }
            if (event.operation == write && event.path == trace.log) {
                trace.armed = true;
                trace.wal_written += event.requested;
            } else if (event.operation == write && event.path == trace.path) {
                trace.main_written += event.requested;
            }
            if (trace.armed && event.operation == sync) {
                trace.main_syncs += static_cast<std::size_t>(event.path == trace.path);
                trace.wal_syncs += static_cast<std::size_t>(event.path == trace.log);
            }
            return {};
        }
    } trace{path, log};

    fault::Observer observer{&trace, SyncTrace::observe};
    {
        const fault::ObserverScope scope(observer);
        success(file->commit(fixture.descriptor(), staged));
    }
    require(
        trace.main_syncs == 2 && trace.wal_syncs == 3 &&
            trace.wal_written == kWalHeaderBytes + kFooterBytes + paged::kTailCommitSealBytes &&
            trace.main_written == (fixture.images.size() + 1) * kPageBytes,
        "tail intent writes each full home page exactly once with five full syncs and bounded WAL metadata");
    file.reset();
    expect_pair(path, fixture.target_main(false), {});
}

/// Exercise every reached COW intent barrier and both recovery branches, including restarted repair.
void interrupted_cow_intent(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const TailIntentFixture fixture;
    const auto base = fixture.base_main();
    const auto marker = fixture.cow_wal();
    const auto target = fixture.target_main(false);
    const auto base_descriptor = fixture.original.descriptor(fixture.original.base);
    const auto begin = static_cast<std::uint64_t>(base.size());
    const paged::Limits limits{.enable_cow_commit = true};
    const auto path = scratch.path("cow-intent-cuts");
    const auto log = wal_path(path);
    const auto prepare = [&](const paged::Limits& selected) {
        write_file(path, base);
        write_file(log, {});
        return take(paged::File::open(path, selected));
    };
    const std::array cuts{CutPoint{"cow-marker-header", true, write, before, 0, 1, 21, false},
                          CutPoint{"cow-marker-footer", true, write, before, kWalHeaderBytes, 1, 19, false},
                          CutPoint{"cow-marker-sync-before", true, sync, before, 0, 1, 0, false},
                          CutPoint{"cow-marker-sync-after", true, sync, after, 0, 1, 0, false},
                          CutPoint{"cow-home-prefix", false, write, before, begin, 1, kPageBytes + 19, false},
                          CutPoint{"cow-home-complete", false, write, after, begin, 1, 0, true},
                          CutPoint{"cow-anchor-prefix", false, write, before, kPageBytes, 1, 51, true},
                          CutPoint{"cow-anchor-complete", false, write, after, kPageBytes, 1, 0, true},
                          CutPoint{"cow-home-sync-before", false, sync, before, 0, 1, 0, true},
                          CutPoint{"cow-home-sync-after", false, sync, after, 0, 1, 0, true},
                          CutPoint{"cow-retire-before", true, resize, before, 0, 2, 0, true},
                          CutPoint{"cow-retire-after", true, resize, after, 0, 2, 0, true},
                          CutPoint{"cow-retire-sync-before", true, sync, before, 0, 2, 0, true},
                          CutPoint{"cow-retire-sync-after", true, sync, after, 0, 2, 0, true}};
    auto staged = take(paged::StagedPageImages::create(fixture.images.size()));
    success(staged.append(std::span{fixture.images}));
    for (const auto& cut : cuts) {
        auto file = prepare(limits);
        Injection injection{cut, cut.wal ? log : path};
        injection.after_wal_arm = cut.wal;
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->commit(fixture.descriptor(), staged);
            require(injection.fired && !outcome && outcome.error().code == ErrorCode::indeterminate,
                    "an armed COW intent failure poisons the owner");
        }
        const auto archive = read_file(log);
        require(archive.size() <= marker.size() &&
                    std::ranges::equal(archive, std::span{marker}.first(archive.size())),
                "COW fault leaves only the exact independently checked marker prefix");
        file.reset();
        file = take(paged::File::open(path));
        require(take(file->anchor()) == (cut.recovers_target ? fixture.descriptor() : base_descriptor),
                "live COW cuts reconcile exact home data or their untouched base");
        file.reset();
        expect_pair(path, cut.recovers_target ? target : base, {});
    }

    // Force interrupted rollback with a premature valid target anchor and incomplete fresh data.
    auto partial_home = target;
    partial_home.resize(base.size() + kPageBytes + 49);
    const auto equal_base = fixture.equal_base();
    for (const auto& cut : {CutPoint{"cow-restore-prefix", false, write, before, kPageBytes, 1, 51, false},
                            CutPoint{"cow-restore-truncate", false, resize, after, 0, 1, 0, false},
                            CutPoint{"cow-restore-sync", false, sync, before, 0, 1, 0, false},
                            CutPoint{"cow-restore-retirement", true, resize, before, 0, 1, 0, false}}) {
        write_file(path, partial_home);
        write_file(log, marker);
        Injection injection{cut, cut.wal ? log : path};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto reopened = paged::File::open(path);
            require(injection.fired && !reopened && reopened.error().code == ErrorCode::indeterminate,
                    "interrupted COW rollback retains prepared repair authority");
        }
        auto file = take(paged::File::open(path));
        require(take(file->anchor()) == base_descriptor, "COW rollback retries to the exact durable base");
        file.reset();
        expect_pair(path, equal_base, {});
    }

    const auto provisional = fixture.provisional_main();
    for (const auto& cut : {CutPoint{"cow-repair-prefix", false, write, before, kPageBytes, 1, 51, true},
                            CutPoint{"cow-repair-sync", false, sync, before, 0, 1, 0, true},
                            CutPoint{"cow-repair-retirement", true, resize, before, 0, 1, 0, true}}) {
        write_file(path, provisional);
        write_file(log, marker);
        Injection injection{cut, cut.wal ? log : path};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto reopened = paged::File::open(path);
            require(injection.fired && !reopened && reopened.error().code == ErrorCode::indeterminate,
                    "COW roll-forward remains authorized across interrupted anchor repair");
        }
        auto file = take(paged::File::open(path));
        require(take(file->anchor()) == fixture.descriptor(), "COW repair retries to the exact target");
        file.reset();
        expect_pair(path, target, {});
    }

    write_file(path, provisional);
    write_file(log, marker);
    for (const auto boundary : {before, after}) {
        const CutPoint read_cut{"cow-recovery-read", false, read, boundary, begin, 1, 0, false};
        Injection failed_read{read_cut, path};
        fault::Observer read_observer{&failed_read, Injection::observe, true};
        {
            const fault::ObserverScope scope(read_observer);
            const auto reopened = paged::File::open(path);
            require(failed_read.fired && !reopened && reopened.error().code == ErrorCode::io,
                    "a reached transport failure does not authorize provisional rollback");
        }
        expect_pair(path, provisional, marker);
    }

    // Independent transport counters distinguish the metadata mode from ordinary framed redo.
    struct CowTrace {
        const std::filesystem::path& path;
        const std::filesystem::path& log;
        bool armed = false;
        std::size_t sync_count = 0;
        std::size_t pre_arm_wal_syncs = 0;
        std::array<char, 5> order{};
        std::uint64_t wal_written = 0;
        std::uint64_t main_written = 0;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& trace = *static_cast<CowTrace*>(context);
            if (event.boundary == before) {
                if (event.operation == write && event.path == trace.log) {
                    trace.armed = true;
                    trace.wal_written += event.requested;
                } else if (event.operation == write && event.path == trace.path) {
                    trace.main_written += event.requested;
                }
                if (event.operation == sync) {
                    if (!trace.armed && event.path == trace.log) {
                        ++trace.pre_arm_wal_syncs;
                    } else if (trace.armed && (event.path == trace.path || event.path == trace.log)) {
                        if (trace.sync_count < trace.order.size()) {
                            trace.order[trace.sync_count] = event.path == trace.path ? 'M' : 'W';
                        }
                        ++trace.sync_count;
                    }
                }
            }
            return {};
        }
    };

    for (const auto use_cow : {true, false}) {
        const paged::Limits selected{.enable_cow_commit = true, .cow_commit_min_frames = use_cow ? 1U : 4U};
        auto file = prepare(selected);
        CowTrace trace{path, log};
        fault::Observer observer{&trace, CowTrace::observe};
        {
            const fault::ObserverScope scope(observer);
            success(file->commit(fixture.descriptor(), staged));
        }
        require(trace.sync_count == 3 && std::string_view{trace.order.data(), trace.sync_count} == "WMW" &&
                    (use_cow ? trace.wal_written == marker.size() : trace.wal_written > marker.size()) &&
                    trace.main_written == (fixture.images.size() + 1) * kPageBytes,
                "COW writes only 160 marker bytes and uses WMW; threshold fallback retains framed redo");
        file.reset();
        expect_pair(path, target, {});
        if (use_cow) {
            std::cout << "V3 COW commit witness: " << trace.wal_written << " WAL bytes, "
                      << trace.main_written << " main bytes, "
                      << std::string_view{trace.order.data(), trace.sync_count} << '\n';
        }
    }

    // An existing installed redo prefix is immutable until its own retirement boundary succeeds.
    auto file = prepare({.retain_small_redo = true, .enable_cow_commit = true});
    const auto& original = fixture.original;
    success(file->commit(original.descriptor(original.target), original.successor));
    const auto retained =
        aligned_redo(redo(original.identity, original.base, original.target, original.successor, 1));
    expect_pair(path, original.target_main(false), retained);
    const TestRoot fourth{4, 5, 5, 1};
    const std::array<TestImage, 3> next{
        page(original.identity, 7, 3, 4, std::array{std::byte{0x76}}),
        page(original.identity, 3, 4, 4, std::array{std::byte{0x64}}),
        alternating_root_set(original.identity, fourth, original.target, {4, 4}),
    };
    const CutPoint drain_cut{"cow-prefix-retirement", true, resize, before, 0, 1, 0, false};
    Injection failed_drain{drain_cut, log};
    fault::Observer drain_observer{&failed_drain, Injection::observe};
    {
        const fault::ObserverScope scope(drain_observer);
        const auto rejected = file->commit(original.descriptor(fourth), next);
        require(failed_drain.fired && !rejected && rejected.error().code == ErrorCode::io &&
                    take(file->anchor()) == original.descriptor(original.target),
                "failed retained-prefix retirement is a definite pre-arm COW failure");
    }
    expect_pair(path, original.target_main(false), retained);
    CowTrace trace{path, log};
    fault::Observer observer{&trace, CowTrace::observe};
    {
        const fault::ObserverScope scope(observer);
        success(file->commit(original.descriptor(fourth), next));
    }
    require(trace.pre_arm_wal_syncs == 1 && trace.wal_written == marker.size() && trace.sync_count == 3 &&
                std::string_view{trace.order.data(), trace.sync_count} == "WMW",
            "successful retry synchronizes retained retirement before the new COW marker");
    file.reset();
    const std::array pages{original.successor.front(), original.migrated.front(), next[0], next[1], next[2]};
    expect_pair(path, alternating_checkpoint(original.identity, fourth, original.target, pages), {});
}

/// Observe exact compact stream prefixes, complete recovery and ordinary framing fallback.
void interrupted_compact_wal(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const CompactWalFixture fixture;
    const auto base = fixture.base_main();
    const auto archive = fixture.complete_wal();
    const auto target = wire_anchor(fixture.identity, fixture.target);
    constexpr auto main_begin = kDataStart + kPageBytes;
    const std::array<CutPoint, 6> cuts{{
        {"compact-header-cut", true, write, before, 0, 1, 79, false},
        {"compact-frame-cut", true, write, before, kWalHeaderBytes, 1,
         kFramePrefixBytes + kPageHeaderBytes + 2 + 19, false},
        {"compact-footer-cut", true, write, before, archive.size() - kFooterBytes, 1, 19, false},
        {"compact-wal-sync", true, sync, before, 0, 1, 0, true},
        {"compact-home-cut", false, write, before, main_begin, 1, kPageBytes + 29, true},
        {"compact-anchor-cut", false, write, before, 0, 1, 51, true},
    }};
    for (const bool consuming : {false, true}) {
        for (const auto& cut : cuts) {
            const auto path = scratch.path(cut.name);
            const auto log = wal_path(path);
            write_file(path, base);
            write_file(log, {});
            auto file = take(paged::File::open(path));
            // The borrowed route submits one home vector. Consuming replay reconstructs one page at
            // a time. Cut the same logical byte of the second page for both native transfer shapes.
            auto transfer = cut;
            if (consuming && !cut.wal && cut.offset == main_begin) {
                transfer.offset += kPageBytes;
                transfer.prefix_bytes -= kPageBytes;
            }
            Injection injection{transfer, cut.wal ? log : path};
            injection.after_wal_arm = cut.wal;
            fault::Observer observer{&injection, Injection::observe};
            {
                const fault::ObserverScope scope(observer);
                const auto outcome = [&] {
                    if (!consuming) {
                        return file->commit(target, fixture.added);
                    }
                    auto source = take(paged::StagedPageImages::create(fixture.added.size()));
                    source.try_buffer_appends();
                    success(source.append(fixture.added));
                    return file->commit(target, std::move(source));
                }();
                require(injection.fired && injection.wrote_prefix == (cut.prefix_bytes != 0) && !outcome &&
                            outcome.error().code == ErrorCode::indeterminate,
                        cut.name);
            }
            file.reset();
            if (!cut.recovers_target) {
                const auto prefix = std::span{archive}.first(cut.offset + cut.prefix_bytes);
                require(read_file(path) == base && std::ranges::equal(read_file(log), prefix),
                        "interrupted compact writer preserves the exact stored WAL prefix");
            } else {
                auto expected = base;
                const auto successor = fixture.target_main(false);
                if (!cut.wal && cut.offset == main_begin) {
                    expected.append_range(std::span{successor}.subspan(main_begin, cut.prefix_bytes));
                } else if (!cut.wal) {
                    expected = successor;
                    std::ranges::copy(
                        std::span{base}.subspan(cut.prefix_bytes, kPageBytes - cut.prefix_bytes),
                        expected.begin() + static_cast<std::ptrdiff_t>(cut.prefix_bytes));
                }
                expect_pair(path, expected, archive);
            }
            const auto selected = cut.recovers_target ? fixture.target : fixture.base;
            const auto installed = cut.recovers_target ? fixture.target_main(true) : base;
            for (int attempt = 0; attempt < 2; ++attempt) {
                const auto reopened = take(paged::File::open(path));
                require(take(reopened->anchor()) == wire_anchor(fixture.identity, selected),
                        "compact replay and clean reopen select the exact generation");
                expect_pair(path, installed, {});
            }
        }
    }

    for (const bool staged : {false, true}) {
        auto frames = fixture.added;
        if (!staged) {
            // A second full page leaves less than a full page of saved bytes.
            std::array<std::byte, kPageBytes - kPageHeaderBytes> payload{};
            payload.back() = std::byte{1};
            frames.front() = page(fixture.identity, 3, 2, 2, payload);
        }
        const auto path = scratch.path(staged ? "compact-staged-fallback" : "compact-dense-fallback");
        const auto log = wal_path(path);
        write_file(path, base);
        write_file(log, {});
        auto file = take(paged::File::open(path));
        auto source = take(paged::StagedPageImages::create(frames.size()));
        if (staged) {
            success(source.append(frames));
        }
        const CutPoint cut{"compact-fallback-sync", true, sync, before, 0, 1, 0, true};
        Injection injection{cut, log};
        injection.after_wal_arm = true;
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = staged ? file->commit(target, source) : file->commit(target, frames);
            require(injection.fired && !outcome && outcome.error().code == ErrorCode::indeterminate,
                    "ordinary fallback reaches the full WAL synchronization");
        }
        file.reset();
        expect_pair(path, base, redo(fixture.identity, fixture.base, fixture.target, frames));
    }
}

/// Cut inside multi-page live transfers and compare both durable states with independent bytes.
void interrupted_live_windows(const Scratch& scratch, const RecoveryFixture& fixture) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const TestRoot target{2, 24, 24};
    std::vector<TestImage> frames;
    frames.reserve(21);
    for (auto id = fixture.base.high_water + 1; id < target.root; ++id) {
        frames.push_back(id == 5 ? fixture.added[1]
                                 : page(fixture.identity, 7, id, 2, std::array{std::byte{0x71}}));
    }
    frames.push_back(root_set(fixture.identity, target, 5, 2));
    const auto base = fixture.base_main();
    const auto archive = redo(fixture.identity, fixture.base, target, frames);
    std::vector<TestImage> all(fixture.original.begin(), fixture.original.end());
    all.insert(all.end(), frames.begin(), frames.end());
    const auto successor = checkpoint(fixture.identity, target, all);
    constexpr auto main_begin = kDataStart + 3 * kPageBytes;
    constexpr std::array<CutPoint, 3> cuts{{
        {"wal-window-cross-frame", true, write, before, kWalHeaderBytes + 8 * kFrameBytes, 1,
         kFrameBytes + kFramePrefixBytes + 13, false},
        {"main-window-cross-page", false, write, before, main_begin, 1, 2 * kPageBytes + 19, true},
        {"main-second-window", false, write, before, main_begin + 17 * kPageBytes, 1, kPageBytes + 37, true},
    }};
    for (const auto& cut : cuts) {
        const auto path = scratch.path(cut.name);
        const auto wal = wal_path(path);
        write_file(path, base);
        write_file(wal, {});
        auto file = take(paged::File::open(path));
        Injection injection{cut, cut.wal ? wal : path};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->commit(wire_anchor(fixture, target), frames);
            require(injection.fired && injection.wrote_prefix && !outcome &&
                        outcome.error().code == ErrorCode::indeterminate,
                    cut.name);
        }
        file.reset();
        if (cut.wal) {
            const auto prefix = std::span{archive}.first(cut.offset + cut.prefix_bytes);
            require(read_file(path) == base && std::ranges::equal(read_file(wal), prefix),
                    "a torn live WAL window contains exactly the preceding canonical bytes");
            expect_ready(path, fixture, fixture.base, base);
        } else {
            auto expected = base;
            const auto prefix =
                std::span{successor}.subspan(main_begin, cut.offset - main_begin + cut.prefix_bytes);
            expected.insert(expected.end(), prefix.begin(), prefix.end());
            expect_pair(path, expected, archive);
            expect_ready(path, fixture, target, successor);
        }
    }
}

/// Checks that recovery admits the exact expected reserve transition.
void interrupted_reserve_consumption(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const CreditFixture fixture;
    constexpr std::array<CutPoint, 4> cuts{{
        {"credit-wal-footer", true, write, before, kWalHeaderBytes + 3 * kFrameBytes, 1, 19, false},
        {"credit-reused-home-page", false, write, before, kDataStart + kPageBytes, 1, 103, true},
        {"credit-peer-anchor", false, write, before, kPageBytes, 1, 51, true},
        {"credit-both-anchors", false, sync, after, 0, 2, 0, true},
    }};
    const auto base = fixture.base_main();
    const auto target = fixture.target_main();
    const auto complete = redo(fixture.identity, fixture.base, fixture.target, fixture.target_frames);
    for (const auto& cut : cuts) {
        const auto path = scratch.path(cut.name);
        const auto wal = wal_path(path);
        write_file(path, base);
        write_file(wal, {});
        auto file = take(paged::File::open(path));
        Injection injection{cut, cut.wal ? wal : path};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->commit(fixture.as_anchor(fixture.target), fixture.target_frames);
            require(injection.fired && injection.wrote_prefix == (cut.prefix_bytes != 0) && !outcome &&
                        outcome.error().code == ErrorCode::indeterminate,
                    cut.name);
        }
        file.reset();
        if (cut.recovers_target) {
            require(read_file(wal) == complete, "a complete reuse WAL matches independent bytes");
        } else {
            const auto prefix = std::span(complete).first(cut.offset + cut.prefix_bytes);
            require(std::ranges::equal(read_file(wal), prefix), "the pre-footer reuse WAL is incomplete");
        }
        const auto reopened = take(paged::File::open(path));
        require(take(reopened->anchor()) ==
                    fixture.as_anchor(cut.recovers_target ? fixture.target : fixture.base),
                "recovery admits the exact expected reserve transition");
        expect_pair(path, cut.recovers_target ? target : base, {});
    }
    std::cout << "Paged credit consumption recovery passed at " << cuts.size() << " native failure points\n";
}

/// Exercise both loss of the durability authority and a torn recycled Reserve after arm.
void interrupted_reclamation(const Scratch& scratch) {
    using enum fault::Boundary;
    using enum fault::Operation;
    const RetiredRootFixture fixture;
    const auto base = fixture.descriptor(fixture.base);
    const auto target = fixture.descriptor(fixture.target);
    const auto stable = checkpoint(fixture.identity, fixture.base, fixture.original);
    const std::array<std::uint64_t, 1> credits{2};
    const std::array frames{credit_root(fixture.identity, fixture.target, {}, credits, base.root),
                            page(fixture.identity, 2, credits.front(), target.generation, {})};
    const std::array homes{frames.front(), frames.back(), fixture.original.back()};
    const auto expected = checkpoint(fixture.identity, fixture.target, homes);
    const auto complete = redo(fixture.identity, fixture.base, fixture.target, frames);
    constexpr std::array<CutPoint, 2> cuts{{
        {"reclamation-incomplete-wal", true, write, before, kWalHeaderBytes + 2 * kFrameBytes, 1, 19, false},
        {"reclamation-torn-reserve", false, write, before, kDataStart, 1, kPageBytes + 20, true},
    }};
    for (const auto& cut : cuts) {
        const auto path = scratch.path(cut.name);
        const auto wal = wal_path(path);
        write_file(path, stable);
        write_file(wal, {});
        auto file = take(paged::File::open(path));
        Injection injection{cut, cut.wal ? wal : path};
        fault::Observer observer{&injection, Injection::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->reclaim_pages();
            require(injection.fired && injection.wrote_prefix && !outcome &&
                        outcome.error().code == ErrorCode::indeterminate,
                    cut.name);
        }
        file.reset();
        if (cut.recovers_target) {
            require(read_file(wal) == complete, "a torn reclaimed page retains the exact WAL authority");
            auto torn = stable;
            std::ranges::copy(std::span(expected).subspan(kDataStart, cut.prefix_bytes),
                              std::span(torn).subspan(kDataStart).begin());
            expect_pair(path, torn, complete);
        } else {
            const auto prefix = std::span(complete).first(cut.offset + cut.prefix_bytes);
            expect_pair(path, stable, {prefix.begin(), prefix.end()});
        }
        const auto reopened = take(paged::File::open(path));
        require(take(reopened->anchor()) == (cut.recovers_target ? target : base),
                "reopen publishes the exact expected reclamation generation");
        expect_pair(path, cut.recovers_target ? expected : stable, {});
    }
}

/// Check the transport gate on a reused predecessor and a consumed Reserve.
void durable_read_gate_admission(const Scratch& scratch) {
    using enum fault::Boundary;

    using enum fault::Operation;
    {
        const CreditFixture fixture;
        const auto path = scratch.path("credit-exclusive-gate");
        write_file(path, fixture.base_main());
        write_file(wal_path(path), {});
        auto file = take(paged::File::open(path));
        const auto epoch = take(file->pin_root_epoch());
        require(epoch->anchor() == fixture.as_anchor(fixture.base),
                "Reserve fallback retains a registered base epoch");
        std::shared_mutex gate;
        std::unique_lock lock(gate);

        struct ObserveGate {
            const std::unique_lock<std::shared_mutex>& lock;
            bool reached{};
            bool retained = true;

            static fault::Decision observe(void* context, const fault::Event& event) noexcept {
                auto& state = *static_cast<ObserveGate*>(context);
                if (event.operation == sync && event.boundary == before) {
                    state.reached = true;
                    state.retained = state.retained && state.lock.owns_lock();
                }

                return {};
            }
        } observed{lock};

        fault::Observer observer{&observed, ObserveGate::observe};
        const fault::ObserverScope scope(observer);
        success(file->commit(fixture.as_anchor(fixture.target), fixture.target_frames, &lock));
        require(observed.reached && observed.retained && lock.owns_lock(),
                "consuming a non-root Reserve retains exclusive gate ownership");
    }

    const RetiredRootFixture fixture;
    const auto path = scratch.path("retired-overlap-gate");
    const auto base = fixture.descriptor(fixture.base);
    const auto target = fixture.descriptor(fixture.target);
    const auto retired = fixture.descriptor(fixture.first).root;
    write_file(path, checkpoint(fixture.identity, fixture.base, fixture.original));
    write_file(wal_path(path), {});
    auto file = take(paged::File::open(path));
    const auto epoch = take(file->pin_root_epoch());
    std::shared_mutex gate;
    std::unique_lock lock(gate);
    TestImage untouched{};
    const auto wrong_kind = file->read_snapshot_page(*epoch, retired, paged::PageKind::row, untouched);
    const auto wrong_birth =
        file->read_snapshot_page(*epoch, {retired.id, base.generation}, paged::PageKind::row, untouched);
    require(!wrong_kind && !wrong_birth, "the intact predecessor has no content authority");

    struct PausedTransport {
        const std::filesystem::path& path;
        std::binary_semaphore reached{0};
        std::binary_semaphore checked{0};
        bool fired{};

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& pause = *static_cast<PausedTransport*>(context);
            if (!pause.fired && event.path == pause.path && event.operation == write &&
                event.boundary == after && event.offset == kDataStart) {
                pause.fired = true;
                pause.reached.release();
                pause.checked.acquire();
                return {fault::Effect::fail_io};
            }
            return {};
        }
    } pause{path};

    bool reader_ok = false;
    std::jthread reader([&] {
        pause.reached.acquire();
        try {
            const std::shared_lock shared(gate, std::try_to_lock);
            if (pause.fired && shared.owns_lock()) {
                TestImage scratch{};
                const auto kind = file->read_snapshot_page(*epoch, retired, paged::PageKind::row, scratch);
                const auto birth = file->read_snapshot_page(*epoch, {retired.id, base.generation},
                                                            paged::PageKind::row, scratch);
                reader_ok = !kind && !birth && kind.error().code == wrong_kind.error().code &&
                            kind.error().message == wrong_kind.error().message &&
                            birth.error().code == wrong_birth.error().code &&
                            birth.error().message == wrong_birth.error().message && scratch == untouched &&
                            file->read_snapshot_page(*epoch, base.root, paged::PageKind::root_set, scratch) &&
                            scratch == fixture.original.back();
            }
        } catch (...) {
            reader_ok = false;
        }
        pause.checked.release();
    });
    fault::Observer observer{&pause, PausedTransport::observe};
    const auto result = [&] {
        const fault::ObserverScope scope(observer);
        return file->commit(target, fixture.successor, &lock);
    }();
    if (!pause.fired) {
        pause.reached.release();
    }
    reader.join();
    require(pause.fired && reader_ok && lock.owns_lock() && !result &&
                result.error().code == ErrorCode::indeterminate,
            "retired predecessor overlap preserves old reads and exact errors, then settles armed failure");
    require(!file->anchor(), "the relocked owner rejects reads after terminal poison");
    lock.unlock();
    file.reset();
    expect_file_exact(wal_path(path),
                      redo(fixture.identity, fixture.base, fixture.target, fixture.successor));
    file = take(paged::File::open(path));
    require(take(file->anchor()) == target, "the ordinary complete WAL recovers the overlapping commit");
    expect_pair(path, fixture.target_main(), {});
}
#endif

} // namespace

/// Runs paged file commit, recovery and replay fault witnesses.
int main([[maybe_unused]] int argc, [[maybe_unused]] char** argv) {
    try {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        if (argc == 4 && std::string_view(argv[1]) == "--interrupt-deferred") {
            stop_deferred_successor(argv[2], argv[3]);
            return 1;
        }
        if (argc == 4 && (std::string_view(argv[1]) == "--interrupt-backup-sidecar" ||
                          std::string_view(argv[1]) == "--interrupt-backup-linked" ||
                          std::string_view(argv[1]) == "--interrupt-backup-installed")) {
            stop_backup_installation(argv[2], argv[3], argv[1]);
            return 1;
        }
        require(argc == 1, "unexpected storage fault witness arguments");
#endif
        ordered_wal_crc_matches_full_bytes();
        const Scratch scratch;
        const RecoveryFixture fixture;
        create_commit_and_lazy_fault_in(scratch, fixture);
        staged_commit_equivalence(scratch, fixture);
        staged_large_window_equivalence(scratch, fixture);
        buffered_staged_tail_equivalence(scratch, fixture);
        replay_binds_admitted_destination(scratch, fixture);
        owned_root_epochs(scratch, fixture);
        owned_epoch_row_scratch(scratch, fixture);
        owned_epoch_directory_scratch(scratch, fixture);
        cached_page_pins(scratch, fixture);
        cached_page_allocation_failure(scratch, fixture);
        indexed_cache_eviction(scratch, fixture);
        namespace_and_exclusive_open(scratch, fixture);
        open_or_create_admission(fixture);
        competing_open_or_create(fixture);
        exclusive_wal_open(scratch);
        recover_prefix_and_replay(scratch, fixture);
        inspection_groups_preserve_order(scratch, fixture);
        rejected_archives_preserve_files(scratch, fixture);
        durable_reserve_credits(scratch);
        interleaved_reserve_credits(scratch);
        reuse_retired_root(scratch);
        recover_retired_root(scratch);
        alternating_anchor_protocol(scratch);
        alternating_anchor_recovery(scratch);
        compact_wal_recovery(scratch);
        retained_redo_prefix(scratch);
        deferred_home_recovery(scratch, false);
        deferred_home_recovery(scratch, true);
        tail_intent_recovery(scratch);
        cow_intent_recovery(scratch);
        compact_wal_alternating_peer(scratch);
        recover_reclaimed_pages(scratch);
        live_reclamation_selection(scratch);
        release_physical_ranges(scratch);
        checked_table_reachability_cache();
        checked_row_page_reachability_cache();
        dense_row_reachability_graph();
        reclamation_census_windows();
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        incremental_reclamation_selection(scratch);
        observe_join_windows(":memory:", false);
        observe_join_windows(":memory:", true);
        observe_join_windows(scratch.path("window-proof"), true);
        interrupted_native_create(fixture);
        interrupted_open_or_create(fixture);
        deferred_empty_wal_sync(scratch, fixture);
        interrupted_native_commit(scratch, fixture);
        interrupted_alternating_commit(scratch);
        interrupted_retained_redo(scratch);
        interrupted_deferred_home(scratch, false);
        interrupted_deferred_home(scratch, true);
        deferred_process_loss(scratch, std::filesystem::absolute(argv[0]));
        backup_process_loss(scratch, std::filesystem::absolute(argv[0]));
        backup_no_space(scratch, fixture);
        interrupted_backup_settlement(scratch);
        interrupted_backup_parent_acknowledgement(scratch);
        automatic_small_checkpoint_dispatch(scratch);
        interrupted_installed_retirement(scratch, fixture);
        interrupted_tail_intent(scratch);
        interrupted_cow_intent(scratch);
        interrupted_compact_wal(scratch);
        interrupted_staged_commit(scratch, fixture);
        consuming_staged_publication(scratch, fixture);
        automatic_large_cow_dispatch(scratch);
        automatic_deferred_reuse_recovery(scratch);
        automatic_retained_deferred_transition(scratch);
        automatic_deferred_cow_transition(scratch);
        interrupted_large_staged_commit(scratch, fixture);
        interrupted_live_windows(scratch, fixture);
        interrupted_reserve_consumption(scratch);
        interrupted_reclamation(scratch);
        durable_read_gate_admission(scratch);
        interrupted_reclamation_census();
        scheduled_physical_release(scratch);
        synchronized_sparse_ranges(scratch);
        interrupted_physical_release(scratch);
        interrupted_relational_row_window();
#endif
        std::cout << "Paged create, append commit, root-only open, lazy checks, redo and rejection passed\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
