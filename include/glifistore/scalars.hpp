// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/// @file
/// @brief Exact decimal, calendar, clock, and interval value types.
///
/// Each scalar has a `std::hash` specialization consistent with equality.
/// Date, time, and interval hashes use their stored coordinates.

#pragma once

#include "glifistore/error.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace glifistore {

/// @brief Exact decimal value with a coefficient of up to 18 digits.
/// @ingroup api_values
///
/// Preserves scale from zero through eighteen. Equality and ordering use the
/// exact numeric value. Hashing also uses a normalized representation, so
/// `1.0` and `1.00` compare equal and have the same hash.
class Decimal {
  public:
    Decimal() = default;
    /// @brief Parses signed fixed-point decimal text.
    /// @param input Digits with an optional leading sign and fractional part.
    /// @return The decimal with its input scale, or ErrorCode::invalid_argument or ErrorCode::limit.
    [[nodiscard]] static Result<Decimal> parse(std::string_view input);
    /// @brief Constructs the exact value of coefficient multiplied by ten to the negative scale.
    /// @param coefficient Signed coefficient with magnitude up to 999999999999999999.
    /// @param scale Number of fractional digits, in the range 0–18.
    /// @return The decimal or ErrorCode::limit if either part exceeds its bound.
    [[nodiscard]] static Result<Decimal> from_parts(std::int64_t coefficient, std::uint8_t scale);
    /// Checks the coefficient and scale bounds used by from_parts().
    [[nodiscard]] static bool valid_parts(std::int64_t coefficient, std::uint8_t scale) noexcept;
    /// @brief Checks whether the stored value fits a DECIMAL declaration at its current scale.
    /// @param precision Declared precision, in the range 1–18.
    /// @param scale Declared scale, at most the precision.
    /// @return True if the declared scale equals the stored scale and the coefficient fits the precision.
    [[nodiscard]] bool fits(std::uint8_t precision, std::uint8_t scale) const noexcept;
    /// Formats fixed-point decimal text at the stored scale.
    [[nodiscard]] std::string to_string() const;
    /// Returns the stored signed decimal coefficient.
    [[nodiscard]] std::int64_t coefficient() const noexcept;
    /// Returns the stored number of fractional digits.
    [[nodiscard]] std::uint8_t scale() const noexcept;
    /// @brief Orders two decimals by exact numeric value.
    /// @param other Decimal to compare.
    /// @return Less, equal, or greater according to the numeric values.
    [[nodiscard]] std::strong_ordering operator<=>(const Decimal& other) const noexcept;
    /// @brief Compares two decimals for exact numeric equality.
    /// @param other Decimal to compare.
    /// @return True when the values are equal, regardless of scale.
    [[nodiscard]] bool operator==(const Decimal& other) const noexcept;

  private:
    /// Store a coefficient and scale admitted by the scalar factory.
    Decimal(std::int64_t coefficient, std::uint8_t scale);
    std::int64_t coefficient_ = 0;
    std::uint8_t scale_ = 0;
};

/// @brief Proleptic Gregorian calendar date, bounded to years 0001 through 9999.
/// @ingroup api_values
///
/// Stores signed days relative to 1970-01-01. The default value is the epoch.
class Date {
  public:
    Date() = default;
    /// @brief Parses a Gregorian calendar date.
    /// @param input Date in `YYYY-MM-DD` form.
    /// @return The date or ErrorCode::invalid_argument.
    [[nodiscard]] static Result<Date> parse(std::string_view input);
    /// @brief Constructs a value from its numeric coordinate.
    /// @param days_since_epoch Signed days from 1970-01-01.
    /// @return The value or ErrorCode::limit if the coordinate is out of range.
    [[nodiscard]] static Result<Date> from_days(std::int32_t days_since_epoch);
    /// Checks the coordinate against the supported range.
    [[nodiscard]] static bool valid_days(std::int32_t days_since_epoch) noexcept;
    /// Formats the date as `YYYY-MM-DD`.
    [[nodiscard]] std::string to_string() const;
    /// Returns signed days relative to 1970-01-01.
    [[nodiscard]] std::int32_t days_since_epoch() const noexcept;
    /// Orders by signed days from the epoch, which also determine equality.
    auto operator<=>(const Date&) const = default;

