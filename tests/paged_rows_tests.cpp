// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/relative_row_slots.hpp"
#include "storage/paged/row_append.hpp"
#include "storage/paged/row_update.hpp"
#include "storage/paged/rows.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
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
                std::ranges::equal(second->bytes, kValueB) && !view.record(0) && !view.record(3) &&
                !view.record(std::numeric_limits<std::uint16_t>::max()),
            "one-based slots return borrowed row witnesses");
    rejects(paged::RowPageView::open(page, {kRows.id, 3}, kIdentity, kTable, kSchema), ErrorCode::corruption,
            "wrong incarnation rejects");
    rejects(paged::RowPageView::open(page, kRows, {67, 75}, kTable, kSchema), ErrorCode::corruption,
            "wrong identity rejects");
    rejects(paged::RowPageView::open(page, kRows, kIdentity, kTable + 1, kSchema), ErrorCode::corruption,
            "wrong table rejects");
    rejects(paged::RowPageView::open(page, kRows, kIdentity, kTable, kSchema + 1), ErrorCode::corruption,
            "wrong schema rejects");
    std::array<std::byte, paged::kMaxInlineRowBytes + 1> maximum;
    maximum.fill(std::byte{0xa5});
    paged::RowRecordImage largest{1, 4, std::span(maximum).first(paged::kMaxInlineRowBytes)};
    const auto full = take(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, std::span(&largest, 1)));
    const auto full_view = take(paged::RowPageView::open(full, kRows, kIdentity, kTable, kSchema));
    const auto full_record = full_view.record(1);
    require(take(paged::decode_page(full)).payload_size == paged::kPagePayloadBytes && full_record &&
                std::ranges::equal(full_record->bytes, largest.bytes),
            "the entire maximum record is preserved through the last inline byte");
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

/// Verify relative RowIds, complete birth witnesses and the ordinary slot domain independently.
void relative_row_pages() {
    constexpr auto packing = paged::RowPagePacking::relative_birth;
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    constexpr auto difference = std::numeric_limits<std::uint16_t>::max();
    constexpr auto first_id = maximum - difference;
    const std::array records{paged::RowRecordImage{first_id, kRows.birth, kValueA},
                             paged::RowRecordImage{maximum, kRows.birth, kValueB}};
    std::array<std::byte, 49> body{};
    tag(body, "GVR3");
    write(body, 4, std::uint16_t{2});
    write(body, 6, std::uint16_t{1});
    write(body, 8, kTable);
    write(body, 16, kSchema);
    write(body, 24, first_id);
    write(body, 32, std::uint16_t{0});
    write(body, 34, std::uint16_t{44});
    write(body, 36, std::uint16_t{3});
    write(body, 38, difference);
    write(body, 40, std::uint16_t{47});
    write(body, 42, std::uint16_t{2});
    std::ranges::copy(kValueA, body.begin() + 44);
    std::ranges::copy(kValueB, body.begin() + 47);
    const auto page = take(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, records, packing));
    require(page == take(paged::encode_page(paged::PageKind::row, kRows, kIdentity, body)),
            "relative slots have independent canonical bytes through the maximum absolute identity");
    const auto view = take(paged::RowPageView::open(page, kRows, kIdentity, kTable, kSchema));
    const auto first = view.record(1);
    const auto last = view.record(2);
    require(first && last && first->row_id == first_id && last->row_id == maximum &&
                first->version == kRows.birth && last->version == kRows.birth &&
                std::ranges::equal(first->bytes, kValueA) && std::ranges::equal(last->bytes, kValueB) &&
                !view.record(0) && !view.record(3) && !view.record(std::numeric_limits<std::uint16_t>::max()),
            "relative slots reconstruct exact row and birth witnesses without widening the slot domain");

    require(!view.covers_dense_birth(1, 2, first_id, kRows.birth) &&
                view.covers_dense_birth(2, 1, maximum, kRows.birth),
            "a sparse page declines a gapped run and admits the last identity without wrapping");
    const auto rejects_body = [&](std::span<const std::byte> bytes, std::string_view message) {
        const auto malformed = take(paged::encode_page(paged::PageKind::row, kRows, kIdentity, bytes));
        rejects(paged::RowPageView::open(malformed, kRows, kIdentity, kTable, kSchema), ErrorCode::corruption,
                message);
    };
    auto malformed = body;
    write(malformed, 32, std::uint16_t{1});
    rejects_body(malformed, "the first relative coordinate must be canonical zero");
    malformed = body;
    write(malformed, 38, std::uint16_t{0});
    rejects_body(malformed, "duplicate relative identities reject");
    malformed = body;
    write(malformed, 24, first_id + 1);
    rejects_body(malformed, "relative identity cannot overflow the absolute RowId domain");
    malformed = body;
    write(malformed, 24, std::uint64_t{0});
    rejects_body(malformed, "the base must be a positive RowId");
    malformed = body;
    write(malformed, 40, std::uint16_t{46});
    rejects_body(malformed, "relative slot offsets must retain contiguous record geometry");
    malformed = body;
    write(malformed, 6, std::uint16_t{2});
    rejects_body(malformed, "an unassigned row-page packing mode rejects");
    rejects_body(std::span{body}.first(31), "a short relative header rejects");
    rejects_body(std::span{body}.first(body.size() - 1), "a short relative payload rejects");

    auto invalid = records;
    invalid[1].version = kRows.birth - 1;
    rejects(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, invalid, packing),
            ErrorCode::invalid_argument, "relative rows require the exact page birth");
    invalid = records;
    --invalid[0].row_id;
    rejects(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, invalid, packing),
            ErrorCode::invalid_argument, "a wider relative identity span declines before sealing");
    const auto ordinary = take(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, invalid));
    const auto sparse = take(paged::RowPageView::open(ordinary, kRows, kIdentity, kTable, kSchema));
    require(sparse.uniform_records(2, 1, kValueB.size()).empty() &&
                std::ranges::equal(view.uniform_records(2, 1, kValueB.size()), kValueB),
            "only relative packing lends payloads and no identity density is assumed");
    const std::array<std::byte, 4> longer{};
    const std::array varied{
        paged::RowRecordImage{1, kRows.birth, kValueA}, paged::RowRecordImage{2, kRows.birth, kValueB},
        paged::RowRecordImage{3, kRows.birth, longer}, paged::RowRecordImage{4, kRows.birth, kValueA}};
    const auto mixed = take(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, varied, packing));
    const auto uneven = take(paged::RowPageView::open(mixed, kRows, kIdentity, kTable, kSchema));
    require(uneven.covers_dense_birth(1, 4, 1, kRows.birth) && uneven.uniform_records(1, 4, 3).empty() &&
                uneven.uniform_records(2, 2, 3).empty(),
            "matching endpoint widths and aggregate extent cannot hide compensating interior lengths");
    require(sparse.record(2)->row_id == maximum && !sparse.covers_dense_birth(2, 1, maximum, kRows.birth),
            "ordinary pages retain the complete sparse identity domain");
    std::vector<paged::RowRecordImage> slots;
    slots.reserve(paged::kMaxRowPageSlots + 1);
    for (std::size_t index = 0; index < paged::kMaxRowPageSlots + 1; ++index) {
        slots.push_back({index + 1, kRows.birth, kValueA});
    }
    const auto complete = take(paged::encode_row_page(
        kRows, kIdentity, kTable, kSchema, std::span{slots}.first(paged::kMaxRowPageSlots), packing));
    const auto dense = take(paged::RowPageView::open(complete, kRows, kIdentity, kTable, kSchema));
    const auto suffix = dense.uniform_records(2, dense.size() - 1, kValueA.size());
    const auto second = dense.record(2);
    require(second && suffix.size() == (dense.size() - 1) * kValueA.size() &&
                suffix.data() == second->bytes.data() &&
                std::ranges::equal(suffix.last(kValueA.size()), kValueA),
            "a noninitial borrowed range reaches the final admitted payload");
    require(dense.uniform_records(0, 1, 3).empty() && dense.uniform_records(1, 0, 3).empty() &&
                dense.uniform_records(1, 1, 0).empty() && dense.uniform_records(2, dense.size(), 3).empty() &&
                dense.uniform_records(1, std::numeric_limits<std::size_t>::max(), 3).empty() &&
                dense.uniform_records(1, 2, std::numeric_limits<std::size_t>::max()).empty(),
            "empty and excessive runs or widths decline before borrowing body bytes");
    require(dense.size() == paged::kMaxRowPageSlots, "the maximum existing locator slot count remains valid");
    require(dense.covers_dense_birth(1, dense.size(), 1, kRows.birth) &&
                dense.covers_dense_birth(2, dense.size() - 1, 2, kRows.birth) &&
                !dense.covers_dense_birth(2, 2, 1, kRows.birth) &&
                !dense.covers_dense_birth(2, 2, 2, kRows.birth - 1),
            "dense birth endpoints bind a noninitial run to its exact first identity and version");
    require(!dense.covers_dense_birth(0, 1, 1, kRows.birth) &&
                !dense.covers_dense_birth(1, 0, 1, kRows.birth) &&
                !dense.covers_dense_birth(2, dense.size(), 2, kRows.birth) &&
                !dense.covers_dense_birth(difference, 1, 1, kRows.birth) &&
                !dense.covers_dense_birth(1, std::numeric_limits<std::size_t>::max(), 1, kRows.birth),
            "dense proof declines empty, unaddressable and excessive spans before slot arithmetic");
    rejects(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, slots, packing), ErrorCode::limit,
            "a relative page retains the existing slot cap even when physical bytes would fit");
}

