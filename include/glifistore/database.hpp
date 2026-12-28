// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/// @file
/// @brief Embedded database handles, transactions, and execution options.

#pragma once

#include "glifistore/commit_metrics.hpp"
#include "glifistore/error.hpp"
#include "glifistore/types.hpp"

#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore {
namespace detail {
struct DatabaseState;
struct TransactionState;
struct QueryPageState;
struct PreparedSyntax;
struct StatementInput;

inline constexpr std::size_t kMaxTextParameterBytes = 1024 * 1024;

/// Check the extent of borrowed TEXT before copying its owning variant.
[[nodiscard]] inline Result<Value> parameter(const Value& value) {
    if (const auto* text = std::get_if<std::string>(&value); text && text->size() > kMaxTextParameterBytes) {
        return failure_with_optional_text(ErrorCode::limit, "text parameter exceeds 1 MiB");
    }
    return value;
}

/// Transfer the owned variant to the checked statement boundary.
[[nodiscard]] inline Result<Value> parameter(Value&& value) {
    return std::move(value);
}

/// Check the borrowed text length before copying it into an owning parameter.
template <typename T>
    requires std::convertible_to<T, std::string_view> && (!std::same_as<std::decay_t<T>, char*>) &&
             (!std::same_as<std::decay_t<T>, const char*>)
[[nodiscard]] Result<Value> parameter(T&& value) {
    const auto text = static_cast<std::string_view>(std::forward<T>(value));
    if (text.size() > kMaxTextParameterBytes) {
        return failure_with_optional_text(ErrorCode::limit, "text parameter exceeds 1 MiB");
    }
    return Value(std::string(text));
}

/// Map a null pointer to NULL and bound the terminator scan.
template <typename Pointer>
    requires(std::same_as<std::remove_cvref_t<Pointer>, char*> ||
             std::same_as<std::remove_cvref_t<Pointer>, const char*>)
[[nodiscard]] Result<Value> parameter(Pointer&& pointer) {
    const char* value = pointer;
    if (!value) {
        return Value{};
    }
    std::size_t bytes = 0;
    while (bytes <= kMaxTextParameterBytes && value[bytes] != '\0') {
        ++bytes;
    }
    return parameter(std::string_view(value, bytes));
}

/// Keep the array extent when looking for its first C-string terminator.
template <std::size_t N> [[nodiscard]] Result<Value> parameter(const char (&value)[N]) {
    constexpr auto scan_bytes = N <= kMaxTextParameterBytes ? N : kMaxTextParameterBytes + 1;
    const std::string_view text(value, scan_bytes);
    if (const auto end = text.find('\0'); end != text.npos) {
        return parameter(text.substr(0, end));
    }
    if constexpr (N <= kMaxTextParameterBytes) {
        return failure_with_optional_text(ErrorCode::invalid_argument,
                                          "character array has no C string terminator");
    }
    return failure_with_optional_text(ErrorCode::limit, "text parameter exceeds 1 MiB");
}

/// Move admitted text into the parameter without another string copy.
[[nodiscard]] inline Result<Value> parameter(std::string&& value) {
    if (value.size() > kMaxTextParameterBytes) {
        return failure_with_optional_text(ErrorCode::limit, "text parameter exceeds 1 MiB");
    }
    return Value(std::move(value));
}

/// Encode a null pointer literal as the SQL NULL alternative.
[[nodiscard]] inline Result<Value> parameter(std::nullptr_t) {
    return Value{};
}

/// Keep Boolean arguments distinct from integral arguments.
[[nodiscard]] inline Result<Value> parameter(bool value) {
    return Value(value);
}

/// Check wider signed inputs before converting to the BIGINT coordinate.
template <std::signed_integral T> [[nodiscard]] Result<Value> parameter(T value) {
    using Bigint = std::numeric_limits<std::int64_t>;
    if constexpr (std::numeric_limits<T>::digits > Bigint::digits) {
        if (value < static_cast<T>(Bigint::min()) || value > static_cast<T>(Bigint::max())) {
            return failure_with_optional_text(ErrorCode::invalid_argument,
                                              "signed parameter exceeds BIGINT range");
        }
    }
    return Value(static_cast<std::int64_t>(value));
}

/// Bound unsigned inputs by the positive BIGINT endpoint before conversion.
template <std::unsigned_integral T>
    requires(!std::same_as<T, bool>)
[[nodiscard]] Result<Value> parameter(T value) {
    using Bigint = std::numeric_limits<std::int64_t>;
    if constexpr (std::numeric_limits<T>::digits > Bigint::digits) {
        if (value > static_cast<T>(Bigint::max())) {
            return failure_with_optional_text(ErrorCode::invalid_argument,
                                              "unsigned parameter exceeds BIGINT range");
        }
    }
    return Value(static_cast<std::int64_t>(value));
}

/// Normalize approximate arguments to the DOUBLE alternative.
template <std::floating_point T> [[nodiscard]] Result<Value> parameter(T value) {
    return Value(static_cast<double>(value));
}

/// Preserve the typed scalar alternative and coordinate.
template <TypedScalar T> [[nodiscard]] Result<Value> parameter(T value) {
    return Value(value);
}

template <typename T>
concept Parameter =
    std::same_as<std::remove_cvref_t<T>, Value> || std::same_as<std::remove_cvref_t<T>, std::nullptr_t> ||
    std::integral<std::remove_cvref_t<T>> || std::floating_point<std::remove_cvref_t<T>> ||
    TypedScalar<std::remove_cvref_t<T>> || std::convertible_to<T, std::string_view>;

/// A single, nonvolatile Value lvalue can supply the span's owning cell directly.
template <typename... Args>
concept SingleBorrowedValue =
    sizeof...(Args) == 1 && ((std::same_as<Args, Value&> || std::same_as<Args, const Value&>) && ...);

/// Own arguments in call order and retain the first conversion diagnostic.
template <Parameter... Args> [[nodiscard]] Result<std::vector<Value>> parameters(Args&&... args) try {
    std::vector<Value> result;
    result.reserve(sizeof...(Args));
    std::optional<Error> error;
    auto append = [&](auto&& argument) {
        if (error) {
            return;
        }
        auto value = parameter(std::forward<decltype(argument)>(argument));
        if (!value) {
            error = std::move(value.error());
            return;
        }
        result.push_back(std::move(*value));
    };
    (append(std::forward<Args>(args)), ...);
    if (error) {
        return std::unexpected(std::move(*error));
    }
    return result;
} catch (const std::bad_alloc&) {

    return failure_with_optional_text(ErrorCode::limit, "insufficient memory to bind parameters");
} catch (...) {
    return failure_with_optional_text(ErrorCode::execution, "parameter conversion failed");
}

/// Keep temporary bound cells through the synchronous span invocation.
template <typename Owner, typename Input, Parameter... Args>
    requires requires(Owner& owner, const Input& sql, std::span<const Value> cells) {
        { owner.execute(sql, cells) } -> std::same_as<Result<QueryResult>>;
    }
[[nodiscard]] Result<QueryResult> execute_bound(Owner& owner, const Input& sql, Args&&... args) {
    if constexpr (SingleBorrowedValue<Args...>) {
        return owner.execute(sql, std::span<const Value>{std::addressof(args)..., 1});
    } else {
        auto bound = parameters(std::forward<Args>(args)...);
        if (!bound) {
            return std::unexpected(std::move(bound.error()));
        }
        return owner.execute(sql, std::span<const Value>{*bound});
    }
}
} // namespace detail