  private:
    /// Store an admitted Gregorian day coordinate.
    explicit Date(std::int32_t days_since_epoch);
    std::int32_t days_since_epoch_ = 0;
};

/// @brief UTC timestamp with microsecond resolution and the same calendar range as Date.
/// @ingroup api_values
///
/// Stores signed microseconds relative to 1970-01-01 at UTC midnight. The
/// default value is the epoch.
class Timestamp {
  public:
    Timestamp() = default;
    /// @brief Parses a UTC date and clock time.
    /// @param input Date and time separated by a space or `T`, with optional fractional seconds and `Z`.
    /// @return The timestamp or ErrorCode::invalid_argument.
    [[nodiscard]] static Result<Timestamp> parse(std::string_view input);
    /// @brief Constructs a value from its numeric coordinate.
    /// @param microseconds_since_epoch Signed UTC microseconds from 1970-01-01 at midnight.
    /// @return The value or ErrorCode::limit if the coordinate is out of range.
    [[nodiscard]] static Result<Timestamp> from_microseconds(std::int64_t microseconds_since_epoch);
    /// Checks the coordinate against the supported range.
    [[nodiscard]] static bool valid_microseconds(std::int64_t microseconds_since_epoch) noexcept;
    /// Formats UTC with a `T` separator and a `Z` suffix, using six fractional digits when nonzero.
    [[nodiscard]] std::string to_string() const;
    /// Returns signed UTC microseconds relative to 1970-01-01 at midnight.
    [[nodiscard]] std::int64_t microseconds_since_epoch() const noexcept;
    /// Orders by UTC microseconds from the epoch, which also determine equality.
    auto operator<=>(const Timestamp&) const = default;

  private:
    /// Store an admitted civil epoch coordinate at microsecond resolution.
    explicit Timestamp(std::int64_t microseconds_since_epoch);
    std::int64_t microseconds_since_epoch_ = 0;
};

/// @brief Civil time in microseconds after midnight, within a single day.
/// @ingroup api_values
///
/// The default value is midnight.
class Time {
  public:
    Time() = default;
    /// @brief Parses a civil clock time.
    /// @param input Time in `HH:MM:SS` form, with one to six optional fractional digits.
    /// @return The time or ErrorCode::invalid_argument.
    [[nodiscard]] static Result<Time> parse(std::string_view input);
    /// @brief Constructs a value from its numeric coordinate.
    /// @param microseconds Microseconds after civil midnight.
    /// @return The value or ErrorCode::limit if the coordinate is out of range.
    [[nodiscard]] static Result<Time> from_coordinate(std::int64_t microseconds);
    /// Checks the coordinate against the supported range.
    [[nodiscard]] static bool valid_coordinate(std::int64_t microseconds) noexcept;
    /// Formats `HH:MM:SS`, with six fractional digits when nonzero.
    [[nodiscard]] std::string to_string() const;

    /// @return Microseconds after civil midnight.
    [[nodiscard]] std::int64_t coordinate() const noexcept {
        return microseconds_;
    }

    /// Orders by microseconds after civil midnight, which also determine equality.
    auto operator<=>(const Time&) const = default;

  private:
    /// Store an admitted coordinate inside one civil day.
    explicit Time(std::int64_t microseconds) : microseconds_(microseconds) {}

    std::int64_t microseconds_ = 0;
};