/// Compare native and scalar coordinate checks against independently encoded slot extents.
void relative_row_slot_kernel() {
    namespace detail = glifistore::storage::detail;
    constexpr auto stride = paged::kRelativeRowPageSlotBytes;
    constexpr auto header = paged::kRelativeRowPageHeaderBytes;
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    constexpr auto max_difference = std::numeric_limits<std::uint16_t>::max();
    const auto verify = [&](std::span<const std::byte> slots, std::uint64_t first_row, std::size_t body_size,
                            std::optional<std::size_t> expected) {
        require(detail::validate_relative_row_slots_scalar(slots, first_row, body_size) == expected &&
                    detail::validate_relative_row_slots(slots, first_row, body_size) == expected,
                "relative coordinate strategies agree with the independent extent or rejection");
    };
    const auto encode = [&](std::span<std::byte> slots) {
        const auto count = slots.size() / stride;
        auto extent = header + slots.size();
        for (std::size_t index = 0; index < count; ++index) {
            const auto difference = index != 0 && index + 1 == count ? max_difference : index * 79;
            const auto length = 1 + index % 17;
            write(slots, index * stride, static_cast<std::uint16_t>(difference));
            write(slots, index * stride + 2, static_cast<std::uint16_t>(extent));
            write(slots, index * stride + 4, static_cast<std::uint16_t>(length));
            extent += length;
        }
        return extent;
    };
    std::array<std::byte, 1 + 26 * stride> storage{};
    for (std::size_t count = 1; count <= 26; ++count) {
        // An odd byte displacement exercises the actual unaligned borrowed stream.
        const auto slots = std::span{storage}.subspan(1, count * stride);
        const auto extent = encode(slots);
        const auto first_row = count == 1 ? maximum : maximum - max_difference;
        verify(slots, first_row, extent, extent);
        verify(slots, first_row, extent + 1, extent); // The caller handles trailing bytes.
        verify(slots, first_row, extent - 1, std::nullopt);
        verify(slots.first(slots.size() - 1), first_row, extent, std::nullopt);
    }
    constexpr std::size_t count = 18; // Scalar initial slot, two complete vectors and one tail slot.
    const auto slots = std::span{storage}.subspan(1, count * stride);
    const auto extent = encode(slots);
    const auto first_row = maximum - max_difference;
    verify(slots, 0, extent, std::nullopt);
    verify({}, first_row, extent, std::nullopt);
    verify(slots, first_row, std::numeric_limits<std::size_t>::max(), std::nullopt);
    for (std::size_t index = 0; index < count; ++index) {
        const auto difference = index + 1 == count ? max_difference : index * 79;
        const auto preceding_difference = index == 0 ? 1 : (index - 1) * 79;
        write(slots, index * stride, static_cast<std::uint16_t>(preceding_difference));
        verify(slots, first_row, extent, std::nullopt);
        write(slots, index * stride, static_cast<std::uint16_t>(difference));
        if (index != 0) {
            verify(slots, maximum - difference + 1, extent, std::nullopt);
        }
        write(slots, index * stride + 2, max_difference);
        verify(slots, first_row, extent, std::nullopt);
        require(encode(slots) == extent, "the independent fixture restores the complete slot extent");
        write(slots, index * stride + 4, std::uint16_t{0});
        verify(slots, first_row, extent, std::nullopt);
        write(slots, index * stride + 4, max_difference);
        verify(slots, first_row, extent, std::nullopt);
        require(encode(slots) == extent, "the independent fixture restores the complete slot extent");
        // Positive bounded lengths can still violate adjacency at each vector/tail boundary.
        write(slots, index * stride + 4, static_cast<std::uint16_t>(2 + index % 17));
        verify(slots, first_row, extent, std::nullopt);
        require(encode(slots) == extent, "the independent fixture restores the complete slot extent");
    }
    const auto single = slots.first(stride);
    const auto single_extent = header + stride + paged::kMaxInlineRowBytes;
    write(single, 0, std::uint16_t{0});
    write(single, 2, static_cast<std::uint16_t>(header + stride));
    write(single, 4, static_cast<std::uint16_t>(paged::kMaxInlineRowBytes));
    verify(single, maximum, single_extent, single_extent);
    write(single, 4, static_cast<std::uint16_t>(paged::kMaxInlineRowBytes + 1));
    verify(single, maximum, single_extent + 1, std::nullopt);

    std::vector<std::byte> many((paged::kMaxRowPageSlots + 1) * stride);
    const auto maximum_slots = std::span{many}.first(paged::kMaxRowPageSlots * stride);
    const auto maximum_extent = encode(maximum_slots);
    verify(maximum_slots, first_row, maximum_extent, maximum_extent);
    verify(many, first_row, paged::kPagePayloadBytes, std::nullopt);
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
    const auto legacy = take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, body));
    const auto old_leaf = take(paged::RowDirectoryView::open(legacy, kLeft, kIdentity, kTable));
    require(old_leaf.size() == entries.size() && old_leaf.entry(0) == entries[0] &&
                old_leaf.entry(1) == entries[1] && old_leaf.entry(2) == entries[2],
            "independently encoded mode-zero leaves remain readable");
    std::array<std::byte, 115> compact{};
    tag(compact, "GVD3");
    write(compact, 4, std::uint16_t{3});
    write(compact, 7, std::uint8_t{1});
    write(compact, 8, kTable);
    write(compact, 16, std::uint64_t{5});
    write(compact, 24, std::uint64_t{2});
    write(compact, 32, std::uint8_t{1});
    write(compact, 33, kRows.id * 1024 + 1);
    write(compact, 41, kRows.birth);
    write(compact, 49, std::uint64_t{9});
    write(compact, 57, std::uint64_t{3});
    write(compact, 82, std::uint64_t{20});
    write(compact, 90, std::uint64_t{6});
    write(compact, 98, std::uint8_t{2});
    write(compact, 99, std::uint64_t{317});
    const auto page = take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, entries));
    require(page == take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, compact)),
            "each compact location variant has independent canonical bytes");
    {
        constexpr auto top = std::numeric_limits<std::uint64_t>::max();
        auto run = compact;
        for (std::size_t lane = 0; lane < 3; ++lane) {
            const auto offset = 16 + 33 * lane;
            write(run, offset, top - 2 + lane);
            write(run, offset + 8, std::uint64_t{2});
            write(run, offset + 16, std::uint8_t{1});
            write(run, offset + 17, kRows.id * 1024 + paged::kMaxRowPageSlots - 2 + lane);
            write(run, offset + 25, kRows.birth);
        }
        const auto open = [&] {
            const auto image =
                take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, run));
            return paged::RowDirectoryView::open(image, kLeft, kIdentity, kTable)
                .transform([](const auto& admitted) { return admitted.live_rows(); });
        };
        require(take(open()) == 3, "the last physical slot and maximum row identity are inclusive");
        write(run, 16 + 2 * 33 + 17, kRows.id * 1024 + paged::kMaxRowPageSlots + 1);
        rejects(open(), ErrorCode::corruption, "a packed successor cannot exceed the physical slot bound");
        for (std::size_t lane = 0; lane < 3; ++lane) {
            write(run, 16 + 33 * lane, lane == 2 ? std::uint64_t{0} : top - 1 + lane);
            write(run, 16 + 33 * lane + 17, kRows.id * 1024 + 1 + lane);
        }
        rejects(open(), ErrorCode::corruption, "adjacent addresses cannot justify wrapping row identities");
    }
    const auto leaf = take(paged::RowDirectoryView::open(page, kLeft, kIdentity, kTable));
    require(leaf.size() == 3 && leaf.height() == 0 && leaf.minimum() == 5 && leaf.maximum_fence() == 20 &&
                leaf.entry(0) == entries[0] && leaf.find(9) == entries[1] && leaf.find(20) == entries[2] &&
                !leaf.find(19) && !leaf.route(5) && !leaf.entry(3),
            "numeric directory lookups preserve record, tombstone and segment bindings");
    for (std::size_t slot = 0; slot < entries.size(); ++slot) {
        require(leaf.entry(slot) == old_leaf.entry(slot),
                "compact and legacy traversal preserve all checked locator variants");
    }
    require(!leaf.entry(std::numeric_limits<std::size_t>::max()),
            "out-of-range access declines before forming a compact byte offset");
    const auto reject_compact = [&](const auto& malformed, std::string_view message) {
        const auto sealed =
            take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, malformed));
        rejects(paged::RowDirectoryView::open(sealed, kLeft, kIdentity, kTable), ErrorCode::corruption,
                message);
    };
    auto malformed = compact;
    write(malformed, 33, kRows.id * 1024);
    reject_compact(malformed, "compact record slot zero rejects before any location borrow");
    write(malformed, 33, (paged::kMaxPageId + 1) * 1024 + 1);
    reject_compact(malformed, "compact page address cannot escape the wire geometry");
    malformed = compact;
    write(malformed, 66, std::uint64_t{1});
    reject_compact(malformed, "compact tombstones require zero fields");
    malformed = compact;
    write(malformed, 99, std::uint64_t{0});
    reject_compact(malformed, "compact segment identity zero rejects");
    malformed = compact;
    write(malformed, 7, std::uint8_t{2});
    reject_compact(malformed, "unknown leaf mode rejects");
    reject_compact(std::span{compact}.first(compact.size() - 1), "truncated compact slot extent rejects");
    constexpr auto max_slot =
        (paged::kPagePayloadBytes - paged::kRowPageHeaderBytes) / (paged::kRowPageSlotBytes + 1);
    constexpr auto max_word = std::numeric_limits<std::uint64_t>::max();
    constexpr paged::PageRef highest_birth{kLeft.id, max_word};
    const std::array extreme{
        paged::RowDirectoryEntry{
            5, max_word,
            paged::RowRecordLocation{{paged::kMaxPageId, max_word}, static_cast<std::uint16_t>(max_slot)}},
        paged::RowDirectoryEntry{max_word, max_word, paged::SegmentRowLocation{max_word, max_word}}};
    const auto extreme_page =
        take(paged::encode_row_directory_leaf(highest_birth, kIdentity, kTable, extreme));
    const auto extreme_leaf =
        take(paged::RowDirectoryView::open(extreme_page, highest_birth, kIdentity, kTable));
    require(extreme_leaf.entry(0) == extreme[0] && extreme_leaf.find(max_word) == extreme[1],
            "packed record address and slot and full-domain segment coordinates round trip");

    constexpr paged::Anchor base{6, 100, kIdentity, {100, 6}};
    constexpr paged::RowDirectoryEntry added{21, 7, paged::RowRecordLocation{{101, 7}, 1}};
    constexpr std::array destinations{paged::PageRef{102, 7}};
    const auto existing_row = take(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, kRecords));
    const auto read_legacy = [&](paged::PageRef ref, paged::PageKind kind,
                                 std::span<std::byte> output) -> Result<void> {
        if (ref == kRows && kind == paged::PageKind::row) {
            std::ranges::copy(existing_row, output.begin());
            return {};
        }
        if (ref != kLeft || kind != paged::PageKind::row_directory) {
            return std::unexpected(Error{ErrorCode::io, "unexpected legacy append read"});
        }
        std::ranges::copy(legacy, output.begin());
        return {};
    };
    const auto appended =
        take(paged::plan_row_directory_append(base, kLeft, kTable, added, destinations, read_legacy));
    require(appended.images.size() == 1 && appended.directory_root == destinations.front(),
            "copying an earlier leaf needs just the admitted compact successor");
    const auto changed_leaf = take(
        paged::RowDirectoryView::open(appended.images.front(), appended.directory_root, kIdentity, kTable));
    require(changed_leaf.size() == 4 && changed_leaf.entry(0) == entries[0] &&
                changed_leaf.entry(1) == entries[1] && changed_leaf.entry(2) == entries[2] &&
                changed_leaf.entry(3) == added && old_leaf.size() == 3,
            "append preserves all earlier logical entries while migrating only the copied leaf");
    constexpr std::array update_destinations{paged::PageRef{101, 7}, paged::PageRef{102, 7}};
    const auto update = take(paged::plan_row_update(base, kLeft, kTable, kSchema, 5, 2, kValueB,
                                                    update_destinations, read_legacy));
    require(update.images.size() == 2 && update.directory_root == update_destinations.back(),
            "one legacy row update stages the ordinary record and compact leaf");
    const auto updated =
        take(paged::RowDirectoryView::open(update.images.back(), update.directory_root, kIdentity, kTable));
    require(updated.find(5) == update.replacement && updated.entry(1) == entries[1] &&
                updated.entry(2) == entries[2] && old_leaf.find(5) == entries[0],
            "point replacement keeps other legacy locations and retained root unchanged");
    write(body, 64 + 24, std::uint64_t{12});
    auto invalid = take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, body));
    rejects(paged::RowDirectoryView::open(invalid, kLeft, kIdentity, kTable), ErrorCode::corruption,
            "noncanonical tombstone location bytes reject after sealing");
    write(body, 64 + 24, std::uint64_t{0});
    write(body, 56, std::uint16_t{0});
    invalid = take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, body));
    rejects(paged::RowDirectoryView::open(invalid, kLeft, kIdentity, kTable), ErrorCode::corruption,
            "zero record slot rejects before any checked leaf lookup");
    write(body, 56, std::uint16_t{1});
    write(body, 136, std::uint64_t{0});
    invalid = take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, body));
    rejects(paged::RowDirectoryView::open(invalid, kLeft, kIdentity, kTable), ErrorCode::corruption,
            "zero segment identity in an otherwise valid tail rejects before any leaf lookup");
    write(body, 136, std::uint64_t{317});
    write(body, 129, std::uint8_t{1});
    invalid = take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, body));
    rejects(paged::RowDirectoryView::open(invalid, kLeft, kIdentity, kTable), ErrorCode::corruption,
            "reserved location byte in a later slot rejects before any leaf lookup");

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
    write(branch, 56, kRight.birth);
    write(branch, 7, std::uint8_t{1});
    invalid = take(paged::encode_page(paged::PageKind::row_directory, kRoot, kIdentity, branch));
    rejects(paged::RowDirectoryView::open(invalid, kRoot, kIdentity, kTable), ErrorCode::corruption,
            "compact leaf mode cannot change a branch's interpretation");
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

