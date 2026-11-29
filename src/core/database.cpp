#include "glifistore/database.hpp"

#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/sql/parser.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore {
namespace {

void terminate(detail::TransactionState& transaction) {
    transaction.active = false;
    transaction.working.reset();
    transaction.snapshot.reset();
    transaction.database.reset();
    transaction.observed_tables.clear();
    transaction.written_tables.clear();
}

[[nodiscard]] Result<void> observe(detail::TransactionState& transaction, const std::string& table) {
    if (transaction.observed_tables.contains(table)) {
        return {};
    }
    if (transaction.observed_tables.size() >= detail::kMaxObservedTables) {
        return std::unexpected(Error{ErrorCode::limit, "transaction table observation limit exceeded"});
    }
    transaction.observed_tables.insert(table);
    return {};
}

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
    explicit CommitMetadataGuard(std::shared_ptr<detail::CatalogState> candidate)
        : catalog(std::move(candidate)), generation(catalog->generation) {}

    ~CommitMetadataGuard() noexcept {
        if (armed) {
            catalog->generation = generation;
            for (std::size_t index = 0; index < count; ++index) {
                revisions[index].first->revision = revisions[index].second;
            }
        }
    }

    CommitMetadataGuard(const CommitMetadataGuard&) = delete;
    CommitMetadataGuard& operator=(const CommitMetadataGuard&) = delete;

    // Retain ownership even when an indeterminate commit terminates its transaction.
    std::shared_ptr<detail::CatalogState> catalog;
    std::uint64_t generation;
    std::array<std::pair<detail::Table*, std::uint64_t>, detail::kMaxTables> revisions{};
    std::size_t count = 0;
    bool armed = true;
};

storage::SnapshotPatch fixed_patch(std::size_t offset, std::uint64_t before, std::uint64_t after) {
    storage::SnapshotPatch patch{offset, {}, {}};
    core::write_le<std::uint64_t>(patch.before, before);
    core::write_le<std::uint64_t>(patch.after, after);
    return patch;
}

[[nodiscard]] Result<void> publish(detail::TransactionState& transaction) {
    const auto owner = transaction.database;
    auto& database = *owner;
    if (!transaction.working) {
        if (database.poisoned.load(std::memory_order_acquire)) {
            return std::unexpected(
                Error{ErrorCode::indeterminate, "database requires close and reopen after I/O failure"});
        }
        terminate(transaction);
        return {};
    }
    const std::lock_guard lock(database.commit_mutex);
    if (database.poisoned.load(std::memory_order_acquire)) {
        return std::unexpected(
            Error{ErrorCode::indeterminate, "database requires close and reopen after I/O failure"});
    }
    const auto& current = database.current.current_for_writer();
    if (!dependencies_match(transaction, *current)) {
        terminate(transaction);
        return std::unexpected(Error{ErrorCode::conflict, "observed table changed; transaction rolled back"});
    }
    if (current->generation == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(Error{ErrorCode::limit, "generation exhausted"});
    }
    const bool unchanged = current->generation == transaction.snapshot->generation;
    auto& working = *transaction.working;
    auto merged = unchanged ? working.catalog : std::make_shared<detail::CatalogState>(*current);
    const auto validated_extent = unchanged ? working.validated_extent : std::nullopt;
    const auto* point = unchanged && working.point_update ? &*working.point_update : nullptr;
    if (!unchanged) {
        for (const auto& name : transaction.written_tables) {
            const auto source = transaction.working->catalog->tables.find(name);
            if (source == transaction.working->catalog->tables.end()) {
                return std::unexpected(Error{ErrorCode::execution, "missing private written table"});
            }
            merged->tables.insert_or_assign(name, source->second);
        }
    }
    // Populate bounded restoration metadata before mutating the reused private catalog.
    CommitMetadataGuard metadata(merged);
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
    if (database.file && !point) {
        auto payload = detail::encode_indexed_catalog(*merged, validated_extent);
        if (!payload) {
            return std::unexpected(std::move(payload.error()));
        }
        encoded = std::move(*payload);
    } else if (!database.file && !validated_extent) {
        auto valid = detail::validate_catalog(*merged);
        if (!valid) {
            return std::unexpected(std::move(valid.error()));
        }
        if (unchanged) {
            working.validated_extent = *valid;
        }
    }
    // Prepare all publication storage before crossing the persistence boundary. The merged
    // catalog has one mutable local owner; after publication it is only accessed as const.
    auto prepared = concurrency::ImmutablePublication<detail::CatalogState>::prepare(merged);
    if (!prepared) {
        return std::unexpected(prepared.error());
    }
    if (database.file) {
        const auto committed = [&]() -> Result<void> {
            if (!point) {
                return database.file->commit_owned(storage::Snapshot{merged->generation, std::move(encoded)});
            }
            const std::array edits{
                fixed_patch(detail::kCatalogGenerationOffset, current->generation, merged->generation),
                fixed_patch(point->offset, std::bit_cast<std::uint64_t>(point->before),
                            std::bit_cast<std::uint64_t>(point->after)),
            };
            return database.file->commit_fixed(edits, merged->generation);
        }();
        if (!committed) {
            if (committed.error().code == ErrorCode::indeterminate) {
                database.poisoned.store(true, std::memory_order_release);
                terminate(transaction);
            }
            return std::unexpected(committed.error());
        }
    }
    metadata.armed = false;
    database.current.publish(std::move(*prepared));
    terminate(transaction);
    return {};
}

