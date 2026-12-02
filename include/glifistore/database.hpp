// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/types.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace glifistore {
namespace detail {
struct DatabaseState;
struct TransactionState;

inline constexpr std::size_t kMaxTextParameterBytes = 1024 * 1024;

[[nodiscard]] inline Result<Value> parameter(Value value) {
    return value;
}

template <typename T>
    requires std::convertible_to<T, std::string_view> && (!std::same_as<std::decay_t<T>, char*>) &&
             (!std::same_as<std::decay_t<T>, const char*>)
[[nodiscard]] Result<Value> parameter(T&& value) {
    const auto text = static_cast<std::string_view>(std::forward<T>(value));
    if (text.size() > kMaxTextParameterBytes) {
        return std::unexpected(Error{ErrorCode::limit, "text parameter exceeds 1 MiB"});
    }
    return Value(std::string(text));
}

[[nodiscard]] inline Result<Value> parameter(const char* value) {
    if (!value) {
        return Value{};
    }
    std::size_t bytes = 0;
    while (bytes <= kMaxTextParameterBytes && value[bytes] != '\0') {
        ++bytes;
    }
    return parameter(std::string_view(value, bytes));
}

[[nodiscard]] inline Result<Value> parameter(std::string&& value) {
    if (value.size() > kMaxTextParameterBytes) {
        return std::unexpected(Error{ErrorCode::limit, "text parameter exceeds 1 MiB"});
    }
    return Value(std::move(value));
}

[[nodiscard]] inline Result<Value> parameter(std::nullptr_t) {
    return Value{};
}

[[nodiscard]] inline Result<Value> parameter(bool value) {
    return Value(value);
}

template <std::signed_integral T> [[nodiscard]] Result<Value> parameter(T value) {
    using Bigint = std::numeric_limits<std::int64_t>;
    if constexpr (std::numeric_limits<T>::digits > Bigint::digits) {
        if (value < static_cast<T>(Bigint::min()) || value > static_cast<T>(Bigint::max())) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "signed parameter exceeds BIGINT range"});
        }
    }
    return Value(static_cast<std::int64_t>(value));
}

template <std::unsigned_integral T>
    requires(!std::same_as<T, bool>)
[[nodiscard]] Result<Value> parameter(T value) {
    using Bigint = std::numeric_limits<std::int64_t>;
    if constexpr (std::numeric_limits<T>::digits > Bigint::digits) {
        if (value > static_cast<T>(Bigint::max())) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "unsigned parameter exceeds BIGINT range"});
        }
    }
    return Value(static_cast<std::int64_t>(value));
}

template <std::floating_point T> [[nodiscard]] Result<Value> parameter(T value) {
    return Value(static_cast<double>(value));
}

template <TypedScalar T> [[nodiscard]] Result<Value> parameter(T value) {
    return Value(value);
}

template <typename T>
concept Parameter =
    std::same_as<std::remove_cvref_t<T>, Value> || std::same_as<std::remove_cvref_t<T>, std::nullptr_t> ||
    std::integral<std::remove_cvref_t<T>> || std::floating_point<std::remove_cvref_t<T>> ||
    TypedScalar<std::remove_cvref_t<T>> || std::convertible_to<T, std::string_view>;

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

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory to bind parameters"});
} catch (...) {
    return std::unexpected(Error{ErrorCode::execution, "parameter conversion failed"});
}
} // namespace detail

struct ParallelThresholds {
    std::size_t select_materialization_min_rows = 256;
    std::size_t select_materialization_min_cells = 4096;
    std::size_t select_scan_min_rows = 32768;
    std::size_t consolidation_min_rows = 256;
    std::size_t catalog_consolidation_min_cells = 512;
    std::size_t snapshot_min_shared_pages = 256;
    std::size_t snapshot_checksum_min_bytes = 4 * 1024 * 1024;
    std::size_t consolidation_range_min_rows = 32768;
    std::size_t select_projection_min_cells = 65536;
    std::size_t snapshot_wal_min_frames = 256;
};

