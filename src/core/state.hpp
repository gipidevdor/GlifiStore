// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/delta_rows.hpp"
#include "core/memory_primary_key.hpp"
#include "core/table_columns.hpp"
#include "glifistore/concurrency/immutable_publication.hpp"
#include "glifistore/concurrency/parallel_executor.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/ast.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "glifistore/types.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace glifistore::detail {

inline constexpr std::size_t kMaxTables = 128;
inline constexpr std::size_t kMaxRows = 100000;
inline constexpr std::size_t kMaxTextBytes = 1024 * 1024;
inline constexpr std::size_t kMaxSnapshotBytes = 64 * 1024 * 1024;
inline constexpr std::size_t kMaxCells = 1000000;
inline constexpr std::size_t kMaxObservedTables = 256;
inline constexpr std::size_t kCatalogGenerationOffset = 8;
inline constexpr std::size_t kCatalogValueTagBytes = 1;
inline constexpr std::size_t kCatalogBigintBytes = 8;
inline constexpr std::size_t kCatalogBigintCellBytes = kCatalogValueTagBytes + kCatalogBigintBytes;

struct BigintColumnBounds {
    std::int64_t minimum = 0;
    std::int64_t maximum = 0;
    std::uint64_t modular_sum = 0;
    bool has_null = false;
    bool has_value = false;

    /// Updates extrema, modular sum and NULL presence from one cell.
    void include(const Value& value) noexcept {
        if (const auto* integer = std::get_if<std::int64_t>(&value)) {
            minimum = has_value ? std::min(minimum, *integer) : *integer;
            maximum = has_value ? std::max(maximum, *integer) : *integer;
            modular_sum += static_cast<std::uint64_t>(*integer);
            has_value = true;
        } else {
            has_null = true;
        }
    }

    /// Combines extrema, modular sums and NULL presence from two ranges.
    void merge(const BigintColumnBounds& other) noexcept {
        if (other.has_value) {
            minimum = has_value ? std::min(minimum, other.minimum) : other.minimum;
            maximum = has_value ? std::max(maximum, other.maximum) : other.maximum;
            modular_sum += other.modular_sum;
            has_value = true;
        }
        has_null |= other.has_null;
    }
};

struct ColumnSegment {
    std::vector<std::vector<Value>> columns;
    std::size_t row_count = 0;
    std::vector<BigintColumnBounds> bigint_bounds;
    // Strict signed order of the validated BIGINT primary column in this segment.
    std::optional<std::size_t> ordered_bigint_primary;

    /// Allocates bound slots for eligible segments with BIGINT columns.
    void prepare_bounds(std::span<const Column> schema) {
        constexpr std::size_t kMinimumRows = 256;
        if (row_count >= kMinimumRows && std::ranges::any_of(schema, [](const Column& column) {
                return column.type == SqlType::bigint;
            })) {
            bigint_bounds.resize(schema.size());
        }
    }

    /// Returns a mutable bound slot for a BIGINT column during segment construction.
    [[nodiscard]] BigintColumnBounds* build_bounds(std::size_t column, SqlType type) noexcept {
        return !bigint_bounds.empty() && type == SqlType::bigint ? &bigint_bounds[column] : nullptr;
    }
};

struct FixedPointLayout {
    std::size_t row_begin;
    std::size_t stride;
    std::size_t primary;
};

struct FixedPointMutation {
    std::size_t row;
    std::size_t column;
    std::size_t offset;
    std::int64_t before;
    std::int64_t after;
};

struct Table {
    TableColumns columns;
    StorageMode storage = StorageMode::hybrid;
    std::shared_ptr<const ColumnSegment> base;
    DeltaRows delta;
    // Live-authority conflict metadata. Catalog codecs deliberately do not persist it.
    std::uint64_t revision = 0;
    // Valid only on the published catalog that owns the associated encoded bytes.
    std::optional<FixedPointLayout> fixed_point_layout{};
    // Borrow key bytes from this validated in-memory row sequence.
    std::optional<MemoryPrimaryKeyLookup> memory_primary_key{};
};

struct CatalogState {
    std::uint64_t generation = 0;
    std::map<std::string, Table> tables;
    // Usable only with the file owner and generation of this published catalog.
    std::optional<std::uint64_t> paged_root{};
    // Exact canonical byte extent of this published ordinary catalog.
    std::optional<std::size_t> canonical_catalog_extent{};
};

