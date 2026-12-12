// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/// @file
/// @brief SQL values, column metadata, and query results.

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/scalars.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <variant>
#include <vector>

namespace glifistore {

/// @brief Owning SQL value. The active alternative determines its type.
/// @ingroup api_values
///
/// `std::monostate` represents SQL NULL. TEXT owns a `std::string`.
using Value = std::variant<std::monostate, std::int64_t, double, std::string, bool, Date, Timestamp, Decimal,
                           Time, TimeWithZone, TimestampWithZone, YearMonthInterval, DayTimeInterval>;
/// @brief Logical SQL types represented by table columns.
/// @ingroup api_values
enum class SqlType : std::uint8_t {
    bigint,
    real,
    text,
    boolean,
    date,
    timestamp,
    decimal,
    time,
    time_with_zone,
    timestamp_with_zone,
    year_month_interval,
    day_time_interval
};
/// @brief Physical storage intent recognized by the SQL frontend.
/// @ingroup api_values
enum class StorageMode : std::uint8_t {
    row,      ///< ROW intent.
    column,   ///< COLUMN intent.
    hybrid,   ///< HYBRID intent.
    automatic ///< Reserved for automatic placement. SQL reports ErrorCode::unsupported.
};

/// @brief Unit at the leading or trailing end of an interval qualifier.
/// @ingroup api_values
enum class IntervalField : std::uint8_t { year, month, day, hour, minute, second, unspecified = 255 };

/// @brief Unit range and optional leading precision of an INTERVAL column.
/// @ingroup api_values
///
/// Both endpoints are unspecified for the full qualifier of the interval family.
struct IntervalQualifier {
    IntervalField first = IntervalField::unspecified; ///< Leading field.
    IntervalField last = IntervalField::unspecified;  ///< Trailing field.
    /// Leading precision. Zero uses the existing bound on the coordinate's magnitude.
    std::uint8_t leading_precision = 0;
    /// Returns true when the two endpoints and the leading precision match.
    bool operator==(const IntervalQualifier&) const = default;
};

namespace detail {
template <typename T>
concept TypedScalar =
    std::same_as<T, Date> || std::same_as<T, Timestamp> || std::same_as<T, Decimal> ||
    std::same_as<T, Time> || std::same_as<T, TimeWithZone> || std::same_as<T, TimestampWithZone> ||
    std::same_as<T, YearMonthInterval> || std::same_as<T, DayTimeInterval>;
} // namespace detail

/// @brief Column declaration with type-specific bounds and constraints.
/// @ingroup api_values
struct Column {
    std::string name;             ///< Column identifier.
    SqlType type;                 ///< Logical column type.
    bool primary_key = false;     ///< Whether this column is the table's unary primary key.
    bool nullable = true;         ///< Whether the declared column admits SQL NULL.
    std::uint32_t max_length = 0; ///< Maximum TEXT bytes for VARCHAR. Zero leaves the column unqualified.
    std::uint8_t decimal_precision = 0;            ///< Declared DECIMAL precision.
    std::uint8_t decimal_scale = 0;                ///< Declared DECIMAL scale.
    std::uint8_t fractional_seconds_precision = 6; ///< Declared fractional digits for temporal values.
    IntervalQualifier interval_qualifier{};        ///< INTERVAL field range and leading precision.
};

/// @brief Owns the values in one result row.
/// @ingroup api_values
///
/// The row owns its cells independently of the database and transaction.
struct Row {
    std::vector<Value> values; ///< Values in result-column order.

    /// @brief Borrows a cell with the exact requested Value alternative.
    /// @tparam T The stored alternative, including `std::monostate` for SQL NULL.
    /// @param index Zero-based cell position.
    /// @return A reference wrapper for the const cell, or ErrorCode::invalid_argument
    /// if the index is outside the row or the alternative differs.
    ///
    /// After checking the Result, use `result->get()` to access the cell. Keep
    /// the owning row and cell alive, unchanged, and at the same address while
    /// using the reference. Reallocation of Row::values invalidates it.
    template <typename T>
        requires(std::same_as<T, std::monostate> || std::same_as<T, std::int64_t> ||
                 std::same_as<T, double> || std::same_as<T, std::string> || std::same_as<T, bool> ||
                 detail::TypedScalar<T>)
    [[nodiscard]] Result<std::reference_wrapper<const T>> get(std::size_t index) const {
        if (index >= values.size()) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "row index is out of range"});
        }
        const auto* value = std::get_if<T>(&values[index]);
        if (!value) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "row value type does not match requested type"});
        }
        return std::cref(*value);
    }
};

/// @brief Materialized statement result, independent of the database and transaction.
/// @ingroup api_values
struct QueryResult {
    std::vector<std::string> columns; ///< SELECT labels in projection order, even when there are no rows.
    std::vector<Row> rows;            ///< Owned SELECT rows.
    std::uint64_t affected_rows = 0;  ///< Mutation row count, zero when no count applies.

    /// Returns a const iterator to the first result row.
    auto begin() const {
        return rows.begin();
    }

    /// Returns a const iterator past the final result row.
    auto end() const {
        return rows.end();
    }
};

} // namespace glifistore
