// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "catalog/paged_catalog_identity.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "storage/paged/primary_index.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace glifistore::detail {

struct PagedPrimaryReadLimits {
    std::uint64_t max_page_reads = 16'384;
    std::size_t schema_bytes = 64 * 1024 * 1024;
    std::size_t row_bytes = 64 * 1024 * 1024;
};

/// Covers the whole checked SQL name path plus the admitted 32-column mutation witness.
inline constexpr PagedPrimaryReadLimits kSqlMutationPointReadLimits{.max_page_reads = 65'536};

/// Exact observation of an indexed record at the caller's retained checkpoint.
struct PagedPrimaryReadWitness {
    PagedCatalogIdentityRoot catalog;
    storage::paged::CatalogNameBinding name;
    storage::paged::TableDescriptor table;
    storage::paged::PrimaryIndexBinding index;
    std::uint64_t row_id;
    std::uint64_t row_version;
    std::uint8_t name_pages;
    std::uint8_t directory_pages;
    std::optional<storage::paged::SegmentRowLocation> segment;
};

struct PagedPrimaryLocation {
    std::uint64_t row_id{};
    std::optional<storage::paged::SegmentRowLocation> segment;
    std::uint64_t row_version{};
    std::uint8_t directory_pages{};
};

/// Read one typed row through its bound unary index. The reader retains the admitted checkpoint.
/// A witness is installed only after validating the exact row and its stored key.
/// A nonempty expected record also binds the canonical inline bytes of the owning SQL snapshot.
[[nodiscard]] Result<std::optional<Row>>
read_paged_primary_row(const storage::paged::Anchor& anchor, const storage::paged::RootSet& roots,
                       std::string_view table, const Value& key, const PagedCatalogPageReader& reader,
                       PagedPrimaryReadLimits limits = {}, PagedPrimaryReadWitness* witness = nullptr,
                       std::span<const std::byte> expected_record = {});

/// Probe a table whose descriptor, schema and primary ordinal have been checked under this anchor.
/// The synchronous reader owns the retained checkpoint and charges its remaining page allowance.
[[nodiscard]] Result<std::optional<Row>>
read_bound_paged_primary_row(const storage::paged::Anchor& anchor,
                             const storage::paged::TableDescriptor& table,
                             const storage::paged::SchemaDefinition& schema, std::size_t primary_column,
                             const Value& key, const PagedCatalogPageReader& reader, std::size_t row_bytes,
                             std::uint64_t page_reads = std::numeric_limits<std::uint64_t>::max(),
                             PagedPrimaryLocation* location = nullptr,
                             const storage::paged::PrimaryIndexNodeReader* open_index = nullptr);

/// Resolve both members against the actual row in the same checked snapshot.
[[nodiscard]] Result<std::optional<Row>>
read_bound_paged_pair_row(const storage::paged::Anchor& anchor, const storage::paged::TableDescriptor& table,
                          const storage::paged::SchemaDefinition& schema, std::array<std::int64_t, 2> key,
                          const PagedCatalogPageReader& reader, std::size_t row_bytes,
                          PagedPrimaryLocation* location = nullptr,
                          const storage::paged::PrimaryIndexNodeReader* open_index = nullptr);

/// Borrow the current checkpoint. The caller serializes access to the file during this call.
[[nodiscard]] Result<std::optional<Row>>
read_paged_primary_row(storage::paged::File& file, std::string_view table, const Value& key,
                       PagedPrimaryReadLimits limits = {}, PagedPrimaryReadWitness* witness = nullptr,
                       std::span<const std::byte> expected_record = {});

} // namespace glifistore::detail
