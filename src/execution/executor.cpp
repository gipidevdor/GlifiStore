// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_rows.hpp"
#include "concurrency/work_ranges.hpp"
#include "core/memory_primary_key.hpp"
#include "core/state.hpp"
#include "execution/memory_point_update.hpp"
#include "execution/named_zone.hpp"
#include "execution/ordered_sort_work.hpp"
#include "execution/temporal_arithmetic.hpp"
#include "glifistore/core/codec.hpp"
#include "types/temporal_precision.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <mutex>
#include <new>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore::detail {
namespace {
struct ExecutionFailure {
    Error error;
};

[[noreturn]] void fail(std::string message, ErrorCode code = ErrorCode::invalid_argument) {
    throw ExecutionFailure{Error{code, std::move(message)}};
}

enum class Type {
    null,
    integer,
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
constexpr std::size_t kMaxExpressionDepth = 128;
constexpr std::uint8_t kDecimalDigits = 18;
constexpr auto kDecimalPowers = [] {
    std::array<std::int64_t, kDecimalDigits + 1> powers{};
    powers.front() = 1;
    for (std::size_t index = 1; index < powers.size(); ++index) {
        powers[index] = powers[index - 1] * 10;
    }
    return powers;
}();

Type value_type(const Value& value) {
    return static_cast<Type>(value.index());
}

Type column_type(SqlType type) {
    switch (type) {
    case SqlType::bigint:
        return Type::integer;
    case SqlType::real:
        return Type::real;
    case SqlType::text:
        return Type::text;
    case SqlType::boolean:
        return Type::boolean;
    case SqlType::date:
        return Type::date;
    case SqlType::timestamp:
        return Type::timestamp;
    case SqlType::decimal:
        return Type::decimal;
    case SqlType::time:
        return Type::time;
    case SqlType::time_with_zone:
        return Type::time_with_zone;
    case SqlType::timestamp_with_zone:
        return Type::timestamp_with_zone;
    case SqlType::year_month_interval:
        return Type::year_month_interval;
    case SqlType::day_time_interval:
        return Type::day_time_interval;
    }
    fail("invalid column type", ErrorCode::corruption);
}

constexpr SqlType sql_type(Type type) noexcept {
    assert(type != Type::null);
    // Both maps follow the Value ordinals. SqlType omits the leading NULL.
    return static_cast<SqlType>(std::to_underlying(type) - 1);
}

constexpr bool temporal(Type type) noexcept {
    return type != Type::null && is_temporal(sql_type(type));
}

constexpr bool interval(Type type) noexcept {
    return type != Type::null && is_interval(sql_type(type));
}

Type bind_temporal_binary(Type left, Type right, char operation) {
    if (left != Type::null && right != Type::null) {
        if (const auto result = temporal_arithmetic_type(sql_type(left), sql_type(right), operation)) {
            return column_type(*result);
        }
    } else {
        constexpr std::array candidates{SqlType::bigint,
                                        SqlType::date,
                                        SqlType::timestamp,
                                        SqlType::time,
                                        SqlType::time_with_zone,
                                        SqlType::timestamp_with_zone,
                                        SqlType::year_month_interval,
                                        SqlType::day_time_interval};
        std::optional<SqlType> inferred;
        for (const auto candidate : candidates) {
            const auto result =
                temporal_arithmetic_type(left == Type::null ? candidate : sql_type(left),
                                         right == Type::null ? candidate : sql_type(right), operation);
            if (result) {
                if (inferred && *inferred != *result) {
                    return Type::null;
                }
                inferred = result;
            }
        }
        if (inferred) {
            return column_type(*inferred);
        }
    }
    fail("invalid temporal arithmetic operands");
}

bool numeric(Type type) {
    return type == Type::integer || type == Type::real;
}

bool nullable_numeric(Type type) {
    return numeric(type) || type == Type::null;
}

bool nullable_boolean(Type type) {
    return type == Type::boolean || type == Type::null;
}

bool nullable_decimal(Type type) {
    return type == Type::decimal || type == Type::null;
}

bool valid_decimal_type(std::uint8_t precision, std::uint8_t scale) noexcept {
    return precision != 0 && precision <= kDecimalDigits && scale <= precision;
}

[[nodiscard]] Result<Decimal> rescale_decimal(std::int64_t coefficient, std::uint8_t source_scale,
                                              std::uint8_t precision, std::uint8_t scale) {
    if (!valid_decimal_type(precision, scale)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid DECIMAL precision or scale"});
    }
    if (source_scale > scale) {
        const auto divisor = kDecimalPowers[source_scale - scale];
        if (coefficient % divisor != 0) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "inexact DECIMAL scaling"});
        }
        coefficient /= divisor;
    }
    const auto multiplier = source_scale < scale ? kDecimalPowers[scale - source_scale] : 1;
    const auto limit = (kDecimalPowers[precision] - 1) / multiplier;
    if (coefficient < -limit || coefficient > limit) {
        return std::unexpected(Error{ErrorCode::limit, "DECIMAL exceeds declared precision"});
    }
    return Decimal::from_parts(coefficient * multiplier, scale);
}

[[nodiscard]] Result<Decimal> cast_decimal(const Value& value, std::uint8_t precision, std::uint8_t scale) {
    if (const auto* decimal = std::get_if<Decimal>(&value)) {
        return rescale_decimal(decimal->coefficient(), decimal->scale(), precision, scale);
    }
    if (const auto* integer = std::get_if<std::int64_t>(&value)) {
        return rescale_decimal(*integer, 0, precision, scale);
    }
    if (const auto* text = std::get_if<std::string>(&value)) {
        auto decimal = Decimal::parse(*text);
        if (!decimal) {
            return std::unexpected(std::move(decimal.error()));
        }
        return rescale_decimal(decimal->coefficient(), decimal->scale(), precision, scale);
    }
    return std::unexpected(Error{ErrorCode::unsupported, "DECIMAL cast requires DECIMAL, BIGINT or text"});
}

constexpr auto kDecimalCoefficientLimit = static_cast<std::uint64_t>(kDecimalPowers.back() - 1);
constexpr std::size_t kDecimalLimbDigits = 9;
constexpr auto kDecimalRadix = static_cast<std::uint64_t>(kDecimalPowers[kDecimalLimbDigits]);
static_assert(kDecimalCoefficientLimit <= std::numeric_limits<std::uint64_t>::max() / 10);
static_assert(kDecimalRadix * kDecimalRadix <= std::numeric_limits<std::uint64_t>::max() / 2);

std::uint64_t decimal_magnitude(const Decimal& value) noexcept {
    const auto coefficient = value.coefficient();
    return static_cast<std::uint64_t>(coefficient < 0 ? -coefficient : coefficient);
}

Error decimal_arithmetic_overflow() {
    return {ErrorCode::limit, "DECIMAL arithmetic exceeds 18 digits"};
}

[[nodiscard]] Result<Decimal> rounded_decimal(std::uint64_t magnitude, std::uint8_t scale, bool negative,
                                              bool round_up) {
    if (magnitude > kDecimalCoefficientLimit - static_cast<unsigned>(round_up)) {
        return std::unexpected(decimal_arithmetic_overflow());
    }
    const auto coefficient = static_cast<std::int64_t>(magnitude + static_cast<unsigned>(round_up));
    return Decimal::from_parts(negative ? -coefficient : coefficient, scale);
}

bool round_half_away(std::uint64_t remainder, std::uint64_t divisor) noexcept {
    return remainder >= divisor - remainder;
}

// Limbs are little-endian in base 1e9. Each long-division step stays below 1e18.
std::uint64_t discard_decimal_places(std::array<std::uint64_t, 4>& limbs, std::size_t places) noexcept {
    assert(places <= kDecimalDigits);
    std::uint64_t remainder = 0;
    std::uint64_t place_value = 1;
    while (places != 0) {
        const auto count = std::min(places, kDecimalLimbDigits);
        const auto divisor = static_cast<std::uint64_t>(kDecimalPowers[count]);
        std::uint64_t tail = 0;
        for (auto limb = limbs.rbegin(); limb != limbs.rend(); ++limb) {
            const auto part = tail * kDecimalRadix + *limb;
            *limb = part / divisor;
            tail = part % divisor;
        }
        remainder += tail * place_value;
        place_value *= divisor;
        places -= count;
    }
    return remainder;
}

[[nodiscard]] Result<Decimal> multiply_decimal(const Decimal& left, const Decimal& right) {
    const auto first = decimal_magnitude(left);
    const auto second = decimal_magnitude(right);
    const auto first_low = first % kDecimalRadix;
    const auto first_high = first / kDecimalRadix;
    const auto second_low = second % kDecimalRadix;
    const auto second_high = second / kDecimalRadix;
    const auto low = first_low * second_low;
    const auto middle = first_high * second_low + first_low * second_high + low / kDecimalRadix;
    const auto high = first_high * second_high + middle / kDecimalRadix;
    std::array limbs{low % kDecimalRadix, middle % kDecimalRadix, high % kDecimalRadix, high / kDecimalRadix};
    const auto full_scale = static_cast<unsigned>(left.scale()) + right.scale();
    auto scale = std::min(full_scale, static_cast<unsigned>(kDecimalDigits));
    if (full_scale > scale) {
        const auto places = full_scale - scale;
        const auto remainder = discard_decimal_places(limbs, places);
        if (round_half_away(remainder, static_cast<std::uint64_t>(kDecimalPowers[places]))) {
            // At least one place was discarded, so the increment fits the four limbs.
            for (auto& limb : limbs) {
                if (++limb < kDecimalRadix) {
                    break;
                }
                limb = 0;
            }
        }
    }
    if (limbs[2] != 0 || limbs[3] != 0) {
        // Strip just enough fractional zeros for the two-limb coefficient. Reject any loss.
        auto leading = limbs[3] == 0 ? limbs[2] : limbs[3];
        auto places = limbs[3] == 0 ? 0U : static_cast<unsigned>(kDecimalLimbDigits);
        for (; leading != 0; leading /= 10) {
            ++places;
        }
        if (places > scale || discard_decimal_places(limbs, places) != 0) {
            return std::unexpected(decimal_arithmetic_overflow());
        }
        scale -= places;
    }
    return rounded_decimal(limbs[1] * kDecimalRadix + limbs[0], static_cast<std::uint8_t>(scale),
                           (left.coefficient() < 0) != (right.coefficient() < 0), false);
}

[[nodiscard]] Result<Decimal> divide_decimal(const Decimal& left, const Decimal& right) {
    const auto denominator = decimal_magnitude(right);
    if (denominator == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "DECIMAL division by zero"});
    }
    const auto numerator = decimal_magnitude(left);
    const auto scale = std::max({std::uint8_t{6}, left.scale(), right.scale()});
    auto quotient = numerator / denominator;
    auto remainder = numerator % denominator;
    const auto places = static_cast<unsigned>(scale) + right.scale() - left.scale();
    // Scale is at least left.scale(), so 0..36 decimal digits suffice. remainder * 10 fits uint64_t.
    for (unsigned index = 0; index < places; ++index) {
        if (quotient > kDecimalCoefficientLimit / 10) {
            return std::unexpected(decimal_arithmetic_overflow());
        }
        const auto shifted = remainder * 10;
        quotient = quotient * 10 + shifted / denominator;
        remainder = shifted % denominator;
    }
    return rounded_decimal(quotient, scale, (left.coefficient() < 0) != (right.coefficient() < 0),
                           round_half_away(remainder, denominator));
}

[[nodiscard]] Result<Decimal> round_decimal(const Decimal& value, std::int64_t requested_scale) {
    if (requested_scale < 0 || requested_scale > kDecimalDigits) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "ROUND scale must be between 0 and 18"});
    }
    const auto scale = static_cast<std::uint8_t>(requested_scale);
    if (scale >= value.scale()) {
        return rescale_decimal(value.coefficient(), value.scale(), kDecimalDigits, scale);
    }
    const auto divisor = static_cast<std::uint64_t>(kDecimalPowers[value.scale() - scale]);
    const auto magnitude = decimal_magnitude(value);
    return rounded_decimal(magnitude / divisor, scale, value.coefficient() < 0,
                           round_half_away(magnitude % divisor, divisor));
}

template <std::move_constructible T> T checked_result(Result<T> result) {
    if (!result) {
        throw ExecutionFailure{std::move(result.error())};
    }
    return std::move(*result);
}

Decimal add_or_subtract_decimal(const Decimal& left, const Decimal& right, bool subtract = false) {
    const auto scale = std::max(left.scale(), right.scale());
    constexpr auto limit = 2 * (kDecimalPowers.back() - 1);
    static_assert(limit <= std::numeric_limits<std::int64_t>::max() / 2);
    const auto align = [scale](const Decimal& operand) {
        const auto multiplier = kDecimalPowers[scale - operand.scale()];
        const auto coefficient = operand.coefficient();
        // The operand already at the result scale has at most 18 digits to cancel.
        if (coefficient < -limit / multiplier || coefficient > limit / multiplier) {
            fail("DECIMAL arithmetic exceeds 18 digits", ErrorCode::limit);
        }
        return coefficient * multiplier;
    };
    const auto first = align(left);
    const auto second = align(right);
    return checked_result(Decimal::from_parts(subtract ? first - second : first + second, scale));
}

struct ExpressionBindings {
    std::map<std::string_view, std::size_t, std::less<>> columns;
    std::map<std::string_view, NamedZone, std::less<>> zones;

    void bind_zone(std::string_view name) {
        if (zones.contains(name)) {
            return;
        }
        if (zones.size() >= 32) {
            fail("statement exceeds 32 named time zones", ErrorCode::limit);
        }
        zones.emplace(name, checked_result(NamedZone::load(name)));
    }

    [[nodiscard]] const NamedZone& zone(std::string_view name) const {
        const auto bound = zones.find(name);
        if (bound == zones.end()) {
            fail("missing bound time zone", ErrorCode::execution);
        }
        return bound->second;
    }
};

