// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/paged_transaction.hpp"

#include "catalog/catalog_validation.hpp"
#include "catalog/paged_primary_read.hpp"
#include "execution/paged_create.hpp"
#include "glifistore/core/codec.hpp"
#include "storage/paged/epochs.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <map>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

namespace glifistore::detail {

struct PagedCatalogCheckpoint {
    struct Footprint {
        std::size_t cells;
        std::size_t bytes;
    };

    PagedCatalogMetadata metadata;
    PagedCatalogExtent extent;

    [[nodiscard]] std::optional<std::size_t> find(std::string_view name) const noexcept {
        const auto table =
            std::ranges::lower_bound(metadata.tables, name, {}, &PagedCatalogTableReference::name);
        if (table == metadata.tables.end() || table->name != name) {
            return std::nullopt;
        }
        return static_cast<std::size_t>(table - metadata.tables.begin());
    }

    [[nodiscard]] Footprint footprint(std::size_t position) const noexcept {
        const auto& table = extent.tables[position];
        const auto prior_cells = position == 0 ? 0 : extent.tables[position - 1].cumulative_cells;
        const auto prior_bytes =
            position == 0 ? kCatalogEnvelopeBytes : extent.tables[position - 1].cumulative_bytes;
        return {table.cumulative_cells - prior_cells, table.cumulative_bytes - prior_bytes};
    }
};

namespace {

namespace paged = storage::paged;
using Checkpoint = PagedCatalogCheckpoint;
using Footprint = Checkpoint::Footprint;

[[nodiscard]] std::unexpected<Error> bad_geometry() noexcept {
    return failure_with_optional_text(ErrorCode::corruption, "paged transaction geometry differs");
}

/// Copy a checked source one row at a time into a discardable owner.
template <typename Append>
    requires std::same_as<std::invoke_result_t<const Append&, std::uint64_t, Row&>, Result<void>>
[[nodiscard]] Result<void> stage_cursor(PagedTableCursor& cursor, std::size_t count, const Append& append) {
    for (std::size_t ordinal = 0;; ++ordinal) {
        auto row = cursor.next();
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        if (!*row) {
            return ordinal == count ? Result<void>{} : bad_geometry();
        }
        if (ordinal == count) {
            return bad_geometry();
        }
        if (auto added = append(cursor.last_row_id(), **row); !added) {
            return added;
        }
    }
}

/// Copy a complete admitted dense source without allocating a row per locator.
[[nodiscard]] Result<void> stage_dense_cursor(PagedTableCursor& cursor, std::size_t count,
                                              PagedTableBuffer& owner) {
    std::array<std::int64_t, paged::kMaxInlineBigintRowColumns> values;
    assert(owner.column_count() != 0 && owner.column_count() <= values.size());
    const auto scratch = std::span{values}.first(owner.column_count());
    for (std::size_t ordinal = 0;; ++ordinal) {
        auto row = cursor.next_dense_bigint_source(scratch);
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        if (!*row) {
            return ordinal == count ? Result<void>{} : bad_geometry();
        }
        if (ordinal == count) {
            return bad_geometry();
        }
        const auto id = cursor.last_row_id();
        auto added = std::visit([&](auto cells) { return owner.append_bigints(id, cells); }, **row);
        if (!added) {
            return added;
        }
    }
}

/// Check compound constraints that have no physical V3 primary index.
[[nodiscard]] Result<void> verify_compound_keys(const paged::File& file,
                                                const std::shared_ptr<const paged::RootEpoch>& epoch,
                                                const Checkpoint& checkpoint) {
    for (std::size_t index = 0; index < checkpoint.metadata.tables.size(); ++index) {
        const auto& table = checkpoint.metadata.tables[index];
        const auto& extent = checkpoint.extent.tables[index];
        if (!table.compound_key || extent.ordered_composite_keys) {
            continue;
        }
        auto cursor = PagedTableCursor::open(epoch, table.name, file);
        if (!cursor) {
            return std::unexpected(std::move(cursor.error()));
        }
        const auto& schema = cursor->schema();
        const auto& key = schema.primary_key_columns;
        std::vector<Column> columns;
        std::vector<std::size_t> ordinals;
        columns.reserve(key.size());
        ordinals.reserve(key.size());
        for (const auto column : key) {
            ordinals.push_back(columns.size());
            columns.push_back(schema.columns[column]);
        }
        PagedTableBuffer rows(columns.size());
        Row tuple;
        tuple.values.reserve(columns.size());
        const auto append = [&](std::uint64_t id, Row& row) {
            tuple.values.clear();
            for (const auto column : key) {
                tuple.values.push_back(std::move(row.values[column]));
            }
            return rows.append(id, tuple);
        };
        if (auto copied = stage_cursor(*cursor, extent.rows, append); !copied) {
            return copied;
        }
        const auto order = prepare_paged_key_order(
            columns, ordinals, rows.size(), [&](std::size_t ordinal) { return rows.read(ordinal); },
            ErrorCode::corruption);
        if (!order) {
            return std::unexpected(order.error());
        }
    }
    return {};
}

[[nodiscard]] bool same_checkpoint_extent(const PagedCatalogExtent& left,
                                          const PagedCatalogExtent& right) noexcept {
    return left.anchor == right.anchor && left.bytes == right.bytes && left.cells == right.cells &&
           std::ranges::equal(left.tables, right.tables,
                              [](const PagedCatalogTableExtent& a, const PagedCatalogTableExtent& b) {
                                  return a.table_id == b.table_id && a.rows == b.rows &&
                                         a.cumulative_cells == b.cumulative_cells &&
                                         a.cumulative_bytes == b.cumulative_bytes &&
                                         a.ordered_composite_keys == b.ordered_composite_keys;
                              });
}

[[nodiscard]] bool checkpoint_fits_cache(const PagedCatalogMetadata& metadata) noexcept {
    constexpr std::size_t kMaxRetainedTables = 128;
    constexpr std::size_t kMaxRetainedNames = 16 * 1024;
    if (metadata.tables.size() > kMaxRetainedTables) {
        return false;
    }
    std::size_t names = 0;
    for (const auto& table : metadata.tables) {
        if (table.name.size() > kMaxRetainedNames - names) {
            return false;
        }
        names += table.name.size();
    }
    return true;
}

[[nodiscard]] Result<std::shared_ptr<const Checkpoint>>
read_checkpoint(const paged::File& file, const std::shared_ptr<const paged::RootEpoch>& epoch,
                const PagedCatalogExtent* checked, PagedCheckpointCache* cache) {
    const bool reusable = checked && checked->anchor == epoch->anchor();
    const bool may_retain = cache && file.owns_epoch_owner(epoch);
    if (may_retain && cache->value && cache->epoch.lock().get() == epoch.get() &&
        !cache->epoch.owner_before(epoch) && !epoch.owner_before(cache->epoch) &&
        (reusable ? same_checkpoint_extent(cache->value->extent, *checked) : cache->independently_measured)) {
        if (auto healthy = file.anchor(); !healthy) {
            return std::unexpected(std::move(healthy.error()));
        }
        return cache->value;
    }
    auto metadata = read_paged_catalog_metadata(file, *epoch, {.schema_bytes = kMaxCatalogBytes});
    if (!metadata) {
        return std::unexpected(std::move(metadata.error()));
    }
    auto extent = reusable ? Result<PagedCatalogExtent>{*checked} : measure_paged_catalog(file, *epoch);
    if (!extent) {
        return std::unexpected(std::move(extent.error()));
    }
    if (!std::ranges::equal(extent->tables, metadata->tables, {}, &PagedCatalogTableExtent::table_id,
                            &PagedCatalogTableReference::table_id)) {
        return bad_geometry();
    }
    Checkpoint result{std::move(*metadata), std::move(*extent)};
    if (!reusable) {
        if (auto keys = verify_compound_keys(file, epoch, result); !keys) {
            return std::unexpected(std::move(keys.error()));
        }
    }
    auto owner = std::make_shared<const Checkpoint>(std::move(result));
    if (may_retain && checkpoint_fits_cache(owner->metadata)) {
        cache->epoch = epoch;
        cache->value = owner;
        cache->independently_measured = !reusable;
    }
    return owner;
}

struct KeyProof {
    bool encounter = true;
    std::optional<PagedKeyOrder> ordered;
};

struct SparseRows {
    // The transaction's State borrows the same file while it retains this epoch.
    const paged::File& file;
    std::shared_ptr<const paged::RootEpoch> epoch;
    std::size_t count;
};

constexpr std::size_t kMaxSparseKeys = 256;

struct SparseKeyEdit {
    std::optional<std::uint64_t> original;
    std::optional<PagedWriteRow> current;
};

using SparseEdits = std::map<std::int64_t, SparseKeyEdit>;

/// Retain the exact source and at most one net edit per admitted primary key.
struct SparseWriteSet {
    const paged::File& file;
    std::shared_ptr<const paged::RootEpoch> epoch;
    std::size_t base_count;
    std::uint64_t base_high_water;
    std::size_t count;
    SparseEdits keys;

