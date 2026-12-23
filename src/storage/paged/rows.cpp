// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/rows.hpp"

#include "storage/crc32c.hpp"
#include "storage/paged/relative_row_slots.hpp"
#include "storage/paged/wire_fields.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <ranges>

namespace glifistore::storage::paged {
namespace {

constexpr std::array kRowMagic{std::byte{'G'}, std::byte{'V'}, std::byte{'R'}, std::byte{'3'}};
constexpr std::array kDirectoryMagic{std::byte{'G'}, std::byte{'V'}, std::byte{'D'}, std::byte{'3'}};
constexpr std::uint8_t kCompactLeafMode = 1;
constexpr std::uint8_t kCountedBranchMode = 2;
constexpr unsigned kPackedSlotBits = 10;
constexpr std::uint64_t kPackedSlotMask = (std::uint64_t{1} << kPackedSlotBits) - 1;
static_assert(kPagePayloadBytes <= std::numeric_limits<std::uint16_t>::max());
static_assert(kMaxRowPageSlots <= kPackedSlotMask &&
              kMaxPageId <= (std::numeric_limits<std::uint64_t>::max() >> kPackedSlotBits));

enum class LocationTag : std::uint8_t { tombstone, record, segment };

using wire_fields::get;
using wire_fields::get_ref;
using wire_fields::put;
using wire_fields::put_ref;
using wire_fields::valid_table_owner;

/// Reject self-links and births newer than the containing page.
bool valid_child(PageRef parent, PageRef child) noexcept {
    return child.id > 0 && child.id <= kMaxPageId && child.id != parent.id && child.birth > 0 &&
           child.birth <= parent.birth;
}

/// Bound the record revision by the page's birth generation.
bool valid_version(std::uint64_t id, std::uint64_t version, PageRef ref) noexcept {
    return id > 0 && version > 0 && version <= ref.birth;
}

/// Decode the page envelope and require the expected role and owner.
[[nodiscard]] Result<std::span<const std::byte>> checked_body(std::span<const std::byte> page, PageRef ref,
                                                              Identity identity, PageKind kind) {
    const auto header = decode_page(page);
    if (!header) {
        return std::unexpected(header.error());
    }
    if (header->ref != ref || header->identity != identity || header->kind != kind) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged row page does not match expected envelope"});
    }
    return page.subspan(kPageHeaderBytes, header->payload_size);
}

/// Write the directory prefix, including the checked leaf mode after the height.
void init_directory(std::span<std::byte> body, std::uint64_t table, std::size_t count, std::uint8_t height,
                    std::uint8_t mode = 0) noexcept {
    std::ranges::copy(kDirectoryMagic, body.begin());
    put(body, 4, static_cast<std::uint16_t>(count));
    put(body, 6, height);
    put(body, 7, mode);
    put(body, 8, table);
}

/// Check the record's nonzero slot, revision and qualified page reference.
bool valid_record_location(PageRef directory, std::uint64_t version, RowRecordLocation location) noexcept {
    return valid_child(directory, location.page) && location.page.birth >= version && location.slot > 0 &&
           location.slot <= kMaxRowPageSlots;
}

/// Decode the location. Only an immutable checked leaf may omit content validation.
template <bool Validate>
std::optional<RowLocation> read_location(std::span<const std::byte> entry, PageRef directory,
                                         std::uint64_t version) noexcept {
    if (Validate && !detail::padding_is_zero(entry.subspan(17, 7))) {
        return std::nullopt;
    }
    switch (static_cast<LocationTag>(get<std::uint8_t>(entry, 16))) {
    case LocationTag::tombstone:
        if (!Validate || detail::padding_is_zero(entry.subspan(24))) {
            return RowTombstone{};
        }
        break;
    case LocationTag::record: {
        const RowRecordLocation location{get_ref(entry, 24), get<std::uint16_t>(entry, 40)};
        if (!Validate || (valid_record_location(directory, version, location) &&
                          detail::padding_is_zero(entry.subspan(42)))) {
            return location;
        }
        break;
    }
    case LocationTag::segment: {
        const SegmentRowLocation location{get<std::uint64_t>(entry, 24), get<std::uint64_t>(entry, 32)};
        if (!Validate || (location.segment != 0 && detail::padding_is_zero(entry.subspan(40)))) {
            return location;
        }
        break;
    }
    }
    return std::nullopt;
}

/// Decode the compact tagged location after the caller has admitted the complete entry.
template <bool Validate>
std::optional<RowLocation> read_compact_location(std::span<const std::byte> entry, PageRef directory,
                                                 std::uint64_t version) noexcept {
    const auto first = get<std::uint64_t>(entry, 17);
    const auto second = get<std::uint64_t>(entry, 25);
    switch (static_cast<LocationTag>(get<std::uint8_t>(entry, 16))) {
    case LocationTag::tombstone:
        if (!Validate || (first == 0 && second == 0)) {
            return RowTombstone{};
        }
        break;
    case LocationTag::record: {
        const RowRecordLocation location{{first >> kPackedSlotBits, second},
                                         static_cast<std::uint16_t>(first & kPackedSlotMask)};
        if (!Validate || valid_record_location(directory, version, location)) {
            return location;
        }
        break;
    }
    case LocationTag::segment:
        if (!Validate || first != 0) {
            return SegmentRowLocation{first, second};
        }
        break;
    }
    return std::nullopt;
}

/// Write the compact tagged location, preserving all original coordinate domains.
bool write_compact_location(std::span<std::byte> entry, PageRef directory,
                            const RowDirectoryEntry& row) noexcept {
    if (const auto* record = std::get_if<RowRecordLocation>(&row.location)) {
        if (!valid_record_location(directory, row.version, *record)) {
            return false;
        }
        put(entry, 16, static_cast<std::uint8_t>(LocationTag::record));
        put(entry, 17, (record->page.id << kPackedSlotBits) | record->slot);
        put(entry, 25, record->page.birth);
        return true;
    }
    if (const auto* segment = std::get_if<SegmentRowLocation>(&row.location)) {
        if (segment->segment == 0) {
            return false;
        }
        put(entry, 16, static_cast<std::uint8_t>(LocationTag::segment));
        put(entry, 17, segment->segment);
        put(entry, 25, segment->ordinal);
        return true;
    }
    if (!std::holds_alternative<RowTombstone>(row.location)) {
        return false;
    }
    static_assert(LocationTag::tombstone == LocationTag{});
    std::ranges::fill(entry.subspan(16), std::byte{});
    return true;
}

} // namespace