[[nodiscard]] Result<std::optional<QueryResult>> append_to_working(detail::TransactionState& transaction,
                                                                   const sql::Insert& insert,
                                                                   std::span<const Value> parameters) {
    if (!transaction.working || !transaction.working->validated_extent) {
        return std::nullopt;
    }
    auto& working = *transaction.working;
    const auto found = working.catalog->tables.find(insert.table);
    if (found == working.catalog->tables.end()) {
        return std::nullopt;
    }
    auto& table = found->second;
    auto staged =
        detail::prepare_catalog_append(table, insert, parameters, working.append_order_table == &table);
    if (!staged) {
        return std::unexpected(std::move(staged.error()));
    }
    if (!*staged) {
        return std::nullopt;
    }
    auto& rows = **staged;

    // The complete prior validation bounds every factor and their sum.
    std::size_t cells = 0;
    for (const auto& [name, existing] : working.catalog->tables) {
        const auto base_rows = existing.base ? existing.base->row_count : 0;
        cells += (base_rows + existing.delta.size()) * existing.columns.size();
    }
    if (rows.size() > (detail::kMaxCells - cells) / table.columns.size()) {
        return std::nullopt;
    }
    const auto extent = detail::measure_catalog_append(rows, *working.validated_extent);
    if (!extent) {
        return std::nullopt;
    }

    const auto required = table.delta.size() + rows.size();
    if (required > table.delta.capacity()) {
        // In this branch capacity is below the admitted required count.
        static_assert(detail::kMaxRows <= std::numeric_limits<std::size_t>::max() / 2);
        const auto growth = std::min(detail::kMaxRows, table.delta.capacity() * 2);
        table.delta.reserve(std::max(required, growth));
    }
    transaction.written_tables.insert(found->first);
    // Admission and all potentially allocating publication preparation are complete.
    static_assert(std::is_nothrow_move_constructible_v<Row>);
    for (auto& row : rows) {
        table.delta.push_back(std::move(row));
    }
    table.fixed_point_layout.reset();
    working.validated_extent = *extent;
    working.point_update.reset();
    working.append_order_table = &table;
    QueryResult result;
    result.affected_rows = rows.size();
    return result;
}

[[nodiscard]] Result<QueryResult> evaluate(detail::TransactionState* transaction, std::string_view input,
                                           std::span<const Value> parameters, bool read_only) {
    if (!transaction || !transaction->active) {
        return std::unexpected(Error{ErrorCode::closed, "transaction is inactive"});
    }
    if (transaction->database->poisoned.load(std::memory_order_acquire)) {
        return std::unexpected(Error{ErrorCode::indeterminate, "database requires close and reopen"});
    }
    auto statement = sql::parse(input);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    const bool selection = std::holds_alternative<sql::Select>(*statement);
    if (read_only && !selection) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "query requires SELECT"});
    }
    const auto& table =
        std::visit([](const auto& parsed) -> const std::string& { return parsed.table; }, *statement);
    if (auto observed = observe(*transaction, table); !observed) {
        return std::unexpected(std::move(observed.error()));
    }
    const auto& visible = transaction->working ? *transaction->working->catalog : *transaction->snapshot;
    if (selection) {
        auto* workers =
            transaction->database->enable_parallel_queries ? transaction->database.get() : nullptr;
        return detail::run_select(visible, std::get<sql::Select>(*statement), parameters, workers);
    }
    if (const auto* insert = std::get_if<sql::Insert>(&*statement)) {
        auto appended = append_to_working(*transaction, *insert, parameters);
        if (!appended) {
            return std::unexpected(std::move(appended.error()));
        }
        if (*appended) {
            return std::move(**appended);
        }
    }
    std::optional<detail::FixedPointMutation> point;
    if (const auto* update = std::get_if<sql::Update>(&*statement);
        update && transaction->database->file && !transaction->working) {
        if (const auto found = visible.tables.find(table); found != visible.tables.end()) {
            auto prepared = detail::prepare_fixed_point(found->second, *update, parameters);
            if (!prepared) {
                return std::unexpected(std::move(prepared.error()));
            }
            point = std::move(*prepared);
        }
    }
    // A failed statement leaves both the snapshot and earlier successful statements untouched.
    auto candidate = std::make_shared<detail::CatalogState>(visible);
    Result<QueryResult> result;
    std::optional<std::size_t> extent;
    if (point) {
        auto& value = candidate->tables.find(table)->second.delta[point->row].values[point->column];
        value = point->after;
        result->affected_rows = 1;
    } else {
        result = detail::run_statement(*candidate, *statement, parameters);
        if (!result) {
            return result;
        }
        auto valid = detail::validate_catalog(*candidate);
        if (!valid) {
            return std::unexpected(std::move(valid.error()));
        }
        extent = *valid;
    }
    // written_tables is a subset of the already admitted observed_tables. Allocate its
    // node before installing the successful candidate, preserving statement atomicity.
    transaction->written_tables.insert(table);
    transaction->working.emplace(
        detail::TransactionState::WorkingCatalog{std::move(candidate), extent, std::move(point)});
    return result;
}

} // namespace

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

