// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/record/row_record_page.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/snapshot_checksum.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <functional>
#include <limits>
#include <utility>

namespace glifistore::storage::detail {
namespace {

constexpr std::array kTag{std::byte{'G'}, std::byte{'S'}, std::byte{'R'}, std::byte{'1'}};
constexpr std::size_t kSlotCountOffset = 4;
constexpr std::size_t kPayloadStartOffset = 6;
constexpr std::size_t kHeaderBytes = 8;
constexpr std::size_t kSlotBytes = 4;
constexpr std::size_t kMaximumPageBytes = 32768;

static_assert(kMaximumPageBytes <= std::numeric_limits<std::uint16_t>::max());

struct RecordExtent {
    std::size_t offset;
    std::size_t length;
};

struct PageLayout {
    std::size_t slot_count;
    std::size_t payload_start;

    /// Measure the gap between the fixed slot directory and packed payload.
    [[nodiscard]] std::size_t free_bytes() const noexcept {
        return payload_start - (kHeaderBytes + slot_count * kSlotBytes);
    }
};

/// Require room for both a nonempty record and a fresh slot.
[[nodiscard]] bool record_fits(std::size_t free_bytes, std::size_t record_bytes) noexcept {
    return record_bytes != 0 && free_bytes >= kSlotBytes && record_bytes <= free_bytes - kSlotBytes;
}

/// Admit power-of-two page sizes within the record format's fixed bounds.
bool valid_geometry(std::size_t size) noexcept {
    return size >= 4096 && size <= kMaximumPageBytes && std::has_single_bit(size);
}

/// Decode a checked two-byte slot field in little-endian order.
std::size_t read_field(std::span<const std::byte> page, std::size_t offset) noexcept {
    return core::read_le<std::uint16_t>(page.subspan(offset).first<2>());
}

/// Encode the bounded slot coordinate in its two-byte wire field.
void write_field(std::span<std::byte> page, std::size_t offset, std::size_t value) noexcept {
    core::write_le<std::uint16_t>(page.subspan(offset).first<2>(), static_cast<std::uint16_t>(value));
}

/// Translate a one-based stable record ID to its directory slot.
constexpr std::size_t slot_offset(std::size_t slot) noexcept {
    return kHeaderBytes + (slot - 1) * kSlotBytes;
}

/// Read the record offset and length without moving its payload.
RecordExtent read_slot(std::span<const std::byte> page, std::size_t slot) noexcept {
    const auto entry = slot_offset(slot);
    return {read_field(page, entry), read_field(page, entry + 2)};
}

/// Write both coordinates of the admitted stable slot.
void write_slot(std::span<std::byte> page, std::size_t slot, RecordExtent record) noexcept {
    const auto entry = slot_offset(slot);
    write_field(page, entry, record.offset);
    write_field(page, entry + 2, record.length);
}

/// Validate reverse-packed live records, deletion markers and canonical free padding.
[[nodiscard]] Result<PageLayout> inspect_page(std::span<const std::byte> page) {
    if (!valid_geometry(page.size())) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid row-record page extent"});
    }
    if (!std::ranges::equal(page.first(kTag.size()), kTag)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid row-record page tag"});
    }
    const PageLayout layout{read_field(page, kSlotCountOffset), read_field(page, kPayloadStartOffset)};
    // Issuing even the last slot required room for a nonempty record as well.
    const auto maximum_slots = (page.size() - kHeaderBytes - 1) / kSlotBytes;
    if (layout.slot_count > maximum_slots || layout.payload_start > page.size() ||
        slot_offset(layout.slot_count + 1) > layout.payload_start) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid row-record page bounds"});
    }

    const auto directory_end = slot_offset(layout.slot_count + 1);
    auto cursor = layout.payload_start;
    for (auto slot = layout.slot_count; slot != 0; --slot) {
        const auto record = read_slot(page, slot);
        if (record.offset == 0 && record.length == 0) {
            continue;
        }
        if (record.offset != cursor || record.length == 0 || record.length > page.size() - cursor) {
            return std::unexpected(
                Error{ErrorCode::corruption, "invalid row-record slot", slot_offset(slot)});
        }
        cursor += record.length;
    }
    if (cursor != page.size() || !padding_is_zero(page.subspan(directory_end, layout.free_bytes()))) {
        return std::unexpected(Error{ErrorCode::corruption, "noncanonical row-record packing"});
    }
    return layout;
}

/// Resolve an admitted slot without treating zero or an out-of-range ID as live.
RecordExtent find_slot(std::span<const std::byte> page, std::size_t count, RecordSlotId slot) noexcept {
    return slot == 0 || slot > count ? RecordExtent{} : read_slot(page, slot);
}

/// Reject an empty record or a source span that aliases the mutated page.
bool valid_record(std::span<const std::byte> page, std::span<const std::byte> record) noexcept {
    const auto before = std::less<const std::byte*>{};
    return !record.empty() && (!before(record.data(), page.data() + page.size()) ||
                               !before(page.data(), record.data() + record.size()));
}

/// Apply a checked append through either the inspected image or a private builder.
[[nodiscard]] Result<RecordSlotId> append_record(std::span<std::byte> page, PageLayout& layout,
                                                 std::span<const std::byte> record) {
    if (!valid_record(page, record)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "empty or aliased row record"});
    }
    if (!record_fits(layout.free_bytes(), record.size())) {
        return std::unexpected(Error{ErrorCode::limit, "row-record page is full"});
    }
    ++layout.slot_count;
    layout.payload_start -= record.size();
    std::ranges::copy(record, page.subspan(layout.payload_start).begin());
    write_slot(page, layout.slot_count, {layout.payload_start, record.size()});
    write_field(page, kSlotCountOffset, layout.slot_count);
    write_field(page, kPayloadStartOffset, layout.payload_start);
    return static_cast<RecordSlotId>(layout.slot_count);
}