/// Plans one tombstone while retaining every other row, fence and sibling.
void directory_erase() {
    constexpr paged::Anchor base{7, 83, kIdentity, {82, 7}};
    constexpr std::array<paged::PageRef, 3> destinations{{{84, 8}, {85, 8}, {86, 8}}};
    constexpr std::array right_entries{paged::RowDirectoryEntry{50, 6, paged::RowTombstone{}}};
    auto root = take(paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 1, kChildren));
    auto left = take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, kLeftEntries));
    const auto right = take(paged::encode_row_directory_leaf(kRight, kIdentity, kTable, right_entries));
    const auto row = take(paged::encode_row_page(kRows, kIdentity, kTable, kSchema, kRecords));
    unsigned reads = 0;
    const paged::RowUpdatePageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> output) -> Result<void> {
        ++reads;
        if (kind == paged::PageKind::row && ref == kRows) {
            std::ranges::copy(row, output.begin());
            return {};
        }
        if (kind == paged::PageKind::row_directory && (ref == kRoot || ref == kLeft || ref == kRight)) {
            const auto& image = ref == kRoot ? root : ref == kLeft ? left : right;
            std::ranges::copy(image, output.begin());
            return {};
        }
        return std::unexpected(Error{ErrorCode::io, "unexpected erase read"});
    };

    const auto erase = [&](std::uint64_t id, std::uint64_t revision,
                           std::span<const paged::PageRef> reserved) {
        reads = 0;
        return paged::plan_row_erase(base, kRoot, kTable, kSchema, id, revision, reserved, reader);
    };
    const auto plan = take(erase(9, 4, destinations));
    const paged::RowDirectoryEntry tombstone{9, 8, paged::RowTombstone{}};
    require(reads == 3 && plan.previous == kLeftEntries[1] && plan.replacement == tombstone &&
                plan.directory_root == destinations.front() && plan.images.size() == 2 &&
                plan.displaced_directory == std::vector<paged::PageRef>{kRoot, kLeft},
            "an erasure checks the path and old slot and uses only its two directory destinations");
    const auto branch =
        take(paged::RowDirectoryView::open(plan.images[0], destinations[0], kIdentity, kTable));
    const auto leaf = take(paged::RowDirectoryView::open(plan.images[1], destinations[1], kIdentity, kTable));
    require(branch.child(0) == paged::RowDirectoryChild{kChildren[0].minimum, destinations[1]} &&
                branch.child(1) == kChildren[1] && leaf.entry(0) == kLeftEntries[0] &&
                leaf.find(9) == tombstone && leaf.size() == 2,
            "the successor retains the unchanged edge and row and erases just the selected location");
    require(take(paged::lookup_row_directory(kRoot, kIdentity, kTable, 9, reader)) == kLeftEntries[1],
            "the old snapshot still resolves the original row");

    reads = 0;
    const auto single = take(
        paged::plan_row_erase(base, kLeft, kTable, kSchema, 5, 2, std::span(destinations).first(1), reader));
    require(reads == 2 && single.directory_root == destinations[0] && single.images.size() == 1,
            "a single-leaf erasure reads the directory and row and prepares one image");
    const auto erased_minimum =
        take(paged::RowDirectoryView::open(single.images.front(), destinations[0], kIdentity, kTable));
    require(erased_minimum.minimum() == 5 &&
                erased_minimum.find(5) == paged::RowDirectoryEntry{5, 8, paged::RowTombstone{}} &&
                erased_minimum.find(9) == kLeftEntries[1],
            "a single-leaf erasure keeps the deleted minimum as a fence-bearing tombstone");

    rejects(erase(9, 4, std::span(destinations).first(1)), ErrorCode::limit,
            "a short reservation cannot cover the checked directory height");
    require(reads == 1, "insufficient destinations reject at the directory root");
    auto invalid_tail = destinations;
    invalid_tail.back() = invalid_tail[1];
    rejects(erase(9, 4, invalid_tail), ErrorCode::invalid_argument,
            "even unused destinations in the reservation must be distinct");
    require(reads == 0, "an invalid reservation rejects before reading");
    rejects(erase(9, 2, destinations), ErrorCode::conflict, "a stale revision cannot erase a newer row");
    require(reads == 2, "stale revisions never read the record page");
    rejects(erase(50, 6, destinations), ErrorCode::conflict, "a tombstone cannot be erased again");
    require(reads == 2, "tombstones never read a record page");

    auto mismatched = kLeftEntries;
    mismatched[1].location = paged::RowRecordLocation{kRows, 1};
    left = take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, mismatched));
    rejects(erase(9, 4, destinations), ErrorCode::corruption,
            "a different old row slot cannot authorize deletion");
    require(reads == 3, "the mismatched slot is rejected by the old record witness");
    left = take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, kLeftEntries));

    auto aliased = kChildren;
    aliased[1].page = {kLeft.id, kLeft.birth - 1};
    root = take(paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 1, aliased));
    rejects(erase(9, 4, destinations), ErrorCode::corruption,
            "a retained sibling cannot alias the routed path with another birth");
    require(reads == 3, "sibling alias rejection adds no page read");
}

