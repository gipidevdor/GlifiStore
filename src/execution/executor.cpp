// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_rows.hpp"
#include "concurrency/work_ranges.hpp"
#include "core/bounded_borrowed_keys.hpp"
#include "core/memory_primary_key.hpp"
#include "core/state.hpp"
#include "execution/fulltext_word.hpp"
#include "execution/json_predicate.hpp"
#include "execution/memory_point_update.hpp"
#include "execution/named_zone.hpp"
#include "execution/ordered_sort_work.hpp"
#include "execution/packed_bigint_match.hpp"
#include "execution/temporal_arithmetic.hpp"
#include "glifistore/core/codec.hpp"
#include "types/temporal_precision.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <numeric>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore::detail {
namespace {
struct ExecutionFailure {
    Error error;
};

/// Stop the private execution path with a diagnostic for the outer Result boundary.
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

/// Use the shared type ordinals to classify the active Value alternative.
Type value_type(const Value& value) {
    return static_cast<Type>(value.index());
}

/// Translate only admitted schema tags and diagnose an unknown stored tag as corruption.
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

/// Drop the evaluator's leading NULL ordinal when addressing schema types.
constexpr SqlType sql_type(Type type) noexcept {
    assert(type != Type::null);
    // Both maps follow the Value ordinals. SqlType omits the leading NULL.
    return static_cast<SqlType>(std::to_underlying(type) - 1);
}

/// Classify clocks and dates after excluding the untyped NULL sentinel.
constexpr bool temporal(Type type) noexcept {
    return type != Type::null && is_temporal(sql_type(type));
}

/// Classify interval operands before accessing the schema type range.
constexpr bool interval(Type type) noexcept {
    return type != Type::null && is_interval(sql_type(type));
}

/// Infer an untyped NULL operand only when the permitted substitutions agree.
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

/// Select the integral and floating arithmetic domain.
bool numeric(Type type) {
    return type == Type::integer || type == Type::real;
}

/// Admit untyped NULL alongside the integral and floating domain during binding.
bool nullable_numeric(Type type) {
    return numeric(type) || type == Type::null;
}

/// Keep an untyped NULL predicate admissible until evaluation.
bool nullable_boolean(Type type) {
    return type == Type::boolean || type == Type::null;
}

/// Restrict DECIMAL operations to the exact decimal domain plus NULL.
bool nullable_decimal(Type type) {
    return type == Type::decimal || type == Type::null;
}

/// Bound declared precision and reject scales wider than that precision.
bool valid_decimal_type(std::uint8_t precision, std::uint8_t scale) noexcept {
    return precision != 0 && precision <= kDecimalDigits && scale <= precision;
}

/// Require exact division when lowering scale and check the coefficient before multiplying.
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

/// Normalize exact numeric and parsed text operands through one scaling check.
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

/// Negate only within the admitted symmetric coefficient domain.
std::uint64_t decimal_magnitude(const Decimal& value) noexcept {
    const auto coefficient = value.coefficient();
    return static_cast<std::uint64_t>(coefficient < 0 ? -coefficient : coefficient);
}

/// Use one precision-limit diagnostic across decimal arithmetic.
Error decimal_arithmetic_overflow() {
    return {ErrorCode::limit, "DECIMAL arithmetic exceeds 18 digits"};
}

/// Check room for the rounding increment before applying the sign.
[[nodiscard]] Result<Decimal> rounded_decimal(std::uint64_t magnitude, std::uint8_t scale, bool negative,
                                              bool round_up) {
    if (magnitude > kDecimalCoefficientLimit - static_cast<unsigned>(round_up)) {
        return std::unexpected(decimal_arithmetic_overflow());
    }
    const auto coefficient = static_cast<std::int64_t>(magnitude + static_cast<unsigned>(round_up));
    return Decimal::from_parts(negative ? -coefficient : coefficient, scale);
}

/// Compare the remainder with its complement to avoid doubling.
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

/// Multiply in base 1e9 limbs, round to admitted scale and discard only exact trailing zeros.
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

/// Extend the quotient by decimal long division and round the final remainder away from zero.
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

/// Use exact scaling for added places and half-away rounding for discarded places.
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

/// Move a successful result out and propagate its owned diagnostic on failure.
template <std::move_constructible T> T checked_result(Result<T> result) {
    if (!result) {
        throw ExecutionFailure{std::move(result.error())};
    }
    return std::move(*result);
}

/// Align scales with cancellation headroom before the checked signed operation.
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

struct SubqueryDescription {
    bool describe = false;
    bool exists = false;
    bool scalar = false;
    Type first_type = Type::null;
    std::size_t width = 0;
    std::vector<Type>* column_types = nullptr;
};

struct PreparedNamedSubquery;

struct SubqueryEntry {
    SubqueryDescription description;
    std::unique_ptr<PreparedNamedSubquery> named;
    std::optional<std::vector<Row>> rows;
    bool has_null = false;
};

struct SubqueryScope {
    const CatalogState& catalog;
    std::span<const Value> parameters;
    std::size_t& parameter_count;
    std::size_t& work;
    std::map<const sql::Select*, SubqueryEntry> entries{};
    std::size_t retained_rows = 0;
    std::size_t retained_bytes = 0;
    std::size_t projection_label_bytes = kMaxQueryBytes;
};

const SubqueryDescription& describe_subquery(const sql::Expression& node, SubqueryScope& scope);
const SubqueryEntry& demand_subquery(const sql::Expression& node, SubqueryScope& scope);

struct WindowKey {
    std::size_t column;
    bool partition;
    bool descending;
    bool nulls_first;

    auto operator<=>(const WindowKey&) const = default;
};

enum class RankingFunction : std::size_t { row_number, rank, dense_rank };

struct RankingPlan {
    using Slots = std::array<std::optional<std::size_t>, 3>;
    std::map<std::vector<WindowKey>, Slots> specifications;
    std::map<const sql::Expression*, std::size_t> slots;
    std::vector<std::vector<std::int64_t>> values;
};

struct RelationPlan;
struct CorrelationRow;

/// A checked capture borrows its supplying plan until the prepared statement is destroyed.
struct CorrelationColumn {
    const RelationPlan* owner;
    std::size_t column;
    Type type;
};

struct ExpressionBindings {
    std::map<std::string_view, NamedZone, std::less<>> zones;
    std::map<const sql::Expression*, JsonPath> json_paths;
    std::string_view relation_name;
    RankingPlan* ranking = nullptr;
    bool bind_ranking = false;
    bool has_aggregate = false;
    SubqueryScope* subqueries = nullptr;
    std::span<const Type> source_types{};
    std::span<const CorrelationColumn> correlations{};
    const CorrelationRow* correlation_rows = nullptr;

    /// Resolve each distinct named zone once within the statement limit.
    void bind_zone(std::string_view name) {
        if (zones.contains(name)) {
            return;
        }
        if (zones.size() >= 32) {
            fail("statement exceeds 32 named time zones", ErrorCode::limit);
        }
        zones.emplace(name, checked_result(NamedZone::load(name)));
    }

    /// Borrow the already resolved zone and guard the binding invariant.
    [[nodiscard]] const NamedZone& zone(std::string_view name) const {
        const auto bound = zones.find(name);
        if (bound == zones.end()) {
            fail("missing bound time zone", ErrorCode::execution);
        }
        return bound->second;
    }
};

/// Accept an omitted qualifier or the single active relation name.
void validate_qualifier(std::string_view qualifier, std::string_view relation) {
    if (!qualifier.empty() && qualifier != relation) {
        fail("unknown relation qualifier: " + std::string(qualifier));
    }
}

/// Resolve the schema's column ordinal before accessing cells.
std::size_t find_column(const Table& table, std::string_view name) {
    if (const auto ordinal = table.columns.find_ordinal(name)) {
        return *ordinal;
    }
    fail("unknown column: " + std::string(name));
}

/// Check the qualifier before resolving the referenced column.
std::size_t bind_column(const Table& table, const sql::Expression& reference, std::string_view relation) {
    if (reference.qualifier) {
        validate_qualifier(*reference.qualifier, relation);
    }
    return find_column(table, reference.name);
}

/// A derived NULL expression has a binding type even when no stored SQL type names it.
Type source_column_type(const Table& table, std::size_t ordinal, std::span<const Type> source_types) {
    return source_types.empty() ? column_type(table.columns[ordinal].type) : source_types[ordinal];
}

/// Resolve window keys against the source and intern equal function/specification pairs.
void bind_ranking_window(const sql::Expression& node, const Table& table, ExpressionBindings& bindings) {
    if (!node.window_order || node.window_order->size() > node.children.size()) {
        fail("invalid window ordering specification");
    }
    const auto function = [&] {
        if (node.name == "row_number") {
            return RankingFunction::row_number;
        }
        if (node.window_order->empty()) {
            fail("ranking function requires window ORDER BY");
        }
        if (node.name == "rank") {
            return RankingFunction::rank;
        }
        if (node.name == "dense_rank") {
            return RankingFunction::dense_rank;
        }
        fail("unsupported ranking function", ErrorCode::unsupported);
    }();
    if (node.children.size() > kMaxColumns) {
        fail("window key count exceeds limit", ErrorCode::limit);
    }
    const auto partitions = node.children.size() - node.window_order->size();
    std::vector<WindowKey> keys;
    keys.reserve(node.children.size());
    for (std::size_t index = 0; index < node.children.size(); ++index) {
        const auto& key = node.children[index];
        if (!key || key->kind != sql::Expression::Kind::column) {
            fail("window key must be a source column");
        }
        const auto column = bind_column(table, *key, bindings.relation_name);
        const auto order =
            index < partitions ? sql::WindowOrdering{} : (*node.window_order)[index - partitions];
        keys.push_back({column, index < partitions, order.descending, order.nulls_first});
    }
    auto& plan = *bindings.ranking;
    auto& slot = plan.specifications[std::move(keys)][static_cast<std::size_t>(function)];
    if (!slot) {
        slot = plan.values.size();
        plan.values.emplace_back();
    }
    plan.slots.emplace(&node, *slot);
}

/// Borrow the mutable table from the transaction-private catalog.
Table& find_table(CatalogState& state, const std::string& name) {
    const auto found = state.tables.find(name);
    if (found == state.tables.end()) {
        fail("unknown table: " + name);
    }
    return found->second;
}

/// Borrow the table from the pinned catalog without copying its rows.
const Table& find_table(const CatalogState& state, const std::string& name) {
    const auto found = state.tables.find(name);
    if (found == state.tables.end()) {
        fail("unknown table: " + name);
    }
    return found->second;
}

/// Bound the extent of an owned or borrowed TEXT value.
void validate_text_extent(std::size_t bytes) {
    if (bytes > kMaxTextBytes) {
        fail("text exceeds 1 MiB limit", ErrorCode::limit);
    }
}

/// Reject valueless variants, oversized text and nonfinite doubles at the input boundary.
void validate_value(const Value& value) {
    if (value.valueless_by_exception()) {
        fail("SQL value has no active alternative");
    }
    if (const auto* text = std::get_if<std::string>(&value)) {
        validate_text_extent(text->size());
    }
    if (const auto* real = std::get_if<double>(&value); real && !std::isfinite(*real)) {
        fail("non-finite DOUBLE values are unsupported");
    }
}

/// Validate a TEXT result from its size without requiring an owned copy.
void validate_column_text(std::size_t bytes, const Column& column) {
    validate_text_extent(bytes);
    if (column.type != SqlType::text) {
        fail("value type does not match column " + column.name, ErrorCode::constraint);
    }
    if (!valid_temporal_column_modifiers(column)) {
        fail("value does not fit temporal precision or qualifier of column " + column.name,
             ErrorCode::constraint);
    }
    if (column.max_length != 0 && bytes > column.max_length) {
        fail("VARCHAR byte length exceeded on " + column.name, ErrorCode::constraint);
    }
}

/// Check scalar admissibility before applying nullability, type and declared column limits.
void validate_column_value(const Value& value, const Column& column) {
    if (const auto* text = std::get_if<std::string>(&value)) {
        validate_column_text(text->size(), column);
        return;
    }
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
}

/// Promote BIGINT to DOUBLE or rescale exact DECIMAL values before final admission.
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

/// Require compatible domains while allowing the explicit mixed numeric comparison.
void bind_comparison_operands(Type left, Type right) {
    if ((left == Type::decimal || right == Type::decimal) &&
        (!nullable_decimal(left) || !nullable_decimal(right))) {
        fail("DECIMAL comparison requires two DECIMAL operands", ErrorCode::unsupported);
    }
    if (left != Type::null && right != Type::null && left != right && !(numeric(left) && numeric(right))) {
        fail("comparison requires compatible operand types");
    }
}

/// Accumulate one comparison domain while ignoring untyped NULL candidates.
void bind_comparison_domain(Type& domain, Type type) {
    bind_comparison_operands(domain, type);
    if (domain == Type::null) {
        domain = type;
    }
}

constexpr std::size_t kInlineRowDegree = 4;

/// Recognize either scalar CASE form for shared binding and result selection.
constexpr bool case_expression(sql::Expression::Kind kind) noexcept {
    using Kind = sql::Expression::Kind;
    return kind == Kind::simple_case || kind == Kind::searched_case;
}

/// Identify a tuple operand without binding it as a scalar.
bool row_constructor(const sql::Expr& expression) noexcept {
    return expression && expression->kind == sql::Expression::Kind::row_value;
}

constexpr bool quantified_array(sql::Expression::Kind kind) noexcept {
    return kind == sql::Expression::Kind::array_all || kind == sql::Expression::Kind::array_any;
}

enum class RowComparisonMode { equality, ordering, null_safe };

/// Classify the row comparison's treatment of NULL and decisive fields.
std::optional<RowComparisonMode> row_comparison_mode(std::string_view operation) noexcept {
    if (operation == "=" || operation == "<>" || operation == "!=") {
        return RowComparisonMode::equality;
    }
    if (operation == "<" || operation == "<=" || operation == ">" || operation == ">=") {
        return RowComparisonMode::ordering;
    }
    if (operation == "is distinct from" || operation == "is not distinct from") {
        return RowComparisonMode::null_safe;
    }
    return std::nullopt;
}

/// Admit the constructor shapes first, then bind independent field domains in source order.
template <typename Bind>
    requires std::is_invocable_r_v<Type, Bind, const sql::Expr&>
Type bind_row_predicate(const sql::Expression& node, const Bind& bind) {
    using Kind = sql::Expression::Kind;
    const auto degree = node.children.front()->children.size();
    if (degree < 2 || degree > kMaxColumns) {
        fail("row predicate degree outside supported bounds");
    }
    if (node.kind == Kind::binary && node.children.size() == 2 &&
        (node.name == "is" || node.name == "is not")) {
        const auto& marker = node.children[1];
        if (!marker || marker->kind != Kind::literal ||
            !std::holds_alternative<std::monostate>(marker->literal)) {
            fail("row NULL test requires NULL");
        }
        for (const auto& field : node.children.front()->children) {
            static_cast<void>(bind(field));
        }
        return Type::boolean;
    }
    if (!quantified_array(node.kind) && !(node.kind == Kind::in_list && node.children.size() >= 2) &&
        !(node.kind == Kind::between && node.children.size() == 3) &&
        !(node.kind == Kind::binary && node.children.size() == 2 && row_comparison_mode(node.name))) {
        fail("unsupported row predicate");
    }
    for (const auto& operand : node.children) {
        if (!row_constructor(operand) || operand->children.size() != degree) {
            fail("row predicate operands require the same degree");
        }
    }
    std::array<Type, kInlineRowDegree> inline_domains{};
    std::vector<Type> wide_domains;
    std::span<Type> domains;
    if (degree <= inline_domains.size()) {
        domains = std::span(inline_domains).first(degree);
    } else {
        wide_domains.resize(degree);
        domains = wide_domains;
    }
    for (const auto& operand : node.children) {
        for (std::size_t field = 0; field < degree; ++field) {
            bind_comparison_domain(domains[field], bind(operand->children[field]));
        }
    }
    return Type::boolean;
}

/// Bind recursively in operand order and check parameter, depth and aggregate restrictions.
Type bind_expression(const sql::Expr& expression, const Table* table, std::span<const Value> parameters,
                     std::size_t& parameter_count, ExpressionBindings& bindings, bool aggregates,
                     bool inside_aggregate = false, std::size_t depth = 0) {
    if (!expression || depth >= kMaxExpressionDepth) {
        fail("expression nesting exceeds 128", ErrorCode::limit);
    }
    const auto& node = *expression;
    using Kind = sql::Expression::Kind;
    if (node.kind == Kind::subquery) {
        if (!bindings.subqueries || !node.subquery) {
            fail("subquery requires an enclosing SELECT", ErrorCode::unsupported);
        }
        std::optional<Type> search_type;
        if (!node.children.empty()) {
            search_type = bind_expression(node.children.front(), table, parameters, parameter_count, bindings,
                                          aggregates, inside_aggregate, depth + 1);
        }
        const auto& description = describe_subquery(node, *bindings.subqueries);
        if (search_type) {
            bind_comparison_operands(*search_type, description.first_type);
        }
        return description.scalar ? description.first_type : Type::boolean;
    }
    if (node.kind == Kind::ranking_window) {
        if (!table || !bindings.bind_ranking || inside_aggregate) {
            fail("window function requires a SELECT projection outside aggregate arguments");
        }
        bind_ranking_window(node, *table, bindings);
        return Type::integer;
    }
    if (node.kind == Kind::row_value) {
        fail("row constructor is valid only as a row predicate operand");
    }
    if ((node.kind == Kind::binary || node.kind == Kind::between || node.kind == Kind::in_list ||
         quantified_array(node.kind)) &&
        !node.children.empty() && row_constructor(node.children.front())) {
        return bind_row_predicate(node, [&](const sql::Expr& field) {
            return bind_expression(field, table, parameters, parameter_count, bindings, aggregates,
                                   inside_aggregate, depth + 2);
        });
    }
    if (node.kind == Kind::literal) {
        validate_value(node.literal);
        return value_type(node.literal);
    }
    if (node.kind == Kind::column) {
        if (!table) {
            fail("column references are not valid in VALUES");
        }
        return source_column_type(*table, bind_column(*table, node, bindings.relation_name),
                                  bindings.source_types);
    }
    if (node.kind == Kind::correlated_column) {
        return bindings.correlations[node.parameter_index].type;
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
    if (case_expression(node.kind)) {
        const auto first_arm = static_cast<std::size_t>(node.kind == Kind::simple_case);
        if (node.children.size() < first_arm + 3 || (node.children.size() - first_arm) % 2 != 1) {
            fail("CASE requires at least one WHEN/THEN arm");
        }
        const auto bind_child = [&](const sql::Expr& child) {
            return bind_expression(child, table, parameters, parameter_count, bindings, aggregates,
                                   inside_aggregate, depth + 1);
        };
        auto comparison_type = first_arm != 0 ? bind_child(node.children.front()) : Type::null;
        auto result_type = Type::null;
        const auto bind_result = [&](const sql::Expr& result) {
            const auto type = bind_child(result);
            if (type == Type::null) {
                return;
            }
            if (result_type != Type::null && result_type != type) {
                fail("CASE results require a common scalar type");
            }
            result_type = type;
        };
        const auto fallback = node.children.size() - 1;
        for (auto index = first_arm; index < fallback; index += 2) {
            const auto condition = bind_child(node.children[index]);
            if (first_arm != 0) {
                bind_comparison_domain(comparison_type, condition);
            } else if (!nullable_boolean(condition)) {
                fail("searched CASE WHEN requires BOOLEAN");
            }
            bind_result(node.children[index + 1]);
        }
        bind_result(node.children.back());
        return result_type;
    }
    if (node.kind == Kind::json_test || node.kind == Kind::json_exists) {
        if (node.children.size() != 1) {
            fail("JSON predicate requires one document");
        }
        const auto document = bind_expression(node.children.front(), table, parameters, parameter_count,
                                              bindings, aggregates, inside_aggregate, depth + 1);
        if (document != Type::null && document != Type::text) {
            fail("JSON predicate requires TEXT");
        }
        if (node.kind == Kind::json_exists && !bindings.json_paths.contains(&node)) {
            bindings.json_paths.emplace(&node, checked_result(bind_json_path(node.name)));
        }
        return Type::boolean;
    }
    if (node.kind == Kind::in_list || quantified_array(node.kind)) {
        if (node.children.empty() || (node.kind == Kind::in_list && node.children.size() < 2)) {
            fail("IN requires a nonempty value list");
        }
        const auto bind_operand = [&](const sql::Expr& operand) {
            return bind_expression(operand, table, parameters, parameter_count, bindings, aggregates,
                                   inside_aggregate, depth + 1);
        };
        auto domain = bind_operand(node.children.front());
        for (const auto& candidate : std::span{node.children}.subspan(1)) {
            bind_comparison_domain(domain, bind_operand(candidate));
        }
        return Type::boolean;
    }
    if (node.kind == Kind::overlaps) {
        if (node.children.size() != 2) {
            fail("OVERLAPS requires two datetime pairs");
        }
        std::array<Type, 4> domains{};
        std::size_t next = 0;
        for (const auto& pair : node.children) {
            if (!pair || pair->kind != Kind::row_value || pair->children.size() != 2) {
                fail("OVERLAPS requires two datetime pairs");
            }
            if (depth + 1 >= kMaxExpressionDepth) {
                fail("expression nesting exceeds 128", ErrorCode::limit);
            }
            for (const auto& field : pair->children) {
                domains[next++] = bind_expression(field, table, parameters, parameter_count, bindings,
                                                  aggregates, inside_aggregate, depth + 2);
            }
        }
        Type datetime = Type::null;
        for (std::size_t index = 0; index < domains.size(); ++index) {
            const auto type = domains[index];
            if (type == Type::null || (index % 2 != 0 && interval(type))) {
                continue;
            }
            if (!temporal(type) || interval(type) || (datetime != Type::null && datetime != type)) {
                fail("OVERLAPS requires comparable datetime operands");
            }
            datetime = type;
        }
        for (const auto end : {domains[1], domains[3]}) {
            if (datetime != Type::null && interval(end) &&
                !temporal_arithmetic_type(sql_type(datetime), sql_type(end), '+')) {
                fail("OVERLAPS interval is incompatible with its datetime");
            }
        }
        return Type::boolean;
    }
    if (node.kind == Kind::truth_test) {
        if (node.children.size() != 1) {
            fail("invalid truth test");
        }
        const auto operand = bind_expression(node.children[0], table, parameters, parameter_count, bindings,
                                             aggregates, inside_aggregate, depth + 1);
        if (!nullable_boolean(operand)) {
            fail("truth test requires BOOLEAN");
        }
        return Type::boolean;
    }
    if (node.kind == Kind::between) {
        if (node.children.size() != 3) {
            fail("BETWEEN requires a value and two bounds");
        }
        std::array<Type, 3> types{};
        for (std::size_t index = 0; index < types.size(); ++index) {
            types[index] = bind_expression(node.children[index], table, parameters, parameter_count, bindings,
                                           aggregates, inside_aggregate, depth + 1);
        }
        bind_comparison_operands(types[0], types[1]);
        bind_comparison_operands(types[0], types[2]);
        bind_comparison_operands(types[1], types[2]);
        return Type::boolean;
    }
    if (node.kind == Kind::like) {
        const auto predicate = node.name.ends_with("similar to") ? "SIMILAR TO" : "LIKE";
        if (node.children.size() < 2 || node.children.size() > 3) {
            fail(std::string(predicate) + " requires a subject and pattern and admits one ESCAPE operand");
        }
        for (const auto& child : node.children) {
            const auto type = bind_expression(child, table, parameters, parameter_count, bindings, aggregates,
                                              inside_aggregate, depth + 1);
            if (type != Type::text && type != Type::null) {
                fail(std::string(predicate) + " requires TEXT operands");
            }
        }
        return Type::boolean;
    }
    if (node.kind == Kind::fulltext_match) {
        if (node.children.size() != 2) {
            fail("FULLTEXT_MATCH requires a document and query");
        }
        for (const auto& child : node.children) {
            const auto type = bind_expression(child, table, parameters, parameter_count, bindings, aggregates,
                                              inside_aggregate, depth + 1);
            if (type != Type::text && type != Type::null) {
                fail("FULLTEXT_MATCH requires TEXT operands");
            }
        }
        return Type::boolean;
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
        const bool extrema = node.name == "min" || node.name == "max";
        if (node.name != "sum" && node.name != "count" && !extrema) {
            fail("unsupported function", ErrorCode::unsupported);
        }
        bindings.has_aggregate = true;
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
        if (!extrema && !nullable_numeric(type) && type != Type::decimal && !interval(type)) {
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
    bind_comparison_operands(left, right);
    return Type::boolean;
}

/// Bound each signed operand before adding.
std::int64_t checked_add(std::int64_t left, std::int64_t right) {
    if ((right > 0 && left > std::numeric_limits<std::int64_t>::max() - right) ||
        (right < 0 && left < std::numeric_limits<std::int64_t>::min() - right)) {
        fail("BIGINT overflow");
    }
    return left + right;
}

/// Check signed quotient bounds and the asymmetric minimum before multiplying.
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

/// Promote checked integral values only on the approximate arithmetic path.
double as_double(const Value& value) {
    if (const auto* integer = std::get_if<std::int64_t>(&value)) {
        return static_cast<double>(*integer);
    }
    return std::get<double>(value);
}

/// Check the double against BIGINT bounds before comparing its truncated integer and fraction.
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

/// Handle mixed integral and approximate operands before the ordinary value ordering.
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

    /// Borrow the base and delta while retaining their encounter order.
    InputRows(const ColumnSegment* column_base, const DeltaRows& rows) noexcept
        : base(column_base), delta(&rows) {}

    /// Borrow the materialized rows as one contiguous delta range.
    explicit InputRows(std::span<const Row> rows) noexcept : base(nullptr), materialized(rows) {}

    /// Use zero base rows when the active input has no column segment.
    [[nodiscard]] std::size_t base_size() const noexcept {
        return base ? base->row_count : 0;
    }

    /// Resolve the live row count from the delta or the materialized span.
    [[nodiscard]] std::size_t delta_size() const noexcept {
        return delta ? delta->size() : materialized.size();
    }

    /// Use the active row representation to determine the projection width.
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
            return base->read_cell(row, column, scratch);
        }
        const auto ordinal = row - base_rows;
        return delta ? delta->read_cell(ordinal, column, scratch) : materialized[ordinal].values[column];
    }
};

constexpr auto kNoRow = std::numeric_limits<std::size_t>::max();
constexpr std::size_t kStatementWorkBudget = 10'000'000;

/// Each invocation borrows immutable input from a left operand until that invocation ends.
struct CorrelationRow {
    const RelationPlan* owner;
    const InputRows& input;
    std::size_t row;
    const CorrelationRow* previous;
};

const Value& correlated_value(const ExpressionBindings& bindings, std::size_t index, Value& scratch) {
    const auto& column = bindings.correlations[index];
    for (auto frame = bindings.correlation_rows; frame; frame = frame->previous) {
        if (frame->owner == column.owner) {
            return frame->input.value(frame->row, column.column, scratch);
        }
    }
    fail("LATERAL capture has no supplying row", ErrorCode::execution);
}

/// Install a borrowed frame only for the synchronous operation that uses it.
struct ActiveCorrelation {
    ExpressionBindings& bindings;
    const CorrelationRow* previous;