/// Validate records and pack their payloads behind the fixed row directory.
[[nodiscard]] Result<PageImage> encode_row_page(PageRef ref, Identity identity, std::uint64_t table,
                                                std::uint64_t schema_version,
                                                std::span<const RowRecordImage> records,
                                                RowPagePacking packing) {
    if (!valid_table_owner(ref, identity, table) || schema_version == 0 || records.empty() ||
        (packing != RowPagePacking::ordinary && packing != RowPagePacking::relative_birth)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row-page descriptor"});
    }
    if (records.size() > kMaxRowPageSlots) {
        return std::unexpected(Error{ErrorCode::limit, "paged row-page slot count exceeds its extent"});
    }
    std::array<std::byte, kPagePayloadBytes> buffer;
    const auto body = std::span{buffer};
    std::ranges::copy(kRowMagic, body.begin());
    put(body, 4, static_cast<std::uint16_t>(records.size()));
    put(body, 6, static_cast<std::uint16_t>(packing));
    put(body, 8, table);
    put(body, 16, schema_version);

    const auto relative = packing == RowPagePacking::relative_birth;
    const auto header_bytes = row_page_header_bytes(packing);
    const auto slot_bytes = row_page_slot_bytes(packing);
    const auto first_row = records.front().row_id;
    if (relative) {
        put(body, kRowPageHeaderBytes, first_row);
    }
    auto extent = header_bytes + records.size() * slot_bytes;
    std::uint64_t previous = 0;
    auto slot = header_bytes;
    for (const auto& record : records) {
        if (record.row_id <= previous || !valid_version(record.row_id, record.version, ref) ||
            record.bytes.empty() ||
            (relative && (record.version != ref.birth ||
                          record.row_id - first_row > std::numeric_limits<std::uint16_t>::max()))) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid or unordered paged row record"});
        }
        if (record.bytes.size() > kMaxInlineRowBytes || record.bytes.size() > kPagePayloadBytes - extent) {
            return std::unexpected(Error{ErrorCode::limit, "paged row records exceed the page extent"});
        }
        if (relative) {
            put(body, slot, static_cast<std::uint16_t>(record.row_id - first_row));
        } else {
            put(body, slot, record.row_id);
            put(body, slot + 8, record.version);
        }
        put(body, slot + slot_bytes - 4, static_cast<std::uint16_t>(extent));
        put(body, slot + slot_bytes - 2, static_cast<std::uint16_t>(record.bytes.size()));
        std::ranges::copy(record.bytes, body.subspan(extent).begin());
        extent += record.bytes.size();
        slot += slot_bytes;
        previous = record.row_id;
    }
    return encode_page(PageKind::row, ref, identity, body.first(extent));
}

