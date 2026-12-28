// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "catalog/paged_catalog_reader.hpp"
#include "core/delta_rows.hpp"
#include "core/dense_bigint_column.hpp"
#include "core/memory_primary_key.hpp"
#include "core/sql_row_ids.hpp"
#include "core/table_columns.hpp"
#include "execution/resident_operator_rows.hpp"
#include "glifistore/concurrency/immutable_publication.hpp"
#include "glifistore/concurrency/parallel_executor.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/ast.hpp"
#include "glifistore/types.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bitset>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <shared_mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore::storage::paged {
class RootEpoch;
}

namespace glifistore::detail {

class PagedWorkingCatalog;
struct PagedCatalogCheckpoint;

/// One verified immutable transaction checkpoint under file and cache admission authority.
struct PagedCheckpointCache {
    std::weak_ptr<const storage::paged::RootEpoch> epoch;
    std::shared_ptr<const PagedCatalogCheckpoint> value;
    bool independently_measured = false;

    /// Only the unopened checkpoint slot may lend the initial inventory to its exact owner's census.
    [[nodiscard]] std::optional<PagedCatalogMetadata>
    take_open_inventory(const std::shared_ptr<const storage::paged::RootEpoch>& owner) noexcept {
        if (!opened_ || value || epoch.lock().get() != owner.get() || epoch.owner_before(owner) ||
            owner.owner_before(epoch)) {
            return std::nullopt;
        }
        return std::exchange(opened_, std::nullopt);
    }

    void discard_open_inventory() noexcept {
        opened_.reset();
    }

  private:
    friend class ::glifistore::Database;

    /// Metadata is private to the checked file open. It carries no row or key authority.
    void retain_open_inventory(const std::shared_ptr<const storage::paged::RootEpoch>& owner,
                               PagedCatalogMetadata&& metadata) noexcept;
    std::optional<PagedCatalogMetadata> opened_;
};

inline constexpr std::size_t kMaxTables = 128;
inline constexpr std::size_t kMaxRows = 1'000'000;
inline constexpr std::size_t kMaxCells = 30'000'000;
inline constexpr std::size_t kMaxTextBytes = 1024 * 1024;
inline constexpr std::size_t kMaxCatalogBytes = 320 * 1024 * 1024;
inline constexpr std::size_t kMaxQueryRows = 100'000;
inline constexpr std::size_t kMaxQueryCells = 1'000'000;
inline constexpr std::size_t kMaxQueryBytes = 64 * 1024 * 1024;
inline constexpr std::size_t kMaxStatementTextBytes = 64 * 1024 * 1024;
inline constexpr std::size_t kMaxObservedTables = 256;
inline constexpr std::size_t kCatalogValueTagBytes = 1;
inline constexpr std::size_t kCatalogBigintBytes = 8;
inline constexpr std::size_t kCatalogBigintCellBytes = kCatalogValueTagBytes + kCatalogBigintBytes;

struct BigintColumnBounds {
    std::int64_t minimum = 0;
    std::int64_t maximum = 0;
    std::uint64_t modular_sum = 0;
    bool has_null = false;
    bool has_value = false;

    /// Updates extrema and the modular sum directly from a present BIGINT.
    constexpr void include(std::int64_t integer) noexcept {
        minimum = has_value ? std::min(minimum, integer) : integer;
        maximum = has_value ? std::max(maximum, integer) : integer;
        modular_sum += static_cast<std::uint64_t>(integer);
        has_value = true;
    }

    /// Updates extrema, modular sum and NULL presence from one cell.
    constexpr void include(const Value& value) noexcept {
        if (const auto* integer = std::get_if<std::int64_t>(&value)) {
            include(*integer);
        } else {
            has_null = true;
        }
    }

    /// Combines extrema, modular sums and NULL presence from two ranges.
    constexpr void merge(const BigintColumnBounds& other) noexcept {
        if (other.has_value) {
            minimum = has_value ? std::min(minimum, other.minimum) : other.minimum;
            maximum = has_value ? std::max(maximum, other.maximum) : other.maximum;
            modular_sum += other.modular_sum;
            has_value = true;
        }
        has_null |= other.has_null;
    }

