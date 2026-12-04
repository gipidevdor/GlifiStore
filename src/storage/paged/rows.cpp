// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/rows.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/snapshot_checksum.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <ranges>

namespace glifistore::storage::paged {
namespace {

constexpr std::array kRowMagic{std::byte{'G'}, std::byte{'V'}, std::byte{'R'}, std::byte{'3'}};
constexpr std::array kDirectoryMagic{std::byte{'G'}, std::byte{'V'}, std::byte{'D'}, std::byte{'3'}};
constexpr std::size_t kMaxRowSlots = (kPagePayloadBytes - kRowPageHeaderBytes) / (kRowPageSlotBytes + 1);
static_assert(kPagePayloadBytes <= std::numeric_limits<std::uint16_t>::max());

enum class LocationTag : std::uint8_t { tombstone, record, segment };

/// Decode a fixed-width field after row-page geometry admission.
template <core::UnsignedInteger T> T get(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return core::read_le<T>(bytes.subspan(offset).first<sizeof(T)>());
}

/// Write the field at its checked little-endian wire offset.
template <core::UnsignedInteger T>
void put(std::span<std::byte> bytes, std::size_t offset, T value) noexcept {
    core::write_le<T>(bytes.subspan(offset).first<sizeof(T)>(), value);
}

/// Read both coordinates of the qualified storage reference.
PageRef get_ref(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return {get<std::uint64_t>(bytes, offset), get<std::uint64_t>(bytes, offset + 8)};
}

/// Emit the page ID and birth in adjacent wire fields.
void put_ref(std::span<std::byte> bytes, std::size_t offset, PageRef ref) noexcept {
    put(bytes, offset, ref.id);
    put(bytes, offset + 8, ref.birth);
}

/// Check the nonzero table, page and database identities before encoding.
bool valid_owner(PageRef ref, Identity identity, std::uint64_t table) noexcept {
    return ref.id > 0 && ref.id <= kMaxPageId && ref.birth > 0 && identity != Identity{} && table > 0;
}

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

/// Write the table binding, height and count into the directory prefix.
void init_directory(std::span<std::byte> body, std::uint64_t table, std::size_t count,
                    std::uint8_t height) noexcept {
    std::ranges::copy(kDirectoryMagic, body.begin());
    put(body, 4, static_cast<std::uint16_t>(count));
    put(body, 6, height);
    put(body, 8, table);
}

/// Check the record's nonzero slot, revision and qualified page reference.
bool valid_record_location(PageRef directory, std::uint64_t version, RowRecordLocation location) noexcept {
    return valid_child(directory, location.page) && location.page.birth >= version && location.slot > 0 &&
           location.slot <= kMaxRowSlots;
}

/// Decode the admitted row slot as a record location or tombstone.
std::optional<RowLocation> read_location(std::span<const std::byte> entry, PageRef directory,
                                         std::uint64_t version) noexcept {
    if (!detail::padding_is_zero(entry.subspan(17, 7))) {
        return std::nullopt;
    }
    switch (static_cast<LocationTag>(get<std::uint8_t>(entry, 16))) {
    case LocationTag::tombstone:
        if (detail::padding_is_zero(entry.subspan(24))) {
            return RowTombstone{};
        }
        break;
    case LocationTag::record: {
        const RowRecordLocation location{get_ref(entry, 24), get<std::uint16_t>(entry, 40)};
        if (valid_record_location(directory, version, location) &&
            detail::padding_is_zero(entry.subspan(42))) {
            return location;
        }
        break;
    }
    case LocationTag::segment: {
        const SegmentRowLocation location{get<std::uint64_t>(entry, 24), get<std::uint64_t>(entry, 32)};
        if (location.segment != 0 && detail::padding_is_zero(entry.subspan(40))) {
            return location;
        }
        break;
    }
    }
    return std::nullopt;
}

/// Write the canonical tagged location and its reference or deletion revision.
bool write_location(std::span<std::byte> entry, PageRef directory, const RowDirectoryEntry& row) noexcept {
    if (const auto* record = std::get_if<RowRecordLocation>(&row.location)) {
        if (!valid_record_location(directory, row.version, *record)) {
            return false;
        }
        put(entry, 16, static_cast<std::uint8_t>(LocationTag::record));
        put_ref(entry, 24, record->page);
        put(entry, 40, record->slot);
        return true;
    }
    if (const auto* segment = std::get_if<SegmentRowLocation>(&row.location)) {
        if (segment->segment == 0) {
            return false;
        }
        put(entry, 16, static_cast<std::uint8_t>(LocationTag::segment));
        put(entry, 24, segment->segment);
        put(entry, 32, segment->ordinal);
        return true;
    }
    return std::holds_alternative<RowTombstone>(row.location);
}

} // namespace

/// Validate records and pack their payloads behind the fixed row directory.
[[nodiscard]] Result<PageImage> encode_row_page(PageRef ref, Identity identity, std::uint64_t table,
                                                std::uint64_t schema_version,
                                                std::span<const RowRecordImage> records) {
    if (!valid_owner(ref, identity, table) || schema_version == 0 || records.empty()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row-page descriptor"});
    }
    if (records.size() > kMaxRowSlots) {
        return std::unexpected(Error{ErrorCode::limit, "paged row-page slot count exceeds its extent"});
    }
    std::array<std::byte, kPagePayloadBytes> buffer{};
    const auto body = std::span{buffer};
    std::ranges::copy(kRowMagic, body.begin());
    put(body, 4, static_cast<std::uint16_t>(records.size()));
    put(body, 8, table);
    put(body, 16, schema_version);

    auto extent = kRowPageHeaderBytes + records.size() * kRowPageSlotBytes;
    std::uint64_t previous = 0;
    auto slot = kRowPageHeaderBytes;
    for (const auto& record : records) {
        if (record.row_id <= previous || !valid_version(record.row_id, record.version, ref) ||
            record.bytes.empty()) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid or unordered paged row record"});
        }
        if (record.bytes.size() > kPagePayloadBytes - extent) {
            return std::unexpected(Error{ErrorCode::limit, "paged row records exceed the page extent"});
        }
        put(body, slot, record.row_id);
        put(body, slot + 8, record.version);
        put(body, slot + 16, static_cast<std::uint16_t>(extent));
        put(body, slot + 18, static_cast<std::uint16_t>(record.bytes.size()));
        std::ranges::copy(record.bytes, body.subspan(extent).begin());
        extent += record.bytes.size();
        slot += kRowPageSlotBytes;
        previous = record.row_id;
    }
    return encode_page(PageKind::row, ref, identity, body.first(extent));
}