/// Check ownership, version and canonical slot geometry before lending a row view.
[[nodiscard]] Result<RowPageView> RowPageView::open(std::span<const std::byte> page, PageRef ref,
                                                    Identity identity, std::uint64_t table,
                                                    std::uint64_t schema_version) {
    if (!valid_table_owner(ref, identity, table) || schema_version == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid expected paged row-page owner"});
    }
    const auto checked = checked_body(page, ref, identity, PageKind::row);
    if (!checked) {
        return std::unexpected(checked.error());
    }
    return open_body(*checked, ref, table, schema_version);
}

Result<RowPageView> RowPageView::open_body(std::span<const std::byte> body, PageRef ref, std::uint64_t table,
                                           std::uint64_t schema_version) {
    if (body.size() < kRowPageHeaderBytes || !std::ranges::equal(body.first(4), kRowMagic) ||
        get<std::uint16_t>(body, 6) > static_cast<std::uint16_t>(RowPagePacking::relative_birth) ||
        get<std::uint64_t>(body, 8) != table || get<std::uint64_t>(body, 16) != schema_version) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-page owner or header"});
    }
    const auto packing = static_cast<RowPagePacking>(get<std::uint16_t>(body, 6));
    const auto relative = packing == RowPagePacking::relative_birth;
    const auto header_bytes = row_page_header_bytes(packing);
    const auto slot_bytes = row_page_slot_bytes(packing);
    const auto count = static_cast<std::size_t>(get<std::uint16_t>(body, 4));
    if (body.size() < header_bytes || count == 0 || count > kMaxRowPageSlots ||
        count > (body.size() - header_bytes) / (slot_bytes + 1)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-page slot count"});
    }

    const auto first_row = relative ? get<std::uint64_t>(body, kRowPageHeaderBytes) : std::uint64_t{0};
    auto extent = header_bytes + count * slot_bytes;
    if (relative) {
        const auto validated = detail::validate_relative_row_slots(
            body.subspan(header_bytes, count * slot_bytes), first_row, body.size());
        if (ref.birth == 0 || !validated) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-page record coordinates"});
        }
        extent = *validated;
    } else {
        std::uint64_t previous = 0;
        for (std::size_t index = 0; index < count; ++index) {
            const auto slot = header_bytes + index * slot_bytes;
            const auto row = get<std::uint64_t>(body, slot);
            const auto version = get<std::uint64_t>(body, slot + 8);
            const auto offset = static_cast<std::size_t>(get<std::uint16_t>(body, slot + slot_bytes - 4));
            const auto length = static_cast<std::size_t>(get<std::uint16_t>(body, slot + slot_bytes - 2));
            if (row <= previous || !valid_version(row, version, ref) || offset != extent || length == 0 ||
                length > kMaxInlineRowBytes || length > body.size() - extent) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "invalid paged row-page record coordinates"});
            }
            extent += length;
            previous = row;
        }
    }
    if (extent != body.size()) {
        return std::unexpected(Error{ErrorCode::corruption, "trailing bytes in paged row page"});
    }
    return RowPageView{body, count, packing, first_row, ref.birth};
}

/// Borrow the exact record body from an admitted slot.
std::optional<RowRecordImage> RowPageView::record(std::uint16_t slot) const noexcept {
    if (slot == 0 || slot > count_) {
        return std::nullopt;
    }
    const auto slot_bytes = row_page_slot_bytes(packing_);
    const auto offset = row_page_header_bytes(packing_) + (static_cast<std::size_t>(slot) - 1) * slot_bytes;
    const auto bytes = body_.subspan(get<std::uint16_t>(body_, offset + slot_bytes - 4),
                                     get<std::uint16_t>(body_, offset + slot_bytes - 2));
    if (packing_ == RowPagePacking::relative_birth) {
        return RowRecordImage{first_row_ + get<std::uint16_t>(body_, offset), birth_, bytes};
    }
    return RowRecordImage{get<std::uint64_t>(body_, offset), get<std::uint64_t>(body_, offset + 8), bytes};
}

