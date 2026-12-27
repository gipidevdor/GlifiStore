// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "types/temporal_precision.hpp"

#include <cstdint>
#include <optional>
#include <utility>

namespace glifistore::storage::detail {

/// Map each admitted SQL type to a stable persisted type tag.
constexpr std::optional<std::uint8_t> sql_type_tag(SqlType type) noexcept {
    switch (type) {
    case SqlType::bigint:
        return 1;
    case SqlType::real:
        return 2;
    case SqlType::text:
        return 3;
    case SqlType::boolean:
        return 4;
    case SqlType::date:
        return 5;
    case SqlType::timestamp:
        return 6;
    case SqlType::decimal:
        return 7;
    case SqlType::time:
        return 8;
    case SqlType::time_with_zone:
        return 9;
    case SqlType::timestamp_with_zone:
        return 10;
    case SqlType::year_month_interval:
        return 11;
    case SqlType::day_time_interval:
        return 12;
    }
    return std::nullopt;
}

/// Decode a supported wire tag before interpreting its attributes.
constexpr std::optional<SqlType> decode_sql_type_tag(std::uint8_t tag) noexcept {
    switch (tag) {
    case 1:
        return SqlType::bigint;
    case 2:
        return SqlType::real;
    case 3:
        return SqlType::text;
    case 4:
        return SqlType::boolean;
    case 5:
        return SqlType::date;
    case 6:
        return SqlType::timestamp;
    case 7:
        return SqlType::decimal;
    case 8:
        return SqlType::time;
    case 9:
        return SqlType::time_with_zone;
    case 10:
        return SqlType::timestamp_with_zone;
    case 11:
        return SqlType::year_month_interval;
    case 12:
        return SqlType::day_time_interval;
    default:
        return std::nullopt;
    }
}

/// Enforce the valid persisted attribute domain for the declared scalar type.
constexpr bool valid_column_attribute(const Column& column) noexcept {
    if (!glifistore::detail::valid_temporal_column_modifiers(column)) {
        return false;
    }
    switch (column.type) {
    case SqlType::decimal:
        return column.max_length == 0 && column.decimal_precision >= 1 && column.decimal_precision <= 18 &&
               column.decimal_scale <= column.decimal_precision;
    case SqlType::text:
        return column.decimal_precision == 0 && column.decimal_scale == 0;
    case SqlType::bigint:
    case SqlType::real:
    case SqlType::boolean:
    case SqlType::date:
    case SqlType::timestamp:
    case SqlType::time:
    case SqlType::time_with_zone:
    case SqlType::timestamp_with_zone:
    case SqlType::year_month_interval:
    case SqlType::day_time_interval:
        return column.max_length == 0 && column.decimal_precision == 0 && column.decimal_scale == 0;
    }
    return false;
}

/// Pack only the declared length, decimal precision or temporal modifiers into the wire field.
constexpr std::uint32_t encoded_column_attribute(const Column& column) noexcept {
    const auto fraction =
        column.fractional_seconds_precision == glifistore::detail::kMaximumFractionalSecondsPrecision
            ? 0U
            : std::uint32_t{column.fractional_seconds_precision} + 1U;
    if (glifistore::detail::supports_fractional_seconds(column.type)) {
        return fraction;
    }
    if (glifistore::detail::is_interval_type(column.type)) {
        const auto qualifier = column.interval_qualifier;
        const auto fields = qualifier.first == IntervalField::unspecified
                                ? 0U
                                : ((std::uint32_t{std::to_underlying(qualifier.first)} + 1U) << 4) |
                                      (std::uint32_t{std::to_underlying(qualifier.last)} + 1U);
        return fields | (std::uint32_t{qualifier.leading_precision} << 8) | (fraction << 16);
    }
    if (column.type == SqlType::decimal) {
        return (std::uint32_t{column.decimal_precision} << 8) | column.decimal_scale;
    }
    return column.max_length;
}

/// Decode default fractional precision from zero and shift explicit values back one.
constexpr std::uint8_t decoded_fractional_precision(std::uint32_t code) noexcept {
    return code == 0 ? glifistore::detail::kMaximumFractionalSecondsPrecision
                     : static_cast<std::uint8_t>(code - 1);
}

/// The caller checks type and constraint admission after decoding the wire field.
constexpr bool decode_column_attribute(Column& column, std::uint32_t attribute) noexcept {
    if (glifistore::detail::supports_fractional_seconds(column.type)) {
        if (attribute > glifistore::detail::kMaximumFractionalSecondsPrecision) {
            return false;
        }
        column.fractional_seconds_precision = decoded_fractional_precision(attribute);
        return true;
    }
    if (glifistore::detail::is_interval_type(column.type)) {
        const auto code = (attribute >> 16) & 0xff;
        if ((attribute >> 24) != 0 || code > glifistore::detail::kMaximumFractionalSecondsPrecision) {
            return false;
        }
        const auto fields = attribute & 0xff;
        IntervalQualifier qualifier;
        if (fields != 0) {
            const auto first = fields >> 4;
            const auto last = fields & 0xf;
            constexpr auto kFieldCount = std::to_underlying(IntervalField::second) + 1U;
            if (first < 1 || first > kFieldCount || last < 1 || last > kFieldCount) {
                return false;
            }
            qualifier.first = static_cast<IntervalField>(first - 1);
            qualifier.last = static_cast<IntervalField>(last - 1);
        }
        qualifier.leading_precision = static_cast<std::uint8_t>((attribute >> 8) & 0xff);
        column.interval_qualifier = qualifier;
        column.fractional_seconds_precision = decoded_fractional_precision(code);
        return true;
    }
    if (column.type != SqlType::decimal) {
        column.max_length = attribute;
        return true;
    }
    if ((attribute >> 16) != 0) {
        return false;
    }
    column.decimal_scale = static_cast<std::uint8_t>(attribute & 0xff);
    column.decimal_precision = static_cast<std::uint8_t>(attribute >> 8);
    return true;
}

/// Check that a decimal fits the column's declared precision and scale.
inline bool decimal_matches_column(const Decimal& value, const Column& column) noexcept {
    return value.fits(column.decimal_precision, column.decimal_scale);
}

/// Dispatches only the fixed signed 64-bit time and interval types in ADR 0035.
template <typename Operation>
    requires requires(Operation operation) {
        operation.template operator()<Time>();
        operation.template operator()<TimeWithZone>();
        operation.template operator()<TimestampWithZone>();
        operation.template operator()<YearMonthInterval>();
        operation.template operator()<DayTimeInterval>();
    }
auto with_coordinate_type(SqlType type, Operation operation) noexcept(
    noexcept(operation.template operator()<Time>()) &&
    noexcept(operation.template operator()<TimeWithZone>()) &&
    noexcept(operation.template operator()<TimestampWithZone>()) &&
    noexcept(operation.template operator()<YearMonthInterval>()) &&
    noexcept(operation.template operator()<DayTimeInterval>())) {
    switch (type) {
    case SqlType::time:
        return operation.template operator()<Time>();
    case SqlType::time_with_zone:
        return operation.template operator()<TimeWithZone>();
    case SqlType::timestamp_with_zone:
        return operation.template operator()<TimestampWithZone>();
    case SqlType::year_month_interval:
        return operation.template operator()<YearMonthInterval>();
    case SqlType::day_time_interval:
        return operation.template operator()<DayTimeInterval>();
    default:
        std::unreachable();
    }
}

/// Callers have checked that the value has the given SQL type.
inline std::int64_t coordinate_value(SqlType type, const Value& value) noexcept {
    return with_coordinate_type(
        type, [&value]<typename Scalar> noexcept { return std::get<Scalar>(value).coordinate(); });
}

/// Dispatch the signed coordinate to the scalar type's exact range predicate.
inline bool valid_coordinate_value(SqlType type, std::int64_t coordinate) noexcept {
    return with_coordinate_type(
        type, [coordinate]<typename Scalar> noexcept { return Scalar::valid_coordinate(coordinate); });
}

/// Construct the checked scalar and translate invalid coordinates to corruption.
template <typename Scalar>
    requires requires(std::int64_t coordinate) { Scalar::from_coordinate(coordinate); }
[[nodiscard]] Result<Value> decode_coordinate_value(std::int64_t coordinate) {
    const auto value = Scalar::from_coordinate(coordinate);
    if (!value) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid persisted time or interval coordinate"});
    }
    return Value{*value};
}

/// Dispatch the wire coordinate through its admitted time or interval type.
[[nodiscard]] inline Result<Value> decode_coordinate_value(SqlType type, std::int64_t coordinate) {
    return with_coordinate_type(
        type, [coordinate]<typename Scalar> { return decode_coordinate_value<Scalar>(coordinate); });
}

} // namespace glifistore::storage::detail
