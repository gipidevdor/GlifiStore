// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_primary_read.hpp"

#include "catalog/paged_catalog_identity.hpp"
#include "core/state.hpp"
#include "storage/paged/column_segment.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/row_values.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <functional>
#include <limits>
#include <new>
#include <span>
#include <utility>
#include <variant>

namespace glifistore::detail {
namespace {

namespace paged = storage::paged;

struct ResolvedRow {
    Row row;
    std::uint64_t id;
    std::uint64_t version;
    std::uint8_t directory_pages;
    std::optional<paged::SegmentRowLocation> segment;
};

/// Qualify a point-path reference before consulting the supplied allowance and reader.
[[nodiscard]] Result<void> admit_point_page(const paged::Anchor& anchor, paged::PageRef ref,
                                            std::size_t bytes, std::uint64_t& remaining) {
    if (!paged::valid_content_ref(anchor, ref) || bytes != paged::kPageBytes) {
        return paged::page_error(ErrorCode::corruption, "paged point reference escapes its checkpoint");
    }
    if (remaining == 0) {
        return paged::page_error(ErrorCode::limit, "paged point read budget exhausted");
    }
    --remaining;
    return {};
}

[[nodiscard]] auto read_checked_point_page(const paged::Anchor& anchor, const PagedCatalogPageReader& reader,
                                           std::uint64_t& remaining) {
    return [&anchor, &reader, &remaining](paged::PageRef ref, paged::PageKind kind,
                                          std::span<std::byte> output) -> Result<void> {
        if (auto admitted = admit_point_page(anchor, ref, output.size(), remaining); !admitted) {
            return admitted;
        }
        return reader(ref, kind, output);
    };
}

/// Resolve one checked row-directory slot without exposing borrowed page bytes.
[[nodiscard]] Result<ResolvedRow> read_record(const paged::Anchor& anchor,
                                              const paged::TableDescriptor& table,
                                              const paged::SchemaDefinition& schema, std::uint64_t row_id,
                                              std::size_t row_budget, const PagedCatalogPageReader& reader,
                                              std::span<const std::byte> expected_record) {
    if (row_id == 0 || row_id > table.row_id_high_water) {
        return paged::page_error(ErrorCode::corruption, "paged index exceeds its table's row identity");
    }
    std::uint8_t directory_pages = 0;
    const auto count_pages = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> output) {
        ++directory_pages;
        return reader(ref, kind, output);
    };
    const auto entry = paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id,
                                                   row_id, count_pages);
    if (!entry) {
        return std::unexpected(entry.error());
    }
    if (!*entry || (**entry).version > table.revision ||
        std::holds_alternative<paged::RowTombstone>((**entry).location)) {
        return paged::page_error(ErrorCode::corruption, "paged primary key does not name a live row");
    }
    const auto* location = std::get_if<paged::RowRecordLocation>(&(**entry).location);
    if (!location) {
        auto row = paged::ColumnSegmentReader::read_point(anchor, table, schema.columns, reader, **entry);
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        const auto bytes = measure_catalog_append(std::span<const Row>{&*row, 1}, 0);
        if (!bytes) {
            return std::unexpected(bytes.error());
        }
        if (*bytes > row_budget) {
            return paged::page_error(ErrorCode::limit, "paged column row exceeds its byte budget");
        }
        if (!expected_record.empty()) {
            std::array<std::int64_t, paged::kMaxInlineBigintRowColumns> values{};
            if (row->values.size() > values.size()) {
                return paged::page_error(ErrorCode::corruption, "paged column row differs from SQL width");
            }
            const auto integers = std::span(values).first(row->values.size());
            for (std::size_t column = 0; column < integers.size(); ++column) {
                const auto* value = std::get_if<std::int64_t>(&row->values[column]);
                if (!value) {
                    return paged::page_error(ErrorCode::corruption, "paged column row differs from SQL type");
                }
                integers[column] = *value;
            }
            auto encoded = paged::encode_inline_bigint_row(integers);
            if (!encoded) {
                return std::unexpected(encoded.error());
            }
            if (!std::ranges::equal(*encoded, expected_record)) {
                return paged::page_error(ErrorCode::corruption,
                                         "paged column row differs from the checked SQL record");
            }
        }
        return ResolvedRow{std::move(*row), row_id, (**entry).version, directory_pages,
                           std::get<paged::SegmentRowLocation>((**entry).location)};
    }