/// @brief Immutable SQL syntax shared by copies without pinning a connection or snapshot.
/// @ingroup api_database
///
/// Calls can share const handles across threads. Serialize movement and assignment against use.
/// Catalog binding, parameters, work, errors and transaction authority belong to each invocation.
class PreparedStatement {
  public:
    /// Whether this handle owns a parsed statement.
    [[nodiscard]] bool valid() const noexcept {
        return static_cast<bool>(syntax_);
    }

    /// True for a live SELECT. False for mutations and moved handles.
    [[nodiscard]] bool read_only() const noexcept;
    /// Count of positional markers across all blocks. Zero after move.
    [[nodiscard]] std::size_t parameter_count() const noexcept;

  private:
    friend class Database;
    friend struct detail::StatementInput;

    explicit PreparedStatement(std::shared_ptr<const detail::PreparedSyntax> syntax) noexcept
        : syntax_(std::move(syntax)) {}

    std::shared_ptr<const detail::PreparedSyntax> syntax_;
};

/// @brief Caller-owned admission guards for a single autocommit SELECT.
/// @ingroup api_database
///
/// By default checks end at admission. Opt in to cooperative checks during execution.
/// Native I/O and private operators can delay observation. Writes keep their outcome rules.
struct ReadAdmission {
    /// Absolute monotonic cutoff. The maximum value disables the deadline.
    std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::time_point::max();
    /// Caller cancellation for this request only. An empty token never requests stop.
    std::stop_token stop{};
    /// Also check during initial file-gate contention, after complete file scan quanta
    /// and before successful delivery on every backend.
    bool check_execution = false;
};