/// Verify an empty append performs no reads and non-full appends copy only the right edge.
void directory_append() {
    constexpr paged::Anchor base{7, 83, kIdentity, {82, 7}};
    constexpr paged::RowDirectoryEntry added{71, 8, paged::RowRecordLocation{{84, 8}, 1}};
    constexpr std::array<paged::PageRef, 3> destinations{{{85, 8}, {86, 8}, {87, 8}}};
    const auto empty = take(paged::plan_row_directory_append(base, {}, kTable, added, destinations, {}));
    require(empty.directory_root == destinations[0] && empty.images.size() == 1 &&
                empty.displaced_directory.empty() &&
                take(paged::RowDirectoryView::open(empty.images[0], destinations[0], kIdentity, kTable))
                        .find(71) == added,
            "an empty append uses one prefix address and no reader");

    constexpr std::array old_right{paged::RowDirectoryEntry{50, 6, paged::RowTombstone{}}};
    auto right = take(paged::encode_row_directory_leaf(kRight, kIdentity, kTable, old_right));
    const auto branch = take(paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 1, kChildren));
    std::size_t reads = 0;
    const paged::RowUpdatePageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> output) -> Result<void> {
        ++reads;
        if (kind == paged::PageKind::row_directory && (ref == kRoot || ref == kRight)) {
            std::ranges::copy(ref == kRoot ? branch : right, output.begin());
            return {};
        }
        return std::unexpected(Error{ErrorCode::io, "unexpected directory append read"});
    };
    auto other = destinations;
    other[0] = {84, 8};
    rejects(paged::plan_row_directory_append(base, kRoot, kTable, added, other, reader),
            ErrorCode::invalid_argument, "destination cannot alias the supplied row page");
    require(reads == 0, "bad destinations reject before touching the directory");
    const auto plan =
        take(paged::plan_row_directory_append(base, kRoot, kTable, added, destinations, reader));
    require(reads == 2 && plan.images.size() == 2 && plan.directory_root == destinations[1] &&
                plan.displaced_directory == std::vector<paged::PageRef>{kRoot, kRight},
            "non-full append reads each page once and reports just its displaced path");
    const auto leaf = take(paged::RowDirectoryView::open(plan.images[0], destinations[0], kIdentity, kTable));
    const auto parent =
        take(paged::RowDirectoryView::open(plan.images[1], destinations[1], kIdentity, kTable));
    require(leaf.find(50) == old_right.front() && leaf.find(71) == added && parent.child(0) == kChildren[0] &&
                parent.child(1) == paged::RowDirectoryChild{50, destinations[0]},
            "copied path preserves the old tombstone and the untouched child");
    auto backdated = added;
    backdated.row_id = 50;
    rejects(paged::plan_row_directory_append(base, kRoot, kTable, backdated, destinations, reader),
            ErrorCode::conflict, "a tombstoned terminal RowId cannot be appended again");
    rejects(paged::plan_row_directory_append(base, kRoot, kTable, added, std::span(destinations).first(1),
                                             reader),
            ErrorCode::limit, "a partial destination prefix cannot describe a complete path");
    right = take(paged::encode_row_directory_leaf(
        kRight, kIdentity, kTable, std::array{paged::RowDirectoryEntry{51, 6, paged::RowTombstone{}}}));
    rejects(paged::plan_row_directory_append(base, kRoot, kTable, added, destinations, reader),
            ErrorCode::corruption, "an admitted leaf with a wrong inherited minimum rejects");
    rejects(paged::plan_row_directory_append(base, kLeft, kTable, added, destinations, reader), ErrorCode::io,
            "reader failure keeps its checked code");
}