    /// Summarizes an admitted dense range using the same extrema and modular sum as merge.
    [[nodiscard]] static constexpr BigintColumnBounds
    from_dense(std::span<const std::int64_t> cells) noexcept {
        if (cells.empty()) {
            return {};
        }
        auto minimum = cells.front();
        auto maximum = minimum;
        std::uint64_t sum = 0;
        for (const auto cell : cells) {
            minimum = std::min(minimum, cell);
            maximum = std::max(maximum, cell);
            sum += static_cast<std::uint64_t>(cell);
        }
        return {.minimum = minimum, .maximum = maximum, .modular_sum = sum, .has_value = true};
    }
};

struct ColumnSegment {
    std::vector<std::vector<Value>> columns;
    std::size_t row_count = 0;
    std::vector<BigintColumnBounds> bigint_bounds;
    // Strict signed order of the validated BIGINT primary column in this segment.
    std::optional<std::size_t> ordered_bigint_primary;

    /// Admit unboxed storage when the schema excludes NULL.
    [[nodiscard]] static bool stores_dense_bigints(const Column& column) noexcept {
        return column.type == SqlType::bigint && !column.nullable;
    }

    /// Prepare schema-indexed column slots before any parallel job borrows their shape.
    void prepare_columns(std::span<const Column> schema) {
        columns.resize(schema.size());
        if (std::ranges::any_of(schema, stores_dense_bigints)) {
            dense_bigints_.resize(schema.size());
            for (std::size_t column = 0; column < schema.size(); ++column) {
                if (stores_dense_bigints(schema[column])) {
                    dense_bigints_[column] = std::make_shared<DenseBigintColumn>();
                }
            }
        }
        prepare_bounds(schema);
    }

    /// Return the admitted schema-indexed size of the dense owner directory.
    [[nodiscard]] std::size_t bigint_column_slots() const noexcept {
        return dense_bigints_.size();
    }

    /// Access an exclusive array while building a private segment.
    [[nodiscard]] DenseBigintColumn& build_bigint_column(std::size_t column) noexcept {
        auto& owner = dense_bigints_[column];
        assert(owner.use_count() == 1);
        return *owner;
    }

    /// Borrow the typed cells of one dense column, or return an empty span for an ordinary column.
    [[nodiscard]] std::span<const std::int64_t> bigint_cells(std::size_t column) const noexcept {
        if (dense_bigints_.empty() || !dense_bigints_[column]) {
            return {};
        }
        return *dense_bigints_[column];
    }

    /// Detach one assigned column and settle its summary before replacing its shared owner.
    void replace_bigint_cell(std::size_t row, std::size_t column, std::int64_t value) {
        auto next = std::make_shared<DenseBigintColumn>(*dense_bigints_[column]);
        (*next)[row] = value;
        if (!bigint_bounds.empty()) {
            bigint_bounds[column] = BigintColumnBounds::from_dense(*next);
        }
        dense_bigints_[column] = std::move(next);
    }

    /// Borrow an admitted non-null BIGINT without using temporary boxed scratch.
    [[nodiscard]] const std::int64_t& bigint_cell_at(std::size_t row, std::size_t column) const noexcept {
        const auto integers = bigint_cells(column);
        return integers.empty() ? std::get<std::int64_t>(columns[column][row]) : integers[row];
    }

    /// Borrow an ordinary cell or expose a dense integer through the caller's scratch.
    [[nodiscard]] const Value& read_cell(std::size_t row, std::size_t column, Value& scratch) const noexcept {
        const auto integers = bigint_cells(column);
        if (integers.empty()) {
            return columns[column][row];
        }
        scratch = integers[row];
        return scratch;
    }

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