/// @brief Positive workload thresholds for parallel execution.
/// @ingroup api_database
struct ParallelThresholds {
    /// Minimum consolidated base rows for SELECT row materialization.
    std::size_t select_materialization_min_rows = 256;
    /// Minimum consolidated base cells for SELECT row materialization.
    std::size_t select_materialization_min_cells = 4096;
    /// Minimum rows for eligible predicate and aggregate scans.
    std::size_t select_scan_min_rows = 32768;
    /// Minimum table rows for per-column consolidation and minimum rows per range task.
    std::size_t consolidation_min_rows = 256;
    /// Minimum cells across eligible tables for a catalog-wide consolidation batch.
    std::size_t catalog_consolidation_min_cells = 512;
    /// Minimum table rows for consolidation that splits columns into ranges.
    std::size_t consolidation_range_min_rows = 32768;
    /// Minimum selected result cells for eligible parallel fixed-width projections.
    std::size_t select_projection_min_cells = 65536;
    /// Minimum inspected rows for eligible bulk predicate preparation.
    std::size_t write_preparation_min_rows = 16384;
    /// Minimum incoming key cells for parallel composite append preparation.
    std::size_t append_preparation_min_key_cells = 4096;
};

/// @brief Worker limits and execution preferences fixed at database open.
/// @ingroup api_database
///
/// Parallel work shares one executor. When a batch cannot be admitted because
/// the executor is busy, the operation continues on the caller thread.
struct DatabaseOptions {
    /// Maximum participants per engine batch, including the caller, and the number of
    /// independent durable SELECT cache lanes. Zero selects one to eight based on hardware
    /// concurrency. One runs serially. The maximum is 16.
    std::size_t max_workers = 0;
    /// Opt in to parallel row materialization for eligible SELECTs on consolidated tables.
    bool enable_parallel_queries = false;
    /// Opt in to one batch spanning eligible tables during explicit consolidation.
    bool enable_catalog_wide_consolidation = false;
    /// Enable parallel projections, bound predicates and exact reductions on eligible resident inputs.
    bool enable_parallel_select_scans = true;
    /// Split tall columns into row ranges during explicit consolidation.
    bool enable_parallel_consolidation_ranges = true;
    /// Positive workload cutoffs fixed for the lifetime of the database owner.
    ParallelThresholds parallel_thresholds{};
    /// Prepare eligible bulk mutation inputs in parallel.
    bool enable_parallel_writes = true;
    /// Stage eligible durable fixed-coordinate consolidation in bounded private groups.
    bool enable_paged_consolidation = false;
    /// Retain a bounded prefix of fully installed durable redo until checkpoint.
    bool retain_small_redo = false;
    /// Use a sealed intent for admitted large fresh-tail durable commits.
    bool enable_tail_intent = false;
    /// Admit metadata-only COW intent for fresh-tail durable commits.
    bool enable_cow_commit = false;
    /// Coalesce compatible bounded primary-predicate UPDATE and DELETE commits.
    bool enable_group_commit = false;
    /// Defer home synchronization for bounded fresh redo, or retirement for fully synchronized fallback.
    bool enable_deferred_checkpoint = false;
    /// Automatically select checked metadata COW for large fresh tails (at least 4096 full frames).
    /// Disable to retain ordinary bulk redo unless explicit enable_cow_commit requests COW.
    /// An explicitly selected sealed intent excludes this automatic policy.
    bool enable_large_cow_commit = true;
    /// Automatically select the bounded small deferred redo profile for admitted commits.
    /// Explicit retained-redo, sealed-tail and COW preferences take precedence.
    bool enable_small_deferred_commit = true;
    /// Admit existing bounded group publication when prospective compatible writers overlap.
    /// The explicit group preference retains its original admission policy.
    bool enable_automatic_group_commit = true;
    /// Minimum generation distance between sparse releases on explicit checkpoints.
    /// Zero disables scheduling. The first interval counts from generation zero on each open.
    std::uint64_t checkpoint_release_interval = 0;
    /// Measure physical publication I/O and waits on this owner. Off by default.
    bool collect_commit_metrics = false;
    /// Maximum callers queued for durable SELECT lanes, including private mutation staging.
    /// Zero admits only immediately free lanes. A full queue returns busy. Maximum 65536.
    std::size_t max_waiting_readers = 64;
    /// Opt in to checking disjoint BIGINT ranges after an INNER join's equality preview overflows.
    /// No default performance qualification. The original work and result limits still apply.
    bool enable_join_window_pruning = false;
};