[[nodiscard]] Result<Database> Database::open(const std::filesystem::path& path) {
    return open(path, DatabaseOptions{});
}

[[nodiscard]] Result<Database> Database::open(const std::filesystem::path& path, DatabaseOptions options) {
    if (path.empty()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "database path is empty"});
    }
    if (options.max_workers > 16) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "max_workers must be between 0 and 16"});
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
    auto catalog = std::make_shared<detail::CatalogState>();
    if (path != ":memory:") {
        auto file = storage::SnapshotFile::open(path);
        if (!file) {
            return std::unexpected(file.error());
        }
        if (const auto& snapshot = (*file)->opened_snapshot(); !snapshot.payload.empty()) {
            auto decoded = detail::decode_catalog(snapshot.payload);
            if (!decoded) {
                return std::unexpected(decoded.error());
            }
            if (decoded->generation != snapshot.generation) {
                return std::unexpected(Error{ErrorCode::corruption, "catalog generation mismatch"});
            }
            *catalog = std::move(*decoded);
        } else if (snapshot.generation != 0) {
            return std::unexpected(Error{ErrorCode::corruption, "missing catalog payload"});
        }
        state->file = std::move(*file);
    }
    auto prepared = concurrency::ImmutablePublication<detail::CatalogState>::prepare(std::move(catalog));
    if (!prepared) {
        return std::unexpected(prepared.error());
    }
    state->current.publish(std::move(*prepared));
    return Database(std::move(state));
}

[[nodiscard]] Result<Transaction> Database::begin_transaction() const {
    if (!state_) {
        return std::unexpected(Error{ErrorCode::closed, "database was moved"});
    }
    auto transaction = std::make_unique<detail::TransactionState>();
    if (state_->poisoned.load(std::memory_order_acquire)) {
        return std::unexpected(Error{ErrorCode::indeterminate, "database requires close and reopen"});
    }
    auto snapshot = state_->current.snapshot();
    if (!snapshot) {
        return std::unexpected(snapshot.error());
    }
    if (state_->poisoned.load(std::memory_order_acquire)) {
        return std::unexpected(Error{ErrorCode::indeterminate, "database requires close and reopen"});
    }
    transaction->database = state_;
    transaction->snapshot = std::move(*snapshot);
    return Transaction(std::move(transaction));
}

[[nodiscard]] Result<QueryResult> Database::execute(std::string_view input,
                                                    std::span<const Value> parameters) const {
    auto transaction = begin_transaction();
    if (!transaction) {
        return std::unexpected(transaction.error());
    }
    auto result = transaction->execute(input, parameters);
    if (!result) {
        return result;
    }
    const auto committed = transaction->commit();
    if (!committed) {
        return std::unexpected(committed.error());
    }
    return result;
}

[[nodiscard]] Result<QueryResult> Database::query(std::string_view input,
                                                  std::span<const Value> parameters) const {
    auto transaction = begin_transaction();
    if (!transaction) {
        return std::unexpected(transaction.error());
    }
    return transaction->query(input, parameters);
}

