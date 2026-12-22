// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/table_descriptor.hpp"

#include "storage/paged/wire_fields.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <optional>

namespace glifistore::storage::paged {
namespace {

constexpr std::array kMagic{std::byte{'G'}, std::byte{'V'}, std::byte{'T'}, std::byte{'3'}};
constexpr std::size_t kBodyBytes = 104;
constexpr std::size_t kConsolidatedBodyBytes = kBodyBytes + sizeof(std::uint64_t);
constexpr std::size_t kLayoutRevisionBodyBytes = kConsolidatedBodyBytes + sizeof(std::uint64_t);
constexpr std::uint16_t kVersion = 1;
constexpr std::uint16_t kConsolidatedVersion = 2;
constexpr std::uint16_t kLayoutRevisionVersion = 3;

using wire_fields::get;
using wire_fields::get_ref;
using wire_fields::put;
using wire_fields::put_ref;
using wire_fields::valid_table_owner;

/// Map the admitted table layout to its stable wire tag.
std::optional<std::byte> layout_tag(StorageMode mode) noexcept {
    switch (mode) {
    case StorageMode::row:
        return std::byte{1};
    case StorageMode::column:
        return std::byte{2};
    case StorageMode::hybrid:
        return std::byte{3};
    case StorageMode::automatic:
        break;
    }
    return std::nullopt;
}

/// Reject unsupported layout tags before interpreting descriptor semantics.
std::optional<StorageMode> layout_from(std::byte tag) noexcept {
    switch (tag) {
    case std::byte{1}:
        return StorageMode::row;
    case std::byte{2}:
        return StorageMode::column;
    case std::byte{3}:
        return StorageMode::hybrid;
    default:
        return std::nullopt;
    }
}

/// Validate schema, revision, row-ID bounds and qualified child links.
bool valid_body(PageRef page, const TableDescriptor& table) noexcept {
    if (table.schema.is_null() || table.schema_version == 0 || table.revision == 0 ||
        table.revision > page.birth || table.consolidated_rows > table.row_id_high_water) {
        return false;
    }
    if (table.consolidated_rows != 0 &&
        (table.row_directory.is_null() || table.requested_layout == StorageMode::row)) {
        return false;
    }
    if (table.logical_revision != 0 &&
        (table.logical_revision >= table.revision || table.logical_revision < table.schema.birth ||
         table.consolidated_rows == 0)) {
        return false;
    }
    if ((table.row_directory.is_null() &&
         (!table.primary_index.is_null() || !table.segment_manifest.is_null())) ||
        (!table.row_directory.is_null() && table.row_id_high_water == 0)) {
        return false;
    }

    const auto children = table.children();
    for (std::size_t index = 0; index < children.size(); ++index) {
        const auto ref = children[index].ref;
        if (ref.is_null()) {
            continue;
        }
        if (ref.id == 0 || ref.id > kMaxPageId || ref.id == page.id || ref.birth == 0 ||
            ref.birth > page.birth) {
            return false;
        }
        for (std::size_t prior = 0; prior < index; ++prior) {
            if (ref.id == children[prior].ref.id) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

/// Write the checked table envelope and its ordered child references.
[[nodiscard]] Result<PageImage> encode_table_descriptor(PageRef ref, Identity identity,
                                                        const TableDescriptor& table) {
    const auto tag = layout_tag(table.requested_layout);
    if (!tag || !valid_table_owner(ref, identity, table.table_id) || !valid_body(ref, table)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged table descriptor"});
    }

    std::array<std::byte, kLayoutRevisionBodyBytes> buffer{};
    const bool consolidated = table.consolidated_rows != 0;
    const bool separated = table.logical_revision != 0;
    const auto extent = separated      ? kLayoutRevisionBodyBytes
                        : consolidated ? kConsolidatedBodyBytes
                                       : kBodyBytes;
    const auto body = std::span(buffer).first(extent);
    std::ranges::copy(kMagic, body.begin());
    put(body, 4, separated ? kLayoutRevisionVersion : consolidated ? kConsolidatedVersion : kVersion);
    body[6] = *tag;
    put(body, 8, table.table_id);
    put(body, 16, table.schema_version);
    put(body, 24, table.revision);
    put(body, 32, table.row_id_high_water);
    put_ref(body, 40, table.schema);
    put_ref(body, 56, table.row_directory);
    put_ref(body, 72, table.primary_index);
    put_ref(body, 88, table.segment_manifest);
    if (consolidated) {
        put(body, kBodyBytes, table.consolidated_rows);
    }
    if (separated) {
        put(body, kConsolidatedBodyBytes, table.logical_revision);
    }
    return encode_page(PageKind::catalog, ref, identity, body);
}

/// Check the descriptor's page and table binding before accepting its typed metadata.
[[nodiscard]] Result<TableDescriptor> decode_table_descriptor(std::span<const std::byte> page, PageRef ref,
                                                              Identity identity,
                                                              std::uint64_t expected_table_id) {
    if (!valid_table_owner(ref, identity, expected_table_id)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid expected paged table owner"});
    }
    const auto header = decode_page(page);
    if (!header) {
        return std::unexpected(header.error());
    }
    const bool separated = header->payload_size == kLayoutRevisionBodyBytes;
    const bool consolidated = separated || header->payload_size == kConsolidatedBodyBytes;
    if (header->ref != ref || header->identity != identity || header->kind != PageKind::catalog ||
        (!consolidated && header->payload_size != kBodyBytes)) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged table descriptor envelope does not match"});
    }

    const auto body = page.subspan(kPageHeaderBytes, header->payload_size);
    const auto layout = layout_from(body[6]);
    const auto table_id = get<std::uint64_t>(body, 8);
    const auto version = separated ? kLayoutRevisionVersion : consolidated ? kConsolidatedVersion : kVersion;
    if (!std::ranges::equal(body.first(4), kMagic) || get<std::uint16_t>(body, 4) != version ||
        body[7] != std::byte{} || !layout || table_id != expected_table_id) {
        return std::unexpected(
            Error{ErrorCode::corruption, "invalid paged table descriptor header or owner"});
    }
    const TableDescriptor table{table_id,
                                get<std::uint64_t>(body, 16),
                                get<std::uint64_t>(body, 24),
                                get<std::uint64_t>(body, 32),
                                *layout,
                                get_ref(body, 40),
                                get_ref(body, 56),
                                get_ref(body, 72),
                                get_ref(body, 88),
                                consolidated ? get<std::uint64_t>(body, kBodyBytes) : 0,
                                separated ? get<std::uint64_t>(body, kConsolidatedBodyBytes) : 0};
    if ((consolidated && table.consolidated_rows == 0) || (separated && table.logical_revision == 0) ||
        !valid_body(ref, table)) {
        return std::unexpected(
            Error{ErrorCode::corruption, "invalid paged table metadata or child references"});
    }
    return table;
}

/// Reserve a consecutive logical row-ID interval and check exhaustion before advancing it.
[[nodiscard]] Result<RowIdRange> plan_row_ids(std::uint64_t high_water, std::uint64_t count) {
    if (count == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "paged RowId issuance requires rows"});
    }
    if (count > std::numeric_limits<std::uint64_t>::max() - high_water) {
        return std::unexpected(Error{ErrorCode::limit, "paged RowId space exhausted"});
    }
    return RowIdRange{high_water + 1, high_water + count};
}

} // namespace glifistore::storage::paged