/// @brief Clock time normalized to UTC modulo one day.
/// @ingroup api_values
///
/// Parsing accepts a signed numeric offset. The stored coordinate and
/// comparisons use normalized UTC time. The default value is UTC midnight.
class TimeWithZone {
  public:
    TimeWithZone() = default;
    /// @brief Parses a clock time and normalizes it to UTC.
    /// @param input Civil clock time followed by a signed `HH:MM` offset, up to 14 hours in magnitude.
    /// @return The normalized time or ErrorCode::invalid_argument.
    [[nodiscard]] static Result<TimeWithZone> parse(std::string_view input);
    /// @brief Constructs a value from its numeric coordinate.
    /// @param utc_microseconds Microseconds after UTC midnight.
    /// @return The value or ErrorCode::limit if the coordinate is out of range.
    [[nodiscard]] static Result<TimeWithZone> from_coordinate(std::int64_t utc_microseconds);
    /// Checks the coordinate against the supported range.
    [[nodiscard]] static bool valid_coordinate(std::int64_t utc_microseconds) noexcept;
    /// Formats UTC time with a `+00:00` suffix.
    [[nodiscard]] std::string to_string() const;

    /// @return Microseconds after UTC midnight.
    [[nodiscard]] std::int64_t coordinate() const noexcept {
        return utc_microseconds_;
    }

    /// Orders by the normalized UTC clock time, which also determines equality.
    auto operator<=>(const TimeWithZone&) const = default;

  private:
    /// Store a clock coordinate normalized to one UTC day.
    explicit TimeWithZone(std::int64_t utc_microseconds) : utc_microseconds_(utc_microseconds) {}

    std::int64_t utc_microseconds_ = 0;
};

/// @brief Fixed-offset timestamp normalized to a UTC instant.
/// @ingroup api_values
///
/// Stores signed UTC microseconds since 1970-01-01 at midnight. The default
/// value is the epoch.
class TimestampWithZone {
  public:
    TimestampWithZone() = default;
    /// @brief Parses a fixed-offset timestamp and normalizes it to UTC.
    /// @param input Date and time separated by a space, followed by a signed `HH:MM` offset.
    /// @return The UTC timestamp or an error if the input or normalized date is out of range.
    [[nodiscard]] static Result<TimestampWithZone> parse(std::string_view input);
    /// @brief Constructs a value from its numeric coordinate.
    /// @param utc_microseconds Signed UTC microseconds from 1970-01-01 at midnight.
    /// @return The value or ErrorCode::limit if the coordinate is out of range.
    [[nodiscard]] static Result<TimestampWithZone> from_coordinate(std::int64_t utc_microseconds);
    /// Checks the coordinate against the supported range.
    [[nodiscard]] static bool valid_coordinate(std::int64_t utc_microseconds) noexcept;
    /// Formats the UTC timestamp with a space separator and a `+00:00` suffix.
    [[nodiscard]] std::string to_string() const;

    /// @return Signed UTC microseconds from 1970-01-01 at midnight.
    [[nodiscard]] std::int64_t coordinate() const noexcept {
        return utc_microseconds_;
    }

    /// Orders by the normalized UTC instant, which also determines equality.
    auto operator<=>(const TimestampWithZone&) const = default;

  private:
    /// Store the checked timestamp after offset normalization.
    explicit TimestampWithZone(std::int64_t utc_microseconds) : utc_microseconds_(utc_microseconds) {}

    std::int64_t utc_microseconds_ = 0;
};

/// @brief Signed count of calendar months with magnitude at most INT64_MAX.
/// @ingroup api_values
class YearMonthInterval {
  public:
    YearMonthInterval() = default;
    /// @brief Constructs a value from its numeric coordinate.
    /// @param months Signed month count, with magnitude at most INT64_MAX.
    /// @return The value or ErrorCode::limit if the coordinate is out of range.
    [[nodiscard]] static Result<YearMonthInterval> from_coordinate(std::int64_t months);
    /// Checks the coordinate against the supported range.
    [[nodiscard]] static bool valid_coordinate(std::int64_t months) noexcept;
    /// Formats sign, whole years, and the remaining two-digit month count.
    [[nodiscard]] std::string to_string() const;

