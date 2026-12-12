// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "storage/paged/wire.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace glifistore::storage::paged {

struct TableChildRef {
    PageRef ref;
    PageKind kind;
    bool operator==(const TableChildRef&) const = default;
};

struct TableDescriptor {
    std::uint64_t table_id;
    std::uint64_t schema_version;
    std::uint64_t revision;
    std::uint64_t row_id_high_water;
    StorageMode requested_layout;
    PageRef schema;
    PageRef row_directory;
    PageRef primary_index;
    PageRef segment_manifest;
    /// Number of leading visible rows restored to the SQL column owner.
    std::uint64_t consolidated_rows{};

    /// Schema references use the catalog role and are resolved by the schema stream reader.
    [[nodiscard]] std::array<TableChildRef, 4> children() const noexcept {
        return {{{schema, PageKind::catalog},
                 {row_directory, PageKind::row_directory},
                 {primary_index, PageKind::index},
                 {segment_manifest, PageKind::segment_manifest}}};
    }

    bool operator==(const TableDescriptor&) const = default;
};

[[nodiscard]] Result<PageImage> encode_table_descriptor(PageRef ref, Identity identity,
                                                        const TableDescriptor& table);
[[nodiscard]] Result<TableDescriptor> decode_table_descriptor(std::span<const std::byte> page, PageRef ref,
                                                              Identity identity,
                                                              std::uint64_t expected_table_id);

struct RowIdRange {
    std::uint64_t first;
    std::uint64_t last;
    bool operator==(const RowIdRange&) const = default;
};

/// Plan an inclusive interval. The writer validates and publishes the new high-water with its rows.
[[nodiscard]] Result<RowIdRange> plan_row_ids(std::uint64_t high_water, std::uint64_t count);

} // namespace glifistore::storage::paged