/// @brief Move-only reader for a completed SQL statement result.
/// @ingroup api_database
///
/// The reader owns its result independently of the database and transaction.
/// Statement execution completes before the reader is returned. Calls on a
/// reader are confined to one thread. Delivered rows own their values.
class QueryPages {
  public:
    /// Transfer the result reader and close the source handle.
    QueryPages(QueryPages&&) noexcept;
    /// Release the current result and take ownership from the source handle.
    QueryPages& operator=(QueryPages&&) noexcept;
    /// Release pending rows and any private result storage.
    ~QueryPages();
    QueryPages(const QueryPages&) = delete;
    QueryPages& operator=(const QueryPages&) = delete;

    /// Borrow the result labels while this reader retains its result.
    [[nodiscard]] std::span<const std::string> columns() const noexcept;

    /// Return the statement's mutation count, or zero for a SELECT.
    [[nodiscard]] std::uint64_t affected_rows() const noexcept;

    /// Return the next owned batch, or an empty optional at end of stream.
    /// A batch has up to 256 rows and a 2 MiB logical payload budget. An admitted
    /// row above that budget is returned alone. A failed pull keeps the current
    /// position. A moved-from reader is closed.
    [[nodiscard]] Result<std::optional<std::vector<Row>>> next();

  private:
    friend class Database;
    friend class Transaction;

    explicit QueryPages(std::unique_ptr<detail::QueryPageState> state) noexcept;
    [[nodiscard]] static Result<QueryPages> prepare(bool disk);
    [[nodiscard]] Result<void> publish(QueryResult result);

    std::unique_ptr<detail::QueryPageState> state_;
};

/// @brief Move-only, thread-confined transaction.
/// @ingroup api_database
///
/// Pins a committed snapshot and sees its own successful writes. Other commits
/// leave that view unchanged. The transaction retains the database state while
/// active. Destruction discards uncommitted changes. Result rows own their values
/// independently of the transaction.
class Transaction {
  public:
    /// Transfers the transaction, leaving the source inactive.
    Transaction(Transaction&&) noexcept;
    /// Discards private changes on the destination and transfers the source transaction.
    Transaction& operator=(Transaction&&) noexcept;
    /// Releases the snapshot and discards any uncommitted changes.
    ~Transaction();
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    /// @brief Executes one SQL statement against the transaction's view.
    /// @param sql SQL text borrowed for the call.
    /// @param parameters Values bound to positional `?` markers in order.
    /// @return Rows or a mutation count on success, or a statement error. A failed
    /// statement leaves earlier successful changes intact.
    [[nodiscard]] Result<QueryResult> execute(std::string_view sql, std::span<const Value> parameters = {});