    paged::PageImage image;
    if (auto loaded = reader(location->page, paged::PageKind::row, image); !loaded) {
        return std::unexpected(std::move(loaded.error()));
    }
    const auto page = paged::RowPageView::open(image, location->page, anchor.identity, table.table_id,
                                               table.schema_version);
    if (!page) {
        return std::unexpected(page.error());
    }
    const auto record = page->record(location->slot);
    if (!record || record->row_id != row_id || record->version != (**entry).version) {
        return paged::page_error(ErrorCode::corruption,
                                 "paged directory and row slot witnesses do not match");
    }
    if (!expected_record.empty() &&
        !paged::matches_expected_row_record(record->bytes, expected_record, schema.columns)) {
        return paged::page_error(ErrorCode::corruption, "paged row differs from the checked SQL record");
    }
    auto row = paged::decode_row_values(
        record->bytes, schema.columns, location->page, table.table_id, row_id, row_budget,
        [&](paged::PageRef ref, paged::OverflowOwner owner, std::span<std::byte> bytes) -> Result<void> {
            paged::PageImage index;
            if (auto loaded = reader(ref, paged::PageKind::overflow_index, index); !loaded) {
                return loaded;
            }
            const auto overflow = paged::OverflowIndexView::open(index, ref, anchor.identity, owner);
            if (!overflow) {
                return std::unexpected(overflow.error());
            }
            return paged::read_overflow_into(*overflow, 0, bytes, reader);
        },
        [&](paged::PageRef first, paged::OverflowOwner owner, std::span<std::byte> bytes) {
            return paged::read_contiguous_overflow_into(first, anchor.identity, owner, bytes, reader);
        });
    if (!row) {
        return std::unexpected(std::move(row.error()));
    }
    return ResolvedRow{std::move(*row), row_id, record->version, directory_pages, std::nullopt};
}

/// Resolve one checked index path and prove that its live row owns the exact typed key.
[[nodiscard]] Result<std::optional<ResolvedRow>>
read_indexed_record(const paged::Anchor& anchor, const paged::TableDescriptor& table,
                    const paged::SchemaDefinition& schema, paged::PrimaryIndexBinding binding,
                    const Value& key, const PagedCatalogPageReader& reader, std::size_t row_bytes,
                    std::span<const std::byte> expected_record = {},
                    const paged::PrimaryIndexNodeReader* open_index = nullptr) {
    const auto found =
        paged::lookup_primary_index(table.primary_index, anchor.identity, binding, key, reader, open_index);
    if (!found) {
        return std::unexpected(found.error());
    }
    if (!*found) {
        return std::nullopt;
    }
    auto row = read_record(anchor, table, schema, **found, row_bytes, reader, expected_record);
    if (!row) {
        return std::unexpected(std::move(row.error()));
    }
    if (row->row.values[binding.key_column] != key) {
        return paged::page_error(ErrorCode::corruption,
                                 "paged primary index key differs from the stored row");
    }
    return std::move(*row);
}

} // namespace

