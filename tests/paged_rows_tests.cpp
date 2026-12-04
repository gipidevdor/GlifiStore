// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/rows.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

namespace paged = glifistore::storage::paged;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;

constexpr paged::Identity kIdentity{67, 73};
constexpr std::uint64_t kTable = 19;
constexpr std::uint64_t kSchema = 2;
constexpr paged::PageRef kRows{75, 4};
constexpr paged::PageRef kLeft{76, 6};
constexpr paged::PageRef kRight{77, 6};
constexpr paged::PageRef kRoot{83, 7};
constexpr std::array kValueA{std::byte{1}, std::byte{0x30}, std::byte{0x10}};
constexpr std::array kValueB{std::byte{2}, std::byte{0x2a}};
constexpr std::array kRecords{paged::RowRecordImage{5, 2, kValueA}, paged::RowRecordImage{9, 4, kValueB}};
constexpr std::array kChildren{paged::RowDirectoryChild{5, kLeft}, paged::RowDirectoryChild{50, kRight}};
constexpr std::array kLeftEntries{paged::RowDirectoryEntry{5, 2, paged::RowRecordLocation{kRows, 1}},
                                  paged::RowDirectoryEntry{9, 4, paged::RowRecordLocation{kRows, 2}}};

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Requires the checked error code so a different failure does not satisfy the witness.
template <typename T> void rejects(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

// Construct oracle bytes without the production role codec or little-endian helpers.
template <typename T> void write(std::span<std::byte> bytes, std::size_t offset, T number) {
    static_assert(std::is_unsigned_v<T>);
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        bytes[offset + index] = static_cast<std::byte>(number % 256U);
        number = static_cast<T>(number / 256U);
    }
}

/// Writes the format tag at the start of the independent page image.
void tag(std::span<std::byte> bytes, std::string_view value) {
    std::ranges::copy(std::as_bytes(std::span(value)), bytes.begin());
}

/// Checks row slots have independent canonical bytes.
void row_pages() {
    std::array<std::byte, 69> body{};
    tag(body, "GVR3");
    write(body, 4, std::uint16_t{2});
    write(body, 8, kTable);
    write(body, 16, kSchema);
    write(body, 24, std::uint64_t{5});
    write(body, 32, std::uint64_t{2});
    write(body, 40, std::uint16_t{64});
    write(body, 42, std::uint16_t{3});
    write(body, 44, std::uint64_t{9});
    write(body, 52, std::uint64_t{4});
    write(body, 60, std::uint16_t{67});
    write(body, 62, std::uint16_t{2});
    std::ranges::copy(kValueA, body.begin() + 64);
    std::ranges::copy(kValueB, body.begin() + 67);
    const auto page = take(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, kRecords));
    require(page == take(paged::encode_page(paged::PageKind::row, kRows, kIdentity, body)),
            "row slots have independent canonical bytes");
    const auto view = take(paged::RowPageView::open(page, kRows, kIdentity, kTable, kSchema));
    const auto first = view.record(1);
    const auto second = view.record(2);
    require(view.size() == 2 && first && first->row_id == 5 && first->version == 2 &&
                first->bytes.data() == page.data() + 128 && std::ranges::equal(first->bytes, kValueA) &&
                second && second->row_id == 9 && second->version == 4 &&
                std::ranges::equal(second->bytes, kValueB) && !view.record(0) && !view.record(3),
            "one-based slots return borrowed row witnesses");
    rejects(paged::RowPageView::open(page, {kRows.id, 3}, kIdentity, kTable, kSchema), ErrorCode::corruption,
            "wrong incarnation rejects");
    rejects(paged::RowPageView::open(page, kRows, {67, 75}, kTable, kSchema), ErrorCode::corruption,
            "wrong identity rejects");
    rejects(paged::RowPageView::open(page, kRows, kIdentity, kTable + 1, kSchema), ErrorCode::corruption,
            "wrong table rejects");
    rejects(paged::RowPageView::open(page, kRows, kIdentity, kTable, kSchema + 1), ErrorCode::corruption,
            "wrong schema rejects");
    std::array<std::byte, paged::kMaxInlineRowBytes + 1> maximum{};
    paged::RowRecordImage largest{1, 4, std::span(maximum).first(paged::kMaxInlineRowBytes)};
    const auto full = take(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, std::span(&largest, 1)));
    require(take(paged::decode_page(full)).payload_size == paged::kPagePayloadBytes,
            "last inline byte is admitted");
    largest.bytes = maximum;
    rejects(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, std::span(&largest, 1)),
            ErrorCode::limit, "first excess inline byte rejects");
    auto invalid = kRecords;
    invalid[1].row_id = 5;
    rejects(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, invalid), ErrorCode::invalid_argument,
            "duplicate RowId rejects");
    write(body, 60, std::uint16_t{66});
    const auto changed = take(paged::encode_page(paged::PageKind::row, kRows, kIdentity, body));
    rejects(paged::RowPageView::open(changed, kRows, kIdentity, kTable, kSchema), ErrorCode::corruption,
            "valid envelope with overlapping row slots rejects");
}