    /// @brief Executes one SELECT against the transaction's view.
    /// @param sql SELECT text borrowed for the call.
    /// @param parameters Values bound to positional `?` markers in order.
    /// @return Owned result rows or an error. A valid non-SELECT statement returns
    /// ErrorCode::invalid_argument.
    [[nodiscard]] Result<QueryResult> query(std::string_view sql, std::span<const Value> parameters = {});

    /// Execute a SELECT against this transaction and deliver its result in owned pages.
    [[nodiscard]] Result<QueryPages> query_pages(std::string_view sql,
                                                 std::span<const Value> parameters = {});

    /// Execute a statement in this transaction and deliver its result in owned pages.
    [[nodiscard]] Result<QueryPages> execute_pages(std::string_view sql,
                                                   std::span<const Value> parameters = {});

    /// Run an immutable statement with new positional arguments.
    [[nodiscard]] Result<QueryResult> execute(const PreparedStatement& statement,
                                              std::span<const Value> parameters = {});
    /// Run a prepared SELECT, rejecting any other verb before its first effect.
    [[nodiscard]] Result<QueryResult> query(const PreparedStatement& statement,
                                            std::span<const Value> parameters = {});
    /// Run a prepared SELECT and deliver its result through owned pages.
    [[nodiscard]] Result<QueryPages> query_pages(const PreparedStatement& statement,
                                                 std::span<const Value> parameters = {});
    /// Run a prepared program once and return the owning result pages.
    [[nodiscard]] Result<QueryPages> execute_pages(const PreparedStatement& statement,
                                                   std::span<const Value> parameters = {});

    /// @brief Binds typed arguments and executes one statement in this transaction.
    /// @tparam Args Supported scalar argument types.
    /// @param sql SQL text borrowed for the call.
    /// @param args Arguments bound to positional `?` markers in order.
    /// @return The statement result or an error. Binding completes before execution.
    /// @see Database::execute
    template <detail::Parameter... Args>
        requires(sizeof...(Args) > 0)
    [[nodiscard]] Result<QueryResult> execute(std::string_view sql, Args&&... args) {
        return detail::execute_bound(*this, sql, std::forward<Args>(args)...);
    }

    /// Bind native arguments in encounter order and invoke this reusable program.
    template <detail::Parameter... Args>
        requires(sizeof...(Args) > 0)
    [[nodiscard]] Result<QueryResult> execute(const PreparedStatement& statement, Args&&... args) {
        return detail::execute_bound(*this, statement, std::forward<Args>(args)...);
    }

    /// @brief Commits staged changes and closes the transaction on success.
    /// @return Success or a checked failure. An inactive transaction returns
    /// ErrorCode::closed. A dependency conflict discards the private changes and
    /// closes the transaction. A definite persistence rejection keeps the
    /// transaction active for retry or rollback.
    ///
    /// A commit without staged changes releases its snapshot on success.
    /// A file-backed write publishes the new SQL snapshot after its V3 commit
    /// succeeds. An indeterminate outcome from this transaction's own armed publication
    /// closes it. Observing an already poisoned owner leaves the unsubmitted
    /// transaction active for rollback. In either case release the database
    /// owner and its remaining transactions, then reopen and reconcile the
    /// result before retrying.
    [[nodiscard]] Result<void> commit();

    /// Commit with the same outcome as commit() and return this call's physical receipt.
    /// Empty without an instrumented file mutation. Group members share the complete
    /// generation totals. The returned copy survives later writes on this owner.
    [[nodiscard]] Result<std::optional<CommitMetrics>> commit_with_metrics();

    /// @brief Discards private changes and releases the snapshot.
    ///
    /// Rollback closes the transaction by releasing its private state. It is
    /// safe on an inactive transaction and issues no compensating database write.
    void rollback() noexcept;