/// Bind the catalog and schema before following the primary index to an owning row.
Result<std::optional<Row>>
read_paged_primary_row(const paged::Anchor& anchor, const paged::RootSet& roots, std::string_view table,
                       const Value& key, const PagedCatalogPageReader& reader, PagedPrimaryReadLimits limits,
                       PagedPrimaryReadWitness* witness, std::span<const std::byte> expected_record) try {
    if (!reader || table.empty() || !paged::valid_anchor(anchor) || roots.generation != anchor.generation ||
        roots.high_water != anchor.high_water) {
        return paged::page_error(ErrorCode::invalid_argument, "invalid paged point read arguments");
    }
    if (table.size() > paged::kMaxCatalogNameBytes) {
        return paged::page_error(ErrorCode::limit, "paged table name exceeds its lookup limit");
    }
    if (roots.catalog.is_null()) {
        return paged::page_error(ErrorCode::execution, "unknown paged table");
    }
    const PagedCatalogPageReader checked = read_checked_point_page(anchor, reader, limits.max_page_reads);

    paged::PageImage image;
    if (auto loaded = checked(roots.catalog, paged::PageKind::catalog, image); !loaded) {
        return std::unexpected(std::move(loaded.error()));
    }
    const auto catalog = decode_catalog_identity_root(image, roots.catalog, anchor);
    if (!catalog) {
        return std::unexpected(catalog.error());
    }
    paged::CatalogNameBinding name{};
    std::uint8_t name_pages = 0;
    const auto descriptor =
        paged::lookup_catalog_table(anchor, catalog->names, table, checked, &name, &name_pages);
    if (!descriptor) {
        return std::unexpected(descriptor.error());
    }
    if (!*descriptor) {
        return paged::page_error(ErrorCode::execution, "unknown paged table");
    }
    const auto& bound = **descriptor;
    if (bound.table_id > catalog->table_id_high_water) {
        return paged::page_error(ErrorCode::corruption, "paged table identity exceeds its catalog counter");
    }
    const auto schema = paged::read_schema(
        bound.schema, anchor.identity, {bound.table_id, bound.schema_version}, limits.schema_bytes, checked);
    if (!schema) {
        return std::unexpected(schema.error());
    }
    if (schema->table_name != table) {
        return paged::page_error(ErrorCode::corruption, "paged schema name differs from the catalog key");
    }
    const auto primary = std::ranges::find(schema->columns, true, &Column::primary_key);
    if (primary == schema->columns.end()) {
        return paged::page_error(ErrorCode::unsupported,
                                 "paged point lookup needs an indexed unary row table");
    }
    const auto ordinal = static_cast<std::uint32_t>(primary - schema->columns.begin());
    const paged::PrimaryIndexBinding binding{bound.table_id, bound.schema_version, primary->type, ordinal};
    auto row =
        read_indexed_record(anchor, bound, *schema, binding, key, checked, limits.row_bytes, expected_record);
    if (!row) {
        return std::unexpected(std::move(row.error()));
    }
    if (!*row) {
        return std::nullopt;
    }
    if (witness) {
        *witness = {*catalog,       name,
                    bound,          binding,
                    (**row).id,     (**row).version,
                    name_pages,     (**row).directory_pages,
                    (**row).segment};
    }
    return std::move((**row).row);
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged primary row");
}