    [[nodiscard]] std::optional<std::size_t> ordinal(std::uint64_t id) const noexcept {
        if (base_count != base_high_water || id == 0) {
            return std::nullopt;
        }
        std::size_t before = id <= base_high_water ? static_cast<std::size_t>(id - 1) : base_count;
        for (const auto& [key, edit] : keys) {
            const auto removed = edit.original && (!edit.current || *edit.original != edit.current->id);
            if (removed && *edit.original < id) {
                if (before == 0) {
                    return std::nullopt;
                }
                --before;
            }
            if (edit.current && edit.current->id > base_high_water && edit.current->id < id) {
                ++before;
            }
        }
        return before < count ? std::optional{before} : std::nullopt;
    }

    /// Transfer already allocated statement nodes only after every fallible check has settled.
    void accept(SparseEdits& staged, std::size_t live) noexcept {
        while (!staged.empty()) {
            auto node = staged.extract(staged.begin());
            keys.erase(node.key());
            if (node.mapped().original || node.mapped().current) {
                keys.insert(std::move(node));
            }
        }
        count = live;
    }
};

struct PrivateTable {
    PrivateTable(paged::SchemaDefinition definition, StorageMode layout, bool new_name)
        : schema(std::move(definition)), storage(layout), created(new_name), rows(schema.columns.size()) {}

    paged::SchemaDefinition schema;
    StorageMode storage;
    bool created;
    bool physical_segment = false;
    PagedTableBuffer rows;
    std::optional<PagedKeyOrder> key_order;
    std::optional<PagedPointWrite> point;
    bool encounter_keys = true;
    std::uint64_t row_id_high_water = 0;
    std::size_t consolidated_rows = 0;
    std::size_t row_bytes = 0;
    Footprint footprint{};
    std::optional<SparseRows> sparse;
    std::optional<SparseWriteSet> edits;
    std::optional<PagedSparseWriteWitness> sparse_witness;
    std::optional<PagedRetainedPlacement> retained_placement;
    mutable std::unique_ptr<PagedTableBuffer> reconstructed;
    mutable std::optional<KeyProof> reconstructed_keys;

    [[nodiscard]] std::size_t size() const noexcept {
        return edits ? edits->count : sparse ? sparse->count : rows.size();
    }