  private:
    friend class Database;
    /// Take exclusive ownership of the transaction's private state.
    explicit Transaction(std::unique_ptr<detail::TransactionState> state);
    [[nodiscard]] Result<QueryPages> statement_pages(const detail::StatementInput& sql,
                                                     std::span<const Value> parameters, bool read_only);
    std::unique_ptr<detail::TransactionState> state_;
};

/// @brief Move-only handle to an embedded database.
/// @ingroup api_database
///
/// Concurrent calls may share one open Database and use distinct transactions.
/// Transactions are thread-confined, and writers serialize commit. Keep the
/// handle alive and stationary during calls on it. Transactions retain the
/// database state while active. File databases admit one live owner and use a
/// V3 main file with a redo log at the same path plus `.wal`.
/// See @ref storage_format for the file layout and recovery contract.
class Database {
  public:
    /// @brief Opens or creates a database with default options.
    /// @param path File path or `:memory:` for an independent in-memory database.
    /// @return The owning handle or an open error.
    [[nodiscard]] static Result<Database> open(const std::filesystem::path& path);

    /// @brief Opens or creates a database with explicit options.
    /// @param path File path or `:memory:` for an independent in-memory database.
    /// @param options Worker limits and execution preferences.
    /// @return The owning handle or an error. An empty path, more than 16
    /// participants, or a zero workload threshold returns ErrorCode::invalid_argument.
    ///
    /// An existing main file must have a valid V3 anchor before the redo log
    /// is opened. An earlier envelope returns ErrorCode::corruption and preserves
    /// the main file and any log. File open recovers admitted redo, checks
    /// catalog names, descriptors and schemas, and publishes the selected epoch.
    /// SELECT statements read the row, index and column pages required by their
    /// shape. A descendant can report a read error after open succeeds.
    /// A durable transaction retains its epoch and can fault in its own
    /// pages after a later commit. It sees successful private writes through
    /// its own overlay.
    /// An absent path can create a fresh V3 database. The `:memory:` name
    /// uses process memory only.
    [[nodiscard]] static Result<Database> open(const std::filesystem::path& path, DatabaseOptions options);

    /// Transfers ownership, leaving the source handle closed.
    Database(Database&&) noexcept = default;
    /// Transfers ownership and releases the destination's prior ownership.
    Database& operator=(Database&&) noexcept = default;
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    /// @brief Pins the current committed snapshot for a new transaction.
    /// @return A thread-confined transaction or an error. Bounded snapshot
    /// acquisition can return ErrorCode::busy under contention.
    [[nodiscard]] Result<Transaction> begin_transaction() const;

    /// Parse one SQL statement and own its syntax. Table, column and value checks run on each use.
    /// The program can outlive the submitting owner and accepts the usual SQL size limits.
    [[nodiscard]] Result<PreparedStatement> prepare(std::string_view sql) const;

    /// @brief Executes and commits one SQL statement in an implicit transaction.
    /// @param sql SQL text borrowed for the call.
    /// @param parameters Values bound to positional `?` markers in order.
    /// @return Owned SELECT rows or a mutation count after success, or an error
    /// from snapshot acquisition, statement execution, or commit.
    ///
    /// Repeating admitted ASCII SQL of at most 1 KiB can reuse a parsed
    /// statement from the calling thread's one-entry cache. Eligible
    /// positional INSERT statements can qualify up to 2 KiB. Reuse requires
    /// an exact byte match. Bindings and catalog-dependent evaluation occur
    /// on each call.
    [[nodiscard]] Result<QueryResult> execute(std::string_view sql,
                                              std::span<const Value> parameters = {}) const;

    /// @brief Executes one SELECT against a committed snapshot.
    /// @param sql SELECT text borrowed for the call.
    /// @param parameters Values bound to positional `?` markers in order.
    /// @return Owned result rows or an error. A valid non-SELECT statement returns
    /// ErrorCode::invalid_argument.
    [[nodiscard]] Result<QueryResult> query(std::string_view sql,
                                            std::span<const Value> parameters = {}) const;

