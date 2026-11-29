#include "glifistore/database.hpp"

#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/sql/parser.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <variant>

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
    transaction.working->generation = current->generation + 1;
    auto encoded = detail::encode_catalog(*transaction.working);
    if (!encoded) {
        return std::unexpected(encoded.error());
    }
    // Prepare all publication storage before crossing the persistence boundary. The working
    // catalog has one mutable transaction owner; after publication it is only accessed as const.
    auto prepared = concurrency::ImmutablePublication<detail::CatalogState>::prepare(transaction.working);
    if (!prepared) {
        return std::unexpected(prepared.error());
    }
    if (database.file) {
        const auto committed = database.file->commit(*encoded, transaction.working->generation);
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
    const auto& visible = transaction->working ? *transaction->working : *transaction->snapshot;
    if (selection) {
        return detail::run_select(visible, std::get<sql::Select>(*statement), parameters);
    }
    // A failed statement leaves both the snapshot and earlier successful statements untouched.
    auto candidate = std::make_shared<detail::CatalogState>(visible);
    auto result = detail::run_statement(*candidate, *statement, parameters);
    if (!result) {
        return result;
    }
    auto encoded = detail::encode_catalog(*candidate);
    if (!encoded) {
        return std::unexpected(encoded.error());
    }
    transaction->working = std::move(candidate);
    return result;
}

} // namespace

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
    auto& context = *transaction->state_;
    context.working = std::make_shared<detail::CatalogState>(*context.snapshot);
    bool changed = false;
    for (auto& [name, table] : context.working->tables) {
        if (table.storage == StorageMode::row || table.delta.empty()) {
            continue;
        }
        const auto base_rows = table.base ? table.base->row_count : 0;
        const auto combined = core::checked_add(base_rows, table.delta.size());
        if (!combined) {
            return std::unexpected(combined.error());
        }
        const auto row_count = *combined;
        auto segment = std::make_shared<detail::ColumnSegment>();
        segment->row_count = row_count;
        segment->columns.resize(table.columns.size());
        auto build_column = [&](std::size_t column) {
            auto& output = segment->columns[column];
            output.reserve(row_count);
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
        };
        concurrency::ParallelExecutor* executor = nullptr;
        if (context.database->max_workers > 1 && table.columns.size() > 1 && row_count >= 256) {
            const std::lock_guard lock(context.database->executor_mutex);
            if (!context.database->executor) {
                auto created = concurrency::ParallelExecutor::create(context.database->max_workers);
                if (!created) {
                    return std::unexpected(created.error());
                }
                context.database->executor = std::move(*created);
            }
            executor = context.database->executor.get();
        }
        if (executor) {
            auto completed = executor->parallel_for(table.columns.size(), build_column);
            if (!completed) {
                if (completed.error().code != ErrorCode::busy) {
                    return std::unexpected(completed.error());
                }
                // Busy is reported before any callback runs, so a serial attempt is safe.
                for (std::size_t column = 0; column < table.columns.size(); ++column) {
                    build_column(column);
                }
            }
        } else {
            for (std::size_t column = 0; column < table.columns.size(); ++column) {
                build_column(column);
            }
        }
        table.base = std::move(segment);
        table.delta.clear();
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
