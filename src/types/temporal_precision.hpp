// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace glifistore::detail {

inline constexpr std::uint8_t kMaximumFractionalSecondsPrecision = 6;
inline constexpr std::uint8_t kMaximumIntervalLeadingPrecision = 19;
inline constexpr std::array<std::uint64_t, 6> kIntervalFieldUnits{
    12, 1, 86'400'000'000, 3'600'000'000, 60'000'000, 1'000'000};
/// Precompute exact integer divisors for temporal field and fraction checks.
inline constexpr auto kTemporalPowersOfTen = [] {
    std::array<std::uint64_t, kMaximumIntervalLeadingPrecision + 1> powers{};
    powers.front() = 1;
    for (std::size_t index = 1; index < powers.size(); ++index) {
        powers[index] = powers[index - 1] * 10;
    }
    return powers;
}();

/// Restrict this column modifier to the civil and zoned clock families.
constexpr bool supports_fractional_seconds(SqlType type) noexcept {
    return type == SqlType::time || type == SqlType::time_with_zone || type == SqlType::timestamp ||
           type == SqlType::timestamp_with_zone;
}

/// Identify the two families that store an interval field qualifier.
constexpr bool is_interval_type(SqlType type) noexcept {
    return type == SqlType::year_month_interval || type == SqlType::day_time_interval;
}

/// Require ordered endpoints wholly inside one interval family.
constexpr bool valid_interval_fields(SqlType type, IntervalField first, IntervalField last) noexcept {
    return first <= last && ((type == SqlType::year_month_interval && last <= IntervalField::month) ||
                             (type == SqlType::day_time_interval && first >= IntervalField::day &&
                              last <= IntervalField::second));
}

/// Map each interval family to its broadest leading and trailing fields.
constexpr IntervalQualifier full_interval_qualifier(SqlType type) noexcept {
    return type == SqlType::year_month_interval
               ? IntervalQualifier{IntervalField::year, IntervalField::month}
               : IntervalQualifier{IntervalField::day, IntervalField::second};
}

/// Recognize a full field span so schemas can use its canonical implicit form.
constexpr bool is_full_interval_qualifier(SqlType type, IntervalField first, IntervalField last) noexcept {
    const auto full = full_interval_qualifier(type);
    return first == full.first && last == full.last;
}

/// Expand implicit endpoints without changing the saved precision.
constexpr IntervalQualifier resolved_interval_qualifier(const Column& column) noexcept {
    auto qualifier = column.interval_qualifier;
    if (qualifier.first == IntervalField::unspecified && qualifier.last == IntervalField::unspecified) {
        const auto full = full_interval_qualifier(column.type);
        qualifier.first = full.first;
        qualifier.last = full.last;
    }
    return qualifier;
}

/// Check the family, canonical field spelling and precision before applying a modifier.
constexpr bool valid_temporal_column_modifiers(const Column& column) noexcept {
    const auto fraction = column.fractional_seconds_precision;
    if (fraction > kMaximumFractionalSecondsPrecision) {
        return false;
    }
    if (!is_interval_type(column.type)) {
        return column.interval_qualifier == IntervalQualifier{} &&
               (supports_fractional_seconds(column.type) || fraction == kMaximumFractionalSecondsPrecision);
    }
    const auto fields = column.interval_qualifier;
    if (fields.first != IntervalField::unspecified || fields.last != IntervalField::unspecified) {
        if (!valid_interval_fields(column.type, fields.first, fields.last) ||
            is_full_interval_qualifier(column.type, fields.first, fields.last)) {
            return false;
        }
    }
    const auto qualifier = resolved_interval_qualifier(column);
    return qualifier.leading_precision <= kMaximumIntervalLeadingPrecision &&
           (qualifier.last == IntervalField::second || fraction == kMaximumFractionalSecondsPrecision);
}

// Precision and field arguments have been admitted by the parser or schema validator.
/// Convert declared fractional digits to an integral microsecond step.
constexpr std::int64_t fractional_seconds_quantum(std::uint8_t precision) noexcept {
    return static_cast<std::int64_t>(kTemporalPowersOfTen[kMaximumFractionalSecondsPrecision - precision]);
}

/// Check divisibility by the trailing field and bound the whole leading field.
constexpr bool interval_coordinate_matches(std::int64_t coordinate, IntervalQualifier qualifier,
                                           std::uint8_t fraction) noexcept {
    const auto bits = static_cast<std::uint64_t>(coordinate);
    const auto magnitude = coordinate < 0 ? std::uint64_t{0} - bits : bits;
    const auto quantum = qualifier.last == IntervalField::second
                             ? static_cast<std::uint64_t>(fractional_seconds_quantum(fraction))
                             : kIntervalFieldUnits[std::to_underlying(qualifier.last)];
    return magnitude % quantum == 0 && (qualifier.leading_precision == 0 ||
                                        magnitude / kIntervalFieldUnits[std::to_underlying(qualifier.first)] <
                                            kTemporalPowersOfTen[qualifier.leading_precision]);
}

// The caller checks the scalar type before applying the column modifiers.
/// Apply the resolved integer quantum only when the schema stores a restriction.
inline bool matches_temporal_column_modifiers(const Value& value, const Column& column) noexcept {
    const auto fraction = column.fractional_seconds_precision;
    if ((fraction == kMaximumFractionalSecondsPrecision &&
         column.interval_qualifier == IntervalQualifier{}) ||
        std::holds_alternative<std::monostate>(value)) {
        return true;
    }
    if (!valid_temporal_column_modifiers(column)) {
        return false;
    }
    if (is_interval_type(column.type)) {
        const auto coordinate = column.type == SqlType::year_month_interval
                                    ? std::get<YearMonthInterval>(value).coordinate()
                                    : std::get<DayTimeInterval>(value).coordinate();
        return interval_coordinate_matches(coordinate, resolved_interval_qualifier(column), fraction);
    }
    const auto quantum = fractional_seconds_quantum(fraction);
    switch (column.type) {
    case SqlType::time:
        return std::get<Time>(value).coordinate() % quantum == 0;
    case SqlType::time_with_zone:
        return std::get<TimeWithZone>(value).coordinate() % quantum == 0;
    case SqlType::timestamp:
        return std::get<Timestamp>(value).microseconds_since_epoch() % quantum == 0;
    case SqlType::timestamp_with_zone:
        return std::get<TimestampWithZone>(value).coordinate() % quantum == 0;
    default:
        return false;
    }
}

} // namespace glifistore::detail
