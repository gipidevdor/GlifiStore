// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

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

using Value = std::variant<std::monostate, std::int64_t, double, std::string, bool, Date, Timestamp, Decimal,
                           Time, TimeWithZone, TimestampWithZone, YearMonthInterval, DayTimeInterval>;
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
enum class StorageMode : std::uint8_t { row, column, hybrid, automatic };

enum class IntervalField : std::uint8_t { year, month, day, hour, minute, second, unspecified = 255 };

struct IntervalQualifier {
    // Both endpoints are unspecified for the full qualifier of the interval family.
    IntervalField first = IntervalField::unspecified;
    IntervalField last = IntervalField::unspecified;
    // Zero retains the coordinate's existing magnitude bound.
    std::uint8_t leading_precision = 0;
    bool operator==(const IntervalQualifier&) const = default;
};

namespace detail {
template <typename T>
concept TypedScalar =
    std::same_as<T, Date> || std::same_as<T, Timestamp> || std::same_as<T, Decimal> ||
    std::same_as<T, Time> || std::same_as<T, TimeWithZone> || std::same_as<T, TimestampWithZone> ||
    std::same_as<T, YearMonthInterval> || std::same_as<T, DayTimeInterval>;
} // namespace detail

struct Column {
    std::string name;
    SqlType type;
    bool primary_key = false;
    bool nullable = true;
    std::uint32_t max_length = 0;
    std::uint8_t decimal_precision = 0;
    std::uint8_t decimal_scale = 0;
    std::uint8_t fractional_seconds_precision = 6;
    IntervalQualifier interval_qualifier{};
};

struct Row {
    std::vector<Value> values;

    /// Borrows one typed value until its row/value is mutated, relocated or destroyed.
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

struct QueryResult {
    std::vector<std::string> columns;
    std::vector<Row> rows;
    std::uint64_t affected_rows = 0;

    auto begin() const {
        return rows.begin();
    }

    auto end() const {
        return rows.end();
    }
};

} // namespace glifistore
