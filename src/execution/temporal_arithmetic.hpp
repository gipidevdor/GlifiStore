// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <algorithm>
#include <chrono>
#include <concepts>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>

namespace glifistore::detail {

/// Identify the two interval families before selecting coordinate arithmetic.
constexpr bool is_interval(SqlType type) noexcept {
    return type == SqlType::year_month_interval || type == SqlType::day_time_interval;
}

namespace temporal_arithmetic_detail {

/// Identify clock types that wrap within one day.
constexpr bool is_clock(SqlType type) noexcept {
    return type == SqlType::time || type == SqlType::time_with_zone;
}

/// Recognize civil and zoned values that represent a date or clock.
constexpr bool is_datetime(SqlType type) noexcept {
    return is_clock(type) || type == SqlType::date || type == SqlType::timestamp ||
           type == SqlType::timestamp_with_zone;
}

} // namespace temporal_arithmetic_detail

/// Admit the interval and datetime types used by the arithmetic binder.
constexpr bool is_temporal(SqlType type) noexcept {
    return is_interval(type) || temporal_arithmetic_detail::is_datetime(type);
}

/// Normalize commutative operands and infer only the supported temporal result types.
constexpr std::optional<SqlType> temporal_arithmetic_type(SqlType left, SqlType right,
                                                          char operation) noexcept {
    using namespace temporal_arithmetic_detail;
    if (operation == '*' && left == SqlType::bigint) {
        std::swap(left, right);
    }
    if (operation == '*' || operation == '/') {
        return is_interval(left) && right == SqlType::bigint ? std::optional{left} : std::nullopt;
    }
    if (operation != '+' && operation != '-') {
        return std::nullopt;
    }
    if (left == right && is_interval(left)) {
        return left;
    }
    if (operation == '-' && left == right && is_datetime(left)) {
        return SqlType::day_time_interval;
    }
    if (operation == '+' && is_interval(left)) {
        std::swap(left, right);
    }
    if (!is_datetime(left) || !is_interval(right)) {
        return std::nullopt;
    }
    if (right == SqlType::day_time_interval) {
        return left == SqlType::date ? SqlType::timestamp : left;
    }
    return is_clock(left) ? std::nullopt : std::optional{left};
}

namespace temporal_arithmetic_detail {

constexpr auto kMicrosecondsPerDay =
    std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::days{1}).count();
constexpr auto kFirstYear = 1;
constexpr auto kLastYear = 9999;
constexpr std::int64_t kLastMonth = (kLastYear - kFirstYear) * 12 + 11;

/// Check the available signed headroom before adding temporal coordinates.
[[nodiscard]] inline Result<std::int64_t> checked_sum(std::int64_t value, std::int64_t delta) {
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    if ((delta > 0 && value > maximum - delta) || (delta < 0 && value < minimum - delta)) {
        return std::unexpected(Error{ErrorCode::limit, "temporal arithmetic exceeds the coordinate range"});
    }
    return value + delta;
}

/// Convert absolute magnitude through a representable negation at the signed minimum.
constexpr std::uint64_t magnitude(std::int64_t value) noexcept {
    return value < 0 ? static_cast<std::uint64_t>(-(value + 1)) + 1 : static_cast<std::uint64_t>(value);
}

/// Require exact interval division and bound product magnitude before multiplication.
[[nodiscard]] inline Result<std::int64_t> scale_interval(std::int64_t value, std::int64_t factor,
                                                         char operation) {
    if (operation == '/') {
        if (factor == 0) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "interval division by zero"});
        }
        // A valid interval excludes INT64_MIN, so division by -1 is representable.
        if (value % factor != 0) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "interval division would lose precision"});
        }
        return value / factor;
    }
    constexpr auto maximum = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    if (factor != 0 && magnitude(value) > maximum / magnitude(factor)) {
        return std::unexpected(
            Error{ErrorCode::limit, "interval multiplication exceeds the coordinate range"});
    }
    return value * factor;
}

/// Shift a bounded month ordinal and clamp the day to the target month.
[[nodiscard]] inline Result<std::int64_t> shift_calendar_months(std::int64_t value, std::int64_t months) {
    using namespace std::chrono;
    const sys_time<microseconds> time{microseconds{value}};
    const auto day_start = floor<days>(time);
    const year_month_day date{day_start};
    const auto month_index = (static_cast<int>(date.year()) - kFirstYear) * 12 +
                             static_cast<int>(static_cast<unsigned>(date.month())) - 1;
    if (months < -month_index || months > kLastMonth - month_index) {
        return std::unexpected(Error{ErrorCode::limit, "calendar month is outside years 0001..9999"});
    }
    const auto target_index = month_index + static_cast<int>(months);
    const auto target_month =
        year{target_index / 12 + kFirstYear} / month{static_cast<unsigned>(target_index % 12 + 1)};
    const auto target_day = std::min(date.day(), (target_month / last).day());
    const sys_days target{target_month / target_day};
    return duration_cast<microseconds>(target.time_since_epoch()).count() + (time - day_start).count();
}

