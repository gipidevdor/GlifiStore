// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include "catalog/paged_catalog.hpp"
#include "catalog/paged_row_replacements.hpp"
#include "concurrency/work_ranges.hpp"
#include "core/memory_primary_key.hpp"
#include "core/state.hpp"
#include "execution/memory_point_update.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/sql/parser.hpp"

#ifdef GLIFISTORE_VFS_FAULT_TESTING
#include "core/consolidation_test_hook.hpp"
#endif

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore {
namespace {

/// Keeps the selected outcome when its diagnostic cannot be allocated.
[[nodiscard]] Error error_with_optional_text(ErrorCode code, std::string_view message) noexcept {
    try {
        return {code, std::string(message)};
    } catch (const std::bad_alloc&) {
        return {code, {}};
    }
}

/// Acquires a catalog snapshot and rechecks poison after pinning its owner.
[[nodiscard]] Result<std::shared_ptr<const detail::CatalogState>> pin_catalog(detail::DatabaseState* state) {
    if (!state) {
        return std::unexpected(Error{ErrorCode::closed, "database was moved"});
    }
    if (state->poisoned.load(std::memory_order_acquire)) {
        return std::unexpected(
            error_with_optional_text(ErrorCode::indeterminate, "database requires close and reopen"));
    }
    auto snapshot = state->current.snapshot();
    if (!snapshot) {
        return snapshot;
    }
    if (state->poisoned.load(std::memory_order_acquire)) {
        return std::unexpected(
            error_with_optional_text(ErrorCode::indeterminate, "database requires close and reopen"));
    }
    return snapshot;
}

/// Clears the transaction's private catalog, snapshot and dependency sets.
void terminate(detail::TransactionState& transaction) {
    transaction.active = false;
    transaction.working.reset();
    transaction.snapshot.reset();
    transaction.database.reset();
    transaction.observed_tables.clear();
    transaction.written_tables.clear();
}

/// Records the first use of a table within the dependency cap.
[[nodiscard]] Result<void> observe(detail::TransactionState& transaction, const std::string& table) {
    auto& observed = transaction.observed_tables;
    const auto position = observed.lower_bound(table);
    if (position != observed.end() && *position == table) {
        return {};
    }
    if (observed.size() >= detail::kMaxObservedTables) {
        return std::unexpected(Error{ErrorCode::limit, "transaction table observation limit exceeded"});
    }
    observed.emplace_hint(position, table);
    return {};
}

[[nodiscard]] Result<void> observe_select(detail::TransactionState& transaction, const sql::Select& select);

/// Visits the underlying catalog names in FROM order, descending into derived query blocks.
[[nodiscard]] Result<void> observe_source(detail::TransactionState& transaction,
                                          const sql::TableReference& source) {
    switch (source.kind) {
    case sql::TableReference::Kind::named:
        return observe(transaction, source.table);
    case sql::TableReference::Kind::derived:
        return observe_select(transaction, *source.query);
    case sql::TableReference::Kind::joined:
        if (auto left = observe_source(transaction, *source.left); !left) {
            return left;
        }
        return observe_source(transaction, *source.right);
    }
    return std::unexpected(Error{ErrorCode::execution, "invalid table reference"});
}

/// Records sources in the pinned query tree before binding can observe catalog state.
[[nodiscard]] Result<void> observe_select(detail::TransactionState& transaction, const sql::Select& select) {
    auto from = select.from ? observe_source(transaction, *select.from) : observe(transaction, select.table);
    if (!from) {
        return from;
    }
    for (const auto& nested : select.subqueries) {
        if (auto result = observe_select(transaction, *nested); !result) {
            return result;
        }
    }
    return {};
}

/// Compares observed table existence and revisions with the current generation.
[[nodiscard]] bool dependencies_match(const detail::TransactionState& transaction,
                                      const detail::CatalogState& current) {
    for (const auto& name : transaction.observed_tables) {
        const auto before = transaction.snapshot->tables.find(name);
        const auto now = current.tables.find(name);
        if ((before == transaction.snapshot->tables.end()) != (now == current.tables.end())) {
            return false;
        }
        if (before != transaction.snapshot->tables.end() && before->second.revision != now->second.revision) {
            return false;
        }
    }
    return true;
}

struct CommitMetadataGuard {
    /// Saves the generation before commit metadata changes.
    explicit CommitMetadataGuard(detail::CatalogState& candidate)
        : catalog(candidate), generation(catalog.generation) {}

    /// Restores the original generation and changed revisions on failure.
    ~CommitMetadataGuard() noexcept {
        if (armed) {
            catalog.generation = generation;
            for (std::size_t index = 0; index < count; ++index) {
                revisions[index].first->revision = revisions[index].second;
            }
        }
    }

    CommitMetadataGuard(const CommitMetadataGuard&) = delete;
    CommitMetadataGuard& operator=(const CommitMetadataGuard&) = delete;

    // The local merged owner outlives the guard even if the transaction terminates.
    detail::CatalogState& catalog;
    std::uint64_t generation;
    std::array<std::pair<detail::Table*, std::uint64_t>, detail::kMaxTables> revisions{};
    std::size_t count = 0;
    bool armed = true;
};

/// Encodes the previous and replacement values as little-endian patch bytes.
storage::SnapshotPatch fixed_patch(std::size_t offset, std::uint64_t before, std::uint64_t after) {
    storage::SnapshotPatch patch{offset, {}, {}};
    core::write_le<std::uint64_t>(patch.before, before);
    core::write_le<std::uint64_t>(patch.after, after);
    return patch;
}

constexpr std::size_t kMaximumPointEdits = 16;

/// Publishes fixed-width edits through checked byte patches or touched page images.
[[nodiscard]] Result<void> commit_points(storage::SnapshotFile& file, std::uint64_t generation,
                                         std::uint64_t target_generation,
                                         std::span<const detail::FixedPointMutation> edits) {
    const auto generation_patch =
        fixed_patch(detail::kCatalogGenerationOffset, generation, target_generation);
    const auto as_patch = [](const detail::FixedPointMutation& point) {
        return fixed_patch(point.offset, std::bit_cast<std::uint64_t>(point.before),
                           std::bit_cast<std::uint64_t>(point.after));
    };
    if (edits.empty()) {
        return file.commit_fixed(std::span{&generation_patch, 1}, target_generation);
    }
    if (edits.size() == 1) {
        const std::array patches{generation_patch, as_patch(edits.front())};
        return file.commit_fixed(patches, target_generation);
    }

    std::vector<std::array<std::byte, storage::kSnapshotPageBytes>> images;
    std::vector<storage::SnapshotPageUpdate> updates;
    try {
        auto layout = file.layout();
        if (!layout) {
            return std::unexpected(std::move(layout.error()));
        }
        constexpr auto page_bytes = storage::kSnapshotPageBytes;
        const auto pages = 1 + edits.size() * 2;
        images.reserve(pages);
        updates.reserve(pages);
        const auto prepare = [&](const storage::SnapshotPatch& patch) -> Result<void> {
            if (patch.offset > layout->payload_bytes ||
                patch.before.size() > layout->payload_bytes - patch.offset) {
                return std::unexpected(
                    Error{ErrorCode::conflict, "point edit is outside the cached snapshot"});
            }
            for (std::size_t index = 0; index < patch.before.size();) {
                const auto offset = patch.offset + index;
                const auto page = offset / page_bytes;
                const auto local = offset % page_bytes;
                const auto count = std::min(patch.before.size() - index, page_bytes - local);
                if (updates.empty() || updates.back().index != page) {
                    auto& image = images.emplace_back();
                    if (auto read = file.read_page(page, generation, image); !read) {
                        return read;
                    }
                    updates.push_back({page, image});
                }
                auto bytes = std::span(images.back()).subspan(local, count);
                if (!std::ranges::equal(bytes, std::span(patch.before).subspan(index, count))) {
                    return std::unexpected(
                        Error{ErrorCode::conflict, "snapshot patch expected bytes differ"});
                }
                std::ranges::copy(std::span(patch.after).subspan(index, count), bytes.begin());
                index += count;
            }
            return {};
        };
        if (auto prepared = prepare(generation_patch); !prepared) {
            return prepared;
        }
        for (const auto& edit : edits) {
            if (auto prepared = prepare(as_patch(edit)); !prepared) {
                return prepared;
            }
        }
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, {}});
    }
    return file.commit_page_images(updates, target_generation);
}