struct DatabaseOptions {
    /// Total participants in an engine batch including the caller. 0 chooses at most 8, 1 is serial, maximum 16.
    std::size_t max_workers = 0;
    /// Opt in to parallel row materialization for eligible SELECTs on consolidated tables.
    bool enable_parallel_queries = false;
    /// Opt in to one batch spanning eligible tables during explicit consolidation.
    bool enable_catalog_wide_consolidation = false;
    /// Prefer paged persistence for an eligible small ROW table in a file database.
    /// Reopening an existing paged catalog retains its preference for that owner.
    bool enable_paged_bigint_rows = false;
    /// Parallel projections, bound predicates and exact counts for eligible SELECT queries.
    bool enable_parallel_select_scans = true;
    /// Split tall columns into row ranges during explicit consolidation.
    bool enable_parallel_consolidation_ranges = true;
    /// Compare eligible shared pages in parallel before a full snapshot commit.
    bool enable_parallel_snapshot_pages = true;
    /// Positive workload cutoffs fixed for the lifetime of the database owner.
    ParallelThresholds parallel_thresholds{};
    /// Exact parallel CRC32C on eligible full snapshot commits.
    bool enable_parallel_snapshot_checksum = true;
    /// Prepare frames in parallel for eligible full-snapshot WAL writes.
    bool enable_parallel_wal_frames = true;
};

/// A thread-confined transaction pins its read snapshot. Destruction rolls back private writes.
class Transaction {
  public:
    Transaction(Transaction&&) noexcept;
    Transaction& operator=(Transaction&&) noexcept;
    ~Transaction();
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    [[nodiscard]] Result<QueryResult> execute(std::string_view sql, std::span<const Value> parameters = {});
    [[nodiscard]] Result<QueryResult> query(std::string_view sql, std::span<const Value> parameters = {});

    template <detail::Parameter... Args>
        requires(sizeof...(Args) > 0)
    [[nodiscard]] Result<QueryResult> execute(std::string_view sql, Args&&... args) {
        auto parameters = detail::parameters(std::forward<Args>(args)...);
        if (!parameters) {
            return std::unexpected(std::move(parameters.error()));
        }
        return execute(sql, std::span<const Value>(*parameters));
    }

    [[nodiscard]] Result<void> commit();
    void rollback() noexcept;

  private:
    friend class Database;
    explicit Transaction(std::unique_ptr<detail::TransactionState> state);
    std::unique_ptr<detail::TransactionState> state_;
};

/// Embedded prototype. Database operations may run concurrently; transactions remain thread-confined.
class Database {
  public:
    [[nodiscard]] static Result<Database> open(const std::filesystem::path& path);
    [[nodiscard]] static Result<Database> open(const std::filesystem::path& path, DatabaseOptions options);
    Database(Database&&) noexcept = default;
    Database& operator=(Database&&) noexcept = default;
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    [[nodiscard]] Result<Transaction> begin_transaction() const;
    [[nodiscard]] Result<QueryResult> execute(std::string_view sql,
                                              std::span<const Value> parameters = {}) const;
    [[nodiscard]] Result<QueryResult> query(std::string_view sql,
                                            std::span<const Value> parameters = {}) const;

    template <detail::Parameter... Args>
        requires(sizeof...(Args) > 0)
    [[nodiscard]] Result<QueryResult> execute(std::string_view sql, Args&&... args) const {
        auto parameters = detail::parameters(std::forward<Args>(args)...);
        if (!parameters) {
            return std::unexpected(std::move(parameters.error()));
        }
        return execute(sql, std::span<const Value>(*parameters));
    }

    /// Explicit prototype consolidation; existing transactions retain their original immutable snapshot.
    [[nodiscard]] Result<void> consolidate() const;

  private:
    explicit Database(std::shared_ptr<detail::DatabaseState> state) : state_(std::move(state)) {}

    std::shared_ptr<detail::DatabaseState> state_;
};

} // namespace glifistore