std::size_t find_column(const Table& table, std::string_view name,
                        const ExpressionBindings* bindings = nullptr) {
    if (bindings && !bindings->columns.empty()) {
        if (const auto found = bindings->columns.find(name); found != bindings->columns.end()) {
            return found->second;
        }
        fail("unknown column: " + std::string(name));
    }
    for (std::size_t index = 0; index < table.columns.size(); ++index) {
        if (table.columns[index].name == name) {
            return index;
        }
    }
    fail("unknown column: " + std::string(name));
}

Table& find_table(CatalogState& state, const std::string& name) {
    const auto found = state.tables.find(name);
    if (found == state.tables.end()) {
        fail("unknown table: " + name);
    }
    return found->second;
}

const Table& find_table(const CatalogState& state, const std::string& name) {
    const auto found = state.tables.find(name);
    if (found == state.tables.end()) {
        fail("unknown table: " + name);
    }
    return found->second;
}

void validate_value(const Value& value) {
    if (value.valueless_by_exception()) {
        fail("SQL value has no active alternative");
    }
    if (const auto* text = std::get_if<std::string>(&value); text && text->size() > kMaxTextBytes) {
        fail("text exceeds 1 MiB limit", ErrorCode::limit);
    }
    if (const auto* real = std::get_if<double>(&value); real && !std::isfinite(*real)) {
        fail("non-finite DOUBLE values are unsupported");
    }
}

void validate_column_value(const Value& value, const Column& column) {
    validate_value(value);
    if (std::holds_alternative<std::monostate>(value)) {
        if (!column.nullable || column.primary_key) {
            fail("NULL violates constraint on " + column.name, ErrorCode::constraint);
        }
        return;
    }
    if (value_type(value) != column_type(column.type) &&
        !(column.type == SqlType::real && std::holds_alternative<std::int64_t>(value))) {
        fail("value type does not match column " + column.name, ErrorCode::constraint);
    }
    if (const auto* decimal = std::get_if<Decimal>(&value);
        decimal && !decimal->fits(column.decimal_precision, column.decimal_scale)) {
        fail("DECIMAL value does not fit column " + column.name, ErrorCode::constraint);
    }
    if (!matches_temporal_column_modifiers(value, column)) {
        fail("value does not fit temporal precision or qualifier of column " + column.name,
             ErrorCode::constraint);
    }
    if (const auto* text = std::get_if<std::string>(&value);
        text && column.max_length != 0 && text->size() > column.max_length) {
        fail("VARCHAR byte length exceeded on " + column.name, ErrorCode::constraint);
    }
}

Value coerce(Value value, const Column& column) {
    if (column.type == SqlType::real && std::holds_alternative<std::int64_t>(value)) {
        value = static_cast<double>(std::get<std::int64_t>(value));
    }
    if (column.type == SqlType::decimal &&
        (std::holds_alternative<Decimal>(value) || std::holds_alternative<std::int64_t>(value))) {
        auto converted = cast_decimal(value, column.decimal_precision, column.decimal_scale);
        if (!converted) {
            fail("DECIMAL value does not fit column " + column.name, ErrorCode::constraint);
        }
        return *converted;
    }
    validate_column_value(value, column);
    return value;
}

Type bind_expression(const sql::Expr& expression, const Table* table, std::span<const Value> parameters,
                     std::size_t& parameter_count, ExpressionBindings& bindings, bool aggregates,
                     bool inside_aggregate = false, std::size_t depth = 0) {
    if (!expression || depth >= kMaxExpressionDepth) {
        fail("expression nesting exceeds 128", ErrorCode::limit);
    }
    const auto& node = *expression;
    using Kind = sql::Expression::Kind;
    if (node.kind == Kind::literal) {
        validate_value(node.literal);
        return value_type(node.literal);
    }
    if (node.kind == Kind::column) {
        if (!table) {
            fail("column references are not valid in VALUES");
        }
        return column_type(table->columns[find_column(*table, node.name, &bindings)].type);
    }
    if (node.kind == Kind::parameter) {
        if (node.parameter_index >= parameters.size()) {
            fail("missing SQL parameter");
        }
        parameter_count = std::max(parameter_count, node.parameter_index + 1);
        return value_type(parameters[node.parameter_index]);
    }
    if (node.kind == Kind::star) {
        fail("star is valid only in SELECT * or COUNT(*)");
    }
    if (node.kind == Kind::cast_decimal) {
        if (node.children.size() != 1 || !valid_decimal_type(node.decimal_precision, node.decimal_scale)) {
            fail("invalid DECIMAL cast");
        }
        const auto operand = bind_expression(node.children[0], table, parameters, parameter_count, bindings,
                                             aggregates, inside_aggregate, depth + 1);
        if (!nullable_decimal(operand) && operand != Type::integer && operand != Type::text) {
            fail("DECIMAL cast requires DECIMAL, BIGINT or text", ErrorCode::unsupported);
        }
        return Type::decimal;
    }
    if (node.kind == Kind::round_decimal) {
        if (node.children.empty() || node.children.size() > 2) {
            fail("ROUND requires a DECIMAL and an optional BIGINT scale");
        }
        const auto operand = bind_expression(node.children[0], table, parameters, parameter_count, bindings,
                                             aggregates, inside_aggregate, depth + 1);
        if (!nullable_decimal(operand)) {
            fail("ROUND requires DECIMAL", ErrorCode::unsupported);
        }
        if (node.children.size() == 2) {
            const auto scale = bind_expression(node.children[1], table, parameters, parameter_count, bindings,
                                               aggregates, inside_aggregate, depth + 1);
            if (scale != Type::null && scale != Type::integer) {
                fail("ROUND scale requires BIGINT", ErrorCode::unsupported);
            }
        }
        return Type::decimal;
    }
    if (node.kind == Kind::at_time_zone) {
        if (node.children.size() != 1) {
            fail("AT TIME ZONE requires a timestamp");
        }
        const auto operand = bind_expression(node.children[0], table, parameters, parameter_count, bindings,
                                             aggregates, inside_aggregate, depth + 1);
        if (operand != Type::timestamp && operand != Type::timestamp_with_zone && operand != Type::null) {
            fail("AT TIME ZONE requires a timestamp", ErrorCode::unsupported);
        }
        bindings.bind_zone(node.name);
        if (operand == Type::null) {
            return Type::null;
        }
        return operand == Type::timestamp ? Type::timestamp_with_zone : Type::timestamp;
    }
    if (node.kind == Kind::call) {
        if (!aggregates || inside_aggregate || node.children.size() != 1) {
            fail("aggregate is not valid in this expression");
        }
        if (node.name != "sum" && node.name != "count") {
            fail("unsupported function", ErrorCode::unsupported);
        }
        if (node.children[0]->kind == Kind::star) {
            if (node.name != "count") {
                fail("only COUNT accepts a star argument");
            }
            return Type::integer;
        }
        const auto type = bind_expression(node.children[0], table, parameters, parameter_count, bindings,
                                          aggregates, true, depth + 1);
        if (node.name == "count") {
            return Type::integer;
        }
        if (!nullable_numeric(type) && type != Type::decimal && !interval(type)) {
            fail("SUM requires a numeric or interval expression");
        }
        return type;
    }
    if (node.kind == Kind::unary) {
        if (node.children.size() != 1) {
            fail("invalid unary expression");
        }
        const auto type = bind_expression(node.children[0], table, parameters, parameter_count, bindings,
                                          aggregates, inside_aggregate, depth + 1);
        if (node.name == "not") {
            if (!nullable_boolean(type)) {
                fail("NOT requires BOOLEAN");
            }
            return Type::boolean;
        }
        if ((node.name != "+" && node.name != "-") ||
            (!nullable_numeric(type) && type != Type::decimal && !interval(type))) {
            fail("unary arithmetic requires a numeric or interval expression");
        }
        return type;
    }
    if (node.children.size() != 2) {
        fail("invalid binary expression");
    }
    const auto left = bind_expression(node.children[0], table, parameters, parameter_count, bindings,
                                      aggregates, inside_aggregate, depth + 1);
    const auto right = bind_expression(node.children[1], table, parameters, parameter_count, bindings,
                                       aggregates, inside_aggregate, depth + 1);
    if (node.name == "and" || node.name == "or") {
        if (!nullable_boolean(left) || !nullable_boolean(right)) {
            fail("AND and OR require BOOLEAN operands");
        }
        return Type::boolean;
    }
    if (node.name == "is" || node.name == "is not") {
        return Type::boolean;
    }
    if (node.name == "+" || node.name == "-" || node.name == "*" || node.name == "/") {
        if (left == Type::decimal || right == Type::decimal) {
            if (!nullable_decimal(left) || !nullable_decimal(right)) {
                fail("DECIMAL arithmetic requires two DECIMAL operands", ErrorCode::unsupported);
            }
            return Type::decimal;
        }
        if (temporal(left) || temporal(right)) {
            return bind_temporal_binary(left, right, node.name.front());
        }
        if (!nullable_numeric(left) || !nullable_numeric(right)) {
            fail("arithmetic requires numeric operands");
        }
        return left == Type::real || right == Type::real ? Type::real : left == Type::null ? right : left;
    }
    if ((left == Type::decimal || right == Type::decimal) &&
        (!nullable_decimal(left) || !nullable_decimal(right))) {
        fail("DECIMAL comparison requires two DECIMAL operands", ErrorCode::unsupported);
    }
    if (left != Type::null && right != Type::null && left != right && !(numeric(left) && numeric(right))) {
        fail("comparison requires compatible operand types");
    }
    return Type::boolean;
}

std::int64_t checked_add(std::int64_t left, std::int64_t right) {
    if ((right > 0 && left > std::numeric_limits<std::int64_t>::max() - right) ||
        (right < 0 && left < std::numeric_limits<std::int64_t>::min() - right)) {
        fail("BIGINT overflow");
    }
    return left + right;
}

std::int64_t checked_multiply(std::int64_t left, std::int64_t right) {
    if (left == 0 || right == 0) {
        return 0;
    }
    const auto minimum = std::numeric_limits<std::int64_t>::min();
    const auto maximum = std::numeric_limits<std::int64_t>::max();
    if ((left == -1 && right == minimum) || (right == -1 && left == minimum) ||
        (left > 0 && right > 0 && left > maximum / right) ||
        (left > 0 && right < 0 && right < minimum / left) ||
        (left < 0 && right > 0 && left < minimum / right) ||
        (left < 0 && right < 0 && left < maximum / right)) {
        fail("BIGINT multiplication overflow");
    }
    return left * right;
}

double as_double(const Value& value) {
    if (const auto* integer = std::get_if<std::int64_t>(&value)) {
        return static_cast<double>(*integer);
    }
    return std::get<double>(value);
}

int compare_integer_real(std::int64_t integer, double real) {
    // Avoid rounding BIGINT to DOUBLE before comparison above the exact 53-bit range.
    if (real >= 9223372036854775808.0) {
        return -1;
    }
    if (real < -9223372036854775808.0) {
        return 1;
    }
    const auto truncated = static_cast<std::int64_t>(real);
    if (integer != truncated) {
        return integer < truncated ? -1 : 1;
    }
    const auto converted = static_cast<double>(truncated);
    return converted < real ? -1 : converted > real ? 1 : 0;
}

int compare(const Value& left, const Value& right) {
    if (const auto* integer = std::get_if<std::int64_t>(&left)) {
        if (const auto* real = std::get_if<double>(&right)) {
            return compare_integer_real(*integer, *real);
        }
    }
    if (const auto* real = std::get_if<double>(&left)) {
        if (const auto* integer = std::get_if<std::int64_t>(&right)) {
            return -compare_integer_real(*integer, *real);
        }
    }
    const auto order = left <=> right;
    return order < 0 ? -1 : order > 0 ? 1 : 0;
}

struct InputRows {
    const ColumnSegment* base;
    const DeltaRows* delta = nullptr;
    std::span<const Row> materialized{};

    InputRows(const ColumnSegment* column_base, const DeltaRows& rows) noexcept
        : base(column_base), delta(&rows) {}

    explicit InputRows(std::span<const Row> rows) noexcept : base(nullptr), materialized(rows) {}

    [[nodiscard]] std::size_t base_size() const noexcept {
        return base ? base->row_count : 0;
    }

    [[nodiscard]] std::size_t delta_size() const noexcept {
        return delta ? delta->size() : materialized.size();
    }

    [[nodiscard]] std::size_t delta_row_width(std::size_t ordinal) const noexcept {
        if (!delta) {
            return materialized[ordinal].values.size();
        }
        return delta->stores_bigints() ? delta->bigints_at(ordinal).size() : (*delta)[ordinal].size();
    }

    // A native BIGINT refers to the caller's scratch until it is reused. Generic cells stay borrowed.
    [[nodiscard]] const Value& value(std::size_t row, std::size_t column, Value& scratch) const noexcept {
        const auto base_rows = base_size();
        if (row < base_rows) {
            assert(base != nullptr);
            return base->columns[column][row];
        }
        const auto ordinal = row - base_rows;
        return delta ? delta->read_cell(ordinal, column, scratch) : materialized[ordinal].values[column];
    }
};

constexpr auto kNoRow = std::numeric_limits<std::size_t>::max();
constexpr std::size_t kStatementWorkBudget = 10'000'000;

struct GroupRows {
    std::span<const std::size_t> members;
    std::size_t count;
    DatabaseState* scan_workers = nullptr;

    [[nodiscard]] std::size_t row(std::size_t position) const noexcept {
        return members.empty() ? position : members[position];
    }
};

struct Evaluation {
    const Table* table;
    const InputRows* rows;
    std::span<const Value> parameters;
    const GroupRows* group = nullptr;
    std::size_t* work_budget = nullptr;
    std::size_t row = kNoRow;
    const ExpressionBindings* bindings = nullptr;
};