    [[nodiscard]] Result<PagedWriteRow> read(std::size_t ordinal) const;
    [[nodiscard]] Result<std::size_t> key_ordinal(std::size_t sorted) const;
    [[nodiscard]] Result<void> reconstruct_edits() const;
};

using Changes = std::map<std::string, std::unique_ptr<PrivateTable>, std::less<>>;

Result<PagedWriteRow> PrivateTable::read(std::size_t ordinal) const {
    if (edits) {
        if (ordinal >= size()) {
            return bad_geometry();
        }
        if (point &&
            (point->kind == PagedPointWrite::Kind::insert || point->kind == PagedPointWrite::Kind::update) &&
            point->ordinal == ordinal) {
            const auto key = std::get_if<std::int64_t>(&point->key);
            const auto found = key ? edits->keys.find(*key) : edits->keys.end();
            if (found == edits->keys.end() || !found->second.current ||
                found->second.current->id != point->row_id) {
                return bad_geometry();
            }
            return *found->second.current;
        }
        if (auto merged = reconstruct_edits(); !merged) {
            return std::unexpected(std::move(merged.error()));
        }
        return reconstructed->read(ordinal);
    }
    if (!sparse) {
        return rows.read(ordinal);
    }
    if (ordinal >= size() || !retained_placement) {
        return bad_geometry();
    }
    if (!reconstructed) {
        auto cursor = PagedTableCursor::open(sparse->epoch, schema.table_name, sparse->file);
        if (!cursor) {
            return std::unexpected(std::move(cursor.error()));
        }
        auto candidate = std::make_unique<PagedTableBuffer>(schema.columns.size());
        const auto append = [&](std::uint64_t id, const Row& row) -> Result<void> {
            return candidate->append(id, row);
        };
        if (auto copied = stage_cursor(*cursor, size(), append); !copied) {
            return std::unexpected(std::move(copied.error()));
        }
        reconstructed = std::move(candidate);
    }
    return reconstructed->read(ordinal);
}

/// Materialize a merged logical source only when the ordinary consumer actually needs it.
Result<void> PrivateTable::reconstruct_edits() const {
    if (reconstructed) {
        return {};
    }
    const auto& changes = *edits;
    auto cursor = PagedTableCursor::open(changes.epoch, schema.table_name, changes.file);
    if (!cursor) {
        return std::unexpected(std::move(cursor.error()));
    }

    struct Original {
        std::uint64_t id;
        const SparseKeyEdit* edit;
        std::int64_t key;
    };

    std::vector<Original> originals;
    std::vector<const PagedWriteRow*> inserted;
    originals.reserve(changes.keys.size());
    inserted.reserve(changes.keys.size());
    for (const auto& [key, edit] : changes.keys) {
        if (edit.original) {
            originals.push_back({*edit.original, &edit, key});
        }
        if (edit.current && (!edit.original || edit.current->id != *edit.original)) {
            inserted.push_back(&*edit.current);
        }
    }
    std::ranges::sort(originals, {}, &Original::id);
    std::ranges::sort(inserted, {}, &PagedWriteRow::id);
    const auto primary = std::ranges::find(schema.columns, true, &Column::primary_key);
    const auto column = static_cast<std::size_t>(primary - schema.columns.begin());
    auto candidate = std::make_unique<PagedTableBuffer>(schema.columns.size());
    auto next = originals.begin();
    const auto append = [&](std::uint64_t id, const Row& row) -> Result<void> {
        if (next != originals.end() && next->id < id) {
            return bad_geometry();
        }
        if (next == originals.end() || next->id != id) {
            return candidate->append(id, row);
        }
        const auto* key =
            column < row.values.size() ? std::get_if<std::int64_t>(&row.values[column]) : nullptr;
        if (!key || *key != next->key) {
            return bad_geometry();
        }
        const auto& current = next++->edit->current;
        return current && current->id == id ? candidate->append(id, current->values) : Result<void>{};
    };
    if (auto copied = stage_cursor(*cursor, changes.base_count, append); !copied) {
        return copied;
    }
    if (next != originals.end()) {
        return bad_geometry();
    }
    for (const auto* row : inserted) {
        if (row->id <= changes.base_high_water || row->id > row_id_high_water) {
            return bad_geometry();
        }
        if (auto appended = candidate->append(row->id, row->values); !appended) {
            return appended;
        }
    }
    if (candidate->size() != changes.count || candidate->last_row_id() > row_id_high_water) {
        return bad_geometry();
    }
    reconstructed = std::move(candidate);
    return {};
}

[[nodiscard]] Result<KeyProof> verify_private_keys(const PrivateTable& table,
                                                   std::optional<std::size_t> strict_prefix = std::nullopt) {
    const auto& schema = table.schema;
    const auto primary = std::ranges::find(schema.columns, true, &Column::primary_key);
    const auto unary = primary != schema.columns.end();
    if (!unary && schema.primary_key_columns.empty()) {
        return KeyProof{};
    }
    const PagedKeyRead read = [&](std::size_t ordinal) { return table.read(ordinal); };
    PagedKeyCellRead cell;
    if (!table.sparse && !table.edits && unary && schema.primary_key_columns.empty() &&
        schema.columns.size() <= paged::kMaxInlineBigintRowColumns &&
        std::ranges::all_of(schema.columns, ColumnSegment::stores_dense_bigints)) {
        const auto column = static_cast<std::size_t>(primary - schema.columns.begin());
        cell = [&table, column](std::size_t ordinal) -> Result<Value> {
            auto row = table.rows.read_bigint_stream(ordinal);
            if (!row) {
                return std::unexpected(std::move(row.error()));
            }
            if (const auto* stream = std::get_if<paged::CheckedInlineBigintStream>(&row->cells)) {
                return stream->at(column).transform([](std::int64_t value) { return Value{value}; });
            }
            return std::move(std::get<Row>(row->cells).values[column]);
        };
    }
    const auto* reader = cell ? &cell : nullptr;
    if (strict_prefix) {
        auto strict = proves_paged_key_extension(schema.columns, schema.primary_key_columns, *strict_prefix,
                                                 table.size(), read, reader);
        if (!strict) {
            return std::unexpected(std::move(strict.error()));
        }
        if (*strict) {
            return KeyProof{};
        }
    }
    auto order = prepare_paged_key_order(schema.columns, schema.primary_key_columns, table.size(), read,
                                         ErrorCode::constraint, reader);
    if (!order) {
        return std::unexpected(std::move(order.error()));
    }
    KeyProof proof{.encounter = order->encounter_order(), .ordered = std::nullopt};
    if (unary && !proof.encounter) {
        proof.ordered.emplace(std::move(*order));
    }
    return proof;
}

Result<std::size_t> PrivateTable::key_ordinal(std::size_t sorted) const {
    if (sorted >= size()) {
        return bad_geometry();
    }
    if ((sparse || edits) && !reconstructed_keys) {
        auto keys = verify_private_keys(*this);
        if (!keys) {
            return std::unexpected(std::move(keys.error()));
        }
        reconstructed_keys.emplace(std::move(*keys));
    }
    const auto encounter = sparse || edits ? reconstructed_keys->encounter : encounter_keys;
    const auto& order = sparse || edits ? reconstructed_keys->ordered : key_order;
    if (encounter) {
        return sorted;
    }
    if (order) {
        return order->at(sorted);
    }
    return bad_geometry();
}

/// Charge the current view in ordinary catalog order, with cell admission before each table's bytes.
[[nodiscard]] Result<void>
admit_catalog(const Checkpoint& base, const Changes& changes,
              std::optional<std::pair<std::string_view, Footprint>> proposed = {}) {
    std::map<std::string_view, Footprint, std::less<>> visible;
    for (std::size_t index = 0; index < base.metadata.tables.size(); ++index) {
        visible.emplace(base.metadata.tables[index].name, base.footprint(index));
    }
    for (const auto& [name, table] : changes) {
        visible.insert_or_assign(name, table->footprint);
    }
    if (proposed) {
        visible.insert_or_assign(proposed->first, proposed->second);
    }
    if (visible.size() > kMaxTables) {
        return failure_with_optional_text(ErrorCode::limit, "catalog table limit exceeded");
    }
    auto cells = kMaxCells;
    auto bytes = kMaxCatalogBytes - kCatalogEnvelopeBytes;
    for (const auto& [name, footprint] : visible) {
        if (footprint.cells > cells) {
            return failure_with_optional_text(ErrorCode::limit, "catalog row or cell limit exceeded");
        }
        cells -= footprint.cells;
        if (footprint.bytes > bytes) {
            return failure_with_optional_text(ErrorCode::limit,
                                              "catalog resident data exceeds 320 MiB limit");
        }
        bytes -= footprint.bytes;
    }
    return {};
}

/// Keep an acknowledged private prefix usable after any rejected suffix transfer or semantic check.
class AppendRollback {
  public:
    explicit AppendRollback(PagedTableBuffer& rows) noexcept : rows_(&rows), checkpoint_(rows.checkpoint()) {}