/// Checks the new catalog extent after removing and adding encoded bytes.
[[nodiscard]] Result<std::size_t> replace_catalog_bytes(std::size_t extent, std::size_t removed,
                                                        std::size_t added) {
    if (extent > detail::kMaxSnapshotBytes || removed > extent) {
        return std::unexpected(Error{ErrorCode::execution, "invalid memory catalog extent proof"});
    }
    const auto retained = extent - removed;
    if (added > detail::kMaxSnapshotBytes - retained) {
        return std::unexpected(Error{ErrorCode::limit, "catalog snapshot exceeds 320 MiB limit"});
    }
    return retained + added;
}

/// Merges compatible writes and persists file-backed changes before publishing the next catalog.
[[nodiscard]] Result<void> publish(detail::TransactionState& transaction) {
    const auto owner = transaction.database;
    auto& database = *owner;
    if (!transaction.working) {
        if (database.poisoned.load(std::memory_order_acquire)) {
            return std::unexpected(error_with_optional_text(
                ErrorCode::indeterminate, "database requires close and reopen after I/O failure"));
        }
        terminate(transaction);
        return {};
    }
    const std::lock_guard lock(database.commit_mutex);
    if (database.poisoned.load(std::memory_order_acquire)) {
        return std::unexpected(error_with_optional_text(
            ErrorCode::indeterminate, "database requires close and reopen after I/O failure"));
    }
    const auto& current = database.current.current_for_writer();
    const bool unchanged = current == transaction.snapshot;
    if (!unchanged && !dependencies_match(transaction, *current)) {
        terminate(transaction);
        return std::unexpected(
            error_with_optional_text(ErrorCode::conflict, "observed table changed; transaction rolled back"));
    }
    if (current->generation == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(Error{ErrorCode::limit, "generation exhausted"});
    }
    auto& working = *transaction.working;
    auto validated_extent = unchanged ? working.validated_extent : std::nullopt;
    const bool patch_generation = unchanged && database.file && working.file_delete_misses_only;
    if (!database.file && !unchanged && working.memory_point_only) {
        const auto base = transaction.snapshot->canonical_catalog_extent;
        const auto target = working.validated_extent;
        const auto latest = current->canonical_catalog_extent;
        if (!base || !target || !latest) {
            return std::unexpected(Error{ErrorCode::execution, "missing memory catalog extent proof"});
        }
        // These point mutations preserve the schema and cannot grow row or cell counts.
        const auto shared = std::min(*base, *target);
        const auto rebased = replace_catalog_bytes(*latest, *base - shared, *target - shared);
        if (!rebased) {
            return std::unexpected(rebased.error());
        }
        validated_extent = *rebased;
    }
    const auto points = unchanged ? std::span<const detail::FixedPointMutation>{working.point_updates}
                                  : std::span<const detail::FixedPointMutation>{};
    std::shared_ptr<detail::CatalogState> merged;
    if (unchanged) {
        merged = working.catalog;
    } else {
        try {
            merged = std::make_shared<detail::CatalogState>(*current);
            for (const auto& name : transaction.written_tables) {
                const auto source = working.catalog->tables.find(name);
                if (source == working.catalog->tables.end()) {
                    return std::unexpected(Error{ErrorCode::execution, "missing private written table"});
                }
                merged->tables.insert_or_assign(name, source->second);
            }
        } catch (const std::bad_alloc&) {
            return std::unexpected(Error{ErrorCode::limit, {}});
        }
    }
    // Populate bounded restoration metadata before mutating the reused private catalog.
    CommitMetadataGuard metadata(*merged);
    for (const auto& name : transaction.written_tables) {
        const auto table = merged->tables.find(name);
        if (table == merged->tables.end() || metadata.count == metadata.revisions.size()) {
            return std::unexpected(Error{ErrorCode::execution, "invalid private written table set"});
        }
        metadata.revisions[metadata.count] = {&table->second, table->second.revision};
        ++metadata.count;
    }
    merged->generation = current->generation + 1;
    for (std::size_t index = 0; index < metadata.count; ++index) {
        metadata.revisions[index].first->revision = merged->generation;
    }
    std::vector<std::byte> encoded;
    std::vector<detail::PagedRowImage> paged_images;
    std::optional<std::uint64_t> paged_root;
    if (database.file && points.empty() && !patch_generation) {
        if (database.enable_paged_bigint_rows && unchanged && current->paged_root) {
            auto sparse = detail::plan_paged_row_replacements(*database.file, *current, *merged);
            if (!sparse) {
                return std::unexpected(std::move(sparse.error()));
            }
            if (*sparse) {
                paged_images = std::move(**sparse);
                paged_root = current->paged_root;
            }
        }
        if (database.enable_paged_bigint_rows && !paged_root) {
            auto paged = detail::encode_paged_catalog(*merged);
            if (!paged) {
                return std::unexpected(std::move(paged.error()));
            }
            if (*paged) {
                paged_root = (*paged)->root;
                encoded = std::move((*paged)->payload);
            }
        }
        if (!paged_root) {
            auto payload = detail::encode_indexed_catalog(*merged, validated_extent);
            if (!payload) {
                return std::unexpected(std::move(payload.error()));
            }
            validated_extent = payload->size();
            encoded = std::move(*payload);
        }
    } else if (database.file) {
        validated_extent = current->canonical_catalog_extent;
    } else {
        if (!validated_extent) {
            auto valid = detail::validate_catalog(*merged);
            if (!valid) {
                return std::unexpected(std::move(valid.error()));
            }
            validated_extent = *valid;
            if (unchanged) {
                working.validated_extent = *valid;
            }
        }
    }
    // Prepare all publication storage before crossing the persistence boundary. The merged
    // catalog has one mutable local owner; after publication it is only accessed as const.
    auto prepared = concurrency::ImmutablePublication<detail::CatalogState>::prepare(merged);
    if (!prepared) {
        return std::unexpected(std::move(prepared.error()));
    }
    if (database.file) {
        auto committed = [&]() -> Result<void> {
            if (!paged_images.empty()) {
                std::array<storage::SnapshotPageUpdate, detail::kMaxPagedRowReplacementImages> updates{};
                const auto batch = std::span{updates}.first(paged_images.size());
                std::ranges::transform(paged_images, batch.begin(), [](const detail::PagedRowImage& image) {
                    return storage::SnapshotPageUpdate{image.id - 1, image.bytes};
                });
                return database.file->commit_page_images(batch, merged->generation);
            }
            if (points.empty() && !patch_generation) {
                return database.commit_snapshot(storage::Snapshot{merged->generation, std::move(encoded)});
            }
            return commit_points(*database.file, current->generation, merged->generation, points);
        }();
        if (!committed) {
            if (committed.error().code == ErrorCode::indeterminate) {
                database.poisoned.store(true, std::memory_order_release);
                terminate(transaction);
            }
            // Return the existing diagnostic without allocating after persistence.
            return std::unexpected(std::move(committed.error()));
        }
    }
    merged->paged_root = paged_root;
    merged->canonical_catalog_extent = paged_root ? std::nullopt : validated_extent;
    if (paged_root) {
        merged->tables.begin()->second.fixed_point_layout.reset();
    }
    metadata.armed = false;
    database.current.publish(std::move(*prepared));
    terminate(transaction);
    return {};
}

