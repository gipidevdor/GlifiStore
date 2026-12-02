// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/scalars.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace glifistore {
namespace {

constexpr std::uint64_t kMaximumCoefficient = 999999999999999999;
static_assert(kMaximumCoefficient % 10 == 9);
constexpr auto kPowersOfTen = [] {
    std::array<std::int64_t, 19> powers{};
    powers.front() = 1;
    for (std::size_t index = 1; index < powers.size(); ++index) {
        powers[index] = powers[index - 1] * 10;
    }
    return powers;
}();
constexpr std::int64_t kMicrosecondsPerSecond = 1000000;
constexpr std::int64_t kMicrosecondsPerMinute = 60 * kMicrosecondsPerSecond;
constexpr std::int64_t kMicrosecondsPerDay = 24 * 60 * kMicrosecondsPerMinute;
constexpr std::size_t kOffsetWidth = 6;
constexpr auto kFirstDay = std::chrono::sys_days(std::chrono::year{1} / 1 / 1);
constexpr auto kLastDay = std::chrono::sys_days(std::chrono::year{9999} / 12 / 31);

std::uint64_t magnitude(std::int64_t value) noexcept {
    // Adding one before negation also handles an untrusted INT64_MIN input.
    return value < 0 ? static_cast<std::uint64_t>(-(value + 1)) + 1 : static_cast<std::uint64_t>(value);
}

bool decimal_digit(char value) noexcept {
    return value >= '0' && value <= '9';
}

unsigned digits(std::string_view input) noexcept {
    unsigned result = 0;
    for (const char value : input) {
        result = result * 10 + static_cast<unsigned>(value - '0');
    }
    return result;
}

bool all_digits(std::string_view input) noexcept {
    for (const char value : input) {
        if (!decimal_digit(value)) {
            return false;
        }
    }
    return true;
}

// Callers admit the outer shape and a field width of at most six digits.
std::optional<unsigned> clock_field(std::string_view input) noexcept {
    unsigned result = 0;
    bool valid = true;
    for (const char value : input) {
        const auto digit = static_cast<std::uint8_t>(value - '0');
        valid &= digit <= 9;
        result = result * 10 + digit;
    }
    return valid ? std::optional{result} : std::nullopt;
}

void append_digits(std::string& output, unsigned value, std::size_t width) {
    const auto start = output.size();
    output.append(width, '0');
    for (std::size_t index = 0; index < width; ++index) {
        output[start + width - index - 1] = static_cast<char>('0' + value % 10);
        value /= 10;
    }
}

void append_clock_time(std::string& output, std::int64_t microseconds) {
    const auto seconds = microseconds / kMicrosecondsPerSecond;
    append_digits(output, static_cast<unsigned>(seconds / 3600), 2);
    output.push_back(':');
    append_digits(output, static_cast<unsigned>((seconds % 3600) / 60), 2);
    output.push_back(':');
    append_digits(output, static_cast<unsigned>(seconds % 60), 2);
    const auto fraction = static_cast<unsigned>(microseconds % kMicrosecondsPerSecond);
    if (fraction != 0) {
        output.push_back('.');
        append_digits(output, fraction, 6);
    }
}

std::string format_date(std::chrono::sys_days day) {
    const std::chrono::year_month_day date{day};
    std::string result;
    result.reserve(10);
    append_digits(result, static_cast<unsigned>(static_cast<int>(date.year())), 4);
    result.push_back('-');
    append_digits(result, static_cast<unsigned>(date.month()), 2);
    result.push_back('-');
    append_digits(result, static_cast<unsigned>(date.day()), 2);
    return result;
}

std::string format_timestamp(std::int64_t microseconds, char separator, std::string_view suffix) {
    const std::chrono::sys_time<std::chrono::microseconds> time{std::chrono::microseconds(microseconds)};
    const auto day = std::chrono::floor<std::chrono::days>(time);
    auto result = format_date(day);
    result.push_back(separator);
    append_clock_time(result, (time - day).count());
    result.append(suffix);
    return result;
}

[[nodiscard]] Result<std::int64_t> parse_offset(std::string_view input) {
    if (input.size() < kOffsetWidth) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "time zone requires a signed HH:MM offset"});
    }
    const auto offset = input.substr(input.size() - kOffsetWidth);
    if ((offset.front() != '+' && offset.front() != '-') || offset[3] != ':') {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "time zone requires a signed HH:MM offset"});
    }
    const auto hours = clock_field(offset.substr(1, 2));
    const auto minutes = clock_field(offset.substr(4, 2));
    if (!hours || !minutes) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "time zone requires a signed HH:MM offset"});
    }
    if (*hours > 14 || *minutes >= 60 || (*hours == 14 && *minutes != 0)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "time zone offset exceeds +/-14:00"});
    }
    const auto coordinate = static_cast<std::int64_t>(*hours * 60 + *minutes) * kMicrosecondsPerMinute;
    return offset.front() == '-' ? -coordinate : coordinate;
}