    /// @return Signed month count, with magnitude at most INT64_MAX.
    [[nodiscard]] std::int64_t coordinate() const noexcept {
        return months_;
    }

    /// Orders by the signed calendar-month count, which also determines equality.
    auto operator<=>(const YearMonthInterval&) const = default;

  private:
    /// Store the admitted signed month coordinate.
    explicit YearMonthInterval(std::int64_t months) : months_(months) {}

    std::int64_t months_ = 0;
};

/// @brief Signed duration in microseconds with magnitude at most INT64_MAX.
/// @ingroup api_values
class DayTimeInterval {
  public:
    DayTimeInterval() = default;
    /// @brief Constructs a value from its numeric coordinate.
    /// @param microseconds Signed microsecond count, with magnitude at most INT64_MAX.
    /// @return The value or ErrorCode::limit if the coordinate is out of range.
    [[nodiscard]] static Result<DayTimeInterval> from_coordinate(std::int64_t microseconds);
    /// Checks the coordinate against the supported range.
    [[nodiscard]] static bool valid_coordinate(std::int64_t microseconds) noexcept;
    /// Formats sign, whole days, and the remaining clock duration.
    [[nodiscard]] std::string to_string() const;

    /// @return Signed microsecond count, with magnitude at most INT64_MAX.
    [[nodiscard]] std::int64_t coordinate() const noexcept {
        return microseconds_;
    }

    /// Orders by the signed microsecond count, which also determines equality.
    auto operator<=>(const DayTimeInterval&) const = default;

  private:
    /// Store the admitted signed microsecond coordinate.
    explicit DayTimeInterval(std::int64_t microseconds) : microseconds_(microseconds) {}

    std::int64_t microseconds_ = 0;
};

namespace detail {

struct ScalarCoordinateHash {
    /// Hash the same integer coordinate used for equality.
    template <typename T>
        requires requires(const T& value) {
            { value.coordinate() } noexcept;
        }
    std::size_t operator()(const T& value) const noexcept {
        return std::hash<std::int64_t>{}(value.coordinate());
    }
};

} // namespace detail

} // namespace glifistore

template <> struct std::hash<glifistore::Decimal> {
    /// Remove fractional trailing zeros so equal decimal values hash alike.
    std::size_t operator()(const glifistore::Decimal& value) const noexcept {
        auto coefficient = value.coefficient();
        auto scale = value.scale();
        while (scale != 0 && coefficient % 10 == 0) {
            coefficient /= 10;
            --scale;
        }
        return std::hash<std::int64_t>{}(coefficient) ^ static_cast<std::size_t>(scale);
    }
};

template <> struct std::hash<glifistore::Date> {
    /// Hash the signed epoch day that determines DATE equality.
    std::size_t operator()(const glifistore::Date& value) const noexcept {
        return std::hash<std::int32_t>{}(value.days_since_epoch());
    }
};

template <> struct std::hash<glifistore::Timestamp> {
    /// Hash the epoch microseconds that determine timestamp equality.
    std::size_t operator()(const glifistore::Timestamp& value) const noexcept {
        return std::hash<std::int64_t>{}(value.microseconds_since_epoch());
    }
};

template <> struct std::hash<glifistore::Time> : glifistore::detail::ScalarCoordinateHash {};

template <> struct std::hash<glifistore::TimeWithZone> : glifistore::detail::ScalarCoordinateHash {};

template <> struct std::hash<glifistore::TimestampWithZone> : glifistore::detail::ScalarCoordinateHash {};

template <> struct std::hash<glifistore::YearMonthInterval> : glifistore::detail::ScalarCoordinateHash {};

template <> struct std::hash<glifistore::DayTimeInterval> : glifistore::detail::ScalarCoordinateHash {};
