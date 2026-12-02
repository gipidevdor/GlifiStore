// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/catalog_tree.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace glifistore::detail {

struct PagedCatalogIdentityRoot {
    std::uint64_t table_id_high_water{};
    storage::paged::PageRef names;
    bool operator==(const PagedCatalogIdentityRoot&) const = default;
};

struct TableIdRange {
    std::uint64_t first;
    std::uint64_t last;
    bool operator==(const TableIdRange&) const = default;
};

struct TableIdentityWitness {
    std::uint64_t table_id;
    std::uint64_t schema_version;
    std::uint64_t revision;
    bool operator==(const TableIdentityWitness&) const = default;
};

[[nodiscard]] Result<storage::paged::PageImage>
encode_catalog_identity_root(storage::paged::PageRef ref, storage::paged::Identity identity,
                             const PagedCatalogIdentityRoot& root);

/// A discriminator for the catalog role. The decoder validates the entire selected page.
[[nodiscard]] bool is_catalog_identity_root(std::span<const std::byte> page) noexcept;

[[nodiscard]] Result<PagedCatalogIdentityRoot>
decode_catalog_identity_root(std::span<const std::byte> page, storage::paged::PageRef ref,
                             const storage::paged::Anchor& anchor);

/// The returned range is a private plan. The caller publishes last with the checked replacement tree.
[[nodiscard]] Result<TableIdRange> plan_table_ids(const PagedCatalogIdentityRoot& root, std::uint64_t count);

/// The caller binds the observation and subsequent write to the same serialized writer snapshot.
/// An absent expected witness requires the checked name to be absent.
template <storage::paged::CatalogPageReader Reader>
[[nodiscard]] Result<std::optional<storage::paged::TableDescriptor>>
bind_paged_table(const storage::paged::Anchor& anchor, const PagedCatalogIdentityRoot& root,
                 std::string_view canonical_name, std::optional<TableIdentityWitness> expected,
                 Reader&& read_page) {
    if ((!root.names.is_null() && root.table_id_high_water == 0) ||
        (expected && (expected->table_id == 0 || expected->schema_version == 0 || expected->revision == 0))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged catalog table observation"});
    }
    auto current = storage::paged::lookup_catalog_table(anchor, root.names, canonical_name,
                                                        std::forward<Reader>(read_page));
    if (!current) {
        return current;
    }
    const auto observed = current->transform([](const storage::paged::TableDescriptor& table) {
        return TableIdentityWitness{table.table_id, table.schema_version, table.revision};
    });
    if (observed && observed->table_id > root.table_id_high_water) {
        return std::unexpected(Error{ErrorCode::corruption, "paged table ID exceeds its catalog counter"});
    }
    if (expected != observed) {
        return std::unexpected(Error{ErrorCode::conflict, "paged catalog table binding changed"});
    }
    return current;
}

} // namespace glifistore::detail