/// Checks that each location variant has independent canonical bytes.
void directory_pages() {
    const std::array entries{kLeftEntries[0], paged::RowDirectoryEntry{9, 3, paged::RowTombstone{}},
                             paged::RowDirectoryEntry{20, 6, paged::SegmentRowLocation{317, 0}}};
    std::array<std::byte, 160> body{};
    tag(body, "GVD3");
    write(body, 4, std::uint16_t{3});
    write(body, 8, kTable);
    write(body, 16, std::uint64_t{5});
    write(body, 24, std::uint64_t{2});
    write(body, 32, std::uint8_t{1});
    write(body, 40, kRows.id);
    write(body, 48, kRows.birth);
    write(body, 56, std::uint16_t{1});
    write(body, 64, std::uint64_t{9});
    write(body, 72, std::uint64_t{3});
    write(body, 112, std::uint64_t{20});
    write(body, 120, std::uint64_t{6});
    write(body, 128, std::uint8_t{2});
    write(body, 136, std::uint64_t{317});
    const auto page = take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, entries));
    require(page == take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, body)),
            "each location variant has independent canonical bytes");
    const auto leaf = take(paged::RowDirectoryView::open(page, kLeft, kIdentity, kTable));
    require(leaf.size() == 3 && leaf.height() == 0 && leaf.minimum() == 5 && leaf.maximum_fence() == 20 &&
                leaf.entry(0) == entries[0] && leaf.find(9) == entries[1] && leaf.find(20) == entries[2] &&
                !leaf.find(19) && !leaf.route(5) && !leaf.entry(3),
            "numeric directory lookups preserve record, tombstone and segment bindings");
    write(body, 64 + 24, std::uint64_t{12});
    auto invalid = take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, body));
    rejects(paged::RowDirectoryView::open(invalid, kLeft, kIdentity, kTable), ErrorCode::corruption,
            "noncanonical tombstone location bytes reject after sealing");

    const auto root = take(paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 1, kChildren));
    std::array<std::byte, 64> branch{};
    tag(branch, "GVD3");
    write(branch, 4, std::uint16_t{2});
    write(branch, 6, std::uint8_t{1});
    write(branch, 8, kTable);
    write(branch, 16, std::uint64_t{5});
    write(branch, 24, kLeft.id);
    write(branch, 32, kLeft.birth);
    write(branch, 40, std::uint64_t{50});
    write(branch, 48, kRight.id);
    write(branch, 56, kRight.birth);
    require(root == take(paged::encode_page(paged::PageKind::row_directory, kRoot, kIdentity, branch)),
            "ordered child references have independent canonical bytes");
    const auto parent = take(paged::RowDirectoryView::open(root, kRoot, kIdentity, kTable));
    const auto left = parent.route(49);
    const auto right = parent.route(50);
    require(parent.height() == 1 && parent.minimum() == 5 && parent.maximum_fence() == 50 &&
                !parent.route(4) && left && left->child == kChildren[0] && left->upper == 50 && right &&
                right->child == kChildren[1] && !right->upper && !parent.find(5),
            "branch routes inclusive lower fences with an exclusive upper witness");
    write(branch, 56, kRoot.birth + 1);
    invalid = take(paged::encode_page(paged::PageKind::row_directory, kRoot, kIdentity, branch));
    rejects(paged::RowDirectoryView::open(invalid, kRoot, kIdentity, kTable), ErrorCode::corruption,
            "future child birth rejects after sealing");
    const std::vector<paged::RowDirectoryEntry> excess(paged::kMaxRowDirectoryLeafEntries + 1,
                                                       entries.front());
    rejects(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, excess), ErrorCode::limit,
            "leaf entry count cannot exceed page capacity");
}

