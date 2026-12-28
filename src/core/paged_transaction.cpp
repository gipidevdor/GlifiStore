// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/paged_transaction.hpp"

#include "catalog/catalog_validation.hpp"
#include "catalog/paged_primary_read.hpp"
#include "execution/paged_create.hpp"
#include "glifistore/core/codec.hpp"
#include "storage/paged/epochs.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/row_cursor.hpp"
#include "storage/paged/row_values.hpp"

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
#include <variant>
#include <vector>

namespace glifistore::detail {

struct PagedCatalogCheckpoint {
    struct Footprint {
        std::size_t cells;
        std::size_t bytes;
    };

    PagedCatalogMetadata metadata;
    PagedCatalogExtent extent;
    bool independently_measured;
    std::uint64_t measured_pages;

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

/// A checked full logical prefix may contain point replacements that retain the old manifest.
/// Inspect only live locations. Ordinary staging validates the row values of a dirty table.
[[nodiscard]] Result<bool> has_column_overlay(const paged::File& file,
                                              const std::shared_ptr<const paged::RootEpoch>& epoch,
                                              const paged::TableDescriptor& table, std::size_t rows) {
    const auto admit = [](paged::PageRef, std::size_t) -> Result<void> { return {}; };
    auto directory = paged::RowDirectoryCursor::open_native(epoch, table, file, admit,
                                                            {.max_row_visits = table.row_id_high_water});
    if (!directory) {
        return std::unexpected(std::move(directory.error()));
    }
    for (std::size_t seen = 0;; ++seen) {
        const auto next = directory->next();
        if (!next) {
            return std::unexpected(next.error());
        }
        if (!*next) {
            if (seen != rows) {
                return bad_geometry();
            }
            return false;
        }
        if (seen == rows) {
            return bad_geometry();
        }
        if (std::holds_alternative<paged::RowRecordLocation>((**next).location)) {
            return true;
        }
    }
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
        if (!table.compound_key || extent.ordered_composite_keys || !table.table.primary_index.is_null()) {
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
                                         a.ordered_composite_keys == b.ordered_composite_keys &&
                                         a.ranked_directory == b.ranked_directory;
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

[[nodiscard]] bool matches_checkpoint(const PagedCheckpointCache& slot,
                                      const std::shared_ptr<const paged::RootEpoch>& epoch,
                                      const PagedCatalogExtent* checked) noexcept {
    if (!slot.value || slot.epoch.lock().get() != epoch.get() || slot.epoch.owner_before(epoch) ||
        epoch.owner_before(slot.epoch)) {
        return false;
    }
    return checked && checked->anchor == epoch->anchor()
               ? same_checkpoint_extent(slot.value->extent, *checked)
               : slot.independently_measured;
}

[[nodiscard]] Result<std::shared_ptr<const Checkpoint>>
read_checkpoint(const paged::File& file, const std::shared_ptr<const paged::RootEpoch>& epoch,
                const PagedCatalogExtent* checked, PagedCheckpointCache* cache) {
    const bool reusable = checked && checked->anchor == epoch->anchor();
    const bool may_retain = cache && file.owns_epoch_owner(epoch);
    if (may_retain && matches_checkpoint(*cache, epoch, checked)) {
        if (auto healthy = file.anchor(); !healthy) {
            return std::unexpected(std::move(healthy.error()));
        }
        return cache->value;
    }
    // The full independent census still checks every descriptor before reaching its rows.
    // Preserve ordinary admission for supplied accounting, where that census does not run.
    auto metadata = [&]() -> Result<PagedCatalogMetadata> {
        if (may_retain && !reusable) {
            if (auto opened = cache->take_open_inventory(epoch)) {
                if (auto healthy = file.anchor(); !healthy) {
                    return std::unexpected(std::move(healthy.error()));
                }
                return std::move(*opened);
            }
        }
        return read_paged_catalog_metadata(file, *epoch, {.schema_bytes = kMaxCatalogBytes});
    }();
    if (!metadata) {
        return std::unexpected(std::move(metadata.error()));
    }
    std::uint64_t measured_pages = 0;
    auto extent = reusable ? Result<PagedCatalogExtent>{*checked}
                           : measure_paged_catalog(file, *epoch, std::numeric_limits<std::uint64_t>::max(),
                                                   &measured_pages);
    if (!extent) {
        return std::unexpected(std::move(extent.error()));
    }
    if (!std::ranges::equal(extent->tables, metadata->tables, {}, &PagedCatalogTableExtent::table_id,
                            &PagedCatalogTableReference::table_id)) {
        return bad_geometry();
    }
    Checkpoint result{std::move(*metadata), std::move(*extent), !reusable, measured_pages};
    if (!reusable) {
        if (auto keys = verify_compound_keys(file, epoch, result); !keys) {
            return std::unexpected(std::move(keys.error()));
        }
    }
    auto owner = std::make_shared<const Checkpoint>(std::move(result));
    if (may_retain && checkpoint_fits_cache(owner->metadata)) {
        cache->discard_open_inventory();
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

/// A checked successful private-input bound translates to the base before own erasures.
[[nodiscard]] constexpr std::size_t base_cardinality_ceiling(std::size_t private_ceiling,
                                                             std::size_t erased_before) noexcept {
    assert(private_ceiling <= kMaxRows);
    return private_ceiling + std::min(erased_before, kMaxRows - private_ceiling);
}

static_assert(base_cardinality_ceiling(0, 0) == 0);
static_assert(base_cardinality_ceiling(kMaxRows - 3, 2) == kMaxRows - 1);
static_assert(base_cardinality_ceiling(kMaxRows - 3, 4) == kMaxRows);
static_assert(base_cardinality_ceiling(kMaxRows, kMaxRows) == kMaxRows);

struct SparseKeyEdit {
    std::optional<std::uint64_t> original;
    std::optional<PagedWriteRow> current;
    std::optional<std::size_t> original_rank{};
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

    [[nodiscard]] std::optional<std::size_t>
    ordinal(std::uint64_t id, std::optional<std::size_t> base_rank = {}) const noexcept {
        if (id == 0 || (id <= base_high_water && base_count != base_high_water && !base_rank)) {
            return std::nullopt;
        }
        std::size_t before = id > base_high_water            ? base_count
                             : base_count == base_high_water ? static_cast<std::size_t>(id - 1)
                                                             : *base_rank;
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
    std::optional<PagedPairMutationWitness> pair_witness;
    /// Intersection of the successful primary-predicate statements' work allowances.
    std::optional<std::size_t> rebase_rows;
    /// Bounded ordered absences under the original immutable key domain.
    std::vector<std::int64_t> rebase_absent;
    std::optional<PagedRetainedPlacement> retained_placement;
    std::optional<PagedLayoutRevisionWitness> layout_revision;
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
    const auto* pair = pair_witness && pair_witness->bounded_source() ? &*pair_witness : nullptr;
    if (ordinal >= size() || (!retained_placement && !pair)) {
        return bad_geometry();
    }
    if (!reconstructed) {
        auto cursor = PagedTableCursor::open(sparse->epoch, schema.table_name, sparse->file);
        if (!cursor) {
            return std::unexpected(std::move(cursor.error()));
        }
        auto candidate = std::make_unique<PagedTableBuffer>(schema.columns.size());
        bool matched = false;
        const auto append = [&](std::uint64_t id, const Row& row) -> Result<void> {
            if (pair && id == pair->row_id()) {
                const auto& ordinals = schema.primary_key_columns;
                if (ordinals.size() != 2 || ordinals[0] >= row.values.size() ||
                    ordinals[1] >= row.values.size()) {
                    return bad_geometry();
                }
                const auto* first = std::get_if<std::int64_t>(&row.values[ordinals[0]]);
                const auto* second = std::get_if<std::int64_t>(&row.values[ordinals[1]]);
                if (matched || !first || !second || paged::BigintPairKey{*first, *second} != pair->key()) {
                    return bad_geometry();
                }
                matched = true;
                const auto* replacement = pair->prepared_row();
                if (replacement && replacement->id != id) {
                    return bad_geometry();
                }
                return replacement ? candidate->append(id, replacement->values) : Result<void>{};
            }
            return candidate->append(id, row);
        };
        if (auto copied = stage_cursor(*cursor, pair ? pair->rows() : size(), append); !copied) {
            return std::unexpected(std::move(copied.error()));
        }
        if ((pair && matched != (pair->row_id() != 0)) || candidate->size() != size()) {
            return bad_geometry();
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

/// A successful bind resolves each target by exact column name. An untouched ordered
/// primary tuple survives a payload edit or a stable deletion without a private spool replay.
[[nodiscard]] bool preserves_encounter_keys(const paged::SchemaDefinition& schema,
                                            const sql::Statement& statement, std::uint64_t affected) {
    if (std::holds_alternative<sql::Delete>(statement)) {
        return true;
    }
    const auto* update = std::get_if<sql::Update>(&statement);
    if (!update) {
        return false;
    }
    if (affected == 0) {
        return true;
    }
    const auto& key = schema.primary_key_columns;
    if (key.empty() || key.size() > 2) {
        return false;
    }
    return std::ranges::none_of(update->assignments, [&](const sql::Assignment& assignment) {
        return std::ranges::any_of(key, [&](std::size_t column) {
            return column >= schema.columns.size() || schema.columns[column].name == assignment.column;
        });
    });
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
    const auto pair = paged::bigint_pair_index_binding(1, 1, schema.columns, schema.primary_key_columns);
    if ((unary || pair) && !proof.encounter) {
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

struct PreparedPairWrite {
    PagedPairPointMutation mutation;
    std::size_t live_rows;
    std::size_t row_bytes;
    Footprint extent;
};

/// A checked full predecessor can settle one pair mutation without a materialized private table.
[[nodiscard]] Result<std::optional<PreparedPairWrite>>
prepare_verified_pair_write(const paged::File& file, const std::shared_ptr<const paged::RootEpoch>& epoch,
                            const Checkpoint& base, std::size_t table, const PagedDmlTable& source,
                            const paged::TableDescriptor& descriptor, const PagedTableCursor& cursor,
                            const sql::Statement& statement, std::span<const Value> parameters) {
    const auto* update = std::get_if<sql::Update>(&statement);
    const auto* erase = std::get_if<sql::Delete>(&statement);
    const auto width = source.schema.columns.size();
    if ((!update && !erase) || source.base_rows != 0 || source.physical_segment || source.rows == 0 ||
        source.rows > kMaxRows || width == 0 || width > kMaxPagedPrimaryPointColumns ||
        source.rows > kMaxCells / width || source.schema.primary_key_columns.size() != 2 ||
        descriptor.primary_index.is_null() || !file.owns_epoch_owner(epoch) ||
        base.extent.anchor != epoch->anchor() ||
        (!base.independently_measured && !cursor.has_checked_pair_relation(descriptor, source.rows))) {
        return std::nullopt;
    }
    const auto footprint = base.footprint(table);
    const auto header = measure_catalog_table_header(source.schema.table_name, source.schema.columns,
                                                     source.schema.primary_key_columns);
    const auto row_extent = width * kCatalogBigintCellBytes;
    const auto row_bytes = source.rows * row_extent;
    if (!header || footprint.cells != source.rows * width || footprint.bytes < *header ||
        footprint.bytes - *header != row_bytes) {
        return std::nullopt;
    }
    auto allowance = kSqlMutationPointReadLimits.max_page_reads;
    const PagedCatalogPageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                            std::span<std::byte> bytes) -> Result<void> {
        if (allowance == 0) {
            return paged::page_error(ErrorCode::limit, "paged pair mutation read budget exhausted");
        }
        --allowance;
        return file.read_snapshot_page(*epoch, ref, kind, bytes);
    };
    const PagedDmlPairProbe probe = [&](paged::BigintPairKey key) -> Result<std::optional<PagedWriteRow>> {
        PagedPrimaryLocation location;
        auto found = read_bound_paged_pair_row(epoch->anchor(), descriptor, source.schema, key, read,
                                               row_extent, &location);
        if (!found) {
            return std::unexpected(std::move(found.error()));
        }
        if (!*found) {
            return std::nullopt;
        }
        if (location.row_id == 0 || location.row_version == 0 || location.segment) {
            return bad_geometry();
        }
        return PagedWriteRow{location.row_id, std::move(**found)};
    };
    auto mutation = prepare_paged_pair_point_mutation(source, statement, parameters, probe);
    if (!mutation) {
        return std::unexpected(std::move(mutation.error()));
    }
    if (!*mutation) {
        return std::nullopt;
    }
    const auto removed = erase && (**mutation).row_id != 0;
    const auto count = source.rows - static_cast<std::size_t>(removed);
    const auto bytes = row_bytes - (removed ? row_extent : 0);
    return PreparedPairWrite{std::move(**mutation), count, bytes, {count * width, *header + bytes}};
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
                                                       std::span<const Value> parameters,
                                                       const QueryResult* selected) {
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
        },
        selected);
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
        const auto unchanged_high_water = table.row_id_high_water == edits.base_high_water;
        const auto single_new_id = table.row_id_high_water > edits.base_high_water &&
                                   table.row_id_high_water - edits.base_high_water == 1;
        if (!edit.original && edit.current && single_new_id && edit.current->id == table.row_id_high_water) {
            table.point =
                PagedPointWrite{PagedPointWrite::Kind::insert, key, edit.current->id, table.size() - 1};
        } else if (edit.original && !edit.current && unchanged_high_water) {
            // Erasure binds the original key/RowId. Its successor has no row at that ordinal.
            table.point = PagedPointWrite{PagedPointWrite::Kind::erase, key, *edit.original, 0};
        } else if (edit.original && edit.current && *edit.original == edit.current->id &&
                   unchanged_high_water) {
            if (const auto rank = edits.ordinal(edit.current->id, edit.original_rank)) {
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
                       const sql::Statement& statement, std::span<const Value> parameters,
                       bool* bounded_primary_write, const QueryResult* selected) {
    const auto& schema = source.schema;
    const auto width = schema.columns.size();
    constexpr auto bound_schema_bytes =
        (1 + kMaxPagedPrimaryPointColumns) * paged::kMaxSchemaNameBytes + paged::kPageBytes;
    static_assert(bound_schema_bytes <= kSqlMutationPointReadLimits.schema_bytes);
    const auto primary = std::ranges::find(schema.columns, true, &Column::primary_key);
    const auto text_payload = paged_inline_text_payload(source);
    if (!file.owns_epoch_owner(epoch) || base.extent.anchor != epoch->anchor() ||
        (previous && !previous->edits) || width == 0 || width > kMaxPagedPrimaryPointColumns ||
        primary == schema.columns.end() || !schema.primary_key_columns.empty() ||
        (!text_payload && !std::ranges::all_of(schema.columns, ColumnSegment::stores_dense_bigints)) ||
        source.rows > kMaxRows || source.rows > source.row_id_high_water) {
        return std::nullopt;
    }
    const auto* insert = std::get_if<sql::Insert>(&statement);
    const auto* update = std::get_if<sql::Update>(&statement);
    const auto* erase = std::get_if<sql::Delete>(&statement);
    const auto* prior = previous ? &*previous->edits : nullptr;
    const auto base_count = base.extent.tables[original].rows;
    const bool ranked = !descriptor.row_directory.is_null() &&
                        base.extent.tables[original].ranked_directory == descriptor.row_directory;
    const bool exact_rank = base_count == descriptor.row_id_high_water || ranked;
    const auto prior_keys = prior ? prior->keys.size() : 0;
    if (text_payload && (!update || !exact_rank || !descriptor.segment_manifest.is_null())) {
        return std::nullopt;
    }
    const auto additional = insert ? insert_row_count(*insert, selected) : std::size_t{1};
    if (additional > kMaxSparseKeys - prior_keys ||
        (insert && additional > std::numeric_limits<std::uint64_t>::max() - source.row_id_high_water) ||
        ((insert || update) && !descriptor.segment_manifest.is_null() &&
         base_count != descriptor.row_id_high_water) ||
        (erase && source.base_rows != 0)) {
        return std::nullopt;
    }
    const auto column = static_cast<std::size_t>(primary - schema.columns.begin());
    const auto footprint = previous ? previous->footprint : base.footprint(original);
    const auto header =
        measure_catalog_table_header(schema.table_name, schema.columns, schema.primary_key_columns);
    if (!header) {
        return std::unexpected(std::move(header.error()));
    }
    if (footprint.cells != source.rows * width || footprint.bytes < *header) {
        return bad_geometry();
    }
    const auto row_bytes = footprint.bytes - *header;
    if (!text_payload && row_bytes != source.rows * width * kCatalogBigintCellBytes) {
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
    // At most the existing 64-key range or one point can supply a rank. The
    // physical base rank survives later private edits to the same identity.
    std::array<std::pair<std::uint64_t, std::size_t>, 64> ranks;
    std::size_t rank_count = 0;
    const auto base_rank = [&](std::uint64_t id) -> std::optional<std::size_t> {
        const auto active = std::span(ranks).first(rank_count);
        const auto known = std::ranges::find(active, id, &std::pair<std::uint64_t, std::size_t>::first);
        return known == active.end() ? std::nullopt : std::optional{known->second};
    };
    const auto rank_base_row = [&](std::uint64_t id) -> std::optional<std::size_t> {
        if (!ranked || !update || id > descriptor.row_id_high_water || rank_count == ranks.size()) {
            return std::nullopt;
        }
        if (const auto known = base_rank(id)) {
            return known;
        }
        paged::RowDirectoryRankLookup rank{base_count, descriptor.row_id_high_water};
        const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file.read_snapshot_page(*epoch, ref, kind, bytes);
        };
        auto entry = paged::lookup_row_directory(descriptor.row_directory, epoch->anchor().identity,
                                                 descriptor.table_id, id, read, &rank);
        if (!entry || !*entry || !rank.rank || *rank.rank >= base_count) {
            return std::nullopt;
        }
        const auto position = static_cast<std::size_t>(*rank.rank);
        ranks[rank_count++] = {id, position};
        return position;
    };
    std::array<std::int64_t, kMaxSparseUpdateBatch> missed_keys{};
    std::size_t missed_count = 0;
    bool missed_overflow = false;
    bool reached_predicate_key = false;
    // Replacing a required TEXT changes only its byte payload in canonical accounting.
    // The cell tag, length field and unchanged primary coordinate have constant extent.
    std::optional<std::size_t> old_text_bytes;
    const PagedDmlPrimaryProbe probe = [&](const Value& key) -> Result<std::optional<PagedDmlProbeRow>> {
        const auto coordinate = std::get<std::int64_t>(key);
        // A full payload batch can still replace one of its own private rows.
        if (text_payload && prior_keys >= kMaxSparseUpdateBatch && !previous_edit(coordinate)) {
            return std::nullopt;
        }
        auto found = lookup(coordinate);
        if (!found) {
            return std::unexpected(std::move(found.error()));
        }
        reached_predicate_key = true;
        if (!*found) {
            // A prior private erasure already retains the original hit. Its
            // private miss must never be recorded as absence in the base epoch.
            if ((update || erase) && !previous_edit(coordinate)) {
                if (missed_count == missed_keys.size()) {
                    missed_overflow = true;
                } else {
                    missed_keys[missed_count++] = coordinate;
                }
            }
            return std::nullopt;
        }
        if (text_payload) {
            const auto& cells = (**found).values.values;
            const auto* old =
                cells.size() == width ? std::get_if<std::string>(&cells[*text_payload]) : nullptr;
            if (!old || old->size() > paged::kInlineTextBytes) {
                return std::nullopt;
            }
            old_text_bytes = old->size();
        }
        const auto id = (**found).id;
        const auto physical_rank =
            base_count != descriptor.row_id_high_water ? rank_base_row(id) : std::nullopt;
        const auto rank = prior ? prior->ordinal(id, physical_rank)
                          : base_count == descriptor.row_id_high_water && id != 0 && id <= base_count
                              ? std::optional{static_cast<std::size_t>(id - 1)}
                              : physical_rank;
        return PagedDmlProbeRow{std::move(**found), rank};
    };
    const auto original_id = [&](std::int64_t key, std::optional<std::uint64_t> found) {
        const auto* edit = previous_edit(key);
        return edit ? edit->original : found;
    };

    SparseEdits staged;
    std::optional<std::size_t> rebase_rows;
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
            },
            {}, selected);
        if (!appended) {
            return std::unexpected(std::move(appended.error()));
        }
        result = std::move(*appended);
    } else if (update) {
        auto changed = prepare_paged_point_update(source, *update, parameters, probe, exact_rank);
        if (!changed) {
            return std::unexpected(std::move(changed.error()));
        }
        if (text_payload) {
            if (!*changed || !(**changed).row || !old_text_bytes) {
                // In particular, an index miss alone cannot prove absence in the directory.
                return std::nullopt;
            }
            const auto& values = (**changed).row->values.values;
            const auto* replacement = std::get_if<std::string>(&values[*text_payload]);
            if (!replacement || replacement->size() > paged::kInlineTextBytes) {
                return std::nullopt;
            }
            if (*old_text_bytes > row_bytes) {
                return bad_geometry();
            }
            const auto successor = core::checked_add(row_bytes - *old_text_bytes, replacement->size());
            if (!successor) {
                return std::unexpected(std::move(successor.error()));
            }
            result.row_bytes = *successor;
        }
        const auto stage_replacement = [&](PagedWriteRow&& row) {
            const auto key = std::get<std::int64_t>(row.values.values[column]);
            const auto original_row = original_id(key, row.id);
            const auto first_rank =
                original_row && *original_row == row.id ? base_rank(row.id) : std::nullopt;
            staged.emplace(key, SparseKeyEdit{original_row, std::move(row), first_rank});
            ++result.affected_rows;
        };
        if (*changed) {
            if ((**changed).row) {
                stage_replacement(std::move(*(**changed).row));
            }
            if (reached_predicate_key && !text_payload) {
                rebase_rows = (**changed).rebase_rows;
            }
        } else {
            auto range = prepare_paged_range_update(source, *update, parameters, probe,
                                                    kMaxSparseKeys - prior_keys, exact_rank);
            if (!range) {
                return std::unexpected(std::move(range.error()));
            }
            if (!*range) {
                return std::nullopt;
            }
            for (auto& row : (**range).rows) {
                stage_replacement(std::move(row));
            }
            if (reached_predicate_key) {
                rebase_rows = (**range).rebase_rows;
            }
        }
    } else if (erase) {
        auto removed = prepare_paged_point_delete(source, *erase, parameters, probe);
        if (!removed) {
            return std::unexpected(std::move(removed.error()));
        }
        const auto stage_erasure = [&](const PagedWriteRow& row) {
            const auto key = std::get<std::int64_t>(row.values.values[column]);
            staged.emplace(key, SparseKeyEdit{original_id(key, row.id), std::nullopt});
            --result.rows;
            result.row_bytes -= width * kCatalogBigintCellBytes;
            ++result.affected_rows;
        };
        if (*removed) {
            if ((**removed).row) {
                stage_erasure(*(**removed).row);
            }
        } else {
            auto range =
                prepare_paged_range_delete(source, *erase, parameters, probe, kMaxSparseKeys - prior_keys);
            if (!range) {
                return std::unexpected(std::move(range.error()));
            }
            if (!*range) {
                return std::nullopt;
            }
            for (const auto& row : **range) {
                stage_erasure(row);
            }
        }
        // The admitted equality/range DELETE only charges the fixed predicate
        // work (three or seven visits per row), within the maximum row limit.
        if (reached_predicate_key) {
            rebase_rows = kMaxRows;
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

    // Prepare all allocating absence metadata before accepting the staged edits.
    // On a bounded witness decline the successful statement keeps ordinary table validation.
    std::optional<std::vector<std::int64_t>> merged_absent;
    if (missed_overflow || (previous && !previous->rebase_rows) || source.rows > base_count) {
        rebase_rows.reset();
    }
    if (rebase_rows) {
        // The successful work bound describes the private statement input.
        // With only unchanged-key edits and erasures, its earlier deleted
        // originals translate that bound back to the transaction's base count.
        const auto erased_before = base_count - source.rows;
        *rebase_rows = base_cardinality_ceiling(*rebase_rows, erased_before);
    }
    if (rebase_rows && missed_count != 0) {
        try {
            merged_absent.emplace(previous ? previous->rebase_absent : std::vector<std::int64_t>{});
            const auto misses = std::span{missed_keys}.first(missed_count);
            merged_absent->insert(merged_absent->end(), misses.begin(), misses.end());
            std::ranges::sort(*merged_absent);
            const auto duplicates = std::ranges::unique(*merged_absent);
            merged_absent->erase(duplicates.begin(), duplicates.end());
            if (merged_absent->size() > kMaxSparseUpdateBatch) {
                rebase_rows.reset();
            }
        } catch (const std::bad_alloc&) {
            // This witness is optional. The ordinary checked table dependency
            // remains available and the logical statement has already succeeded.
            rebase_rows.reset();
        }
    }

    std::unique_ptr<PrivateTable> candidate;
    if (!previous) {
        candidate = std::make_unique<PrivateTable>(schema, source.storage, false);
        candidate->physical_segment = source.physical_segment;
        candidate->edits.emplace(
            SparseWriteSet{file, epoch, base_count, descriptor.row_id_high_water, source.rows, {}});
        previous = candidate.get();
    }
    previous->edits->accept(staged, result.rows);
    if (candidate) {
        previous->rebase_rows = rebase_rows;
    } else if (previous->rebase_rows && rebase_rows) {
        previous->rebase_rows = std::min(*previous->rebase_rows, *rebase_rows);
    } else {
        previous->rebase_rows.reset();
    }
    if (!previous->rebase_rows) {
        previous->rebase_absent.clear();
    } else if (merged_absent) {
        previous->rebase_absent = std::move(*merged_absent);
    }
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
    if (bounded_primary_write) {
        *bounded_primary_write = rebase_rows.has_value();
    }
    return query;
}

[[nodiscard]] bool dependencies_match(const Checkpoint& original, const Checkpoint& latest,
                                      const std::set<std::string, std::less<>>& observed,
                                      const Changes& changes) noexcept {
    for (const auto& name : observed) {
        const auto old = original.find(name);
        const auto now = latest.find(name);
        if (old.has_value() != now.has_value()) {
            return false;
        }
        if (old) {
            const auto& before = original.metadata.tables[*old].table;
            const auto& after = latest.metadata.tables[*now].table;
            const auto writes_table = changes.contains(name);
            if (before.table_id != after.table_id || before.schema_version != after.schema_version ||
                before.schema != after.schema ||
                (writes_table ? before != after
                              : (before.data_revision() != after.data_revision() ||
                                 before.row_id_high_water != after.row_id_high_water ||
                                 before.requested_layout != after.requested_layout ||
                                 original.extent.tables[*old].rows != latest.extent.tables[*now].rows))) {
                return false;
            }
        }
    }
    return true;
}

/// Count distinct predicate keys in a checked unchanged-key/erasure overlay.
[[nodiscard]] std::size_t rebase_key_count(const PrivateTable& source) noexcept {
    assert(source.edits);
    return source.edits->keys.size() + source.rebase_absent.size();
}

/// Check retained source, work, schema and extent before reading any optional row witnesses.
[[nodiscard]] bool exact_row_rebase_shape(const paged::File& file, const paged::RootEpoch& original,
                                          const PrivateTable& source, const Checkpoint& old,
                                          std::size_t old_index, const Checkpoint& current,
                                          std::size_t current_index) noexcept {
    const auto& before = old.metadata.tables[old_index].table;
    const auto& after = current.metadata.tables[current_index].table;
    const auto old_count = old.extent.tables[old_index].rows;
    const auto count = current.extent.tables[current_index].rows;
    const auto width = source.schema.columns.size();
    const auto old_extent = old.footprint(old_index);
    const auto extent = current.footprint(current_index);
    const bool same_data = before.data_revision() == after.data_revision();
    if (source.created || source.retained_placement || source.layout_revision || source.sparse ||
        !source.edits || !source.sparse_witness || !source.rebase_rows || source.edits->keys.empty() ||
        rebase_key_count(source) > kMaxSparseUpdateBatch || width == 0 ||
        width > kMaxPagedPrimaryPointColumns || !source.schema.primary_key_columns.empty() ||
        !std::ranges::all_of(source.schema.columns, ColumnSegment::stores_dense_bigints) ||
        old_count > *source.rebase_rows || count > *source.rebase_rows || *source.rebase_rows > kMaxRows ||
        source.edits->epoch.get() != &original || &source.edits->file != &file ||
        !file.owns_epoch_owner(source.edits->epoch) ||
        source.edits->base_high_water != before.row_id_high_water ||
        source.sparse_witness->epoch().get() != &original || source.sparse_witness->predecessor() != before ||
        source.sparse_witness->rows() != old_count || source.edits->base_count != old_count ||
        source.size() > old_count || source.row_id_high_water != before.row_id_high_water ||
        before.row_id_high_water > after.row_id_high_water || before.table_id != after.table_id ||
        before.schema_version != after.schema_version || before.schema != after.schema ||
        before.requested_layout != after.requested_layout || source.storage != after.requested_layout ||
        source.consolidated_rows != before.consolidated_rows || after.row_directory.is_null() ||
        after.primary_index.is_null() ||
        (same_data && (old_count != count || before.row_id_high_water != after.row_id_high_water)) ||
        (!same_data && (before.row_directory == after.row_directory ||
                        before.consolidated_rows != after.consolidated_rows ||
                        before.segment_manifest != after.segment_manifest)) ||
        old_extent.cells != old_count * width || extent.cells != count * width) {
        return false;
    }
    const auto erased = old_count - source.size();
    // A row-backed metadata-only placement can retain a nonempty consolidated
    // prefix. The bounded mixed writer cannot shorten either placement form.
    if (erased > count ||
        (erased != 0 && (before.consolidated_rows != 0 || after.consolidated_rows != 0 ||
                         !before.segment_manifest.is_null() || !after.segment_manifest.is_null()))) {
        return false;
    }
    std::size_t erased_edits = 0;
    for (const auto& [key, edit] : source.edits->keys) {
        if (!edit.original || (edit.current && *edit.original != edit.current->id)) {
            return false;
        }
        erased_edits += static_cast<std::size_t>(!edit.current);
    }
    if (erased_edits != erased) {
        return false;
    }
    // Both cell extents are bounded by the checked catalog and fixed-width schema.
    const auto old_bytes = old_extent.cells * kCatalogBigintCellBytes;
    const auto bytes = extent.cells * kCatalogBigintCellBytes;
    const auto successor_cells = source.size() * width;
    const auto successor_bytes = successor_cells * kCatalogBigintCellBytes;
    return source.footprint.cells == successor_cells && source.row_bytes == successor_bytes &&
           old_extent.bytes >= old_bytes && extent.bytes >= bytes &&
           source.footprint.bytes == old_extent.bytes - (old_bytes - successor_bytes) &&
           old_extent.bytes - old_bytes == extent.bytes - bytes &&
           std::ranges::all_of(source.rebase_absent,
                               [&](std::int64_t key) { return !source.edits->keys.contains(key); });
}

/// Validate original hits and absences after checking the exact rebase shape.
[[nodiscard]] Result<bool>
exact_row_dependencies_match(const paged::File& file, const paged::RootEpoch& original,
                             const paged::RootEpoch& latest, const PrivateTable& source,
                             const paged::TableDescriptor& before, const paged::TableDescriptor& after) {
    const bool same_data = before.data_revision() == after.data_revision();
    const PagedCatalogPageReader old_reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> bytes) {
        return file.read_snapshot_page(original, ref, kind, bytes);
    };
    const PagedCatalogPageReader new_reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> bytes) {
        return file.read_snapshot_page(latest, ref, kind, bytes);
    };
    for (const auto& [key, edit] : source.edits->keys) {
        assert(edit.original && (!edit.current || *edit.original == edit.current->id));
        PagedPrimaryReadWitness old_witness{};
        auto old = read_paged_primary_row(original.anchor(), original.roots(), source.schema.table_name,
                                          Value{key}, old_reader, kSqlMutationPointReadLimits, &old_witness);
        if (!old) {
            return std::unexpected(std::move(old.error()));
        }
        if (!*old || old_witness.table != before || old_witness.row_id != *edit.original) {
            return bad_geometry();
        }
        PagedPrimaryReadWitness new_witness{};
        auto now = read_paged_primary_row(latest.anchor(), latest.roots(), source.schema.table_name,
                                          Value{key}, new_reader, kSqlMutationPointReadLimits, &new_witness);
        if (!now) {
            return std::unexpected(std::move(now.error()));
        }
        if (!*now || new_witness.table != after || old_witness.row_id != new_witness.row_id ||
            (!same_data && old_witness.row_version != new_witness.row_version) ||
            (**old).values != (**now).values) {
            return false;
        }
    }
    // Enumerated holes are point dependencies under the same retained owners.
    // Validate the original witness and then reject any newly present key.
    for (const auto key : source.rebase_absent) {
        auto old = read_paged_primary_row(original.anchor(), original.roots(), source.schema.table_name,
                                          Value{key}, old_reader, kSqlMutationPointReadLimits);
        if (!old) {
            return std::unexpected(std::move(old.error()));
        }
        if (*old) {
            return bad_geometry();
        }
        auto now = read_paged_primary_row(latest.anchor(), latest.roots(), source.schema.table_name,
                                          Value{key}, new_reader, kSqlMutationPointReadLimits);
        if (!now) {
            return std::unexpected(std::move(now.error()));
        }
        if (*now) {
            return false;
        }
    }
    return true;
}

/// Copy a checked source's independent edits, retaining ranks only under the same directory.
[[nodiscard]] Result<void> append_exact_edits(PrivateTable& candidate, const PrivateTable& source) {
    const auto same_directory = candidate.sparse_witness->predecessor().row_directory ==
                                source.sparse_witness->predecessor().row_directory;
    const auto width = candidate.schema.columns.size();
    const auto row_bytes = width * kCatalogBigintCellBytes;
    for (const auto& [key, edit] : source.edits->keys) {
        auto [position, inserted] = candidate.edits->keys.emplace(key, edit);
        if (!inserted) {
            return bad_geometry();
        }
        if (!same_directory) {
            position->second.original_rank.reset();
        }
        if (!edit.current) {
            if (candidate.edits->count == 0 || candidate.footprint.cells < width ||
                candidate.footprint.bytes < row_bytes || candidate.row_bytes < row_bytes) {
                return bad_geometry();
            }
            --candidate.edits->count;
            candidate.footprint.cells -= width;
            candidate.footprint.bytes -= row_bytes;
            candidate.row_bytes -= row_bytes;
        }
    }
    return {};
}

/// Bind bounded private changes to the latest checked table and its extent.
[[nodiscard]] Result<std::unique_ptr<PrivateTable>> rebase_exact_table(const paged::File& file,
                                                                       PagedSparseWriteWitness witness,
                                                                       const PrivateTable& source,
                                                                       Footprint footprint) {
    const auto& after = witness.predecessor();
    const auto count = witness.rows();
    auto candidate = std::make_unique<PrivateTable>(source.schema, after.requested_layout, false);
    candidate->physical_segment = !after.segment_manifest.is_null();
    candidate->row_id_high_water = after.row_id_high_water;
    candidate->consolidated_rows = static_cast<std::size_t>(after.consolidated_rows);
    candidate->row_bytes = footprint.cells * kCatalogBigintCellBytes;
    candidate->footprint = footprint;
    candidate->edits.emplace(
        SparseWriteSet{file, witness.epoch(), count, after.row_id_high_water, count, {}});
    candidate->sparse_witness.emplace(std::move(witness));
    if (auto merged = append_exact_edits(*candidate, source); !merged) {
        return std::unexpected(std::move(merged.error()));
    }
    return candidate;
}

/// Transfer exact prefix counts and the writer's deterministic TableId assignments before arm.
[[nodiscard]] PagedCatalogExtent successor_extent(const Checkpoint& base, const Changes& changes,
                                                  const PagedCatalogCommitPlan& plan) {
    PagedCatalogExtent result{plan.target(), kCatalogEnvelopeBytes, 0, {}};
    result.tables.reserve(kMaxTables);
    auto high_water = base.metadata.table_id_high_water;
    auto add_table = [&](std::uint64_t id, std::size_t rows, Footprint footprint, bool ordered_composite,
                         paged::PageRef ranked) {
        assert(footprint.cells <= kMaxCells - result.cells &&
               footprint.bytes <= kMaxCatalogBytes - result.bytes);
        result.cells += footprint.cells;
        result.bytes += footprint.bytes;
        result.tables.push_back({id, rows, result.cells, result.bytes, ordered_composite, ranked});
    };
    const auto previous_rank = [&](std::size_t position) {
        const auto directory = base.extent.tables[position].ranked_directory;
        return directory == base.metadata.tables[position].table.row_directory ? directory : paged::PageRef{};
    };
    std::size_t index = 0;
    for (const auto& [name, table] : changes) {
        while (index < base.metadata.tables.size() && base.metadata.tables[index].name < name) {
            add_table(base.metadata.tables[index].table_id, base.extent.tables[index].rows,
                      base.footprint(index), base.extent.tables[index].ordered_composite_keys,
                      previous_rank(index));
            ++index;
        }
        const auto existing = index < base.metadata.tables.size() && base.metadata.tables[index].name == name;
        const auto old_rank = existing ? previous_rank(index) : paged::PageRef{};
        const auto id = existing ? base.metadata.tables[index++].table_id : ++high_water;
        const auto ranked =
            std::ranges::find(plan.ranked_directories(), id, &PagedDirectoryRankCandidate::table_id);
        const auto directory = ranked != plan.ranked_directories().end() &&
                                       (ranked->complete_construction || !old_rank.is_null())
                                   ? ranked->directory
                                   : paged::PageRef{};
        add_table(id, table->size(), table->footprint, false, directory);
    }
    while (index < base.metadata.tables.size()) {
        add_table(base.metadata.tables[index].table_id, base.extent.tables[index].rows, base.footprint(index),
                  base.extent.tables[index].ordered_composite_keys, previous_rank(index));
        ++index;
    }
    return result;
}

} // namespace

void PagedCheckpointCache::retain_open_inventory(const std::shared_ptr<const paged::RootEpoch>& owner,
                                                 PagedCatalogMetadata&& metadata) noexcept {
    assert(!value && !opened_);
    if (checkpoint_fits_cache(metadata)) {
        epoch = owner;
        opened_.emplace(std::move(metadata));
    }
}

const PagedCatalogExtent* current_measured_extent(const paged::File& file, const PagedCheckpointCache& cache,
                                                  std::uint64_t allowance) noexcept {
    const auto& owner = file.published_epoch_for_writer();
    const auto& proof = cache.value;
    if (!proof || !proof->independently_measured || !owner || !file.owns_epoch_owner(owner) ||
        cache.epoch.lock().get() != owner.get() || cache.epoch.owner_before(owner) ||
        owner.owner_before(cache.epoch) || proof->extent.anchor != owner->anchor() ||
        proof->measured_pages > std::min(allowance, kCurrentCatalogPageLimit)) {
        return nullptr;
    }
    // A deferred tuple spool can establish uniqueness in an order rejected by file measurement.
    // Publication of this checkpoint already checked matching counts and table identities.
    for (std::size_t index = 0; index < proof->metadata.tables.size(); ++index) {
        const auto& table = proof->metadata.tables[index];
        if (table.compound_key && table.table.primary_index.is_null() &&
            !proof->extent.tables[index].ordered_composite_keys) {
            return nullptr;
        }
    }
    return &proof->extent;
}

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
                                               PagedTableBindingCache& bindings, bool* bounded_primary_write,
                                               const QueryResult* selected) try {
    if (bounded_primary_write) {
        *bounded_primary_write = false;
    }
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
    const auto* insert = std::get_if<sql::Insert>(&statement);
    if (insert && (!selected || !selected->rows.empty()) && previous && !previous->sparse &&
        !previous->edits &&
        insert_row_count(*insert, selected) <=
            std::numeric_limits<std::uint64_t>::max() - previous->row_id_high_water) {
        return extend_private_table(base, state_->changes, *previous, *insert, parameters, selected);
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
    if (insert && selected && selected->rows.empty()) {
        if (auto bound = validate_empty_insert(*insert, source.schema.columns, selected->columns.size());
            !bound) {
            return std::unexpected(std::move(bound.error()));
        }
        return QueryResult{};
    }
    if (original && !previous) {
        auto pair = prepare_verified_pair_write(state_->file, state_->epoch, base, *original, source,
                                                *descriptor, *cursor, statement, parameters);
        if (!pair) {
            return std::unexpected(std::move(pair.error()));
        }
        if (*pair) {
            auto& prepared = **pair;
            if (auto admitted =
                    admit_catalog(base, state_->changes, std::pair{std::string_view{name}, prepared.extent});
                !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
            auto candidate = std::make_unique<PrivateTable>(source.schema, source.storage, false);
            candidate->footprint = prepared.extent;
            candidate->row_bytes = prepared.row_bytes;
            candidate->row_id_high_water = source.row_id_high_water;
            candidate->sparse.emplace(SparseRows{state_->file, state_->epoch, prepared.live_rows});
            auto& mutation = prepared.mutation;
            std::optional<paged::BigintPairKey> successor;
            const auto affected = mutation.row_id != 0;
            if (mutation.replacement) {
                const auto& ordinals = source.schema.primary_key_columns;
                const auto& values = mutation.replacement->values.values;
                successor = paged::BigintPairKey{std::get<std::int64_t>(values[ordinals[0]]),
                                                 std::get<std::int64_t>(values[ordinals[1]])};
            }
            const auto kind = !affected   ? PagedPointWrite::Kind::unchanged
                              : successor ? PagedPointWrite::Kind::update
                                          : PagedPointWrite::Kind::erase;
            candidate->point.emplace(
                PagedPointWrite{kind,
                                {},
                                mutation.row_id,
                                0,
                                affected ? std::optional{mutation.original_key} : std::nullopt,
                                successor});
            candidate->pair_witness.emplace(PagedPairMutationWitness{
                state_->epoch, *descriptor, source.rows, mutation.row_id, mutation.original_key, successor,
                true, std::move(mutation.replacement)});
            state_->changes.emplace(name, std::move(candidate));
            QueryResult result;
            result.affected_rows = static_cast<std::uint64_t>(affected);
            return result;
        }
    }
    if (original && (!previous || previous->edits)) {
        auto sparse = try_stage_sparse_write(state_->file, state_->epoch, base, *original, state_->changes,
                                             previous, source, *descriptor, cursor, bindings, statement,
                                             parameters, bounded_primary_write, selected);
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
    const bool ordered_source = previous ? !previous->sparse && !previous->edits && previous->encounter_keys
                                         : base.extent.tables[*original].ordered_composite_keys;
    KeyProof keys;
    auto transformed = transform_paged_dml(
        source, statement, parameters, next,
        [&](std::uint64_t id, const Row& values) { return candidate->rows.append(id, values); },
        [&](const PagedDmlResult& staged) -> Result<void> {
            if (ordered_source && preserves_encounter_keys(source.schema, statement, staged.affected_rows)) {
                return {};
            }
            auto result = verify_private_keys(*candidate);
            if (!result) {
                return std::unexpected(std::move(result.error()));
            }
            keys = std::move(*result);
            return {};
        },
        selected);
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
    candidate->physical_segment = source.physical_segment && transformed->base_rows != 0;
    if (transformed->affected_rows == 0 && transformed->base_rows == source.base_rows) {
        candidate->point = previous
                               ? previous->point
                               : std::optional{PagedPointWrite{PagedPointWrite::Kind::unchanged, {}, 0, 0}};
        if (previous) {
            candidate->pair_witness = previous->pair_witness;
        }
    } else if (!previous && transformed->point) {
        const auto kind = std::holds_alternative<sql::Update>(statement) ? PagedPointWrite::Kind::update
                                                                         : PagedPointWrite::Kind::erase;
        auto& point = *transformed->point;
        candidate->point = PagedPointWrite{kind,          std::move(point.key), point.row_id,
                                           point.ordinal, point.pair_key,       point.pair_successor};
        if (point.pair_key && descriptor && original && cursor &&
            (base.independently_measured ||
             cursor->has_checked_pair_relation(*descriptor, base.extent.tables[*original].rows))) {
            candidate->pair_witness.emplace(
                PagedPairMutationWitness{state_->epoch, *descriptor, base.extent.tables[*original].rows,
                                         point.row_id, *point.pair_key, point.pair_successor});
        }
    } else if (!previous && source.rows != 0 && source.base_rows == 0 && candidate->encounter_keys) {
        if (insert && insert_row_count(*insert, selected) == 1) {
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

    if (bounded_primary_write) {
        *bounded_primary_write = false;
    }
    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<void> PagedWorkingCatalog::stage_consolidation(std::set<std::string, std::less<>>& observed,
                                                      bool inspect_overlays) try {
    assert(state_->changes.empty());
    const auto& base = *state_->base;
    for (std::size_t index = 0; index < base.metadata.tables.size(); ++index) {
        const auto& table = base.metadata.tables[index];
        const auto rows = base.extent.tables[index].rows;
        if (table.table.requested_layout == StorageMode::row || rows == 0) {
            continue;
        }
        if (table.table.consolidated_rows == rows && !table.table.segment_manifest.is_null()) {
            if (!inspect_overlays) {
                continue;
            }
            auto dirty = has_column_overlay(state_->file, state_->epoch, table.table, rows);
            if (!dirty) {
                return std::unexpected(std::move(dirty.error()));
            }
            if (!*dirty) {
                continue;
            }
        }
        auto cursor = PagedTableCursor::open(state_->epoch, table.name, state_->file);
        if (!cursor) {
            return std::unexpected(std::move(cursor.error()));
        }
        if (table.table.consolidated_rows == rows &&
            !admits_paged_column_placement(rows, cursor->schema().columns)) {
            continue;
        }
        auto candidate =
            std::make_unique<PrivateTable>(cursor->schema(), table.table.requested_layout, false);
        candidate->footprint = base.footprint(index);
        candidate->row_id_high_water = table.table.row_id_high_water;
        candidate->consolidated_rows = rows;
        candidate->layout_revision.emplace(PagedLayoutRevisionWitness{state_->epoch, table.table, rows});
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

bool PagedWorkingCatalog::allows_private_group(const paged::File& file,
                                               const std::shared_ptr<const paged::RootEpoch>& owner,
                                               const std::set<std::string, std::less<>>& observed,
                                               const PagedWorkingCatalog& first) const noexcept {
    return &state_->file == &file && owner && state_->epoch == owner && !state_->epoch.owner_before(owner) &&
           !owner.owner_before(state_->epoch) && state_->base == first.state_->base &&
           observed.size() == state_->changes.size() &&
           std::ranges::equal(observed, state_->changes, {}, std::identity{}, &Changes::value_type::first);
}

bool PagedWorkingCatalog::matches_group_checkpoint(const PagedCheckpointCache& slot,
                                                   const PagedCatalogExtent* checked) const noexcept {
    return slot.value == state_->base && state_->file.owns_epoch_owner(state_->epoch) &&
           matches_checkpoint(slot, state_->epoch, checked);
}

Result<std::optional<PreparedPagedWrite>>
PagedWorkingCatalog::plan_group(const paged::File& file, const paged::RootEpoch& latest,
                                std::span<const PagedWorkingCatalog* const> members,
                                const PagedCatalogExtent* checked, PagedCheckpointCache* cache) try {
    const auto& owner = file.published_epoch_for_writer();
    if (owner.get() != &latest || members.size() < 2 || members.size() > kMaxGroupCommitParticipants) {
        return std::nullopt;
    }
    std::size_t key_count = 0;
    // These private maps are immutable while their callers await acknowledgement.
    for (const auto* member : members) {
        if (!member || &member->state_->file != &file || member->state_->changes.empty() ||
            (!cache && member->state_->epoch != owner) || !file.owns_epoch_owner(member->state_->epoch)) {
            return std::nullopt;
        }
        for (const auto& [name, source] : member->state_->changes) {
            if (!source->edits || !source->sparse_witness || source->edits->keys.empty() ||
                rebase_key_count(*source) > kMaxSparseUpdateBatch - key_count) {
                return std::nullopt;
            }
            key_count += rebase_key_count(*source);
        }
    }
    if (!cache) {
        if (auto healthy = file.anchor(); !healthy) {
            return std::unexpected(std::move(healthy.error()));
        }
    }
    // Private dispatch qualified every immutable checkpoint at this exact owner. The queue
    // keeps the first participant alive through preparation, even on a later sparse decline.
    auto base = cache ? read_checkpoint(file, owner, checked, cache)
                      : Result<std::shared_ptr<const Checkpoint>>{members.front()->state_->base};
    if (!base) {
        return std::unexpected(std::move(base.error()));
    }

    struct GroupSource {
        const State* state;
        const PrivateTable* source;
        std::size_t position;
    };

    // Check compatibility and overlap before any optional revalidation reads.
    std::array<GroupSource, kMaxSparseUpdateBatch> sources{};
    std::size_t admitted_sources = 0;
    std::array<std::pair<std::uint64_t, std::int64_t>, kMaxSparseUpdateBatch> keys{};
    std::size_t placed = 0;
    bool has_erasure = false;
    for (const auto* member : members) {
        const auto& state = *member->state_;
        for (const auto& [name, source] : state.changes) {
            const auto old = state.base->find(name);
            const auto now = (*base)->find(name);
            if (!old || !now ||
                !exact_row_rebase_shape(file, *state.epoch, *source, *state.base, *old, **base, *now)) {
                return std::nullopt;
            }
            const auto table_id = (*base)->metadata.tables[*now].table_id;
            has_erasure = has_erasure || source->size() != source->edits->base_count;
            assert(admitted_sources < sources.size());
            sources[admitted_sources++] = {&state, source.get(), *now};
            for (const auto& [key, edit] : source->edits->keys) {
                assert(placed < keys.size());
                keys[placed++] = {table_id, key};
            }
            for (const auto key : source->rebase_absent) {
                assert(placed < keys.size());
                keys[placed++] = {table_id, key};
            }
        }
    }
    assert(placed == key_count);
    const auto selected_keys = std::span{keys}.first(key_count);
    std::ranges::sort(selected_keys);
    // The existing mixed structural path-copy writer admits one changed table.
    // Independent replacement-only groups retain their multi-table route.
    if (std::ranges::adjacent_find(selected_keys) != selected_keys.end() ||
        (has_erasure && selected_keys.front().first != selected_keys.back().first)) {
        return std::nullopt;
    }
    for (const auto& entry : std::span{sources}.first(admitted_sources)) {
        const auto& before = entry.source->sparse_witness->predecessor();
        const auto& after = (*base)->metadata.tables[entry.position].table;
        if (before != after) {
            auto valid =
                exact_row_dependencies_match(file, *entry.state->epoch, latest, *entry.source, before, after);
            if (!valid) {
                return std::unexpected(std::move(valid.error()));
            }
            if (!*valid) {
                return std::nullopt;
            }
        }
    }
    Changes tables;
    for (const auto& entry : std::span{sources}.first(admitted_sources)) {
        const auto& name = entry.source->schema.table_name;
        const auto existing = tables.find(name);
        if (existing != tables.end()) {
            if (auto merged = append_exact_edits(*existing->second, *entry.source); !merged) {
                return std::unexpected(std::move(merged.error()));
            }
        } else {
            const auto& after = (*base)->metadata.tables[entry.position].table;
            const auto count = (*base)->extent.tables[entry.position].rows;
            auto candidate = rebase_exact_table(file, PagedSparseWriteWitness{owner, after, count},
                                                *entry.source, (*base)->footprint(entry.position));
            if (!candidate) {
                return std::unexpected(std::move(candidate.error()));
            }
            tables.emplace(name, std::move(*candidate));
        }
    }
    for (auto& [name, table] : tables) {
        refresh_sparse_point(*table);
    }
    if (auto admitted = admit_catalog(**base, tables); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    PagedWorkingCatalog combined(std::make_unique<State>(file, owner, std::move(*base), std::move(tables)));
    const std::set<std::string, std::less<>> observed;
    auto plan = combined.plan_commit(latest, observed);
    if (!plan) {
        return std::unexpected(std::move(plan.error()));
    }
    return std::optional<PreparedPagedWrite>{std::move(*plan)};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<PreparedPagedWrite> PagedWorkingCatalog::plan_commit(
    const paged::RootEpoch& latest, const std::set<std::string, std::less<>>& observed,
    const PagedCatalogExtent* checked, PagedCheckpointCache* cache, bool allow_row_rebase) const try {
    const auto& owner = state_->file.published_epoch_for_writer();
    if (owner.get() != &latest || state_->changes.empty()) {
        return bad_geometry();
    }
    std::shared_ptr<const Checkpoint> rebased;
    Changes row_rebased;
    const Changes* changes = &state_->changes;
    if (latest.anchor() != state_->epoch->anchor()) {
        auto base = read_checkpoint(state_->file, owner, checked, cache);
        if (!base) {
            return std::unexpected(base.error());
        }
        if (!dependencies_match(*state_->base, **base, observed, *changes)) {
            const auto conflict = [] {
                return failure_with_optional_text(ErrorCode::conflict,
                                                  "observed table changed; transaction rolled back");
            };
            if (!allow_row_rebase || observed.size() != changes->size()) {
                return conflict();
            }
            std::size_t key_count = 0;
            for (const auto& [name, source] : *changes) {
                const auto old = state_->base->find(name);
                const auto now = (*base)->find(name);
                if (!observed.contains(name) || !old || !now ||
                    !exact_row_rebase_shape(state_->file, *state_->epoch, *source, *state_->base, *old,
                                            **base, *now) ||
                    rebase_key_count(*source) > kMaxSparseUpdateBatch - key_count) {
                    return conflict();
                }
                key_count += rebase_key_count(*source);
            }
            for (const auto& [name, source] : *changes) {
                const auto now = *(*base)->find(name);
                const auto& before = source->sparse_witness->predecessor();
                const auto& after = (*base)->metadata.tables[now].table;
                if (before != after) {
                    auto valid = exact_row_dependencies_match(state_->file, *state_->epoch, latest, *source,
                                                              before, after);
                    if (!valid) {
                        return std::unexpected(std::move(valid.error()));
                    }
                    if (!*valid) {
                        return conflict();
                    }
                }
                const auto count = (*base)->extent.tables[now].rows;
                auto candidate =
                    rebase_exact_table(state_->file, PagedSparseWriteWitness{owner, after, count}, *source,
                                       (*base)->footprint(now));
                if (!candidate) {
                    return std::unexpected(std::move(candidate.error()));
                }
                refresh_sparse_point(**candidate);
                row_rebased.emplace(name, std::move(*candidate));
            }
            changes = &row_rebased;
        }
        if (auto admitted = admit_catalog(**base, *changes); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        rebased = std::move(*base);
    }
    std::vector<PagedTableWrite> writes;
    writes.reserve(changes->size());
    const auto replacement_batch = [](const PrivateTable& source) {
        return source.edits && source.sparse_witness && !source.edits->keys.empty() &&
               source.edits->keys.size() <= kMaxSparseUpdateBatch &&
               source.row_id_high_water == source.edits->base_high_water &&
               source.size() == source.edits->base_count &&
               std::ranges::all_of(source.edits->keys, [](const auto& entry) {
                   const auto& edit = entry.second;
                   return edit.original && edit.current && *edit.original == edit.current->id;
               });
    };
    const auto single = changes->size() == 1;
    std::size_t batch_keys = 0;
    if (!single) {
        for (const auto& [name, source] : *changes) {
            if (!replacement_batch(*source) ||
                source->edits->keys.size() > kMaxSparseUpdateBatch - batch_keys) {
                batch_keys = 0;
                break;
            }
            batch_keys += source->edits->keys.size();
        }
    } else {
        const auto& source = *changes->begin()->second;
        if (!source.point && replacement_batch(source)) {
            batch_keys = source.edits->keys.size();
        }
    }
    // Reserve the entire admitted union before lending table-specific spans to the plan.
    // In particular, single-point publication performs no allocation here.
    std::vector<PagedSparseUpdatedRow> batch_updates;
    batch_updates.reserve(batch_keys);
    std::vector<PagedSparseNetEdit> net_edits;
    for (const auto& [name, table] : *changes) {
        const auto* source = table.get();
        std::function<Result<PagedWriteRow>(std::size_t)> read;
        std::function<Result<std::size_t>(std::size_t)> key;
        if ((source->sparse || source->edits) && !source->retained_placement) {
            read = [source](std::size_t row) { return source->read(row); };
        }
        if (!source->retained_placement) {
            key = [source](std::size_t sorted) { return source->key_ordinal(sorted); };
        }
        const auto first_update = batch_updates.size();
        auto point = source->point;
        // Multi-table exact replacements use one union of sparse path copies. The one-table
        // route retains its cheaper single-point planner.
        if (batch_keys != 0) {
            for (const auto& [primary_key, edit] : source->edits->keys) {
                batch_updates.push_back({primary_key, edit.current->id, std::cref(edit.current->values)});
            }
            assert(batch_updates.size() <= batch_keys);
            std::ranges::sort(std::span{batch_updates}.subspan(first_update), {},
                              &PagedSparseUpdatedRow::row_id);
            point.reset();
        }
        const auto updates = std::span<const PagedSparseUpdatedRow>{batch_updates}.subspan(first_update);
        if (changes->size() == 1 && batch_updates.empty() && source->edits && !source->point &&
            !source->edits->keys.empty() && source->edits->keys.size() <= kMaxSparseUpdateBatch) {
            net_edits.reserve(source->edits->keys.size());
            for (const auto& [primary_key, edit] : source->edits->keys) {
                std::optional<PagedSparseCurrentRow> current;
                if (edit.current) {
                    current.emplace(PagedSparseCurrentRow{edit.current->id, std::cref(edit.current->values)});
                }
                net_edits.push_back({primary_key, edit.original, current});
            }
        }
        writes.push_back({name, source->schema.columns, source->schema.primary_key_columns, source->storage,
                          source->row_id_high_water, source->consolidated_rows, source->size(),
                          std::move(read), std::move(key), std::move(point),
                          source->sparse || source->edits ? nullptr : &source->rows,
                          source->retained_placement ? &*source->retained_placement : nullptr,
                          source->sparse_witness ? &*source->sparse_witness : nullptr, updates, net_edits,
                          source->layout_revision ? &*source->layout_revision : nullptr,
                          source->pair_witness ? &*source->pair_witness : nullptr});
    }
    // The local checkpoint survives synchronous planning. Rebased writes keep the
    // ordinary admission, including independent current-root metadata validation.
    const PagedReplacementInventory inventory{*state_->epoch, state_->base->metadata};
    const bool exact_owner = state_->epoch == owner && state_->file.owns_epoch_owner(state_->epoch);
    auto plan =
        plan_paged_table_replacements(state_->file, latest, writes, exact_owner ? &inventory : nullptr);
    if (!plan) {
        return std::unexpected(std::move(plan.error()));
    }
    auto extent = successor_extent(rebased ? *rebased : *state_->base, *changes, *plan);
    return PreparedPagedWrite{std::move(*plan), std::move(extent)};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore::detail