std::strong_ordering compare_at_coarse_scale(std::int64_t coarse, std::int64_t fine,
                                             std::size_t scale_difference) noexcept {
    const auto divisor = kPowersOfTen[scale_difference];
    if (const auto order = coarse <=> fine / divisor; order != 0) {
        return order;
    }
    return std::int64_t{0} <=> (fine % divisor);
}

} // namespace

Decimal::Decimal(std::int64_t coefficient, std::uint8_t scale) : coefficient_(coefficient), scale_(scale) {}

[[nodiscard]] Result<Decimal> Decimal::from_parts(std::int64_t coefficient, std::uint8_t scale) {
    if (!valid_parts(coefficient, scale)) {
        return std::unexpected(Error{ErrorCode::limit, "DECIMAL coefficient/scale exceeds 18 digits"});
    }
    return Decimal(coefficient, scale);
}

bool Decimal::valid_parts(std::int64_t coefficient, std::uint8_t scale) noexcept {
    return scale <= 18 && magnitude(coefficient) <= kMaximumCoefficient;
}

bool Decimal::fits(std::uint8_t precision, std::uint8_t scale) const noexcept {
    return precision >= 1 && precision <= 18 && scale <= precision && scale_ == scale &&
           magnitude(coefficient_) < static_cast<std::uint64_t>(kPowersOfTen[precision]);
}

[[nodiscard]] Result<Decimal> Decimal::parse(std::string_view input) {
    if (input.empty() || input.size() > 64) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid DECIMAL length"});
    }
    std::size_t offset = 0;
    const bool negative = input.front() == '-';
    if (negative || input.front() == '+') {
        ++offset;
    }
    if (offset == input.size() || !decimal_digit(input[offset])) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "DECIMAL requires an integer part"});
    }
    std::uint64_t coefficient = 0;
    std::uint8_t scale = 0;
    bool fractional = false;
    for (; offset < input.size(); ++offset) {
        const auto value = input[offset];
        if (value == '.' && !fractional && offset + 1 < input.size()) {
            fractional = true;
            continue;
        }
        if (!decimal_digit(value)) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "invalid DECIMAL character", offset});
        }
        const auto digit = static_cast<std::uint64_t>(value - '0');
        if (coefficient > kMaximumCoefficient / 10) {
            return std::unexpected(Error{ErrorCode::limit, "DECIMAL exceeds 18 coefficient digits"});
        }
        coefficient = coefficient * 10 + digit;
        if (fractional && ++scale > 18) {
            return std::unexpected(Error{ErrorCode::limit, "DECIMAL scale exceeds 18"});
        }
    }
    auto signed_coefficient = static_cast<std::int64_t>(coefficient);
    if (negative) {
        signed_coefficient = -signed_coefficient;
    }
    return Decimal(signed_coefficient, scale);
}

std::string Decimal::to_string() const {
    auto result = std::to_string(magnitude(coefficient_));
    if (scale_ > 0) {
        if (result.size() <= scale_) {
            result.insert(0, static_cast<std::size_t>(scale_) + 1 - result.size(), '0');
        }
        result.insert(result.size() - scale_, 1, '.');
    }
    if (coefficient_ < 0) {
        result.insert(result.begin(), '-');
    }
    return result;
}

std::int64_t Decimal::coefficient() const noexcept {
    return coefficient_;
}

std::uint8_t Decimal::scale() const noexcept {
    return scale_;
}

std::strong_ordering Decimal::operator<=>(const Decimal& other) const noexcept {
    if (scale_ == other.scale_) {
        return coefficient_ <=> other.coefficient_;
    }
    if (scale_ < other.scale_) {
        return compare_at_coarse_scale(coefficient_, other.coefficient_,
                                       static_cast<std::size_t>(other.scale_ - scale_));
    }
    return 0 <=> compare_at_coarse_scale(other.coefficient_, coefficient_,
                                         static_cast<std::size_t>(scale_ - other.scale_));
}

bool Decimal::operator==(const Decimal& other) const noexcept {
    return (*this <=> other) == 0;
}

Date::Date(std::int32_t days_since_epoch) : days_since_epoch_(days_since_epoch) {}

[[nodiscard]] Result<Date> Date::from_days(std::int32_t days_since_epoch) {
    if (!valid_days(days_since_epoch)) {
        return std::unexpected(Error{ErrorCode::limit, "DATE year must be in 0001..9999"});
    }
    return Date(days_since_epoch);
}