/// Encode ordered row IDs and checked records or tombstones at height zero.
[[nodiscard]] Result<PageImage> encode_row_directory_leaf(PageRef ref, Identity identity, std::uint64_t table,
                                                          std::span<const RowDirectoryEntry> entries) {
    if (!valid_table_owner(ref, identity, table) || entries.empty()) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged row-directory leaf descriptor"});
    }
    if (entries.size() > kMaxRowDirectoryLeafEntries) {
        return std::unexpected(Error{ErrorCode::limit, "paged row-directory leaf exceeds its extent"});
    }
    std::array<std::byte, kPagePayloadBytes> buffer;
    const auto body = std::span{buffer};
    init_directory(body, table, entries.size(), 0, kCompactLeafMode);
    std::uint64_t previous = 0;
    auto offset = kRowDirectoryHeaderBytes;
    for (const auto& entry : entries) {
        const auto bytes = body.subspan(offset, kRowDirectoryLeafEntryBytes);
        if (entry.row_id <= previous || !valid_version(entry.row_id, entry.version, ref) ||
            !write_compact_location(bytes, ref, entry)) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid or unordered paged row location"});
        }
        put(bytes, 0, entry.row_id);
        put(bytes, 8, entry.version);
        previous = entry.row_id;
        offset += kRowDirectoryLeafEntryBytes;
    }
    return encode_page(PageKind::row_directory, ref, identity, body.first(offset));
}

/// Encode ordered child minima and qualified links at the supplied branch height.
[[nodiscard]] Result<PageImage> encode_row_directory_branch(PageRef ref, Identity identity,
                                                            std::uint64_t table, std::uint8_t height,
                                                            std::span<const RowDirectoryChild> children,
                                                            bool counted) {
    if (!valid_table_owner(ref, identity, table) || height == 0 || height > kMaxRowDirectoryHeight ||
        children.size() < 2) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged row-directory branch descriptor"});
    }
    const auto capacity = counted ? kMaxCountedRowDirectoryBranchEntries : kMaxRowDirectoryBranchEntries;
    if (children.size() > capacity) {
        return std::unexpected(Error{ErrorCode::limit, "paged row-directory branch exceeds its extent"});
    }
    std::array<std::byte, kPagePayloadBytes> buffer;
    const auto body = std::span{buffer};
    init_directory(body, table, children.size(), height, counted ? kCountedBranchMode : 0);
    std::uint64_t previous = 0;
    std::uint64_t prior_count = 0;
    std::uint64_t total = 0;
    auto offset = kRowDirectoryHeaderBytes;
    for (const auto& child : children) {
        if (child.minimum <= previous || !valid_child(ref, child.page)) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid or unordered paged row-directory child"});
        }
        put(body, offset, child.minimum);
        put_ref(body, offset + 8, child.page);
        if (counted) {
            if (!child.live_rows || (previous != 0 && prior_count > child.minimum - previous) ||
                *child.live_rows > std::numeric_limits<std::uint64_t>::max() - total ||
                *child.live_rows > std::numeric_limits<std::uint64_t>::max() - child.minimum + 1) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "invalid paged row-directory count"});
            }
            prior_count = *child.live_rows;
            total += prior_count;
            put(body, offset + kRowDirectoryBranchEntryBytes, total);
        }
        previous = child.minimum;
        offset += counted ? kCountedRowDirectoryBranchEntryBytes : kRowDirectoryBranchEntryBytes;
    }
    return encode_page(PageKind::row_directory, ref, identity, body.first(offset));
}

/// Check directory ownership, level, slot extent and key order before traversal.
[[nodiscard]] Result<RowDirectoryView> RowDirectoryView::open(std::span<const std::byte> page, PageRef ref,
                                                              Identity identity, std::uint64_t table) {
    if (!valid_table_owner(ref, identity, table)) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid expected paged row-directory owner"});
    }
    const auto checked = checked_body(page, ref, identity, PageKind::row_directory);
    if (!checked) {
        return std::unexpected(checked.error());
    }
    return open_body(*checked, ref, table);
}