/// Stages an append against the owning catalog before acquiring its writable rows.
[[nodiscard]] Result<std::optional<QueryResult>> stage_append(detail::TransactionState& transaction,
                                                              const detail::CatalogState& visible,
                                                              const sql::Insert& insert,
                                                              std::span<const Value> parameters) {
    const auto& working = transaction.working;
    const auto prior_extent = working ? working->validated_extent : visible.canonical_catalog_extent;
    if (!prior_extent) {
        return std::nullopt;
    }
    // A private lookup already identifies the writable table if this append is admitted.
    const auto editable =
        working ? working->catalog->tables.find(insert.table) : decltype(working->catalog->tables.begin()){};
    const auto found = working ? editable : visible.tables.find(insert.table);
    if (found == visible.tables.end()) {
        return std::nullopt;
    }
    const auto& table = found->second;
    const bool ordered_prefix = table.delta.empty() || (working && working->append_order_table == &table) ||
                                detail::has_ordered_memory_primary_key(table);
    // An unchecked published prefix might need two scans if speculation fails.
    if (!working && !ordered_prefix && std::ranges::any_of(table.columns, &Column::primary_key)) {
        return std::nullopt;
    }
    auto staged = detail::prepare_catalog_append(table, insert, parameters, ordered_prefix);
    if (!staged) {
        return std::unexpected(std::move(staged.error()));
    }
    if (!*staged) {
        return std::nullopt;
    }
    auto& batch = **staged;
    const auto row_count = insert.rows.size();
    const auto* native_cells = std::get_if<std::span<const Value>>(&batch);

    const auto remaining_cells = [&] {
        if (working && working->append_remaining_cells) {
            return *working->append_remaining_cells;
        }
        // Prior validation bounds all logical dimensions and their sum.
        std::size_t occupied = 0;
        for (const auto& [name, existing] : visible.tables) {
            const auto base_rows = existing.base ? existing.base->row_count : 0;
            occupied += (base_rows + existing.delta.size()) * existing.columns.size();
        }
        return detail::kMaxCells - occupied;
    }();
    const auto width = table.columns.size();
    if (row_count > remaining_cells / width) {
        return std::nullopt;
    }
    static_assert(detail::kMaxCells <=
                  std::numeric_limits<std::size_t>::max() / detail::kCatalogBigintCellBytes);
    const auto extent =
        native_cells
            ? replace_catalog_bytes(*prior_extent, 0, native_cells->size() * detail::kCatalogBigintCellBytes)
            : detail::measure_catalog_append(std::get<std::vector<Row>>(batch), *prior_extent);
    if (!extent) {
        return std::nullopt;
    }

    auto candidate = working ? working->catalog : std::make_shared<detail::CatalogState>(visible);
    auto& target = working ? editable->second : candidate->tables.find(found->first)->second;
    const auto [entry, inserted] = transaction.written_tables.insert(found->first);
    try {
        if (native_cells) {
            target.delta.append_checked_bigints(*native_cells, width);
        } else {
            target.delta.append(std::get<std::vector<Row>>(batch));
        }
    } catch (...) {
        if (inserted) {
            transaction.written_tables.erase(entry);
        }
        throw;
    }
    target.fixed_point_layout.reset();
    detail::record_ordered_memory_primary_key(target);
    transaction.working.emplace(detail::TransactionState::WorkingCatalog{
        .catalog = std::move(candidate),
        .validated_extent = *extent,
        .append_order_table = &target,
        .append_remaining_cells = remaining_cells - row_count * width});
    QueryResult result;
    result.affected_rows = row_count;
    return result;
}

/// Coalesces a fixed-width file edit by offset before installing the staged row.
[[nodiscard]] Result<std::optional<QueryResult>> stage_point(detail::TransactionState& transaction,
                                                             const detail::CatalogState& visible,
                                                             const sql::Update& update,
                                                             std::span<const Value> parameters) {
    if (!transaction.database->file || transaction.database->enable_paged_bigint_rows ||
        (transaction.working && transaction.working->point_updates.empty())) {
        return std::nullopt;
    }
    const auto found = visible.tables.find(update.table);
    if (found == visible.tables.end()) {
        return std::nullopt;
    }
    auto edit = detail::prepare_fixed_point(found->second, update, parameters);
    if (!edit) {
        return std::unexpected(std::move(edit.error()));
    }
    if (!*edit) {
        return std::nullopt;
    }
    const auto& point = **edit;
    auto points =
        transaction.working ? transaction.working->point_updates : std::vector<detail::FixedPointMutation>{};
    const auto existing =
        std::ranges::lower_bound(points, point.offset, {}, &detail::FixedPointMutation::offset);
    if (existing != points.end() && existing->offset == point.offset) {
        existing->after = point.after;
    } else {
        if (points.size() == kMaximumPointEdits) {
            return std::nullopt;
        }
        points.insert(existing, point);
    }

    auto candidate =
        transaction.working ? transaction.working->catalog : std::make_shared<detail::CatalogState>(visible);
    auto& delta = candidate->tables.find(found->first)->second.delta;
    const auto [entry, inserted] = transaction.written_tables.insert(found->first);
    try {
        if (delta.stores_bigints()) {
            delta.mutable_bigints_at(point.row)[point.column] = point.after;
        } else {
            std::get<std::int64_t>(delta.mutable_at(point.row)[point.column]) = point.after;
        }
    } catch (...) {
        if (inserted) {
            transaction.written_tables.erase(entry);
        }
        throw;
    }
    transaction.working.emplace(
        detail::TransactionState::WorkingCatalog{std::move(candidate), std::nullopt, std::move(points)});
    QueryResult result;
    result.affected_rows = 1;
    return result;
}

