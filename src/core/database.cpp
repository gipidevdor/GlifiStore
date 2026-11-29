#include "glifistore/database.hpp"

#include "core/state.hpp"
#include "glifistore/sql/parser.hpp"

#include <limits>
#include <memory>
#include <mutex>
#include <utility>
#include <variant>

namespace glifistore {
namespace {

Result<void> publish(detail::TransactionState& transaction) {
    const auto owner = transaction.database;
    auto& database = *owner;
    const std::lock_guard lock(database.mutex);
    if (database.poisoned) {
        return std::unexpected(
            Error{ErrorCode::indeterminate, "database requires close and reopen after I/O failure"});
    }
    if (!transaction.working) {
        transaction.active = false;
        transaction.snapshot.reset();
        transaction.database.reset();
        return {};
    }
    if (database.current->generation != transaction.snapshot->generation) {
        transaction.active = false;
        transaction.working.reset();
        transaction.snapshot.reset();
        transaction.database.reset();
        return std::unexpected(Error{ErrorCode::conflict, "snapshot changed; transaction rolled back"});
    }
    if (database.current->generation == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(Error{ErrorCode::limit, "generation exhausted"});
    }
    transaction.working->generation = database.current->generation + 1;
    auto encoded = detail::encode_catalog(*transaction.working);
    if (!encoded) {
        return std::unexpected(encoded.error());
    }
    // Allocate the read generation before crossing the persistence boundary.
    auto next = std::make_shared<const detail::CatalogState>(*transaction.working);
    if (database.file) {
        const auto committed = database.file->commit(*encoded, next->generation);
        if (!committed) {
            if (committed.error().code == ErrorCode::indeterminate) {
                database.poisoned = true;
                transaction.active = false;
                transaction.working.reset();
                transaction.snapshot.reset();
                transaction.database.reset();
            }
            return std::unexpected(committed.error());
        }
    }
    database.current = std::move(next);
    transaction.active = false;
    transaction.working.reset();
    transaction.snapshot.reset();
    transaction.database.reset();
    return {};
}

Result<QueryResult> evaluate(detail::TransactionState* transaction, std::string_view input,
                             std::span<const Value> parameters, bool read_only) {
    if (!transaction || !transaction->active) {
        return std::unexpected(Error{ErrorCode::closed, "transaction is inactive"});
    }
    {
        const std::lock_guard lock(transaction->database->mutex);
        if (transaction->database->poisoned) {
            return std::unexpected(Error{ErrorCode::indeterminate, "database requires close and reopen"});
        }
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
        // The execution interface is mutable for DDL/DML; SELECT never mutates its catalog argument.
        auto view = visible;
        return detail::run_statement(view, *statement, parameters);
    }
    // A failed statement leaves both the snapshot and earlier successful statements untouched.
    auto candidate = std::make_unique<detail::CatalogState>(visible);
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

Result<Database> Database::open(const std::filesystem::path& path) {
    if (path.empty()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "database path is empty"});
    }
    auto state = std::make_shared<detail::DatabaseState>();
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
    state->current = std::move(catalog);
    return Database(std::move(state));
}

Result<Transaction> Database::begin_transaction() const {
    if (!state_) {
        return std::unexpected(Error{ErrorCode::closed, "database was moved"});
    }
    auto transaction = std::make_unique<detail::TransactionState>();
    const std::lock_guard lock(state_->mutex);
    if (state_->poisoned) {
        return std::unexpected(Error{ErrorCode::indeterminate, "database requires close and reopen"});
    }
    transaction->database = state_;
    transaction->snapshot = state_->current;
    return Transaction(std::move(transaction));
}

Result<QueryResult> Database::execute(std::string_view input, std::span<const Value> parameters) const {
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

Result<QueryResult> Database::query(std::string_view input, std::span<const Value> parameters) const {
    auto transaction = begin_transaction();
    if (!transaction) {
        return std::unexpected(transaction.error());
    }
    return transaction->query(input, parameters);
}

Result<void> Database::consolidate() const {
    auto transaction = begin_transaction();
    if (!transaction) {
        return std::unexpected(transaction.error());
    }
    auto& context = *transaction->state_;
    context.working = std::make_unique<detail::CatalogState>(*context.snapshot);
    bool changed = false;
    for (auto& [name, table] : context.working->tables) {
        if (table.storage == StorageMode::row || table.delta.empty()) {
            continue;
        }
        const auto rows = detail::materialize(table);
        auto segment = std::make_shared<detail::ColumnSegment>();
        segment->row_count = rows.size();
        segment->columns.resize(table.columns.size());
        for (std::size_t column = 0; column < table.columns.size(); ++column) {
            segment->columns[column].reserve(rows.size());
            for (const auto& row : rows) {
                segment->columns[column].push_back(row.values[column]);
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

Result<QueryResult> Transaction::execute(std::string_view input, std::span<const Value> parameters) {
    return evaluate(state_.get(), input, parameters, false);
}

Result<QueryResult> Transaction::query(std::string_view input, std::span<const Value> parameters) {
    return evaluate(state_.get(), input, parameters, true);
}

Result<void> Transaction::commit() {
    if (!state_ || !state_->active) {
        return std::unexpected(Error{ErrorCode::closed, "transaction is inactive"});
    }
    return publish(*state_);
}

void Transaction::rollback() noexcept {
    state_.reset();
}

} // namespace glifistore