/// Check ownership, version and canonical slot geometry before lending a row view.
[[nodiscard]] Result<RowPageView> RowPageView::open(std::span<const std::byte> page, PageRef ref,
                                                    Identity identity, std::uint64_t table,
                                                    std::uint64_t schema_version) {
    if (!valid_owner(ref, identity, table) || schema_version == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid expected paged row-page owner"});
    }
    const auto checked = checked_body(page, ref, identity, PageKind::row);
    if (!checked) {
        return std::unexpected(checked.error());
    }
    const auto body = *checked;
    if (body.size() < kRowPageHeaderBytes || !std::ranges::equal(body.first(4), kRowMagic) ||
        get<std::uint16_t>(body, 6) != 0 || get<std::uint64_t>(body, 8) != table ||
        get<std::uint64_t>(body, 16) != schema_version) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-page owner or header"});
    }
    const auto count = static_cast<std::size_t>(get<std::uint16_t>(body, 4));
    if (count == 0 || count > (body.size() - kRowPageHeaderBytes) / (kRowPageSlotBytes + 1)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-page slot count"});
    }

    auto extent = kRowPageHeaderBytes + count * kRowPageSlotBytes;
    std::uint64_t previous = 0;
    for (std::size_t index = 0; index < count; ++index) {
        const auto slot = kRowPageHeaderBytes + index * kRowPageSlotBytes;
        const auto row = get<std::uint64_t>(body, slot);
        const auto version = get<std::uint64_t>(body, slot + 8);
        const auto offset = static_cast<std::size_t>(get<std::uint16_t>(body, slot + 16));
        const auto length = static_cast<std::size_t>(get<std::uint16_t>(body, slot + 18));
        if (row <= previous || !valid_version(row, version, ref) || offset != extent || length == 0 ||
            length > body.size() - extent) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-page record coordinates"});
        }
        extent += length;
        previous = row;
    }
    if (extent != body.size()) {
        return std::unexpected(Error{ErrorCode::corruption, "trailing bytes in paged row page"});
    }
    return RowPageView{body, count};
}