void consume_work(std::size_t& budget, std::size_t units) {
    if (units > budget) {
        fail("statement exceeds 10 million execution steps", ErrorCode::limit);
    }
    budget -= units;
}

constexpr std::size_t kTextBytesPerWorkUnit = 64;

std::size_t text_comparison_units(const std::string& left, const std::string& right) noexcept {
    return std::min(left.size(), right.size()) / kTextBytesPerWorkUnit;
}

int compare_expression_operands(const Value& left, const Value& right, std::size_t* work_budget) {
    if (const auto* left_text = std::get_if<std::string>(&left)) {
        // Binding admitted a compatible pair and expression evaluation has excluded NULL.
        const auto& right_text = std::get<std::string>(right);
        if (work_budget) {
            consume_work(*work_budget, text_comparison_units(*left_text, right_text));
        }
        return left_text->compare(right_text);
    }
    return compare(left, right);
}

void consume_work(const Evaluation& context, std::size_t units = 1) {
    if (context.work_budget) {
        consume_work(*context.work_budget, units);
    }
}

const sql::Expression& checked_expression(const sql::Expr& expression, const Evaluation& context,
                                          std::size_t depth) {
    consume_work(context);
    if (depth >= kMaxExpressionDepth) {
        fail("expression nesting exceeds 128", ErrorCode::limit);
    }
    return *expression;
}

const Value* borrow_leaf(const sql::Expression& node, const Evaluation& context, Value& scratch) {
    using Kind = sql::Expression::Kind;
    if (node.kind == Kind::literal) {
        return &node.literal;
    }
    if (node.kind == Kind::parameter) {
        return &context.parameters[node.parameter_index];
    }
    if (node.kind == Kind::column) {
        if (!context.rows || context.row == kNoRow || !context.table) {
            fail("column expression has no row context");
        }
        return &context.rows->value(context.row, find_column(*context.table, node.name, context.bindings),
                                    scratch);
    }
    return nullptr;
}

Value evaluate_node(const sql::Expression& node, const Evaluation& context, std::size_t depth);

const Value& evaluate_operand(const sql::Expr& expression, const Evaluation& context, std::size_t depth,
                              Value& temporary) {
    const auto& node = checked_expression(expression, context, depth);
    if (const auto* leaf = borrow_leaf(node, context, temporary)) {
        return *leaf;
    }
    temporary = evaluate_node(node, context, depth);
    return temporary;
}

Value evaluate(const sql::Expr& expression, const Evaluation& context) {
    const auto& node = checked_expression(expression, context, 0);
    Value scratch;
    if (const auto* leaf = borrow_leaf(node, context, scratch)) {
        return *leaf;
    }
    return evaluate_node(node, context, 0);
}

template <typename Matches>
    requires std::is_nothrow_invocable_r_v<bool, const Matches&, const Value&>
std::size_t count_matching_rows(const InputRows& input, std::size_t column, WorkRange rows,
                                const Matches& matches) noexcept {
    const auto base_rows = input.base_size();
    const auto base_end = std::min(rows.end, base_rows);
    std::size_t count = 0;
    if (rows.begin < base_end) {
        const auto cells = std::span(input.base->columns[column]).subspan(rows.begin, base_end - rows.begin);
        for (const auto& cell : cells) {
            count += matches(cell);
        }
    }
    const auto begin = std::max(rows.begin, base_rows) - base_rows;
    const auto end = std::max(rows.end, base_rows) - base_rows;
    if (input.delta) {
        Value scratch;
        for (auto row = begin; row < end; ++row) {
            count += matches(input.delta->read_cell(row, column, scratch));
        }
    } else {
        for (const auto& row : input.materialized.subspan(begin, end - begin)) {
            count += matches(row.values[column]);
        }
    }
    return count;
}

constexpr std::size_t kSelectTasksPerWorker = 4;
constexpr std::size_t kMaxSelectTasks = 64;

bool admits_parallel_scan(const DatabaseState* workers, std::size_t size) noexcept {
    return workers && workers->max_workers > 1 && size > 1 &&
           size >= workers->parallel_thresholds.select_scan_min_rows;
}

template <typename Fill>
    requires std::invocable<const Fill&, std::size_t, WorkRange>
[[nodiscard]] std::size_t try_select_batch(DatabaseState& workers, std::size_t size, const Fill& fill) {
    try {
        if (const auto executor = acquire_executor(workers); executor) {
            const WorkRanges ranges{
                size, std::min({size, kMaxSelectTasks, kSelectTasksPerWorker * (*executor)->worker_count()})};
            const auto completed = (*executor)->parallel_for(
                ranges.count, [&](std::size_t index) { fill(index, ranges.range(index)); });
            if (completed) {
                return ranges.count;
            }
        }
    } catch (const std::bad_alloc&) {
        // A scheduling diagnostic may allocate. Private batch outputs are discardable.
    }
    return 0;
}

template <typename Count>
    requires std::is_nothrow_invocable_r_v<std::size_t, const Count&, WorkRange>
std::size_t reduce_select_count(DatabaseState* workers, std::size_t size, const Count& count) {
    if (admits_parallel_scan(workers, size)) {
        std::array<std::size_t, kMaxSelectTasks> partials;
        const auto tasks = try_select_batch(*workers, size, [&](std::size_t index, WorkRange range) noexcept {
            partials[index] = count(range);
        });
        if (tasks != 0) {
            // Successful completion guarantees one initialized subtotal per admitted task.
            const auto results = std::span(partials).first(tasks);
            return std::accumulate(results.begin(), results.end(), std::size_t{0});
        }
    }
    return count({0, size});
}

template <typename Matches>
    requires std::is_nothrow_invocable_r_v<bool, const Matches&, const Value&>
std::size_t count_column(const InputRows& input, std::size_t column, WorkRange rows, DatabaseState* workers,
                         const Matches& matches) {
    return reduce_select_count(workers, rows.end - rows.begin, [&](WorkRange range) noexcept {
        return count_matching_rows(input, column, {rows.begin + range.begin, rows.begin + range.end},
                                   matches);
    });
}

std::int64_t count_direct_column(const sql::Expression& operand, const Evaluation& context) {
    constexpr std::size_t kWorkPerRow = 2;
    static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / kWorkPerRow);
    static_assert(std::in_range<std::int64_t>(kMaxRows));
    if (context.work_budget) {
        consume_work(*context.work_budget, context.group->count * kWorkPerRow);
    }
    const auto column = find_column(*context.table, operand.name, context.bindings);
    if (!context.table->columns[column].nullable) {
        return static_cast<std::int64_t>(context.group->count);
    }
    const auto present = [](const Value& value) noexcept {
        return !std::holds_alternative<std::monostate>(value);
    };
    const auto& input = *context.rows;
    const auto& group = *context.group;
    if (group.members.empty()) {
        return static_cast<std::int64_t>(
            count_column(input, column, {0, group.count}, group.scan_workers, present));
    }
    return static_cast<std::int64_t>(
        reduce_select_count(group.scan_workers, group.count, [&](WorkRange range) noexcept {
            std::size_t count = 0;
            Value scratch;
            for (const auto member : group.members.subspan(range.begin, range.end - range.begin)) {
                count += present(input.value(member, column, scratch));
            }
            return count;
        }));
}

constexpr std::size_t kSumWorkPerRow = 2;

template <std::size_t Stride>
    requires(Stride == 1 || Stride == 2)
std::int64_t sum_bigint_blocks(const DeltaRows& delta, std::size_t row_count, std::size_t column,
                               std::size_t* work_budget) {
    static_assert(DeltaRows::kRowsPerBlock <= std::numeric_limits<std::size_t>::max() / kSumWorkPerRow);
    constexpr auto lowest = std::numeric_limits<std::int64_t>::min();
    constexpr auto highest = std::numeric_limits<std::int64_t>::max();
    assert(column < Stride);
    std::int64_t total = 0;
    for (std::size_t row = 0; row < row_count;) {
        const auto cells = delta.bigint_block_at(row);
        const auto count = std::min(row_count - row, cells.size() / Stride);
        assert(count != 0 && count <= DeltaRows::kRowsPerBlock);
        const auto work = count * kSumWorkPerRow;
        if (!work_budget || work <= *work_budget) {
            std::uint64_t modular_sum = 0;
            std::uint64_t magnitudes = 0;
            for (std::size_t index = 0; index < count; ++index) {
                const auto value = cells[index * Stride + column];
                const auto bits = std::bit_cast<std::uint64_t>(value);
                modular_sum += bits;
                magnitudes |= value < 0 ? std::uint64_t{0} - bits : bits;
            }
            // Every ordered prefix lies within this absolute bound, including the full block sum.
            if (magnitudes <= static_cast<std::uint64_t>(highest) / count) {
                const auto bound = static_cast<std::int64_t>(magnitudes * count);
                if (total >= lowest + bound && total <= highest - bound) {
                    if (work_budget) {
                        *work_budget -= work;
                    }
                    total += std::bit_cast<std::int64_t>(modular_sum);
                    row += count;
                    continue;
                }
            }
        }
        // Charge rows individually so either the budget or an earlier overflowing prefix can fail.
        for (std::size_t index = 0; index < count; ++index) {
            if (work_budget) {
                consume_work(*work_budget, kSumWorkPerRow);
            }
            total = checked_add(total, cells[index * Stride + column]);
        }
        row += count;
    }
    return total;
}

Value evaluate_node(const sql::Expression& node, const Evaluation& context, std::size_t depth) {
    using Kind = sql::Expression::Kind;
    if (node.kind == Kind::call) {
        if (!context.group) {
            fail("aggregate has no group context");
        }
        const auto& operand = *node.children[0];
        if (operand.kind == Kind::star) {
            static_assert(std::in_range<std::int64_t>(kMaxRows));
            if (context.work_budget) {
                consume_work(*context.work_budget, context.group->count);
            }
            return static_cast<std::int64_t>(context.group->count);
        }
        if (node.name == "count" && operand.kind == Kind::column && context.group->count != 0 &&
            context.group->count <= kMaxRows && depth < kMaxExpressionDepth - 1 &&
            (context.group->members.empty() ||
             admits_parallel_scan(context.group->scan_workers, context.group->count))) {
            return count_direct_column(operand, context);
        }
        if (node.name == "sum" && operand.kind == Kind::column && depth < kMaxExpressionDepth - 1 &&
            context.group->count != 0 && context.rows && context.rows->base_size() == 0 &&
            context.rows->delta && context.rows->delta->stores_bigints()) {
            const auto column = find_column(*context.table, operand.name, context.bindings);
            const auto& delta = *context.rows->delta;
            const auto& group = *context.group;
            if (group.members.empty()) {
                const auto width = context.table->columns.size();
                if (width == 1) {
                    return sum_bigint_blocks<1>(delta, group.count, column, context.work_budget);
                }
                if (width == 2) {
                    return sum_bigint_blocks<2>(delta, group.count, column, context.work_budget);
                }
            }
            std::int64_t total = 0;
            for (std::size_t position = 0; position < group.count; ++position) {
                // The aggregate visit and its bound column expression each charge one unit.
                if (context.work_budget) {
                    consume_work(*context.work_budget, kSumWorkPerRow);
                }
                total = checked_add(total, delta.bigints_at(group.row(position))[column]);
            }
            return total;
        }
        std::int64_t count = 0;
        Value total;
        for (std::size_t position = 0; position < context.group->count; ++position) {
            consume_work(context);
            const auto row = context.group->row(position);
            const Evaluation member{context.table,       context.rows, context.parameters, nullptr,
                                    context.work_budget, row,          context.bindings};
            Value temporary;
            const auto& value = evaluate_operand(node.children[0], member, depth + 1, temporary);
            if (std::holds_alternative<std::monostate>(value)) {
                continue;
            }
            ++count;
            if (node.name == "sum") {
                if (std::holds_alternative<std::monostate>(total)) {
                    total = value;
                } else if (std::holds_alternative<std::int64_t>(total) &&
                           std::holds_alternative<std::int64_t>(value)) {
                    total = checked_add(std::get<std::int64_t>(total), std::get<std::int64_t>(value));
                } else if (const auto* decimal = std::get_if<Decimal>(&total)) {
                    total = add_or_subtract_decimal(*decimal, std::get<Decimal>(value));
                } else if (interval(value_type(total))) {
                    const auto type = sql_type(value_type(total));
                    total = checked_result(temporal_arithmetic(type, total, type, value, '+'));
                } else {
                    total = as_double(total) + as_double(value);
                    validate_value(total);
                }
            }
        }
        return node.name == "count" ? Value{count} : total;
    }
    Value left_temporary;
    const auto& left = evaluate_operand(node.children[0], context, depth + 1, left_temporary);
    const bool left_null = std::holds_alternative<std::monostate>(left);
    if (node.kind == Kind::cast_decimal) {
        return left_null ? Value{}
                         : checked_result(cast_decimal(left, node.decimal_precision, node.decimal_scale));
    }
    if (node.kind == Kind::round_decimal) {
        std::int64_t scale = 0;
        if (node.children.size() == 2) {
            Value scale_temporary;
            const auto& scale_value = evaluate_operand(node.children[1], context, depth + 1, scale_temporary);
            if (std::holds_alternative<std::monostate>(scale_value)) {
                return std::monostate{};
            }
            scale = std::get<std::int64_t>(scale_value);
        }
        return left_null ? Value{} : checked_result(round_decimal(std::get<Decimal>(left), scale));
    }
    if (node.kind == Kind::at_time_zone) {
        if (left_null) {
            return std::monostate{};
        }
        assert(context.bindings);
        const auto& zone = context.bindings->zone(node.name);
        if (const auto* civil = std::get_if<Timestamp>(&left)) {
            consume_work(context, zone.offset_candidate_count());
            return checked_result(zone.to_instant(*civil));
        }
        consume_work(context);
        return checked_result(zone.to_civil(std::get<TimestampWithZone>(left)));
    }
    if (node.kind == Kind::unary) {
        if (left_null || node.name == "+") {
            return left;
        }
        if (node.name == "not") {
            return !std::get<bool>(left);
        }
        if (const auto* integer = std::get_if<std::int64_t>(&left)) {
            if (*integer == std::numeric_limits<std::int64_t>::min()) {
                fail("BIGINT negation overflow");
            }
            return -*integer;
        }
        if (const auto* decimal = std::get_if<Decimal>(&left)) {
            return add_or_subtract_decimal(Decimal{}, *decimal, true);
        }
        if (interval(value_type(left))) {
            return checked_result(negate_interval(sql_type(value_type(left)), left));
        }
        return -std::get<double>(left);
    }
    if (node.name == "is" || node.name == "is not") {
        return node.name == "is" ? left_null : !left_null;
    }
    Value right_temporary;
    const auto& right = evaluate_operand(node.children[1], context, depth + 1, right_temporary);
    const bool right_null = std::holds_alternative<std::monostate>(right);
    if (node.name == "and" || node.name == "or") {
        const bool conjunction = node.name == "and";
        if ((!left_null && std::get<bool>(left) != conjunction) ||
            (!right_null && std::get<bool>(right) != conjunction)) {
            return !conjunction;
        }
        if (left_null || right_null) {
            return std::monostate{};
        }
        return conjunction;
    }
    if (left_null || right_null) {
        return std::monostate{};
    }
    if (node.name == "+" || node.name == "-" || node.name == "*" || node.name == "/") {
        if (const auto* decimal = std::get_if<Decimal>(&left)) {
            const auto& other = std::get<Decimal>(right);
            if (node.name == "*") {
                return checked_result(multiply_decimal(*decimal, other));
            }
            if (node.name == "/") {
                return checked_result(divide_decimal(*decimal, other));
            }
            return add_or_subtract_decimal(*decimal, other, node.name == "-");
        }
        if (std::holds_alternative<std::int64_t>(left) && std::holds_alternative<std::int64_t>(right)) {
            const auto first = std::get<std::int64_t>(left);
            const auto second = std::get<std::int64_t>(right);
            if (node.name == "+") {
                return checked_add(first, second);
            }
            if (node.name == "-") {
                if ((second < 0 && first > std::numeric_limits<std::int64_t>::max() + second) ||
                    (second > 0 && first < std::numeric_limits<std::int64_t>::min() + second)) {
                    fail("BIGINT subtraction overflow");
                }
                return first - second;
            }
            if (node.name == "*") {
                return checked_multiply(first, second);
            }
            if (second == 0 || (first == std::numeric_limits<std::int64_t>::min() && second == -1)) {
                fail("invalid BIGINT division");
            }
            return first / second;
        }
        if (temporal(value_type(left)) || temporal(value_type(right))) {
            return checked_result(temporal_arithmetic(sql_type(value_type(left)), left,
                                                      sql_type(value_type(right)), right, node.name.front()));
        }
        const auto first = as_double(left);
        const auto second = as_double(right);
        if (node.name == "/" && second == 0) {
            fail("division by zero");
        }
        Value result = node.name == "+"   ? first + second
                       : node.name == "-" ? first - second
                       : node.name == "*" ? first * second
                                          : first / second;
        validate_value(result);
        return result;
    }
    const int ordering = compare_expression_operands(left, right, context.work_budget);
    if (node.name == "=") {
        return ordering == 0;
    }
    if (node.name == "!=" || node.name == "<>") {
        return ordering != 0;
    }
    if (node.name == "<") {
        return ordering < 0;
    }
    if (node.name == "<=") {
        return ordering <= 0;
    }
    if (node.name == ">") {
        return ordering > 0;
    }
    return ordering >= 0;
}