// All source extents, destination extents and net growth are admitted before mutation.
void apply_record(std::span<std::byte> page, PageLayout layout, RecordSlotId slot, RecordExtent previous,
                  std::span<const std::byte> record) noexcept {
    const auto new_start = layout.payload_start + previous.length - record.size();
    if (new_start != layout.payload_start) {
        const auto prefix_bytes = previous.offset - layout.payload_start;
        if (prefix_bytes != 0) {
            std::memmove(page.data() + new_start, page.data() + layout.payload_start, prefix_bytes);
        }
        for (auto higher = static_cast<std::size_t>(slot) + 1; higher <= layout.slot_count; ++higher) {
            auto moved = read_slot(page, higher);
            if (moved.length != 0) {
                moved.offset = moved.offset + previous.length - record.size();
                write_slot(page, higher, moved);
            }
        }
        if (new_start > layout.payload_start) {
            std::ranges::fill(page.subspan(layout.payload_start, new_start - layout.payload_start),
                              std::byte{});
        }
        write_field(page, kPayloadStartOffset, new_start);
    }

    if (record.empty()) {
        write_slot(page, slot, {});
    } else {
        const auto offset = previous.offset + previous.length - record.size();
        std::ranges::copy(record, page.subspan(offset).begin());
        write_slot(page, slot, {offset, record.size()});
    }
}

} // namespace

/// Validate the page layout before lending borrowed record access.
Result<RowRecordPageView> RowRecordPageView::open(std::span<const std::byte> page) {
    auto layout = inspect_page(page);
    if (!layout) {
        return std::unexpected(std::move(layout.error()));
    }
    return RowRecordPageView{page, layout->slot_count, layout->free_bytes()};
}

/// Account for the new slot as well as payload before admitting an insert.
bool RowRecordPageView::can_insert_record(std::size_t record_bytes) const noexcept {
    return record_fits(free_bytes_, record_bytes);
}

/// Borrow bytes only when the stable slot contains a live record.
std::optional<std::span<const std::byte>> RowRecordPageView::find(RecordSlotId slot) const noexcept {
    const auto record = find_slot(page_, slot_count_, slot);
    if (record.length == 0) {
        return std::nullopt;
    }
    return page_.subspan(record.offset, record.length);
}

/// Zero an admitted page and place the empty packed-region boundary at its end.
Result<void> initialize_row_record_page(std::span<std::byte> page) {
    if (!valid_geometry(page.size())) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid row-record page extent"});
    }
    std::ranges::fill(page, std::byte{});
    std::ranges::copy(kTag, page.begin());
    write_field(page, kPayloadStartOffset, page.size());
    return {};
}

/// Claim exclusive append access only after establishing the empty canonical image.
Result<RowRecordPageBuilder> RowRecordPageBuilder::start(std::span<std::byte> page) {
    if (auto initialized = initialize_row_record_page(page); !initialized) {
        return std::unexpected(std::move(initialized.error()));
    }
    return RowRecordPageBuilder(page);
}

/// Transfer the borrow without leaving a second writer to the same image.
RowRecordPageBuilder::RowRecordPageBuilder(RowRecordPageBuilder&& source) noexcept
    : page_(std::exchange(source.page_, {})), slot_count_(source.slot_count_),
      payload_start_(source.payload_start_) {}

/// The retained coordinates describe only bytes already initialized by this builder.
Result<RecordSlotId> RowRecordPageBuilder::append(std::span<const std::byte> record) {
    if (page_.empty()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "inactive row-record page builder"});
    }
    PageLayout layout{slot_count_, payload_start_};
    auto appended = append_record(page_, layout, record);
    slot_count_ = layout.slot_count;
    payload_start_ = layout.payload_start;
    return appended;
}

/// Append a stable slot and pack the new bytes without moving existing records.
Result<RecordSlotId> insert_row_record(std::span<std::byte> page, std::span<const std::byte> record) {
    auto layout = inspect_page(page);
    if (!layout) {
        return std::unexpected(std::move(layout.error()));
    }
    return append_record(page, *layout, record);
}

/// Check net growth, then replace the record and compact only the affected prefix.
Result<bool> replace_row_record(std::span<std::byte> page, RecordSlotId slot,
                                std::span<const std::byte> record) {
    auto layout = inspect_page(page);
    if (!layout) {
        return std::unexpected(std::move(layout.error()));
    }
    if (!valid_record(page, record)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "empty or aliased row record"});
    }
    const auto previous = find_slot(page, layout->slot_count, slot);
    if (previous.length == 0) {
        return false;
    }
    if (record.size() > previous.length + layout->free_bytes()) {
        return std::unexpected(Error{ErrorCode::limit, "row-record replacement does not fit"});
    }
    apply_record(page, *layout, slot, previous, record);
    return true;
}

/// Delete a live slot and compact its packed bytes without recycling the identifier.
Result<bool> erase_row_record(std::span<std::byte> page, RecordSlotId slot) {
    auto layout = inspect_page(page);
    if (!layout) {
        return std::unexpected(std::move(layout.error()));
    }
    const auto previous = find_slot(page, layout->slot_count, slot);
    if (previous.length == 0) {
        return false;
    }
    apply_record(page, *layout, slot, previous, {});
    return true;
}

} // namespace glifistore::storage::detail