bool Date::valid_days(std::int32_t days_since_epoch) noexcept {
    const auto day = std::chrono::sys_days(std::chrono::days(days_since_epoch));
    return day >= kFirstDay && day <= kLastDay;
}

[[nodiscard]] Result<Date> Date::parse(std::string_view input) {
    if (input.size() != 10 || input[4] != '-' || input[7] != '-' || !all_digits(input.substr(0, 4)) ||
        !all_digits(input.substr(5, 2)) || !all_digits(input.substr(8, 2))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "DATE requires YYYY-MM-DD"});
    }
    const auto year = digits(input.substr(0, 4));
    const auto month = digits(input.substr(5, 2));
    const auto day = digits(input.substr(8, 2));
    const std::chrono::year_month_day date{std::chrono::year(static_cast<int>(year)),
                                           std::chrono::month(month), std::chrono::day(day)};
    if (year == 0 || !date.ok()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid Gregorian DATE"});
    }
    return Date(static_cast<std::int32_t>(std::chrono::sys_days(date).time_since_epoch().count()));
}

std::string Date::to_string() const {
    return format_date(std::chrono::sys_days(std::chrono::days(days_since_epoch_)));
}

std::int32_t Date::days_since_epoch() const noexcept {
    return days_since_epoch_;
}

Timestamp::Timestamp(std::int64_t microseconds_since_epoch)
    : microseconds_since_epoch_(microseconds_since_epoch) {}

[[nodiscard]] Result<Timestamp> Timestamp::from_microseconds(std::int64_t microseconds_since_epoch) {
    if (!valid_microseconds(microseconds_since_epoch)) {
        return std::unexpected(Error{ErrorCode::limit, "TIMESTAMP year must be in 0001..9999"});
    }
    return Timestamp(microseconds_since_epoch);
}

bool Timestamp::valid_microseconds(std::int64_t microseconds_since_epoch) noexcept {
    constexpr auto first =
        std::chrono::duration_cast<std::chrono::microseconds>(kFirstDay.time_since_epoch()).count();
    constexpr auto last =
        std::chrono::duration_cast<std::chrono::microseconds>(kLastDay.time_since_epoch()).count() +
        kMicrosecondsPerDay - 1;
    return microseconds_since_epoch >= first && microseconds_since_epoch <= last;
}

[[nodiscard]] Result<Timestamp> Timestamp::parse(std::string_view input) {
    if (input.size() < 19 || input.size() > 27 || (input[10] != 'T' && input[10] != ' ')) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "TIMESTAMP requires YYYY-MM-DD HH:MM:SS[.ffffff][Z]"});
    }
    if (input.back() == 'Z') {
        input.remove_suffix(1);
    }
    auto date = Date::parse(input.substr(0, 10));
    if (!date) {
        return std::unexpected(date.error());
    }
    const auto time = Time::parse(input.substr(11));
    if (!time) {
        return std::unexpected(time.error());
    }
    return Timestamp(static_cast<std::int64_t>(date->days_since_epoch()) * kMicrosecondsPerDay +
                     time->coordinate());
}

std::string Timestamp::to_string() const {
    return format_timestamp(microseconds_since_epoch_, 'T', "Z");
}

std::int64_t Timestamp::microseconds_since_epoch() const noexcept {
    return microseconds_since_epoch_;
}

[[nodiscard]] Result<Time> Time::from_coordinate(std::int64_t microseconds) {
    if (!valid_coordinate(microseconds)) {
        return std::unexpected(Error{ErrorCode::limit, "TIME is outside one civil day"});
    }
    return Time(microseconds);
}

bool Time::valid_coordinate(std::int64_t microseconds) noexcept {
    return microseconds >= 0 && microseconds < kMicrosecondsPerDay;
}

[[nodiscard]] Result<Time> Time::parse(std::string_view input) {
    if (input.size() < 8 || input.size() > 15 || input[2] != ':' || input[5] != ':') {
        return std::unexpected(Error{ErrorCode::invalid_argument, "TIME requires HH:MM:SS[.ffffff]"});
    }
    const auto hours = clock_field(input.substr(0, 2));
    const auto minutes = clock_field(input.substr(3, 2));
    const auto seconds = clock_field(input.substr(6, 2));
    if (!hours || !minutes || !seconds) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "TIME requires HH:MM:SS[.ffffff]"});
    }
    if (*hours >= 24 || *minutes >= 60 || *seconds >= 60) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid TIME field"});
    }
    std::int64_t fraction = 0;
    if (input.size() > 8) {
        const auto fractional_digits = input.substr(9);
        if (input[8] != '.' || fractional_digits.empty()) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "TIME fraction requires 1..6 digits"});
        }
        const auto parsed = clock_field(fractional_digits);
        if (!parsed) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "TIME fraction requires 1..6 digits"});
        }
        fraction = *parsed * kPowersOfTen[6 - fractional_digits.size()];
    }
    const auto elapsed_seconds = static_cast<std::int64_t>(*hours * 3600 + *minutes * 60 + *seconds);
    return Time(elapsed_seconds * kMicrosecondsPerSecond + fraction);
}