/// Stages a keyed edit and updates the catalog byte extent from the changed cells.
[[nodiscard]] Result<std::optional<QueryResult>> stage_logical_point(detail::TransactionState& transaction,
                                                                     const detail::CatalogState& visible,
                                                                     const sql::Update& update,
                                                                     std::span<const Value> parameters) try {
    // Fixed staged edits preserve the copied catalog extent.
    const auto extent = transaction.working && transaction.working->point_updates.empty()
                            ? transaction.working->validated_extent
                            : visible.canonical_catalog_extent;
    const auto found = visible.tables.find(update.table);
    if (!extent || found == visible.tables.end()) {
        return std::nullopt;
    }
    auto prepared = detail::prepare_memory_point(found->second, update, parameters);
    if (!prepared) {
        return std::unexpected(std::move(prepared.error()));
    }
    if (!*prepared) {
        return std::nullopt;
    }
    auto& edit = **prepared;
    const auto next_extent = replace_catalog_bytes(*extent, edit.replaced_bytes, edit.replacement_bytes);
    if (!next_extent) {
        return std::unexpected(next_extent.error());
    }

    const bool point_only =
        !transaction.database->file && (!transaction.working || transaction.working->memory_point_only);
    auto candidate =
        transaction.working ? transaction.working->catalog : std::make_shared<detail::CatalogState>(visible);
    const auto [entry, inserted] = transaction.written_tables.insert(found->first);
    try {
        if (edit.row) {
            auto& delta = candidate->tables.find(found->first)->second.delta;
            if (delta.stores_bigints()) {
                const auto cells = delta.mutable_bigints_at(*edit.row);
                for (const auto& replacement : edit.edits()) {
                    cells[replacement.column] = std::get<std::int64_t>(replacement.value);
                }
            } else {
                const auto cells = delta.mutable_at(*edit.row);
                static_assert(std::is_nothrow_move_assignable_v<Value>);
                for (auto& replacement : edit.edits()) {
                    cells[replacement.column] = std::move(replacement.value);
                }
            }
        }
    } catch (...) {
        if (inserted) {
            transaction.written_tables.erase(entry);
        }
        throw;
    }
    transaction.working.emplace(detail::TransactionState::WorkingCatalog{
        .catalog = std::move(candidate), .validated_extent = *next_extent, .memory_point_only = point_only});
    QueryResult result;
    result.affected_rows = edit.row.has_value() ? 1 : 0;
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory to stage point update"});
}

/// Stages one ordered removal or a checked miss without traversing the survivors.
[[nodiscard]] Result<std::optional<QueryResult>> stage_logical_delete(detail::TransactionState& transaction,
                                                                      const detail::CatalogState& visible,
                                                                      const sql::Delete& statement,
                                                                      std::span<const Value> parameters) try {
    const auto& working = transaction.working;
    const bool file_backed = static_cast<bool>(transaction.database->file);
    if (file_backed && transaction.database->enable_paged_bigint_rows) {
        return std::nullopt;
    }
    const auto extent = working && working->point_updates.empty() ? working->validated_extent
                                                                  : visible.canonical_catalog_extent;
    const auto found = visible.tables.find(statement.table);
    if (!extent || found == visible.tables.end()) {
        return std::nullopt;
    }
    auto prepared = detail::prepare_memory_delete(found->second, statement, parameters);
    if (!prepared) {
        return std::unexpected(std::move(prepared.error()));
    }
    if (!*prepared) {
        return std::nullopt;
    }
    const auto& deletion = **prepared;
    const auto row = deletion.row;
    std::optional<detail::MemoryPrimaryKeyLookup> successor;
    if (row) {
        if (!found->second.delta.can_erase_one()) {
            return std::nullopt;
        }
        auto lookup = detail::prepare_primary_key_after_delete(found->second, *row);
        if (!lookup) {
            return std::unexpected(std::move(lookup.error()));
        }
        successor.emplace(std::move(*lookup));
    }
    const auto next_extent = replace_catalog_bytes(*extent, deletion.removed_bytes, 0);
    if (!next_extent) {
        return std::unexpected(std::move(next_extent.error()));
    }

    const bool point_only = !file_backed && (!working || working->memory_point_only);
    // A series of misses keeps the original file offsets and exact persisted extent.
    const bool file_misses = file_backed && !row && (!working || working->file_delete_misses_only);
    auto candidate = working ? working->catalog : std::make_shared<detail::CatalogState>(visible);
    const auto [entry, inserted] = transaction.written_tables.insert(found->first);
    if (row) {
        auto& table = candidate->tables.find(found->first)->second;
        try {
            // The delta prepares its gap map and private block before installing either edit.
            if (!table.delta.erase_one(*row)) {
                if (inserted) {
                    transaction.written_tables.erase(entry);
                }
                return std::nullopt;
            }
        } catch (...) {
            if (inserted) {
                transaction.written_tables.erase(entry);
            }
            throw;
        }
        table.fixed_point_layout.reset();
        table.memory_primary_key = std::move(successor);
    }
    transaction.working.emplace(
        detail::TransactionState::WorkingCatalog{.catalog = std::move(candidate),
                                                 .validated_extent = *next_extent,
                                                 .file_delete_misses_only = file_misses,
                                                 .memory_point_only = point_only});
    QueryResult result;
    result.affected_rows = row.has_value() ? 1 : 0;
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory to stage point DELETE"});
}

struct CachedStatement {
    std::string text;
    sql::Statement statement;
};

struct PreparedStatement {
    std::reference_wrapper<const sql::Statement> statement;
    std::shared_ptr<const CachedStatement> retained;

    /// Borrows the prepared syntax while its local or cached owner remains live.
    [[nodiscard]] const sql::Statement& get() const noexcept {
        return statement.get();
    }
};

struct StatementCache {
    std::shared_ptr<const CachedStatement> entry;
    std::optional<std::size_t> last_parse;
};