  private:
    // Unmodified arrays stay shared across checked immutable segment owners.
    std::vector<std::shared_ptr<DenseBigintColumn>> dense_bigints_;
};

struct Table {
    TableColumns columns;
    StorageMode storage = StorageMode::hybrid;
    std::shared_ptr<const ColumnSegment> base;
    DeltaRows delta;
    SqlRowIds row_ids;
    // Logical version installed with the corresponding V3 descriptor.
    std::uint64_t revision = 0;
    // Borrow key bytes from this validated in-memory row sequence.
    std::optional<MemoryPrimaryKeyLookup> memory_primary_key{};
    // Constraint order for a composite. An empty list leaves unary authority with Column::primary_key.
    std::vector<std::size_t> primary_key_columns{};
    // Checked strict encounter order or a retained permutation for this composite delta.
    std::optional<MemoryKeyOrder> composite_key_order{};
};

struct CatalogState {
    std::uint64_t generation = 0;
    std::map<std::string, Table> tables;
    // Checked logical extent of this published SQL catalog.
    std::optional<std::size_t> canonical_catalog_extent{};
};

struct PagedSqlGeneration {
    std::shared_ptr<const storage::paged::RootEpoch> epoch;
    /// Engaged for complete placement, with bit TableId - 1 for each exempt ROW table.
    std::optional<std::bitset<kMaxTables>> complete_placement{};
    /// Physically settled tables surviving exact direct publications, indexed by TableId - 1.
    std::bitset<kMaxTables> placed_columns{};
};

struct PagedJoinRange {
    storage::paged::Anchor anchor;
    storage::paged::PageRef catalog;
    std::string table;
    std::size_t primary;
    std::int64_t lower;
    std::int64_t upper;
    bool lower_inclusive;
    bool upper_inclusive;
    std::vector<std::size_t> projections;
    std::size_t live;
    std::vector<std::int64_t> values;
    std::weak_ptr<const storage::paged::RootEpoch> epoch{};
};

/// Retain complete narrow results within one admitted SELECT lane.
struct PagedJoinRangeCache {
    static constexpr std::size_t kMaxEntries = 4;
    static constexpr std::size_t kMaxRows = 128;
    static constexpr std::size_t kMaxValues = 64 * 1024 / sizeof(std::int64_t);
    static constexpr std::size_t kMaxNameBytes = 1024;
    static constexpr std::size_t kMaxProjections = 256;

    std::array<std::optional<PagedJoinRange>, kMaxEntries> entries{};
    std::size_t next = 0;
};

struct PagedOrderedRangeKey {
    storage::paged::Anchor anchor;
    storage::paged::PageRef catalog;
    std::uint64_t table;
    std::size_t primary;
    std::int64_t lower;
    std::int64_t upper;
    bool lower_inclusive;
    bool upper_inclusive;
    bool descending;
    std::uint64_t offset;
    std::optional<std::uint64_t> fetch;

    [[nodiscard]] bool operator==(const PagedOrderedRangeKey&) const = default;
};

struct PagedOrderedRange {
    PagedOrderedRangeKey key;
    std::vector<std::size_t> projections;
    std::size_t work = 0;
    std::vector<std::int64_t> values{};

    struct Monotone {
        std::weak_ptr<const storage::paged::RootEpoch> epoch;
        std::size_t live = 0;
    };

    std::optional<Monotone> monotone{};
};

/// Retain completed short windows within one admitted SELECT lane.
struct PagedOrderedRangeCache {
    std::array<std::optional<PagedOrderedRange>, PagedJoinRangeCache::kMaxEntries> entries{};
    std::size_t next = 0;
};

struct PagedCheckedCount {
    storage::paged::Anchor anchor;
    storage::paged::PageRef catalog;
    std::uint64_t table;
    std::size_t rows;
    std::weak_ptr<const storage::paged::RootEpoch> epoch;
    std::uint64_t page_allowance;
    std::uint64_t visit_allowance;
};

struct PagedCheckedSumKey {
    storage::paged::Anchor anchor;
    storage::paged::PageRef catalog;
    std::uint64_t table;
    std::size_t column;
    unsigned comparison;
    std::int64_t operand;