/// Checks exact lookup reads only its route.
void lookup_and_resolution() {
    const std::array end{paged::RowDirectoryEntry{50, 6, paged::RowTombstone{}}};
    auto left = take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, kLeftEntries));
    const auto right = take(paged::encode_row_directory_leaf(kRight, kIdentity, kTable, end));
    const auto root = take(paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 1, kChildren));
    const auto row = take(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, kRecords));
    unsigned reads = 0;
    const auto reader = [&](paged::PageRef ref, paged::PageKind kind,
                            std::span<std::byte> output) -> Result<void> {
        ++reads;
        const std::array<std::pair<paged::PageRef, const paged::PageImage*>, 3> images{
            {{kLeft, &left}, {kRight, &right}, {kRoot, &root}}};
        if (kind == paged::PageKind::row && ref == kRows) {
            std::ranges::copy(row, output.begin());
            return {};
        }
        if (kind == paged::PageKind::row_directory) {
            for (const auto& [stored, image] : images) {
                if (stored == ref) {
                    std::ranges::copy(*image, output.begin());
                    return {};
                }
            }
        }
        return std::unexpected(Error{ErrorCode::io, "injected read failure"});
    };

    require(!take(paged::lookup_row_directory({}, kIdentity, kTable, 5, reader)) && reads == 0,
            "null root is an empty directory");
    const auto match = take(paged::lookup_row_directory(kRoot, kIdentity, kTable, 9, reader));
    require(match == kLeftEntries[1] && reads == 2, "exact lookup reads only its route");
    paged::PageImage scratch{};
    const auto resolved =
        take(paged::resolve_row_record(*match, kIdentity, kTable, kSchema, scratch, reader));
    require(resolved.row_id == 9 && resolved.version == 4 && std::ranges::equal(resolved.bytes, kValueB) &&
                resolved.bytes.data() == scratch.data() + 131 && reads == 3,
            "resolution returns a checked record in caller storage");
    auto stale = *match;
    stale.version = 2;
    rejects(paged::resolve_row_record(stale, kIdentity, kTable, kSchema, scratch, reader),
            ErrorCode::corruption, "slot at same incarnation cannot stand in for stale logical version");
    require(take(paged::lookup_row_directory(kRoot, kIdentity, kTable, 50, reader)) == end.front() &&
                !take(paged::lookup_row_directory(kRoot, kIdentity, kTable, 4, reader)) &&
                !take(paged::lookup_row_directory(kRoot, kIdentity, kTable, 17, reader)),
            "point traversal handles branch boundaries, tombstones and gaps");
    rejects(paged::lookup_row_directory({100, 8}, kIdentity, kTable, 9, reader), ErrorCode::io,
            "reader failures retain their code");

    auto malformed = kLeftEntries;
    malformed[1].row_id = 50;
    left = take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, malformed));
    rejects(paged::lookup_row_directory(kRoot, kIdentity, kTable, 9, reader), ErrorCode::corruption,
            "admitted local bytes that cross the parent fence reject during traversal");
    malformed = kLeftEntries;
    malformed[0].row_id = 6;
    left = take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, malformed));
    rejects(paged::lookup_row_directory(kRoot, kIdentity, kTable, 9, reader), ErrorCode::corruption,
            "incorrect child minimum rejects during traversal");
}

} // namespace

/// Runs row-directory routing, version checks and slot decoding cases.
int main() {
    try {
        row_pages();
        directory_pages();
        lookup_and_resolution();
        std::cout << "paged row page and directory checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