std::string Time::to_string() const {
    std::string result;
    append_clock_time(result, microseconds_);
    return result;
}

[[nodiscard]] Result<TimeWithZone> TimeWithZone::from_coordinate(std::int64_t utc_microseconds) {
    if (!valid_coordinate(utc_microseconds)) {
        return std::unexpected(Error{ErrorCode::limit, "UTC TIME is outside one day"});
    }
    return TimeWithZone(utc_microseconds);
}

bool TimeWithZone::valid_coordinate(std::int64_t utc_microseconds) noexcept {
    return Time::valid_coordinate(utc_microseconds);
}

[[nodiscard]] Result<TimeWithZone> TimeWithZone::parse(std::string_view input) {
    const auto offset = parse_offset(input);
    if (!offset) {
        return std::unexpected(offset.error());
    }
    const auto time = Time::parse(input.substr(0, input.size() - kOffsetWidth));
    if (!time) {
        return std::unexpected(time.error());
    }
    const auto utc = (time->coordinate() - *offset + kMicrosecondsPerDay) % kMicrosecondsPerDay;
    return TimeWithZone(utc);
}

std::string TimeWithZone::to_string() const {
    std::string result;
    append_clock_time(result, utc_microseconds_);
    result.append("+00:00");
    return result;
}

[[nodiscard]] Result<TimestampWithZone> TimestampWithZone::from_coordinate(std::int64_t utc_microseconds) {
    if (!valid_coordinate(utc_microseconds)) {
        return std::unexpected(Error{ErrorCode::limit, "UTC TIMESTAMP year must be in 0001..9999"});
    }
    return TimestampWithZone(utc_microseconds);
}

bool TimestampWithZone::valid_coordinate(std::int64_t utc_microseconds) noexcept {
    return Timestamp::valid_microseconds(utc_microseconds);
}

[[nodiscard]] Result<TimestampWithZone> TimestampWithZone::parse(std::string_view input) {
    const auto offset = parse_offset(input);
    if (!offset) {
        return std::unexpected(offset.error());
    }
    const auto civil = input.substr(0, input.size() - kOffsetWidth);
    if (civil.size() < 19 || civil[10] != ' ' || civil.back() == 'Z') {
        return std::unexpected(Error{ErrorCode::invalid_argument,
                                     "zoned TIMESTAMP requires YYYY-MM-DD HH:MM:SS[.ffffff]+/-HH:MM"});
    }
    const auto timestamp = Timestamp::parse(civil);
    if (!timestamp) {
        return std::unexpected(timestamp.error());
    }
    return from_coordinate(timestamp->microseconds_since_epoch() - *offset);
}

std::string TimestampWithZone::to_string() const {
    return format_timestamp(utc_microseconds_, ' ', "+00:00");
}

[[nodiscard]] Result<YearMonthInterval> YearMonthInterval::from_coordinate(std::int64_t months) {
    if (!valid_coordinate(months)) {
        return std::unexpected(
            Error{ErrorCode::limit, "year-month interval exceeds the signed magnitude limit"});
    }
    return YearMonthInterval(months);
}

bool YearMonthInterval::valid_coordinate(std::int64_t months) noexcept {
    return months != std::numeric_limits<std::int64_t>::min();
}

std::string YearMonthInterval::to_string() const {
    const auto months = magnitude(months_);
    auto result = months_ < 0 ? std::string{"-"} : std::string{};
    result.append(std::to_string(months / 12));
    result.push_back('-');
    append_digits(result, static_cast<unsigned>(months % 12), 2);
    return result;
}

[[nodiscard]] Result<DayTimeInterval> DayTimeInterval::from_coordinate(std::int64_t microseconds) {
    if (!valid_coordinate(microseconds)) {
        return std::unexpected(
            Error{ErrorCode::limit, "day-time interval exceeds the signed magnitude limit"});
    }
    return DayTimeInterval(microseconds);
}

bool DayTimeInterval::valid_coordinate(std::int64_t microseconds) noexcept {
    return microseconds != std::numeric_limits<std::int64_t>::min();
}

std::string DayTimeInterval::to_string() const {
    const auto microseconds = magnitude(microseconds_);
    auto result = microseconds_ < 0 ? std::string{"-"} : std::string{};
    const auto day = static_cast<std::uint64_t>(kMicrosecondsPerDay);
    result.append(std::to_string(microseconds / day));
    result.push_back(' ');
    append_clock_time(result, static_cast<std::int64_t>(microseconds % day));
    return result;
}

} // namespace glifistore