    /// Withdraw this SELECT from reader admission on stop or expiry. A full queue still reports busy.
    /// Execution checks permit withdrawal during initial file-gate contention. No hard time bound applies.
    [[nodiscard]] Result<QueryResult> query_with_admission(std::string_view sql,
                                                           const ReadAdmission& admission,
                                                           std::span<const Value> parameters = {}) const;
    /// Apply the same reader admission to an immutable SELECT with fresh positional arguments.
    [[nodiscard]] Result<QueryResult> query_with_admission(const PreparedStatement& statement,
                                                           const ReadAdmission& admission,
                                                           std::span<const Value> parameters = {}) const;

    /// Describe the bound SELECT tree on a fresh snapshot. No row-producing stage runs.
    /// Each row gives step, parent, operator, number of admitted equality keys and guarded detail.
    /// Binding can read file metadata. Runtime choices and reached row failures remain data dependent.
    [[nodiscard]] Result<QueryResult> explain(std::string_view sql,
                                              std::span<const Value> parameters = {}) const;
    /// Describe the current bindings and alternatives of one reusable SELECT.
    [[nodiscard]] Result<QueryResult> explain(const PreparedStatement& statement,
                                              std::span<const Value> parameters = {}) const;

    /// Execute a SELECT against a committed snapshot and deliver its result in owned pages.
    [[nodiscard]] Result<QueryPages> query_pages(std::string_view sql,
                                                 std::span<const Value> parameters = {}) const;

    /// Execute and commit one statement, then deliver its result in owned pages.
    [[nodiscard]] Result<QueryPages> execute_pages(std::string_view sql,
                                                   std::span<const Value> parameters = {}) const;

    /// Run an immutable statement with new positional arguments.
    [[nodiscard]] Result<QueryResult> execute(const PreparedStatement& statement,
                                              std::span<const Value> parameters = {}) const;
    /// Run a prepared SELECT, rejecting any other verb before its first effect.
    [[nodiscard]] Result<QueryResult> query(const PreparedStatement& statement,
                                            std::span<const Value> parameters = {}) const;
    /// Run a prepared SELECT and deliver its result through owned pages.
    [[nodiscard]] Result<QueryPages> query_pages(const PreparedStatement& statement,
                                                 std::span<const Value> parameters = {}) const;
    /// Run a prepared program once and return the owning result pages.
    [[nodiscard]] Result<QueryPages> execute_pages(const PreparedStatement& statement,
                                                   std::span<const Value> parameters = {}) const;

    /// @brief Binds typed arguments and executes one statement in an implicit transaction.
    /// @tparam Args Supported scalar argument types.
    /// @param sql SQL text borrowed for the call.
    /// @param args Arguments bound to positional `?` markers in order.
    /// @return The statement result after success, or a binding, execution, or commit error.
    ///
    /// Integers must fit in BIGINT, floating-point arguments map to double,
    /// Boolean and GlifiStore scalar arguments retain their types, and text
    /// arguments are limited to 1 MiB. Null C-string pointers and `nullptr` bind
    /// SQL NULL. A non-null C string must point to valid null-terminated storage.
    /// Character arrays are checked within their fixed extent for a terminator.
    /// Binding checks the byte limit before copying a TEXT value.
    template <detail::Parameter... Args>
        requires(sizeof...(Args) > 0)
    [[nodiscard]] Result<QueryResult> execute(std::string_view sql, Args&&... args) const {
        return detail::execute_bound(*this, sql, std::forward<Args>(args)...);
    }

    /// Bind native arguments in encounter order and invoke this reusable program.
    template <detail::Parameter... Args>
        requires(sizeof...(Args) > 0)
    [[nodiscard]] Result<QueryResult> execute(const PreparedStatement& statement, Args&&... args) const {
        return detail::execute_bound(*this, statement, std::forward<Args>(args)...);
    }

    /// @brief Consolidates row deltas for COLUMN and HYBRID tables in one transaction.
    /// @return Success or a consolidation or commit error. Allocation failure while
    /// preparing column segments returns ErrorCode::limit. Existing transactions
    /// retain their pinned snapshots.
    ///
    /// A successful call with eligible rows publishes their column layout. A
    /// file-backed commit records that layout in the next V3 generation.
    /// An empty eligible set returns success without publishing a generation.
    [[nodiscard]] Result<void> consolidate() const;