/// Borrow the exact record body from an admitted slot.
std::optional<RowRecordImage> RowPageView::record(std::uint16_t slot) const noexcept {
    if (slot == 0 || slot > count_) {
        return std::nullopt;
    }
    const auto offset = kRowPageHeaderBytes + (static_cast<std::size_t>(slot) - 1) * kRowPageSlotBytes;
    const auto bytes =
        body_.subspan(get<std::uint16_t>(body_, offset + 16), get<std::uint16_t>(body_, offset + 18));
    return RowRecordImage{get<std::uint64_t>(body_, offset), get<std::uint64_t>(body_, offset + 8), bytes};
}

/// Encode ordered row IDs and checked records or tombstones at height zero.
[[nodiscard]] Result<PageImage> encode_row_directory_leaf(PageRef ref, Identity identity, std::uint64_t table,
                                                          std::span<const RowDirectoryEntry> entries) {
    if (!valid_owner(ref, identity, table) || entries.empty()) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged row-directory leaf descriptor"});
    }
    if (entries.size() > kMaxRowDirectoryLeafEntries) {
        return std::unexpected(Error{ErrorCode::limit, "paged row-directory leaf exceeds its extent"});
    }
    std::array<std::byte, kPagePayloadBytes> buffer{};
    const auto body = std::span{buffer};
    init_directory(body, table, entries.size(), 0);
    std::uint64_t previous = 0;
    auto offset = kRowDirectoryHeaderBytes;
    for (const auto& entry : entries) {
        const auto bytes = body.subspan(offset, kRowDirectoryLeafEntryBytes);
        if (entry.row_id <= previous || !valid_version(entry.row_id, entry.version, ref) ||
            !write_location(bytes, ref, entry)) {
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
                                                            std::span<const RowDirectoryChild> children) {
    if (!valid_owner(ref, identity, table) || height == 0 || height > kMaxRowDirectoryHeight ||
        children.size() < 2) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged row-directory branch descriptor"});
    }
    if (children.size() > kMaxRowDirectoryBranchEntries) {
        return std::unexpected(Error{ErrorCode::limit, "paged row-directory branch exceeds its extent"});
    }
    std::array<std::byte, kPagePayloadBytes> buffer{};
    const auto body = std::span{buffer};
    init_directory(body, table, children.size(), height);
    std::uint64_t previous = 0;
    auto offset = kRowDirectoryHeaderBytes;
    for (const auto& child : children) {
        if (child.minimum <= previous || !valid_child(ref, child.page)) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid or unordered paged row-directory child"});
        }
        put(body, offset, child.minimum);
        put_ref(body, offset + 8, child.page);
        previous = child.minimum;
        offset += kRowDirectoryBranchEntryBytes;
    }
    return encode_page(PageKind::row_directory, ref, identity, body.first(offset));
}