void bind_predicate(const sql::Expr& predicate, const Table& table, std::span<const Value> parameters,
                    std::size_t& parameter_count, ExpressionBindings& bindings) {
    if (predicate &&
        !nullable_boolean(bind_expression(predicate, &table, parameters, parameter_count, bindings, false))) {
        fail("WHERE requires a BOOLEAN expression");
    }
}

bool selected(const sql::Expr& predicate, const Evaluation& context) {
    if (!predicate) {
        return true;
    }
    const auto value = evaluate(predicate, context);
    return std::holds_alternative<bool>(value) && std::get<bool>(value);
}

constexpr unsigned kLessOrder = 1;
constexpr unsigned kEqualOrder = 2;
constexpr unsigned kGreaterOrder = 4;
constexpr std::size_t kComparisonPredicateWork = 3;
static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / kComparisonPredicateWork);

enum class BigintMatch : unsigned {
    equal = kEqualOrder,
    unequal = kLessOrder | kGreaterOrder,
    less = kLessOrder,
    at_most = kLessOrder | kEqualOrder,
    greater = kGreaterOrder,
    at_least = kGreaterOrder | kEqualOrder,
    is_null = 8,
    present,
    never,
};

struct BoundBigintWhere {
    std::size_t column;
    BigintMatch match;
    std::int64_t key = 0;

    [[nodiscard]] std::size_t work() const noexcept {
        return match == BigintMatch::is_null || match == BigintMatch::present ? 2 : kComparisonPredicateWork;
    }
};

void consume_bigint_predicate_work(std::size_t& budget, std::size_t rows, const BoundBigintWhere& where) {
    const auto work = core::checked_multiply(rows, where.work());
    if (!work) {
        throw ExecutionFailure{work.error()};
    }
    consume_work(budget, *work);
}

std::optional<BigintMatch> bind_bigint_comparison(std::string_view operation, bool reversed) noexcept {
    if (operation == "=") {
        return BigintMatch::equal;
    }
    if (operation == "<>" || operation == "!=") {
        return BigintMatch::unequal;
    }
    if (operation == "<") {
        return reversed ? BigintMatch::greater : BigintMatch::less;
    }
    if (operation == "<=") {
        return reversed ? BigintMatch::at_least : BigintMatch::at_most;
    }
    if (operation == ">") {
        return reversed ? BigintMatch::less : BigintMatch::greater;
    }
    if (operation == ">=") {
        return reversed ? BigintMatch::at_most : BigintMatch::at_least;
    }
    return std::nullopt;
}

// Ordinary predicate binding has already verified every operand and parameter.
[[nodiscard]] std::optional<BoundBigintWhere> bind_bigint_where(const Table& table,
                                                                const sql::Expr& predicate,
                                                                std::span<const Value> parameters,
                                                                const ExpressionBindings* bindings) {
    using Kind = sql::Expression::Kind;
    if (!predicate || predicate->kind != Kind::binary) {
        return std::nullopt;
    }
    const auto& left = *predicate->children[0];
    const auto& right = *predicate->children[1];
    const bool reversed = left.kind != Kind::column;
    const auto& column = reversed ? right : left;
    const auto& constant = reversed ? left : right;
    if (column.kind != Kind::column || (constant.kind != Kind::literal && constant.kind != Kind::parameter)) {
        return std::nullopt;
    }
    const auto index = find_column(table, column.name, bindings);
    if (table.columns[index].type != SqlType::bigint) {
        return std::nullopt;
    }
    const auto& value =
        constant.kind == Kind::literal ? constant.literal : parameters[constant.parameter_index];
    const bool is_null = std::holds_alternative<std::monostate>(value);
    if (!reversed && constant.kind == Kind::literal && is_null) {
        if (predicate->name == "is") {
            return BoundBigintWhere{index, BigintMatch::is_null};
        }
        if (predicate->name == "is not") {
            return BoundBigintWhere{index, BigintMatch::present};
        }
    }
    if (const auto operation = bind_bigint_comparison(predicate->name, reversed)) {
        if (is_null) {
            return BoundBigintWhere{index, BigintMatch::never};
        }
        if (const auto* integer = std::get_if<std::int64_t>(&value)) {
            return BoundBigintWhere{index, *operation, *integer};
        }
    }
    return std::nullopt;
}

bool excludes_base(const BigintColumnBounds& bounds, const BoundBigintWhere& where) noexcept {
    switch (where.match) {
    case BigintMatch::is_null:
        return !bounds.has_null;
    case BigintMatch::present:
        return !bounds.has_value;
    case BigintMatch::never:
        return true;
    case BigintMatch::equal:
        return !bounds.has_value || where.key < bounds.minimum || where.key > bounds.maximum;
    case BigintMatch::unequal:
        return !bounds.has_value || (where.key == bounds.minimum && where.key == bounds.maximum);
    case BigintMatch::less:
        return !bounds.has_value || where.key <= bounds.minimum;
    case BigintMatch::at_most:
        return !bounds.has_value || where.key < bounds.minimum;
    case BigintMatch::greater:
        return !bounds.has_value || where.key >= bounds.maximum;
    case BigintMatch::at_least:
        return !bounds.has_value || where.key > bounds.maximum;
    }
    std::unreachable();
}

template <typename Scan, typename NoMatch>
    requires std::invocable<Scan&, bool (*)(const Value&) noexcept> && std::invocable<NoMatch&>
decltype(auto) with_bigint_matcher(const BoundBigintWhere& where, Scan&& scan, NoMatch&& no_match) {
    switch (where.match) {
    case BigintMatch::equal:
    case BigintMatch::unequal:
    case BigintMatch::less:
    case BigintMatch::at_most:
    case BigintMatch::greater:
    case BigintMatch::at_least: {
        const unsigned accepted = std::to_underlying(where.match);
        return scan([&](const Value& cell) noexcept {
            const auto* integer = std::get_if<std::int64_t>(&cell);
            if (!integer) {
                return false;
            }
            const auto order = *integer < where.key    ? kLessOrder
                               : *integer == where.key ? kEqualOrder
                                                       : kGreaterOrder;
            return (accepted & order) != 0;
        });
    }
    case BigintMatch::is_null:
        return scan([](const Value& cell) noexcept { return std::holds_alternative<std::monostate>(cell); });
    case BigintMatch::present:
        return scan([](const Value& cell) noexcept { return !std::holds_alternative<std::monostate>(cell); });
    case BigintMatch::never:
        return no_match();
    }
    std::unreachable();
}

template <std::size_t Stride, typename Compare>
    requires((Stride == 1 || Stride == 2) && std::predicate<Compare, std::int64_t, std::int64_t>)
std::size_t count_native_bigint_blocks(const DeltaRows& delta, WorkRange rows,
                                       const BoundBigintWhere& where) noexcept {
    assert(where.column < Stride);
    constexpr Compare compare;
    std::size_t count = 0;
    for (auto row = rows.begin; row < rows.end;) {
        const auto cells = delta.bigint_block_at(row);
        const auto length = std::min(rows.end - row, cells.size() / Stride);
        assert(length != 0);
        for (std::size_t index = 0; index < length; ++index) {
            count += compare(cells[index * Stride + where.column], where.key);
        }
        row += length;
    }
    return count;
}

using NativeBigintCount = std::size_t (*)(const DeltaRows&, WorkRange, const BoundBigintWhere&) noexcept;

NativeBigintCount select_native_bigint_count(std::size_t width, BigintMatch match) noexcept {
    const auto select = [width]<typename Compare>(Compare) -> NativeBigintCount {
        return width == 1 ? count_native_bigint_blocks<1, Compare> : count_native_bigint_blocks<2, Compare>;
    };
    switch (match) {
    case BigintMatch::equal:
        return select(std::equal_to<>{});
    case BigintMatch::unequal:
        return select(std::not_equal_to<>{});
    case BigintMatch::less:
        return select(std::less<>{});
    case BigintMatch::at_most:
        return select(std::less_equal<>{});
    case BigintMatch::greater:
        return select(std::greater<>{});
    case BigintMatch::at_least:
        return select(std::greater_equal<>{});
    case BigintMatch::present:
    case BigintMatch::is_null:
    case BigintMatch::never:
        return nullptr;
    }
    std::unreachable();
}

std::size_t count_filtered_bigints(const InputRows& input, std::size_t width, const BoundBigintWhere& where,
                                   WorkRange rows, DatabaseState* workers) {
    if (rows.end - rows.begin >= DeltaRows::kRowsPerBlock && width <= 2 && !input.base && input.delta &&
        input.delta->stores_bigints()) {
        const auto size = rows.end - rows.begin;
        if (const auto count = select_native_bigint_count(width, where.match)) {
            return reduce_select_count(workers, size, [&](WorkRange range) noexcept {
                return count(*input.delta, {rows.begin + range.begin, rows.begin + range.end}, where);
            });
        }
        return where.match == BigintMatch::present ? size : 0;
    }
    return with_bigint_matcher(
        where, [&](const auto& matches) { return count_column(input, where.column, rows, workers, matches); },
        []() noexcept { return std::size_t{0}; });
}

template <typename Matches>
    requires std::is_nothrow_invocable_r_v<bool, const Matches&, const Value&>
[[nodiscard]] std::vector<std::uint8_t> mark_bigint_matches(const InputRows& input, std::size_t column,
                                                            WorkRange rows, DatabaseState* workers,
                                                            const Matches& matches) {
    const auto size = rows.end - rows.begin;
    if (!admits_parallel_scan(workers, size) || size > kMaxRows) {
        return {};
    }
    try {
        // Distinct bytes allow concurrent writes without sharing a packed bit word.
        std::vector<std::uint8_t> marks(size);
        if (try_select_batch(*workers, size, [&](std::size_t, WorkRange range) noexcept {
                Value scratch;
                for (auto index = range.begin; index < range.end; ++index) {
                    marks[index] = matches(input.value(rows.begin + index, column, scratch));
                }
            }) != 0) {
            return marks;
        }
    } catch (const std::bad_alloc&) {
        // The ordinary traversal does not require the mask.
    }
    return {};
}