    AppendRollback(const AppendRollback&) = delete;
    AppendRollback& operator=(const AppendRollback&) = delete;

    ~AppendRollback() {
        if (rows_) {
            rows_->restore(std::move(checkpoint_));
        }
    }

    void accept() noexcept {
        rows_ = nullptr;
    }

  private:
    PagedTableBuffer* rows_;
    PagedTableBuffer::Checkpoint checkpoint_;
};

[[nodiscard]] Result<Footprint> mutation_footprint(const PagedDmlResult& result, std::size_t header,
                                                   std::size_t width) {
    const auto bytes = core::checked_add(header, result.row_bytes);
    const auto cells = core::checked_multiply(result.rows, width);
    if (!bytes || !cells) {
        return failure_with_optional_text(ErrorCode::limit, "paged mutation extent exhausted");
    }
    return Footprint{*cells, *bytes};
}

/// Admit a completed candidate before changing the private table's published logical witnesses.
void install_witnesses(PrivateTable& table, const PagedDmlResult& result, Footprint extent,
                       KeyProof&& keys) noexcept {
    table.footprint = extent;
    table.row_bytes = result.row_bytes;
    table.consolidated_rows = result.base_rows;
    table.row_id_high_water = result.row_id_high_water;
    table.encounter_keys = keys.encounter;
    table.key_order = std::move(keys.ordered);
}

[[nodiscard]] Result<QueryResult> extend_private_table(const Checkpoint& base, const Changes& changes,
                                                       PrivateTable& table, const sql::Insert& insert,
                                                       std::span<const Value> parameters) {
    const auto prior = table.rows.size();
    const PagedDmlTable source{
        table.schema,          table.storage, prior, table.consolidated_rows, table.row_id_high_water,
        table.physical_segment};
    AppendRollback undo(table.rows);
    KeyProof keys;
    auto transformed = extend_paged_insert(
        source, insert, table.row_bytes, parameters,
        [&](std::uint64_t id, const Row& row) { return table.rows.append(id, row); },
        [&](const PagedDmlResult&) -> Result<void> {
            auto result =
                verify_private_keys(table, table.encounter_keys ? std::optional{prior} : std::nullopt);
            if (!result) {
                return std::unexpected(std::move(result.error()));
            }
            keys = std::move(*result);
            return {};
        },
        [&](std::uint64_t id, std::span<const std::int64_t> cells) {
            return table.rows.append_bigints(id, cells);
        });
    if (!transformed) {
        return std::unexpected(std::move(transformed.error()));
    }
    if (table.rows.size() != transformed->rows || table.rows.last_row_id() > transformed->row_id_high_water) {
        return bad_geometry();
    }
    const auto extent = mutation_footprint(*transformed, table.footprint.bytes - table.row_bytes,
                                           source.schema.columns.size());
    if (!extent) {
        return std::unexpected(extent.error());
    }
    if (auto admitted = admit_catalog(base, changes, std::pair{std::string_view{insert.table}, *extent});
        !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    install_witnesses(table, *transformed, *extent, std::move(keys));
    table.point.reset();
    undo.accept();
    QueryResult result;
    result.affected_rows = transformed->affected_rows;
    return result;
}

/// Derive the existing single-point publication witness from the complete net private edit.
void refresh_sparse_point(PrivateTable& table) noexcept {
    table.point.reset();
    const auto& edits = *table.edits;
    if (edits.keys.empty()) {
        table.point = PagedPointWrite{PagedPointWrite::Kind::unchanged, {}, 0, 0};
    } else if (edits.keys.size() == 1) {
        const auto& [key, edit] = *edits.keys.begin();
        if (!edit.original && edit.current) {
            table.point =
                PagedPointWrite{PagedPointWrite::Kind::insert, key, edit.current->id, table.size() - 1};
        } else if (edit.original && !edit.current) {
            // Erasure binds the original key/RowId. Its successor has no row at that ordinal.
            table.point = PagedPointWrite{PagedPointWrite::Kind::erase, key, *edit.original, 0};
        } else if (edit.original && edit.current && *edit.original == edit.current->id) {
            if (const auto rank = edits.ordinal(edit.current->id)) {
                table.point = PagedPointWrite{PagedPointWrite::Kind::update, key, edit.current->id, *rank};
            }
        }
    }
}

/// Prepare a sparse statement against the exact base checkpoint and the preceding private key edits.
[[nodiscard]] Result<std::optional<QueryResult>>
try_stage_sparse_write(const paged::File& file, const std::shared_ptr<const paged::RootEpoch>& epoch,
                       const Checkpoint& base, std::size_t original, Changes& changes, PrivateTable* previous,
                       const PagedDmlTable& source, const paged::TableDescriptor& descriptor,
                       std::optional<PagedTableCursor>& cursor, PagedTableBindingCache& bindings,
                       const sql::Statement& statement, std::span<const Value> parameters) {
    const auto& schema = source.schema;
    const auto width = schema.columns.size();
    constexpr auto bound_schema_bytes =
        (1 + kMaxPagedPrimaryPointColumns) * paged::kMaxSchemaNameBytes + paged::kPageBytes;
    static_assert(bound_schema_bytes <= kSqlMutationPointReadLimits.schema_bytes);
    const auto primary = std::ranges::find(schema.columns, true, &Column::primary_key);
    if (!file.owns_epoch_owner(epoch) || base.extent.anchor != epoch->anchor() ||
        (previous && !previous->edits) || width == 0 || width > kMaxPagedPrimaryPointColumns ||
        primary == schema.columns.end() || !schema.primary_key_columns.empty() ||
        !std::ranges::all_of(schema.columns, ColumnSegment::stores_dense_bigints) || source.rows > kMaxRows ||
        source.rows > source.row_id_high_water) {
        return std::nullopt;
    }
    const auto* insert = std::get_if<sql::Insert>(&statement);
    const auto* update = std::get_if<sql::Update>(&statement);
    const auto* erase = std::get_if<sql::Delete>(&statement);
    const auto* prior = previous ? &*previous->edits : nullptr;
    const auto base_count = base.extent.tables[original].rows;
    const auto prior_keys = prior ? prior->keys.size() : 0;
    const auto additional = insert ? insert->rows.size() : std::size_t{1};
    if (additional > kMaxSparseKeys - prior_keys ||
        (insert && additional > std::numeric_limits<std::uint64_t>::max() - source.row_id_high_water) ||
        ((insert || update) && !descriptor.segment_manifest.is_null() &&
         base_count != descriptor.row_id_high_water) ||
        (erase && source.base_rows != 0)) {
        return std::nullopt;
    }
    const auto column = static_cast<std::size_t>(primary - schema.columns.begin());
    const auto footprint = previous ? previous->footprint : base.footprint(original);
    const auto row_bytes = source.rows * width * kCatalogBigintCellBytes;
    const auto header =
        measure_catalog_table_header(schema.table_name, schema.columns, schema.primary_key_columns);
    if (!header) {
        return std::unexpected(std::move(header.error()));
    }
    if (footprint.cells != source.rows * width || footprint.bytes < *header ||
        footprint.bytes - *header != row_bytes) {
        return bad_geometry();
    }
    const auto previous_edit = [&](std::int64_t key) -> const SparseKeyEdit* {
        if (!prior) {
            return nullptr;
        }
        const auto found = prior->keys.find(key);
        return found == prior->keys.end() ? nullptr : &found->second;
    };
    const auto lookup = [&](std::int64_t key) -> Result<std::optional<PagedWriteRow>> {
        if (const auto* edit = previous_edit(key)) {
            return edit->current;
        }
        if (!cursor) {
            auto opened = PagedTableCursor::open(epoch, schema.table_name, file, {}, &bindings);
            if (!opened) {
                return std::unexpected(std::move(opened.error()));
            }
            cursor.emplace(std::move(*opened));
        }
        return cursor->probe_mutation_point(descriptor, Value{key}).transform([](auto&& point) {
            return std::move(point).transform(
                [](auto&& hit) { return PagedWriteRow{hit.row_id, std::move(hit.values)}; });
        });
    };
    const PagedDmlPrimaryProbe probe = [&](const Value& key) -> Result<std::optional<PagedDmlProbeRow>> {
        auto found = lookup(std::get<std::int64_t>(key));
        if (!found) {
            return std::unexpected(std::move(found.error()));
        }
        if (!*found) {
            return std::nullopt;
        }
        const auto id = (**found).id;
        const auto rank = prior ? prior->ordinal(id)
                          : base_count == descriptor.row_id_high_water && id != 0 && id <= base_count
                              ? std::optional{static_cast<std::size_t>(id - 1)}
                              : std::nullopt;
        return PagedDmlProbeRow{std::move(**found), rank};
    };
    const auto original_id = [&](std::int64_t key, std::optional<std::uint64_t> found) {
        const auto* edit = previous_edit(key);
        return edit ? edit->original : found;
    };

    SparseEdits staged;
    PagedDmlResult result{.rows = source.rows,
                          .base_rows = source.base_rows,
                          .old_row_bytes = row_bytes,
                          .row_bytes = row_bytes,
                          .row_id_high_water = source.row_id_high_water,
                          .affected_rows = 0};
    if (insert) {
        std::vector<PagedWriteRow> incoming;
        auto appended = extend_paged_insert(
            source, *insert, row_bytes, parameters,
            [&](std::uint64_t id, const Row& row) -> Result<void> {
                incoming.push_back({id, row});
                return {};
            },
            [&](const PagedDmlResult&) -> Result<void> {
                for (auto& row : incoming) {
                    const auto key = std::get<std::int64_t>(row.values.values[column]);
                    if (staged.contains(key)) {
                        return failure_with_optional_text(ErrorCode::constraint, "duplicate PRIMARY KEY");
                    }
                    auto existing = lookup(key);
                    if (!existing) {
                        return std::unexpected(std::move(existing.error()));
                    }
                    if (*existing) {
                        return failure_with_optional_text(ErrorCode::constraint, "duplicate PRIMARY KEY");
                    }
                    staged.emplace(key, SparseKeyEdit{original_id(key, std::nullopt), std::move(row)});
                }
                return {};
            });
        if (!appended) {
            return std::unexpected(std::move(appended.error()));
        }
        result = std::move(*appended);
    } else if (update) {
        auto changed = prepare_paged_point_update(source, *update, parameters, probe,
                                                  base_count == descriptor.row_id_high_water);
        if (!changed) {
            return std::unexpected(std::move(changed.error()));
        }
        const auto stage_replacement = [&](PagedWriteRow&& row) {
            const auto key = std::get<std::int64_t>(row.values.values[column]);
            staged.emplace(key, SparseKeyEdit{original_id(key, row.id), std::move(row)});
            ++result.affected_rows;
        };
        if (*changed) {
            if ((**changed).row) {
                stage_replacement(std::move(*(**changed).row));
            }
        } else {
            auto range =
                prepare_paged_range_update(source, *update, parameters, probe, kMaxSparseKeys - prior_keys);
            if (!range) {
                return std::unexpected(std::move(range.error()));
            }
            if (!*range) {
                return std::nullopt;
            }
            for (auto& row : (**range).rows) {
                stage_replacement(std::move(row));
            }
        }
    } else if (erase) {
        auto removed = prepare_paged_point_delete(source, *erase, parameters, probe);
        if (!removed) {
            return std::unexpected(std::move(removed.error()));
        }
        if (!*removed) {
            return std::nullopt;
        }
        if ((**removed).row) {
            const auto& row = *(**removed).row;
            const auto key = std::get<std::int64_t>(row.values.values[column]);
            staged.emplace(key, SparseKeyEdit{original_id(key, row.id), std::nullopt});
            --result.rows;
            result.row_bytes -= width * kCatalogBigintCellBytes;
            result.affected_rows = 1;
        }
    } else {
        return std::nullopt;
    }
    const auto extent = mutation_footprint(result, *header, width);
    if (!extent) {
        return std::unexpected(std::move(extent.error()));
    }
    if (auto admitted = admit_catalog(base, changes, std::pair{std::string_view{schema.table_name}, *extent});
        !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }

    std::unique_ptr<PrivateTable> candidate;
    if (!previous) {
        candidate = std::make_unique<PrivateTable>(schema, source.storage, false);
        candidate->physical_segment = source.consolidated_bigint_segment;
        candidate->edits.emplace(
            SparseWriteSet{file, epoch, base_count, descriptor.row_id_high_water, source.rows, {}});
        previous = candidate.get();
    }
    previous->edits->accept(staged, result.rows);
    previous->row_bytes = result.row_bytes;
    previous->footprint = *extent;
    previous->consolidated_rows = result.base_rows;
    previous->row_id_high_water = result.row_id_high_water;
    previous->reconstructed.reset();
    previous->reconstructed_keys.reset();
    refresh_sparse_point(*previous);
    if (candidate) {
        changes.emplace(schema.table_name, std::move(candidate));
    }
    QueryResult query;
    query.affected_rows = result.affected_rows;
    return query;
}

[[nodiscard]] bool dependencies_match(const Checkpoint& original, const Checkpoint& latest,
                                      const std::set<std::string, std::less<>>& observed) noexcept {
    for (const auto& name : observed) {
        const auto old = original.find(name);
        const auto now = latest.find(name);
        if (old.has_value() != now.has_value()) {
            return false;
        }
        if (old) {
            const auto& before = original.metadata.tables[*old].table;
            const auto& after = latest.metadata.tables[*now].table;
            if (before.table_id != after.table_id || before.revision != after.revision ||
                before.schema_version != after.schema_version) {
                return false;
            }
        }
    }
    return true;
}

/// Transfer exact prefix counts and the writer's deterministic TableId assignments before arm.
[[nodiscard]] PagedCatalogExtent successor_extent(const Checkpoint& base, const Changes& changes,
                                                  const paged::Anchor& target) {
    PagedCatalogExtent result{target, kCatalogEnvelopeBytes, 0, {}};
    result.tables.reserve(kMaxTables);
    auto high_water = base.metadata.table_id_high_water;
    auto add_table = [&](std::uint64_t id, std::size_t rows, Footprint footprint) {
        assert(footprint.cells <= kMaxCells - result.cells &&
               footprint.bytes <= kMaxCatalogBytes - result.bytes);
        result.cells += footprint.cells;
        result.bytes += footprint.bytes;
        result.tables.push_back({id, rows, result.cells, result.bytes});
    };
    std::size_t index = 0;
    for (const auto& [name, table] : changes) {
        while (index < base.metadata.tables.size() && base.metadata.tables[index].name < name) {
            add_table(base.metadata.tables[index].table_id, base.extent.tables[index].rows,
                      base.footprint(index));
            ++index;
        }
        const auto id = index < base.metadata.tables.size() && base.metadata.tables[index].name == name
                            ? base.metadata.tables[index++].table_id
                            : ++high_water;
        add_table(id, table->size(), table->footprint);
    }
    while (index < base.metadata.tables.size()) {
        add_table(base.metadata.tables[index].table_id, base.extent.tables[index].rows,
                  base.footprint(index));
        ++index;
    }
    return result;
}

} // namespace

struct PagedWorkingCatalog::State {
    const paged::File& file;
    std::shared_ptr<const paged::RootEpoch> epoch;
    std::shared_ptr<const Checkpoint> base;
    Changes changes;
};

PagedWorkingCatalog::PagedWorkingCatalog(std::unique_ptr<State> state) noexcept : state_(std::move(state)) {
    assert(state_);
}

PagedWorkingCatalog::~PagedWorkingCatalog() = default;

Result<std::shared_ptr<PagedWorkingCatalog>>
PagedWorkingCatalog::open(const paged::File& file, std::shared_ptr<const paged::RootEpoch> epoch,
                          const PagedCatalogExtent* checked, PagedCheckpointCache* cache) try {
    if (!epoch || !file.owns_epoch(*epoch)) {
        return bad_geometry();
    }
    auto base = read_checkpoint(file, epoch, checked, cache);
    if (!base) {
        return std::unexpected(std::move(base.error()));
    }
    auto state = std::make_unique<State>(file, std::move(epoch), std::move(*base), Changes{});
    return std::make_shared<PagedWorkingCatalog>(std::move(state));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<QueryResult> PagedWorkingCatalog::stage(const sql::Statement& statement,
                                               std::span<const Value> parameters,
                                               PagedTableBindingCache& bindings) try {
    if (std::holds_alternative<sql::Select>(statement)) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "paged mutation requires a write");
    }
    const auto& name = std::visit([](const auto& ast) -> const std::string& { return ast.table; }, statement);
    const auto earlier = state_->changes.find(name);
    const auto& base = *state_->base;
    const auto original = base.find(name);
    auto* previous = earlier == state_->changes.end() ? nullptr : earlier->second.get();
    if (const auto* create = std::get_if<sql::CreateTable>(&statement)) {
        const auto new_tables = static_cast<std::size_t>(
            std::ranges::count_if(state_->changes, [](const auto& entry) { return entry.second->created; }));
        const auto prepared = prepare_paged_create(
            *create, parameters, base.metadata.tables.size() + new_tables, previous || original.has_value());
        if (!prepared) {
            return std::unexpected(prepared.error());
        }
        assert(prepared->canonical_catalog_extent &&
               *prepared->canonical_catalog_extent >= kCatalogEnvelopeBytes);
        auto table = std::make_unique<PrivateTable>(
            paged::SchemaDefinition{name, create->columns, create->primary_key_columns}, create->storage,
            true);
        table->footprint.bytes = *prepared->canonical_catalog_extent - kCatalogEnvelopeBytes;
        if (auto admitted =
                admit_catalog(base, state_->changes, std::pair{std::string_view{name}, table->footprint});
            !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        state_->changes.emplace(name, std::move(table));
        return QueryResult{};
    }
    if (!previous && !original) {
        if (auto admitted = validate_select_parameters(parameters); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        return std::unexpected(Error{ErrorCode::invalid_argument, "unknown table: " + name});
    }
    if (const auto* insert = std::get_if<sql::Insert>(&statement);
        insert && previous && !previous->sparse && !previous->edits &&
        insert->rows.size() <= std::numeric_limits<std::uint64_t>::max() - previous->row_id_high_water) {
        return extend_private_table(base, state_->changes, *previous, *insert, parameters);
    }

    std::optional<PagedTableCursor> cursor;
    const auto* descriptor = original ? &base.metadata.tables[*original].table : nullptr;
    if (!previous) {
        auto bound = PagedTableCursor::open(state_->epoch, name, state_->file, {}, &bindings);
        if (!bound) {
            return std::unexpected(std::move(bound.error()));
        }
        cursor.emplace(std::move(*bound));
    }
    const PagedDmlTable source{
        previous ? previous->schema : cursor->schema(),
        previous ? previous->storage : descriptor->requested_layout,
        previous ? previous->size() : base.extent.tables[*original].rows,
        previous ? previous->consolidated_rows : static_cast<std::size_t>(descriptor->consolidated_rows),
        previous ? previous->row_id_high_water : descriptor->row_id_high_water,
        previous ? previous->physical_segment : !descriptor->segment_manifest.is_null(),
    };
    if (original && (!previous || previous->edits)) {
        auto sparse =
            try_stage_sparse_write(state_->file, state_->epoch, base, *original, state_->changes, previous,
                                   source, *descriptor, cursor, bindings, statement, parameters);
        if (!sparse) {
            return std::unexpected(std::move(sparse.error()));
        }
        if (*sparse) {
            auto& accepted = *state_->changes.find(name)->second;
            if (!accepted.sparse_witness) {
                accepted.sparse_witness.emplace(
                    PagedSparseWriteWitness{state_->epoch, *descriptor, base.extent.tables[*original].rows});
            }
            return std::move(**sparse);
        }
    }
    auto candidate =
        std::make_unique<PrivateTable>(source.schema, source.storage, previous && previous->created);
    std::size_t ordinal = 0;
    const auto next = [&]() -> Result<std::optional<PagedWriteRow>> {
        if (previous) {
            if (ordinal == previous->size()) {
                return std::nullopt;
            }
            auto row = previous->read(ordinal++);
            if (!row) {
                return std::unexpected(std::move(row.error()));
            }
            return std::optional{std::move(*row)};
        }
        auto row = cursor->next();
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        if (!*row) {
            return std::nullopt;
        }
        return std::optional{PagedWriteRow{cursor->last_row_id(), std::move(**row)}};
    };
    KeyProof keys;
    auto transformed = transform_paged_dml(
        source, statement, parameters, next,
        [&](std::uint64_t id, const Row& values) { return candidate->rows.append(id, values); },
        [&](const PagedDmlResult&) -> Result<void> {
            auto result = verify_private_keys(*candidate);
            if (!result) {
                return std::unexpected(std::move(result.error()));
            }
            keys = std::move(*result);
            return {};
        });
    if (!transformed) {
        return std::unexpected(std::move(transformed.error()));
    }
    if (candidate->rows.size() != transformed->rows ||
        candidate->rows.last_row_id() > transformed->row_id_high_water) {
        return bad_geometry();
    }
    const auto header =
        measure_catalog_table_header(name, source.schema.columns, source.schema.primary_key_columns);
    if (!header) {
        return std::unexpected(header.error());
    }
    const auto extent = mutation_footprint(*transformed, *header, source.schema.columns.size());
    if (!extent) {
        return std::unexpected(extent.error());
    }
    if (auto admitted = admit_catalog(base, state_->changes, std::pair{std::string_view{name}, *extent});
        !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    install_witnesses(*candidate, *transformed, *extent, std::move(keys));
    candidate->physical_segment = source.consolidated_bigint_segment && transformed->base_rows != 0;
    if (transformed->affected_rows == 0 && transformed->base_rows == source.base_rows) {
        candidate->point = previous
                               ? previous->point
                               : std::optional{PagedPointWrite{PagedPointWrite::Kind::unchanged, {}, 0, 0}};
    } else if (!previous && transformed->point) {
        const auto kind = std::holds_alternative<sql::Update>(statement) ? PagedPointWrite::Kind::update
                                                                         : PagedPointWrite::Kind::erase;
        auto& point = *transformed->point;
        candidate->point = PagedPointWrite{kind, std::move(point.key), point.row_id, point.ordinal};
    } else if (!previous && source.rows != 0 && source.base_rows == 0 && candidate->encounter_keys) {
        if (const auto* insert = std::get_if<sql::Insert>(&statement); insert && insert->rows.size() == 1) {
            const auto& columns = source.schema.columns;
            const auto key = std::ranges::find(columns, true, &Column::primary_key);
            if (columns.size() <= kMaxPagedPrimaryPointColumns && source.schema.primary_key_columns.empty() &&
                key != columns.end() && key->type == SqlType::bigint &&
                std::ranges::all_of(columns, ColumnSegment::stores_dense_bigints)) {
                auto added = candidate->rows.read(source.rows);
                if (!added) {
                    return std::unexpected(std::move(added.error()));
                }
                const auto key_column = static_cast<std::size_t>(key - columns.begin());
                candidate->point = PagedPointWrite{PagedPointWrite::Kind::insert,
                                                   std::get<std::int64_t>(added->values.values[key_column]),
                                                   added->id, source.rows};
            }
        }
    }
    state_->changes.insert_or_assign(name, std::move(candidate));
    QueryResult result;
    result.affected_rows = transformed->affected_rows;
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<void> PagedWorkingCatalog::stage_consolidation(std::set<std::string, std::less<>>& observed) try {
    assert(state_->changes.empty());
    const auto& base = *state_->base;
    for (std::size_t index = 0; index < base.metadata.tables.size(); ++index) {
        const auto& table = base.metadata.tables[index];
        const auto rows = base.extent.tables[index].rows;
        if (table.table.requested_layout == StorageMode::row || table.table.consolidated_rows == rows) {
            continue;
        }
        auto cursor = PagedTableCursor::open(state_->epoch, table.name, state_->file);
        if (!cursor) {
            return std::unexpected(std::move(cursor.error()));
        }
        auto candidate =
            std::make_unique<PrivateTable>(cursor->schema(), table.table.requested_layout, false);
        candidate->footprint = base.footprint(index);
        candidate->row_id_high_water = table.table.row_id_high_water;
        candidate->consolidated_rows = rows;
        if (state_->file.owns_epoch_owner(state_->epoch) && base.extent.anchor == state_->epoch->anchor() &&
            retains_row_placement(table.table, rows, candidate->schema.columns)) {
            candidate->retained_placement.emplace(PagedRetainedPlacement{state_->epoch, table.table, rows});
            candidate->sparse.emplace(SparseRows{state_->file, state_->epoch, rows});
        } else {
            const auto dense =
                cursor->supports_projected_bigints(PagedTableCursor::BigintProjection::include_row_records) &&
                candidate->schema.columns.size() <= paged::kMaxInlineBigintRowColumns;
            const auto append = [&](std::uint64_t id, const Row& row) {
                return candidate->rows.append(id, row);
            };
            auto copied = dense ? stage_dense_cursor(*cursor, rows, candidate->rows)
                                : stage_cursor(*cursor, rows, append);
            if (!copied) {
                return copied;
            }
            auto keys = verify_private_keys(*candidate);
            if (!keys) {
                return std::unexpected(std::move(keys.error()));
            }
            candidate->encounter_keys = keys->encounter;
            candidate->key_order = std::move(keys->ordered);
        }
        observed.insert(table.name);
        state_->changes.emplace(table.name, std::move(candidate));
    }
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

std::optional<PagedSelectTable> PagedWorkingCatalog::select_table(std::string_view name) const {
    const auto found = state_->changes.find(name);
    if (found == state_->changes.end()) {
        return std::nullopt;
    }
    const auto& table = *found->second;
    return PagedSelectTable{table.schema.columns, table.size(), &table,
                            [](const void* owner, std::size_t ordinal) -> Result<Row> {
                                const auto* source = static_cast<const PrivateTable*>(owner);
                                return source->read(ordinal).transform(
                                    [](PagedWriteRow&& row) { return std::move(row.values); });
                            }};
}

bool PagedWorkingCatalog::empty() const noexcept {
    return state_->changes.empty();
}

Result<PreparedPagedWrite>
PagedWorkingCatalog::plan_commit(const paged::RootEpoch& latest,
                                 const std::set<std::string, std::less<>>& observed,
                                 const PagedCatalogExtent* checked, PagedCheckpointCache* cache) const try {
    const auto& owner = state_->file.published_epoch_for_writer();
    if (owner.get() != &latest || state_->changes.empty()) {
        return bad_geometry();
    }
    std::shared_ptr<const Checkpoint> rebased;
    if (latest.anchor() != state_->epoch->anchor()) {
        auto base = read_checkpoint(state_->file, owner, checked, cache);
        if (!base) {
            return std::unexpected(base.error());
        }
        if (!dependencies_match(*state_->base, **base, observed)) {
            return failure_with_optional_text(ErrorCode::conflict,
                                              "observed table changed; transaction rolled back");
        }
        if (auto admitted = admit_catalog(**base, state_->changes); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        rebased = std::move(*base);
    }
    std::vector<PagedTableWrite> writes;
    writes.reserve(state_->changes.size());
    std::vector<PagedSparseUpdatedRow> batch_updates;
    for (const auto& [name, table] : state_->changes) {
        const auto* source = table.get();
        std::function<Result<PagedWriteRow>(std::size_t)> read;
        std::function<Result<std::size_t>(std::size_t)> key;
        if ((source->sparse || source->edits) && !source->retained_placement) {
            read = [source](std::size_t row) { return source->read(row); };
        }
        if (!source->retained_placement) {
            key = [source](std::size_t sorted) { return source->key_ordinal(sorted); };
        }
        if (state_->changes.size() == 1 && source->edits && !source->point && !source->edits->keys.empty() &&
            source->edits->keys.size() <= kMaxSparseUpdateBatch &&
            source->row_id_high_water == source->edits->base_high_water &&
            source->size() == source->edits->base_count &&
            std::ranges::all_of(source->edits->keys, [](const auto& entry) {
                const auto& edit = entry.second;
                return edit.original && edit.current && *edit.original == edit.current->id;
            })) {
            batch_updates.reserve(source->edits->keys.size());
            for (const auto& [primary_key, edit] : source->edits->keys) {
                batch_updates.push_back({primary_key, edit.current->id, std::cref(edit.current->values)});
            }
            std::ranges::sort(batch_updates, {}, &PagedSparseUpdatedRow::row_id);
        }
        writes.push_back({name, source->schema.columns, source->schema.primary_key_columns, source->storage,
                          source->row_id_high_water, source->consolidated_rows, source->size(),
                          std::move(read), std::move(key), source->point,
                          source->sparse || source->edits ? nullptr : &source->rows,
                          source->retained_placement ? &*source->retained_placement : nullptr,
                          source->sparse_witness ? &*source->sparse_witness : nullptr, batch_updates});
    }
    auto plan = plan_paged_table_replacements(state_->file, latest, writes);
    if (!plan) {
        return std::unexpected(std::move(plan.error()));
    }
    auto extent = successor_extent(rebased ? *rebased : *state_->base, state_->changes, plan->target());
    return PreparedPagedWrite{std::move(*plan), std::move(extent)};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore::detail