/// Reuses an exact SQL cache hit or parses syntax for local or cached ownership.
[[nodiscard]] Result<PreparedStatement> prepare_statement(const detail::DatabaseState& database,
                                                          std::string_view input, bool read_only,
                                                          std::optional<sql::Statement>& local_owner) {
    if (database.poisoned.load(std::memory_order_acquire)) {
        return std::unexpected(
            error_with_optional_text(ErrorCode::indeterminate, "database requires close and reopen"));
    }
    constexpr std::size_t kMaxRetainedSqlBytes = 1024;
    StatementCache* cache = nullptr;
    if (input.size() <= kMaxRetainedSqlBytes) {
        thread_local StatementCache local;
        cache = &local;
        if (cache->entry && cache->entry->text == input) {
            if (read_only && !std::holds_alternative<sql::Select>(cache->entry->statement)) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "query requires SELECT"});
            }
            return PreparedStatement{cache->entry->statement, cache->entry};
        }
    }
    auto statement = sql::parse(input);
    if (!statement) {
        return std::unexpected(std::move(statement.error()));
    }
    if (read_only && !std::holds_alternative<sql::Select>(*statement)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "query requires SELECT"});
    }
    if (cache) {
        const auto fingerprint = std::hash<std::string_view>{}(input);
        if (std::exchange(cache->last_parse, fingerprint) == fingerprint &&
            std::ranges::all_of(input, [](char byte) { return static_cast<unsigned char>(byte) <= 0x7f; })) {
            // Non-ASCII whitespace classification can change with the calling thread's C locale.
            static_assert(std::is_nothrow_move_constructible_v<sql::Statement>);
            try {
                auto text = std::string(input);
                // Forward the statement after allocation so a failed promotion leaves it available.
                cache->entry =
                    std::make_shared<const CachedStatement>(std::move(text), std::move(*statement));
                return PreparedStatement{cache->entry->statement, cache->entry};
            } catch (const std::bad_alloc&) {
                // Optional retention does not change statement admission.
            }
        }
    }
    return PreparedStatement{local_owner.emplace(std::move(*statement)), {}};
}

/// Selects the available scan and pager paths for the borrowed catalog.
[[nodiscard]] Result<QueryResult> read_catalog(detail::DatabaseState& database,
                                               const detail::CatalogState& visible, const sql::Select& select,
                                               std::span<const Value> parameters, bool published) {
    auto* materialization_workers = database.enable_parallel_queries ? &database : nullptr;
    auto* scan_workers = database.enable_parallel_select_scans ? &database : nullptr;
    auto* paged_source = published && visible.paged_root ? &database : nullptr;
    const bool published_file = published && database.file && !visible.paged_root;
    return detail::run_select(visible, select, parameters, materialization_workers, paged_source,
                              scan_workers, published_file);
}

/// Binds the statement to a transaction view and stages only validated mutations.
[[nodiscard]] Result<QueryResult> evaluate(detail::TransactionState* transaction, std::string_view input,
                                           std::span<const Value> parameters, bool read_only) try {
    if (!transaction || !transaction->active) {
        return std::unexpected(Error{ErrorCode::closed, "transaction is inactive"});
    }
    std::optional<sql::Statement> local_owner;
    auto statement = prepare_statement(*transaction->database, input, read_only, local_owner);
    if (!statement) {
        return std::unexpected(std::move(statement.error()));
    }
    const auto& parsed = statement->get();
    const auto& visible = transaction->working ? *transaction->working->catalog : *transaction->snapshot;
    if (const auto* select = std::get_if<sql::Select>(&parsed)) {
        if (auto observed = observe_select(*transaction, *select); !observed) {
            return std::unexpected(std::move(observed.error()));
        }
        return read_catalog(*transaction->database, visible, *select, parameters, !transaction->working);
    }
    const auto& table = std::visit([](const auto& ast) -> const std::string& { return ast.table; }, parsed);
    if (auto observed = observe(*transaction, table); !observed) {
        return std::unexpected(std::move(observed.error()));
    }
    if (const auto* insert = std::get_if<sql::Insert>(&parsed)) {
        auto appended = stage_append(*transaction, visible, *insert, parameters);
        if (!appended) {
            return std::unexpected(std::move(appended.error()));
        }
        if (*appended) {
            return std::move(**appended);
        }
    }
    if (const auto* update = std::get_if<sql::Update>(&parsed)) {
        const auto& database = *transaction->database;
        auto staged = database.file ? stage_point(*transaction, visible, *update, parameters)
                                    : stage_logical_point(*transaction, visible, *update, parameters);
        if (database.file && !database.enable_paged_bigint_rows && staged && !*staged) {
            staged = stage_logical_point(*transaction, visible, *update, parameters);
        }
        if (!staged) {
            return std::unexpected(std::move(staged.error()));
        }
        if (*staged) {
            return std::move(**staged);
        }
    }
    if (const auto* deletion = std::get_if<sql::Delete>(&parsed)) {
        auto staged = stage_logical_delete(*transaction, visible, *deletion, parameters);
        if (!staged) {
            return std::unexpected(std::move(staged.error()));
        }
        if (*staged) {
            return std::move(**staged);
        }
    }

    // A failed statement leaves both the snapshot and earlier successful statements untouched.
    auto candidate = std::make_shared<detail::CatalogState>(visible);
    auto result = detail::run_statement(*candidate, parsed, parameters);
    if (!result) {
        return result;
    }
    const bool on_file = static_cast<bool>(transaction->database->file);
    if (on_file) {
        candidate->tables.find(table)->second.memory_primary_key.reset();
    }
    auto valid =
        on_file ? detail::validate_catalog(*candidate) : detail::validate_memory_catalog(*candidate, table);
    if (!valid) {
        return std::unexpected(std::move(valid.error()));
    }
    // Allocate the write-set entry before installing the successful candidate.
    transaction->written_tables.insert(table);
    transaction->working.emplace(detail::TransactionState::WorkingCatalog{std::move(candidate), *valid});
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Visits the requested column range in base-then-delta order.
template <typename Visit>
    requires std::invocable<Visit&, std::size_t, const Value&>
void visit_consolidation_cells(const detail::Table& table, std::size_t column, detail::WorkRange range,
                               Visit visit) {
    const auto base_rows = table.base ? table.base->row_count : 0;
    const auto base_end = std::min(range.end, base_rows);
    Value scratch;
    for (auto index = range.begin; index < base_end; ++index) {
        visit(index, table.base->read_cell(index, column, scratch));
    }
    for (auto index = std::max(range.begin, base_rows); index < range.end; ++index) {
        visit(index, table.delta.read_cell(index - base_rows, column, scratch));
    }
}

/// Visits a checked NOT NULL BIGINT without boxing an already dense source cell.
template <typename Visit>
    requires std::invocable<Visit&, std::size_t, std::int64_t>
void visit_consolidation_bigints(const detail::Table& table, std::size_t column, detail::WorkRange range,
                                 Visit visit) {
    const auto base_rows = table.base ? table.base->row_count : 0;
    const auto base_end = std::min(range.end, base_rows);
    if (range.begin < base_end) {
        const auto integers = table.base->bigint_cells(column);
        if (integers.empty()) {
            const auto& cells = table.base->columns[column];
            for (auto index = range.begin; index < base_end; ++index) {
                visit(index, std::get<std::int64_t>(cells[index]));
            }
        } else {
            for (auto index = range.begin; index < base_end; ++index) {
                visit(index, integers[index]);
            }
        }
    }
    const auto delta_begin = std::max(range.begin, base_rows);
    if (table.delta.stores_bigints()) {
        for (auto index = delta_begin; index < range.end; ++index) {
            visit(index, table.delta.bigints_at(index - base_rows)[column]);
        }
    } else {
        for (auto index = delta_begin; index < range.end; ++index) {
            visit(index, std::get<std::int64_t>(table.delta[index - base_rows][column]));
        }
    }
}

} // namespace

