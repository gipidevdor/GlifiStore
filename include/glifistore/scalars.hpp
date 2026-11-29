#pragma once

#include "glifistore/error.hpp"

#include <compare>
#include <cstdint>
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
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] std::int64_t microseconds_since_epoch() const noexcept;
    auto operator<=>(const Timestamp&) const = default;

  private:
    explicit Timestamp(std::int64_t microseconds_since_epoch);
    std::int64_t microseconds_since_epoch_ = 0;
};

} // namespace glifistore
