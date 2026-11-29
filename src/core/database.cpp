#include "glifistore/database.hpp"

#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/sql/parser.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore {
namespace {

[[nodiscard]] Result<void> publish(detail::TransactionState& transaction) {
    const auto owner = transaction.database;
    auto& database = *owner;
    if (!transaction.working) {
        if (database.poisoned.load(std::memory_order_acquire)) {
            return std::unexpected(
                Error{ErrorCode::indeterminate, "database requires close and reopen after I/O failure"});
        }
        transaction.active = false;
        transaction.snapshot.reset();
        transaction.database.reset();
        return {};
    }
    const std::lock_guard lock(database.commit_mutex);
    if (database.poisoned.load(std::memory_order_acquire)) {
        return std::unexpected(
            Error{ErrorCode::indeterminate, "database requires close and reopen after I/O failure"});
    }
    const auto& current = database.current.current_for_writer();
    if (current->generation != transaction.snapshot->generation) {
        transaction.active = false;
        transaction.working.reset();
        transaction.snapshot.reset();
        transaction.database.reset();
        return std::unexpected(Error{ErrorCode::conflict, "snapshot changed; transaction rolled back"});
    }
    if (current->generation == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(Error{ErrorCode::limit, "generation exhausted"});
    }
    auto& working = *transaction.working;
    // Changing the fixed-width generation preserves validation and encoded extent.
    working.catalog->generation = current->generation + 1;
    std::vector<std::byte> encoded;
    if (database.file) {
        auto payload = detail::encode_catalog(*working.catalog, working.validated_extent);
        if (!payload) {
            return std::unexpected(std::move(payload.error()));
        }
        encoded = std::move(*payload);
    } else if (!working.validated_extent) {
        auto valid = detail::validate_catalog(*working.catalog);
        if (!valid) {
            return std::unexpected(std::move(valid.error()));
        }
        working.validated_extent = *valid;
    }
    // Prepare all publication storage before crossing the persistence boundary. The working
    // catalog has one mutable transaction owner; after publication it is only accessed as const.
    auto prepared = concurrency::ImmutablePublication<detail::CatalogState>::prepare(working.catalog);
    if (!prepared) {
        return std::unexpected(prepared.error());
    }
    if (database.file) {
        const auto committed = database.file->commit(encoded, working.catalog->generation);
        if (!committed) {
            if (committed.error().code == ErrorCode::indeterminate) {
                database.poisoned.store(true, std::memory_order_release);
                transaction.active = false;
                transaction.working.reset();
                transaction.snapshot.reset();
                transaction.database.reset();
            }
            return std::unexpected(committed.error());
        }
    }
    database.current.publish(std::move(*prepared));
    transaction.active = false;
    transaction.working.reset();
    transaction.snapshot.reset();
    transaction.database.reset();
    return {};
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
    const auto& visible = transaction->working ? *transaction->working->catalog : *transaction->snapshot;
    if (selection) {
        auto* workers =
            transaction->database->enable_parallel_queries ? transaction->database.get() : nullptr;
        return detail::run_select(visible, std::get<sql::Select>(*statement), parameters, workers);
    }
    // A failed statement leaves both the snapshot and earlier successful statements untouched.
    auto candidate = std::make_shared<detail::CatalogState>(visible);
    auto result = detail::run_statement(*candidate, *statement, parameters);
    if (!result) {
        return result;
    }
    auto valid = detail::validate_catalog(*candidate);
    if (!valid) {
        return std::unexpected(std::move(valid.error()));
    }
    transaction->working.emplace(detail::TransactionState::WorkingCatalog{std::move(candidate), *valid});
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
        auto snapshot = (*file)->read();
        if (!snapshot) {
            return std::unexpected(snapshot.error());
        }
        if (!snapshot->payload.empty()) {
            auto decoded = detail::decode_catalog(snapshot->payload);
            if (!decoded) {
                return std::unexpected(decoded.error());
            }
            if (decoded->generation != snapshot->generation) {
                return std::unexpected(Error{ErrorCode::corruption, "catalog generation mismatch"});
            }
            *catalog = std::move(*decoded);
        } else if (snapshot->generation != 0) {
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