void validate_rows(const Table& table, const InputRows& rows) {
    const auto base_rows = rows.base_size();
    const auto row_count = core::checked_add(base_rows, rows.delta_size());
    const auto width = table.columns.size();
    if (!row_count || *row_count > kMaxRows || (width != 0 && *row_count > kMaxCells / width)) {
        fail("table exceeds row or cell limit", ErrorCode::limit);
    }
    std::optional<std::size_t> primary_key;
    for (std::size_t index = 0; index < width; ++index) {
        if (table.columns[index].primary_key) {
            primary_key = index;
        }
    }
    std::unordered_set<Value> keys;
    Value scratch;
    for (std::size_t row = 0; row < *row_count; ++row) {
        const auto row_width =
            row < base_rows ? rows.base->columns.size() : rows.delta_row_width(row - base_rows);
        if (row_width != width) {
            fail("record width mismatch", ErrorCode::corruption);
        }
        for (std::size_t index = 0; index < width; ++index) {
            validate_column_value(rows.value(row, index, scratch), table.columns[index]);
        }
        if (primary_key && !keys.insert(rows.value(row, *primary_key, scratch)).second) {
            fail("duplicate PRIMARY KEY", ErrorCode::constraint);
        }
    }
}

bool contains_aggregate(const sql::Expr& expression) {
    if (expression->kind == sql::Expression::Kind::call) {
        return true;
    }
    return std::ranges::any_of(expression->children, contains_aggregate);
}

void grouped_columns(const sql::Expr& expression, const std::set<std::string>& group_by) {
    if (expression->kind == sql::Expression::Kind::call) {
        return;
    }
    if (expression->kind == sql::Expression::Kind::column && !group_by.contains(expression->name)) {
        fail("non-aggregate projection must reference only GROUP BY columns");
    }
    for (const auto& child : expression->children) {
        grouped_columns(child, group_by);
    }
}

std::string projection_name(const sql::Expr& expression) {
    if (expression->kind == sql::Expression::Kind::column) {
        return expression->name;
    }
    if (expression->kind == sql::Expression::Kind::call) {
        return expression->name + "(" +
               (expression->children[0]->kind == sql::Expression::Kind::star
                    ? "*"
                    : projection_name(expression->children[0])) +
               ")";
    }
    return "expression";
}

std::uint64_t bind_row_count(const sql::Expr& expression, std::span<const Value> parameters,
                             std::size_t& parameter_count, ExpressionBindings& bindings) {
    if (bind_expression(expression, nullptr, parameters, parameter_count, bindings, false) != Type::integer) {
        fail("row count must be a nonnegative BIGINT");
    }
    const auto value = evaluate(
        expression,
        Evaluation{.table = nullptr, .rows = nullptr, .parameters = parameters, .bindings = &bindings});
    const auto* integer = std::get_if<std::int64_t>(&value);
    if (!integer || *integer < 0) {
        fail("row count must be a nonnegative BIGINT");
    }
    return static_cast<std::uint64_t>(*integer);
}

struct BoundSortKey {
    std::size_t index;
    bool descending;
    bool nulls_first;
};

std::vector<BoundSortKey> bind_sort_keys(std::span<const sql::SortKey> keys,
                                         std::span<const std::string_view> projected_names) {
    if (keys.size() > kMaxColumns) {
        fail("ORDER BY key count exceeds limit", ErrorCode::limit);
    }
    constexpr std::size_t kMinIndexedNames = 256;
    constexpr std::size_t kMinIndexedKeys = 32;
    const auto bind = [&]<std::invocable<std::string_view> Lookup>(Lookup lookup) {
        std::vector<BoundSortKey> bound;
        bound.reserve(keys.size());
        for (const auto& key : keys) {
            const auto [index, ambiguous] = lookup(key.name);
            if (index == projected_names.size()) {
                fail("ORDER BY key is not a projected column name or alias: " + key.name);
            }
            if (ambiguous) {
                fail("ambiguous ORDER BY key: " + key.name);
            }
            bound.push_back({index, key.descending, key.nulls_first});
        }
        return bound;
    };
    if (projected_names.size() < kMinIndexedNames || keys.size() < kMinIndexedKeys) {
        return bind([&](std::string_view name) -> std::pair<std::size_t, bool> {
            const auto first = std::ranges::find(projected_names, name);
            if (first == projected_names.end()) {
                return {projected_names.size(), false};
            }
            return {static_cast<std::size_t>(first - projected_names.begin()),
                    std::find(first + 1, projected_names.end(), name) != projected_names.end()};
        });
    }
    const auto name_at = [projected_names](std::size_t ordinal) { return projected_names[ordinal]; };
    std::vector<std::size_t> sorted_names(projected_names.size());
    std::iota(sorted_names.begin(), sorted_names.end(), std::size_t{0});
    std::ranges::sort(sorted_names, {}, name_at);
    return bind([&](std::string_view name) -> std::pair<std::size_t, bool> {
        const auto first = std::ranges::lower_bound(sorted_names, name, {}, name_at);
        if (first == sorted_names.end() || name_at(*first) != name) {
            return {projected_names.size(), false};
        }
        return {*first, first + 1 != sorted_names.end() && name_at(*(first + 1)) == name};
    });
}

void charge_key_comparison(std::size_t& work_budget, const std::string* left, const std::string* right) {
    const auto text_units = left && right ? text_comparison_units(*left, *right) : 0;
    consume_work(work_budget, 1 + text_units);
}

bool ordered_before(const Row& left_row, const Row& right_row, std::span<const BoundSortKey> keys,
                    std::size_t& work_budget) {
    for (const auto& key : keys) {
        const auto& left = left_row.values[key.index];
        const auto& right = right_row.values[key.index];
        const auto* left_text = std::get_if<std::string>(&left);
        const auto* right_text = std::get_if<std::string>(&right);
        charge_key_comparison(work_budget, left_text, right_text);
        const bool left_null = std::holds_alternative<std::monostate>(left);
        const bool right_null = std::holds_alternative<std::monostate>(right);
        if (left_null != right_null) {
            return left_null == key.nulls_first;
        }
        if (left_null) {
            continue;
        }
        const auto order = left_text && right_text ? left_text->compare(*right_text) : compare(left, right);
        if (order != 0) {
            return key.descending ? order > 0 : order < 0;
        }
    }
    return false;
}

void order_and_slice(std::vector<Row>& rows, std::span<const BoundSortKey> keys, std::uint64_t offset,
                     const std::optional<std::uint64_t>& fetch, std::size_t& work_budget) {
    if (offset >= rows.size()) {
        rows.clear();
        return;
    }
    std::ranges::sort(rows, [&](const Row& left, const Row& right) {
        return ordered_before(left, right, keys, work_budget);
    });
    const auto skip = static_cast<std::size_t>(offset);
    if (fetch && *fetch < rows.size() - skip) {
        rows.resize(skip + static_cast<std::size_t>(*fetch));
    }
    rows.erase(rows.begin(), rows.begin() + static_cast<std::ptrdiff_t>(skip));
}

void copy_base_row(Row& row, const ColumnSegment& base, std::size_t index) {
    row.values.reserve(base.columns.size());
    for (const auto& column : base.columns) {
        row.values.push_back(column[index]);
    }
}

[[nodiscard]] Result<std::optional<std::vector<Row>>> materialize_select(const Table& table,
                                                                         DatabaseState& workers) {
    constexpr std::size_t kTasksPerWorker = 4;
    const auto& base = *table.base;
    const auto& thresholds = workers.parallel_thresholds;
    if (workers.max_workers <= 1 || base.row_count < thresholds.select_materialization_min_rows) {
        return std::nullopt;
    }
    const auto cells = core::checked_multiply(base.row_count, base.columns.size());
    if (!cells) {
        return std::unexpected(cells.error());
    }
    if (*cells < thresholds.select_materialization_min_cells) {
        return std::nullopt;
    }
    const auto row_count = core::checked_add(base.row_count, table.delta.size());
    if (!row_count) {
        return std::unexpected(row_count.error());
    }
    if (*row_count < 2) {
        return std::nullopt;
    }
    auto acquired = acquire_executor(workers);
    if (!acquired) {
        if (acquired.error().code == ErrorCode::busy || acquired.error().code == ErrorCode::limit) {
            return std::nullopt;
        }
        return std::unexpected(std::move(acquired.error()));
    }
    auto& executor = **acquired;
    try {
        std::vector<Row> rows(*row_count);
        const WorkRanges ranges{rows.size(),
                                std::min(rows.size(), kTasksPerWorker * executor.worker_count())};
        const auto fill_block = [&](std::size_t task) {
            const auto [begin, end] = ranges.range(task);
            for (auto index = begin; index < end; ++index) {
                if (index < base.row_count) {
                    copy_base_row(rows[index], base, index);
                } else {
                    table.delta.copy_row(index - base.row_count, rows[index].values);
                }
            }
        };
        auto copied = executor.parallel_for(ranges.count, fill_block);
        if (!copied) {
            // Busy arrives before callbacks, so the caller can borrow the original input.
            if (copied.error().code == ErrorCode::busy) {
                return std::nullopt;
            }
            return std::unexpected(std::move(copied.error()));
        }
        return std::optional{std::move(rows)};
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, "insufficient memory to materialize SELECT input"});
    }
}

struct PagedSelectSource {
    const CatalogState& catalog;
    DatabaseState& database;
};

// An outer absence declines the route; a successful inner absence is a checked index miss.
[[nodiscard]] std::optional<Result<std::optional<Row>>>
try_paged_point(const PagedSelectSource& source, const Table& table, std::int64_t key) {
    if (!source.catalog.paged_root || source.catalog.tables.size() != 1) {
        return std::nullopt;
    }
    const std::unique_lock lock(source.database.commit_mutex, std::try_to_lock);
    if (!lock || !source.database.file ||
        source.database.current.current_for_writer().get() != &source.catalog ||
        source.database.poisoned.load(std::memory_order_acquire)) {
        return std::nullopt;
    }
    // Materialize the checked row while the file is serialized. No file/cache view escapes the lock.
    return find_paged_bigint_row(*source.database.file,
                                 {*source.catalog.paged_root, 1, source.catalog.generation}, table.columns,
                                 key);
}

struct SelectProjection {
    const sql::Expr* expression = nullptr;
    std::size_t column = 0;
};

constexpr auto kDateCellBytes = kCatalogValueTagBytes + sizeof(std::int32_t);
constexpr auto kDecimalCellBytes = kCatalogBigintCellBytes + 1;

std::size_t result_cell_bytes(const Value& value) noexcept {
    if (const auto* text = std::get_if<std::string>(&value)) {
        return text->size() + kCatalogValueTagBytes + sizeof(std::uint32_t);
    }
    if (std::holds_alternative<Date>(value)) {
        return kDateCellBytes;
    }
    if (std::holds_alternative<Decimal>(value)) {
        return kDecimalCellBytes;
    }
    // Keep the existing conservative result charge for NULL and BOOLEAN.
    return kCatalogBigintCellBytes;
}

[[nodiscard]] std::vector<Row> project_fixed_width(const Table& table, const InputRows& input,
                                                   std::span<const SelectProjection> projections,
                                                   WorkRange rows, std::size_t& work_budget,
                                                   DatabaseState& workers) {
    const auto size = rows.end - rows.begin;
    const auto width = projections.size();
    assert(width != 0);
    if (size < 2 || size > kMaxRows || size > kMaxCells / width) {
        return {};
    }
    static_assert(kMaxCells <= kMaxSnapshotBytes / kDecimalCellBytes);
    const auto cells = size * width;
    if (cells < workers.parallel_thresholds.select_projection_min_cells || cells > work_budget) {
        return {};
    }

    if (std::ranges::any_of(projections, [&table](const SelectProjection& projection) {
            return projection.expression || table.columns[projection.column].type == SqlType::text;
        })) {
        return {};
    }

    try {
        std::vector<Row> result(size);
        if (try_select_batch(workers, size, [&](std::size_t, WorkRange range) {
                Value scratch;
                for (auto index = range.begin; index < range.end; ++index) {
                    auto& values = result[index].values;
                    values.reserve(width);
                    for (const auto& projection : projections) {
                        values.push_back(input.value(rows.begin + index, projection.column, scratch));
                    }
                }
            }) != 0) {
            consume_work(work_budget, cells);
            return result;
        }
    } catch (const std::bad_alloc&) {
        // No partially filled row escapes an optional batch.
    }
    return {};
}

const Value* point_key_expression(const sql::Expression& constant,
                                  std::span<const Value> parameters) noexcept {
    using Kind = sql::Expression::Kind;
    if (constant.kind == Kind::literal) {
        return &constant.literal;
    }
    if (constant.kind == Kind::parameter && constant.parameter_index < parameters.size()) {
        return &parameters[constant.parameter_index];
    }
    return nullptr;
}

const Value* memory_point_key(const Table& table, const sql::Expr& predicate,
                              std::span<const Value> parameters) {
    using Kind = sql::Expression::Kind;
    const auto& witness = table.memory_primary_key;
    if (!witness || table.base || witness->column >= table.columns.size() ||
        witness->row_count != table.delta.size() || !predicate || predicate->kind != Kind::binary ||
        predicate->name != "=" || predicate->children.size() != 2 || !predicate->children[0] ||
        !predicate->children[1]) {
        return nullptr;
    }
    const auto& left = *predicate->children[0];
    const auto& right = *predicate->children[1];
    const bool reversed = left.kind != Kind::column;
    const auto& column = reversed ? right : left;
    const auto& constant = reversed ? left : right;
    const auto& primary = table.columns[witness->column];
    if (!primary.primary_key || primary.nullable || column.kind != Kind::column ||
        column.name != primary.name) {
        return nullptr;
    }
    const auto* key = point_key_expression(constant, parameters);
    if (!key || key->valueless_by_exception() ||
        (!std::holds_alternative<std::monostate>(*key) && value_type(*key) != column_type(primary.type))) {
        return nullptr;
    }
    if (const auto* text = std::get_if<std::string>(key);
        text && text->size() >= kTextBytesPerWorkUnit &&
        (primary.max_length == 0 || primary.max_length >= kTextBytesPerWorkUnit)) {
        return nullptr;
    }
    return key;
}