Result<RowDirectoryView> RowDirectoryView::open_body(std::span<const std::byte> body, PageRef ref,
                                                     std::uint64_t table) {
    if (body.size() < kRowDirectoryHeaderBytes || !std::ranges::equal(body.first(4), kDirectoryMagic) ||
        get<std::uint64_t>(body, 8) != table) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-directory owner or header"});
    }
    const auto count = static_cast<std::size_t>(get<std::uint16_t>(body, 4));
    const auto height = get<std::uint8_t>(body, 6);
    const auto mode = get<std::uint8_t>(body, 7);
    if (mode != 0 && (height == 0 ? mode != kCompactLeafMode : mode != kCountedBranchMode)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-directory owner or header"});
    }
    const auto entry_bytes = height == 0 ? (mode == kCompactLeafMode ? kRowDirectoryLeafEntryBytes
                                                                     : kLegacyRowDirectoryLeafEntryBytes)
                                         : (mode == kCountedBranchMode ? kCountedRowDirectoryBranchEntryBytes
                                                                       : kRowDirectoryBranchEntryBytes);
    if (height > kMaxRowDirectoryHeight || count < (height == 0 ? 1U : 2U) ||
        body.size() - kRowDirectoryHeaderBytes != count * entry_bytes) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-directory extent"});
    }
    // Choose the fixed slot interpretation outside the checked traversal.
    std::uint64_t live_count = 0;
    const auto validate = [&]<std::size_t EntryBytes>() -> Result<void> {
        std::uint64_t previous = 0;
        std::uint64_t previous_count = 0;
        for (std::size_t index = 0; index < count; ++index) {
            const auto bytes = body.subspan(kRowDirectoryHeaderBytes + index * EntryBytes, EntryBytes);
            const auto row = get<std::uint64_t>(bytes, 0);
            if (row <= previous) {
                return std::unexpected(Error{ErrorCode::corruption, "unordered paged row-directory keys"});
            }
            if constexpr (EntryBytes == kRowDirectoryBranchEntryBytes ||
                          EntryBytes == kCountedRowDirectoryBranchEntryBytes) {
                if (!valid_child(ref, get_ref(bytes, 8))) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "invalid paged row-directory child reference"});
                }
                if constexpr (EntryBytes == kCountedRowDirectoryBranchEntryBytes) {
                    const auto total = get<std::uint64_t>(bytes, kRowDirectoryBranchEntryBytes);
                    if (total < live_count || (index != 0 && previous_count > row - previous) ||
                        total - live_count > std::numeric_limits<std::uint64_t>::max() - row + 1) {
                        return std::unexpected(
                            Error{ErrorCode::corruption, "invalid paged row-directory count"});
                    }
                    previous_count = total - live_count;
                    live_count = total;
                }
            } else {
                const auto version = get<std::uint64_t>(bytes, 8);
                if (!valid_version(row, version, ref)) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "invalid paged row-directory location"});
                }
                const auto location = [&] {
                    if constexpr (EntryBytes == kRowDirectoryLeafEntryBytes) {
                        return read_compact_location<true>(bytes, ref, version);
                    } else {
                        return read_location<true>(bytes, ref, version);
                    }
                }();
                if (!location) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "invalid paged row-directory location"});
                }
                live_count += static_cast<std::uint64_t>(!std::holds_alternative<RowTombstone>(*location));
            }
            previous = row;
        }
        return {};
    };
    auto checked = height != 0 ? (mode == kCountedBranchMode
                                      ? validate.template operator()<kCountedRowDirectoryBranchEntryBytes>()
                                      : validate.template operator()<kRowDirectoryBranchEntryBytes>())
                   : mode == kCompactLeafMode
                       ? validate.template operator()<kRowDirectoryLeafEntryBytes>()
                       : validate.template operator()<kLegacyRowDirectoryLeafEntryBytes>();
    if (!checked) {
        return std::unexpected(std::move(checked.error()));
    }
    return RowDirectoryView{
        body,        ref,
        count,       height,
        entry_bytes, height == 0 || mode == kCountedBranchMode ? std::optional{live_count} : std::nullopt};
}

/// Decode the ordered row ID or child minimum from its fixed slot.
std::uint64_t RowDirectoryView::key(std::size_t position) const noexcept {
    return get<std::uint64_t>(body_, kRowDirectoryHeaderBytes + position * entry_bytes_);
}