    [[nodiscard]] bool operator==(const PagedCheckedSumKey&) const = default;
};

struct PagedCheckedSum {
    PagedCheckedSumKey key;
    std::weak_ptr<const storage::paged::RootEpoch> epoch;
    std::size_t count;
    std::int64_t total;
    std::size_t filter_work;
    std::size_t fold_work;
};

/// A completed small BIGINT grouping before result projection and ordering.
struct PagedCheckedGrouping {
    static constexpr std::size_t kMaxGroups = 16;

    struct Group {
        std::int64_t key;
        std::size_t count;
    };

    struct Key {
        storage::paged::Anchor anchor;
        storage::paged::PageRef catalog;
        std::uint64_t table;
        std::size_t column;

        [[nodiscard]] bool operator==(const Key&) const = default;
    };

    Key key;
    std::weak_ptr<const storage::paged::RootEpoch> epoch;
    std::array<Group, kMaxGroups> groups{};
    std::size_t size = 0;
    std::size_t work = 0;
};

/// Retain checked scalar reads within one admitted SELECT lane.
struct PagedScalarSelectCache {
    PagedTableBindingCache bindings;
    PagedOrderedRangeCache ranges;
    PagedTextPrimaryGaps text_primary_gaps;
    std::array<std::optional<PagedCheckedCount>, 4> counts{};
    std::size_t next_count = 0;
    std::array<std::optional<PagedCheckedSum>, 4> sums{};
    std::size_t next_sum = 0;
    std::array<std::optional<PagedCheckedGrouping>, 4> groupings{};
    std::size_t next_grouping = 0;
};

/// Private, reusable statement evidence for one admitted reader of the file.
struct PagedReadLane {
    PagedJoinRangeCache joins;
    PagedScalarSelectCache scalar;
};

/// One saturated caller lends this node through its mutex-protected direct grant.
struct PagedReadWaiter {
    std::condition_variable changed;
    // Only opt-in stop requests need callback registration and its private wait signal.
    std::optional<std::condition_variable_any> interruptible;
    std::optional<std::size_t> assigned;
    PagedReadWaiter* previous = nullptr;
    PagedReadWaiter* next = nullptr;
};

/// Only the admission mutex protects free bits and the borrowed FIFO. Lanes never move.
struct PagedReadQueue {
    std::mutex mutex;
    std::uint32_t available = 0;
    std::size_t waiting = 0;
    std::size_t capacity = 0;
    PagedReadWaiter* head = nullptr;
    PagedReadWaiter* tail = nullptr;
};

inline constexpr std::size_t kMaxGroupCommitParticipants = 8;
inline constexpr std::uint32_t kMaxGroupCommitRegistrations = 16;
struct GroupCommitRequest;

/// The queue borrows synchronous commit requests until the leader marks completion under mutex.
struct GroupCommitQueue {
    enum class Phase { idle, collecting, publishing };

    std::mutex mutex;
    std::array<GroupCommitRequest*, kMaxGroupCommitParticipants> waiting{};
    // Only the queue mutex can start or capture this clock, once per nonempty prefix.
    std::chrono::steady_clock::time_point first_enqueue{};
    std::uint64_t last_capture_id{};
    std::size_t count = 0;
    Phase phase = Phase::idle;
};

struct DatabaseState {
    // A durable writer retains this ownership even while a checked transfer opens the file gate.
    std::mutex writer_mutex;
    GroupCommitQueue group_commits;
    // A bounded dispatch hint; it never conveys ownership of a queued request or a file epoch.
    std::atomic<std::uint32_t> group_registrations{0};
    // The sole durable writer sets this scheduling hint only while requesting exclusive
    // file access or lending the physical gate for transport. It conveys no file authority.
    std::atomic<bool> writer_waiting{false};
    std::shared_mutex commit_mutex;
    concurrency::ImmutablePublication<CatalogState> current;
    concurrency::ImmutablePublication<PagedSqlGeneration> paged_current;
    std::unique_ptr<storage::paged::File> file;
    // Serialized by writer_mutex. A maintenance publication can supersede this SQL schedule.
    std::uint64_t schedule_generation{};
    CommitSchedule schedule{};