/// Check retained sibling references against the whole rightmost path.
void directory_append_path_alias() {
    constexpr paged::Anchor base{7, 83, kIdentity, {82, 7}};
    constexpr paged::PageRef sibling{80, 7};
    constexpr std::array branch_children{paged::RowDirectoryChild{30, {74, 6}},
                                         paged::RowDirectoryChild{50, kLeft}};
    constexpr std::array<paged::PageRef, 3> destinations{{{85, 8}, {86, 8}, {87, 8}}};
    const auto make_root = [](paged::PageRef first_child) {
        const std::array children{paged::RowDirectoryChild{5, first_child},
                                  paged::RowDirectoryChild{30, kRight}};
        return take(paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 2, children));
    };
    auto root = make_root(sibling);
    const auto branch =
        take(paged::encode_row_directory_branch(kRight, kIdentity, kTable, 1, branch_children));
    std::array<paged::RowDirectoryEntry, paged::kMaxRowDirectoryLeafEntries> entries;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        entries[index] = {50 + index, 6, paged::RowTombstone{}};
    }
    paged::PageImage leaf;
    std::size_t reads = 0;
    bool fail_leaf = false;
    const paged::RowUpdatePageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> output) -> Result<void> {
        ++reads;
        if (kind == paged::PageKind::row_directory) {
            if (ref == kRoot || ref == kRight) {
                std::ranges::copy(ref == kRoot ? root : branch, output.begin());
                return {};
            }
            if (ref == kLeft && !fail_leaf) {
                std::ranges::copy(leaf, output.begin());
                return {};
            }
        }
        return std::unexpected(Error{ErrorCode::io, "unexpected append path read"});
    };
    const paged::RowDirectoryEntry added{50 + entries.size(), 8, paged::RowRecordLocation{{84, 8}, 1}};
    for (const auto count : {std::size_t{1}, entries.size()}) {
        leaf =
            take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, std::span(entries).first(count)));
        root = make_root(sibling);
        reads = 0;
        const auto plan =
            take(paged::plan_row_directory_append(base, kRoot, kTable, added, destinations, reader));
        const bool shared_leaf = count == entries.size();
        require(reads == 3 && plan.images.size() == 3 &&
                    plan.displaced_directory.size() == (shared_leaf ? 2 : 3) &&
                    plan.displaced_directory.back() == (shared_leaf ? kRight : kLeft),
                "an unrelated sibling keeps a valid three-node append");

        for (const auto alias : {kLeft, paged::PageRef{kLeft.id, kLeft.birth - 1}}) {
            root = make_root(alias);
            reads = 0;
            rejects(paged::plan_row_directory_append(base, kRoot, kTable, added, destinations, reader),
                    ErrorCode::corruption, "a retained sibling cannot point into the completed append path");
            require(reads == 3, "detecting a retained sibling alias adds no page read");
        }
    }

    auto backdated = added;
    backdated.row_id = entries.front().row_id;
    rejects(paged::plan_row_directory_append(base, kRoot, kTable, backdated, std::span(destinations).first(1),
                                             reader),
            ErrorCode::corruption, "a retained alias precedes RowId and destination rejection");
    fail_leaf = true;
    rejects(paged::plan_row_directory_append(base, kRoot, kTable, added, destinations, reader), ErrorCode::io,
            "a routed read failure precedes completed path validation");
}