[[nodiscard]] Result<void> Database::consolidate() const {
    auto transaction = begin_transaction();
    if (!transaction) {
        return std::unexpected(transaction.error());
    }

    struct Plan {
        detail::Table& table;
        std::shared_ptr<detail::ColumnSegment> segment;

        [[nodiscard]] static Result<Plan> prepare(detail::Table& table) {
            const auto base_rows = table.base ? table.base->row_count : 0;
            const auto combined = core::checked_add(base_rows, table.delta.size());
            if (!combined) {
                return std::unexpected(combined.error());
            }
            auto segment = std::make_shared<detail::ColumnSegment>();
            segment->row_count = *combined;
            segment->columns.resize(table.columns.size());
            return Plan{table, std::move(segment)};
        }

        void build_column(std::size_t column) const {
            auto& output = segment->columns[column];
            output.reserve(segment->row_count);
            if (table.base) {
                for (const auto& value : table.base->columns[column]) {
                    output.push_back(value);
                }
            }
            // Each job owns a distinct column of private transaction data. The container
            // shapes stay fixed until all jobs finish; no mutable state is shared with readers.
            for (auto& row : table.delta) {
                output.push_back(std::move(row.values[column]));
            }
        }

        void install() {
            table.base = std::move(segment);
            table.delta.clear();
        }
    };

    struct ColumnJob {
        std::size_t plan;
        std::size_t column;
    };

    auto& context = *transaction->state_;
    auto& database = *context.database;
    auto& working = context.working.emplace(detail::TransactionState::WorkingCatalog{
        std::make_shared<detail::CatalogState>(*context.snapshot), std::nullopt});
    for (const auto& [name, table] : working.catalog->tables) {
        if (auto observed = observe(context, name); !observed) {
            return std::unexpected(std::move(observed.error()));
        }
        context.written_tables.insert(name);
    }
    const auto eligible = [](const detail::Table& table) {
        return table.storage != StorageMode::row && !table.delta.empty();
    };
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

    if (database.enable_catalog_wide_consolidation && database.max_workers > 1) {
        constexpr std::size_t kMinimumParallelCells = 512;
        std::vector<Plan> plans;
        std::vector<ColumnJob> jobs;
        std::size_t cell_count = 0;
        for (auto& [name, table] : working.catalog->tables) {
            if (!eligible(table)) {
                continue;
            }
            auto plan = Plan::prepare(table);
            if (!plan) {
                return std::unexpected(std::move(plan.error()));
            }
            const auto cells = core::checked_multiply(plan->segment->row_count, table.columns.size());
            if (!cells) {
                return std::unexpected(cells.error());
            }
            const auto combined = core::checked_add(cell_count, *cells);
            if (!combined) {
                return std::unexpected(combined.error());
            }
            cell_count = *combined;
            for (std::size_t column = 0; column < table.columns.size(); ++column) {
                jobs.push_back({plans.size(), column});
            }
            plans.push_back(std::move(*plan));
        }
        if (plans.empty()) {
            return {};
        }
        const auto completed =
            run(jobs.size(), jobs.size() > 1 && cell_count >= kMinimumParallelCells, [&](std::size_t index) {
                const auto& job = jobs[index];
                plans[job.plan].build_column(job.column);
            });
        if (!completed) {
            return std::unexpected(completed.error());
        }
        for (auto& plan : plans) {
            plan.install();
        }
        return transaction->commit();
    }

    bool changed = false;
    for (auto& [name, table] : working.catalog->tables) {
        if (!eligible(table)) {
            continue;
        }
        auto plan = Plan::prepare(table);
        if (!plan) {
            return std::unexpected(std::move(plan.error()));
        }
        const bool parallel =
            database.max_workers > 1 && table.columns.size() > 1 && plan->segment->row_count >= 256;
        const auto completed =
            run(table.columns.size(), parallel, [&](std::size_t column) { plan->build_column(column); });
        if (!completed) {
            return std::unexpected(completed.error());
        }
        plan->install();
        changed = true;
    }
    if (!changed) {
        return {};
    }
    return transaction->commit();
}

Transaction::Transaction(std::unique_ptr<detail::TransactionState> state) : state_(std::move(state)) {}

Transaction::Transaction(Transaction&&) noexcept = default;
Transaction& Transaction::operator=(Transaction&&) noexcept = default;
Transaction::~Transaction() = default;

[[nodiscard]] Result<QueryResult> Transaction::execute(std::string_view input,
                                                       std::span<const Value> parameters) {
    return evaluate(state_.get(), input, parameters, false);
}

[[nodiscard]] Result<QueryResult> Transaction::query(std::string_view input,
                                                     std::span<const Value> parameters) {
    return evaluate(state_.get(), input, parameters, true);
}

[[nodiscard]] Result<void> Transaction::commit() {
    if (!state_ || !state_->active) {
        return std::unexpected(Error{ErrorCode::closed, "transaction is inactive"});
    }
    return publish(*state_);
}

void Transaction::rollback() noexcept {
    state_.reset();
}

} // namespace glifistore