    [[nodiscard]] std::optional<CommitMetrics> publication_receipt() const noexcept {
        auto receipt = file ? file->last_commit_metrics() : std::nullopt;
        if (receipt && receipt->generation == schedule_generation) {
            receipt->schedule = schedule;
        }
        return receipt;
    }

    // Exactly max_workers lanes for a durable owner, and no allocation for memory-only owners.
    // The writer uses the first lane's binding cache only under exclusive file access.
    std::unique_ptr<PagedReadLane[]> paged_reads;
    PagedReadQueue read_queue;
    ResidentOperatorPool relational_rows;
    // Writers replace admission evidence only under both locks. Private planning
    // borrows the exact extent under writer_mutex; private staging uses commit_mutex.
    std::optional<PagedCatalogExtent> paged_catalog_extent;
    // Shared private preparations serialize checkpoint-cache admission. Exclusive
    // file access excludes them and also authorizes commit-side cache access.
    std::mutex paged_checkpoint_mutex;
    PagedCheckpointCache paged_checkpoint;
    // Chosen once at open. The file pins roots and excludes metadata mutation from shared SELECT I/O.
    bool paged_sql = false;
    bool collect_commit_metrics = false;
    std::atomic<bool> poisoned{false};
    std::size_t max_workers = 1;
    bool enable_parallel_queries = false;
    bool enable_catalog_wide_consolidation = false;
    bool enable_parallel_select_scans = false;
    bool enable_parallel_consolidation_ranges = false;
    bool enable_parallel_writes = false;
    bool enable_join_window_pruning = false;
    bool enable_paged_consolidation = false;
    bool enable_group_commit = false;
    bool enable_automatic_group_commit = false;
    ParallelThresholds parallel_thresholds{};
    std::mutex executor_mutex;
    std::unique_ptr<concurrency::ParallelExecutor> executor;
};

/// Owns one active transaction until its handle releases the context.
struct TransactionState {
    struct WorkingCatalog {
        std::shared_ptr<CatalogState> catalog;
        // Checked logical extent of the working SQL catalog.
        std::optional<std::size_t> validated_extent;
        // An ascending primary-key witness belongs only to this private candidate.
        const Table* append_order_table{};
        // Exact remaining catalog cells after a successful checked append to this owner.
        std::optional<std::size_t> append_remaining_cells{};
        bool memory_point_only = false;
    };

    /// Retain the checked authority and snapshot together for the entire transaction.
    TransactionState(std::shared_ptr<DatabaseState> owner,
                     std::shared_ptr<const CatalogState> pinned_snapshot) noexcept
        : database(std::move(owner)), snapshot(std::move(pinned_snapshot)) {
        assert(database && snapshot);
    }

    TransactionState(std::shared_ptr<DatabaseState> owner,
                     std::shared_ptr<const storage::paged::RootEpoch> pinned_epoch) noexcept
        : database(std::move(owner)), paged_snapshot(std::move(pinned_epoch)) {
        assert(database && paged_snapshot);
    }

    TransactionState(const TransactionState&) = delete;
    TransactionState& operator=(const TransactionState&) = delete;
    TransactionState(TransactionState&&) = delete;
    TransactionState& operator=(TransactionState&&) = delete;

    ~TransactionState() noexcept {
        release_group_registration();
    }

    // The prospective participant count is a dispatch hint. Failed contention admission
    // may use the ordinary checked route and cannot change the statement outcome.
    void register_group_candidate() noexcept {
        if (group_registered || !database->enable_automatic_group_commit || database->enable_group_commit) {
            return;
        }
        auto count = database->group_registrations.load(std::memory_order_relaxed);
        for (std::size_t attempt = 0;
             attempt < kMaxGroupCommitParticipants && count < kMaxGroupCommitRegistrations; ++attempt) {
            if (database->group_registrations.compare_exchange_weak(count, count + 1,
                                                                    std::memory_order_relaxed)) {
                group_registered = true;
                return;
            }
        }
    }

    void release_group_registration() noexcept {
        if (group_registered) {
            [[maybe_unused]] const auto previous =
                database->group_registrations.fetch_sub(1, std::memory_order_relaxed);
            assert(previous > 0 && previous <= kMaxGroupCommitRegistrations);
            group_registered = false;
        }
    }