// The caller binds the type to the active alternative before obtaining its coordinate.
inline std::int64_t coordinate(SqlType type, const Value& value) {
    switch (type) {
    case SqlType::bigint:
        return std::get<std::int64_t>(value);
    case SqlType::date:
        return static_cast<std::int64_t>(std::get<Date>(value).days_since_epoch()) * kMicrosecondsPerDay;
    case SqlType::timestamp:
        return std::get<Timestamp>(value).microseconds_since_epoch();
    case SqlType::time:
        return std::get<Time>(value).coordinate();
    case SqlType::time_with_zone:
        return std::get<TimeWithZone>(value).coordinate();
    case SqlType::timestamp_with_zone:
        return std::get<TimestampWithZone>(value).coordinate();
    case SqlType::year_month_interval:
        return std::get<YearMonthInterval>(value).coordinate();
    case SqlType::day_time_interval:
        return std::get<DayTimeInterval>(value).coordinate();
    default:
        std::unreachable();
    }
}

/// Lift a checked scalar into Value while preserving its owned diagnostic.
template <typename Scalar>
    requires std::constructible_from<Value, Scalar>
[[nodiscard]] Result<Value> wrap_scalar(Result<Scalar> result) {
    if (!result) {
        return std::unexpected(std::move(result.error()));
    }
    return Value{*result};
}

/// Validate the arithmetic coordinate through the inferred result type's factory.
[[nodiscard]] inline Result<Value> make_value(SqlType type, Result<std::int64_t> result) {
    if (!result) {
        return std::unexpected(std::move(result.error()));
    }
    const auto value = *result;
    switch (type) {
    case SqlType::date:
        // DATE results arise only from a checked whole-calendar-month shift.
        return wrap_scalar(Date::from_days(static_cast<std::int32_t>(value / kMicrosecondsPerDay)));
    case SqlType::timestamp:
        return wrap_scalar(Timestamp::from_microseconds(value));
    case SqlType::time:
        return wrap_scalar(Time::from_coordinate(value));
    case SqlType::time_with_zone:
        return wrap_scalar(TimeWithZone::from_coordinate(value));
    case SqlType::timestamp_with_zone:
        return wrap_scalar(TimestampWithZone::from_coordinate(value));
    case SqlType::year_month_interval:
        return wrap_scalar(YearMonthInterval::from_coordinate(value));
    case SqlType::day_time_interval:
        return wrap_scalar(DayTimeInterval::from_coordinate(value));
    default:
        std::unreachable();
    }
}

} // namespace temporal_arithmetic_detail

/// Operands are non-NULL and their supplied SQL types match their active alternatives.
[[nodiscard]] inline Result<Value> temporal_arithmetic(SqlType left_type, const Value& left,
                                                       SqlType right_type, const Value& right,
                                                       char operation) {
    using namespace temporal_arithmetic_detail;
    const auto result_type = temporal_arithmetic_type(left_type, right_type, operation);
    if (!result_type) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid temporal arithmetic operands"});
    }
    const bool reverse = (operation == '+' && is_interval(left_type) && is_datetime(right_type)) ||
                         (operation == '*' && left_type == SqlType::bigint);
    const auto first_type = reverse ? right_type : left_type;
    const auto second_type = reverse ? left_type : right_type;
    const auto first = coordinate(first_type, reverse ? right : left);
    const auto second = coordinate(second_type, reverse ? left : right);
    if (operation == '*' || operation == '/') {
        return make_value(*result_type, scale_interval(first, second, operation));
    }
    if (is_datetime(second_type)) {
        // The entire admitted Gregorian range spans fewer than 2^63 microseconds.
        return make_value(*result_type, first - second);
    }
    // Both interval families exclude INT64_MIN.
    const auto delta = operation == '-' ? -second : second;
    if (is_clock(first_type)) {
        const auto wrapped =
            (first + delta % kMicrosecondsPerDay + kMicrosecondsPerDay) % kMicrosecondsPerDay;
        return make_value(*result_type, wrapped);
    }
    if (is_datetime(first_type) && second_type == SqlType::year_month_interval) {
        return make_value(*result_type, shift_calendar_months(first, delta));
    }
    return make_value(*result_type, checked_sum(first, delta));
}

/// Reuse multiplication by minus one to keep the interval range check.
[[nodiscard]] inline Result<Value> negate_interval(SqlType type, const Value& value) {
    return temporal_arithmetic(type, value, SqlType::bigint, Value{std::int64_t{-1}}, '*');
}

} // namespace glifistore::detail