/// Reuses or creates the worker pool under its owner mutex.
[[nodiscard]] Result<concurrency::ParallelExecutor*>
detail::acquire_executor(detail::DatabaseState& database) {
    const std::lock_guard lock(database.executor_mutex);
    if (!database.executor) {
        auto created = concurrency::ParallelExecutor::create(database.max_workers);
        if (!created) {
            return std::unexpected(std::move(created.error()));
        }
        database.executor = std::move(*created);
    }
    return database.executor.get();
}

/// Admits optional parallel preparation before transferring the snapshot to storage.
[[nodiscard]] Result<void> detail::DatabaseState::commit_snapshot(storage::Snapshot&& next) {
    storage::SnapshotFile::ParallelPreparation preparation;
    if (max_workers > 1) {
        const auto try_executor =
            [](detail::DatabaseState& state) noexcept -> concurrency::ParallelExecutor* {
            try {
                if (const auto acquired = detail::acquire_executor(state); acquired) {
                    return *acquired;
                }
            } catch (const std::bad_alloc&) {
                // Constructing a scheduling diagnostic can exhaust memory.
            } catch (const std::system_error&) {
                // Optional admission can fail while obtaining the pool lock.
            }
            return nullptr;
        };
        const auto payload_bytes = next.payload.size();
        preparation.checksum =
            enable_parallel_snapshot_checksum &&
            payload_bytes >= std::max(std::size_t{2}, parallel_thresholds.snapshot_checksum_min_bytes);
        if (enable_parallel_snapshot_pages) {
            if (const auto layout = file->layout(); layout) {
                const auto shared_bytes = std::min(layout->payload_bytes, payload_bytes);
                const auto shared_pages = shared_bytes / storage::kSnapshotPageBytes +
                                          (shared_bytes % storage::kSnapshotPageBytes != 0 ? 1U : 0U);
                preparation.compare_pages =
                    shared_pages >= std::max(std::size_t{2}, parallel_thresholds.snapshot_min_shared_pages);
            }
        }
        if (preparation.compare_pages || preparation.checksum) {
            preparation.executor = try_executor(*this);
        }
        if (enable_parallel_wal_frames) {
            preparation.minimum_wal_frames = parallel_thresholds.snapshot_wal_min_frames;
            preparation.database = this;
            preparation.try_executor = try_executor;
        }
    }
    return file->commit_owned_with_executor(std::move(next), preparation);
}

/// Opens a database using the standard option set.
[[nodiscard]] Result<Database> Database::open(const std::filesystem::path& path) {
    return open(path, DatabaseOptions{});
}

/// Validates options, recovers durable state when present and publishes the initial catalog.
[[nodiscard]] Result<Database> Database::open(const std::filesystem::path& path,
                                              DatabaseOptions options) try {
    if (path.empty()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "database path is empty"});
    }
    if (options.max_workers > 16) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "max_workers must be between 0 and 16"});
    }
    const auto& thresholds = options.parallel_thresholds;
    if (thresholds.select_materialization_min_rows == 0 || thresholds.select_materialization_min_cells == 0 ||
        thresholds.select_scan_min_rows == 0 || thresholds.consolidation_min_rows == 0 ||
        thresholds.catalog_consolidation_min_cells == 0 || thresholds.snapshot_min_shared_pages == 0 ||
        thresholds.snapshot_checksum_min_bytes == 0 || thresholds.consolidation_range_min_rows == 0 ||
        thresholds.select_projection_min_cells == 0 || thresholds.snapshot_wal_min_frames == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "parallel thresholds must be positive"});
    }
    auto state = std::make_shared<detail::DatabaseState>();
    if (!state->current.metadata_is_lock_free() || !state->poisoned.is_lock_free()) {
        return std::unexpected(
            Error{ErrorCode::unsupported, "native lock-free snapshot metadata is required"});
    }
    state->max_workers = options.max_workers == 0
                             ? std::clamp<std::size_t>(std::thread::hardware_concurrency(), 1, 8)
                             : options.max_workers;
    state->enable_parallel_queries = options.enable_parallel_queries;
    state->enable_catalog_wide_consolidation = options.enable_catalog_wide_consolidation;
    state->enable_parallel_select_scans = options.enable_parallel_select_scans;
    state->enable_parallel_consolidation_ranges = options.enable_parallel_consolidation_ranges;
    state->enable_parallel_snapshot_pages = options.enable_parallel_snapshot_pages;
    state->enable_parallel_snapshot_checksum = options.enable_parallel_snapshot_checksum;
    state->enable_parallel_wal_frames = options.enable_parallel_wal_frames;
    state->parallel_thresholds = thresholds;
    auto catalog = std::make_shared<detail::CatalogState>();
    if (path != ":memory:") {
        auto file = storage::SnapshotFile::open(path);
        if (!file) {
            return std::unexpected(file.error());
        }
        if (const auto& snapshot = (*file)->opened_snapshot(); !snapshot.payload.empty()) {
            const bool paged = detail::is_paged_catalog(snapshot.payload);
            auto decoded = paged ? detail::decode_paged_catalog(snapshot.payload)
                                 : detail::decode_catalog(snapshot.payload);
            if (!decoded) {
                return std::unexpected(decoded.error());
            }
            if (decoded->generation != snapshot.generation) {
                return std::unexpected(Error{ErrorCode::corruption, "catalog generation mismatch"});
            }
            if (!paged) {
                decoded->canonical_catalog_extent = snapshot.payload.size();
            }
            *catalog = std::move(*decoded);
        } else if (snapshot.generation != 0) {
            return std::unexpected(Error{ErrorCode::corruption, "missing catalog payload"});
        }
        state->enable_paged_bigint_rows = options.enable_paged_bigint_rows || catalog->paged_root.has_value();
        state->file = std::move(*file);
    } else {
        const auto extent = detail::validate_catalog(*catalog);
        if (!extent) {
            return std::unexpected(extent.error());
        }
        catalog->canonical_catalog_extent = *extent;
    }
    auto prepared = concurrency::ImmutablePublication<detail::CatalogState>::prepare(std::move(catalog));
    if (!prepared) {
        return std::unexpected(prepared.error());
    }
    state->current.publish(std::move(*prepared));
    return Database(std::move(state));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Pins the current catalog for a new private transaction.