MemoryPrimaryKeyProbe probe_nullable_memory_primary_key(const Table& table, const Value& key) noexcept {
    return std::holds_alternative<std::monostate>(key) ? MemoryPrimaryKeyProbe{true, {}}
                                                       : probe_memory_primary_key(table, key);
}

std::optional<std::size_t> ordered_bigint_primary_column(const Table& table, bool published_file) noexcept {
    if (table.base || table.delta.stores_bigints() || table.delta.size() > kMaxRows) {
        return std::nullopt;
    }
    if (has_ordered_memory_primary_key(table)) {
        return table.memory_primary_key->column;
    }
    if (published_file && table.fixed_point_layout) {
        const auto column = table.fixed_point_layout->primary;
        if (column < table.columns.size() && table.columns[column].primary_key &&
            table.columns[column].type == SqlType::bigint && !table.columns[column].nullable) {
            return column;
        }
    }
    return std::nullopt;
}

std::size_t ordered_bigint_bound(const Table& table, std::size_t column, std::int64_t key,
                                 bool upper_bound = false) noexcept {
    const auto rows = table.delta.view();
    if (rows.empty()) {
        return 0;
    }
    const auto key_at = [column](std::span<const Value> row) { return std::get<std::int64_t>(row[column]); };
    const auto first = key_at(rows.front());
    const auto last = key_at(rows.back());
    if (key < first) {
        return 0;
    }
    if (key > last) {
        return table.delta.size();
    }
    const auto distance = [](std::int64_t left, std::int64_t right) {
        return static_cast<std::uint64_t>(right) - static_cast<std::uint64_t>(left);
    };
    if (distance(first, last) == table.delta.size() - 1) {
        return static_cast<std::size_t>(distance(first, key)) + static_cast<std::size_t>(upper_bound);
    }
    const auto end = upper_bound ? std::ranges::upper_bound(rows, key, {}, key_at)
                                 : std::ranges::lower_bound(rows, key, {}, key_at);
    return static_cast<std::size_t>(end - rows.begin());
}

const sql::Expression* direct_count_operand(const sql::Expr& projection) noexcept {
    using Kind = sql::Expression::Kind;
    if (projection->kind != Kind::call || projection->name != "count") {
        return nullptr;
    }
    // Binding has checked the operand count.
    const auto* operand = projection->children.front().get();
    return operand->kind == Kind::column || operand->kind == Kind::star ? operand : nullptr;
}

struct OrderedPrimaryWindow {
    WorkRange output;
    std::size_t discarded_cells;
    std::size_t sort_work;
};

std::optional<OrderedPrimaryWindow>
ordered_primary_window(const Table& table, bool published_file, const BoundBigintWhere& where,
                       std::span<const SelectProjection> projections, std::span<const BoundSortKey> keys,
                       std::uint64_t offset, std::uint64_t fetch, std::size_t work_budget) noexcept {
    if (keys.size() != 1 || keys.front().descending) {
        return std::nullopt;
    }
    const auto& order = projections[keys.front().index];
    if (order.expression || order.column != where.column ||
        ordered_bigint_primary_column(table, published_file) != where.column) {
        return std::nullopt;
    }
    const bool suffix = where.match == BigintMatch::greater || where.match == BigintMatch::at_least;
    if (!suffix && where.match != BigintMatch::less && where.match != BigintMatch::at_most) {
        return std::nullopt;
    }
    const auto rows = table.delta.size();
    const bool upper = where.match == BigintMatch::greater || where.match == BigintMatch::at_most;
    const auto bound = ordered_bigint_bound(table, where.column, where.key, upper);
    const WorkRange candidates = suffix ? WorkRange{bound, rows} : WorkRange{0, bound};
    const auto count = candidates.end - candidates.begin;
    if (count > kMaxCells / projections.size()) {
        return std::nullopt;
    }
    const auto sort_work =
        platform::ascending_row_sort_work(offset < count ? static_cast<std::uint32_t>(count) : 0U);
    if (!sort_work || std::ranges::any_of(projections, [&table](const SelectProjection& projection) {
            return projection.expression || table.columns[projection.column].type == SqlType::text;
        })) {
        return std::nullopt;
    }
    static_assert(kMaxRows <= std::numeric_limits<std::uint32_t>::max());
    static_assert(kMaxCells <= kMaxSnapshotBytes / kDecimalCellBytes);
    // Row and cell admission bound the original result, including discarded rows.
    const auto cells = count * projections.size();
    const auto predicate_work = rows * where.work();
    if (predicate_work > work_budget || cells > work_budget - predicate_work ||
        *sort_work > work_budget - predicate_work - cells) {
        return std::nullopt;
    }
    const auto skip = offset < count ? static_cast<std::size_t>(offset) : count;
    const auto available = count - skip;
    const auto size = fetch < available ? static_cast<std::size_t>(fetch) : available;
    const auto start = candidates.begin + skip;
    return OrderedPrimaryWindow{{start, start + size}, (count - size) * projections.size(), *sort_work};
}

QueryResult select(const sql::Select& statement, const Table& table, std::span<const Value> parameters,
                   std::size_t& parameter_count, DatabaseState* materialization_workers = nullptr,
                   std::optional<PagedSelectSource> paged = std::nullopt,
                   DatabaseState* scan_workers = nullptr, bool published_file = false) {
    using Kind = sql::Expression::Kind;
    std::size_t projection_count = 0;
    bool oversized = false;
    bool has_explicit_projection = false;
    for (std::size_t index = 0; index < statement.projections.size(); ++index) {
        const bool star = statement.projections[index]->kind == Kind::star;
        if (star && !statement.aliases[index].empty()) {
            fail("SELECT * cannot have an alias");
        }
        has_explicit_projection = has_explicit_projection || !star;
        const auto width = star ? table.columns.size() : 1;
        if (width <= kMaxColumns - projection_count) {
            projection_count += width;
        } else {
            oversized = true;
        }
    }
    if (oversized || projection_count == 0) {
        fail("projection count exceeds limit", ErrorCode::limit);
    }

    std::size_t work_budget = kStatementWorkBudget;
    // The retained table and statement own the names through all synchronous evaluation.
    // Keep previously admitted narrow queries on their existing lookup/allocation path.
    ExpressionBindings expression_bindings;
    const auto* bindings = &expression_bindings;
    if (table.columns.size() > 256 &&
        (has_explicit_projection || statement.where || !statement.group_by.empty())) {
        for (std::size_t column = 0; column < table.columns.size(); ++column) {
            expression_bindings.columns.emplace(table.columns[column].name, column);
        }
    }

    QueryResult result;
    std::vector<SelectProjection> projections;
    projections.reserve(projection_count);
    result.columns.reserve(projection_count);
    std::vector<std::string_view> projected_names;
    const bool streaming = statement.order_by.empty();
    if (!streaming) {
        projected_names.reserve(projection_count);
    }
    for (std::size_t index = 0; index < statement.projections.size(); ++index) {
        const auto& expression = statement.projections[index];
        if (expression->kind == Kind::star) {
            for (std::size_t column = 0; column < table.columns.size(); ++column) {
                const auto& name = table.columns[column].name;
                projections.push_back({nullptr, column});
                result.columns.push_back(name);
                if (!streaming) {
                    projected_names.push_back(name);
                }
            }
        } else {
            const auto& alias = statement.aliases[index];
            projections.push_back({&expression});
            result.columns.push_back(alias.empty() ? projection_name(expression) : alias);
            if (!streaming) {
                projected_names.push_back(alias.empty() && expression->kind == Kind::column ? expression->name
                                                                                            : alias);
            }
        }
    }
    for (auto& projection : projections) {
        if (!projection.expression) {
            continue;
        }
        const auto& expression = *projection.expression;
        if (expression->kind == Kind::column) {
            projection.column = find_column(table, expression->name, bindings);
            static_cast<void>(column_type(table.columns[projection.column].type));
            projection.expression = nullptr;
        } else {
            static_cast<void>(
                bind_expression(expression, &table, parameters, parameter_count, expression_bindings, true));
        }
    }
    bind_predicate(statement.where, table, parameters, parameter_count, expression_bindings);
    const bool aggregates = std::ranges::any_of(statement.projections, contains_aggregate);
    std::set<std::string> group_columns;
    std::vector<std::size_t> group_indices;
    for (const auto& column : statement.group_by) {
        group_indices.push_back(find_column(table, column, bindings));
        if (!group_columns.insert(column).second) {
            fail("duplicate GROUP BY column");
        }
    }
    if (aggregates || !group_indices.empty()) {
        for (const auto& projection : projections) {
            if (projection.expression) {
                grouped_columns(*projection.expression, group_columns);
            } else if (!group_columns.contains(table.columns[projection.column].name)) {
                fail("non-aggregate projection must reference only GROUP BY columns");
            }
        }
    }
    const auto sort_keys = bind_sort_keys(statement.order_by, projected_names);
    auto offset = statement.offset
                      ? bind_row_count(statement.offset, parameters, parameter_count, expression_bindings)
                      : 0;
    std::optional<std::uint64_t> remaining;
    if (statement.fetch) {
        remaining = bind_row_count(statement.fetch, parameters, parameter_count, expression_bindings);
    }
    if (remaining == std::uint64_t{0}) {
        return result;
    }
    const bool ordinary_rows = !aggregates && group_indices.empty();
    const auto* count_operand = statement.where && group_indices.empty() && projections.size() == 1
                                    ? direct_count_operand(statement.projections.front())
                                    : nullptr;
    const bool filtered_star = count_operand && count_operand->kind == Kind::star;
    const bool filtered_count =
        filtered_star ||
        (count_operand && !table.columns[find_column(table, count_operand->name, bindings)].nullable);
    const bool direct_counts = scan_workers && aggregates && !statement.where && group_indices.empty() &&
                               std::ranges::all_of(statement.projections, direct_count_operand);
    const bool materialize = materialization_workers && !direct_counts;
    const bool has_bounds = table.base && !table.base->bigint_bounds.empty();
    const auto bigint_where =
        (ordinary_rows && statement.where) || filtered_count || (!materialize && has_bounds)
            ? bind_bigint_where(table, statement.where, parameters, bindings)
            : std::nullopt;
    const bool materialize_input = materialize && !(scan_workers && filtered_star && bigint_where);
    std::vector<Row> materialized;
    InputRows input{table.base.get(), table.delta};
    if (table.base && materialize_input) {
        auto copied = materialize_select(table, *materialization_workers);
        if (!copied) {
            throw ExecutionFailure{std::move(copied.error())};
        }
        if (*copied) {
            materialized = std::move(**copied);
            input = InputRows{materialized};
        }
    }
    const auto row_count = core::checked_add(input.base_size(), input.delta_size());
    if (!row_count) {
        throw ExecutionFailure{row_count.error()};
    }
    if (scan_workers && scan_workers->max_workers > 1 && !materialization_workers && ordinary_rows &&
        streaming && !statement.where && offset < *row_count) {
        // The comparison bounds conversion by the admitted table extent.
        const auto start = static_cast<std::size_t>(offset);
        const auto available = *row_count - start;
        const auto size =
            remaining && *remaining < available ? static_cast<std::size_t>(*remaining) : available;
        auto projected =
            project_fixed_width(table, input, projections, {start, start + size}, work_budget, *scan_workers);
        if (!projected.empty()) {
            result.rows = std::move(projected);
            return result;
        }
    }
    std::size_t first_row = 0;
    if (!materialize_input && has_bounds && bigint_where &&
        excludes_base(table.base->bigint_bounds[bigint_where->column], *bigint_where)) {
        first_row = input.base_size();
        consume_bigint_predicate_work(work_budget, first_row, *bigint_where);
    }
    MemoryPrimaryKeyProbe key_point;
    if (statement.where && ((ordinary_rows && streaming) || filtered_count)) {
        if (table.memory_primary_key) {
            if (const auto* key = memory_point_key(table, statement.where, parameters)) {
                key_point = probe_nullable_memory_primary_key(table, *key);
            }
        } else if (published_file && bigint_where && bigint_where->match == BigintMatch::equal &&
                   ordered_bigint_primary_column(table, published_file) == bigint_where->column) {
            const auto ordinal = ordered_bigint_bound(table, bigint_where->column, bigint_where->key);
            key_point.admitted = true;
            if (ordinal < *row_count &&
                std::get<std::int64_t>(table.delta[ordinal][bigint_where->column]) == bigint_where->key) {
                key_point.row = ordinal;
            }
        }
    }
    std::size_t result_bytes = 0;
    auto append = [&](const Evaluation& evaluation) {
        if (streaming && offset != 0) {
            --offset;
            return;
        }
        if (result.rows.size() >= kMaxRows || result.rows.size() >= kMaxCells / projections.size()) {
            fail("query result exceeds row or cell limit", ErrorCode::limit);
        }
        Row row;
        row.values.reserve(projections.size());
        for (const auto& projection : projections) {
            auto value = [&]() -> Value {
                if (projection.expression) {
                    return evaluate(*projection.expression, evaluation);
                }
                consume_work(evaluation);
                Value scratch;
                return evaluation.rows->value(evaluation.row, projection.column, scratch);
            }();
            const auto bytes = result_cell_bytes(value);
            if (bytes > kMaxSnapshotBytes - result_bytes) {
                fail("query result exceeds 64 MiB limit", ErrorCode::limit);
            }
            result_bytes += bytes;
            row.values.push_back(std::move(value));
        }
        result.rows.push_back(std::move(row));
        if (streaming && remaining) {
            --*remaining;
        }
    };
    if (ordinary_rows) {
        if (bigint_where && remaining && !streaming) {
            if (const auto window = ordered_primary_window(table, published_file, *bigint_where, projections,
                                                           sort_keys, offset, *remaining, work_budget)) {
                consume_bigint_predicate_work(work_budget, *row_count, *bigint_where);
                consume_work(work_budget, window->discarded_cells);
                result.rows.reserve(window->output.end - window->output.begin);
                for (auto row = window->output.begin; row < window->output.end; ++row) {
                    append(Evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings});
                }
                consume_work(work_budget, window->sort_work);
                return result;
            }
        }
        if (offset != 0 && streaming && !statement.where) {
            // These rows would be discarded before any cell access or logical work.
            first_row = offset < *row_count ? static_cast<std::size_t>(offset) : *row_count;
            offset = 0;
        }
        if (paged && table.storage == StorageMode::row && !table.base && bigint_where &&
            bigint_where->match == BigintMatch::equal && table.columns[bigint_where->column].primary_key &&
            streaming && !statement.offset && !statement.fetch && parameter_count == parameters.size() &&
            std::ranges::none_of(projections, &SelectProjection::expression)) {
            auto point = try_paged_point(*paged, table, bigint_where->key);
            if (point) {
                if (!*point) {
                    throw ExecutionFailure{std::move(point->error())};
                }
                consume_bigint_predicate_work(work_budget, *row_count, *bigint_where);
                if (const auto& row = **point) {
                    const InputRows indexed{std::span{&*row, 1}};
                    append(Evaluation{&table, &indexed, parameters, nullptr, &work_budget, 0, bindings});
                }
                return result;
            }
        }
        if (key_point.admitted) {
            const auto prefix = key_point.row ? *key_point.row + 1 : *row_count;
            consume_work(work_budget, prefix * kComparisonPredicateWork);
            if (key_point.row) {
                append(
                    Evaluation{&table, &input, parameters, nullptr, &work_budget, *key_point.row, bindings});
                if (remaining != std::uint64_t{0}) {
                    consume_work(work_budget, (*row_count - prefix) * kComparisonPredicateWork);
                }
            }
            return result;
        }
        const auto scan = [&]<std::predicate<const Evaluation&> Matches>(const Matches& matches) {
            for (std::size_t row = first_row; row < *row_count; ++row) {
                const Evaluation evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings};
                if (matches(evaluation)) {
                    append(evaluation);
                    if (remaining == std::uint64_t{0}) {
                        break;
                    }
                }
            }
        };
        if (bigint_where) {
            const auto charge = bigint_where->work();
            const auto column = bigint_where->column;
            // A short streaming request can terminate before an optional scan batch pays off.
            auto* predicate_workers = scan_workers;
            if (scan_workers && streaming && remaining) {
                const auto minimum = scan_workers->parallel_thresholds.select_scan_min_rows;
                if (offset < minimum && *remaining < minimum - offset) {
                    predicate_workers = nullptr;
                }
            }
            with_bigint_matcher(
                *bigint_where,
                [&]<std::predicate<const Value&> Matches>(const Matches& matches) {
                    const auto marks = mark_bigint_matches(input, column, {first_row, *row_count},
                                                           predicate_workers, matches);
                    if (!marks.empty()) {
                        // Bound BIGINT predicates charge at most three steps per visited row.
                        std::size_t charged = 0;
                        for (std::size_t index = 0; index < marks.size(); ++index) {
                            if (marks[index] == 0) {
                                continue;
                            }
                            const auto next = index + 1;
                            consume_work(work_budget, (next - charged) * charge);
                            charged = next;
                            append(Evaluation{&table, &input, parameters, nullptr, &work_budget,
                                              first_row + index, bindings});
                            if (remaining == std::uint64_t{0}) {
                                return;
                            }
                        }
                        consume_work(work_budget, (marks.size() - charged) * charge);
                        return;
                    }
                    Value scratch;
                    scan([&](const Evaluation& evaluation) {
                        consume_work(work_budget, charge);
                        return matches(input.value(evaluation.row, column, scratch));
                    });
                },
                [&] { consume_bigint_predicate_work(work_budget, *row_count - first_row, *bigint_where); });
        } else {
            scan([&](const Evaluation& evaluation) { return selected(statement.where, evaluation); });
        }
    } else if (filtered_count && (key_point.admitted || bigint_where)) {
        const auto count = [&] {
            if (key_point.admitted) {
                consume_work(work_budget, *row_count * kComparisonPredicateWork);
                return std::size_t{key_point.row.has_value()};
            }
            consume_bigint_predicate_work(work_budget, *row_count - first_row, *bigint_where);
            return count_filtered_bigints(input, table.columns.size(), *bigint_where, {first_row, *row_count},
                                          scan_workers);
        }();
        // A star or bound non-nullable column needs only cardinality, with its ordinary charge.
        const GroupRows group{{}, count};
        append(Evaluation{&table, &input, parameters, &group, &work_budget, kNoRow, bindings});
    } else if (group_indices.empty() && !statement.where) {
        const GroupRows group{{}, *row_count, direct_counts ? scan_workers : nullptr};
        append(Evaluation{&table, &input, parameters, &group, &work_budget, *row_count == 0 ? kNoRow : 0,
                          bindings});
    } else {
        const auto key_less = [&](std::size_t left, std::size_t right) {
            Value first_scratch;
            Value second_scratch;
            for (const auto column : group_indices) {
                const auto& first = input.value(left, column, first_scratch);
                const auto& second = input.value(right, column, second_scratch);
                charge_key_comparison(work_budget, std::get_if<std::string>(&first),
                                      std::get_if<std::string>(&second));
                const auto order = first <=> second;
                if (order != 0) {
                    return order < 0;
                }
            }
            return false;
        };
        std::map<std::size_t, std::vector<std::size_t>, decltype(key_less)> groups(key_less);
        if (group_indices.empty()) {
            // With no key columns the comparator never resolves this sentinel to a row.
            groups.try_emplace(kNoRow);
        }
        for (std::size_t row = first_row; row < *row_count; ++row) {
            if (selected(statement.where,
                         Evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings})) {
                groups[row].push_back(row);
            }
        }
        for (const auto& [key, members] : groups) {
            const GroupRows group{members, members.size(), scan_workers};
            append(Evaluation{&table, &input, parameters, &group, &work_budget,
                              members.empty() ? kNoRow : members.front(), bindings});
            if (remaining == std::uint64_t{0}) {
                break;
            }
        }
    }
    if (!streaming) {
        order_and_slice(result.rows, sort_keys, offset, remaining, work_budget);
    }
    return result;
}