/// Grow the root by splitting a full branch while sharing the unchanged full leaf.
void directory_append_split() {
    constexpr paged::Anchor base{7, 902, kIdentity, {902, 7}};
    constexpr paged::PageRef directory{900, 7};
    constexpr paged::PageRef old_leaf{901, 7};
    constexpr paged::PageRef record{850, 7};
    constexpr std::array<paged::PageRef, 5> destinations{{{904, 8}, {905, 8}, {906, 8}, {907, 8}, {908, 8}}};
    std::vector<paged::RowDirectoryChild> children(paged::kMaxRowDirectoryBranchEntries);
    for (std::size_t index = 0; index < children.size(); ++index) {
        children[index] = {static_cast<std::uint64_t>(10 + index),
                           {static_cast<std::uint64_t>(index + 1), 7}};
    }
    children.back().page = old_leaf;
    std::vector<paged::RowDirectoryEntry> entries(paged::kMaxRowDirectoryLeafEntries);
    for (std::size_t index = 0; index < entries.size(); ++index) {
        entries[index] = {children.back().minimum + index, 7, paged::RowRecordLocation{record, 1}};
    }
    const auto branch = take(paged::encode_row_directory_branch(directory, kIdentity, kTable, 1, children));
    const auto leaf = take(paged::encode_row_directory_leaf(old_leaf, kIdentity, kTable, entries));
    const paged::RowDirectoryEntry added{entries.back().row_id + 1, 8, paged::RowRecordLocation{{903, 8}, 1}};
    std::size_t reads = 0;
    const paged::RowUpdatePageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> output) -> Result<void> {
        ++reads;
        if (kind == paged::PageKind::row_directory && (ref == directory || ref == old_leaf)) {
            std::ranges::copy(ref == directory ? branch : leaf, output.begin());
            return {};
        }
        return std::unexpected(Error{ErrorCode::io, "append split read outside the right edge"});
    };
    const auto plan =
        take(paged::plan_row_directory_append(base, directory, kTable, added, destinations, reader));
    require(reads == 2 && plan.images.size() == 4 && plan.directory_root == destinations[3] &&
                plan.displaced_directory == std::vector<paged::PageRef>{directory},
            "unchanged full leaf stays shared when the parent overflows and root grows");
    const auto singleton =
        take(paged::RowDirectoryView::open(plan.images[0], destinations[0], kIdentity, kTable));
    const auto left = take(paged::RowDirectoryView::open(plan.images[1], destinations[1], kIdentity, kTable));
    const auto right =
        take(paged::RowDirectoryView::open(plan.images[2], destinations[2], kIdentity, kTable));
    const auto grown =
        take(paged::RowDirectoryView::open(plan.images[3], destinations[3], kIdentity, kTable));
    require(singleton.find(added.row_id) == added && left.size() == children.size() - 1 &&
                left.child(left.size() - 1) == children[children.size() - 2] && right.size() == 2 &&
                right.child(0) == children.back() &&
                right.child(1) == paged::RowDirectoryChild{added.row_id, destinations[0]} &&
                grown.height() == 2 && grown.child(0) == paged::RowDirectoryChild{10, destinations[1]} &&
                grown.child(1) == paged::RowDirectoryChild{children.back().minimum, destinations[2]},
            "split outputs preserve the exact sibling fences and add a single newly visible RowId");
}