[[nodiscard]] Result<Transaction> Database::begin_transaction() const try {
    auto snapshot = pin_catalog(state_.get());
    if (!snapshot) {
        return std::unexpected(std::move(snapshot.error()));
    }
    auto transaction = std::make_unique<detail::TransactionState>();
    transaction->database = state_;
    transaction->snapshot = std::move(*snapshot);
    return Transaction(std::move(transaction));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Executes and commits one statement within a scoped transaction.
[[nodiscard]] Result<QueryResult> Database::execute(std::string_view input,
                                                    std::span<const Value> parameters) const {
    auto transaction = begin_transaction();
    if (!transaction) {
        return std::unexpected(std::move(transaction.error()));
    }
    auto result = transaction->execute(input, parameters);
    if (!result) {
        return result;
    }
    auto committed = transaction->commit();
    if (!committed) {
        return std::unexpected(std::move(committed.error()));
    }
    return result;
}

/// Runs read-only syntax against a pinned publication.
[[nodiscard]] Result<QueryResult> Database::query(std::string_view input,
                                                  std::span<const Value> parameters) const try {
    auto snapshot = pin_catalog(state_.get());
    if (!snapshot) {
        return std::unexpected(std::move(snapshot.error()));
    }
    std::optional<sql::Statement> local_owner;
    auto statement = prepare_statement(*state_, input, true, local_owner);
    if (!statement) {
        return std::unexpected(std::move(statement.error()));
    }
    return read_catalog(*state_, **snapshot, std::get<sql::Select>(statement->get()), parameters, true);
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

namespace {

/// Builds eligible column segments in a private catalog before commit can begin.
[[nodiscard]] Result<void> prepare_consolidation(detail::TransactionState& context) try {
    struct Plan {
        detail::Table& table;
        std::shared_ptr<detail::ColumnSegment> segment;

        /// Checks the combined row extent and allocates the destination segment.
        [[nodiscard]] static Result<Plan> prepare(detail::Table& table) {
            const auto base_rows = table.base ? table.base->row_count : 0;
            const auto combined = core::checked_add(base_rows, table.delta.size());
            if (!combined) {
                return std::unexpected(combined.error());
            }
            auto segment = std::make_shared<detail::ColumnSegment>();
            segment->row_count = *combined;
            segment->prepare_columns(table.columns);
            return Plan{table, std::move(segment)};
        }

        /// Copies one complete column and accumulates its bounds in input order.
        void build_column(std::size_t column) const {
            const auto& descriptor = table.columns[column];
            auto* bounds = segment->build_bounds(column, descriptor.type);
            const detail::WorkRange rows{0, segment->row_count};
            if (detail::ColumnSegment::stores_dense_bigints(descriptor)) {
                auto& output = segment->dense_bigints[column];
                output.reserve(segment->row_count);
                visit_consolidation_bigints(table, column, rows, [&](std::size_t, std::int64_t value) {
                    output.push_back(value);
                    if (bounds) {
                        bounds->include(value);
                    }
                });
            } else {
                auto& output = segment->columns[column];
                output.reserve(segment->row_count);
                visit_consolidation_cells(table, column, rows, [&](std::size_t, const Value& value) {
                    output.push_back(value);
                    if (bounds) {
                        bounds->include(value);
                    }
                });
            }
        }

        /// Size the selected representation before dispatching disjoint writes.
        void resize_column(std::size_t column, std::size_t size) const {
            if (detail::ColumnSegment::stores_dense_bigints(table.columns[column])) {
                segment->dense_bigints[column].resize(size);
            } else {
                segment->columns[column].resize(size);
            }
        }

        /// Writes a disjoint column slice and records its local value bounds.
        void build_range(std::size_t column, detail::WorkRange range,
                         detail::BigintColumnBounds& summary) const {
            const auto& descriptor = table.columns[column];
            const auto collect_bounds = segment->build_bounds(column, descriptor.type) != nullptr;
            if (detail::ColumnSegment::stores_dense_bigints(descriptor)) {
                auto& output = segment->dense_bigints[column];
                visit_consolidation_bigints(table, column, range, [&](std::size_t index, std::int64_t value) {
                    output[index] = value;
                    if (collect_bounds) {
                        summary.include(value);
                    }
                });
            } else {
                auto& output = segment->columns[column];
                visit_consolidation_cells(table, column, range, [&](std::size_t index, const Value& value) {
                    output[index] = value;
                    if (collect_bounds) {
                        summary.include(value);
                    }
                });
            }
        }

        /// Folds one range summary into its destination column bounds.
        void merge_range_bounds(std::size_t column, const detail::BigintColumnBounds& summary) const {
            if (auto* bounds = segment->build_bounds(column, table.columns[column].type)) {
                bounds->merge(summary);
            }
        }

        /// Records an ordered key witness when verified, then installs the new column base.
        void install() {
            const auto primary = std::ranges::find(table.columns, true, &Column::primary_key);
            if (primary != table.columns.end() && primary->type == SqlType::bigint) {
                const auto ordinal = static_cast<std::size_t>(primary - table.columns.begin());
                const bool ordered_delta =
                    !table.base &&
                    (detail::has_ordered_memory_primary_key(table) ||
                     (table.fixed_point_layout && table.fixed_point_layout->primary == ordinal));
                const auto& keys = segment->columns[ordinal];
                const auto inversion = [](const Value& left, const Value& right) {
                    return std::get<std::int64_t>(left) >= std::get<std::int64_t>(right);
                };
                if (ordered_delta || std::ranges::adjacent_find(keys, inversion) == keys.end()) {
                    segment->ordered_bigint_primary = ordinal;
                }
            }
            table.base = std::move(segment);
            table.delta.clear();
            table.memory_primary_key.reset();
        }
    };

    struct ColumnJob {
        std::size_t plan;
        std::size_t column;
    };

    auto& database = *context.database;
    const auto eligible = [](const auto& entry) {
        return entry.second.storage != StorageMode::row && !entry.second.delta.empty();
    };
    const auto first_eligible = std::ranges::find_if(context.snapshot->tables, eligible);
    if (first_eligible == context.snapshot->tables.end()) {
        return {};
    }
    // Consolidation preserves the catalog's canonical width: the same cells
    // move between two segments whose row counts both occupy fixed-width fields.
    auto& working = context.working.emplace(
        detail::TransactionState::WorkingCatalog{std::make_shared<detail::CatalogState>(*context.snapshot),
                                                 context.snapshot->canonical_catalog_extent});
    auto& tables = working.catalog->tables;
    std::array<detail::Table*, detail::kMaxTables> selection;
    std::size_t selected_count = 0;
    for (auto entry = tables.find(first_eligible->first); entry != tables.end();
         entry = std::find_if(std::next(entry), tables.end(), eligible)) {
        auto& [name, table] = *entry;
        // The merge may retain a newer version of any table outside this plan.
        if (auto observed = observe(context, name); !observed) {
            return std::unexpected(std::move(observed.error()));
        }
        context.written_tables.insert(name);
        selection[selected_count++] = &table;
    }
    const auto selected = std::span(selection).first(selected_count);
    const auto run = [&database] [[nodiscard]] (std::size_t count, bool parallel,
                                                const auto& callback) -> Result<void> {
        if (parallel) {
            const auto executor = detail::acquire_executor(database);
            if (!executor) {
                return std::unexpected(executor.error());
            }
            auto completed = (*executor)->parallel_for(count, callback);
            if (completed || completed.error().code != ErrorCode::busy) {
                return completed;
            }
            // Batch admission reports busy before any callback runs.
        }
        for (std::size_t index = 0; index < count; ++index) {
            callback(index);
        }
        return {};
    };
    // True means the opted-in schedule completed, including an executor fallback.
    const auto run_ranges = [&database] [[nodiscard]] (std::span<Plan> plans,
                                                       std::size_t columns) -> Result<bool> {
        if (!database.enable_parallel_consolidation_ranges || columns == 0 ||
            columns >= database.max_workers) {
            return false;
        }
        const auto range_cap = 1 + (database.max_workers - 1) / columns;
        const auto range_count = [&](const Plan& plan) {
            if (plan.segment->row_count < database.parallel_thresholds.consolidation_range_min_rows) {
                return std::size_t{1};
            }
            return std::clamp(plan.segment->row_count / database.parallel_thresholds.consolidation_min_rows,
                              std::size_t{1}, range_cap);
        };
        if (std::ranges::none_of(plans, [&](const Plan& plan) { return range_count(plan) > 1; })) {
            return false;
        }

        const auto build_on_caller = [&](bool ranges_prepared) {
            for (const auto& plan : plans) {
                const bool reset = ranges_prepared && range_count(plan) > 1;
                for (std::size_t column = 0; column < plan.table.columns.size(); ++column) {
                    if (reset) {
                        plan.resize_column(column, 0);
                    }
                    plan.build_column(column);
                }
            }
        };
        struct RangeJob {
            const Plan& plan;
            std::size_t column;
            std::optional<detail::WorkRange> range{};
            detail::BigintColumnBounds summary{};
        };

        const auto executor = detail::acquire_executor(database);
        if (!executor) {
            if (executor.error().code != ErrorCode::busy && executor.error().code != ErrorCode::limit) {
                return std::unexpected(executor.error());
            }
            build_on_caller(false);
            return true;
        }
        std::vector<RangeJob> jobs;
        jobs.reserve(columns * range_cap);
        for (const auto& plan : plans) {
            const detail::WorkRanges ranges{plan.segment->row_count, range_count(plan)};
            for (std::size_t column = 0; column < plan.table.columns.size(); ++column) {
                if (ranges.count == 1) {
                    jobs.push_back({plan, column});
                    continue;
                }
                plan.resize_column(column, plan.segment->row_count);
                for (std::size_t index = 0; index < ranges.count; ++index) {
                    jobs.push_back({plan, column, ranges.range(index)});
                }
            }
        }
        auto completed = (*executor)->parallel_for(jobs.size(), [&](std::size_t index) {
            auto& job = jobs[index];
            if (job.range) {
                job.plan.build_range(job.column, *job.range, job.summary);
            } else {
                job.plan.build_column(job.column);
            }
        });
        if (!completed) {
            if (completed.error().code != ErrorCode::busy) {
                return std::unexpected(std::move(completed.error()));
            }
            // Admission precedes every callback. Prepared columns contain only default values.
            build_on_caller(true);
            return true;
        }
        for (const auto& job : jobs) {
            if (job.range) {
                job.plan.merge_range_bounds(job.column, job.summary);
            }
        }
        return true;
    };

    if (database.enable_catalog_wide_consolidation && database.max_workers > 1) {
        std::vector<Plan> plans;
        std::vector<ColumnJob> jobs;
        std::size_t cell_count = 0;
        for (auto* table : selected) {
            auto plan = Plan::prepare(*table);
            if (!plan) {
                return std::unexpected(std::move(plan.error()));
            }
            const auto cells = core::checked_multiply(plan->segment->row_count, table->columns.size());
            if (!cells) {
                return std::unexpected(cells.error());
            }
            const auto combined = core::checked_add(cell_count, *cells);
            if (!combined) {
                return std::unexpected(combined.error());
            }
            cell_count = *combined;
            for (std::size_t column = 0; column < table->columns.size(); ++column) {
                jobs.push_back({plans.size(), column});
            }
            plans.push_back(std::move(*plan));
        }
        const bool enough_cells = cell_count >= database.parallel_thresholds.catalog_consolidation_min_cells;
        auto ranged = enough_cells ? run_ranges(plans, jobs.size()) : Result<bool>{false};
        if (!ranged) {
            return std::unexpected(std::move(ranged.error()));
        }
        if (!*ranged) {
            auto completed = run(jobs.size(), jobs.size() > 1 && enough_cells, [&](std::size_t index) {
                const auto& job = jobs[index];
                plans[job.plan].build_column(job.column);
            });
            if (!completed) {
                return std::unexpected(std::move(completed.error()));
            }
        }
        for (auto& plan : plans) {
            plan.install();
        }
        return {};
    }

    for (auto* table : selected) {
        auto plan = Plan::prepare(*table);
        if (!plan) {
            return std::unexpected(std::move(plan.error()));
        }
        const auto columns = table->columns.size();
        auto ranged = run_ranges(std::span(&*plan, 1), columns);
        if (!ranged) {
            return std::unexpected(std::move(ranged.error()));
        }
        if (!*ranged) {
            const bool parallel =
                database.max_workers > 1 && columns > 1 &&
                plan->segment->row_count >= database.parallel_thresholds.consolidation_min_rows;
            auto completed = run(columns, parallel, [&](std::size_t column) { plan->build_column(column); });
            if (!completed) {
                return std::unexpected(std::move(completed.error()));
            }
        }
        plan->install();
    }
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace

/// Publishes all prepared column segments through one transaction.
[[nodiscard]] Result<void> Database::consolidate() const {
    auto transaction = begin_transaction();
    if (!transaction) {
        return std::unexpected(std::move(transaction.error()));
    }
    auto& context = *transaction->state_;
    if (auto prepared = prepare_consolidation(context); !prepared) {
        return prepared;
    }
    if (!context.working) {
        return {};
    }
#ifdef GLIFISTORE_VFS_FAULT_TESTING
    detail::consolidation_testing::observe_before_commit();
#endif
    return transaction->commit();
}

/// Takes ownership of the private transaction state.
Transaction::Transaction(std::unique_ptr<detail::TransactionState> state) : state_(std::move(state)) {}

Transaction::Transaction(Transaction&&) noexcept = default;
Transaction& Transaction::operator=(Transaction&&) noexcept = default;
Transaction::~Transaction() = default;

/// Executes one statement within the transaction view and write set.
[[nodiscard]] Result<QueryResult> Transaction::execute(std::string_view input,
                                                       std::span<const Value> parameters) {
    return evaluate(state_.get(), input, parameters, false);
}

/// Evaluates read-only syntax within the transaction view.
[[nodiscard]] Result<QueryResult> Transaction::query(std::string_view input,
                                                     std::span<const Value> parameters) {
    return evaluate(state_.get(), input, parameters, true);
}

/// Rejects an inactive transaction and publishes its admitted working state.
[[nodiscard]] Result<void> Transaction::commit() {
    if (!state_ || !state_->active) {
        return std::unexpected(Error{ErrorCode::closed, "transaction is inactive"});
    }
    return publish(*state_);
}

/// Drops the private state and releases its snapshot borrow.
void Transaction::rollback() noexcept {
    state_.reset();
}

} // namespace glifistore