QueryResult create(CatalogState& state, const sql::CreateTable& statement) {
    if (state.tables.contains(statement.table)) {
        fail("table already exists", ErrorCode::constraint);
    }
    if (state.tables.size() >= kMaxTables || statement.columns.empty() ||
        statement.columns.size() > kMaxColumns) {
        fail("table or column limit exceeded", ErrorCode::limit);
    }
    if (statement.storage == StorageMode::automatic) {
        fail("STORAGE AUTO is deferred", ErrorCode::unsupported);
    }
    std::set<std::string_view> names;
    std::size_t primary_count = 0;
    for (const auto& column : statement.columns) {
        if (!names.insert(column.name).second) {
            fail("duplicate column name", ErrorCode::constraint);
        }
        if (column.type == SqlType::decimal &&
            !valid_decimal_type(column.decimal_precision, column.decimal_scale)) {
            fail("invalid DECIMAL precision or scale");
        }
        if (!valid_temporal_column_modifiers(column)) {
            fail("invalid temporal column precision or qualifier");
        }
        if (column.primary_key) {
            ++primary_count;
        }
    }
    if (primary_count > 1) {
        fail("composite PRIMARY KEY is not implemented", ErrorCode::unsupported);
    }
    Table table;
    table.columns = statement.columns;
    table.storage = statement.storage;
    table.delta = DeltaRows(DeltaRows::format_for_schema(statement.columns));
    state.tables.emplace(statement.table, std::move(table));
    return {};
}

template <typename Append>
    requires std::invocable<Append&, Row&&>
void evaluate_insert_rows(const sql::Insert& statement, const Table& table, std::span<const Value> parameters,
                          std::size_t& parameter_count, Append append) {
    std::size_t work_budget = kStatementWorkBudget;
    ExpressionBindings bindings;
    std::vector<std::size_t> indices;
    if (statement.columns.empty()) {
        for (std::size_t index = 0; index < table.columns.size(); ++index) {
            indices.push_back(index);
        }
    } else {
        std::set<std::size_t> used;
        for (const auto& column : statement.columns) {
            const auto index = find_column(table, column);
            if (!used.insert(index).second) {
                fail("duplicate INSERT column");
            }
            indices.push_back(index);
        }
    }
    const auto previous_rows = table.delta.size() + (table.base ? table.base->row_count : 0);
    if (previous_rows > kMaxRows || statement.rows.size() > kMaxRows - previous_rows) {
        fail("table exceeds row limit", ErrorCode::limit);
    }
    // The admitted schema has positive width, including for a sparse INSERT.
    const auto cell_row_limit = kMaxCells / table.columns.size();
    if (previous_rows > cell_row_limit || statement.rows.size() > cell_row_limit - previous_rows) {
        fail("table exceeds row or cell limit", ErrorCode::limit);
    }
    for (const auto& source : statement.rows) {
        if (source.size() != indices.size()) {
            fail("VALUES count does not match INSERT columns");
        }
        Row row;
        row.values.resize(table.columns.size());
        for (std::size_t index = 0; index < source.size(); ++index) {
            static_cast<void>(
                bind_expression(source[index], nullptr, parameters, parameter_count, bindings, false));
            row.values[indices[index]] =
                evaluate(source[index],
                         Evaluation{nullptr, nullptr, parameters, nullptr, &work_budget, kNoRow, &bindings});
        }
        for (std::size_t index = 0; index < row.values.size(); ++index) {
            row.values[index] = coerce(std::move(row.values[index]), table.columns[index]);
        }
        append(std::move(row));
    }
}

QueryResult insert(const sql::Insert& statement, Table& table, std::span<const Value> parameters,
                   std::size_t& parameter_count) {
    evaluate_insert_rows(statement, table, parameters, parameter_count,
                         [&table](Row&& row) { table.delta.push_back(std::move(row)); });
    validate_rows(table, {table.base.get(), table.delta});
    QueryResult result;
    result.affected_rows = statement.rows.size();
    return result;
}

template <typename AddTarget>
    requires std::invocable<AddTarget&, std::size_t>
void bind_update(const sql::Update& statement, const Table& table, std::span<const Value> parameters,
                 std::size_t& parameter_count, ExpressionBindings& bindings, AddTarget add_target) {
    bind_predicate(statement.where, table, parameters, parameter_count, bindings);
    std::set<std::size_t> used;
    for (const auto& assignment : statement.assignments) {
        const auto index = find_column(table, assignment.column);
        if (statement.assignments.size() > 1 && !used.insert(index).second) {
            fail("duplicate UPDATE assignment");
        }
        add_target(index);
        static_cast<void>(
            bind_expression(assignment.value, &table, parameters, parameter_count, bindings, false));
    }
}

Value evaluate_update_value(const sql::Assignment& assignment, const Column& column,
                            const Evaluation& context, std::size_t& replacement_text_budget) {
    auto value = coerce(evaluate(assignment.value, context), column);
    if (const auto* text = std::get_if<std::string>(&value)) {
        // This target cell retains these bytes until final catalog validation.
        if (text->size() > replacement_text_budget) {
            fail("catalog snapshot exceeds 64 MiB limit", ErrorCode::limit);
        }
        replacement_text_budget -= text->size();
    }
    return value;
}

// Matches the canonical catalog codec's tag and payload widths for validated cells.
std::size_t encoded_cell_bytes(const Value& value) noexcept {
    if (const auto* text = std::get_if<std::string>(&value)) {
        return kCatalogValueTagBytes + sizeof(std::uint32_t) + text->size();
    }
    if (std::holds_alternative<std::monostate>(value)) {
        return kCatalogValueTagBytes;
    }
    if (std::holds_alternative<bool>(value)) {
        return kCatalogValueTagBytes + 1;
    }
    return result_cell_bytes(value);
}

QueryResult update(const sql::Update& statement, Table& table, std::span<const Value> parameters,
                   std::size_t& parameter_count) {
    std::size_t work_budget = kStatementWorkBudget;
    ExpressionBindings bindings;
    std::vector<std::size_t> indices;
    bind_update(statement, table, parameters, parameter_count, bindings,
                [&indices](std::size_t index) { indices.push_back(index); });
    const bool has_base = static_cast<bool>(table.base);
    auto materialized = has_base ? materialize(table) : std::vector<Row>{};
    QueryResult result;
    auto replacement_text_budget = kMaxSnapshotBytes;
    {
        const auto input = has_base ? InputRows{materialized} : InputRows{nullptr, table.delta};
        std::vector<Value> prepared;
        prepared.reserve(indices.size());
        static_assert(std::is_nothrow_move_assignable_v<Value>);
        const auto row_count = input.delta_size();
        for (std::size_t ordinal = 0; ordinal < row_count; ++ordinal) {
            const Evaluation context{&table, &input, parameters, nullptr, &work_budget, ordinal, &bindings};
            if (!selected(statement.where, context)) {
                continue;
            }
            // Own every RHS value before detaching the selected block or changing any cell.
            prepared.clear();
            for (std::size_t index = 0; index < indices.size(); ++index) {
                prepared.push_back(evaluate_update_value(statement.assignments[index],
                                                         table.columns[indices[index]], context,
                                                         replacement_text_budget));
            }
            if (has_base) {
                auto& cells = materialized[ordinal].values;
                for (std::size_t index = 0; index < indices.size(); ++index) {
                    cells[indices[index]] = std::move(prepared[index]);
                }
            } else {
                table.delta.update_row(ordinal, indices, prepared);
            }
            ++result.affected_rows;
        }
        validate_rows(table, input);
    }
    if (has_base) {
        table.delta = DeltaRows(std::move(materialized), table.delta.format());
        table.base.reset();
    }
    return result;
}

