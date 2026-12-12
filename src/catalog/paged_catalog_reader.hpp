// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/schema.hpp"
#include "storage/paged/table_descriptor.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace glifistore::storage::paged {
class File;
}

namespace glifistore::detail {

struct CatalogState;

struct PagedCatalogReadLimits {
    std::uint64_t max_page_reads = std::numeric_limits<std::uint64_t>::max();
    std::size_t max_tables = 128;
    std::size_t schema_bytes = 64 * 1024 * 1024;
    std::size_t row_bytes = 64 * 1024 * 1024;
    bool verify_primary_keys = true;
};

struct PagedCatalogTableSummary {
    std::uint64_t live_rows{};
    std::uint64_t tombstones{};
    std::uint64_t primary_keys{};
};

struct PagedCatalogSummary {
    std::uint64_t tables{};
    std::uint64_t live_rows{};
    std::uint64_t tombstones{};
    std::uint64_t primary_keys{};
    std::uint64_t page_reads{};
    std::uint64_t table_id_high_water{};
};

struct PagedCatalogTableReference {
    std::string name;
    std::uint64_t table_id;
    storage::paged::PageRef descriptor;
    std::optional<storage::paged::CatalogNameOverflow> overflow;
    storage::paged::TableDescriptor table;
};

struct PagedCatalogMetadata {
    std::uint64_t table_id_high_water{};
    std::vector<PagedCatalogTableReference> tables;
};

/// Each callback borrows the current values for its invocation and may observe a prefix on failure.
/// An omitted callback emits nothing. Counts cover only the requested proofs.
struct PagedCatalogVisitor {
    std::function<Result<void>(const storage::paged::TableDescriptor&,
                               const storage::paged::SchemaDefinition&)>
        table;
    std::function<Result<void>(const storage::paged::TableDescriptor&, std::uint64_t, std::uint64_t,
                               const Row&)>
        row;
    std::function<Result<void>(const storage::paged::TableDescriptor&, const PagedCatalogTableSummary&)>
        finish_table;
};

using PagedCatalogPageReader =
    std::function<Result<void>(storage::paged::PageRef, storage::paged::PageKind, std::span<std::byte>)>;

/// Reads a reachable row-backed catalog from one admitted immutable checkpoint or candidate.
/// Roots already belong to this anchor. The callback fills a complete checked image or returns an error.
[[nodiscard]] Result<PagedCatalogSummary> read_paged_catalog(const storage::paged::Anchor& anchor,
                                                             const storage::paged::RootSet& roots,
                                                             PagedCatalogReadLimits limits,
                                                             const PagedCatalogPageReader& reader,
                                                             const PagedCatalogVisitor& visitor = {});

/// Borrows an admitted file. The caller serializes access and keeps the snapshot unchanged through callbacks.
[[nodiscard]] Result<PagedCatalogSummary> read_paged_catalog(const storage::paged::File& file,
                                                             PagedCatalogReadLimits limits = {},
                                                             const PagedCatalogVisitor& visitor = {});

/// Reads checked name, descriptor and schema references without visiting rows or index entries.
/// The returned names own their bytes. The caller retains the file and serializes access.
[[nodiscard]] Result<PagedCatalogMetadata> read_paged_catalog_metadata(const storage::paged::File& file,
                                                                       PagedCatalogReadLimits limits = {});

/// Assemble private SQL owners from the checked current V3 catalog. The caller retains the file.
[[nodiscard]] Result<CatalogState> recover_paged_catalog(const storage::paged::File& file);

} // namespace glifistore::detail