    [[nodiscard]] bool requests_group_preparation() const noexcept {
        return database->enable_group_commit ||
               (group_registered && database->group_registrations.load(std::memory_order_relaxed) >= 2);
    }

    const std::shared_ptr<DatabaseState> database;
    std::shared_ptr<const CatalogState> snapshot;
    std::shared_ptr<const storage::paged::RootEpoch> paged_snapshot;
    std::optional<WorkingCatalog> working;
    std::shared_ptr<PagedWorkingCatalog> paged_working;
    std::set<std::string, std::less<>> observed_tables;
    std::set<std::string, std::less<>> written_tables;
    // Narrow V3 row-version validation is admitted only by successful bounded primary-predicate UPDATEs and DELETEs.
    bool bounded_primary_writes_only = true;
    bool group_registered = false;
};

static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

/// The caller owns this request and its context until the synchronized commit result returns.
struct GroupCommitRequest {
    std::unique_ptr<TransactionState>& context;
    // Optional caller-owned output, borrowed until the same acknowledgement as context.
    std::optional<CommitMetrics>* receipt = nullptr;
    Result<void> result{};
    bool complete = false;
    // Only this request's caller waits. Every notifier holds the queue mutex until done borrowing.
    std::condition_variable changed{};
};

[[nodiscard]] std::vector<Row> materialize(const Table& table);
/// The caller retains the database owner through all accesses to the returned executor.
[[nodiscard]] Result<concurrency::ParallelExecutor*> acquire_executor(DatabaseState& database);
[[nodiscard]] Result<std::size_t> validate_catalog(const CatalogState& state);
/// Validate a private memory candidate and refresh only the changed table's index.
[[nodiscard]] Result<std::size_t> validate_memory_catalog(CatalogState& state,
                                                          std::string_view changed_table);

/// A query result is private to the synchronous statement. Parsed VALUES keep their syntax rows.
[[nodiscard]] inline std::size_t insert_row_count(const sql::Insert& insert,
                                                  const QueryResult* selected) noexcept {
    return selected ? selected->rows.size() : insert.rows.size();
}

/// Even an empty query must bind the target and match the projected width.
[[nodiscard]] Result<void> validate_empty_insert(const sql::Insert& statement,
                                                 std::span<const Column> columns, std::size_t width);

/// Count validated appended row values starting at the exact current logical extent.
[[nodiscard]] Result<std::size_t> measure_catalog_append(std::span<const Row> rows, std::size_t prior_bytes);
[[nodiscard]] Result<QueryResult> run_statement(CatalogState& state, const sql::Statement& statement,
                                                std::span<const Value> parameters,
                                                DatabaseState* write_workers = nullptr,
                                                const QueryResult* selected = nullptr);

struct AppendBatch {
    struct BorrowedCells {
        std::span<const Value> cells;
        std::size_t encoded_bytes;
        bool boxed;
    };

