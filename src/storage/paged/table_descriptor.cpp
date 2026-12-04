// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/table_descriptor.hpp"

#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <optional>

namespace glifistore::storage::paged {
namespace {

constexpr std::array kMagic{std::byte{'G'}, std::byte{'V'}, std::byte{'T'}, std::byte{'3'}};
constexpr std::size_t kBodyBytes = 104;
constexpr std::uint16_t kVersion = 1;

/// Read an admitted descriptor field in little-endian order.
template <core::UnsignedInteger T> T get(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return core::read_le<T>(bytes.subspan(offset).first<sizeof(T)>());
}

/// Write a fixed-width descriptor field at its checked position.
template <core::UnsignedInteger T>
void put(std::span<std::byte> bytes, std::size_t offset, T value) noexcept {
    core::write_le<T>(bytes.subspan(offset).first<sizeof(T)>(), value);
}

/// Decode both coordinates of a qualified child reference.
PageRef get_ref(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return {get<std::uint64_t>(bytes, offset), get<std::uint64_t>(bytes, offset + 8)};
}

/// Encode the adjacent page ID and birth fields.
void put_ref(std::span<std::byte> bytes, std::size_t offset, PageRef ref) noexcept {
    put(bytes, offset, ref.id);
    put(bytes, offset + 8, ref.birth);
}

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

/// Require a nonzero page and database identity for the descriptor.
bool valid_owner(PageRef page, Identity identity, std::uint64_t table) noexcept {
    return page.id > 0 && page.id <= kMaxPageId && page.birth > 0 && identity != Identity{} && table > 0;
}

/// Validate schema, revision, row-ID bounds and qualified child links.
bool valid_body(PageRef page, const TableDescriptor& table) noexcept {
    if (table.schema.is_null() || table.schema_version == 0 || table.revision == 0 ||
        table.revision > page.birth) {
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
    if (!tag || !valid_owner(ref, identity, table.table_id) || !valid_body(ref, table)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged table descriptor"});
    }

    std::array<std::byte, kBodyBytes> buffer{};
    const auto body = std::span(buffer);
    std::ranges::copy(kMagic, body.begin());
    put(body, 4, kVersion);
    body[6] = *tag;
    put(body, 8, table.table_id);
    put(body, 16, table.schema_version);
    put(body, 24, table.revision);
    put(body, 32, table.row_id_high_water);
    put_ref(body, 40, table.schema);
    put_ref(body, 56, table.row_directory);
    put_ref(body, 72, table.primary_index);
    put_ref(body, 88, table.segment_manifest);
    return encode_page(PageKind::catalog, ref, identity, body);
}

/// Check the descriptor's page and table binding before accepting its typed metadata.
[[nodiscard]] Result<TableDescriptor> decode_table_descriptor(std::span<const std::byte> page, PageRef ref,
                                                              Identity identity,
                                                              std::uint64_t expected_table_id) {
    if (!valid_owner(ref, identity, expected_table_id)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid expected paged table owner"});
    }
    const auto header = decode_page(page);
    if (!header) {
        return std::unexpected(header.error());
    }
    if (header->ref != ref || header->identity != identity || header->kind != PageKind::catalog ||
        header->payload_size != kBodyBytes) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged table descriptor envelope does not match"});
    }

    const auto body = page.subspan(kPageHeaderBytes, kBodyBytes);
    const auto layout = layout_from(body[6]);
    const auto table_id = get<std::uint64_t>(body, 8);
    if (!std::ranges::equal(body.first(4), kMagic) || get<std::uint16_t>(body, 4) != kVersion ||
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
                                get_ref(body, 88)};
    if (!valid_body(ref, table)) {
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