struct DatabaseState {
    std::mutex commit_mutex;
    concurrency::ImmutablePublication<CatalogState> current;
    std::unique_ptr<storage::SnapshotFile> file;
    std::atomic<bool> poisoned{false};
    std::size_t max_workers = 1;
    bool enable_parallel_queries = false;
    bool enable_catalog_wide_consolidation = false;
    bool enable_paged_bigint_rows = false;
    bool enable_parallel_select_scans = false;
    bool enable_parallel_consolidation_ranges = false;
    bool enable_parallel_snapshot_pages = false;
    bool enable_parallel_snapshot_checksum = false;
    bool enable_parallel_wal_frames = false;
    ParallelThresholds parallel_thresholds{};
    std::mutex executor_mutex;
    std::unique_ptr<concurrency::ParallelExecutor> executor;

    /// Commits a full snapshot while the caller owns commit_mutex and retains this state.
    [[nodiscard]] Result<void> commit_snapshot(storage::Snapshot&& next);
};

struct TransactionState {
    struct WorkingCatalog {
        std::shared_ptr<CatalogState> catalog;
        // Exact encoded extent of the validated working catalog.
        std::optional<std::size_t> validated_extent;
        std::vector<FixedPointMutation> point_updates{};
        // An ascending primary-key witness belongs only to this private candidate.
        const Table* append_order_table{};
        // The only persisted change is the generation if the original snapshot still owns the file.
        bool file_delete_misses_only = false;
        bool memory_point_only = false;
    };

    std::shared_ptr<DatabaseState> database;
    std::shared_ptr<const CatalogState> snapshot;
    std::optional<WorkingCatalog> working;
    std::set<std::string, std::less<>> observed_tables;
    std::set<std::string, std::less<>> written_tables;
    bool active = true;
};

[[nodiscard]] std::vector<Row> materialize(const Table& table);
/// The caller retains the database owner through all accesses to the returned executor.
[[nodiscard]] Result<concurrency::ParallelExecutor*> acquire_executor(DatabaseState& database);
[[nodiscard]] Result<std::vector<std::byte>>
encode_catalog(const CatalogState& state, std::optional<std::size_t> capacity_hint = std::nullopt);
[[nodiscard]] Result<std::vector<std::byte>>
encode_indexed_catalog(CatalogState& state, std::optional<std::size_t> capacity_hint = std::nullopt);
[[nodiscard]] Result<std::size_t> validate_catalog(const CatalogState& state);
/// Validate a private memory candidate and refresh only the changed table's index.
[[nodiscard]] Result<std::size_t> validate_memory_catalog(CatalogState& state,
                                                          std::string_view changed_table);
/// Count validated appended row values starting at the exact current encoded extent.
[[nodiscard]] Result<std::size_t> measure_catalog_append(std::span<const Row> rows, std::size_t prior_bytes);
[[nodiscard]] Result<CatalogState> decode_catalog(std::span<const std::byte> payload);
[[nodiscard]] Result<QueryResult> run_statement(CatalogState& state, const sql::Statement& statement,
                                                std::span<const Value> parameters);
using AppendBatch = std::variant<std::vector<Row>, std::span<const Value>>;

/// Prepare owned rows or borrow exact BIGINT arguments for synchronous append.
/// An empty optional requests ordinary execution. The caller retains the arguments through installation.
/// ordered_prefix proves ascending keys for this table's current delta.
[[nodiscard]] Result<std::optional<AppendBatch>> prepare_catalog_append(const Table& table,
                                                                        const sql::Insert& statement,
                                                                        std::span<const Value> parameters,
                                                                        bool ordered_prefix);
[[nodiscard]] Result<std::optional<FixedPointMutation>>
prepare_fixed_point(const Table& table, const sql::Update& statement, std::span<const Value> parameters);

struct MemoryPointDelete {
    std::optional<std::size_t> row;
    std::size_t removed_bytes = 0;
};

/// A disengaged plan requests ordinary execution. An engaged plan without a row is an exact miss.
[[nodiscard]] Result<std::optional<MemoryPointDelete>>
prepare_memory_delete(const Table& table, const sql::Delete& statement, std::span<const Value> parameters);

[[nodiscard]] Result<QueryResult>
run_select(const CatalogState& state, const sql::Select& statement, std::span<const Value> parameters,
           DatabaseState* materialization_workers = nullptr, DatabaseState* paged_source = nullptr,
           DatabaseState* scan_workers = nullptr, bool published_file = false);

} // namespace glifistore::detail