/// Check the maximum branch depth with one generated page per visited spine address.
void directory_append_height_limit() {
    constexpr paged::Anchor base{7, 40001, kIdentity, {40001, 7}};
    constexpr paged::PageRef directory{39000, 7};
    constexpr auto height = static_cast<std::size_t>(paged::kMaxRowDirectoryHeight);
    constexpr auto fanout = paged::kMaxRowDirectoryBranchEntries;
    constexpr auto leaf_count = paged::kMaxRowDirectoryLeafEntries;
    std::array<paged::PageRef, paged::kMaxRowDirectoryAppendImages> destinations;
    for (std::size_t index = 0; index < destinations.size(); ++index) {
        destinations[index] = {base.high_water + index + 2, 8};
    }
    bool full_root = true;
    std::size_t reads = 0;
    const paged::RowUpdatePageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> output) -> Result<void> {
        const auto depth = reads++;
        require(depth <= height && kind == paged::PageKind::row_directory &&
                    ref == paged::PageRef{directory.id + depth, 7},
                "the bounded planner reads only the rightmost spine in order");
        const auto minimum = 1 + depth * (fanout - 1) - static_cast<std::size_t>(depth > 0 && !full_root);
        if (depth == height) {
            std::array<paged::RowDirectoryEntry, leaf_count> entries;
            for (std::size_t index = 0; index < entries.size(); ++index) {
                entries[index] = {minimum + index, 7, paged::RowTombstone{}};
            }
            std::ranges::copy(take(paged::encode_row_directory_leaf(ref, kIdentity, kTable, entries)),
                              output.begin());
        } else {
            std::array<paged::RowDirectoryChild, fanout> children;
            const auto used = fanout - static_cast<std::size_t>(depth == 0 && !full_root);
            for (std::size_t index = 0; index < used; ++index) {
                children[index] = {minimum + index, {1 + depth * fanout + index, 7}};
            }
            children[used - 1].page = {ref.id + 1, 7};
            const auto branch = take(paged::encode_row_directory_branch(
                ref, kIdentity, kTable, static_cast<std::uint8_t>(height - depth),
                std::span(children).first(used)));
            std::ranges::copy(branch, output.begin());
        }
        return {};
    };
    constexpr paged::RowDirectoryEntry added{1 + height * (fanout - 1) + leaf_count, 8,
                                             paged::RowRecordLocation{{base.high_water + 1, 8}, 1}};
    rejects(paged::plan_row_directory_append(base, directory, kTable, added, destinations, reader),
            ErrorCode::limit, "a split above the maximum height is rejected");
    require(reads == height + 1, "maximum-height rejection visits just the checked spine");
    full_root = false;
    reads = 0;
    const auto plan =
        take(paged::plan_row_directory_append(base, directory, kTable, added, destinations, reader));
    require(reads == height + 1 && plan.images.size() == destinations.size() &&
                plan.directory_root == destinations.back() && plan.displaced_directory.size() == height,
            "the maximum successful append uses exactly the bounded image count");
}