/// Expose the first admitted key as the lower fence.
std::uint64_t RowDirectoryView::minimum() const noexcept {
    return key(0);
}

/// Expose the last admitted key for the upper-bound check.
std::uint64_t RowDirectoryView::maximum_fence() const noexcept {
    return key(count_ - 1);
}

/// Decode a leaf slot only for an admitted leaf ordinal.
std::optional<RowDirectoryEntry> RowDirectoryView::entry(std::size_t position) const noexcept {
    if (height_ != 0 || position >= count_) {
        return std::nullopt;
    }
    const auto bytes = body_.subspan(kRowDirectoryHeaderBytes + position * entry_bytes_, entry_bytes_);
    const auto version = get<std::uint64_t>(bytes, 8);
    const auto location = entry_bytes_ == kRowDirectoryLeafEntryBytes
                              ? read_compact_location<false>(bytes, ref_, version)
                              : read_location<false>(bytes, ref_, version);
    if (!location) {
        return std::nullopt;
    }
    return RowDirectoryEntry{get<std::uint64_t>(bytes, 0), version, *location};
}

/// Binary-search row IDs and return a location only on exact equality.
std::optional<RowDirectoryEntry> RowDirectoryView::find(std::uint64_t row_id) const noexcept {
    if (height_ != 0) {
        return std::nullopt;
    }
    const auto position = seek_slot(row_id);
    return position ? entry(*position) : std::nullopt;
}

/// Decode a branch child only for an admitted branch slot.
std::optional<RowDirectoryChild> RowDirectoryView::child(std::size_t position) const noexcept {
    if (height_ == 0 || position >= count_) {
        return std::nullopt;
    }
    const auto bytes = body_.subspan(kRowDirectoryHeaderBytes + position * entry_bytes_, entry_bytes_);
    const auto prefix = prefix_live_rows(position);
    const auto count = prefix
                           ? std::optional{get<std::uint64_t>(bytes, kRowDirectoryBranchEntryBytes) - *prefix}
                           : std::nullopt;
    return RowDirectoryChild{get<std::uint64_t>(bytes, 0), get_ref(bytes, 8), count};
}

std::optional<std::uint64_t> RowDirectoryView::prefix_live_rows(std::size_t position) const noexcept {
    if (!counted_branch() || position > count_) {
        return std::nullopt;
    }
    return position == 0
               ? 0
               : get<std::uint64_t>(body_, kRowDirectoryHeaderBytes + (position - 1) * entry_bytes_ +
                                               kRowDirectoryBranchEntryBytes);
}

std::uint64_t row_directory_live_rows(std::span<const RowDirectoryEntry> entries) noexcept {
    return static_cast<std::uint64_t>(std::ranges::count_if(
        entries, [](const auto& entry) { return !std::holds_alternative<RowTombstone>(entry.location); }));
}

std::optional<std::uint64_t> row_directory_child_total(std::span<const RowDirectoryChild> children) noexcept {
    std::uint64_t total = 0;
    for (const auto& child : children) {
        if (!child.live_rows || *child.live_rows > std::numeric_limits<std::uint64_t>::max() - total) {
            return std::nullopt;
        }
        total += *child.live_rows;
    }
    return total;
}

/// Route to the greatest child minimum that does not exceed the target row.
std::optional<RowDirectoryRoute> RowDirectoryView::route(std::uint64_t row_id) const noexcept {
    if (height_ == 0) {
        return std::nullopt;
    }
    const auto position = seek_slot(row_id);
    if (!position) {
        return std::nullopt;
    }
    const auto selected = child(*position);
    const auto next = *position + 1;
    return RowDirectoryRoute{*selected, next == count_ ? std::nullopt : std::optional{key(next)}};
}

std::optional<std::size_t> RowDirectoryView::seek_slot(std::uint64_t row_id) const noexcept {
    const auto positions = std::views::iota(std::size_t{0}, count_);
    const auto upper =
        std::ranges::upper_bound(positions, row_id, {}, [this](std::size_t index) { return key(index); });
    if (upper == positions.begin()) {
        return std::nullopt;
    }
    const auto position = *(upper - 1);
    if (height_ == 0 && key(position) != row_id) {
        return std::nullopt;
    }
    return position;
}

} // namespace glifistore::storage::paged