    explicit ActiveCorrelation(ExpressionBindings& target, const CorrelationRow* rows) noexcept
        : bindings(target), previous(std::exchange(target.correlation_rows, rows)) {}

    ActiveCorrelation(const ActiveCorrelation&) = delete;
    ActiveCorrelation& operator=(const ActiveCorrelation&) = delete;

    ~ActiveCorrelation() {
        bindings.correlation_rows = previous;
    }
};

struct GroupRows {
    std::span<const std::size_t> members;
    std::size_t count;
    DatabaseState* scan_workers = nullptr;

    /// Translate explicit group membership or use the identity mapping for a full scan.
    [[nodiscard]] std::size_t row(std::size_t position) const noexcept {
        return members.empty() ? position : members[position];
    }
};

/// Borrow two independent immutable inputs while checking a single JOIN candidate.
struct JoinPair {
    const InputRows& left;
    const InputRows& right;
    std::size_t left_width;
    std::size_t left_row;
    std::size_t right_row;

    [[nodiscard]] const Value& value(std::size_t column, Value& scratch) const noexcept {
        const bool first = column < left_width;
        const auto row = first ? left_row : right_row;
        if (row == kNoRow) {
            static const Value null{};
            return null;
        }
        return first ? left.value(row, column, scratch) : right.value(row, column - left_width, scratch);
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
    std::size_t* retained_row_text = nullptr;
    std::size_t window_row = kNoRow;
    const JoinPair* join_pair = nullptr;
};

/// Reject a charge before subtracting so the remaining work cannot underflow.
void consume_work(std::size_t& budget, std::size_t units) {
    if (units > budget) {
        fail("statement exceeds 10 million execution steps", ErrorCode::limit);
    }
    budget -= units;
}

constexpr std::size_t kTextBytesPerWorkUnit = 64;

/// Charge text comparison in complete units of the shorter byte length.
std::size_t text_comparison_units(const std::string& left, const std::string& right) noexcept {
    return std::min(left.size(), right.size()) / kTextBytesPerWorkUnit;
}

/// Apply the text-specific work charge before comparing bound compatible operands.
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

using LikeScalar = std::uint32_t;
constexpr LikeScalar kLikeOne = 0x11'0000;
constexpr LikeScalar kLikeMany = kLikeOne + 1;
constexpr std::size_t kLikeWordBits = std::numeric_limits<std::uint64_t>::digits;
constexpr std::size_t kLikeInlineAtoms = 32;
static_assert(kMaxTextBytes <= std::numeric_limits<std::uint32_t>::max());

/// Debit the statement when the matcher runs with a work counter.
void charge_like(std::size_t* work_budget, std::size_t units = 1) {
    if (work_budget) {
        consume_work(*work_budget, units);
    }
}

/// Classify a non-ASCII byte's candidate width before checking lead-byte legality.
constexpr std::size_t like_non_ascii_width(unsigned char first) noexcept {
    return first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
}

/// Validate UTF-8 in charged byte order and reject invalid scalar encodings.
LikeScalar take_like_scalar(std::string_view& text, std::size_t* work_budget,
                            std::string_view predicate = "LIKE") {
    assert(!text.empty());
    charge_like(work_budget);
    const auto first = static_cast<unsigned char>(text.front());
    if (first < 0x80) {
        text.remove_prefix(1);
        return first;
    }
    const auto width = like_non_ascii_width(first);
    if (first < 0xc2 || first > 0xf4 || text.size() < width) {
        fail(std::string(predicate) + " requires valid UTF-8");
    }
    auto scalar = static_cast<LikeScalar>(first & (0x7fU >> width));
    for (std::size_t index = 1; index < width; ++index) {
        charge_like(work_budget);
        const auto continuation = static_cast<unsigned char>(text[index]);
        if ((continuation & 0xc0U) != 0x80U) {
            fail(std::string(predicate) + " requires valid UTF-8");
        }
        scalar = (scalar << 6) | (continuation & 0x3fU);
    }
    constexpr std::array<LikeScalar, 5> minimum{0, 0, 0x80, 0x800, 0x1'0000};
    if (scalar < minimum[width] || (scalar >= 0xd800 && scalar <= 0xdfff) || scalar >= kLikeOne) {
        fail(std::string(predicate) + " requires valid UTF-8");
    }
    text.remove_prefix(width);
    return scalar;
}

/// Decode successive UTF-8 words without allocating or skipping validation at a delimiter.
std::string_view next_fulltext_word(std::string_view& input, std::size_t* work_budget) {
    const auto original = input;
    std::size_t start = std::string_view::npos;
    while (!input.empty()) {
        const auto offset = original.size() - input.size();
        const auto scalar = take_like_scalar(input, work_budget, "FULLTEXT_MATCH");
        const bool word = scalar < 128
                              ? ((scalar >= 'A' && scalar <= 'Z') || (scalar >= 'a' && scalar <= 'z') ||
                                 (scalar >= '0' && scalar <= '9'))
                              : fulltext_unicode_word(scalar);
        if (word && start == std::string_view::npos) {
            start = offset;
        } else if (!word && start != std::string_view::npos) {
            return original.substr(start, offset - start);
        }
    }
    return start == std::string_view::npos ? std::string_view{} : original.substr(start);
}

/// Compare UTF-8 bytes under the query profile's locale-independent ASCII folding.
int compare_fulltext_words(std::string_view left, std::string_view right, std::size_t* work_budget) {
    const auto common = std::min(left.size(), right.size());
    charge_like(work_budget, 1 + common / kTextBytesPerWorkUnit);
    const auto fold = [](char byte) -> unsigned char {
        return static_cast<unsigned char>(byte >= 'A' && byte <= 'Z' ? byte + ('a' - 'A') : byte);
    };
    for (std::size_t index = 0; index < common; ++index) {
        const int difference = fold(left[index]) - fold(right[index]);
        if (difference != 0) {
            return difference;
        }
    }
    return left.size() < right.size() ? -1 : left.size() != right.size();
}

struct FulltextTerm {
    std::string_view word;
    bool matched = false;
};

/// Return an existing term's ordinal or its insertion position in the sorted dictionary.
std::pair<std::size_t, bool> find_fulltext_term(std::span<const FulltextTerm> terms, std::string_view word,
                                                std::size_t* work_budget) {
    std::size_t first = 0;
    auto last = terms.size();
    while (first < last) {
        const auto middle = std::midpoint(first, last);
        const auto comparison = compare_fulltext_words(terms[middle].word, word, work_budget);
        if (comparison == 0) {
            return {middle, true};
        }
        if (comparison < 0) {
            first = middle + 1;
        } else {
            last = middle;
        }
    }
    return {first, false};
}

/// Build a bounded dictionary of query slices, then scan the entire document once.
bool fulltext_match(std::string_view document, std::string_view query, std::size_t* work_budget) {
    if (query.size() > 1024) {
        fail("FULLTEXT_MATCH exceeds 1024 query bytes", ErrorCode::limit);
    }
    std::array<FulltextTerm, 32> terms;
    std::size_t count = 0;
    while (!query.empty()) {
        const auto word = next_fulltext_word(query, work_budget);
        if (word.empty()) {
            break;
        }
        const auto used = std::span{terms}.first(count);
        const auto [index, found] = find_fulltext_term(used, word, work_budget);
        if (!found) {
            if (count == terms.size()) {
                fail("FULLTEXT_MATCH exceeds 32 distinct query terms", ErrorCode::limit);
            }
            charge_like(work_budget, count - index);
            std::move_backward(used.begin() + static_cast<std::ptrdiff_t>(index), used.end(),
                               terms.begin() + static_cast<std::ptrdiff_t>(count + 1));
            terms[index] = {word};
            ++count;
        }
    }
    auto remaining = count;
    while (!document.empty()) {
        const auto word = next_fulltext_word(document, work_budget);
        if (!word.empty() && remaining != 0) {
            const auto [index, found] = find_fulltext_term(std::span{terms}.first(count), word, work_budget);
            if (found && !terms[index].matched) {
                terms[index].matched = true;
                --remaining;
            }
        }
    }
    return count != 0 && remaining == 0;
}

// Matching visits only scalar-aligned slices of a subject already validated in full.
LikeScalar take_validated_like_scalar(std::string_view& text, std::size_t* work_budget) {
    assert(!text.empty());
    const auto first = static_cast<unsigned char>(text.front());
    if (first < 0x80) {
        charge_like(work_budget);
        text.remove_prefix(1);
        return first;
    }
    const auto width = like_non_ascii_width(first);
    assert(width <= text.size());
    charge_like(work_budget, width);
    auto scalar = static_cast<LikeScalar>(first & (0x7fU >> width));
    for (std::size_t index = 1; index < width; ++index) {
        const auto continuation = static_cast<unsigned char>(text[index]);
        scalar = (scalar << 6) | (continuation & 0x3fU);
    }
    text.remove_prefix(width);
    return scalar;
}

/// Skip high-bit-free words and resolve the remaining ASCII bytes individually.
std::size_t like_ascii_prefix(std::string_view text) noexcept {
    constexpr std::uint64_t high_bits = 0x8080'8080'8080'8080ULL;
    std::size_t bytes = 0;
    while (text.size() - bytes >= sizeof(std::uint64_t)) {
        std::uint64_t word;
        std::memcpy(&word, text.data() + bytes, sizeof(word));
        if ((word & high_bits) != 0) {
            break;
        }
        bytes += sizeof(word);
    }
    while (bytes < text.size() && static_cast<unsigned char>(text[bytes]) < 0x80) {
        ++bytes;
    }
    return bytes;
}

/// Prove complete one- and two-byte scalars from bounded lead and continuation masks.
std::size_t like_one_and_two_byte_prefix(std::string_view admitted) noexcept {
    constexpr std::uint64_t high_bits = 0x8080'8080'8080'8080ULL;
    constexpr std::uint64_t payload_bits = 0x1e1e'1e1e'1e1e'1e1eULL;
    constexpr std::uint64_t nonzero_bias = 0x7f7f'7f7f'7f7f'7f7fULL;
    constexpr auto last_lane = std::uint64_t{1} << 63U;
    std::size_t bytes = 0;
    while (admitted.size() - bytes >= sizeof(std::uint64_t)) {
        std::uint64_t word;
        std::memcpy(&word, admitted.data() + bytes, sizeof(word));
        if constexpr (std::endian::native == std::endian::big) {
            word = std::byteswap(word);
        }
        const auto non_ascii = word & high_bits;
        const auto leads = non_ascii & (word << 1U);
        const auto continuations = non_ascii ^ leads;
        // A lead must have bit five clear and a nonzero payload in bits one through four.
        // Adding at most 0x1e to 0x7f cannot carry between byte lanes.
        const auto invalid = (word << 2U) | ~((word & payload_bits) + nonzero_bias) | last_lane;
        if ((leads & invalid) != 0 || (leads << 8U) != continuations) {
            break;
        }
        bytes += sizeof(word);
    }
    return bytes;
}

/// Charge proved prefixes in bulk and validate the remainder in byte order.
/// Return true only if the entire subject is ASCII.
bool validate_like_subject(std::string_view subject, std::size_t* work_budget,
                           std::string_view predicate = "LIKE") {
    if (subject.empty()) {
        return true;
    }
    const auto admitted = work_budget ? subject.substr(0, *work_budget) : subject;
    const auto ascii_bytes = like_ascii_prefix(admitted);
    charge_like(work_budget, ascii_bytes);
    subject.remove_prefix(ascii_bytes);
    if (subject.empty()) {
        return true;
    }
    const auto word_bytes = like_one_and_two_byte_prefix(admitted.substr(ascii_bytes));
    charge_like(work_budget, word_bytes);
    subject.remove_prefix(word_bytes);
    while (!subject.empty()) {
        static_cast<void>(take_like_scalar(subject, work_budget, predicate));
    }
    return false;
}

/// Decode charged scalars, honoring escapes and coalescing unescaped percent runs.
template <std::invocable<LikeScalar> Append>
void decode_like_pattern(std::string_view pattern, std::optional<LikeScalar> escape, std::size_t* work_budget,
                         Append append, std::string_view predicate = "LIKE") {
    LikeScalar previous = 0;
    while (!pattern.empty()) {
        auto scalar = take_like_scalar(pattern, work_budget, predicate);
        if (escape && scalar == *escape) {
            if (pattern.empty()) {
                fail("LIKE pattern ends with its escape character");
            }
            scalar = take_like_scalar(pattern, work_budget);
            if (scalar != U'%' && scalar != U'_' && scalar != *escape) {
                fail("LIKE escape must precede percent, underscore or itself");
            }
        } else if (scalar == U'%') {
            if (previous == kLikeMany) {
                continue;
            }
            scalar = kLikeMany;
        } else if (scalar == U'_') {
            scalar = kLikeOne;
        }
        append(scalar);
        previous = scalar;
    }
}

/// Match underscore against any one validated scalar and literals by equality.
bool like_atom_matches(LikeScalar atom, LikeScalar scalar) noexcept {
    return atom == kLikeOne || atom == scalar;
}

/// Consume the leading anchored atoms without crossing the remaining subject boundary.
bool like_prefix(std::span<const LikeScalar> prefix, std::string_view& subject, std::size_t* work_budget) {
    for (const auto atom : prefix) {
        if (subject.empty() || !like_atom_matches(atom, take_validated_like_scalar(subject, work_budget))) {
            return false;
        }
    }
    return true;
}

/// Walk backward to each validated scalar boundary and remove the anchored tail in place.
bool like_suffix(std::span<const LikeScalar> suffix, std::string_view& subject, std::size_t* work_budget) {
    for (std::size_t end = suffix.size(); end != 0; --end) {
        if (subject.empty()) {
            return false;
        }
        // Subject validation established complete UTF-8 scalars, and prefix removal ends at a scalar.
        auto start = subject.size() - 1;
        while ((static_cast<unsigned char>(subject[start]) & 0xc0U) == 0x80U) {
            --start;
        }
        auto character = subject.substr(start);
        if (!like_atom_matches(suffix[end - 1], take_validated_like_scalar(character, work_budget))) {
            return false;
        }
        subject.remove_suffix(subject.size() - start);
    }
    return true;
}

/// Follow prefix failure links while charging each candidate comparison.
std::size_t like_literal_transition(std::span<const LikeScalar> pattern,
                                    std::span<const std::uint32_t> prefix, std::size_t matched,
                                    LikeScalar scalar, std::size_t* work_budget) {
    while (true) {
        charge_like(work_budget);
        if (pattern[matched] == scalar) {
            return matched + 1;
        }
        if (matched == 0) {
            return 0;
        }
        matched = prefix[matched - 1];
    }
}

/// Search by prefix transitions and skip proved ASCII rejection runs within the work bound.
bool find_like_literal(std::span<const LikeScalar> pattern, std::string_view& subject, bool ascii_subject,
                       std::size_t* work_budget) {
    charge_like(work_budget, pattern.size());
    std::array<std::uint32_t, kLikeInlineAtoms> small_prefix;
    std::vector<std::uint32_t> long_prefix;
    std::span<std::uint32_t> prefix = small_prefix;
    if (pattern.size() > small_prefix.size()) {
        long_prefix.resize(pattern.size());
        prefix = long_prefix;
    }
    prefix = prefix.first(pattern.size());
    prefix.front() = 0;
    std::size_t matched = 0;
    for (std::size_t index = 1; index < pattern.size(); ++index) {
        matched = like_literal_transition(pattern, prefix, matched, pattern[index], work_budget);
        prefix[index] = static_cast<std::uint32_t>(matched);
    }
    matched = 0;
    const bool skip_rejections = ascii_subject && pattern.front() < 0x80;
    const auto first = static_cast<char>(pattern.front() & 0x7fU);
    while (!subject.empty()) {
        if (skip_rejections && matched == 0 && subject.size() >= 16 && subject.front() != first) {
            const auto admitted = work_budget ? subject.substr(0, *work_budget / 2) : subject;
            const auto found = admitted.find(first);
            const auto rejected = found == std::string_view::npos ? admitted.size() : found;
            charge_like(work_budget, rejected * 2);
            subject.remove_prefix(rejected);
            if (subject.empty()) {
                return false;
            }
        }
        const auto scalar = take_validated_like_scalar(subject, work_budget);
        matched = like_literal_transition(pattern, prefix, matched, scalar, work_budget);
        if (matched == pattern.size()) {
            return true;
        }
    }
    return false;
}

struct LikeLiteralMask {
    LikeScalar scalar;
    std::uint32_t word;
    std::uint64_t bits;
};

/// Address a scalar-position bit inside its current mask word.
std::uint64_t like_bit(std::size_t index) noexcept {
    return std::uint64_t{1} << (index % kLikeWordBits);
}

/// Advance bit-parallel island state using ordered sparse literal masks and wildcard masks.
bool find_like_mixed(std::span<const LikeScalar> pattern, std::string_view& subject,
                     std::size_t* work_budget) {
    const auto words = (pattern.size() - 1) / kLikeWordBits + 1;
    charge_like(work_budget, pattern.size());
    charge_like(work_budget, words * 2);
    std::vector<std::uint64_t> wildcards(words);
    std::vector<std::uint64_t> state(words);
    std::vector<LikeLiteralMask> masks;
    masks.reserve(pattern.size());
    for (std::size_t index = 0; index < pattern.size(); ++index) {
        const auto word = index / kLikeWordBits;
        const auto scalar = pattern[index];
        if (scalar == kLikeOne) {
            wildcards[word] |= like_bit(index);
        } else {
            masks.push_back({scalar, static_cast<std::uint32_t>(word), like_bit(index)});
        }
    }
    std::ranges::sort(masks, [&](const LikeLiteralMask& left, const LikeLiteralMask& right) {
        charge_like(work_budget);
        return left.scalar == right.scalar ? left.word < right.word : left.scalar < right.scalar;
    });
    charge_like(work_budget, masks.size());
    std::size_t occupied = 0;
    for (const auto mask : masks) {
        if (occupied != 0 && masks[occupied - 1].scalar == mask.scalar &&
            masks[occupied - 1].word == mask.word) {
            masks[occupied - 1].bits |= mask.bits;
        } else {
            masks[occupied++] = mask;
        }
    }
    masks.resize(occupied);
    while (!subject.empty()) {
        const auto scalar = take_validated_like_scalar(subject, work_budget);
        auto literal = std::lower_bound(masks.begin(), masks.end(), scalar,
                                        [&](const LikeLiteralMask& mask, LikeScalar sought) {
                                            charge_like(work_budget);
                                            return mask.scalar < sought;
                                        });
        charge_like(work_budget, words);
        std::uint64_t carry = 1;
        for (std::size_t word = 0; word < words; ++word) {
            auto accepted = wildcards[word];
            if (literal != masks.end() && literal->scalar == scalar && literal->word == word) {
                accepted |= literal->bits;
                ++literal;
            }
            const auto prior = state[word];
            state[word] = ((prior << 1) | carry) & accepted;
            carry = prior >> (kLikeWordBits - 1);
        }
        if ((state.back() & like_bit(pattern.size() - 1)) != 0) {
            return true;
        }
    }
    return false;
}

/// Dispatch a middle island by wildcard composition after its byte-extent check.
bool find_like_island(std::span<const LikeScalar> island, std::string_view& subject, bool ascii_subject,
                      std::size_t* work_budget) {
    assert(!island.empty());
    if (island.size() > subject.size()) {
        // UTF-8 requires at least one byte per scalar.
        return false;
    }
    charge_like(work_budget, island.size());
    const auto ones = static_cast<std::size_t>(std::ranges::count(island, kLikeOne));
    if (ones == island.size()) {
        return like_prefix(island, subject, work_budget);
    }
    if (ones == 0) {
        return find_like_literal(island, subject, ascii_subject, work_budget);
    }
    return find_like_mixed(island, subject, work_budget);
}

/// Validate the full subject before consuming anchors and earliest matching middle islands.
bool match_like(std::span<const LikeScalar> atoms, std::string_view subject, std::size_t* work_budget,
                std::string_view predicate = "LIKE") {
    const bool ascii_subject = validate_like_subject(subject, work_budget, predicate);
    if (atoms.empty()) {
        return subject.empty();
    }
    charge_like(work_budget, atoms.size());
    const auto first = std::ranges::find(atoms, kLikeMany);
    if (!like_prefix(atoms.first(static_cast<std::size_t>(first - atoms.begin())), subject, work_budget)) {
        return false;
    }
    if (first == atoms.end()) {
        return subject.empty();
    }
    const auto last = std::find(atoms.rbegin(), atoms.rend(), kLikeMany).base();
    if (!like_suffix({last, atoms.end()}, subject, work_budget)) {
        return false;
    }
    auto start = first + 1;
    while (start != last) {
        const auto end = std::find(start, last, kLikeMany);
        if (!find_like_island({start, end}, subject, ascii_subject, work_budget)) {
            return false;
        }
        start = end + 1;
    }
    return true;
}

constexpr std::string_view kSimilarOperators = "[]()|^-+*?{";
constexpr std::size_t kMaxSimilarBytes = 1024;
using SimilarMask = std::uint64_t;
constexpr auto kSimilarPositions = std::numeric_limits<SimilarMask>::digits;
constexpr std::size_t kSimilarRanges = 64;
constexpr std::size_t kSimilarAsciiScalars = 0x80;
static_assert(kSimilarRanges <= std::numeric_limits<std::uint8_t>::max());

/// Check the syntax characters with meanings outside an unescaped LIKE pattern.
bool has_similar_operators(std::string_view pattern) noexcept {
    return pattern.find_first_of(kSimilarOperators) != std::string_view::npos;
}

bool similar_metacharacter(LikeScalar scalar) noexcept {
    return scalar == U'%' || scalar == U'_' ||
           (scalar < 0x80 && kSimilarOperators.find(static_cast<char>(scalar)) != std::string_view::npos);
}

struct SimilarFragment {
    SimilarMask first{};
    SimilarMask last{};
    bool nullable = true;
};

struct SimilarProgram {
    struct Range {
        LikeScalar lower{};
        LikeScalar upper{};
    };

    struct Position {
        SimilarMask follow{};
        LikeScalar atom{};
        std::uint8_t begin{};
        std::uint8_t exclude{};
        std::uint8_t end{};
    };

    SimilarFragment root;
    std::array<Position, kSimilarPositions> positions{};
    std::array<Range, kSimilarRanges> ranges{};
    std::array<SimilarMask, kSimilarAsciiScalars> ascii_literals{};
    SimilarMask wildcards{};
    SimilarMask enumerations{};

    bool contains(LikeScalar scalar, std::size_t first, std::size_t last, std::size_t* work_budget) const {
        for (auto index = first; index < last; ++index) {
            charge_like(work_budget);
            if (ranges[index].lower <= scalar && scalar <= ranges[index].upper) {
                return true;
            }
        }
        return false;
    }

    /// Validate every subject byte, then follow consuming positions only.
    bool matches(std::string_view subject, std::size_t* work_budget) const {
        static_cast<void>(validate_like_subject(subject, work_budget, "SIMILAR TO"));
        auto active = root.first;
        auto accepted = root.nullable;
        while (!subject.empty() && active != 0) {
            const auto scalar = take_validated_like_scalar(subject, work_budget);
            SimilarMask next = 0;
            if (scalar < ascii_literals.size() && !std::has_single_bit(active) &&
                (active & enumerations) == 0) {
                // Every active literal or wildcard costs one unit, including a failed match.
                charge_like(work_budget, static_cast<std::size_t>(std::popcount(active)));
                active &= ascii_literals[scalar] | wildcards;
                accepted = (active & root.last) != 0;
                while (active != 0) {
                    next |= positions[static_cast<std::size_t>(std::countr_zero(active))].follow;
                    active &= active - 1;
                }
                active = next;
                continue;
            }
            accepted = false;
            while (active != 0) {
                charge_like(work_budget);
                const auto index = static_cast<std::size_t>(std::countr_zero(active));
                const auto bit = SimilarMask{1} << index;
                active &= active - 1;
                const auto& position = positions[index];
                const auto match = position.atom == kLikeMany
                                       ? (position.begin == position.exclude ||
                                          contains(scalar, position.begin, position.exclude, work_budget)) &&
                                             !contains(scalar, position.exclude, position.end, work_budget)
                                       : like_atom_matches(position.atom, scalar);
                if (match) {
                    next |= position.follow;
                    accepted |= (root.last & bit) != 0;
                }
            }
            active = next;
        }
        return subject.empty() && accepted;
    }
};

/// Build follow masks while parsing, with one bit per consuming pattern position.
class SimilarCompiler {
  public:
    static SimilarProgram compile(std::string_view pattern, std::optional<LikeScalar> escape,
                                  std::size_t* work_budget) {
        SimilarCompiler compiler(pattern, escape, work_budget);
        compiler.advance();
        if (compiler.token_ != kEnd) {
            compiler.program_.root = compiler.alternatives(0);
            if (compiler.token_ != kEnd) {
                fail("invalid SIMILAR TO pattern");
            }
        }
        return compiler.program_;
    }

  private:
    static constexpr LikeScalar kEnd = kLikeMany + 1;
    static constexpr std::size_t kMaxGroups = 32;

    SimilarCompiler(std::string_view pattern, std::optional<LikeScalar> escape, std::size_t* work_budget)
        : pattern_(pattern), escape_(escape), work_budget_(work_budget) {}

    void advance() {
        literal_ = false;
        if (pattern_.empty()) {
            token_ = kEnd;
            return;
        }
        token_ = take_like_scalar(pattern_, work_budget_, "SIMILAR TO");
        if (escape_ && token_ == *escape_) {
            if (pattern_.empty()) {
                fail("SIMILAR TO pattern ends with its escape character");
            }
            token_ = take_like_scalar(pattern_, work_budget_, "SIMILAR TO");
            if (token_ != *escape_ && !similar_metacharacter(token_)) {
                fail("invalid SIMILAR TO escape use");
            }
            literal_ = true;
        } else {
            literal_ = !similar_metacharacter(token_);
        }
    }

    bool take(LikeScalar token) {
        if (literal_ || token_ != token) {
            return false;
        }
        advance();
        return true;
    }

    void require(LikeScalar token) {
        if (!take(token)) {
            fail("invalid SIMILAR TO pattern");
        }
    }

    void link(SimilarMask from, SimilarMask to) {
        while (from != 0) {
            charge_like(work_budget_);
            program_.positions[static_cast<std::size_t>(std::countr_zero(from))].follow |= to;
            from &= from - 1;
        }
    }

    SimilarFragment append(SimilarProgram::Position position) {
        if (position_count_ == program_.positions.size()) {
            fail("SIMILAR TO exceeds 64 pattern positions", ErrorCode::limit);
        }
        const auto bit = SimilarMask{1} << position_count_;
        program_.positions[position_count_++] = position;
        if (position.atom < program_.ascii_literals.size()) {
            program_.ascii_literals[position.atom] |= bit;
        } else if (position.atom == kLikeOne) {
            program_.wildcards |= bit;
        } else if (position.atom == kLikeMany) {
            program_.enumerations |= bit;
        }
        return {bit, bit, false};
    }

    void read_ranges() {
        if (!literal_) {
            reject_set_token();
        }
        do {
            const auto lower = token_;
            auto upper = lower;
            advance();
            if (take(U'-')) {
                if (!literal_) {
                    reject_set_token();
                }
                upper = token_;
                advance();
            }
            if (range_count_ == program_.ranges.size()) {
                fail("SIMILAR TO exceeds 64 character ranges", ErrorCode::limit);
            }
            program_.ranges[range_count_++] = {lower, upper};
        } while (literal_);
        if (token_ == U'[') {
            reject_set_token();
        }
    }

    [[noreturn]] void reject_set_token() const {
        if (token_ == U'[') {
            fail("SIMILAR TO named character sets are unsupported", ErrorCode::unsupported);
        }
        fail("invalid SIMILAR TO character set");
    }

    SimilarFragment primary(std::size_t depth) {
        if (literal_) {
            const auto atom = token_;
            advance();
            return append({.atom = atom});
        }
        if (take(U'(')) {
            if (depth == kMaxGroups) {
                fail("SIMILAR TO exceeds 32 nested groups", ErrorCode::limit);
            }
            const auto grouped = alternatives(depth + 1);
            require(U')');
            return grouped;
        }
        if (take(U'[')) {
            const auto begin = range_count_;
            auto exclude = begin;
            if (take(U'^')) {
                read_ranges();
            } else {
                read_ranges();
                exclude = range_count_;
                if (take(U'^')) {
                    read_ranges();
                }
            }
            require(U']');
            // read_ranges bounds each stored offset by the compile-time range cap.
            return append({.atom = kLikeMany,
                           .begin = static_cast<std::uint8_t>(begin),
                           .exclude = static_cast<std::uint8_t>(exclude),
                           .end = static_cast<std::uint8_t>(range_count_)});
        }
        if (take(U'%')) {
            const auto any = append({.atom = kLikeOne});
            link(any.last, any.first);
            return {any.first, any.last, true};
        }
        if (take(U'_')) {
            return append({.atom = kLikeOne});
        }
        if (token_ == U'{') {
            fail("SIMILAR TO brace quantifiers are unsupported", ErrorCode::unsupported);
        }
        fail("invalid SIMILAR TO pattern");
    }

    SimilarFragment factor(std::size_t depth) {
        auto fragment = primary(depth);
        if (take(U'*')) {
            link(fragment.last, fragment.first);
            fragment.nullable = true;
        } else if (take(U'+')) {
            link(fragment.last, fragment.first);
        } else if (take(U'?')) {
            fragment.nullable = true;
        }
        return fragment;
    }

    SimilarFragment term(std::size_t depth) {
        auto left = factor(depth);
        while (literal_ || (token_ != kEnd && token_ != U'|' && token_ != U')')) {
            const auto right = factor(depth);
            link(left.last, right.first);
            left = {left.first | (left.nullable ? right.first : 0),
                    right.last | (right.nullable ? left.last : 0), left.nullable && right.nullable};
        }
        return left;
    }

    SimilarFragment alternatives(std::size_t depth) {
        auto left = term(depth);
        while (take(U'|')) {
            const auto right = term(depth);
            left = {left.first | right.first, left.last | right.last, left.nullable || right.nullable};
        }
        return left;
    }

    std::string_view pattern_;
    std::optional<LikeScalar> escape_;
    std::size_t* work_budget_;
    LikeScalar token_ = kEnd;
    bool literal_ = false;
    std::size_t position_count_{};
    std::size_t range_count_{};
    SimilarProgram program_;
};

/// Decode exactly one optional escape scalar before examining the pattern.
std::optional<LikeScalar> decode_text_escape(const std::string* escape, std::size_t* work_budget,
                                             std::string_view predicate) {
    if (!escape) {
        return std::nullopt;
    }
    std::string_view characters = *escape;
    if (!characters.empty()) {
        const auto scalar = take_like_scalar(characters, work_budget, predicate);
        if (characters.empty()) {
            return scalar;
        }
    }
    fail(std::string(predicate) + " ESCAPE requires exactly one character");
}

/// Validate escape and pattern before the subject, reusing LIKE for equivalent syntax.
Value evaluate_text_pattern(std::string_view operation, const Value& subject_value,
                            const Value& pattern_value, const Value* escape_value, std::size_t* work_budget) {
    const auto* subject = std::get_if<std::string>(&subject_value);
    const auto* pattern = std::get_if<std::string>(&pattern_value);
    const auto* escape_text = escape_value ? std::get_if<std::string>(escape_value) : nullptr;
    if (!subject || !pattern || (escape_value && !escape_text)) {
        return std::monostate{};
    }
    const bool similar = operation.ends_with("similar to");
    const auto predicate = similar ? "SIMILAR TO" : "LIKE";
    const bool negated = operation.starts_with("not ");
    const auto escape = decode_text_escape(escape_text, work_budget, predicate);
    if (similar) {
        if (pattern->size() > kMaxSimilarBytes) {
            fail("SIMILAR TO exceeds 1024 pattern bytes", ErrorCode::limit);
        }
        if (escape || has_similar_operators(*pattern)) {
            return SimilarCompiler::compile(*pattern, escape, work_budget).matches(*subject, work_budget) !=
                   negated;
        }
    }
    std::array<LikeScalar, kLikeInlineAtoms> small_atoms;
    std::vector<LikeScalar> long_atoms;
    std::span<const LikeScalar> atoms;
    if (pattern->size() <= small_atoms.size()) {
        std::size_t count = 0;
        decode_like_pattern(
            *pattern, escape, work_budget, [&](LikeScalar atom) { small_atoms[count++] = atom; }, predicate);
        atoms = std::span(small_atoms).first(count);
    } else {
        decode_like_pattern(
            *pattern, escape, work_budget, [&](LikeScalar atom) { long_atoms.push_back(atom); }, predicate);
        atoms = long_atoms;
    }
    return match_like(atoms, *subject, work_budget, predicate) != negated;
}

enum class TextWhereMode { comparison, like, similar_like, similar_automaton };

struct BoundTextWhere {
    std::size_t column;
    const std::string& constant;
    TextWhereMode mode;
    bool negated;
    const std::string* escape;
    std::array<LikeScalar, kLikeInlineAtoms> atoms{};
    std::size_t count = 0;
    std::unique_ptr<SimilarProgram> automaton{};
    std::optional<std::size_t> preparation_work{};

    /// Skip string work for NULL subjects and cache each successful constant preparation.
    [[nodiscard]] bool matches(const Evaluation& evaluation) {
        // Charge the original root and leaf visits before inspecting the bound subject.
        auto& work = *evaluation.work_budget;
        consume_work(work, escape ? 4 : 3);
        Value scratch;
        const auto* subject =
            std::get_if<std::string>(&evaluation.rows->value(evaluation.row, column, scratch));
        if (!subject) {
            return false;
        }
        if (mode == TextWhereMode::comparison) {
            consume_work(work, text_comparison_units(*subject, constant));
            return (*subject == constant) != negated;
        }
        const auto predicate = mode == TextWhereMode::like ? "LIKE" : "SIMILAR TO";
        if (preparation_work) {
            consume_work(work, *preparation_work);
        } else {
            const auto before = work;
            const auto scalar = decode_text_escape(escape, &work, predicate);
            if (mode == TextWhereMode::similar_automaton) {
                automaton =
                    std::make_unique<SimilarProgram>(SimilarCompiler::compile(constant, scalar, &work));
            } else {
                decode_like_pattern(
                    constant, scalar, &work, [&](LikeScalar atom) { atoms[count++] = atom; }, predicate);
            }
            preparation_work = before - work;
        }
        const auto matched = automaton
                                 ? automaton->matches(*subject, &work)
                                 : match_like(std::span(atoms).first(count), *subject, &work, predicate);
        return matched != negated;
    }
};

/// Borrow SQL literals and available arguments through their existing owners.
const Value* borrow_constant_operand(const sql::Expression& constant,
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

// Ordinary predicate binding has already checked the column, parameter and operand types.
[[nodiscard]] std::optional<BoundTextWhere> bind_text_where(const Table& table, const sql::Expr& predicate,
                                                            std::span<const Value> parameters) {
    using Kind = sql::Expression::Kind;
    if (!predicate || predicate->children.size() < 2) {
        return std::nullopt;
    }
    const bool like = predicate->kind == Kind::like;
    const auto& name = predicate->name;
    const bool not_equal = name == "<>" || name == "!=";
    if (!like && (predicate->kind != Kind::binary || (name != "=" && !not_equal))) {
        return std::nullopt;
    }
    const std::string* escape = nullptr;
    if (predicate->children.size() != 2) {
        if (!like || predicate->children.size() != 3) {
            return std::nullopt;
        }
        escape = std::get_if<std::string>(borrow_constant_operand(*predicate->children[2], parameters));
        if (!escape) {
            return std::nullopt;
        }
    }
    const auto& left = *predicate->children[0];
    const auto& right = *predicate->children[1];
    const bool reversed = !like && left.kind != Kind::column;
    const auto& column = reversed ? right : left;
    const auto& constant = reversed ? left : right;
    if (column.kind != Kind::column) {
        return std::nullopt;
    }
    const auto* text = std::get_if<std::string>(borrow_constant_operand(constant, parameters));
    if (!text) {
        return std::nullopt;
    }
    auto mode = like ? TextWhereMode::like : TextWhereMode::comparison;
    if (like && name.ends_with("similar to")) {
        if (text->size() > kMaxSimilarBytes) {
            return std::nullopt;
        }
        mode = escape || has_similar_operators(*text) ? TextWhereMode::similar_automaton
                                                      : TextWhereMode::similar_like;
    }
    if ((mode == TextWhereMode::like || mode == TextWhereMode::similar_like) &&
        text->size() > kLikeInlineAtoms) {
        return std::nullopt;
    }
    return BoundTextWhere{find_column(table, column.name), *text, mode,
                          like ? name.starts_with("not ") : not_equal, escape};
}

/// Reduce both ordering signs under the ordinary and symmetric NULL rules.
Value evaluate_between_order(std::string_view operation, std::optional<int> first, std::optional<int> last) {
    const bool negated = operation.starts_with("not ");
    const bool ordered_outside = (first && *first < 0) || (last && *last > 0);
    if (operation.ends_with(" symmetric")) {
        if (!first || !last) {
            return std::monostate{};
        }
        const bool reversed_inside = *last >= 0 && *first <= 0;
        return (!ordered_outside || reversed_inside) != negated;
    }
    if (ordered_outside) {
        return negated;
    }
    return first && last ? Value{!negated} : Value{};
}

/// Compare an admitted scalar to the lower bound before the upper bound.
Value evaluate_between(std::string_view operation, const Value& value, const Value& lower, const Value& upper,
                       std::size_t* work_budget) {
    if (std::holds_alternative<std::monostate>(value)) {
        return std::monostate{};
    }
    const auto compare_bound = [&](const Value& bound) -> std::optional<int> {
        if (std::holds_alternative<std::monostate>(bound)) {
            return std::nullopt;
        }
        return compare_expression_operands(value, bound, work_budget);
    };
    const auto first = compare_bound(lower);
    const auto last = compare_bound(upper);
    return evaluate_between_order(operation, first, last);
}

/// Share the active statement budget across recursive evaluation contexts.
void consume_work(const Evaluation& context, std::size_t units = 1) {
    if (context.work_budget) {
        consume_work(*context.work_budget, units);
    }
}

/// Bound the cumulative cost of owning TEXT while a lateral invocation is active.
void charge_dependent_text_copy(const Value& value, const Evaluation& context) {
    if (context.bindings && context.bindings->correlation_rows) {
        if (const auto* text = std::get_if<std::string>(&value)) {
            consume_work(context, text->size() / kTextBytesPerWorkUnit);
        }
    }
}

/// Charge the node visit before applying the expression nesting guard.
const sql::Expression& checked_expression(const sql::Expr& expression, const Evaluation& context,
                                          std::size_t depth) {
    consume_work(context);
    if (depth >= kMaxExpressionDepth) {
        fail("expression nesting exceeds 128", ErrorCode::limit);
    }
    return *expression;
}

/// Borrow literal, parameter and row cells where their owners outlive the visit.
const Value* borrow_leaf(const sql::Expression& node, const Evaluation& context, Value& scratch) {
    using Kind = sql::Expression::Kind;
    if (node.kind == Kind::literal) {
        return &node.literal;
    }
    if (node.kind == Kind::subquery && node.name == "scalar") {
        const auto& rows = *demand_subquery(node, *context.bindings->subqueries).rows;
        // The parsed NULL and the completed statement-local result both outlive this operand.
        return rows.empty() ? &node.literal : &rows.front().values.front();
    }
    if (node.kind == Kind::parameter) {
        return &context.parameters[node.parameter_index];
    }
    if (node.kind == Kind::correlated_column) {
        return &correlated_value(*context.bindings, node.parameter_index, scratch);
    }
    if (node.kind == Kind::column) {
        if (context.join_pair && context.table) {
            // Only the statement-private joined expression carries this bound column ordinal.
            return &context.join_pair->value(node.parameter_index, scratch);
        }
        if (!context.rows || context.row == kNoRow || !context.table) {
            fail("column expression has no row context");
        }
        return &context.rows->value(context.row, find_column(*context.table, node.name), scratch);
    }
    return nullptr;
}

Value evaluate_node(const sql::Expression& node, const Evaluation& context, std::size_t depth);
Value evaluate(const sql::Expr& expression, const Evaluation& context, std::size_t depth = 0);
const sql::Expr& select_case_result(const sql::Expression& node, const Evaluation& context,
                                    std::size_t depth);

/// Borrow a leaf or place a computed operand in caller-owned scratch.
const Value& evaluate_operand(const sql::Expr& expression, const Evaluation& context, std::size_t depth,
                              Value& temporary) {
    const auto& node = checked_expression(expression, context, depth);
    if (const auto* leaf = borrow_leaf(node, context, temporary)) {
        return *leaf;
    }
    if (case_expression(node.kind)) {
        const auto& result = select_case_result(node, context, depth);
        if (!context.retained_row_text) {
            return evaluate_operand(result, context, depth + 1, temporary);
        }
        // Active row predicates retain and budget a computed CASE component.
        temporary = evaluate(result, context, depth + 1);
    } else {
        temporary = evaluate_node(node, context, depth);
    }
    return temporary;
}

/// Return an owning scalar while sharing the checked leaf and node paths.
Value evaluate(const sql::Expr& expression, const Evaluation& context, std::size_t depth) {
    const auto& node = checked_expression(expression, context, depth);
    Value scratch;
    if (const auto* leaf = borrow_leaf(node, context, scratch)) {
        if (leaf == &scratch) {
            return scratch;
        }
        charge_dependent_text_copy(*leaf, context);
        return *leaf;
    }
    if (case_expression(node.kind)) {
        return evaluate(select_case_result(node, context, depth), context, depth + 1);
    }
    return evaluate_node(node, context, depth);
}

/// Select the first matching branch without taking ownership of its result.
const sql::Expr& select_case_result(const sql::Expression& node, const Evaluation& context,
                                    std::size_t depth) {
    Value operand_storage;
    const auto* operand = node.kind == sql::Expression::Kind::simple_case
                              ? &evaluate_operand(node.children.front(), context, depth + 1, operand_storage)
                              : nullptr;
    const auto fallback = node.children.size() - 1;
    for (auto index = static_cast<std::size_t>(operand != nullptr); index < fallback; index += 2) {
        Value condition_storage;
        const auto& condition = evaluate_operand(node.children[index], context, depth + 1, condition_storage);
        if (std::holds_alternative<std::monostate>(condition)) {
            continue;
        }
        const auto matched =
            operand ? !std::holds_alternative<std::monostate>(*operand) &&
                          compare_expression_operands(*operand, condition, context.work_budget) == 0
                    : std::get<bool>(condition);
        if (matched) {
            return node.children[index + 1];
        }
    }
    return node.children.back();
}

/// Apply an admitted ordinary comparison to a determined scalar or row ordering.
bool relation_matches(std::string_view operation, int ordering) noexcept {
    if (operation == "=") {
        return ordering == 0;
    }
    if (operation == "!=" || operation == "<>") {
        return ordering != 0;
    }
    if (operation == "<") {
        return ordering < 0;
    }
    if (operation == "<=") {
        return ordering <= 0;
    }
    if (operation == ">") {
        return ordering > 0;
    }
    return ordering >= 0;
}

struct RowPredicateField {
    Value temporary;
    const Value* value{};
};

/// Keep borrowed fields and bound computed TEXT across eager row evaluation.
class RowPredicateStorage {
  public:
    RowPredicateStorage(std::size_t degree, std::size_t& text_allowance)
        : wide_(degree > kInlineRowDegree ? degree : 0),
          fields_(wide_.empty() ? std::span(inline_).first(degree) : std::span(wide_)),
          text_allowance_(text_allowance) {}

    RowPredicateStorage(const RowPredicateStorage&) = delete;
    RowPredicateStorage& operator=(const RowPredicateStorage&) = delete;

    ~RowPredicateStorage() {
        text_allowance_ += retained_text_;
    }

    /// Resolve a new row in source order using the same slots for list candidates.
    std::span<const RowPredicateField> resolve(const sql::Expr& expression, const Evaluation& context,
                                               std::size_t depth) {
        if (retained_text_ != 0) {
            for (auto& field : fields_) {
                field.temporary = std::monostate{};
            }
            text_allowance_ += std::exchange(retained_text_, 0);
        }
        const auto& row = checked_expression(expression, context, depth);
        for (std::size_t index = 0; index < fields_.size(); ++index) {
            auto& field = fields_[index];
            field.value = &evaluate_operand(row.children[index], context, depth + 1, field.temporary);
            if (field.value == &field.temporary) {
                if (const auto* text = std::get_if<std::string>(field.value)) {
                    if (text->size() > text_allowance_) {
                        fail("row predicate exceeds 64 MiB retained TEXT limit", ErrorCode::limit);
                    }
                    text_allowance_ -= text->size();
                    retained_text_ += text->size();
                }
            }
        }
        return fields_;
    }

  private:
    std::array<RowPredicateField, kInlineRowDegree> inline_;
    std::vector<RowPredicateField> wide_;
    std::span<RowPredicateField> fields_;
    std::size_t& text_allowance_;
    std::size_t retained_text_ = 0;
};

/// Compare an eager pair with SQL NULL semantics and the scalar TEXT work charge.
std::optional<int> compare_rows(std::span<const RowPredicateField> left,
                                std::span<const RowPredicateField> right, RowComparisonMode mode,
                                std::size_t* work_budget) {
    bool unknown = false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        const auto& lhs = *left[index].value;
        const auto& rhs = *right[index].value;
        const bool lhs_null = std::holds_alternative<std::monostate>(lhs);
        const bool rhs_null = std::holds_alternative<std::monostate>(rhs);
        if (lhs_null || rhs_null) {
            if (mode == RowComparisonMode::ordering) {
                return std::nullopt;
            }
            if (mode == RowComparisonMode::null_safe) {
                if (lhs_null != rhs_null) {
                    return 1;
                }
            } else {
                unknown = true;
            }
        } else if (const auto order = compare_expression_operands(lhs, rhs, work_budget); order != 0) {
            return order;
        }
    }
    return unknown ? std::nullopt : std::optional{0};
}

/// Fold determined comparisons and UNKNOWN while preserving later checked evaluations.
template <typename Compare>
    requires std::is_invocable_r_v<std::optional<int>, const Compare&, const sql::Expr&>
Value evaluate_quantified_array(const sql::Expression& node, const Compare& compare) {
    const bool universal = node.kind == sql::Expression::Kind::array_all;
    bool decisive = false;
    bool unknown = false;
    for (const auto& candidate : std::span(node.children).subspan(1)) {
        const auto order = compare(candidate);
        if (order) {
            decisive |= relation_matches(node.name, *order) != universal;
        } else {
            unknown = true;
        }
    }
    if (!decisive && unknown) {
        return Value{};
    }
    return universal != decisive;
}

/// Apply the bound row predicate after evaluating each participating field exactly once.
Value evaluate_row_predicate(const sql::Expression& node, const Evaluation& outer, std::size_t depth) {
    using Kind = sql::Expression::Kind;
    auto text_allowance = kMaxQueryBytes;
    auto context = outer;
    if (!context.retained_row_text) {
        context.retained_row_text = &text_allowance;
    }
    if (node.kind == Kind::binary && (node.name == "is" || node.name == "is not")) {
        const auto& row = checked_expression(node.children.front(), context, depth + 1);
        const bool want_null = node.name == "is";
        bool matches = true;
        for (const auto& field : row.children) {
            Value scratch;
            const auto& value = evaluate_operand(field, context, depth + 2, scratch);
            matches &= std::holds_alternative<std::monostate>(value) == want_null;
        }
        return matches;
    }
    const auto degree = node.children.front()->children.size();
    RowPredicateStorage tested(degree, *context.retained_row_text);
    const auto left = tested.resolve(node.children.front(), context, depth + 1);
    RowPredicateStorage candidate(degree, *context.retained_row_text);
    if (quantified_array(node.kind)) {
        const auto mode = row_comparison_mode(node.name);
        assert(mode);
        return evaluate_quantified_array(node, [&](const sql::Expr& expression) {
            const auto right = candidate.resolve(expression, context, depth + 1);
            return compare_rows(left, right, *mode, context.work_budget);
        });
    }
    if (node.kind == Kind::in_list) {
        bool matched = false;
        bool unknown = false;
        for (const auto& expression : std::span(node.children).subspan(1)) {
            const auto right = candidate.resolve(expression, context, depth + 1);
            const auto order = compare_rows(left, right, RowComparisonMode::equality, context.work_budget);
            matched |= order == 0;
            unknown |= !order;
        }
        if (!matched && unknown) {
            return std::monostate{};
        }
        return matched != (node.name == "not in");
    }
    const auto right = candidate.resolve(node.children[1], context, depth + 1);
    if (node.kind == Kind::between) {
        RowPredicateStorage upper(degree, *context.retained_row_text);
        const auto last = upper.resolve(node.children[2], context, depth + 1);
        const auto lower_order = compare_rows(left, right, RowComparisonMode::ordering, context.work_budget);
        const auto upper_order = compare_rows(left, last, RowComparisonMode::ordering, context.work_budget);
        return evaluate_between_order(node.name, lower_order, upper_order);
    }
    const auto mode = row_comparison_mode(node.name);
    assert(mode);
    const auto order = compare_rows(left, right, *mode, context.work_budget);
    if (!order) {
        return std::monostate{};
    }
    if (*mode == RowComparisonMode::null_safe) {
        return (*order != 0) == (node.name == "is distinct from");
    }
    return relation_matches(node.name, *order);
}

/// Count a range across column and row layouts without changing logical row positions.
template <typename Matches>
    requires std::is_nothrow_invocable_r_v<bool, const Matches&, const Value&>
std::size_t count_matching_rows(const InputRows& input, std::size_t column, WorkRange rows,
                                const Matches& matches) noexcept {
    const auto base_rows = input.base_size();
    const auto base_end = std::min(rows.end, base_rows);
    std::size_t count = 0;
    if (rows.begin < base_end) {
        const auto integers = input.base->bigint_cells(column);
        if (integers.empty()) {
            const auto cells =
                std::span(input.base->columns[column]).subspan(rows.begin, base_end - rows.begin);
            for (const auto& cell : cells) {
                count += matches(cell);
            }
        } else {
            Value scratch;
            for (const auto integer : integers.subspan(rows.begin, base_end - rows.begin)) {
                scratch = integer;
                count += matches(scratch);
            }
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

/// Admit only ranges large enough for the configured multiworker scan threshold.
bool admits_parallel_scan(const DatabaseState* workers, std::size_t size) noexcept {
    return workers && workers->max_workers > 1 && size > 1 &&
           size >= workers->parallel_thresholds.select_scan_min_rows;
}

/// Partition private work into bounded ranges and acknowledge the completed batch.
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

/// Reduce initialized private subtotals after completion or replay the serial range.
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

/// Translate task-relative ranges back to the admitted column interval.
template <typename Matches>
    requires std::is_nothrow_invocable_r_v<bool, const Matches&, const Value&>
std::size_t count_column(const InputRows& input, std::size_t column, WorkRange rows, DatabaseState* workers,
                         const Matches& matches) {
    return reduce_select_count(workers, rows.end - rows.begin, [&](WorkRange range) noexcept {
        return count_matching_rows(input, column, {rows.begin + range.begin, rows.begin + range.end},
                                   matches);
    });
}

/// Charge the whole group before using nullability or scanning borrowed members.
std::int64_t count_direct_column(const sql::Expression& operand, const Evaluation& context) {
    constexpr std::size_t kWorkPerRow = 2;
    static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / kWorkPerRow);
    static_assert(std::in_range<std::int64_t>(kMaxRows));
    if (context.work_budget) {
        consume_work(*context.work_budget, context.group->count * kWorkPerRow);
    }
    const auto column = find_column(*context.table, operand.name);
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

/// Prove every signed prefix fits before using the stored modular subtotal.
std::optional<Value> sum_complete_bigint_column(const BigintColumnBounds& bounds, std::size_t rows,
                                                std::size_t* work_budget) {
    static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / kSumWorkPerRow);
    static_assert(std::in_range<std::int64_t>(kMaxRows));
    assert(rows != 0 && rows <= kMaxRows);
    const auto count = static_cast<std::int64_t>(rows);
    // Both extrema bound every ordered prefix, with NULLs contributing zero.
    if (bounds.has_value && (bounds.minimum < std::numeric_limits<std::int64_t>::min() / count ||
                             bounds.maximum > std::numeric_limits<std::int64_t>::max() / count)) {
        return std::nullopt;
    }
    if (work_budget) {
        consume_work(*work_budget, rows * kSumWorkPerRow);
    }
    return bounds.has_value ? Value{std::bit_cast<std::int64_t>(bounds.modular_sum)} : Value{};
}

/// Accumulate packed blocks after a prefix bound or replay checked rows in order.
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

/// Fold a typed group in encounter order with the ordinary per-cell work and overflow checks.
template <typename Read>
    requires std::invocable<const Read&, std::size_t> &&
             std::same_as<std::invoke_result_t<const Read&, std::size_t>, std::int64_t>
std::int64_t sum_bigint_members(const GroupRows& group, std::size_t* work_budget, const Read& read) {
    std::int64_t total = 0;
    for (std::size_t position = 0; position < group.count; ++position) {
        // The aggregate visit and its bound column expression each charge one unit.
        if (work_budget) {
            consume_work(*work_budget, kSumWorkPerRow);
        }
        total = checked_add(total, read(group.row(position)));
    }
    return total;
}

/// Use contiguous one- or two-column blocks and preserve charged member order otherwise.
std::int64_t sum_packed_bigint_delta(const DeltaRows& delta, const GroupRows& group, std::size_t width,
                                     std::size_t column, std::size_t* work_budget) {
    if (group.members.empty()) {
        if (width == 1) {
            return sum_bigint_blocks<1>(delta, group.count, column, work_budget);
        }
        if (width == 2) {
            return sum_bigint_blocks<2>(delta, group.count, column, work_budget);
        }
    }
    return sum_bigint_members(group, work_budget,
                              [&](std::size_t row) { return delta.bigints_at(row)[column]; });
}

struct PeriodCoordinates {
    std::optional<std::int64_t> start;
    std::optional<std::int64_t> end;
};

/// Use the exact datetime axis shared with checked temporal arithmetic.
std::optional<std::int64_t> datetime_coordinate(const Value& value) {
    const auto type = value_type(value);
    if (type == Type::null) {
        return std::nullopt;
    }
    return temporal_arithmetic_detail::coordinate(sql_type(type), value);
}

/// Put the known earlier endpoint first and keep missing ends unknown.
PeriodCoordinates normalize_period(PeriodCoordinates period) noexcept {
    if (!period.start || (period.end && *period.end < *period.start)) {
        std::swap(period.start, period.end);
    }
    return period;
}

/// Obtain the end coordinate, adding an interval through checked arithmetic.
PeriodCoordinates overlap_period(const Value& first, const Value& last) {
    PeriodCoordinates period{datetime_coordinate(first), std::nullopt};
    const auto last_type = value_type(last);
    if (interval(last_type)) {
        if (period.start) {
            const auto end = checked_result(
                temporal_arithmetic(sql_type(value_type(first)), first, sql_type(last_type), last, '+'));
            period.end = datetime_coordinate(end);
        }
    } else {
        period.end = datetime_coordinate(last);
    }
    return normalize_period(period);
}

/// Decide overlap from the later start and the earlier end, preserving unknown bounds.
std::optional<bool> compare_periods(PeriodCoordinates left, PeriodCoordinates right) noexcept {
    if (!left.start || !right.start) {
        return std::nullopt;
    }
    const auto order = *left.start <=> *right.start;
    if (order == 0) {
        return left.end && right.end ? std::optional{true} : std::nullopt;
    }
    if (order > 0) {
        std::swap(left, right);
    }
    if (!left.end) {
        return std::nullopt;
    }
    if (*right.start < *left.end) {
        return true;
    }
    return right.end ? std::optional{false} : std::nullopt;
}

/// Evaluate each source field once before computing derived interval ends.
Value evaluate_overlaps(const sql::Expression& node, const Evaluation& context, std::size_t depth) {
    std::array<Value, 4> scratch;
    std::array<const Value*, 4> fields;
    std::size_t next = 0;
    for (const auto& pair : node.children) {
        const auto& tuple = checked_expression(pair, context, depth + 1);
        for (const auto& field : tuple.children) {
            fields[next] = &evaluate_operand(field, context, depth + 2, scratch[next]);
            ++next;
        }
    }
    const auto left = overlap_period(*fields[0], *fields[1]);
    const auto right = overlap_period(*fields[2], *fields[3]);
    const auto overlap = compare_periods(left, right);
    return overlap ? Value{*overlap} : Value{};
}

/// Evaluate scalar branches in source order and borrow eligible operands.
Value evaluate_node(const sql::Expression& node, const Evaluation& context, std::size_t depth) {
    using Kind = sql::Expression::Kind;
    if (node.kind == Kind::subquery) {
        Value temporary;
        const auto* operand = node.children.empty()
                                  ? nullptr
                                  : &evaluate_operand(node.children.front(), context, depth + 1, temporary);
        const auto& entry = demand_subquery(node, *context.bindings->subqueries);
        const auto& rows = *entry.rows;
        if (entry.description.exists) {
            return !rows.empty();
        }
        const bool negated = node.name == "not in";
        if (rows.empty() && !entry.has_null) {
            return negated;
        }
        if (std::holds_alternative<std::monostate>(*operand)) {
            return {};
        }
        const auto compare_key = [&](const Row& row, const Value& value) {
            consume_work(context);
            return compare_expression_operands(row.values.front(), value, context.work_budget);
        };
        const auto match =
            std::lower_bound(rows.begin(), rows.end(), *operand,
                             [&](const Row& row, const Value& value) { return compare_key(row, value) < 0; });
        if (match != rows.end() && compare_key(*match, *operand) == 0) {
            return !negated;
        }
        return entry.has_null ? Value{} : Value{negated};
    }
    if (node.kind == Kind::ranking_window) {
        if (!context.bindings || !context.bindings->ranking || context.window_row == kNoRow) {
            fail("window function has no window context", ErrorCode::execution);
        }
        const auto& plan = *context.bindings->ranking;
        return plan.values[plan.slots.at(&node)][context.window_row];
    }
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
            context.group->count != 0 && context.rows) {
            const auto& input = *context.rows;
            const auto& group = *context.group;
            const bool packed_delta = input.base_size() == 0 && input.delta && input.delta->stores_bigints();
            const auto* base_only = input.delta_size() == 0 ? input.base : nullptr;
            if (packed_delta || base_only) {
                const auto column = find_column(*context.table, operand.name);
                if (packed_delta) {
                    return sum_packed_bigint_delta(*input.delta, group, context.table->columns.size(), column,
                                                   context.work_budget);
                }
                if (!base_only->bigint_bounds.empty() && group.members.empty() &&
                    group.count == input.base_size() &&
                    context.table->columns[column].type == SqlType::bigint) {
                    if (const auto total = sum_complete_bigint_column(base_only->bigint_bounds[column],
                                                                      group.count, context.work_budget)) {
                        return *total;
                    }
                }
                if (const auto integers = base_only->bigint_cells(column); !integers.empty()) {
                    return sum_bigint_members(group, context.work_budget,
                                              [&](std::size_t row) { return integers[row]; });
                }
            }
        }
        const bool minimum = node.name == "min";
        const bool extrema = minimum || node.name == "max";
        std::int64_t count = 0;
        Value total;
        const Value* extremum = nullptr;
        for (std::size_t position = 0; position < context.group->count; ++position) {
            consume_work(context);
            const auto row = context.group->row(position);
            const Evaluation member{
                context.table,       context.rows, context.parameters, nullptr,
                context.work_budget, row,          context.bindings,   context.retained_row_text};
            Value temporary;
            const auto& value = evaluate_operand(node.children[0], member, depth + 1, temporary);
            if (std::holds_alternative<std::monostate>(value)) {
                continue;
            }
            if (extrema) {
                if (extremum) {
                    const auto order = compare_expression_operands(value, *extremum, context.work_budget);
                    if (minimum ? order >= 0 : order <= 0) {
                        continue;
                    }
                }
                // Input cells, literals and parameters outlive this group. Keep computed or packed
                // scratch values in the local owner before the temporary expires.
                if (&value == &temporary) {
                    total = std::move(temporary);
                    extremum = &total;
                } else {
                    extremum = &value;
                }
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
        if (node.name == "count") {
            return count;
        }
        if (extremum && extremum != &total) {
            charge_dependent_text_copy(*extremum, context);
            return *extremum;
        }
        return total;
    }
    if (node.kind == Kind::overlaps) {
        return evaluate_overlaps(node, context, depth);
    }
    if ((node.kind == Kind::binary || node.kind == Kind::between || node.kind == Kind::in_list ||
         quantified_array(node.kind)) &&
        row_constructor(node.children.front())) {
        return evaluate_row_predicate(node, context, depth);
    }
    Value left_temporary;
    const auto& left = evaluate_operand(node.children[0], context, depth + 1, left_temporary);
    if (node.kind == Kind::truth_test) {
        return (left == node.literal) != (node.name == "is not");
    }
    const bool left_null = std::holds_alternative<std::monostate>(left);
    if (node.kind == Kind::json_test || node.kind == Kind::json_exists) {
        if (left_null) {
            return Value{};
        }
        const auto& text = std::get<std::string>(left);
        consume_work(context, text.size());
        if (node.kind == Kind::json_exists) {
            assert(context.bindings);
            const auto path = context.bindings->json_paths.find(&node);
            if (path == context.bindings->json_paths.end()) {
                fail("missing bound JSON_EXISTS path", ErrorCode::execution);
            }
            return checked_result(inspect_json(text, path->second)).exists;
        }
        const auto shape = checked_result(inspect_json(text, {})).shape;
        const bool matches = shape != JsonShape::invalid &&
                             (node.name == "value" || (node.name == "array" && shape == JsonShape::array) ||
                              (node.name == "object" && shape == JsonShape::object) ||
                              (node.name == "scalar" && shape == JsonShape::scalar));
        return matches != std::get<bool>(node.literal);
    }
    if (quantified_array(node.kind)) {
        return evaluate_quantified_array(node, [&](const sql::Expr& candidate) -> std::optional<int> {
            Value scratch;
            const auto& value = evaluate_operand(candidate, context, depth + 1, scratch);
            if (left_null || std::holds_alternative<std::monostate>(value)) {
                return std::nullopt;
            }
            return compare_expression_operands(left, value, context.work_budget);
        });
    }
    if (node.kind == Kind::in_list) {
        bool matched = false;
        bool unknown = left_null;
        for (const auto& candidate : std::span{node.children}.subspan(1)) {
            Value scratch;
            const auto& value = evaluate_operand(candidate, context, depth + 1, scratch);
            const bool candidate_null = std::holds_alternative<std::monostate>(value);
            unknown |= candidate_null;
            if (!left_null && !candidate_null) {
                // Every source expression and its logical comparison retain their checked work.
                matched |= compare_expression_operands(left, value, context.work_budget) == 0;
            }
        }
        if (!matched && unknown) {
            return std::monostate{};
        }
        return matched != (node.name == "not in");
    }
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
    if (node.kind == Kind::between) {
        Value upper_temporary;
        const auto& upper = evaluate_operand(node.children[2], context, depth + 1, upper_temporary);
        return evaluate_between(node.name, left, right, upper, context.work_budget);
    }
    if (node.kind == Kind::like) {
        Value escape_temporary;
        const Value* escape = node.children.size() == 3
                                  ? &evaluate_operand(node.children[2], context, depth + 1, escape_temporary)
                                  : nullptr;
        return evaluate_text_pattern(node.name, left, right, escape, context.work_budget);
    }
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
    if (node.name == "is distinct from" || node.name == "is not distinct from") {
        const bool distinct =
            left_null != right_null ||
            (!left_null && compare_expression_operands(left, right, context.work_budget) != 0);
        return distinct == (node.name == "is distinct from");
    }
    if (left_null || right_null) {
        return std::monostate{};
    }
    if (node.kind == Kind::fulltext_match) {
        return fulltext_match(std::get<std::string>(left), std::get<std::string>(right), context.work_budget);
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
    return relation_matches(node.name, compare_expression_operands(left, right, context.work_budget));
}

enum class PredicateContext { where, having, join_on };

/// Choose the predicate's aggregate permission before checking its Boolean domain.
void bind_predicate(const sql::Expr& predicate, const Table& table, std::span<const Value> parameters,
                    std::size_t& parameter_count, ExpressionBindings& bindings,
                    PredicateContext context = PredicateContext::where) {
    const bool grouped = context == PredicateContext::having;
    if (predicate && !nullable_boolean(bind_expression(predicate, &table, parameters, parameter_count,
                                                       bindings, grouped))) {
        if (context == PredicateContext::join_on) {
            fail("JOIN ON requires a BOOLEAN expression");
        }
        fail(grouped ? "HAVING requires a BOOLEAN expression" : "WHERE requires a BOOLEAN expression");
    }
}

/// Treat only TRUE as selected and use an absent predicate as the identity.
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

    /// Count the original node visits for presence tests and binary comparisons.
    [[nodiscard]] std::size_t work() const noexcept {
        return match == BigintMatch::is_null || match == BigintMatch::present ? 2 : kComparisonPredicateWork;
    }
};

/// Check the row-count product before charging the bound predicate.
void consume_bigint_predicate_work(std::size_t& budget, std::size_t rows, const BoundBigintWhere& where) {
    const auto work = core::checked_multiply(rows, where.work());
    if (!work) {
        throw ExecutionFailure{work.error()};
    }
    consume_work(budget, *work);
}

/// Reverse directional comparisons when the column appears on the right operand.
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
[[nodiscard]] std::optional<BoundBigintWhere>
bind_bigint_where(const Table& table, const sql::Expr& predicate, std::span<const Value> parameters,
                  const ExpressionBindings* bindings = nullptr) {
    using Kind = sql::Expression::Kind;
    if (!predicate || predicate->kind != Kind::binary) {
        return std::nullopt;
    }
    const auto& left = *predicate->children[0];
    const auto& right = *predicate->children[1];
    const bool reversed = left.kind != Kind::column;
    const auto& column = reversed ? right : left;
    const auto& constant = reversed ? left : right;
    const bool captured = constant.kind == Kind::correlated_column && bindings;
    if (column.kind != Kind::column ||
        (!captured && constant.kind != Kind::literal && constant.kind != Kind::parameter)) {
        return std::nullopt;
    }
    const auto index = find_column(table, column.name);
    if (table.columns[index].type != SqlType::bigint) {
        return std::nullopt;
    }
    Value scratch;
    const auto& value = captured ? correlated_value(*bindings, constant.parameter_index, scratch)
                        : constant.kind == Kind::literal ? constant.literal
                                                         : parameters[constant.parameter_index];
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

/// Skip the base only where its bounds and nullability rule out every match.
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

/// Build a typed row predicate or settle the known-empty branch.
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

/// Count signed comparisons directly on admitted contiguous packed blocks.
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

/// Read nullable variant cells and apply the chosen signed comparison to present integers.
template <typename Compare>
    requires std::predicate<Compare, std::int64_t, std::int64_t>
std::size_t count_base_bigints(std::span<const Value> cells, std::int64_t key) noexcept {
    constexpr Compare compare;
    std::size_t count = 0;
    for (const auto& cell : cells) {
        if (const auto* integer = std::get_if<std::int64_t>(&cell)) {
            count += compare(*integer, key);
        }
    }
    return count;
}

/// Count a dense signed span with the comparison specialized before scanning.
template <typename Compare>
std::size_t count_dense_bigints(std::span<const std::int64_t> cells, std::int64_t key) noexcept {
    constexpr Compare compare;
    std::size_t count = 0;
    for (const auto integer : cells) {
        count += compare(integer, key);
    }
    return count;
}

/// Select a concrete comparison outside the native scan loop.
template <typename Select>
    requires std::invocable<Select&, std::equal_to<>>
auto select_native_bigint_comparison(BigintMatch match, Select select) noexcept {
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
        return decltype(select(std::equal_to<>{})){nullptr};
    }
    std::unreachable();
}

/// Keep an initial run implicit and allocate membership only after a gap in the selection.
template <typename Compare>
    requires std::predicate<Compare, std::int64_t, std::int64_t>
std::size_t collect_native_bigint_group(const DeltaRows& delta, std::size_t width,
                                        const BoundBigintWhere& where, std::vector<std::size_t>& members) {
    constexpr Compare compare;
    assert(members.empty() && where.column < width);
    std::size_t count = 0;
    for (std::size_t row = 0; row < delta.size();) {
        const auto cells = delta.bigint_block_at(row);
        const auto rows = cells.size() / width;
        assert(rows != 0);
        for (std::size_t position = 0; position < rows; ++position) {
            if (!compare(cells[position * width + where.column], where.key)) {
                continue;
            }
            const auto selected_row = row + position;
            // After the first excluded row, every match has a higher ordinal than its group index.
            if (selected_row != count) {
                if (members.empty()) {
                    members.resize(count);
                    std::iota(members.begin(), members.end(), std::size_t{0});
                }
                members.push_back(selected_row);
            }
            ++count;
        }
        row += rows;
    }
    return count;
}

/// Accept a whole base only when its bounds and nullability prove every row matches.
bool includes_base(const BigintColumnBounds& bounds, const BoundBigintWhere& where) noexcept {
    switch (where.match) {
    case BigintMatch::present:
        return !bounds.has_null;
    case BigintMatch::is_null:
        return !bounds.has_value;
    case BigintMatch::never:
        return false;
    default: {
        // NULL never satisfies either signed comparison, so the complement alone
        // proves full coverage only when every base cell is a present BIGINT.
        constexpr unsigned orders = kLessOrder | kEqualOrder | kGreaterOrder;
        const auto inverse = static_cast<BigintMatch>(orders ^ std::to_underlying(where.match));
        return !bounds.has_null && excludes_base(bounds, {where.column, inverse, where.key});
    }
    }
}

/// Count by base metadata, native blocks or the checked segmented scan.
std::size_t count_filtered_bigints(const InputRows& input, std::size_t width, const BoundBigintWhere& where,
                                   WorkRange rows, DatabaseState* workers) {
    const auto size = rows.end - rows.begin;
    if (size == 0 || where.match == BigintMatch::never) {
        return 0;
    }
    if (input.base && input.delta_size() == 0) {
        if (!input.base->bigint_bounds.empty() &&
            includes_base(input.base->bigint_bounds[where.column], where)) {
            return size;
        }
        if (size >= DeltaRows::kRowsPerBlock) {
            if (const auto integers = input.base->bigint_cells(where.column); !integers.empty()) {
                const auto select = []<typename Compare>(Compare) { return count_dense_bigints<Compare>; };
                if (const auto count = select_native_bigint_comparison(where.match, select)) {
                    return reduce_select_count(workers, size, [&](WorkRange range) noexcept {
                        return count(integers.subspan(rows.begin + range.begin, range.end - range.begin),
                                     where.key);
                    });
                }
                return where.match == BigintMatch::present ? size : 0;
            }
            const auto select = []<typename Compare>(Compare) { return count_base_bigints<Compare>; };
            if (const auto count = select_native_bigint_comparison(where.match, select)) {
                const auto cells = std::span(input.base->columns[where.column]).subspan(rows.begin, size);
                return reduce_select_count(workers, size, [&](WorkRange range) noexcept {
                    return count(cells.subspan(range.begin, range.end - range.begin), where.key);
                });
            }
        }
    } else if (size >= DeltaRows::kRowsPerBlock && width <= 2 && !input.base && input.delta &&
               input.delta->stores_bigints()) {
        const auto select = [width]<typename Compare>(Compare) {
            return width == 1 ? count_native_bigint_blocks<1, Compare>
                              : count_native_bigint_blocks<2, Compare>;
        };
        if (const auto count = select_native_bigint_comparison(where.match, select)) {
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

/// Fill disjoint private match bytes for later ordered work settlement.
template <typename Matches>
    requires std::is_nothrow_invocable_r_v<bool, const Matches&, const Value&>
[[nodiscard]] std::vector<std::uint8_t> mark_bigint_matches(const InputRows& input, std::size_t column,
                                                            WorkRange rows, DatabaseState* workers,
                                                            const Matches& matches) {
    const auto size = rows.end - rows.begin;
    if (!admits_parallel_scan(workers, size) || size > kMaxQueryRows) {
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

/// Check each row before its key and index the already accepted prefix only on inversion.
template <typename Membership, typename ValidateRow, typename ReadKey>
    requires std::invocable<const ValidateRow&, std::size_t> && std::invocable<const ReadKey&, std::size_t> &&
             std::is_lvalue_reference_v<std::invoke_result_t<const ReadKey&, std::size_t>>
void validate_primary_keys(std::size_t row_count, const ValidateRow& validate_row, const ReadKey& key_at) {
    using Key = std::remove_cvref_t<std::invoke_result_t<const ReadKey&, std::size_t>>;
    Membership keys;
    const Key* previous_key = nullptr;
    bool indexed = false;
    for (std::size_t row = 0; row < row_count; ++row) {
        validate_row(row);
        const auto& key = key_at(row);
        if (!indexed) {
            const auto order = previous_key ? *previous_key <=> key : std::partial_ordering::less;
            if (order < 0) {
                previous_key = std::addressof(key);
                continue;
            }
            if (order == 0) {
                fail("duplicate PRIMARY KEY", ErrorCode::constraint);
            }
            keys.start(row + 1);
            for (std::size_t prior = 0; prior < row; ++prior) {
                static_cast<void>(keys.insert(key_at(prior)));
            }
            indexed = true;
        }
        if (!keys.insert(key)) {
            fail("duplicate PRIMARY KEY", ErrorCode::constraint);
        }
    }
}

/// Validate row geometry and cells in base-then-delta order before checking their keys.
void validate_rows(const Table& table, const InputRows& rows) {
    const auto base_rows = rows.base_size();
    const auto row_count = core::checked_add(base_rows, rows.delta_size());
    const auto width = table.columns.size();
    if (!row_count || *row_count > kMaxRows || (width != 0 && *row_count > kMaxCells / width)) {
        fail("table exceeds row or cell limit", ErrorCode::limit);
    }
    std::optional<std::size_t> primary;
    for (std::size_t index = 0; index < width; ++index) {
        if (table.columns[index].primary_key) {
            primary = index;
        }
    }
    const bool native = rows.delta && rows.delta->stores_bigints();
    if (native && DeltaRows::format_for_schema(table.columns) != DeltaRows::Format::bigints) {
        fail("invalid schema for BIGINT delta", ErrorCode::corruption);
    }
    Value scratch;
    const auto validate_row = [&](std::size_t row) {
        if (native && row >= base_rows) {
            // The owner fixes one width, and every native word is a valid BIGINT.
            if (row == base_rows && rows.delta->bigints_at(0).size() != width) {
                fail("record width mismatch", ErrorCode::corruption);
            }
            return;
        }
        const auto row_width =
            row < base_rows ? rows.base->columns.size() : rows.delta_row_width(row - base_rows);
        if (row_width != width) {
            fail("record width mismatch", ErrorCode::corruption);
        }
        for (std::size_t index = 0; index < width; ++index) {
            validate_column_value(rows.value(row, index, scratch), table.columns[index]);
        }
    };
    if (!primary) {
        const auto ordinary_end = native ? base_rows : *row_count;
        for (std::size_t row = 0; row < ordinary_end; ++row) {
            validate_row(row);
        }
        if (ordinary_end < *row_count) {
            validate_row(ordinary_end);
        }
    } else if (rows.delta && table.columns[*primary].type == SqlType::bigint) {
        validate_primary_keys<BoundedBorrowedKeys<std::hash<std::int64_t>, std::int64_t>>(
            *row_count, validate_row, [&](std::size_t row) -> const std::int64_t& {
                if (row < base_rows) {
                    return rows.base->bigint_cell_at(row, *primary);
                }
                return rows.delta->bigint_cell_at(row - base_rows, *primary);
            });
    } else {
        validate_primary_keys<BoundedBorrowedKeys<>>(
            *row_count, validate_row,
            [&](std::size_t row) -> const Value& { return rows.value(row, *primary, scratch); });
    }
}

/// Require every nonaggregate column reference to belong to the group key.
void grouped_columns(const sql::Expr& expression, const std::set<std::string>& group_by,
                     const char* diagnostic) {
    if (expression->kind == sql::Expression::Kind::call) {
        return;
    }
    if (expression->kind == sql::Expression::Kind::column && !group_by.contains(expression->name)) {
        fail(diagnostic);
    }
    for (const auto& child : expression->children) {
        grouped_columns(child, group_by, diagnostic);
    }
}

/// Derive stable output names from simple expressions and label computed results.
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

/// Bind and evaluate a nonnegative pagination count without a row context.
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

struct SelectProjection {
    const sql::Expr* expression = nullptr;
    std::size_t column = 0;
};

/// Resolve order keys to projected columns or aliases before visiting candidate rows.
std::vector<BoundSortKey> bind_sort_keys(std::span<const sql::SortKey> keys,
                                         std::span<const std::string_view> projected_names,
                                         std::span<const SelectProjection> projections, const Table& table,
                                         std::string_view relation) {
    if (keys.size() > kMaxColumns) {
        fail("ORDER BY key count exceeds limit", ErrorCode::limit);
    }
    constexpr std::size_t kMinIndexedNames = 256;
    constexpr std::size_t kMinIndexedKeys = 32;
    const auto bind = [&]<std::invocable<std::string_view> Lookup>(Lookup lookup) {
        std::vector<BoundSortKey> bound;
        std::vector<std::size_t> source_ordinals;
        bound.reserve(keys.size());
        for (const auto& key : keys) {
            const auto [index, ambiguous] = [&]() -> std::pair<std::size_t, bool> {
                if (key.qualifier.empty()) {
                    return lookup(key.name);
                }
                validate_qualifier(key.qualifier, relation);
                const auto column = find_column(table, key.name);
                if (source_ordinals.empty()) {
                    source_ordinals.assign(table.columns.size(), projected_names.size());
                    for (std::size_t ordinal = 0; ordinal < projections.size(); ++ordinal) {
                        const auto& projection = projections[ordinal];
                        if (!projection.expression &&
                            source_ordinals[projection.column] == projected_names.size()) {
                            source_ordinals[projection.column] = ordinal;
                        }
                    }
                }
                return {source_ordinals[column], false};
            }();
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

/// Charge one key comparison plus an allowance for the shorter text operand.
void charge_key_comparison(std::size_t& work_budget, const std::string* left, const std::string* right) {
    const auto text_units = left && right ? text_comparison_units(*left, *right) : 0;
    consume_work(work_budget, 1 + text_units);
}

/// Compute ranks in private arrays indexed by the filtered or grouped encounter position.
void compute_ranking(RankingPlan& plan, const InputRows& input, std::span<const std::size_t> rows,
                     std::size_t& work_budget) {
    static_assert(std::in_range<std::int64_t>(kMaxQueryRows));
    if (rows.empty()) {
        return;
    }
    if (rows.size() > kMaxQueryRows || plan.values.size() > kMaxQueryCells / rows.size()) {
        fail("window result exceeds row or cell limit", ErrorCode::limit);
    }
    consume_work(work_budget, rows.size() * plan.values.size());
    for (auto& values : plan.values) {
        values.resize(rows.size());
    }
    std::vector<std::size_t> permutation;
    for (const auto& [keys, slots] : plan.specifications) {
        if (keys.empty()) {
            auto& numbers = plan.values[*slots[static_cast<std::size_t>(RankingFunction::row_number)]];
            std::iota(numbers.begin(), numbers.end(), std::int64_t{1});
            continue;
        }
        permutation.resize(rows.size());
        std::iota(permutation.begin(), permutation.end(), std::size_t{0});
        const auto compare_keys = [&](std::size_t left, std::size_t right, std::span<const WindowKey> range) {
            Value left_scratch;
            Value right_scratch;
            for (const auto& key : range) {
                const auto& lhs = input.value(rows[left], key.column, left_scratch);
                const auto& rhs = input.value(rows[right], key.column, right_scratch);
                const auto* lhs_text = std::get_if<std::string>(&lhs);
                const auto* rhs_text = std::get_if<std::string>(&rhs);
                charge_key_comparison(work_budget, lhs_text, rhs_text);
                const bool lhs_null = std::holds_alternative<std::monostate>(lhs);
                const bool rhs_null = std::holds_alternative<std::monostate>(rhs);
                if (lhs_null != rhs_null) {
                    return lhs_null == key.nulls_first ? -1 : 1;
                }
                if (!lhs_null) {
                    const auto order =
                        lhs_text && rhs_text ? lhs_text->compare(*rhs_text) : compare(lhs, rhs);
                    if (order != 0) {
                        return ((order < 0) != key.descending) ? -1 : 1;
                    }
                }
            }
            return 0;
        };
        std::ranges::sort(permutation, [&](std::size_t left, std::size_t right) {
            const auto order = compare_keys(left, right, keys);
            return order == 0 ? left < right : order < 0;
        });
        const auto split = std::ranges::find(keys, false, &WindowKey::partition);
        const std::span<const WindowKey> partition_keys{keys.begin(), split};
        const std::span<const WindowKey> order_keys{split, keys.end()};
        std::int64_t position = 0;
        std::int64_t rank = 0;
        std::int64_t dense_rank = 0;
        std::size_t previous = kNoRow;
        const bool need_peers = slots[static_cast<std::size_t>(RankingFunction::rank)] ||
                                slots[static_cast<std::size_t>(RankingFunction::dense_rank)];
        for (const auto ordinal : permutation) {
            const bool new_partition =
                previous == kNoRow || compare_keys(previous, ordinal, partition_keys) != 0;
            if (new_partition) {
                position = 0;
                dense_rank = 0;
            }
            ++position;
            if (need_peers && (new_partition || compare_keys(previous, ordinal, order_keys) != 0)) {
                rank = position;
                ++dense_rank;
            }
            const std::array ranks{position, rank, dense_rank};
            for (std::size_t index = 0; index < slots.size(); ++index) {
                if (slots[index]) {
                    plan.values[*slots[index]][ordinal] = ranks[index];
                }
            }
            previous = ordinal;
        }
    }
}

struct DistinctRowOrder {
    using is_transparent = void;
    using BorrowedKey = std::span<const Value* const>;
    const std::vector<Row>& rows;
    std::size_t& work_budget;

    /// Resolve an owning candidate or an existing result to its contiguous cell span.
    static std::span<const Value> entries(const Row& row) noexcept {
        return row.values;
    }

    std::span<const Value> entries(std::size_t ordinal) const noexcept {
        return entries(rows[ordinal]);
    }

    /// Retain the borrowed candidate's projection order.
    static BorrowedKey entries(BorrowedKey key) noexcept {
        return key;
    }

    static const Value& cell(const Value& value) noexcept {
        return value;
    }

    static const Value& cell(const Value* value) noexcept {
        return *value;
    }

    /// Establish DISTINCT equivalence by lexicographic value comparison with work accounting.
    template <typename Left, typename Right>
        requires(std::same_as<Left, std::size_t> || std::same_as<Left, Row> ||
                 std::same_as<Left, BorrowedKey>) &&
                (std::same_as<Right, std::size_t> || std::same_as<Right, Row> ||
                 std::same_as<Right, BorrowedKey>)
    bool operator()(const Left& left, const Right& right) const {
        const auto lhs_entries = entries(left);
        const auto rhs_entries = entries(right);
        for (std::size_t column = 0; column < lhs_entries.size(); ++column) {
            const auto& lhs = cell(lhs_entries[column]);
            const auto& rhs = cell(rhs_entries[column]);
            charge_key_comparison(work_budget, std::get_if<std::string>(&lhs),
                                  std::get_if<std::string>(&rhs));
            const auto order = compare(lhs, rhs);
            if (order != 0) {
                return order < 0;
            }
        }
        return false;
    }
};

/// Traverse sort keys in order and apply each key's direction and NULL placement.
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

/// Sort charged candidates before discarding the offset and trimming the fetch window.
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

/// Build an owning row by gathering one coordinate from each immutable column.
void copy_base_row(Row& row, const ColumnSegment& base, std::size_t index) {
    row.values.reserve(base.columns.size());
    Value scratch;
    for (std::size_t column = 0; column < base.columns.size(); ++column) {
        row.values.push_back(base.read_cell(index, column, scratch));
    }
}

constexpr auto kDateCellBytes = kCatalogValueTagBytes + sizeof(std::int32_t);
constexpr auto kDecimalCellBytes = kCatalogBigintCellBytes + 1;

/// Fill private materialized rows in bounded batches before borrowing the result for a scan.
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
    const auto width = base.columns.size();
    if (*row_count < 2 || *row_count > kMaxQueryRows || width == 0 || *row_count > kMaxQueryCells / width) {
        return std::nullopt;
    }
    // Prove the optional copy's payload bound before allocating row owners. Borrow the actual
    // lengths when a TEXT column's schema alone cannot bound the copy.
    static_assert(kMaxQueryCells <= kMaxQueryBytes / kDecimalCellBytes);
    auto text_budget = kMaxQueryBytes - *row_count * width * kDecimalCellBytes;
    const InputRows input{&base, table.delta};
    for (std::size_t index = 0; index < width; ++index) {
        const auto& column = table.columns[index];
        if (column.type != SqlType::text) {
            continue;
        }
        const auto text_bytes = column.max_length == 0 ? kMaxTextBytes : column.max_length;
        if (text_bytes <= text_budget / *row_count) {
            text_budget -= text_bytes * *row_count;
            continue;
        }
        Value scratch;
        for (std::size_t row = 0; row < *row_count; ++row) {
            if (const auto* text = std::get_if<std::string>(&input.value(row, index, scratch))) {
                if (text->size() > text_budget) {
                    return std::nullopt;
                }
                text_budget -= text->size();
            }
        }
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

struct BigintOrderCandidate {
    std::int64_t first;
    std::int64_t second;
    std::size_t ordinal;
};

/// Admit only the bounded projection and sort shape qualified by the native comparison oracle.
bool admits_compact_bigint_order(const Table& table, std::size_t row_count,
                                 std::span<const SelectProjection> projections,
                                 std::span<const BoundSortKey> keys, std::uint64_t fetch) noexcept {
    constexpr std::size_t kMinimumRows = 64;
    constexpr std::size_t kMaxWindowRows = 4'096;
    static_assert(kMaxQueryCells <= kMaxQueryBytes / kDecimalCellBytes);
    if (row_count < kMinimumRows || keys.empty() || keys.size() > 2 || fetch > kMaxWindowRows ||
        row_count > kMaxQueryRows || row_count > kMaxQueryCells / projections.size() ||
        !platform::has_qualified_comparison_work()) {
        return false;
    }
    return std::ranges::none_of(projections,
                                [&](const SelectProjection& projection) {
                                    return projection.expression ||
                                           table.columns[projection.column].type == SqlType::text;
                                }) &&
           std::ranges::all_of(keys, [&](const BoundSortKey& key) {
               const auto& column = table.columns[projections[key.index].column];
               return column.type == SqlType::bigint && !column.nullable;
           });
}

/// Gather each eligible ordinal with its compact signed sort keys.
void collect_bigint_order(const InputRows& input, std::size_t width, WorkRange rows,
                          std::span<const SelectProjection> projections, std::span<const BoundSortKey> keys,
                          std::vector<BigintOrderCandidate>& candidates, const auto& accepts) {
    const auto first_key = keys.front();
    const auto second_key = keys.back();
    const bool two_keys = keys.size() == 2;
    const auto first_column = projections[first_key.index].column;
    const auto second_column = projections[second_key.index].column;
    const std::int64_t first_mask = first_key.descending ? -1 : 0;
    const std::int64_t second_mask = second_key.descending ? -1 : 0;

    const auto collect = [&](std::size_t row, const auto& cell_at, const auto& key_at) {
        if (accepts(cell_at)) {
            const auto first = key_at(first_column);
            const auto second = two_keys ? key_at(second_column) : first;
            // Bitwise complement reverses the signed order, including both endpoints.
            candidates.push_back({first ^ first_mask, second ^ second_mask, row});
        }
    };
    if (!input.base && input.delta && input.delta->stores_bigints()) {
        for (auto row = rows.begin; row < rows.end;) {
            const auto block = input.delta->bigint_block_at(row);
            const auto count = std::min(rows.end - row, block.size() / width);
            for (std::size_t position = 0; position < count; ++position, ++row) {
                const auto key_at = [&](std::size_t column) { return block[position * width + column]; };
                collect(row, [&](std::size_t column) -> Value { return key_at(column); }, key_at);
            }
        }
        return;
    }
    Value scratch;
    for (auto row = rows.begin; row < rows.end; ++row) {
        const auto cell_at = [&](std::size_t column) -> const Value& {
            return input.value(row, column, scratch);
        };
        collect(row, cell_at, [&](std::size_t column) { return std::get<std::int64_t>(cell_at(column)); });
    }
}

/// Preserve the reference comparison charges and gather only the retained rows.
std::vector<Row> finish_compact_bigint_order(const InputRows& input,
                                             std::span<const SelectProjection> projections,
                                             std::vector<BigintOrderCandidate>& candidates, bool two_keys,
                                             std::uint64_t offset, std::uint64_t fetch,
                                             std::size_t& work_budget) {
    if (offset >= candidates.size()) {
        return {};
    }
    // Both record types enter the same comparison-driven libc++ sort.
    std::ranges::sort(candidates, [&](const BigintOrderCandidate& left, const BigintOrderCandidate& right) {
        consume_work(work_budget, 1);
        if (left.first != right.first) {
            return left.first < right.first;
        }
        if (two_keys) {
            consume_work(work_budget, 1);
            return left.second < right.second;
        }
        return false;
    });
    const auto begin = static_cast<std::size_t>(offset);
    const auto count = std::min(static_cast<std::size_t>(fetch), candidates.size() - begin);
    const auto end = begin + count;
    std::vector<Row> result;
    result.reserve(count);
    Value scratch;
    for (auto index = begin; index < end; ++index) {
        auto& row = result.emplace_back();
        row.values.reserve(projections.size());
        for (const auto& projection : projections) {
            row.values.push_back(input.value(candidates[index].ordinal, projection.column, scratch));
        }
    }
    return result;
}

/// Collect every eligible row after charging the unfiltered projection bound.
std::optional<std::vector<Row>>
compact_bigint_order_window(const Table& table, const InputRows& input, std::size_t row_count,
                            std::span<const SelectProjection> projections, std::span<const BoundSortKey> keys,
                            std::uint64_t offset, std::uint64_t fetch, std::size_t& work_budget) {
    if (!admits_compact_bigint_order(table, row_count, projections, keys, fetch)) {
        return std::nullopt;
    }
    const auto cells = row_count * projections.size();
    if (cells > work_budget) {
        return std::nullopt;
    }
    consume_work(work_budget, cells);
    if (offset >= row_count) {
        return std::vector<Row>{};
    }
    std::vector<BigintOrderCandidate> candidates;
    candidates.reserve(row_count);
    collect_bigint_order(input, table.columns.size(), {0, row_count}, projections, keys, candidates,
                         [](const auto&) noexcept { return true; });
    return finish_compact_bigint_order(input, projections, candidates, keys.size() == 2, offset, fetch,
                                       work_budget);
}

/// Admit guarded filters, order compact matching keys and materialize the bounded output.
std::optional<std::vector<Row>>
compact_filtered_bigint_order_window(const Table& table, const InputRows& input, WorkRange rows,
                                     std::span<const SelectProjection> projections,
                                     std::span<const BoundSortKey> keys, const sql::Expr& predicate,
                                     const std::optional<BoundBigintWhere>& bigint_where,
                                     std::uint64_t offset, std::uint64_t fetch, std::size_t& work_budget) {
    const auto row_count = rows.end - rows.begin;
    if (predicate->kind == sql::Expression::Kind::literal &&
        std::holds_alternative<bool>(predicate->literal) && std::get<bool>(predicate->literal)) {
        // Literal TRUE cannot prune the base and consumes one unit per input row.
        assert(rows.begin == 0);
        if (row_count > work_budget) {
            return std::nullopt;
        }
        auto available = work_budget - row_count;
        auto window =
            compact_bigint_order_window(table, input, row_count, projections, keys, offset, fetch, available);
        if (window) {
            work_budget = available;
        }
        return window;
    }
    if (!admits_compact_bigint_order(table, row_count, projections, keys, fetch)) {
        return std::nullopt;
    }
    const auto predicate_work = row_count * (bigint_where ? bigint_where->work() : 1U);
    const auto cell_bound = row_count * projections.size();
    if (predicate_work > work_budget || cell_bound > work_budget - predicate_work) {
        return std::nullopt;
    }
    if (!bigint_where) {
        // The remaining admitted literals are FALSE and NULL.
        consume_work(work_budget, predicate_work);
        return std::vector<Row>{};
    }
    if (offset >= row_count) {
        // Even every matching row would be discarded. Settle its projection charge without retaining keys.
        const auto count = count_filtered_bigints(input, table.columns.size(), *bigint_where, rows, nullptr);
        consume_work(work_budget, predicate_work + count * projections.size());
        return std::vector<Row>{};
    }
    std::vector<BigintOrderCandidate> candidates;
    const auto column = bigint_where->column;
    with_bigint_matcher(
        *bigint_where,
        [&](const auto& matches) {
            collect_bigint_order(input, table.columns.size(), rows, projections, keys, candidates,
                                 [&](const auto& cell_at) { return matches(cell_at(column)); });
        },
        [] {});

    // Admission bounds every presort prefix, so these charges can be combined.
    consume_work(work_budget, predicate_work + candidates.size() * projections.size());
    return finish_compact_bigint_order(input, projections, candidates, keys.size() == 2, offset, fetch,
                                       work_budget);
}

/// Account for each result cell's typed payload before acquiring output ownership.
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

/// Copy fixed-width projected cells into disjoint exact-sized result rows.
[[nodiscard]] std::vector<Row> project_fixed_width(const Table& table, const InputRows& input,
                                                   std::span<const SelectProjection> projections,
                                                   WorkRange rows, std::size_t& work_budget,
                                                   DatabaseState& workers) {
    const auto size = rows.end - rows.begin;
    const auto width = projections.size();
    assert(width != 0);
    if (size < 2 || size > kMaxQueryRows || size > kMaxQueryCells / width) {
        return {};
    }
    static_assert(kMaxQueryCells <= kMaxQueryBytes / kDecimalCellBytes);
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

struct BoundBigintRowField {
    std::size_t column;
    std::optional<std::int64_t> key;
};

struct BoundBigintRowWhere {
    std::array<BoundBigintRowField, kInlineRowDegree> fields{};
    std::size_t degree;
    RowComparisonMode mode;
    unsigned accepted;

    /// Charge the complete predicate before comparing its immutable scalar leaves.
    bool matches(const Evaluation& evaluation) const {
        consume_work(evaluation, 3 + 2 * degree);
        const auto& input = *evaluation.rows;
        const auto base_rows = input.base_size();
        const auto packed = input.delta && evaluation.row >= base_rows && input.delta->stores_bigints()
                                ? input.delta->bigints_at(evaluation.row - base_rows)
                                : std::span<const std::int64_t>{};
        const auto accepts = [this](unsigned order) { return (accepted & order) != 0; };
        bool unknown = false;
        Value scratch;
        for (const auto& [column, key] : std::span(fields).first(degree)) {
            const auto* value = packed.empty()
                                    ? std::get_if<std::int64_t>(&input.value(evaluation.row, column, scratch))
                                    : &packed[column];
            if (!value || !key) {
                if (mode == RowComparisonMode::ordering) {
                    return false;
                }
                if (mode == RowComparisonMode::null_safe) {
                    if ((value != nullptr) != key.has_value()) {
                        return accepts(kGreaterOrder);
                    }
                } else {
                    unknown = true;
                }
                continue;
            }
            if (const auto order = *value <=> *key; order != 0) {
                return accepts(order < 0 ? kLessOrder : kGreaterOrder);
            }
        }
        return !unknown && accepts(kEqualOrder);
    }
};

/// Resolve checked BIGINT tuple columns and immutable scalar operands once per scan.
std::optional<BoundBigintRowWhere> bind_bigint_row_where(const Table& table, const sql::Expr& predicate,
                                                         std::span<const Value> parameters) {
    using Kind = sql::Expression::Kind;
    if (!predicate || predicate->kind != Kind::binary || predicate->children.size() != 2 ||
        !row_constructor(predicate->children.front()) || !row_constructor(predicate->children.back())) {
        return std::nullopt;
    }
    const auto& left = predicate->children.front()->children;
    const auto& right = predicate->children.back()->children;
    const auto mode = row_comparison_mode(predicate->name);
    if (!mode || left.size() < 2 || left.size() > kInlineRowDegree || right.size() != left.size()) {
        return std::nullopt;
    }
    const bool reversed = left.front()->kind != Kind::column;
    const auto& columns = reversed ? right : left;
    const auto& constants = reversed ? left : right;
    const auto operation = bind_bigint_comparison(predicate->name, reversed);
    const auto null_safe = predicate->name == "is distinct from" ? kLessOrder | kGreaterOrder : kEqualOrder;
    const auto accepted = operation ? std::to_underlying(*operation) : null_safe;
    BoundBigintRowWhere bound{.degree = left.size(), .mode = *mode, .accepted = accepted};
    for (std::size_t index = 0; index < bound.degree; ++index) {
        const auto& reference = *columns[index];
        const auto* constant = borrow_constant_operand(*constants[index], parameters);
        if (reference.kind != Kind::column || !constant) {
            return std::nullopt;
        }
        auto& field = bound.fields[index];
        field.column = find_column(table, reference.name);
        if (table.columns[field.column].type != SqlType::bigint) {
            return std::nullopt;
        }
        if (const auto* key = std::get_if<std::int64_t>(constant)) {
            field.key = *key;
        } else if (!std::holds_alternative<std::monostate>(*constant)) {
            return std::nullopt;
        }
    }
    return bound;
}

struct BoundPeriodField {
    std::optional<std::size_t> column;
    std::optional<std::int64_t> constant;

    /// Fetch only the bound coordinate or reuse the immutable scalar argument.
    std::optional<std::int64_t> read(const Evaluation& evaluation) const {
        if (!column) {
            return constant;
        }
        Value scratch;
        return datetime_coordinate(evaluation.rows->value(evaluation.row, *column, scratch));
    }
};

using BoundPeriod = std::variant<PeriodCoordinates, std::array<BoundPeriodField, 2>>;
constexpr std::size_t kOverlapPredicateWork = 7;

/// Reuse normalized constants and order dynamic endpoints as they are read.
PeriodCoordinates period_coordinates(const BoundPeriod& period, const Evaluation& evaluation) {
    if (const auto* constant = std::get_if<PeriodCoordinates>(&period)) {
        return *constant;
    }
    const auto& fields = std::get<std::array<BoundPeriodField, 2>>(period);
    return normalize_period({fields[0].read(evaluation), fields[1].read(evaluation)});
}

struct BoundOverlapWhere {
    std::array<BoundPeriod, 2> periods;

    /// Settle the predicate, two tuple and four field visits before comparing coordinates.
    [[nodiscard]] bool matches(const Evaluation& evaluation) const {
        consume_work(evaluation, kOverlapPredicateWork);
        const auto left = period_coordinates(periods[0], evaluation);
        const auto right = period_coordinates(periods[1], evaluation);
        return compare_periods(left, right).value_or(false);
    }

    /// A fixed UNKNOWN verdict excludes rows just as the scalar WHERE evaluator does.
    [[nodiscard]] std::optional<bool> fixed_match() const noexcept {
        const auto* left = std::get_if<PeriodCoordinates>(&periods[0]);
        const auto* right = std::get_if<PeriodCoordinates>(&periods[1]);
        if (left && right) {
            return compare_periods(*left, *right).value_or(false);
        }
        return std::nullopt;
    }
};

/// Resolve the columns and constants of a checked root OVERLAPS with no interval computation.
std::optional<BoundOverlapWhere> bind_overlap_where(const Table& table, const sql::Expr& predicate,
                                                    std::span<const Value> parameters) {
    using Kind = sql::Expression::Kind;
    if (!predicate || predicate->kind != Kind::overlaps) {
        return std::nullopt;
    }
    BoundOverlapWhere result;
    for (std::size_t index = 0; index < result.periods.size(); ++index) {
        const auto& operands = predicate->children[index]->children;
        std::array<BoundPeriodField, 2> fields;
        for (std::size_t slot = 0; slot < fields.size(); ++slot) {
            const auto& field = operands[slot];
            auto& target = fields[slot];
            if (field->kind == Kind::column) {
                target.column = find_column(table, field->name);
                if (is_interval(table.columns[*target.column].type)) {
                    return std::nullopt;
                }
            } else {
                const auto* constant = borrow_constant_operand(*field, parameters);
                if (!constant || interval(value_type(*constant))) {
                    return std::nullopt;
                }
                target.constant = datetime_coordinate(*constant);
            }
        }
        if (fields[0].column || fields[1].column) {
            result.periods[index] = fields;
        } else {
            result.periods[index] = normalize_period({fields[0].constant, fields[1].constant});
        }
    }
    return result;
}

template <typename T> struct RangeEndpoints {
    T lower;
    T upper;
};

struct BoundSelectRange {
    std::size_t column;
    bool lower_inclusive;
    bool upper_inclusive;
    std::variant<RangeEndpoints<std::int64_t>, RangeEndpoints<const std::string*>> endpoints;

    /// Visit the shared column once and settle both original comparisons before returning.
    [[nodiscard]] bool matches(const Evaluation& evaluation) const {
        // AND and both inequalities visit seven nodes. Their admitted leaves cannot fail.
        consume_work(*evaluation.work_budget, 1 + 2 * kComparisonPredicateWork);
        Value scratch;
        const auto& cell = evaluation.rows->value(evaluation.row, column, scratch);
        if (const auto* bounds = std::get_if<RangeEndpoints<std::int64_t>>(&endpoints)) {
            const auto* value = std::get_if<std::int64_t>(&cell);
            return value && (lower_inclusive ? *value >= bounds->lower : *value > bounds->lower) &&
                   (upper_inclusive ? *value <= bounds->upper : *value < bounds->upper);
        }
        const auto* value = std::get_if<std::string>(&cell);
        if (!value) {
            return false;
        }
        const auto [lower, upper] = std::get<RangeEndpoints<const std::string*>>(endpoints);
        consume_work(*evaluation.work_budget,
                     text_comparison_units(*value, *lower) + text_comparison_units(*value, *upper));
        const auto lower_order = value->compare(*lower);
        if (lower_order < 0 || (lower_order == 0 && !lower_inclusive)) {
            return false;
        }
        const auto upper_order = value->compare(*upper);
        return upper_order < 0 || (upper_order == 0 && upper_inclusive);
    }
};

struct RangeTerm {
    std::string_view column;
    const Value* key;
    bool lower;
    bool inclusive;
};

/// Normalize a leaf inequality to column-left form after ordinary predicate binding.
std::optional<RangeTerm> bind_range_term(const sql::Expression& node,
                                         std::span<const Value> parameters) noexcept {
    using Kind = sql::Expression::Kind;
    if (node.kind != Kind::binary) {
        return std::nullopt;
    }
    const auto& left = *node.children[0];
    const auto& right = *node.children[1];
    const bool reversed = left.kind != Kind::column;
    const auto& column = reversed ? right : left;
    const auto& key = reversed ? left : right;
    if (column.kind != Kind::column) {
        return std::nullopt;
    }
    const auto operation = bind_bigint_comparison(node.name, reversed);
    const bool lower = operation == BigintMatch::greater || operation == BigintMatch::at_least;
    if (!lower && operation != BigintMatch::less && operation != BigintMatch::at_most) {
        return std::nullopt;
    }
    if (const auto* value = borrow_constant_operand(key, parameters)) {
        return RangeTerm{column.name, value, lower,
                         operation == BigintMatch::at_least || operation == BigintMatch::at_most};
    }
    return std::nullopt;
}

/// Bind exactly one lower and one upper endpoint of the same column and type.
std::optional<BoundSelectRange> bind_select_range(const Table& table, const sql::Expr& predicate,
                                                  std::span<const Value> parameters) {
    if (!predicate || predicate->kind != sql::Expression::Kind::binary || predicate->name != "and") {
        return std::nullopt;
    }
    const auto left = bind_range_term(*predicate->children[0], parameters);
    const auto right = bind_range_term(*predicate->children[1], parameters);
    if (!left || !right || left->column != right->column || left->lower == right->lower) {
        return std::nullopt;
    }
    const auto column = find_column(table, left->column);
    const auto& low = left->lower ? *left : *right;
    const auto& high = left->lower ? *right : *left;
    if (table.columns[column].type == SqlType::bigint) {
        const auto* lower = std::get_if<std::int64_t>(low.key);
        const auto* upper = std::get_if<std::int64_t>(high.key);
        if (lower && upper) {
            return BoundSelectRange{column, low.inclusive, high.inclusive, RangeEndpoints{*lower, *upper}};
        }
    } else if (table.columns[column].type == SqlType::text) {
        const auto* lower = std::get_if<std::string>(low.key);
        const auto* upper = std::get_if<std::string>(high.key);
        if (lower && upper) {
            return BoundSelectRange{column, low.inclusive, high.inclusive, RangeEndpoints{lower, upper}};
        }
    }
    return std::nullopt;
}

using ResidualWhere =
    std::variant<std::monostate, BoundBigintRowWhere, BoundSelectRange, BoundOverlapWhere, BoundTextWhere>;

/// Prepare the single residual matcher after the ordinary WHERE binder has succeeded.
ResidualWhere bind_residual_where(const Table& table, const sql::Expr& predicate,
                                  std::span<const Value> parameters) {
    if (auto row = bind_bigint_row_where(table, predicate, parameters)) {
        return std::move(*row);
    }
    if (auto range = bind_select_range(table, predicate, parameters)) {
        return std::move(*range);
    }
    if (auto overlap = bind_overlap_where(table, predicate, parameters)) {
        return std::move(*overlap);
    }
    if (auto text = bind_text_where(table, predicate, parameters)) {
        return std::move(*text);
    }
    return std::monostate{};
}

/// Admit equality on the primary-key column in either operand order.
const Value* memory_point_key(const Table& table, const sql::Expr& predicate,
                              std::span<const Value> parameters, const ExpressionBindings* bindings = nullptr,
                              Value* capture_scratch = nullptr) {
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
    const auto* key = constant.kind == Kind::correlated_column && bindings && capture_scratch
                          ? &correlated_value(*bindings, constant.parameter_index, *capture_scratch)
                          : borrow_constant_operand(constant, parameters);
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

/// Resolve a NULL argument as an admitted miss without probing the index.
MemoryPrimaryKeyProbe probe_nullable_memory_primary_key(const Table& table, const Value& key) noexcept {
    return std::holds_alternative<std::monostate>(key) ? MemoryPrimaryKeyProbe{true, {}}
                                                       : probe_memory_primary_key(table, key);
}

/// Admit an ordered BIGINT key only from the active data and generation witness.
std::optional<std::size_t> ordered_bigint_primary_column(const Table& table, bool published_file) noexcept {
    if (table.base) {
        return table.delta.empty() ? table.base->ordered_bigint_primary : std::nullopt;
    }
    if (table.delta.size() > kMaxRows) {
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

/// Compute a bounded key ordinal arithmetically for dense keys or by binary search.
std::size_t ordered_bigint_bound(const Table& table, std::size_t column, std::int64_t key,
                                 bool upper_bound = false) noexcept {
    const auto bound = [&](auto rows, auto key_at) {
        if (rows.empty()) {
            return std::size_t{0};
        }
        const auto first = key_at(rows.front());
        const auto last = key_at(rows.back());
        if (key < first) {
            return std::size_t{0};
        }
        if (key > last) {
            return rows.size();
        }
        if (bigint_key_distance(first, last) == rows.size() - 1) {
            return static_cast<std::size_t>(bigint_key_distance(first, key)) +
                   static_cast<std::size_t>(upper_bound);
        }
        const auto end = upper_bound ? std::ranges::upper_bound(rows, key, {}, key_at)
                                     : std::ranges::lower_bound(rows, key, {}, key_at);
        return static_cast<std::size_t>(end - rows.begin());
    };
    if (table.base) {
        if (const auto keys = table.base->bigint_cells(column); !keys.empty()) {
            return bound(keys, std::identity{});
        }
        return bound(std::span<const Value>{table.base->columns[column]},
                     [](const Value& value) { return std::get<std::int64_t>(value); });
    }
    const auto rows = std::views::iota(std::size_t{0}, table.delta.size());
    return bound(rows, [&](std::size_t row) { return table.delta.bigint_cell_at(row, column); });
}

/// Recognize a single COUNT star or column operand for the cardinality shortcut.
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

/// Prove the key window and reference work before gathering its surviving rows.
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
    const auto rows = table.base ? table.base->row_count : table.delta.size();
    const bool upper = where.match == BigintMatch::greater || where.match == BigintMatch::at_most;
    const auto bound = ordered_bigint_bound(table, where.column, where.key, upper);
    const WorkRange candidates = suffix ? WorkRange{bound, rows} : WorkRange{0, bound};
    const auto count = candidates.end - candidates.begin;
    if (count > kMaxQueryRows || count > kMaxQueryCells / projections.size()) {
        return std::nullopt;
    }
    const auto sort_work =
        platform::ascending_row_sort_work(offset < count ? static_cast<std::uint32_t>(count) : 0U);
    if (!sort_work || std::ranges::any_of(projections, [&table](const SelectProjection& projection) {
            return projection.expression || table.columns[projection.column].type == SqlType::text;
        })) {
        return std::nullopt;
    }
    static_assert(kMaxQueryRows <= std::numeric_limits<std::uint32_t>::max());
    static_assert(kMaxQueryCells <= kMaxQueryBytes / kDecimalCellBytes);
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

/// A checked order belongs to one immutable one-column packed delta in a prepared block.
struct PackedKeyOrder {
    const DeltaRows* owner = nullptr;
    std::size_t extent = 0;
    bool monotone = false;
    std::vector<std::pair<std::int64_t, std::size_t>> ordered;

    [[nodiscard]] bool admit(const DeltaRows& delta, std::size_t count) {
        if (owner) {
            return owner == &delta && extent == count && (monotone || !ordered.empty());
        }
        owner = &delta;
        extent = count;
        monotone = true;
        std::optional<std::int64_t> previous;
        for (std::size_t ordinal = 0; ordinal < count && monotone;) {
            const auto block = delta.bigint_block_at(ordinal);
            for (const auto key : block) {
                if (previous && *previous > key) {
                    monotone = false;
                    break;
                }
                previous = key;
            }
            ordinal += block.size();
        }
        if (monotone) {
            return true;
        }
        try {
            ordered.reserve(count);
        } catch (const std::bad_alloc&) {
            // Optional setup has no SQL effects. Preserve the ordinary scan if it cannot be retained.
            return false;
        }
        for (std::size_t ordinal = 0; ordinal < count;) {
            for (const auto key : delta.bigint_block_at(ordinal)) {
                ordered.emplace_back(key, ordinal++);
            }
        }
        std::ranges::sort(ordered);
        return true;
    }

    template <typename Visit>
        requires std::invocable<Visit&, std::size_t>
    void matches(std::int64_t key, Visit&& visit) const {
        if (monotone) {
            const auto rows = std::views::iota(std::size_t{0}, extent);
            const auto key_at = [&](std::size_t ordinal) { return owner->bigints_at(ordinal).front(); };
            for (const auto row : std::ranges::equal_range(rows, key, {}, key_at)) {
                visit(row);
            }
        } else {
            for (const auto& match :
                 std::ranges::equal_range(ordered, key, {}, &decltype(ordered)::value_type::first)) {
                visit(match.second);
            }
        }
    }
};

/// A prepared block borrows one allowance from its statement's live FROM plans.
class ProjectionLabelLease {
  public:
    explicit ProjectionLabelLease(std::size_t& available) noexcept : available_(available) {}

    ProjectionLabelLease(const ProjectionLabelLease&) = delete;
    ProjectionLabelLease& operator=(const ProjectionLabelLease&) = delete;

    ~ProjectionLabelLease() {
        available_ += used_;
    }

    void admit(std::size_t bytes) {
        if (bytes > available_) {
            fail("prepared projection names exceed statement byte limit", ErrorCode::limit);
        }
        available_ -= bytes;
        used_ += bytes;
    }

  private:
    std::size_t& available_;
    std::size_t used_ = 0;
};

/// Own bound metadata in the statement's prepared source tree and borrow its syntax and schemas.
struct PreparedSelect {
    std::vector<std::string> columns;
    std::vector<SelectProjection> projections;
    std::vector<std::size_t> group_indices;
    std::vector<BoundSortKey> sort_keys;
    ExpressionBindings bindings;
    RankingPlan ranking;
    std::uint64_t offset = 0;
    std::optional<std::uint64_t> remaining;
    bool existence = false;
    bool streaming = false;
    bool group_query = false;
    std::size_t estimated_invocations = 1;
    PackedKeyOrder packed_order;
    std::unique_ptr<ResidualWhere> lateral_residual;
};

struct PreparedNamedSubquery {
    const Table& table;
    PreparedSelect select;
};

/// Bind SELECT metadata before materializing any rows, including for a skipped SELECT.
PreparedSelect
prepare_select(const sql::Select& statement, const Table& table, std::span<const Value> parameters,
               std::size_t& parameter_count, SubqueryScope* subqueries, SubqueryDescription* description,
               std::span<const Type> source_types, std::span<const CorrelationColumn> correlations = {},
               ProjectionLabelLease* label_lease = nullptr, std::vector<std::string> labels = {}) {
    using Kind = sql::Expression::Kind;
    const std::string_view relation = statement.table_alias.empty() ? statement.table : statement.table_alias;
    std::size_t projection_count = 0;
    bool oversized = false;
    for (std::size_t index = 0; index < statement.projections.size(); ++index) {
        const bool star = statement.projections[index]->kind == Kind::star;
        if (star && !statement.aliases[index].empty()) {
            fail("SELECT * cannot have an alias");
        }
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

    PreparedSelect prepared;
    auto& expression_bindings = prepared.bindings;
    expression_bindings.relation_name = relation;
    expression_bindings.subqueries = subqueries;
    expression_bindings.source_types = source_types;
    expression_bindings.correlations = correlations;

    auto& projections = prepared.projections;
    projections.reserve(projection_count);
    const bool render_labels = labels.empty();
    if (render_labels) {
        prepared.columns.reserve(projection_count);
    } else {
        assert(labels.size() == projection_count);
        prepared.columns = std::move(labels);
    }
    const auto append_label = [&](std::string_view name) {
        if (label_lease) {
            label_lease->admit(name.size());
        }
        prepared.columns.emplace_back(name);
    };
    std::vector<std::string_view> projected_names;
    const bool ordered = !statement.order_by.empty();
    prepared.existence = description && description->exists;
    prepared.streaming = !ordered || prepared.existence;
    if (ordered) {
        projected_names.reserve(projection_count);
    }
    for (std::size_t index = 0; index < statement.projections.size(); ++index) {
        const auto& expression = statement.projections[index];
        if (expression->kind == Kind::star) {
            if (expression->qualifier) {
                validate_qualifier(*expression->qualifier, relation);
            }
            for (std::size_t column = 0; column < table.columns.size(); ++column) {
                const auto& name = table.columns[column].name;
                projections.push_back({nullptr, column});
                if (render_labels) {
                    append_label(name);
                }
                if (ordered) {
                    projected_names.push_back(name);
                }
            }
        } else {
            const auto& alias = statement.aliases[index];
            projections.push_back({&expression});
            if (render_labels) {
                if (alias.empty()) {
                    auto name = projection_name(expression);
                    if (label_lease) {
                        label_lease->admit(name.size());
                    }
                    prepared.columns.push_back(std::move(name));
                } else {
                    append_label(alias);
                }
            }
            if (ordered) {
                projected_names.push_back(alias.empty() && expression->kind == Kind::column ? expression->name
                                                                                            : alias);
            }
        }
    }
    expression_bindings.ranking = &prepared.ranking;
    expression_bindings.bind_ranking = true;
    if (description && description->column_types) {
        description->column_types->reserve(projection_count);
    }
    for (auto& projection : projections) {
        const auto type = [&] {
            if (projection.expression) {
                const auto& expression = *projection.expression;
                if (expression->kind != Kind::column) {
                    return bind_expression(expression, &table, parameters, parameter_count,
                                           expression_bindings, true);
                }
                projection.column = bind_column(table, *expression, relation);
                projection.expression = nullptr;
            }
            return source_column_type(table, projection.column, source_types);
        }();
        if (description) {
            if (&projection == &projections.front()) {
                description->first_type = type;
            }
            if (description->column_types) {
                description->column_types->push_back(type);
            }
        }
    }
    expression_bindings.bind_ranking = false;
    bind_predicate(statement.where, table, parameters, parameter_count, expression_bindings);
    prepared.group_query = statement.having || expression_bindings.has_aggregate;
    std::set<std::string> group_columns;
    auto& group_indices = prepared.group_indices;
    const auto& group_qualifiers = statement.group_by_qualifiers;
    if (!group_qualifiers.empty() && group_qualifiers.size() != statement.group_by.size()) {
        fail("invalid GROUP BY qualifier count");
    }
    for (std::size_t index = 0; index < statement.group_by.size(); ++index) {
        const auto& column = statement.group_by[index];
        if (!group_qualifiers.empty()) {
            validate_qualifier(group_qualifiers[index], relation);
        }
        group_indices.push_back(find_column(table, column));
        if (!group_columns.insert(column).second) {
            fail("duplicate GROUP BY column");
        }
    }
    if (prepared.group_query || !group_indices.empty()) {
        for (const auto& projection : projections) {
            constexpr auto* diagnostic = "non-aggregate projection must reference only GROUP BY columns";
            if (projection.expression) {
                grouped_columns(*projection.expression, group_columns, diagnostic);
            } else if (!group_columns.contains(table.columns[projection.column].name)) {
                fail(diagnostic);
            }
        }
    }
    if (statement.having) {
        bind_predicate(statement.having, table, parameters, parameter_count, expression_bindings,
                       PredicateContext::having);
        grouped_columns(statement.having, group_columns,
                        "non-aggregate HAVING expression must reference only GROUP BY columns");
    }
    prepared.sort_keys = bind_sort_keys(statement.order_by, projected_names, projections, table, relation);
    if (statement.offset) {
        prepared.offset = bind_row_count(statement.offset, parameters, parameter_count, expression_bindings);
    }
    if (statement.fetch) {
        prepared.remaining =
            bind_row_count(statement.fetch, parameters, parameter_count, expression_bindings);
    }
    if (description) {
        description->width = projections.size();
        if (!description->describe && (prepared.existence || (description->scalar && prepared.streaming))) {
            const std::uint64_t maximum = prepared.existence ? 1 : 2;
            prepared.remaining = std::min(maximum, prepared.remaining.value_or(maximum));
        }
    }
    expression_bindings.ranking = nullptr;
    return prepared;
}

/// Execute with fresh row state, borrowing one completed preparation and its active capture frames.
QueryResult execute_select(const sql::Select& statement, const Table& table,
                           std::span<const Value> parameters, std::size_t parameter_count,
                           PreparedSelect& prepared, DatabaseState* materialization_workers = nullptr,
                           std::optional<PagedSelectSource> paged = std::nullopt,
                           DatabaseState* scan_workers = nullptr, bool published_file = false,
                           std::size_t* shared_work = nullptr, const std::function<void()>& fill_join = {}) {
    using Kind = sql::Expression::Kind;
    QueryResult result;
    auto offset = prepared.offset;
    auto remaining = prepared.remaining;
    if (remaining == std::uint64_t{0}) {
        return result;
    }
    std::size_t local_work = kStatementWorkBudget;
    auto& work_budget = shared_work ? *shared_work : local_work;
    const auto& projections = prepared.projections;
    const auto& sort_keys = prepared.sort_keys;
    const auto& group_indices = prepared.group_indices;
    const bool existence = prepared.existence;
    const bool streaming = prepared.streaming;
    const bool group_query = prepared.group_query;
    auto& ranking = prepared.ranking;
    prepared.bindings.ranking = &ranking;
    const auto* bindings = &prepared.bindings;
    if (fill_join) {
        fill_join();
    }
    const bool ranked = !ranking.slots.empty() && (!existence || (statement.distinct && offset != 0));
    const bool ungrouped = !group_query && group_indices.empty();
    const bool ordinary_rows = ungrouped && !ranked;
    const auto* count_operand =
        statement.where && !statement.having && group_indices.empty() && projections.size() == 1
            ? direct_count_operand(statement.projections.front())
            : nullptr;
    const bool filtered_star = count_operand && count_operand->kind == Kind::star;
    const bool filtered_count =
        filtered_star || (count_operand && !table.columns[find_column(table, count_operand->name)].nullable);
    const bool direct_counts = scan_workers && group_query && !statement.where && !statement.having &&
                               group_indices.empty() &&
                               std::ranges::all_of(statement.projections, direct_count_operand);
    const bool packed_group = group_query && statement.where && group_indices.empty() && !table.base &&
                              table.delta.stores_bigints() && !bindings->correlation_rows;
    const bool materialize = materialization_workers && !direct_counts;
    const bool has_bounds = table.base && !table.base->bigint_bounds.empty();
    const auto bigint_where =
        (ordinary_rows && statement.where) || filtered_count || packed_group || (!materialize && has_bounds)
            ? bind_bigint_where(table, statement.where, parameters, bindings)
            : std::nullopt;
    std::optional<ResidualWhere> local_residual;
    auto& residual = [&]() -> ResidualWhere& {
        if (bigint_where || !statement.where) {
            return local_residual.emplace();
        }
        if (!bindings->correlation_rows) {
            return local_residual.emplace(bind_residual_where(table, statement.where, parameters));
        }
        // Residual binding borrows only syntax, schema and the fixed statement parameters.
        // Its cached text preparation still charges each reached non-NULL visit.
        if (!prepared.lateral_residual) {
            prepared.lateral_residual =
                std::make_unique<ResidualWhere>(bind_residual_where(table, statement.where, parameters));
        }
        return *prepared.lateral_residual;
    }();
    // Choose the residual once at the scan boundary, not for each reached row.
    const auto with_residual = [&](const auto& scan) -> decltype(auto) {
        return std::visit(
            [&](auto& matcher) -> decltype(auto) {
                if constexpr (std::same_as<std::remove_cvref_t<decltype(matcher)>, std::monostate>) {
                    return scan(
                        [&](const Evaluation& evaluation) { return selected(statement.where, evaluation); });
                } else {
                    return scan([&](const Evaluation& evaluation) { return matcher.matches(evaluation); });
                }
            },
            residual);
    };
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
    if (ordinary_rows && !statement.distinct && !statement.where && !streaming && remaining) {
        if (auto window = compact_bigint_order_window(table, input, *row_count, projections, sort_keys,
                                                      offset, *remaining, work_budget)) {
            result.rows = std::move(*window);
            return result;
        }
    }
    if (!statement.distinct && scan_workers && scan_workers->max_workers > 1 && !materialization_workers &&
        ordinary_rows && streaming && !statement.where && offset < *row_count) {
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
    // The witness addresses the original column cells. A pruned base already paid its predicate work.
    const bool read_ordered_base = table.base && !materialize_input && first_row == 0;
    MemoryPrimaryKeyProbe key_point;
    if (statement.where &&
        ((ordinary_rows && streaming && (!statement.distinct || offset == 0)) || filtered_count)) {
        if (table.memory_primary_key) {
            Value scratch;
            if (const auto* key = memory_point_key(table, statement.where, parameters, bindings, &scratch)) {
                key_point = probe_nullable_memory_primary_key(table, *key);
            }
        } else if (((published_file && !table.base) || read_ordered_base) && bigint_where &&
                   bigint_where->match == BigintMatch::equal &&
                   ordered_bigint_primary_column(table, published_file) == bigint_where->column) {
            const auto ordinal = ordered_bigint_bound(table, bigint_where->column, bigint_where->key);
            key_point.admitted = true;
            if (ordinal < *row_count) {
                Value scratch;
                if (std::get<std::int64_t>(input.value(ordinal, bigint_where->column, scratch)) ==
                    bigint_where->key) {
                    key_point.row = ordinal;
                }
            }
        }
    }
    std::size_t result_bytes = 0;
    using DistinctIndex = std::set<std::size_t, DistinctRowOrder>;
    std::optional<DistinctIndex> distinct_rows;
    const DistinctRowOrder distinct_order{result.rows, work_budget};
    if (statement.distinct && (!existence || offset != 0)) {
        distinct_rows.emplace(distinct_order);
    }
    constexpr std::size_t kMaxBorrowedDistinctColumns = 16;
    std::optional<std::array<Value, kMaxBorrowedDistinctColumns>> distinct_scratch;
    if (distinct_rows && projections.size() <= kMaxBorrowedDistinctColumns &&
        (!input.delta || !input.delta->stores_bigints()) &&
        std::ranges::none_of(projections, &SelectProjection::expression)) {
        distinct_scratch.emplace();
    }
    const auto check_result_shape = [&] {
        if (result.rows.size() >= kMaxQueryRows ||
            result.rows.size() >= kMaxQueryCells / projections.size()) {
            fail("query result exceeds row or cell limit", ErrorCode::limit);
        }
    };
    const auto probe_distinct = [&](const auto& candidate,
                                    std::size_t bytes) -> std::optional<DistinctIndex::const_iterator> {
        const auto hint = distinct_rows->lower_bound(candidate);
        if (hint != distinct_rows->end() && !distinct_order(candidate, *hint)) {
            return std::nullopt;
        }
        check_result_shape();
        if (bytes > kMaxQueryBytes - result_bytes) {
            fail("query result exceeds 64 MiB limit", ErrorCode::limit);
        }
        return hint;
    };
    const auto record_row = [&](Row&& row, std::size_t bytes, DistinctIndex::const_iterator hint) {
        result_bytes += bytes;
        result.rows.push_back(std::move(row));
        if (distinct_rows) {
            distinct_rows->emplace_hint(hint, result.rows.size() - 1);
        }
        if (streaming && remaining && (!distinct_rows || result.rows.size() > offset)) {
            --*remaining;
        }
    };
    auto append = [&](const Evaluation& evaluation) {
        if (!distinct_rows && streaming && offset != 0) {
            --offset;
            return;
        }
        if (existence && !distinct_rows) {
            result.rows.emplace_back();
            remaining = 0;
            return;
        }
        if (!distinct_rows) {
            check_result_shape();
        }
        const auto candidate_budget = distinct_rows ? kMaxQueryBytes : kMaxQueryBytes - result_bytes;
        std::size_t row_bytes = 0;
        const auto record_cell_bytes = [&](const Value& value) {
            const auto bytes = result_cell_bytes(value);
            if (bytes > candidate_budget - row_bytes) {
                fail("query result exceeds 64 MiB limit", ErrorCode::limit);
            }
            row_bytes += bytes;
        };
        if (distinct_scratch) {
            std::array<const Value*, kMaxBorrowedDistinctColumns> cells;
            const auto key = std::span(cells).first(projections.size());
            for (std::size_t index = 0; index < projections.size(); ++index) {
                consume_work(evaluation);
                // Dense cells need separate scratch slots until the entire key has been compared.
                const auto& value = evaluation.rows->value(evaluation.row, projections[index].column,
                                                           (*distinct_scratch)[index]);
                record_cell_bytes(value);
                key[index] = &value;
            }
            const auto hint = probe_distinct(DistinctRowOrder::BorrowedKey{key}, row_bytes);
            if (hint) {
                Row row;
                row.values.reserve(projections.size());
                for (const auto* value : key) {
                    charge_dependent_text_copy(*value, evaluation);
                    row.values.push_back(*value);
                }
                record_row(std::move(row), row_bytes, *hint);
            }
            return;
        }
        Row row;
        row.values.reserve(projections.size());
        for (const auto& projection : projections) {
            Value scratch;
            const auto& value = [&]() -> const Value& {
                if (projection.expression) {
                    return evaluate_operand(*projection.expression, evaluation, 0, scratch);
                }
                consume_work(evaluation);
                return evaluation.rows->value(evaluation.row, projection.column, scratch);
            }();
            record_cell_bytes(value);
            if (&value == &scratch) {
                row.values.push_back(std::move(scratch));
            } else {
                charge_dependent_text_copy(value, evaluation);
                row.values.push_back(value);
            }
        }
        DistinctIndex::const_iterator hint;
        if (distinct_rows) {
            const auto candidate = probe_distinct(row, row_bytes);
            if (!candidate) {
                return;
            }
            hint = *candidate;
        }
        record_row(std::move(row), row_bytes, hint);
    };
    std::vector<std::size_t> window_rows;
    std::vector<GroupRows> window_groups;
    std::vector<std::vector<std::size_t>> owned_members;
    const auto retain_window_row = [&](std::size_t row) {
        if (window_rows.size() >= kMaxQueryRows ||
            window_rows.size() >= kMaxQueryCells / ranking.values.size()) {
            fail("window result exceeds row or cell limit", ErrorCode::limit);
        }
        window_rows.push_back(row);
    };
    const auto append_group = [&](const GroupRows& group, std::size_t row,
                                  std::vector<std::size_t>* members = nullptr) {
        const Evaluation evaluation{&table, &input, parameters, &group, &work_budget, row, bindings};
        if (selected(statement.having, evaluation)) {
            if (ranked) {
                retain_window_row(row);
                if (members) {
                    owned_members.push_back(std::move(*members));
                }
                // Moving a member vector transfers its allocation and preserves its element addresses.
                window_groups.push_back(group);
            } else {
                append(evaluation);
            }
        }
    };
    if (ranked && ungrouped) {
        for (auto row = first_row; row < *row_count; ++row) {
            const Evaluation evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings};
            if (selected(statement.where, evaluation)) {
                retain_window_row(row);
            }
        }
    } else if (ordinary_rows) {
        if (!statement.distinct && bigint_where && remaining && !streaming &&
            (!table.base || read_ordered_base)) {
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
        if (!statement.distinct && !streaming && remaining && statement.where &&
            (bigint_where || statement.where->kind == Kind::literal)) {
            if (auto window = compact_filtered_bigint_order_window(
                    table, input, {first_row, *row_count}, projections, sort_keys, statement.where,
                    bigint_where, offset, *remaining, work_budget)) {
                result.rows = std::move(*window);
                return result;
            }
        }
        if (!statement.distinct && offset != 0 && streaming && !statement.where) {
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
        constexpr std::size_t minimum_packed_match_rows = 16;
        constexpr std::size_t minimum_order_rows = 256;
        constexpr std::size_t minimum_order_probes = 16;
        const bool packed_lateral =
            bindings->correlation_rows && bigint_where && bigint_where->match == BigintMatch::equal &&
            bigint_where->column == 0 && table.columns.size() == 1 && !input.base && input.delta &&
            input.delta->stores_bigints() && *row_count - first_row >= minimum_packed_match_rows &&
            input.delta->bigints_at(0).size() == 1;
        if (packed_lateral && !remaining && first_row == 0 && *row_count >= minimum_order_rows &&
            prepared.estimated_invocations >= minimum_order_probes &&
            *row_count <= work_budget / bigint_where->work() &&
            prepared.packed_order.admit(*input.delta, *row_count)) {
            std::size_t settled = 0;
            prepared.packed_order.matches(bigint_where->key, [&](std::size_t row) {
                consume_bigint_predicate_work(work_budget, row + 1 - settled, *bigint_where);
                settled = row + 1;
                append(Evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings});
            });
            consume_bigint_predicate_work(work_budget, *row_count - settled, *bigint_where);
        } else if (packed_lateral && platform::packed_bigint_match_neon_available()) {
            const auto charge = bigint_where->work();
            for (auto block_start = first_row; block_start < *row_count;) {
                const auto block = input.delta->bigint_block_at(block_start);
                const auto extent =
                    std::min({block.size(), *row_count - block_start, platform::kPackedBigintMatchRows});
                assert(extent != 0);
                auto mask = platform::packed_bigint_equal_mask(block.first(extent), bigint_where->key);
                std::size_t settled = 0;
                for (; mask != 0; mask &= mask - 1) {
                    const auto match = static_cast<std::size_t>(std::countr_zero(mask));
                    consume_work(work_budget, (match + 1 - settled) * charge);
                    settled = match + 1;
                    append(Evaluation{&table, &input, parameters, nullptr, &work_budget, block_start + match,
                                      bindings});
                    if (remaining == std::uint64_t{0}) {
                        break;
                    }
                }
                if (remaining == std::uint64_t{0}) {
                    break;
                }
                consume_work(work_budget, (extent - settled) * charge);
                block_start += extent;
            }
        } else if (bigint_where) {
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
            with_residual(scan);
        }
    } else if (filtered_count) {
        const auto count = [&] {
            if (key_point.admitted) {
                consume_work(work_budget, *row_count * kComparisonPredicateWork);
                return std::size_t{key_point.row.has_value()};
            }
            if (bigint_where) {
                consume_bigint_predicate_work(work_budget, *row_count - first_row, *bigint_where);
                return count_filtered_bigints(input, table.columns.size(), *bigint_where,
                                              {first_row, *row_count}, scan_workers);
            }
            if (const auto* overlap = std::get_if<BoundOverlapWhere>(&residual)) {
                if (const auto fixed = overlap->fixed_match()) {
                    const auto visited = *row_count - first_row;
                    static_assert(kMaxRows <=
                                  std::numeric_limits<std::size_t>::max() / kOverlapPredicateWork);
                    consume_work(work_budget, visited * kOverlapPredicateWork);
                    return *fixed ? visited : std::size_t{0};
                }
            }
            return with_residual([&](const auto& matches) {
                std::size_t matched = 0;
                for (std::size_t row = first_row; row < *row_count; ++row) {
                    matched +=
                        matches(Evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings});
                }
                return matched;
            });
        }();
        // A star or bound non-nullable column needs only cardinality, with its ordinary charge.
        const GroupRows group{{}, count};
        append(Evaluation{&table, &input, parameters, &group, &work_budget, kNoRow, bindings});
    } else if (group_indices.empty()) {
        std::vector<std::size_t> members;
        auto count = *row_count;
        if (packed_group && bigint_where && *row_count <= work_budget / bigint_where->work()) {
            // Admitted signed predicates cannot reject a row. Settle WHERE before subsequent aggregates.
            consume_bigint_predicate_work(work_budget, *row_count, *bigint_where);
            const auto select = []<typename Compare>(Compare) {
                return collect_native_bigint_group<Compare>;
            };
            const auto collect = select_native_bigint_comparison(bigint_where->match, select);
            count = collect ? collect(*input.delta, table.columns.size(), *bigint_where, members)
                            : (bigint_where->match == BigintMatch::present ? *row_count : std::size_t{0});
        } else if (statement.where) {
            with_residual([&](const auto& matches) {
                for (std::size_t row = first_row; row < *row_count; ++row) {
                    if (matches(
                            Evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings})) {
                        members.push_back(row);
                    }
                }
            });
            count = members.size();
        }
        const GroupRows group{members, count, statement.where || direct_counts ? scan_workers : nullptr};
        const auto representative = count == 0 ? kNoRow : members.empty() ? std::size_t{0} : members.front();
        append_group(group, representative, statement.where ? &members : nullptr);
    } else {
        // Keep the map insertion, member ownership and output order shared by both key types.
        const auto collect_groups = [&](const auto& group_key, const auto& key_less) {
            using Key = std::remove_cvref_t<std::invoke_result_t<decltype(group_key), std::size_t>>;
            using Less = std::remove_cvref_t<decltype(key_less)>;
            std::map<Key, std::vector<std::size_t>, Less> groups(key_less);
            with_residual([&](const auto& matches) {
                for (std::size_t row = first_row; row < *row_count; ++row) {
                    if (matches(
                            Evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings})) {
                        const auto key = group_key(row);
                        groups[key].push_back(row);
                    }
                }
            });
            for (auto& [key, members] : groups) {
                const GroupRows group{members, members.size(), scan_workers};
                append_group(group, members.empty() ? kNoRow : members.front(), &members);
                if (remaining == std::uint64_t{0}) {
                    break;
                }
            }
        };
        const bool single_group_key = group_indices.size() == 1;
        const auto dense_group_key = single_group_key && input.base && input.delta_size() == 0
                                         ? input.base->bigint_cells(group_indices.front())
                                         : std::span<const std::int64_t>{};
        const auto* packed_groups =
            single_group_key && !input.base && input.delta && input.delta->stores_bigints() ? input.delta
                                                                                            : nullptr;
        if ((packed_groups || !dense_group_key.empty()) && platform::has_qualified_comparison_work()) {
            // Read each selected key once instead of resolving both row ordinals at every comparison.
            const auto group_column = group_indices.front();
            collect_groups(
                [&](std::size_t row) {
                    return packed_groups ? packed_groups->bigints_at(row)[group_column]
                                         : dense_group_key[row];
                },
                [&](std::int64_t left, std::int64_t right) {
                    charge_key_comparison(work_budget, nullptr, nullptr);
                    return left < right;
                });
        } else {
            collect_groups(std::identity{}, [&](std::size_t left, std::size_t right) {
                if (!dense_group_key.empty()) {
                    charge_key_comparison(work_budget, nullptr, nullptr);
                    return dense_group_key[left] < dense_group_key[right];
                }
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
            });
        }
    }
    if (ranked) {
        compute_ranking(ranking, input, window_rows, work_budget);
        for (std::size_t ordinal = 0; ordinal < window_rows.size(); ++ordinal) {
            const auto* group = ungrouped ? nullptr : &window_groups[ordinal];
            append(Evaluation{&table, &input, parameters, group, &work_budget, window_rows[ordinal], bindings,
                              nullptr, ordinal});
            if (remaining == std::uint64_t{0}) {
                break;
            }
        }
        for (auto& values : ranking.values) {
            values.clear();
        }
    }
    distinct_rows.reset();
    if (!streaming) {
        order_and_slice(result.rows, sort_keys, offset, remaining, work_budget);
    } else if (statement.distinct && offset != 0) {
        const auto skip = offset < result.rows.size() ? static_cast<std::size_t>(offset) : result.rows.size();
        result.rows.erase(result.rows.begin(), result.rows.begin() + static_cast<std::ptrdiff_t>(skip));
    }
    return result;
}

/// Prepare and execute the ordinary one-shot SELECT route.
QueryResult select(const sql::Select& statement, const Table& table, std::span<const Value> parameters,
                   std::size_t& parameter_count, DatabaseState* materialization_workers = nullptr,
                   std::optional<PagedSelectSource> paged = std::nullopt,
                   DatabaseState* scan_workers = nullptr, bool published_file = false,
                   SubqueryScope* subqueries = nullptr, SubqueryDescription* description = nullptr,
                   std::size_t* shared_work = nullptr, const std::function<void()>& fill_join = {},
                   std::span<const Type> source_types = {}) {
    auto prepared =
        prepare_select(statement, table, parameters, parameter_count, subqueries, description, source_types);
    auto result =
        description && description->describe
            ? QueryResult{}
            : execute_select(statement, table, parameters, parameter_count, prepared, materialization_workers,
                             paged, scan_workers, published_file, shared_work, fill_join);
    result.columns = std::move(prepared.columns);
    return result;
}

QueryResult select_from_catalog(const sql::Select& statement, const CatalogState& state,
                                std::span<const Value> parameters, std::size_t& parameter_count,
                                DatabaseState* materialization_workers,
                                std::optional<PagedSelectSource> paged, DatabaseState* scan_workers,
                                bool published_file, SubqueryScope* subqueries,
                                SubqueryDescription* description, std::size_t* shared_work);

/// Bind every source and projection in its own scope, even when the caller will never demand a row.
const SubqueryDescription& describe_subquery(const sql::Expression& node, SubqueryScope& scope) {
    const auto [found, inserted] = scope.entries.try_emplace(node.subquery.get());
    auto& entry = found->second;
    auto& description = entry.description;
    if (inserted) {
        description.exists = node.name == "exists";
        description.scalar = node.name == "scalar";
        const auto* table = node.subquery->from ? nullptr : &find_table(scope.catalog, node.subquery->table);
        std::optional<PreparedSelect> prepared;
        if (table) {
            prepared.emplace(prepare_select(*node.subquery, *table, scope.parameters, scope.parameter_count,
                                            &scope, &description, {}));
        } else {
            description.describe = true;
            static_cast<void>(select_from_catalog(*node.subquery, scope.catalog, scope.parameters,
                                                  scope.parameter_count, nullptr, std::nullopt, nullptr,
                                                  false, &scope, &description, &scope.work));
            description.describe = false;
        }
        if (!description.exists && description.width != 1) {
            fail("scalar and membership subqueries require exactly one result column");
        }
        if (prepared) {
            // Expression subqueries consume the checked shape and values without returning labels.
            std::vector<std::string>{}.swap(prepared->columns);
            entry.named = std::make_unique<PreparedNamedSubquery>(*table, std::move(*prepared));
        }
    }
    return description;
}

/// Execute once per occurrence and index private membership results using the ordinary comparator.
const SubqueryEntry& demand_subquery(const sql::Expression& node, SubqueryScope& scope) {
    auto& entry = scope.entries.at(node.subquery.get());
    if (entry.rows) {
        return entry;
    }
    auto rows = [&] {
        if (auto named = std::move(entry.named)) {
            return execute_select(*node.subquery, named->table, scope.parameters, scope.parameter_count,
                                  named->select, nullptr, std::nullopt, nullptr, false, &scope.work)
                .rows;
        }
        return select_from_catalog(*node.subquery, scope.catalog, scope.parameters, scope.parameter_count,
                                   nullptr, std::nullopt, nullptr, false, &scope, &entry.description,
                                   &scope.work)
            .rows;
    }();
    if (entry.description.scalar && rows.size() > 1) {
        fail("scalar subquery returned more than one row", ErrorCode::execution);
    }
    if (entry.description.exists) {
        const bool present = !rows.empty();
        entry.rows.emplace(static_cast<std::size_t>(present));
        return entry;
    }
    if (rows.size() > kMaxQueryRows - scope.retained_rows) {
        fail("retained subquery rows exceed statement limit", ErrorCode::limit);
    }
    scope.retained_rows += rows.size();
    for (const auto& row : rows) {
        const auto bytes = result_cell_bytes(row.values.front());
        if (bytes > kMaxQueryBytes - scope.retained_bytes) {
            fail("retained subquery values exceed statement byte limit", ErrorCode::limit);
        }
        scope.retained_bytes += bytes;
    }
    if (!entry.description.scalar) {
        consume_work(scope.work, rows.size());
        entry.has_null = std::erase_if(rows, [](const Row& row) {
                             return std::holds_alternative<std::monostate>(row.values.front());
                         }) != 0;
        std::ranges::sort(rows, [&](const Row& left, const Row& right) {
            consume_work(scope.work, 1);
            return compare_expression_operands(left.values.front(), right.values.front(), &scope.work) < 0;
        });
    }
    entry.rows.emplace(std::move(rows));
    return entry;
}

/// Keep all execution-dependent subquery state inside the outermost SELECT call.
QueryResult select_root_block(const sql::Select& statement, const CatalogState& state,
                              std::span<const Value> parameters, std::size_t& parameter_count,
                              DatabaseState* materialization_workers = nullptr,
                              std::optional<PagedSelectSource> paged = std::nullopt,
                              DatabaseState* scan_workers = nullptr, bool published_file = false) {
    std::size_t work = kStatementWorkBudget;
    std::optional<SubqueryScope> scope;
    if (statement.from || !statement.subqueries.empty()) {
        scope.emplace(SubqueryScope{state, parameters, parameter_count, work});
    }
    return select_from_catalog(statement, state, parameters, parameter_count, materialization_workers, paged,
                               scan_workers, published_file, scope ? &*scope : nullptr, nullptr, &work);
}

struct RelationColumn {
    std::string_view name;
    std::size_t ordinal;
};

/// Own ordered column identities and provide bounded lookup even when names repeat.
struct RelationColumns {
    std::vector<RelationColumn> ordered;
    std::map<std::string_view, std::size_t> names;

    void add(std::string_view name, std::size_t ordinal) {
        ordered.push_back({name, ordinal});
        const auto [entry, inserted] = names.try_emplace(name, ordinal);
        if (!inserted) {
            entry->second = kNoRow;
        }
    }

    [[nodiscard]] std::optional<std::size_t> find(std::string_view name) const {
        const auto entry = names.find(name);
        if (entry == names.end()) {
            return std::nullopt;
        }
        if (entry->second == kNoRow) {
            fail("ambiguous column: " + std::string(name));
        }
        return entry->second;
    }

    [[nodiscard]] std::size_t column(std::string_view name) const {
        if (const auto ordinal = find(name)) {
            return *ordinal;
        }
        fail("unknown column: " + std::string(name));
    }
};

/// Qualified scopes borrow stable column identities owned by their FROM tree.
struct QualifiedColumns {
    const RelationColumns& columns;
    std::size_t begin;
};

struct JoinScope {
    RelationColumns visible;
    RelationColumns merged;
    std::map<std::string_view, QualifiedColumns> qualified;

    void expose(std::string_view name, QualifiedColumns source) {
        if (!qualified.try_emplace(name, source).second) {
            fail("duplicate relation name: " + std::string(name));
        }
    }

    [[nodiscard]] QualifiedColumns columns(std::string_view qualifier) const {
        if (qualifier.empty()) {
            return {visible, 0};
        }
        const auto found = qualified.find(qualifier);
        if (found == qualified.end()) {
            fail("unknown relation qualifier: " + std::string(qualifier));
        }
        return found->second;
    }

    [[nodiscard]] std::size_t column(std::string_view qualifier, std::string_view name) const {
        const auto source = columns(qualifier);
        return source.begin + source.columns.column(name);
    }

    [[nodiscard]] std::optional<std::size_t> find(std::string_view qualifier, std::string_view name) const {
        if (qualifier.empty()) {
            return visible.find(name);
        }
        if (const auto source = qualified.find(qualifier); source != qualified.end()) {
            // Once a qualifier is bound here, an absent member cannot resolve to an outer source.
            return source->second.begin + source->second.columns.column(name);
        }
        return std::nullopt;
    }
};

/// A bind-time prefix can contain multiple supplying operands in the same lexical block.
struct CorrelationScope {
    const RelationPlan* owner;
    const sql::Select* block;
    const JoinScope& names;
    const Table& table;
    std::span<const Type> types;
    const CorrelationScope* previous;

    [[nodiscard]] CorrelationColumn capture(std::size_t ordinal) const {
        return {owner, ordinal, source_column_type(table, ordinal, types)};
    }
};

struct ResolveCorrelations {
    const CorrelationScope* outer;
    std::vector<CorrelationColumn>& columns;

    [[nodiscard]] sql::Expr expression(CorrelationColumn capture) const {
        auto result = std::make_shared<sql::Expression>();
        result->kind = sql::Expression::Kind::correlated_column;
        result->parameter_index = columns.size();
        columns.push_back(capture);
        return result;
    }

    [[nodiscard]] std::optional<CorrelationColumn> find(std::string_view qualifier,
                                                        std::string_view name) const {
        for (auto scope = outer; scope;) {
            const auto* block = scope->block;
            std::optional<CorrelationColumn> result;
            do {
                if (const auto ordinal = scope->names.find(qualifier, name)) {
                    if (result) {
                        fail("ambiguous column: " + std::string(name));
                    }
                    result = scope->capture(*ordinal);
                }
                scope = scope->previous;
            } while (scope && scope->block == block);
            if (result) {
                return result;
            }
        }
        return std::nullopt;
    }
};

/// Preserve the cached syntax and the independent scope of each nested SELECT.
sql::Expr resolve_join_expression(const sql::Expr& expression, const JoinScope& scope, const Table& schema,
                                  const ResolveCorrelations& correlations, std::size_t depth = 0) {
    if (!expression) {
        return {};
    }
    if (depth >= kMaxExpressionDepth) {
        fail("expression nesting exceeds 128", ErrorCode::limit);
    }
    if (expression->kind == sql::Expression::Kind::column) {
        const auto qualifier =
            expression->qualifier ? std::string_view{*expression->qualifier} : std::string_view{};
        auto ordinal = scope.find(qualifier, expression->name);
        if (!ordinal) {
            if (const auto capture = correlations.find(qualifier, expression->name)) {
                return correlations.expression(*capture);
            }
            ordinal = scope.column(qualifier, expression->name);
        }
        const auto index = *ordinal;
        auto resolved = std::make_shared<sql::Expression>(*expression);
        resolved->name = schema.columns[index].name;
        resolved->parameter_index = index;
        resolved->qualifier.reset();
        return resolved;
    }
    sql::Expr resolved;
    for (std::size_t index = 0; index < expression->children.size(); ++index) {
        const auto& original = expression->children[index];
        auto child = resolve_join_expression(original, scope, schema, correlations, depth + 1);
        if (child != original) {
            if (!resolved) {
                resolved = std::make_shared<sql::Expression>(*expression);
            }
            resolved->children[index] = std::move(child);
        }
    }
    return resolved ? resolved : expression;
}

/// Map projections to private source ordinals while retaining visible names and order.
sql::Select resolve_join_select(const sql::Select& statement, const JoinScope& scope, const Table& schema,
                                const ResolveCorrelations& correlations, std::vector<std::string>& labels,
                                ProjectionLabelLease& label_lease) {
    auto result = statement;
    result.from.reset();
    result.table_alias = "join";
    result.projections.clear();
    result.aliases.clear();
    const auto admit_width = [&](std::size_t width) {
        if (width > kMaxColumns - result.projections.size()) {
            fail("projection count exceeds limit", ErrorCode::limit);
        }
    };
    const auto append = [&](sql::Expr expression, std::string_view alias, std::string_view label) {
        admit_width(1);
        label_lease.admit(alias.size());
        label_lease.admit(label.size());
        result.projections.push_back(std::move(expression));
        result.aliases.emplace_back(alias);
        labels.emplace_back(label);
    };
    for (std::size_t index = 0; index < statement.projections.size(); ++index) {
        const auto& expression = statement.projections[index];
        const auto& alias = statement.aliases[index];
        if (expression->kind != sql::Expression::Kind::star) {
            const auto implicit_name = alias.empty() && expression->kind == sql::Expression::Kind::column;
            append(resolve_join_expression(expression, scope, schema, correlations),
                   implicit_name ? expression->name : alias,
                   alias.empty() ? projection_name(expression) : alias);
            continue;
        }
        if (!alias.empty()) {
            fail("SELECT * cannot have an alias");
        }
        if (expression->qualifier && !scope.qualified.contains(*expression->qualifier)) {
            const auto& qualifier = *expression->qualifier;
            auto outer = correlations.outer;
            while (outer && !outer->names.qualified.contains(qualifier)) {
                outer = outer->previous;
            }
            if (outer) {
                const auto source = outer->names.columns(qualifier);
                admit_width(source.columns.ordered.size());
                for (const auto& column : source.columns.ordered) {
                    append(correlations.expression(outer->capture(source.begin + column.ordinal)),
                           column.name, column.name);
                }
                continue;
            }
        }
        const auto source =
            scope.columns(expression->qualifier ? *expression->qualifier : std::string_view{});
        admit_width(source.columns.ordered.size());
        for (const auto& column : source.columns.ordered) {
            auto projected = std::make_shared<sql::Expression>();
            projected->kind = sql::Expression::Kind::column;
            projected->name = schema.columns[source.begin + column.ordinal].name;
            projected->parameter_index = source.begin + column.ordinal;
            append(std::move(projected), column.name, column.name);
        }
    }
    result.where = resolve_join_expression(statement.where, scope, schema, correlations);
    result.having = resolve_join_expression(statement.having, scope, schema, correlations);
    for (std::size_t index = 0; index < result.group_by.size(); ++index) {
        const auto qualifier = statement.group_by_qualifiers.empty()
                                   ? std::string_view{}
                                   : std::string_view{statement.group_by_qualifiers[index]};
        result.group_by[index] = schema.columns[scope.column(qualifier, result.group_by[index])].name;
    }
    result.group_by_qualifiers.clear();
    for (auto& key : result.order_by) {
        if (!key.qualifier.empty()) {
            key.name = schema.columns[scope.column(key.qualifier, key.name)].name;
            key.qualifier = result.table_alias;
        }
    }
    return result;
}

struct JoinKey {
    std::size_t left;
    std::size_t right;

    [[nodiscard]] std::size_t column(bool right_side) const noexcept {
        return right_side ? right : left;
    }
};

struct JoinMerge {
    std::size_t first;
    std::size_t fallback;
    bool widen_to_real;
};

struct PreparedQuery;

/// A prepared source owns its private rows and names or borrows a table from the pinned snapshot.
struct RelationPlan {
    const sql::TableReference& source;
    const Table* base = nullptr;
    Table local;
    std::unique_ptr<RelationPlan> left;
    std::unique_ptr<RelationPlan> right;
    std::unique_ptr<PreparedQuery> derived;
    std::vector<std::string> labels;
    std::vector<Type> types;
    std::vector<CorrelationColumn> captures;
    std::set<const RelationPlan*> dependencies;
    JoinScope scope;
    sql::Expr condition;
    ExpressionBindings bindings;
    std::vector<JoinKey> keys;
    std::vector<JoinMerge> merges;
    bool dependent_right = false;

    explicit RelationPlan(const sql::TableReference& reference);
    ~RelationPlan();

    [[nodiscard]] const Table& table() const noexcept {
        return base ? *base : local;
    }
};

/// Keeps bound expressions and capture descriptors stable across invocations of a SELECT.
struct PreparedQuery {
    const sql::Select& original;
    ProjectionLabelLease labels;
    const Table* table = nullptr;
    std::unique_ptr<RelationPlan> from;
    std::optional<sql::Select> resolved;
    std::vector<CorrelationColumn> captures;
    std::set<const RelationPlan*> dependencies;
    PreparedSelect prepared;

    PreparedQuery(const sql::Select& statement, SubqueryScope& scope)
        : original(statement), labels(scope.projection_label_bytes) {}

    [[nodiscard]] const sql::Select& statement() const noexcept {
        return resolved ? *resolved : original;
    }
};

RelationPlan::RelationPlan(const sql::TableReference& reference) : source(reference) {}

RelationPlan::~RelationPlan() = default;

std::unique_ptr<PreparedQuery> prepare_query(const sql::Select& statement, SubqueryScope& query,
                                             const CorrelationScope* outer, SubqueryDescription* description);

/// Identify the error-free opposite-side column equality after complete predicate binding.
std::optional<JoinKey> join_equality(const RelationPlan& stage, std::size_t split) {
    using Kind = sql::Expression::Kind;
    const auto& node = stage.condition;
    if (!node || node->kind != Kind::binary || node->name != "=" || node->children.size() != 2 ||
        node->children[0]->kind != Kind::column || node->children[1]->kind != Kind::column) {
        return std::nullopt;
    }
    auto left = find_column(stage.local, node->children[0]->name);
    auto right = find_column(stage.local, node->children[1]->name);
    if (right < split) {
        std::swap(left, right);
    }
    if (left >= split || right < split) {
        return std::nullopt;
    }
    return JoinKey{left, right - split};
}

/// Check the visible names of a single table reference before admitting it to the outer scope.
void expose_relation(RelationPlan& plan) {
    const auto& source = plan.source;
    const auto& columns = plan.table().columns;
    const auto& aliases = source.column_aliases;
    if (!aliases.empty() && aliases.size() != columns.size()) {
        fail("relation column alias count does not match source width");
    }
    for (std::size_t index = 0; index < columns.size(); ++index) {
        const auto& name = !aliases.empty() ? aliases[index]
                           : plan.base      ? columns[index].name
                                            : plan.labels[index];
        if (!aliases.empty() && plan.scope.visible.names.contains(name)) {
            fail("duplicate relation column alias: " + name);
        }
        plan.scope.visible.add(name, index);
    }
    plan.scope.expose(source.alias.empty() ? source.table : source.alias, {plan.scope.visible, 0});
}

/// Keep all qualified source slots and expose each merged key once in the joined output.
void prepare_join_columns(RelationPlan& plan) {
    using Kind = sql::Join::Kind;
    const auto& join = plan.source.join;
    const auto& left = *plan.left;
    const auto& right = *plan.right;
    const auto left_width = left.table().columns.size();
    const auto right_width = right.table().columns.size();
    if (right_width > kMaxColumns || left_width > kMaxColumns - right_width) {
        fail("JOIN width exceeds column limit", ErrorCode::limit);
    }
    std::vector<Column> columns;
    columns.reserve(left_width + right_width);
    plan.types.reserve(left_width + right_width);
    const auto extend = [&](const RelationPlan& operand, bool nullable) {
        const auto& table = operand.table();
        for (std::size_t index = 0; index < table.columns.size(); ++index) {
            const auto& column = table.columns[index];
            columns.push_back({.name = std::to_string(columns.size()),
                               .type = column.type,
                               .nullable = nullable || column.nullable,
                               .max_length = column.max_length,
                               .decimal_precision = column.decimal_precision,
                               .decimal_scale = column.decimal_scale,
                               .fractional_seconds_precision = column.fractional_seconds_precision,
                               .interval_qualifier = column.interval_qualifier});
            plan.types.push_back(source_column_type(table, index, operand.types));
        }
    };
    extend(left, join.kind == Kind::right || join.kind == Kind::full);
    extend(right, join.kind == Kind::left || join.kind == Kind::full);
    for (const auto& [name, qualifier] : left.scope.qualified) {
        plan.scope.expose(name, qualifier);
    }
    for (const auto& [name, qualifier] : right.scope.qualified) {
        plan.scope.expose(name, {qualifier.columns, left_width + qualifier.begin});
    }

    std::vector<bool> merged_left(left_width);
    std::vector<bool> merged_right(right_width);
    const auto merge = [&](std::string_view name) {
        const auto first_key = left.scope.visible.column(name);
        const auto second_key = right.scope.visible.column(name);
        if (merged_left[first_key]) {
            fail("duplicate USING column: " + std::string(name));
        }
        merged_left[first_key] = true;
        merged_right[second_key] = true;
        plan.keys.push_back({first_key, second_key});
        const auto right_slot = left_width + second_key;
        const auto left_type = plan.types[first_key];
        const auto right_type = plan.types[right_slot];
        bind_comparison_operands(left_type, right_type);
        auto merged_type = left_type == Type::null ? right_type : left_type;
        if (numeric(left_type) && numeric(right_type) && left_type != right_type) {
            merged_type = Type::real;
        }
        const auto primary = join.kind == Kind::right ? right_slot : first_key;
        auto ordinal = primary;
        if (join.kind == Kind::full || plan.types[primary] != merged_type) {
            if (columns.size() == kMaxColumns) {
                fail("JOIN width exceeds column limit", ErrorCode::limit);
            }
            ordinal = columns.size();
            columns.push_back({.name = std::to_string(ordinal),
                               .type = merged_type == Type::null ? SqlType::text : sql_type(merged_type)});
            plan.types.push_back(merged_type);
            plan.merges.push_back(
                {primary, join.kind == Kind::full ? right_slot : kNoRow, merged_type == Type::real});
        }
        plan.scope.visible.add(name, ordinal);
        if (!join.using_alias.empty()) {
            plan.scope.merged.add(name, ordinal);
        }
    };
    if (join.natural) {
        for (const auto& column : left.scope.visible.ordered) {
            if (right.scope.visible.names.contains(column.name)) {
                merge(column.name);
            }
        }
    } else {
        for (const auto& name : join.using_columns) {
            merge(name);
        }
    }
    if (!join.using_alias.empty()) {
        plan.scope.expose(join.using_alias, {plan.scope.merged, 0});
    }
    for (const auto& column : left.scope.visible.ordered) {
        if (!merged_left[column.ordinal]) {
            plan.scope.visible.add(column.name, column.ordinal);
        }
    }
    for (const auto& column : right.scope.visible.ordered) {
        if (!merged_right[column.ordinal]) {
            plan.scope.visible.add(column.name, left_width + column.ordinal);
        }
    }
    plan.local.columns = std::move(columns);
}

/// Bind every operand before evaluating rows, keeping aliases and catalog names in separate scopes.
std::unique_ptr<RelationPlan> prepare_relation(const sql::TableReference& source, const sql::Select& block,
                                               SubqueryScope& query, const CorrelationScope* outer,
                                               const CorrelationScope* prefix) {
    using Kind = sql::TableReference::Kind;
    auto plan = std::make_unique<RelationPlan>(source);
    if (source.kind == Kind::named) {
        plan->base = &find_table(query.catalog, source.table);
        expose_relation(*plan);
    } else if (source.kind == Kind::derived) {
        SubqueryDescription description{.describe = true, .column_types = &plan->types};
        plan->derived = prepare_query(*source.query, query, source.lateral ? prefix : nullptr, &description);
        plan->labels = std::move(plan->derived->prepared.columns);
        plan->dependencies = plan->derived->dependencies;
        std::vector<Column> columns;
        columns.reserve(plan->types.size());
        for (const auto type : plan->types) {
            columns.push_back({.name = std::to_string(columns.size()),
                               .type = type == Type::null ? SqlType::text : sql_type(type)});
        }
        plan->local.columns = std::move(columns);
        expose_relation(*plan);
    } else {
        plan->left = prepare_relation(*source.left, block, query, outer, prefix);
        const auto& left = *plan->left;
        if (source.right->kind == Kind::named) {
            const auto& right = *source.right;
            const auto& qualifier = right.alias.empty() ? right.table : right.alias;
            if (plan->left->scope.qualified.contains(qualifier)) {
                fail("duplicate relation name: " + qualifier);
            }
        }
        const CorrelationScope supplied{&left, &block, left.scope, left.table(), left.types, prefix};
        plan->right = prepare_relation(*source.right, block, query, outer, &supplied);
        plan->dependent_right = plan->right->dependencies.contains(&left);
        if (plan->dependent_right &&
            (source.join.kind == sql::Join::Kind::right || source.join.kind == sql::Join::Kind::full)) {
            fail("RIGHT or FULL JOIN LATERAL cannot reference its left operand");
        }
        plan->dependencies = left.dependencies;
        for (const auto* dependency : plan->right->dependencies) {
            if (dependency != &left) {
                plan->dependencies.insert(dependency);
            }
        }
        prepare_join_columns(*plan);
        if (source.join.on) {
            plan->condition =
                resolve_join_expression(source.join.on, plan->scope, plan->local, {outer, plan->captures});
            for (const auto& capture : plan->captures) {
                plan->dependencies.insert(capture.owner);
            }
            plan->bindings.subqueries = &query;
            plan->bindings.source_types = plan->types;
            plan->bindings.correlations = plan->captures;
            bind_predicate(plan->condition, plan->local, query.parameters, query.parameter_count,
                           plan->bindings, PredicateContext::join_on);
            if (const auto key = join_equality(*plan, plan->left->table().columns.size())) {
                plan->keys.push_back(*key);
            }
        }
    }
    return plan;
}

/// Resolve one SELECT against the pinned catalog and the lexical scope offered at its call site.
std::unique_ptr<PreparedQuery> prepare_query(const sql::Select& statement, SubqueryScope& query,
                                             const CorrelationScope* outer,
                                             SubqueryDescription* description) {
    auto plan = std::make_unique<PreparedQuery>(statement, query);
    JoinScope local;
    const JoinScope* scope = &local;
    std::span<const Type> types;
    if (statement.from) {
        plan->from = prepare_relation(*statement.from, statement, query, outer, outer);
        plan->table = &plan->from->table();
        plan->dependencies = plan->from->dependencies;
        scope = &plan->from->scope;
        types = plan->from->types;
    } else {
        plan->table = &find_table(query.catalog, statement.table);
        if (outer) {
            for (std::size_t column = 0; column < plan->table->columns.size(); ++column) {
                local.visible.add(plan->table->columns[column].name, column);
            }
            local.expose(statement.table_alias.empty() ? statement.table : statement.table_alias,
                         {local.visible, 0});
        }
    }
    std::vector<std::string> labels;
    if (statement.from || outer) {
        plan->resolved = resolve_join_select(statement, *scope, *plan->table, {outer, plan->captures}, labels,
                                             plan->labels);
        for (const auto& capture : plan->captures) {
            plan->dependencies.insert(capture.owner);
        }
    }
    plan->prepared =
        prepare_select(plan->statement(), *plan->table, query.parameters, query.parameter_count, &query,
                       description, types, plan->captures, &plan->labels, std::move(labels));
    return plan;
}

/// Read a sorted key without copying text or retaining scratch values across comparisons.
struct JoinKeyRow {
    const InputRows& input;
    std::size_t ordinal;
    bool right_side;

    [[nodiscard]] const Value& value(const JoinKey& key, Value& scratch) const noexcept {
        return input.value(ordinal, key.column(right_side), scratch);
    }
};

/// A FULL key coalesces the two originals. Mixed numerics compare before widening.
const Value& merged_join_value(const JoinPair& pair, const JoinMerge& merge, Value& scratch) {
    const auto& primary = pair.value(merge.first, scratch);
    const auto& value = merge.fallback != kNoRow && std::holds_alternative<std::monostate>(primary)
                            ? pair.value(merge.fallback, scratch)
                            : primary;
    if (merge.widen_to_real) {
        if (const auto* integer = std::get_if<std::int64_t>(&value)) {
            scratch = static_cast<double>(*integer);
            return scratch;
        }
    }
    return value;
}

/// Own the per-stage row, cell and payload admission used by both join schedules.
struct JoinOutput {
    RelationPlan& stage;
    std::size_t ordinary_width;
    std::size_t row_limit;
    std::size_t& work;
    std::size_t bytes_remaining = kMaxQueryBytes;

    void emit(const JoinPair& pair) {
        if (stage.local.delta.size() >= row_limit) {
            fail("JOIN intermediate exceeds row or cell limit", ErrorCode::limit);
        }
        const auto width = stage.local.columns.size();
        consume_work(work, width);
        auto cells = stage.local.delta.append_empty_row(width);
        Value scratch;
        for (std::size_t column = 0; column < width; ++column) {
            const auto& value = column < ordinary_width
                                    ? pair.value(column, scratch)
                                    : merged_join_value(pair, stage.merges[column - ordinary_width], scratch);
            const auto bytes = result_cell_bytes(value);
            if (bytes > bytes_remaining) {
                fail("JOIN intermediate exceeds 64 MiB limit", ErrorCode::limit);
            }
            bytes_remaining -= bytes;
            consume_work(work, bytes / kTextBytesPerWorkUnit);
            cells[column] = value;
        }
    }
};

bool matches_join_condition(const RelationPlan& stage, const JoinPair& pair,
                            std::span<const Value> parameters, std::size_t& work) {
    return selected(stage.condition, Evaluation{.table = &stage.local,
                                                .rows = nullptr,
                                                .parameters = parameters,
                                                .work_budget = &work,
                                                .bindings = &stage.bindings,
                                                .join_pair = &pair});
}

/// Materialize accepted pairs only. All candidate cell reads borrow the retained source tables.
void build_join_stage(RelationPlan& stage, std::span<const Value> parameters, std::size_t& work) {
    const auto& left = stage.left->table();
    const auto& right = stage.right->table();
    const auto kind = stage.source.join.kind;
    const InputRows first{left.base.get(), left.delta};
    const InputRows second{right.base.get(), right.delta};
    const auto first_count = checked_result(core::checked_add(first.base_size(), first.delta_size()));
    const auto second_count = checked_result(core::checked_add(second.base_size(), second.delta_size()));
    const auto width = stage.local.columns.size();
    if (first_count > kMaxRows || second_count > kMaxRows || width == 0) {
        fail("JOIN input exceeds row or column limit", ErrorCode::limit);
    }
    const auto row_limit = std::min(kMaxQueryRows, kMaxQueryCells / width);
    if (!stage.condition && stage.keys.empty() && first_count != 0 && second_count != 0) {
        if (first_count > row_limit / second_count) {
            fail("JOIN intermediate exceeds row or cell limit", ErrorCode::limit);
        }
        // Fixed-width cells alone fit the byte limit throughout the admitted cell extent.
        if (std::ranges::any_of(stage.local.columns,
                                [](const Column& c) { return c.type == SqlType::text; })) {
            std::size_t available = kMaxQueryBytes;
            const auto admit = [&](const InputRows& input, std::size_t count, std::size_t columns,
                                   std::size_t copies) {
                for (std::size_t row = 0; row < count; ++row) {
                    consume_work(work, columns);
                    Value scratch;
                    for (std::size_t column = 0; column < columns; ++column) {
                        const auto bytes = result_cell_bytes(input.value(row, column, scratch));
                        if (bytes > available / copies) {
                            fail("JOIN intermediate exceeds 64 MiB limit", ErrorCode::limit);
                        }
                        available -= bytes * copies;
                    }
                }
            };
            admit(first, first_count, left.columns.size(), second_count);
            admit(second, second_count, right.columns.size(), first_count);
        }
    }
    JoinOutput output{stage, left.columns.size() + right.columns.size(), row_limit, work};
    const bool preserve_left = kind == sql::Join::Kind::left || kind == sql::Join::Kind::full;
    const bool preserve_right = kind == sql::Join::Kind::right || kind == sql::Join::Kind::full;
    std::vector<unsigned char> matched_right(preserve_right ? second_count : 0);
    JoinPair pair{first, second, left.columns.size(), kNoRow, kNoRow};
    const auto& keys = stage.keys;
    std::vector<std::size_t> sorted;
    const auto complete_key = [&](JoinKeyRow row) {
        for (std::size_t index = 0; index < keys.size(); ++index) {
            if (index != 0) {
                consume_work(work, 1);
            }
            Value scratch;
            if (std::holds_alternative<std::monostate>(row.value(keys[index], scratch))) {
                return false;
            }
        }
        return true;
    };
    const auto compare_keys = [&](JoinKeyRow lhs, JoinKeyRow rhs) {
        for (const auto& key : keys) {
            consume_work(work, 1);
            Value a, b;
            const auto order = compare_expression_operands(lhs.value(key, a), rhs.value(key, b), &work);
            if (order != 0) {
                return order;
            }
        }
        return 0;
    };
    if (!keys.empty() && first_count != 0) {
        consume_work(work, second_count);
        sorted.reserve(second_count);
        for (std::size_t row = 0; row < second_count; ++row) {
            if (complete_key({second, row, true})) {
                sorted.push_back(row);
            }
        }
        std::ranges::sort(sorted, [&](std::size_t lhs, std::size_t rhs) {
            const auto order = compare_keys({second, lhs, true}, {second, rhs, true});
            return order == 0 ? lhs < rhs : order < 0;
        });
    }
    for (std::size_t row = 0; row < first_count; ++row) {
        pair.left_row = row;
        consume_work(work, 1);
        bool matched = false;
        const auto accept = [&](std::size_t other) {
            pair.right_row = other;
            output.emit(pair);
            matched = true;
            if (preserve_right) {
                matched_right[other] = 1;
            }
        };
        if (!keys.empty()) {
            const JoinKeyRow probe{first, row, false};
            if (complete_key(probe)) {
                const auto begin = std::lower_bound(sorted.begin(), sorted.end(), probe,
                                                    [&](std::size_t other, JoinKeyRow key) {
                                                        return compare_keys({second, other, true}, key) < 0;
                                                    });
                for (auto it = begin; it != sorted.end(); ++it) {
                    if (compare_keys({second, *it, true}, probe) != 0) {
                        break;
                    }
                    accept(*it);
                }
            }
        } else {
            for (std::size_t other = 0; other < second_count; ++other) {
                pair.right_row = other;
                if (matches_join_condition(stage, pair, parameters, work)) {
                    accept(other);
                }
            }
        }
        if (preserve_left && !matched) {
            pair.right_row = kNoRow;
            output.emit(pair);
        }
    }
    if (preserve_right) {
        pair.left_row = kNoRow;
        for (std::size_t row = 0; row < second_count; ++row) {
            if (!matched_right[row]) {
                pair.right_row = row;
                output.emit(pair);
            }
        }
    }
}

void materialize_relation(RelationPlan& plan, SubqueryScope& query, const CorrelationRow* rows);

/// Evaluate a prepared block without rebinding SQL, catalog names or column types.
QueryResult execute_query(PreparedQuery& plan, SubqueryScope& query, const CorrelationRow* rows) {
    const ActiveCorrelation active(plan.prepared.bindings, rows);
    const auto fill = [&] {
        if (plan.from) {
            materialize_relation(*plan.from, query, rows);
        }
    };
    auto result = execute_select(plan.statement(), *plan.table, query.parameters, query.parameter_count,
                                 plan.prepared, nullptr, std::nullopt, nullptr, false, &query.work, fill);
    if (plan.from) {
        plan.from->local.delta.clear();
    }
    return result;
}

/// Check the ordinary typed equality for each merged key of a dependent candidate.
bool matches_join_keys(const RelationPlan& stage, const JoinPair& pair, std::size_t& work) {
    for (const auto& key : stage.keys) {
        consume_work(work, 1);
        Value left_scratch;
        Value right_scratch;
        const auto& left = pair.value(key.left, left_scratch);
        const auto& right = pair.value(pair.left_width + key.right, right_scratch);
        if (std::holds_alternative<std::monostate>(left) || std::holds_alternative<std::monostate>(right) ||
            compare_expression_operands(left, right, &work) != 0) {
            return false;
        }
    }
    return true;
}

/// Demand the right row bag in left encounter order, with one active row per invocation.
void build_dependent_join(RelationPlan& stage, SubqueryScope& query, const CorrelationRow* rows) {
    const auto& left = stage.left->table();
    const auto& right = stage.right->table();
    const InputRows first{left.base.get(), left.delta};
    const auto first_count = checked_result(core::checked_add(first.base_size(), first.delta_size()));
    const auto width = stage.local.columns.size();
    if (first_count > kMaxRows || width == 0) {
        fail("JOIN input exceeds row or column limit", ErrorCode::limit);
    }
    const auto row_limit = std::min(kMaxQueryRows, kMaxQueryCells / width);
    JoinOutput output{stage, left.columns.size() + right.columns.size(), row_limit, query.work};
    const bool preserve_left = stage.source.join.kind == sql::Join::Kind::left;
    if (stage.right->derived) {
        stage.right->derived->prepared.estimated_invocations = first_count;
    }
    for (std::size_t row = 0; row < first_count; ++row) {
        consume_work(query.work, 1);
        const CorrelationRow supplied{stage.left.get(), first, row, rows};
        const ActiveCorrelation active(stage.bindings, &supplied);
        std::vector<Row> current_rows;
        const auto second = [&] {
            if (stage.right->derived) {
                current_rows = execute_query(*stage.right->derived, query, &supplied).rows;
                return InputRows{current_rows};
            }
            materialize_relation(*stage.right, query, &supplied);
            return InputRows{right.base.get(), right.delta};
        }();
        const auto second_count = checked_result(core::checked_add(second.base_size(), second.delta_size()));
        bool matched = false;
        JoinPair pair{first, second, left.columns.size(), row, kNoRow};
        for (std::size_t other = 0; other < second_count; ++other) {
            pair.right_row = other;
            const auto accepts = stage.keys.empty()
                                     ? matches_join_condition(stage, pair, query.parameters, query.work)
                                     : matches_join_keys(stage, pair, query.work);
            if (accepts) {
                output.emit(pair);
                matched = true;
            }
        }
        if (preserve_left && !matched) {
            pair.right_row = kNoRow;
            output.emit(pair);
        }
        stage.right->local.delta.clear();
    }
}

/// Evaluate required children and release private inputs after their parent is built.
void materialize_relation(RelationPlan& plan, SubqueryScope& query, const CorrelationRow* rows) {
    using Kind = sql::TableReference::Kind;
    if (plan.source.kind == Kind::derived) {
        auto result = execute_query(*plan.derived, query, rows);
        plan.local.delta = DeltaRows(std::move(result.rows));
    } else if (plan.source.kind == Kind::joined) {
        const ActiveCorrelation active(plan.bindings, rows);
        materialize_relation(*plan.left, query, rows);
        if (plan.dependent_right) {
            build_dependent_join(plan, query, rows);
        } else {
            materialize_relation(*plan.right, query, rows);
            build_join_stage(plan, query.parameters, query.work);
            plan.right->local.delta.clear();
        }
        plan.left->local.delta.clear();
    }
}

/// Bind source scopes against the same snapshot used for every nested and outer SELECT.
QueryResult select_from_catalog(const sql::Select& statement, const CatalogState& state,
                                std::span<const Value> parameters, std::size_t& parameter_count,
                                DatabaseState* materialization_workers = nullptr,
                                std::optional<PagedSelectSource> paged = std::nullopt,
                                DatabaseState* scan_workers = nullptr, bool published_file = false,
                                SubqueryScope* subqueries = nullptr,
                                SubqueryDescription* description = nullptr,
                                std::size_t* shared_work = nullptr) {
    if (!statement.from) {
        const auto& table = find_table(state, statement.table);
        return select(statement, table, parameters, parameter_count, materialization_workers, paged,
                      scan_workers, published_file, subqueries, description, shared_work);
    }
    assert(subqueries != nullptr);
    auto plan = prepare_query(statement, *subqueries, nullptr, description);
    auto result =
        description && description->describe ? QueryResult{} : execute_query(*plan, *subqueries, nullptr);
    result.columns = std::move(plan->prepared.columns);
    return result;
}

/// Check catalog capacity, unique names and column constraints before acquiring a new table.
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

/// Resolve destination ordinals and coerce each admitted row before passing it to the caller.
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
    auto text_budget = kMaxStatementTextBytes;
    const Evaluation evaluation{nullptr, nullptr, parameters, nullptr, &work_budget, kNoRow, &bindings};
    for (const auto& source : statement.rows) {
        if (source.size() != indices.size()) {
            fail("VALUES count does not match INSERT columns");
        }
        Row row;
        row.values.resize(table.columns.size());
        std::vector<std::size_t> omitted_text;
        for (std::size_t index = 0; index < source.size(); ++index) {
            static_cast<void>(
                bind_expression(source[index], nullptr, parameters, parameter_count, bindings, false));
            Value scratch;
            const auto& value = evaluate_operand(source[index], evaluation, 0, scratch);
            const auto column = indices[index];
            if (const auto* text = std::get_if<std::string>(&value)) {
                if (text->size() > text_budget) {
                    if (omitted_text.empty()) {
                        omitted_text.resize(table.columns.size());
                    }
                    // Finish the decisive row's checks without retaining its oversized input.
                    omitted_text[column] = text->size();
                    continue;
                }
                text_budget -= text->size();
            }
            if (&value == &scratch) {
                row.values[column] = std::move(scratch);
            } else {
                row.values[column] = value;
            }
        }
        for (std::size_t index = 0; index < row.values.size(); ++index) {
            const auto& column = table.columns[index];
            if (!omitted_text.empty() && omitted_text[index] != 0) {
                validate_column_text(omitted_text[index], column);
            } else {
                row.values[index] = coerce(std::move(row.values[index]), column);
            }
        }
        if (!omitted_text.empty()) {
            fail("statement TEXT staging exceeds 64 MiB limit", ErrorCode::limit);
        }
        append(std::move(row));
    }
}

/// Append owned rows to the private delta and validate the resulting table constraints.
QueryResult insert(const sql::Insert& statement, Table& table, std::span<const Value> parameters,
                   std::size_t& parameter_count) {
    evaluate_insert_rows(statement, table, parameters, parameter_count,
                         [&table](Row&& row) { table.delta.push_back(std::move(row)); });
    validate_rows(table, {table.base.get(), table.delta});
    QueryResult result;
    result.affected_rows = statement.rows.size();
    return result;
}

/// Bind the predicate first and resolve unique assignment targets in source order.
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

/// Evaluate and coerce a replacement before reserving its retained text bytes.
Value evaluate_update_value(const sql::Assignment& assignment, const Column& column,
                            const Evaluation& context, std::size_t& replacement_text_budget) {
    auto value = coerce(evaluate(assignment.value, context), column);
    if (const auto* text = std::get_if<std::string>(&value)) {
        // This target cell retains these bytes until final catalog validation.
        if (text->size() > replacement_text_budget) {
            fail("statement TEXT staging exceeds 64 MiB limit", ErrorCode::limit);
        }
        replacement_text_budget -= text->size();
    }
    return value;
}

static_assert(kMaxColumns <= std::numeric_limits<std::size_t>::max() /
                                 (kCatalogValueTagBytes + sizeof(std::uint32_t) + kMaxTextBytes));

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

/// Copy a borrowed row directly into its unpublished successor block.
void append_rebuilt_row(DeltaRows& successor, const InputRows& input, std::size_t ordinal,
                        std::size_t width) {
    Value scratch;
    if (successor.stores_bigints()) {
        auto cells = successor.append_bigints_row(width);
        for (std::size_t column = 0; column < width; ++column) {
            cells[column] = std::get<std::int64_t>(input.value(ordinal, column, scratch));
        }
    } else {
        auto cells = successor.append_empty_row(width);
        for (std::size_t column = 0; column < width; ++column) {
            cells[column] = input.value(ordinal, column, scratch);
        }
    }
}

/// Own all replacements for a row before editing it and validate before replacing the base.
QueryResult update(const sql::Update& statement, Table& table, std::span<const Value> parameters,
                   std::size_t& parameter_count) {
    std::size_t work_budget = kStatementWorkBudget;
    ExpressionBindings bindings;
    std::vector<std::size_t> indices;
    bind_update(statement, table, parameters, parameter_count, bindings,
                [&indices](std::size_t index) { indices.push_back(index); });
    const bool has_base = static_cast<bool>(table.base);
    const InputRows input{table.base.get(), table.delta};
    const auto row_count = core::checked_add(input.base_size(), input.delta_size());
    if (!row_count) {
        throw ExecutionFailure{row_count.error()};
    }
    const auto width = table.columns.size();
    DeltaRows rebuilt(table.delta.format());
    if (has_base) {
        rebuilt.reserve(*row_count, width);
    }
    auto& output = has_base ? rebuilt : table.delta;
    QueryResult result;
    auto replacement_text_budget = kMaxStatementTextBytes;
    std::vector<Value> prepared;
    prepared.reserve(indices.size());
    static_assert(std::is_nothrow_move_assignable_v<Value>);
    for (std::size_t ordinal = 0; ordinal < *row_count; ++ordinal) {
        const Evaluation context{&table, &input, parameters, nullptr, &work_budget, ordinal, &bindings};
        const auto matches = selected(statement.where, context);
        if (matches) {
            // Own every RHS value before detaching the selected block or changing any cell.
            prepared.clear();
            for (std::size_t index = 0; index < indices.size(); ++index) {
                prepared.push_back(evaluate_update_value(statement.assignments[index],
                                                         table.columns[indices[index]], context,
                                                         replacement_text_budget));
            }
        }
        if (has_base) {
            append_rebuilt_row(rebuilt, input, ordinal, width);
        }
        if (matches) {
            output.update_row(ordinal, indices, prepared);
            ++result.affected_rows;
        }
    }
    validate_rows(table, InputRows{nullptr, output});
    if (has_base) {
        table.delta = std::move(rebuilt);
        table.base.reset();
    }
    return result;
}

/// Find the first deletion, then gather survivors without revisiting earlier predicates.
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
    if (first_deleted == *row_count && !input.base) {
        return result;
    }

    DeltaRows remaining(table.delta.format());
    const auto width = table.columns.size();
    remaining.reserve(first_deleted, width);
    for (std::size_t ordinal = 0; ordinal < first_deleted; ++ordinal) {
        append_rebuilt_row(remaining, input, ordinal, width);
    }
    if (first_deleted < *row_count) {
        result.affected_rows = 1;
        for (std::size_t ordinal = first_deleted + 1; ordinal < *row_count; ++ordinal) {
            if (matches(ordinal)) {
                ++result.affected_rows;
            } else {
                append_rebuilt_row(remaining, input, ordinal, width);
            }
        }
    }
    table.base.reset();
    table.delta = std::move(remaining);
    return result;
}
} // namespace

/// Gather base coordinates before delta rows into one owning row sequence.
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

/// Validate arguments, evaluate the supplied catalog view and settle the final parameter count.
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
        auto result = select_root_block(statement, state, parameters, parameter_count,
                                        materialization_workers, paged, scan_workers, published_file);
        if (parameter_count != parameters.size()) {
            fail("SQL parameter count mismatch");
        }
        return result;
    } catch (const ExecutionFailure& failure) {
        return std::unexpected(failure.error);
    }
}

/// Resolve a fixed-width point by key and stage its checked encoded byte offset.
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
    const auto* key = std::get_if<std::int64_t>(borrow_constant_operand(*right, parameters));
    const auto& assignment = statement.assignments.front();
    const auto column_index = table.columns.find_ordinal(assignment.column);
    if (!key || !column_index || table.columns[*column_index].primary_key) {
        return std::nullopt;
    }

    const auto ordinal = ordered_bigint_bound(table, layout->primary, *key);
    if (ordinal == table.delta.size() || table.delta.bigint_cell_at(ordinal, layout->primary) != *key) {
        return std::nullopt;
    }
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
        core::checked_add(*row_begin, *column_index * kCatalogBigintCellBytes + kCatalogValueTagBytes);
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
        const auto updated = coerce(evaluate(assignment.value, context), table.columns[*column_index]);
        consume_work(work_budget, kComparisonPredicateWork * (table.delta.size() - ordinal - 1));
        if (parameter_count != parameters.size()) {
            fail("SQL parameter count mismatch");
        }
        return FixedPointMutation{ordinal, *column_index, *offset,
                                  table.delta.bigint_cell_at(ordinal, *column_index),
                                  std::get<std::int64_t>(updated)};
    } catch (const ExecutionFailure& failure) {
        return std::unexpected(failure.error);
    }
}

/// Bind a keyed row edit and own its replacements and encoded size totals.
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
        auto replacement_text_budget = kMaxStatementTextBytes;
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
    if (table.delta.stores_bigints()) {
        static_assert(kMaxColumns <= std::numeric_limits<std::size_t>::max() / kCatalogBigintCellBytes);
        plan.replaced_bytes = edits.size() * kCatalogBigintCellBytes;
        plan.replacement_bytes = plan.replaced_bytes;
    } else {
        const auto original = table.delta[*plan.row];
        for (const auto& target : edits) {
            plan.replaced_bytes += encoded_cell_bytes(original[target.column]);
            plan.replacement_bytes += encoded_cell_bytes(target.value);
        }
    }
    return plan;
} catch (const ExecutionFailure& failure) {

    return std::unexpected(failure.error);
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory to prepare point UPDATE"});
}

/// Bind, locate and charge the ordinary predicate before returning the row's encoded extent.
Result<std::optional<MemoryPointDelete>> prepare_memory_delete(const Table& table,
                                                               const sql::Delete& statement,
                                                               std::span<const Value> parameters) try {
    const auto* key = memory_point_key(table, statement.where, parameters);
    if (!key) {
        return std::nullopt;
    }
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    std::size_t parameter_count = 0;
    ExpressionBindings bindings;
    bind_predicate(statement.where, table, parameters, parameter_count, bindings);
    const auto probe = probe_nullable_memory_primary_key(table, *key);
    if (!probe.admitted) {
        return std::nullopt;
    }
    std::size_t work_budget = kStatementWorkBudget;
    consume_work(work_budget, kComparisonPredicateWork * table.delta.size());
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }

    MemoryPointDelete plan{.row = probe.row};
    if (plan.row) {
        if (table.delta.stores_bigints()) {
            static_assert(kMaxColumns <= std::numeric_limits<std::size_t>::max() / kCatalogBigintCellBytes);
            plan.removed_bytes = table.delta.bigints_at(*plan.row).size() * kCatalogBigintCellBytes;
        } else {
            for (const auto& cell : table.delta[*plan.row]) {
                plan.removed_bytes += encoded_cell_bytes(cell);
            }
        }
    }
    return plan;
} catch (const ExecutionFailure& failure) {

    return std::unexpected(failure.error);
} catch (const std::bad_alloc&) {
    return std::unexpected(Error{ErrorCode::limit, "insufficient memory to prepare point DELETE"});
}

namespace {

/// Prove each input cell corresponds to one positional BIGINT argument.
bool admit_bigint_append(const sql::Insert& statement, std::span<const Value> parameters,
                         std::size_t width) noexcept {
    // Checking the work bounds the multiplication. Every admitted parameter leaf charges one step.
    if (!statement.columns.empty() || statement.rows.empty() || width == 0 ||
        statement.rows.size() > kStatementWorkBudget / width ||
        parameters.size() != statement.rows.size() * width) {
        return false;
    }
    std::size_t index = 0;
    for (const auto& row : statement.rows) {
        if (row.size() != width) {
            return false;
        }
        for (const auto& expression : row) {
            if (!expression || expression->kind != sql::Expression::Kind::parameter ||
                expression->parameter_index != index ||
                !std::holds_alternative<std::int64_t>(parameters[index])) {
                return false;
            }
            ++index;
        }
    }
    return true;
}

} // namespace

/// Stage an append and borrow positional BIGINT values when admissible.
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
    const auto key_index = static_cast<std::size_t>(primary - table.columns.begin());
    std::optional<std::int64_t> previous;
    const auto accept_key = [&previous](std::int64_t key) {
        if (previous && key <= *previous) {
            return false;
        }
        previous = key;
        return true;
    };
    const auto extends_order = [key_index, &accept_key](std::span<const Value> cells) {
        return accept_key(std::get<std::int64_t>(cells[key_index]));
    };
    if (keyed) {
        if (ordered_prefix) {
            if (!table.delta.empty()) {
                previous = table.delta.bigint_cell_at(table.delta.size() - 1, key_index);
            }
        } else {
            for (std::size_t row = 0; row < table.delta.size(); ++row) {
                if (!accept_key(table.delta.bigint_cell_at(row, key_index))) {
                    return std::nullopt;
                }
            }
        }
    }

    const bool native_arguments = table.delta.stores_bigints() ||
                                  (keyed && std::ranges::all_of(table.columns, [](const Column& column) {
                                       return column.type == SqlType::bigint;
                                   }));
    const auto width = table.columns.size();
    if (native_arguments && admit_bigint_append(statement, parameters, width)) {
        if (keyed) {
            for (auto index = key_index; index < parameters.size(); index += width) {
                if (!accept_key(std::get<std::int64_t>(parameters[index]))) {
                    // Complete validation decides whether an inversion is a duplicate.
                    return std::nullopt;
                }
            }
        }
        return AppendBatch{parameters};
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

/// Validate arguments before dispatching and convert private execution failures to Results.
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
                        return select_root_block(command, state, parameters, parameter_count);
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