    /// @brief Synchronize any deferred home boundary, retire durable redo and synchronize the WAL.
    /// @return Success or a checked I/O failure; retry is safe for a healthy owner.
    /// Memory databases have no durable redo. A checkpoint creates no SQL generation.
    /// With checkpoint_release_interval enabled, a pinned reader defers maintenance.
    /// A sparse maintenance error can follow successful durable redo retirement.
    [[nodiscard]] Result<void> checkpoint() const;

    /// @brief Settle mandatory redo work when at least minimum_records physical records are pending.
    /// @return True after successful settlement, false below threshold or in memory. Zero is invalid.
    /// An installed standalone record counts once. An empty sidecar binding contributes zero.
    /// A failed retirement keeps its count until the final WAL synchronization succeeds.
    /// Waits for writer authority. A hit excludes readers through durable home installation.
    /// Readers may overlap WAL retirement while the writer remains held. Never schedules sparse release.
    [[nodiscard]] Result<bool> checkpoint_if_needed(std::size_t minimum_records) const;

    /// @brief Apply the same checkpoint threshold with one immediate attempt at each required lock.
    /// @return Busy if the writer or required file gate cannot be acquired. False only below threshold.
    /// Zero is invalid. Once admitted, settlement performs synchronous I/O and can block.
    [[nodiscard]] Result<bool> try_checkpoint_if_needed(std::size_t minimum_records) const;

    /// Last acknowledged physical publication on this owner, possibly shared by multiple callers.
    /// Empty when disabled, in memory, or before the first publication. Waits for active writers.
    [[nodiscard]] Result<std::optional<CommitMetrics>> last_commit_metrics() const;

    /// @brief Check the current durable generation, including catalog and index coverage.
    /// Reconstructs all live rows under exclusive access. Private edits stay outside the audit.
    /// Returns unsupported in memory. Recovery and resource limits apply.
    [[nodiscard]] Result<void> check_integrity() const;

    /// @brief Verify and copy the committed V3 generation to a fresh main path and its own empty WAL.
    /// The caller controls a stable private directory and reserves the destination plus .wal and .tmp.
    /// Audit and checkpoint exclude readers. Copy and installation admit readers while writers wait.
    /// ErrorCode::indeterminate can concern the installed target alone. Quarantine that
    /// pair and validate an isolated working copy. A poisoned source requires its own reopen.
    [[nodiscard]] Result<void> backup_to(const std::filesystem::path& destination) const;

    /// @brief Certify unreachable V3 file pages for reuse by later commits.
    /// @return Number of new Reserve credits, or a checked error. An older retained
    /// snapshot can return ErrorCode::busy. Memory databases return ErrorCode::unsupported.
    ///
    /// Reclamation preserves the main file extent and the logical catalog.
    [[nodiscard]] Result<std::size_t> reclaim_pages() const;

    /// @brief Request sparse deallocation of unreachable V3 file ranges after checkpoint.
    /// @return Submitted page count, including existing holes, or a checked failure. Retained
    /// older readers can return busy. Memory owners and unsupported filesystems return unsupported.
    /// The logical extent, generation and reuse permissions are preserved. A native failure may
    /// leave part of the unreachable storage deallocated. Retry performs a fresh proof.
    [[nodiscard]] Result<std::size_t> release_unreachable_space() const;

  private:
    /// Share the database state created by the checked open factory.
    explicit Database(std::shared_ptr<detail::DatabaseState> state) : state_(std::move(state)) {}

    [[nodiscard]] Result<QueryResult> execute_statement(const detail::StatementInput& sql,
                                                        std::span<const Value> parameters,
                                                        detail::QueryPageState* page_state) const;
    [[nodiscard]] Result<QueryPages> statement_pages(const detail::StatementInput& sql,
                                                     std::span<const Value> parameters, bool read_only) const;

    std::shared_ptr<detail::DatabaseState> state_;
};

} // namespace glifistore
