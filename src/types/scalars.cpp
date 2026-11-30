#include "glifistore/scalars.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace glifistore {
namespace {

constexpr std::uint64_t kMaximumCoefficient = 999999999999999999;
static_assert(kMaximumCoefficient % 10 == 9);
constexpr auto kDecimalPowers = [] {
    std::array<std::int64_t, 19> powers{};
    powers.front() = 1;
    for (std::size_t index = 1; index < powers.size(); ++index) {
        powers[index] = powers[index - 1] * 10;
    }
    return powers;
}();
constexpr std::int64_t kMicrosecondsPerSecond = 1000000;
constexpr std::int64_t kMicrosecondsPerDay = 86400 * kMicrosecondsPerSecond;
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

void append_digits(std::string& output, unsigned value, std::size_t width) {
    const auto start = output.size();
    output.append(width, '0');
    for (std::size_t index = 0; index < width; ++index) {
        output[start + width - index - 1] = static_cast<char>('0' + value % 10);
        value /= 10;
    }
}

std::strong_ordering compare_at_coarse_scale(std::int64_t coarse, std::int64_t fine,
                                             std::size_t scale_difference) noexcept {
    const auto divisor = kDecimalPowers[scale_difference];
    if (const auto order = coarse <=> fine / divisor; order != 0) {
        return order;
    }
    return std::int64_t{0} <=> (fine % divisor);
}

} // namespace

Decimal::Decimal(std::int64_t coefficient, std::uint8_t scale) : coefficient_(coefficient), scale_(scale) {}

[[nodiscard]] Result<Decimal> Decimal::from_parts(std::int64_t coefficient, std::uint8_t scale) {
    if (scale > 18 || magnitude(coefficient) > kMaximumCoefficient) {
        return std::unexpected(Error{ErrorCode::limit, "DECIMAL coefficient/scale exceeds 18 digits"});
    }
    return Decimal(coefficient, scale);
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
    const auto day = std::chrono::sys_days(std::chrono::days(days_since_epoch));
    if (day < kFirstDay || day > kLastDay) {
        return std::unexpected(Error{ErrorCode::limit, "DATE year must be in 0001..9999"});
    }
    return Date(days_since_epoch);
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
    const std::chrono::year_month_day date{std::chrono::sys_days(std::chrono::days(days_since_epoch_))};
    std::string result;
    result.reserve(10);
    append_digits(result, static_cast<unsigned>(static_cast<int>(date.year())), 4);
    result.push_back('-');
    append_digits(result, static_cast<unsigned>(date.month()), 2);
    result.push_back('-');
    append_digits(result, static_cast<unsigned>(date.day()), 2);
    return result;
}

std::int32_t Date::days_since_epoch() const noexcept {
    return days_since_epoch_;
}

Timestamp::Timestamp(std::int64_t microseconds_since_epoch)
    : microseconds_since_epoch_(microseconds_since_epoch) {}

[[nodiscard]] Result<Timestamp> Timestamp::from_microseconds(std::int64_t microseconds_since_epoch) {
    const auto first =
        std::chrono::duration_cast<std::chrono::microseconds>(kFirstDay.time_since_epoch()).count();
    const auto last =
        std::chrono::duration_cast<std::chrono::microseconds>(kLastDay.time_since_epoch()).count() +
        kMicrosecondsPerDay - 1;
    if (microseconds_since_epoch < first || microseconds_since_epoch > last) {
        return std::unexpected(Error{ErrorCode::limit, "TIMESTAMP year must be in 0001..9999"});
    }
    return Timestamp(microseconds_since_epoch);
}

[[nodiscard]] Result<Timestamp> Timestamp::parse(std::string_view input) {
    if (input.size() < 19 || input.size() > 27 || (input[10] != 'T' && input[10] != ' ') ||
        input[13] != ':' || input[16] != ':' || !all_digits(input.substr(11, 2)) ||
        !all_digits(input.substr(14, 2)) || !all_digits(input.substr(17, 2))) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "TIMESTAMP requires YYYY-MM-DD HH:MM:SS[.ffffff][Z]"});
    }
    auto date = Date::parse(input.substr(0, 10));
    if (!date) {
        return std::unexpected(date.error());
    }
    const auto hour = digits(input.substr(11, 2));
    const auto minute = digits(input.substr(14, 2));
    const auto second = digits(input.substr(17, 2));
    if (hour >= 24 || minute >= 60 || second >= 60) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid TIMESTAMP time"});
    }
    auto suffix = input.substr(19);
    if (!suffix.empty() && suffix.back() == 'Z') {
        suffix.remove_suffix(1);
    }
    std::int64_t fraction = 0;
    if (!suffix.empty()) {
        if (suffix.front() != '.' || suffix.size() < 2 || suffix.size() > 7 ||
            !all_digits(suffix.substr(1))) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "TIMESTAMP fraction requires 1..6 digits"});
        }
        fraction = static_cast<std::int64_t>(digits(suffix.substr(1)));
        for (auto width = suffix.size() - 1; width < 6; ++width) {
            fraction *= 10;
        }
    }
    const auto seconds = static_cast<std::int64_t>(hour * 3600 + minute * 60 + second);
    return Timestamp(static_cast<std::int64_t>(date->days_since_epoch()) * kMicrosecondsPerDay +
                     seconds * kMicrosecondsPerSecond + fraction);
}

std::string Timestamp::to_string() const {
    const std::chrono::sys_time<std::chrono::microseconds> time{
        std::chrono::microseconds(microseconds_since_epoch_)};
    const auto day = std::chrono::floor<std::chrono::days>(time);
    const auto date = Date::from_days(static_cast<std::int32_t>(day.time_since_epoch().count()));
    auto result = date->to_string();
    result.push_back('T');
    const auto remainder = (time - day).count();
    const auto seconds = remainder / kMicrosecondsPerSecond;
    append_digits(result, static_cast<unsigned>(seconds / 3600), 2);
    result.push_back(':');
    append_digits(result, static_cast<unsigned>((seconds % 3600) / 60), 2);
    result.push_back(':');
    append_digits(result, static_cast<unsigned>(seconds % 60), 2);
    const auto fraction = static_cast<unsigned>(remainder % kMicrosecondsPerSecond);
    if (fraction != 0) {
        result.push_back('.');
        append_digits(result, fraction, 6);
    }
    result.push_back('Z');
    return result;
}

std::int64_t Timestamp::microseconds_since_epoch() const noexcept {
    return microseconds_since_epoch_;
}

} // namespace glifistore