/// Verify mode-two bytes, gaps, checked edge counts and exact path-copy deltas.
void counted_directory_rank() {
    constexpr std::array left_entries{kLeftEntries[0], paged::RowDirectoryEntry{9, 3, paged::RowTombstone{}}};
    constexpr std::array right_entries{paged::RowDirectoryEntry{50, 4, paged::RowTombstone{}},
                                       paged::RowDirectoryEntry{71, 4, paged::RowRecordLocation{kRows, 2}}};
    constexpr std::array children{paged::RowDirectoryChild{5, kLeft, 1},
                                  paged::RowDirectoryChild{50, kRight, 1}};
    const auto left = take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, left_entries));
    const auto right = take(paged::encode_row_directory_leaf(kRight, kIdentity, kTable, right_entries));
    auto root = take(paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 1, children, true));
    std::array<std::byte, 80> body{};
    tag(body, "GVD3");
    write(body, 4, std::uint16_t{2});
    write(body, 6, std::uint8_t{1});
    write(body, 7, std::uint8_t{2});
    write(body, 8, kTable);
    write(body, 16, std::uint64_t{5});
    write(body, 24, kLeft.id);
    write(body, 32, kLeft.birth);
    write(body, 40, std::uint64_t{1});
    write(body, 48, std::uint64_t{50});
    write(body, 56, kRight.id);
    write(body, 64, kRight.birth);
    write(body, 72, std::uint64_t{2});
    require(root == take(paged::encode_page(paged::PageKind::row_directory, kRoot, kIdentity, body)),
            "mode-two branch carries independent little-endian inclusive counts");
    const auto view = take(paged::RowDirectoryView::open(root, kRoot, kIdentity, kTable));
    require(view.counted_branch() && view.live_rows() == 2 && view.child(0) == children[0] &&
                view.child(1) == children[1] && view.prefix_live_rows(0) == 0 &&
                view.prefix_live_rows(1) == 1 && view.prefix_live_rows(2) == 2 && !view.prefix_live_rows(3),
            "count claims include zero before the first child and the exact total after the final child");
    std::size_t visits = 0;
    const auto reader = [&](paged::PageRef ref, paged::PageKind kind,
                            std::span<std::byte> bytes) -> Result<void> {
        ++visits;
        if (kind == paged::PageKind::row_directory && (ref == kRoot || ref == kLeft || ref == kRight)) {
            std::ranges::copy(ref == kRoot ? root : ref == kLeft ? left : right, bytes.begin());
            return {};
        }
        return std::unexpected(Error{ErrorCode::io, "unexpected counted-directory page read"});
    };
    paged::RowDirectoryRankLookup rank{2, 71};
    require(take(paged::lookup_row_directory(kRoot, kIdentity, kTable, 71, reader, &rank)) ==
                    right_entries[1] &&
                rank.rank == 1 && visits == 2,
            "rank excludes all tombstones and visits exactly the selected path");
    require(take(paged::lookup_row_directory(kRoot, kIdentity, kTable, 5, reader, &rank)) ==
                    left_entries[0] &&
                rank.rank == 0,
            "the first live identity has rank zero");
    const auto reached = visits;
    require(!take(paged::lookup_row_directory({}, kIdentity, kTable, 5, reader, &rank)) && !rank.rank &&
                visits == reached,
            "a reused rank always clears on the ordinary empty-root miss before reading");
    rank.rank = 1;
    rejects(paged::lookup_row_directory(kRoot, kIdentity, 0, 5, reader, &rank), ErrorCode::invalid_argument,
            "invalid arguments preserve the original error");
    require(!rank.rank && visits == reached, "rejected arguments clear the provisional rank before reading");
    paged::RowDirectoryRankLookup empty_rank{0, 0, 0};
    require(!take(paged::lookup_row_directory({}, kIdentity, kTable, 5, reader, &empty_rank)) &&
                !empty_rank.rank && visits == reached,
            "a null directory retains its ordinary miss despite the absent rank domain");
    require(take(paged::lookup_row_directory(kRoot, kIdentity, kTable, 9, reader, &rank)) ==
                    left_entries[1] &&
                !rank.rank,
            "a tombstone has no live rank");
    require(!take(paged::lookup_row_directory(kRoot, kIdentity, kTable, 6, reader, &rank)) && !rank.rank,
            "a gap has no live rank");

    auto malformed = body;
    write(malformed, 40, std::uint64_t{3});
    const auto decreasing =
        take(paged::encode_page(paged::PageKind::row_directory, kRoot, kIdentity, malformed));
    rejects(paged::RowDirectoryView::open(decreasing, kRoot, kIdentity, kTable), ErrorCode::corruption,
            "nonmonotone inclusive counts reject");
    malformed = body;
    write(malformed, 40, std::uint64_t{2});
    root = take(paged::encode_page(paged::PageKind::row_directory, kRoot, kIdentity, malformed));
    require(take(paged::RowDirectoryView::open(root, kRoot, kIdentity, kTable)).live_rows() == 2,
            "a balanced false count is structurally admissible without the descendant proof");
    rejects(paged::lookup_row_directory(kRoot, kIdentity, kTable, 71, reader, &rank), ErrorCode::corruption,
            "the reached child must attest the claimed count as well as the root total");
    root = take(paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 1, children, true));
    constexpr paged::Anchor base{7, 100, kIdentity, {100, 7}};
    constexpr std::array destinations{paged::PageRef{102, 8}, paged::PageRef{103, 8}};
    constexpr paged::RowDirectoryEntry added{72, 8, paged::RowRecordLocation{{101, 8}, 1}};
    auto append = take(paged::plan_row_directory_append(base, kRoot, kTable, added, destinations, reader));
    const auto successor =
        take(paged::RowDirectoryView::open(append.images.back(), destinations.back(), kIdentity, kTable));
    require(successor.counted_branch() && successor.live_rows() == 3 && successor.child(0) == children[0] &&
                successor.child(1)->live_rows == 2,
            "append retains the clean sibling count, then advances the reached child's exact live total");
}

} // namespace

/// Runs row-directory routing, version checks and slot decoding cases.
int main() {
    try {
        row_pages();
        relative_row_pages();
        relative_row_slot_kernel();
        directory_pages();
        lookup_and_resolution();
        directory_erase();
        directory_append();
        directory_append_path_alias();
        directory_append_split();
        directory_append_height_limit();
        counted_directory_rank();
        std::cout << "paged row page and directory checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