/// Use the same point witness for a cursor that already owns this epoch's metadata.
[[nodiscard]] Result<std::optional<Row>>
read_bound_paged_primary_row(const paged::Anchor& anchor, const paged::TableDescriptor& table,
                             const paged::SchemaDefinition& schema, std::size_t primary_column,
                             const Value& key, const PagedCatalogPageReader& reader, std::size_t row_bytes,
                             std::uint64_t page_reads, PagedPrimaryLocation* location,
                             const paged::PrimaryIndexNodeReader* open_index) try {
    if (!reader || !paged::valid_anchor(anchor) || primary_column >= schema.columns.size() ||
        !schema.columns[primary_column].primary_key) {
        return paged::page_error(ErrorCode::invalid_argument, "invalid bound paged primary column");
    }
    static_assert(paged::kMaxSchemaColumns <= std::numeric_limits<std::uint32_t>::max());
    const paged::PrimaryIndexBinding binding{table.table_id, table.schema_version,
                                             schema.columns[primary_column].type,
                                             static_cast<std::uint32_t>(primary_column)};
    const PagedCatalogPageReader checked = read_checked_point_page(anchor, reader, page_reads);
    const auto checked_open =
        [&](paged::PageRef ref, paged::PageImage& scratch,
            const paged::PrimaryIndexPageReader& overflow) -> Result<paged::PrimaryIndexView> {
        assert(open_index);
        if (auto admitted = admit_point_page(anchor, ref, scratch.size(), page_reads); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        return (*open_index)(ref, scratch, overflow);
    };
    const paged::PrimaryIndexNodeReader checked_index = std::cref(checked_open);
    auto row = read_indexed_record(anchor, table, schema, binding, key, checked, row_bytes, {},
                                   open_index ? &checked_index : nullptr);
    if (!row) {
        return std::unexpected(std::move(row.error()));
    }
    if (!*row) {
        return std::nullopt;
    }
    if (location) {
        *location = {(**row).id, (**row).segment, (**row).version, (**row).directory_pages};
    }
    return std::move((**row).row);
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged primary row");
}

Result<std::optional<Row>> read_bound_paged_pair_row(
    const paged::Anchor& anchor, const paged::TableDescriptor& table, const paged::SchemaDefinition& schema,
    paged::BigintPairKey key, const PagedCatalogPageReader& reader, std::size_t row_bytes,
    PagedPrimaryLocation* location, const paged::PrimaryIndexNodeReader* open_index) try {
    const auto binding = paged::bigint_pair_index_binding(table.table_id, table.schema_version,
                                                          schema.columns, schema.primary_key_columns);
    if (!reader || !paged::valid_anchor(anchor) || !binding || table.primary_index.is_null()) {
        return paged::page_error(ErrorCode::invalid_argument, "invalid bound paged primary pair");
    }
    auto allowance = std::numeric_limits<std::uint64_t>::max();
    const PagedCatalogPageReader checked = read_checked_point_page(anchor, reader, allowance);
    const auto checked_open =
        [&](paged::PageRef ref, paged::PageImage& scratch,
            const paged::PrimaryIndexPageReader& overflow) -> Result<paged::PrimaryIndexView> {
        assert(open_index);
        if (auto admitted = admit_point_page(anchor, ref, scratch.size(), allowance); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        return (*open_index)(ref, scratch, overflow);
    };
    const paged::PrimaryIndexNodeReader checked_index = std::cref(checked_open);
    const auto found = paged::lookup_bigint_pair_index(table.primary_index, anchor.identity, *binding, key,
                                                       checked, open_index ? &checked_index : nullptr);
    if (!found) {
        return std::unexpected(found.error());
    }
    if (!*found) {
        return std::nullopt;
    }
    auto resolved = read_record(anchor, table, schema, **found, row_bytes, checked, {});
    if (!resolved) {
        return std::unexpected(std::move(resolved.error()));
    }
    if (resolved->row.values[binding->key_column] != Value{key[0]} ||
        resolved->row.values[*binding->second_key_column] != Value{key[1]}) {
        return paged::page_error(ErrorCode::corruption, "paged primary key does not resolve to its live row");
    }
    if (location) {
        *location = {resolved->id, resolved->segment, resolved->version, resolved->directory_pages};
    }
    return std::move(resolved->row);
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged primary row");
}

/// Borrow checked file pages through one cache pin per synchronous copy.
Result<std::optional<Row>> read_paged_primary_row(paged::File& file, std::string_view table, const Value& key,
                                                  PagedPrimaryReadLimits limits,
                                                  PagedPrimaryReadWitness* witness,
                                                  std::span<const std::byte> expected_record) try {
    const auto anchor = file.anchor();
    if (!anchor) {
        return std::unexpected(anchor.error());
    }
    const auto roots = file.root_set();
    if (!roots) {
        return std::unexpected(roots.error());
    }
    const PagedCatalogPageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                            std::span<std::byte> output) -> Result<void> {
        const auto pin = file.pin_page(ref, kind);
        if (!pin) {
            return std::unexpected(pin.error());
        }
        std::ranges::copy(pin->bytes(), output.begin());
        return {};
    };
    return read_paged_primary_row(*anchor, *roots, table, key, read, limits, witness, expected_record);
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged point read state");
}

} // namespace glifistore::detail
