// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace glifistore {

/// Exact decimal value. Scale is preserved; comparisons use the exact numeric value.
/// Coefficients have at most 18 digits and scales range from zero through eighteen.
class Decimal {
  public:
    Decimal() = default;
    [[nodiscard]] static Result<Decimal> parse(std::string_view input);
    [[nodiscard]] static Result<Decimal> from_parts(std::int64_t coefficient, std::uint8_t scale);
    [[nodiscard]] static bool valid_parts(std::int64_t coefficient, std::uint8_t scale) noexcept;
    [[nodiscard]] bool fits(std::uint8_t precision, std::uint8_t scale) const noexcept;
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::int64_t coefficient() const noexcept;
    [[nodiscard]] std::uint8_t scale() const noexcept;
    [[nodiscard]] std::strong_ordering operator<=>(const Decimal& other) const noexcept;
    [[nodiscard]] bool operator==(const Decimal& other) const noexcept;

  private:
    Decimal(std::int64_t coefficient, std::uint8_t scale);
    std::int64_t coefficient_ = 0;
    std::uint8_t scale_ = 0;
};

/// Proleptic Gregorian calendar date, bounded to years 0001 through 9999.
class Date {
  public:
    Date() = default;
    [[nodiscard]] static Result<Date> parse(std::string_view input);
    [[nodiscard]] static Result<Date> from_days(std::int32_t days_since_epoch);
    [[nodiscard]] static bool valid_days(std::int32_t days_since_epoch) noexcept;
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::int32_t days_since_epoch() const noexcept;
    auto operator<=>(const Date&) const = default;

  private:
    explicit Date(std::int32_t days_since_epoch);
    std::int32_t days_since_epoch_ = 0;
};

/// UTC timestamp with microsecond resolution and the same calendar range as Date.
/// Parsing accepts a space or T separator and an optional Z; no zone means UTC.
/// Formatting always emits T and Z, and six fractional digits when nonzero.
class Timestamp {
  public:
    Timestamp() = default;
    [[nodiscard]] static Result<Timestamp> parse(std::string_view input);
    [[nodiscard]] static Result<Timestamp> from_microseconds(std::int64_t microseconds_since_epoch);
    [[nodiscard]] static bool valid_microseconds(std::int64_t microseconds_since_epoch) noexcept;
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::int64_t microseconds_since_epoch() const noexcept;
    auto operator<=>(const Timestamp&) const = default;

  private:
    explicit Timestamp(std::int64_t microseconds_since_epoch);
    std::int64_t microseconds_since_epoch_ = 0;
};

/// Civil time measured in microseconds after midnight, excluding the next midnight.
class Time {
  public:
    Time() = default;
    [[nodiscard]] static Result<Time> parse(std::string_view input);
    [[nodiscard]] static Result<Time> from_coordinate(std::int64_t microseconds);
    [[nodiscard]] static bool valid_coordinate(std::int64_t microseconds) noexcept;
    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] std::int64_t coordinate() const noexcept {
        return microseconds_;
    }

    auto operator<=>(const Time&) const = default;

  private:
    explicit Time(std::int64_t microseconds) : microseconds_(microseconds) {}

    std::int64_t microseconds_ = 0;
};

/// A clock time normalized to UTC modulo one day. Parsing requires a signed HH:MM offset.
class TimeWithZone {
  public:
    TimeWithZone() = default;
    [[nodiscard]] static Result<TimeWithZone> parse(std::string_view input);
    [[nodiscard]] static Result<TimeWithZone> from_coordinate(std::int64_t utc_microseconds);
    [[nodiscard]] static bool valid_coordinate(std::int64_t utc_microseconds) noexcept;
    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] std::int64_t coordinate() const noexcept {
        return utc_microseconds_;
    }

    auto operator<=>(const TimeWithZone&) const = default;

  private:
    explicit TimeWithZone(std::int64_t utc_microseconds) : utc_microseconds_(utc_microseconds) {}

    std::int64_t utc_microseconds_ = 0;
};

/// A fixed-offset timestamp normalized to UTC microseconds since 1970-01-01.
class TimestampWithZone {
  public:
    TimestampWithZone() = default;
    [[nodiscard]] static Result<TimestampWithZone> parse(std::string_view input);
    [[nodiscard]] static Result<TimestampWithZone> from_coordinate(std::int64_t utc_microseconds);
    [[nodiscard]] static bool valid_coordinate(std::int64_t utc_microseconds) noexcept;
    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] std::int64_t coordinate() const noexcept {
        return utc_microseconds_;
    }

    auto operator<=>(const TimestampWithZone&) const = default;

  private:
    explicit TimestampWithZone(std::int64_t utc_microseconds) : utc_microseconds_(utc_microseconds) {}

    std::int64_t utc_microseconds_ = 0;
};

/// A signed count of calendar months with magnitude at most INT64_MAX.
class YearMonthInterval {
  public:
    YearMonthInterval() = default;
    [[nodiscard]] static Result<YearMonthInterval> from_coordinate(std::int64_t months);
    [[nodiscard]] static bool valid_coordinate(std::int64_t months) noexcept;
    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] std::int64_t coordinate() const noexcept {
        return months_;
    }

    auto operator<=>(const YearMonthInterval&) const = default;

  private:
    explicit YearMonthInterval(std::int64_t months) : months_(months) {}

    std::int64_t months_ = 0;
};

/// A signed duration in microseconds with magnitude at most INT64_MAX.
class DayTimeInterval {
  public:
    DayTimeInterval() = default;
    [[nodiscard]] static Result<DayTimeInterval> from_coordinate(std::int64_t microseconds);
    [[nodiscard]] static bool valid_coordinate(std::int64_t microseconds) noexcept;
    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] std::int64_t coordinate() const noexcept {
        return microseconds_;
    }

    auto operator<=>(const DayTimeInterval&) const = default;

  private:
    explicit DayTimeInterval(std::int64_t microseconds) : microseconds_(microseconds) {}

    std::int64_t microseconds_ = 0;
};

namespace detail {

struct ScalarCoordinateHash {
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
    std::size_t operator()(const glifistore::Date& value) const noexcept {
        return std::hash<std::int32_t>{}(value.days_since_epoch());
    }
};

template <> struct std::hash<glifistore::Timestamp> {
    std::size_t operator()(const glifistore::Timestamp& value) const noexcept {
        return std::hash<std::int64_t>{}(value.microseconds_since_epoch());
    }
};

template <> struct std::hash<glifistore::Time> : glifistore::detail::ScalarCoordinateHash {};

template <> struct std::hash<glifistore::TimeWithZone> : glifistore::detail::ScalarCoordinateHash {};

template <> struct std::hash<glifistore::TimestampWithZone> : glifistore::detail::ScalarCoordinateHash {};

template <> struct std::hash<glifistore::YearMonthInterval> : glifistore::detail::ScalarCoordinateHash {};

template <> struct std::hash<glifistore::DayTimeInterval> : glifistore::detail::ScalarCoordinateHash {};