QueryResult erase(const sql::Delete& statement, Table& table, std::span<const Value> parameters,
                  std::size_t& parameter_count) {
    std::size_t work_budget = kStatementWorkBudget;
    ExpressionBindings bindings;
    bind_predicate(statement.where, table, parameters, parameter_count, bindings);
    const InputRows input{table.base.get(), table.delta};
    const auto base_rows = input.base_size();
    const auto row_count = core::checked_add(base_rows, input.delta_size());
    if (!row_count) {
        throw ExecutionFailure{row_count.error()};
    }
    const auto matches = [&](std::size_t ordinal) {
        return selected(statement.where,
                        Evaluation{&table, &input, parameters, nullptr, &work_budget, ordinal, &bindings});
    };
    std::size_t first_deleted = 0;
    while (first_deleted < *row_count && !matches(first_deleted)) {
        ++first_deleted;
    }
    QueryResult result;
    if (first_deleted == *row_count) {
        if (input.base) {
            auto retained = DeltaRows(materialize(table), table.delta.format());
            table.base.reset();
            table.delta = std::move(retained);
        }
        return result;
    }

    DeltaRows remaining(table.delta.format());
    remaining.reserve(first_deleted, table.columns.size());
    const auto append_survivor = [&](std::size_t ordinal) {
        Row row;
        if (ordinal < base_rows) {
            copy_base_row(row, *input.base, ordinal);
        } else {
            table.delta.copy_row(ordinal - base_rows, row.values);
        }
        remaining.push_back(std::move(row));
    };
    for (std::size_t ordinal = 0; ordinal < first_deleted; ++ordinal) {
        append_survivor(ordinal);
    }
    result.affected_rows = 1;
    for (std::size_t ordinal = first_deleted + 1; ordinal < *row_count; ++ordinal) {
        if (matches(ordinal)) {
            ++result.affected_rows;
        } else {
            append_survivor(ordinal);
        }
    }
    table.base.reset();
    table.delta = std::move(remaining);
    return result;
}
} // namespace

std::vector<Row> materialize(const Table& table) {
    std::vector<Row> rows;
    rows.reserve(table.delta.size() + (table.base ? table.base->row_count : 0));
    if (table.base) {
        for (std::size_t index = 0; index < table.base->row_count; ++index) {
            copy_base_row(rows.emplace_back(), *table.base, index);
        }
    }
    for (std::size_t index = 0; index < table.delta.size(); ++index) {
        table.delta.copy_row(index, rows.emplace_back().values);
    }
    return rows;
}

[[nodiscard]] Result<QueryResult> run_select(const CatalogState& state, const sql::Select& statement,
                                             std::span<const Value> parameters,
                                             DatabaseState* materialization_workers,
                                             DatabaseState* paged_source, DatabaseState* scan_workers,
                                             bool published_file) {
    try {
        for (const auto& parameter : parameters) {
            validate_value(parameter);
        }
        std::size_t parameter_count = 0;
        const auto paged =
            paged_source ? std::optional{PagedSelectSource{state, *paged_source}} : std::nullopt;
        auto result = select(statement, find_table(state, statement.table), parameters, parameter_count,
                             materialization_workers, paged, scan_workers, published_file);
        if (parameter_count != parameters.size()) {
            fail("SQL parameter count mismatch");
        }
        return result;
    } catch (const ExecutionFailure& failure) {
        return std::unexpected(failure.error);
    }
}

[[nodiscard]] Result<std::optional<FixedPointMutation>>
prepare_fixed_point(const Table& table, const sql::Update& statement, std::span<const Value> parameters) {
    using Kind = sql::Expression::Kind;
    const auto& layout = table.fixed_point_layout;
    const auto& where = statement.where;
    if (!layout || statement.assignments.size() != 1 || !where || where->kind != Kind::binary ||
        where->name != "=" || where->children.size() != 2) {
        return std::nullopt;
    }
    const auto& left = where->children[0];
    const auto& right = where->children[1];
    if (!left || !right || left->kind != Kind::column || left->name != table.columns[layout->primary].name) {
        return std::nullopt;
    }
    const auto* key = std::get_if<std::int64_t>(point_key_expression(*right, parameters));
    const auto& assignment = statement.assignments.front();
    const auto column = std::ranges::find(table.columns, assignment.column, &Column::name);
    if (!key || column == table.columns.end() || column->primary_key) {
        return std::nullopt;
    }

    const auto primary_value = [ordinal = layout->primary](std::span<const Value> cells) {
        return std::get<std::int64_t>(cells[ordinal]);
    };
    const auto rows = table.delta.view();
    const auto match = std::ranges::lower_bound(rows, *key, {}, primary_value);
    if (match == rows.end() || primary_value(*match) != *key) {
        return std::nullopt;
    }
    const auto ordinal = static_cast<std::size_t>(match - rows.begin());
    const auto column_index = static_cast<std::size_t>(column - table.columns.begin());
    const auto row_offset = core::checked_multiply(ordinal, layout->stride);
    if (!row_offset) {
        return std::nullopt;
    }
    const auto row_begin = core::checked_add(layout->row_begin, *row_offset);
    if (!row_begin) {
        return std::nullopt;
    }
    static_assert(kMaxColumns <= (std::numeric_limits<std::size_t>::max() - kCatalogValueTagBytes) /
                                     kCatalogBigintCellBytes);
    const auto offset =
        core::checked_add(*row_begin, column_index * kCatalogBigintCellBytes + kCatalogValueTagBytes);
    if (!offset || *offset > kMaxSnapshotBytes - kCatalogBigintBytes) {
        return std::nullopt;
    }

    try {
        for (const auto& parameter : parameters) {
            validate_value(parameter);
        }
        std::size_t parameter_count = 0;
        ExpressionBindings bindings;
        bind_predicate(where, table, parameters, parameter_count, bindings);
        static_cast<void>(
            bind_expression(assignment.value, &table, parameters, parameter_count, bindings, false));

        std::size_t work_budget = kStatementWorkBudget;
        consume_work(work_budget, kComparisonPredicateWork * (ordinal + 1));
        const InputRows input{nullptr, table.delta};
        const Evaluation context{&table, &input, parameters, nullptr, &work_budget, ordinal, &bindings};
        const auto updated = coerce(evaluate(assignment.value, context), *column);
        consume_work(work_budget, kComparisonPredicateWork * (table.delta.size() - ordinal - 1));
        if (parameter_count != parameters.size()) {
            fail("SQL parameter count mismatch");
        }
        return FixedPointMutation{ordinal, column_index, *offset,
                                  std::get<std::int64_t>((*match)[column_index]),
                                  std::get<std::int64_t>(updated)};
    } catch (const ExecutionFailure& failure) {
        return std::unexpected(failure.error);
    }
}

[[nodiscard]] Result<std::optional<MemoryPointUpdate>>
prepare_memory_point(const Table& table, const sql::Update& statement,
                     std::span<const Value> parameters) try {
    const auto* key = memory_point_key(table, statement.where, parameters);
    if (!key || statement.assignments.empty()) {
        return std::nullopt;
    }
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    MemoryPointUpdate plan;
    auto* multiple = statement.assignments.size() > 1
                         ? &plan.replacements.emplace<std::vector<MemoryPointCell>>()
                         : nullptr;
    bool writes_key = false;
    std::size_t parameter_count = 0;
    ExpressionBindings bindings;
    const auto primary = table.memory_primary_key->column;
    bind_update(statement, table, parameters, parameter_count, bindings, [&](std::size_t column) {
        writes_key |= column == primary;
        if (multiple) {
            multiple->push_back(MemoryPointCell{.column = column});
        } else {
            std::get<MemoryPointCell>(plan.replacements).column = column;
        }
    });
    if (writes_key) {
        return std::nullopt;
    }
    const auto probe = probe_nullable_memory_primary_key(table, *key);
    if (!probe.admitted) {
        return std::nullopt;
    }

    static_assert(kMaxColumns <= std::numeric_limits<std::size_t>::max() /
                                     (kCatalogValueTagBytes + sizeof(std::uint32_t) + kMaxTextBytes));
    std::size_t work_budget = kStatementWorkBudget;
    const auto row_count = table.delta.size();
    plan.row = probe.row;
    const auto edits = plan.edits();
    std::size_t prefix = 0;
    if (plan.row) {
        prefix = *plan.row + 1;
        consume_work(work_budget, kComparisonPredicateWork * prefix);
        const InputRows input{nullptr, table.delta};
        const Evaluation context{&table, &input, parameters, nullptr, &work_budget, *plan.row, &bindings};
        auto replacement_text_budget = kMaxSnapshotBytes;
        for (std::size_t index = 0; index < edits.size(); ++index) {
            auto& target = edits[index];
            target.value = evaluate_update_value(statement.assignments[index], table.columns[target.column],
                                                 context, replacement_text_budget);
        }
    }
    consume_work(work_budget, kComparisonPredicateWork * (row_count - prefix));
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    if (!plan.row) {
        return MemoryPointUpdate{};
    }
    const auto original = table.delta[*plan.row];
    for (const auto& target : edits) {
        plan.replaced_bytes += encoded_cell_bytes(original[target.column]);
        plan.replacement_bytes += encoded_cell_bytes(target.value);
    }
    return plan;
} catch (const ExecutionFailure& failure) {

    return std::unexpected(failure.error);
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory to prepare point UPDATE"});
}

namespace {

std::optional<std::vector<std::int64_t>>
prepare_bigint_append(const sql::Insert& statement, std::span<const Value> parameters, std::size_t width) {
    // The checked geometry bounds the multiplication and each leaf charges one step.
    static_assert(kMaxCells <= kStatementWorkBudget);
    if (!statement.columns.empty() || statement.rows.empty() ||
        parameters.size() != statement.rows.size() * width ||
        !std::ranges::all_of(statement.rows, [width](const auto& row) { return row.size() == width; })) {
        return std::nullopt;
    }
    std::vector<std::int64_t> cells;
    cells.reserve(parameters.size());
    for (const auto& row : statement.rows) {
        for (const auto& expression : row) {
            const auto index = cells.size();
            if (!expression || expression->kind != sql::Expression::Kind::parameter ||
                expression->parameter_index != index) {
                return std::nullopt;
            }
            const auto* integer = std::get_if<std::int64_t>(&parameters[index]);
            if (!integer) {
                return std::nullopt;
            }
            cells.push_back(*integer);
        }
    }
    return cells;
}

} // namespace

[[nodiscard]] Result<std::optional<AppendBatch>> prepare_catalog_append(const Table& table,
                                                                        const sql::Insert& statement,
                                                                        std::span<const Value> parameters,
                                                                        bool ordered_prefix) {
    const auto primary = std::ranges::find(table.columns, true, &Column::primary_key);
    const bool keyed = primary != table.columns.end();
    if (table.columns.empty() || (keyed && (table.base || primary->type != SqlType::bigint))) {
        return std::nullopt;
    }
    // The existing candidate passed catalog validation, which bounds sums and width.
    const auto previous_rows = table.delta.size() + (table.base ? table.base->row_count : 0);
    const auto row_limit = std::min(kMaxRows, kMaxCells / table.columns.size());
    if (previous_rows > row_limit || statement.rows.size() > row_limit - previous_rows) {
        return std::nullopt;
    }
    if (!keyed && table.delta.stores_bigints()) {
        if (auto cells = prepare_bigint_append(statement, parameters, table.columns.size())) {
            return AppendBatch{std::move(*cells)};
        }
    }

    const auto key_index = static_cast<std::size_t>(primary - table.columns.begin());
    std::optional<std::int64_t> previous;
    const auto extends_order = [key_index, &previous](std::span<const Value> cells) {
        const auto key = std::get<std::int64_t>(cells[key_index]);
        if (previous && key <= *previous) {
            return false;
        }
        previous = key;
        return true;
    };
    if (keyed) {
        if (ordered_prefix) {
            if (!table.delta.empty()) {
                previous = std::get<std::int64_t>(table.delta.back()[key_index]);
            }
        } else if (!std::ranges::all_of(table.delta.view(), extends_order)) {
            return std::nullopt;
        }
    }

    try {
        for (const auto& parameter : parameters) {
            validate_value(parameter);
        }
        std::size_t parameter_count = 0;
        std::vector<Row> rows;
        rows.reserve(statement.rows.size());
        evaluate_insert_rows(statement, table, parameters, parameter_count,
                             [&rows](Row&& row) { rows.push_back(std::move(row)); });
        if (keyed && !std::ranges::all_of(rows, extends_order, &Row::values)) {
            return std::nullopt;
        }
        if (parameter_count != parameters.size()) {
            fail("SQL parameter count mismatch");
        }
        return AppendBatch{std::move(rows)};
    } catch (const ExecutionFailure& failure) {
        return std::unexpected(failure.error);
    }
}

[[nodiscard]] Result<QueryResult> run_statement(CatalogState& state, const sql::Statement& statement,
                                                std::span<const Value> parameters) {
    try {
        for (const auto& parameter : parameters) {
            validate_value(parameter);
        }
        std::size_t parameter_count = 0;
        auto result = std::visit(
            [&](const auto& command) -> QueryResult {
                using Command = std::decay_t<decltype(command)>;
                if constexpr (std::is_same_v<Command, sql::CreateTable>) {
                    return create(state, command);
                } else {
                    auto& table = find_table(state, command.table);
                    if constexpr (std::is_same_v<Command, sql::Insert>) {
                        return insert(command, table, parameters, parameter_count);
                    } else if constexpr (std::is_same_v<Command, sql::Select>) {
                        return select(command, table, parameters, parameter_count);
                    } else if constexpr (std::is_same_v<Command, sql::Update>) {
                        return update(command, table, parameters, parameter_count);
                    } else {
                        return erase(command, table, parameters, parameter_count);
                    }
                }
            },
            statement);
        if (parameter_count != parameters.size()) {
            fail("SQL parameter count mismatch");
        }
        return result;
    } catch (const ExecutionFailure& failure) {
        return std::unexpected(failure.error);
    }
}

} // namespace glifistore::detail