/// Check directory ownership, level, slot extent and key order before traversal.
[[nodiscard]] Result<RowDirectoryView> RowDirectoryView::open(std::span<const std::byte> page, PageRef ref,
                                                              Identity identity, std::uint64_t table) {
    if (!valid_owner(ref, identity, table)) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid expected paged row-directory owner"});
    }
    const auto checked = checked_body(page, ref, identity, PageKind::row_directory);
    if (!checked) {
        return std::unexpected(checked.error());
    }
    const auto body = *checked;
    if (body.size() < kRowDirectoryHeaderBytes || !std::ranges::equal(body.first(4), kDirectoryMagic) ||
        body[7] != std::byte{} || get<std::uint64_t>(body, 8) != table) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-directory owner or header"});
    }
    const auto count = static_cast<std::size_t>(get<std::uint16_t>(body, 4));
    const auto height = get<std::uint8_t>(body, 6);
    const auto entry_bytes = height == 0 ? kRowDirectoryLeafEntryBytes : kRowDirectoryBranchEntryBytes;
    if (height > kMaxRowDirectoryHeight || count < (height == 0 ? 1U : 2U) ||
        body.size() - kRowDirectoryHeaderBytes != count * entry_bytes) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-directory extent"});
    }
    std::uint64_t previous = 0;
    for (std::size_t index = 0; index < count; ++index) {
        const auto bytes = body.subspan(kRowDirectoryHeaderBytes + index * entry_bytes, entry_bytes);
        const auto row = get<std::uint64_t>(bytes, 0);
        if (row <= previous) {
            return std::unexpected(Error{ErrorCode::corruption, "unordered paged row-directory keys"});
        }
        if (height == 0) {
            const auto version = get<std::uint64_t>(bytes, 8);
            if (!valid_version(row, version, ref) || !read_location(bytes, ref, version)) {
                return std::unexpected(Error{ErrorCode::corruption, "invalid paged row-directory location"});
            }
        } else if (!valid_child(ref, get_ref(bytes, 8))) {
            return std::unexpected(
                Error{ErrorCode::corruption, "invalid paged row-directory child reference"});
        }
        previous = row;
    }
    return RowDirectoryView{body, ref, count, height};
}

/// Decode the ordered row ID or child minimum from its fixed slot.
std::uint64_t RowDirectoryView::key(std::size_t position) const noexcept {
    const auto entry_bytes = height_ == 0 ? kRowDirectoryLeafEntryBytes : kRowDirectoryBranchEntryBytes;
    return get<std::uint64_t>(body_, kRowDirectoryHeaderBytes + position * entry_bytes);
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
    const auto bytes = body_.subspan(kRowDirectoryHeaderBytes + position * kRowDirectoryLeafEntryBytes,
                                     kRowDirectoryLeafEntryBytes);
    const auto version = get<std::uint64_t>(bytes, 8);
    const auto location = read_location(bytes, ref_, version);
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
    const auto positions = std::views::iota(std::size_t{0}, count_);
    const auto found =
        std::ranges::lower_bound(positions, row_id, {}, [this](std::size_t index) { return key(index); });
    if (found == positions.end() || key(*found) != row_id) {
        return std::nullopt;
    }
    return entry(*found);
}

/// Decode a branch child only for an admitted branch slot.
std::optional<RowDirectoryChild> RowDirectoryView::child(std::size_t position) const noexcept {
    if (height_ == 0 || position >= count_) {
        return std::nullopt;
    }
    const auto bytes = body_.subspan(kRowDirectoryHeaderBytes + position * kRowDirectoryBranchEntryBytes,
                                     kRowDirectoryBranchEntryBytes);
    return RowDirectoryChild{get<std::uint64_t>(bytes, 0), get_ref(bytes, 8)};
}

/// Route to the greatest child minimum that does not exceed the target row.
std::optional<RowDirectoryRoute> RowDirectoryView::route(std::uint64_t row_id) const noexcept {
    if (height_ == 0) {
        return std::nullopt;
    }
    const auto positions = std::views::iota(std::size_t{0}, count_);
    const auto upper =
        std::ranges::upper_bound(positions, row_id, {}, [this](std::size_t index) { return key(index); });
    if (upper == positions.begin()) {
        return std::nullopt;
    }
    const auto selected = child(*(upper - 1));
    if (!selected) {
        return std::nullopt;
    }
    return RowDirectoryRoute{*selected, upper == positions.end() ? std::nullopt : std::optional{key(*upper)}};
}

} // namespace glifistore::storage::paged