    std::variant<std::vector<Row>, BorrowedCells> rows;
    std::optional<MemoryKeyOrder> composite_key_order{};
};

/// Prepare owned rows or borrow exact positional arguments for synchronous append.
/// An empty optional requests ordinary execution. The caller retains the arguments through installation.
/// ordered_prefix proves ascending keys for this table's current delta.
[[nodiscard]] Result<std::optional<AppendBatch>>
prepare_catalog_append(const Table& table, const sql::Insert& statement, std::span<const Value> parameters,
                       bool ordered_prefix, DatabaseState* write_workers = nullptr,
                       const QueryResult* selected = nullptr);

struct MemoryPointDelete {
    std::optional<std::size_t> row;
    std::size_t removed_bytes = 0;
    std::optional<std::size_t> composite_rank{};
};

/// A disengaged plan requests ordinary execution. An engaged plan without a row is an exact miss.
[[nodiscard]] Result<std::optional<MemoryPointDelete>>
prepare_memory_delete(const Table& table, const sql::Delete& statement, std::span<const Value> parameters);

/// Description stops after checked binding and cannot run a statement or access private output.
enum class SelectPurpose { execute, explain };

[[nodiscard]] Result<QueryResult>
run_select(const CatalogState& state, const sql::Select& statement, std::span<const Value> parameters,
           DatabaseState* materialization_workers = nullptr, DatabaseState* scan_workers = nullptr,
           bool published_file = false, QueryPageState* page_state = nullptr,
           SelectPurpose purpose = SelectPurpose::execute, bool prune_windows = false);

class PagedTableCursor;

struct PagedDeleteSelection {
    std::size_t visited = 0;
    std::size_t affected = 0;
    /// Canonical selected row bytes. A charge beyond the catalog cap declines optional reuse.
    std::size_t removed_bytes = 0;
    std::unique_ptr<std::bitset<kMaxRows>> removed;
    std::optional<std::pair<std::uint64_t, std::array<std::int64_t, 2>>> selected_pair;
};

/// Evaluate the ordinary DELETE predicate over one checked row at a time.
/// Bound values have been validated by the caller before opening the cursor.
[[nodiscard]] Result<PagedDeleteSelection> prepare_paged_delete(PagedTableCursor& cursor,
                                                                const sql::Delete& statement,
                                                                std::span<const Value> parameters);

[[nodiscard]] bool supports_paged_select(const sql::Select& statement) noexcept;

/// A checked replacement for one named source through the end of the synchronous query.
struct PagedSelectTable {
    std::span<const Column> columns;
    std::size_t row_count;
    const void* owner;
    Result<Row> (*read_row)(const void*, std::size_t);
};

/// Empty lookup delegates to the original pinned epoch. Each replacement preserves live encounter order.
using PagedSelectOverlay = std::function<std::optional<PagedSelectTable>(std::string_view)>;

/// Stop wins a tie with expiry. Ordinary reads never sample a clock.
[[nodiscard]] inline std::optional<ErrorCode> read_withdrawal(const ReadAdmission* admission) noexcept {
    if (admission) {
        if (admission->stop.stop_requested()) {
            return ErrorCode::cancelled;
        }
        using Clock = std::chrono::steady_clock;
        if (admission->deadline != Clock::time_point::max() && Clock::now() >= admission->deadline) {
            return ErrorCode::timed_out;
        }
    }
    return std::nullopt;
}

/// Borrow one lane's shared authority and health for a synchronous SELECT.
struct PagedSelectGate {
    std::shared_lock<std::shared_mutex>& access;
    const std::atomic<bool>& poisoned;
    const std::atomic<bool>& writer_waiting;
    std::size_t steps = 0;
    const ReadAdmission* execution_guard = nullptr;
};

/// A supplied gate may pause after staging complete rows from committed sources.
[[nodiscard]] Result<QueryResult>
run_paged_query(const storage::paged::File& file, std::shared_ptr<const storage::paged::RootEpoch> epoch,
                const sql::Select& statement, std::span<const Value> parameters, PagedJoinRangeCache& ranges,
                const PagedOrderedRangeCache& ordered_ranges, PagedTableBindingCache& bindings,
                ResidentOperatorPool& resident_pool, QueryPageState* page_state = nullptr,
                const PagedSelectOverlay* overlay = nullptr, PagedSelectGate* file_gate = nullptr,
                SelectPurpose purpose = SelectPurpose::execute, bool prune_windows = false);
/// Admit bound values before the caller opens a page-backed source.
[[nodiscard]] Result<void> validate_select_parameters(std::span<const Value> parameters);

/// Consume the checked cursor and previously admitted bound values.
/// A supplied file gate may pause between rows and detach before private result finalization.
[[nodiscard]] Result<QueryResult>
run_paged_select(PagedTableCursor& cursor, const sql::Select& statement, std::span<const Value> parameters,
                 const storage::paged::RootEpoch& epoch, PagedScalarSelectCache& cache,
                 QueryPageState* page_state = nullptr, PagedSelectGate* file_gate = nullptr,
                 SelectPurpose purpose = SelectPurpose::execute);

} // namespace glifistore::detail
