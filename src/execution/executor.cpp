// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_catalog_writer.hpp"
#include "concurrency/work_ranges.hpp"
#include "core/bounded_borrowed_keys.hpp"
#include "core/composite_primary_key.hpp"
#include "core/memory_primary_key.hpp"
#include "core/state.hpp"
#include "execution/fulltext_word.hpp"
#include "execution/json_predicate.hpp"
#include "execution/memory_point_update.hpp"
#include "execution/named_zone.hpp"
#include "execution/ordered_sort_work.hpp"
#include "execution/packed_bigint_match.hpp"
#include "execution/paged_create.hpp"
#include "execution/paged_distinct_links.hpp"
#include "execution/paged_dml.hpp"
#include "execution/paged_insert.hpp"
#include "execution/paged_ordinal_range.hpp"
#include "execution/paged_row_offsets.hpp"
#include "execution/paged_row_spool.hpp"
#include "execution/paged_sql_cells.hpp"
#include "execution/paged_update.hpp"
#include "execution/predicate_order.hpp"
#include "execution/resident_operator_rows.hpp"
#include "execution/temporal_arithmetic.hpp"
#include "glifistore/core/codec.hpp"
#include "storage/paged/row_values.hpp"
#include "types/temporal_precision.hpp"

#ifdef GLIFISTORE_VFS_FAULT_TESTING
#include "core/group_commit_test_hook.hpp"
#endif

#include <algorithm>
#include <array>
#include <bit>
#include <bitset>
#include <cassert>
#include <cmath>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <new>
#include <numeric>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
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

/// The same diagnostic covers ordinary visits and checked grouping replay.
[[noreturn]] void reject_execution_work() {
    fail("statement exceeds 10 million execution steps", ErrorCode::limit);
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
struct PreparedQuery;
class PagedJoinSources;
class PagedJoinRows;

void admit_select_row(std::size_t rows, std::size_t width);
void account_select_cell(const Value& value, std::size_t budget, std::size_t& row_bytes);

struct SubqueryEntry {
    SubqueryDescription description;
    std::unique_ptr<PreparedNamedSubquery> named;
    std::optional<std::vector<Row>> rows;
    std::unique_ptr<PreparedQuery> paged_query;
    std::unique_ptr<PagedJoinRows> paged_rows;
    std::vector<Row> paged_order;
    std::optional<PagedSqlCells> paged_coordinates;
    std::size_t paged_coordinate_count = 0;
    bool has_null = false;

    [[nodiscard]] const Value* scalar(Value& scratch) const;

    [[nodiscard]] const std::vector<Row>& candidates() const noexcept {
        return paged_rows ? paged_order : *rows;
    }

    [[nodiscard]] const Value& candidate(const Row& row, Value& scratch) const;
    [[nodiscard]] const Value& candidate(std::size_t position, Value& scratch) const;
};

struct SubqueryScope {
    const CatalogState& catalog;
    std::span<const Value> parameters;
    std::size_t& parameter_count;
    std::size_t& work;
    bool published_file;
    DatabaseState* scan_workers;
    std::size_t retained_rows = 0;
    std::size_t retained_bytes = 0;
    std::size_t projection_label_bytes = kMaxQueryBytes;
    PagedJoinSources* paged_join = nullptr;
    std::map<const sql::Select*, SubqueryEntry> entries{};
    bool prune_windows = false;
};

const SubqueryDescription& describe_subquery(const sql::Expression& node, SubqueryScope& scope);
const SubqueryEntry& demand_subquery(const sql::Expression& node, SubqueryScope& scope);
void describe_paged_subquery(const sql::Select& statement, SubqueryEntry& entry, SubqueryScope& scope);
void demand_paged_subquery(SubqueryEntry& entry, SubqueryScope& scope);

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
    std::optional<PagedSqlCells> paged_values;
    std::size_t paged_rows = 0;
    bool ordinal_window = false;
};

struct RelationPlan;
struct CorrelationRow;

/// A checked capture borrows its supplying plan until the prepared statement is destroyed.
struct CorrelationColumn {
    const RelationPlan* owner;
    std::size_t column;
    Type type;
};

/// A checked occurrence in the private scalar plan's exact local schema.
struct BoundScalarColumn {
    const sql::Expression* syntax;
    std::size_t ordinal;
    Type type;
    bool nullable;
};

constexpr std::size_t kMaxBoundScalarNodes = 4096;
constexpr std::size_t kMaxBoundScalarTextBytes = 256 * 1024;

struct BoundScalarBudget {
    std::size_t nodes = kMaxBoundScalarNodes;
    std::size_t text_bytes = kMaxBoundScalarTextBytes;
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
    std::array<BoundScalarColumn, 8> inline_scalar_columns{};
    std::size_t inline_scalar_count = 0;
    std::vector<BoundScalarColumn> scalar_columns;
    bool capture_scalar_columns = false;

    [[nodiscard]] std::span<BoundScalarColumn> scalar_descriptors() noexcept {
        return scalar_columns.empty() ? std::span{inline_scalar_columns}.first(inline_scalar_count)
                                      : std::span{scalar_columns};
    }

    [[nodiscard]] std::span<const BoundScalarColumn> scalar_descriptors() const noexcept {
        return scalar_columns.empty() ? std::span{inline_scalar_columns}.first(inline_scalar_count)
                                      : std::span{scalar_columns};
    }

    void truncate_scalar_descriptors(std::size_t count) noexcept {
        assert(count <= scalar_descriptors().size());
        if (scalar_columns.empty()) {
            inline_scalar_count = count;
        } else {
            scalar_columns.resize(count);
        }
    }

    void discard_scalar_descriptors() noexcept {
        capture_scalar_columns = false;
        inline_scalar_count = 0;
        std::vector<BoundScalarColumn>{}.swap(scalar_columns);
    }

    /// Optional lowering must not introduce a required allocation or binding failure.
    void remember_scalar_column(const sql::Expression& syntax, std::size_t ordinal, Type type,
                                bool nullable) noexcept {
        if (!capture_scalar_columns) {
            return;
        }
        if (scalar_columns.empty() && inline_scalar_count < inline_scalar_columns.size()) {
            inline_scalar_columns[inline_scalar_count++] = {&syntax, ordinal, type, nullable};
            return;
        }
        if (scalar_columns.size() < kMaxBoundScalarNodes) {
            try {
                if (scalar_columns.empty()) {
                    scalar_columns.assign(inline_scalar_columns.begin(), inline_scalar_columns.end());
                    inline_scalar_count = 0;
                }
                scalar_columns.push_back({&syntax, ordinal, type, nullable});
                return;
            } catch (const std::bad_alloc&) {
                // Continue the original binding without optional descriptors.
            }
        }
        discard_scalar_descriptors();
    }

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
        !(node.kind == Kind::binary && node.children.size() == 2 && read_row_comparison(node.name))) {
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
        const auto ordinal = bind_column(*table, node, bindings.relation_name);
        const auto type = source_column_type(*table, ordinal, bindings.source_types);
        bindings.remember_scalar_column(node, ordinal, type, table->columns[ordinal].nullable);
        return type;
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
        auto domain = types.front();
        for (const auto bound : std::span(types).subspan(1)) {
            bind_comparison_domain(domain, bound);
        }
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

/// Bound each signed operand before adding, including speculative exact folds.
[[nodiscard]] constexpr bool bigint_add_fits(std::int64_t left, std::int64_t right) noexcept {
    return (right <= 0 || left <= std::numeric_limits<std::int64_t>::max() - right) &&
           (right >= 0 || left >= std::numeric_limits<std::int64_t>::min() - right);
}

std::int64_t checked_add(std::int64_t left, std::int64_t right) {
    if (!bigint_add_fits(left, right)) {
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

/// Map increasing live RowIds to staged ordinals without retaining fragmented runs in memory.
class PagedJoinRowIds {
  public:
    explicit PagedJoinRowIds(std::size_t row_limit) noexcept : row_limit_(row_limit) {}

    void append(std::uint64_t id) {
        if (id <= last_ || size_ >= row_limit_) {
            fail("SQL row identities are out of order or exceed their extent", ErrorCode::corruption);
        }
        if (size_ == 0) {
            first_ = id;
        } else if (id - last_ != 1) {
            if (!runs_) {
                runs_.emplace(row_limit_);
                append_run(0, 0);
            }
            append_run(id - first_, size_);
        }
        last_ = id;
        ++size_;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return size_;
    }

    [[nodiscard]] std::optional<std::size_t> ordinal_of(std::uint64_t id) const {
        if (size_ == 0 || id < first_ || id > last_) {
            return std::nullopt;
        }
        const auto relative = id - first_;
        if (!runs_) {
            return static_cast<std::size_t>(relative);
        }
        const auto count = runs_->identities.size();
        const auto coordinates = std::views::iota(std::size_t{0}, count);
        const auto upper = std::ranges::upper_bound(coordinates, relative, {}, [&](std::size_t run) {
            return checked_result(runs_->identities.at(run));
        });
        if (upper == coordinates.begin()) {
            fail("private row identity runs omit their first ordinal", ErrorCode::corruption);
        }
        const auto previous = *(upper - 1);
        const auto start = checked_result(runs_->ordinals.at(previous));
        const auto boundary = upper == coordinates.end() ? size_ : checked_result(runs_->ordinals.at(*upper));
        const auto identity = checked_result(runs_->identities.at(previous));
        if (identity > relative || start >= boundary || boundary > size_) {
            fail("private row identity run differs from its stage", ErrorCode::corruption);
        }
        const auto offset = relative - identity;
        return offset < boundary - start ? std::optional{static_cast<std::size_t>(start + offset)}
                                         : std::nullopt;
    }

  private:
    struct Runs {
        explicit Runs(std::size_t row_limit) noexcept
            : identities(row_limit, std::numeric_limits<std::uint64_t>::max()),
              ordinals(row_limit, row_limit) {}

        PagedRowOffsets identities;
        PagedRowOffsets ordinals;
    };

    void append_run(std::uint64_t identity, std::size_t ordinal) {
        if (auto added = runs_->identities.append(identity); !added) {
            throw ExecutionFailure{std::move(added.error())};
        }
        if (auto added = runs_->ordinals.append(ordinal); !added) {
            throw ExecutionFailure{std::move(added.error())};
        }
    }

    std::size_t row_limit_;
    std::optional<Runs> runs_;
    std::size_t size_ = 0;
    std::uint64_t first_ = 0;
    std::uint64_t last_ = 0;
};

/// Own a bounded resident prefix or checked private row frames.
struct PairFoldColumns {
    std::size_t group;
    std::size_t sum;
};

struct GroupSumProof {
    std::size_t representative = 0;
    std::size_t count = 0;
    std::size_t column = 0;
    std::int64_t sum = 0;
    std::size_t first_overflow = 0;
};

struct TerminalGroupOrder {
    static constexpr std::size_t kMaxGroups = 16;
    std::array<const GroupSumProof*, kMaxGroups> groups{};
    std::size_t size = 0;
    std::size_t work = 0;
};

class PagedJoinRows {
    static constexpr unsigned kPairFieldBits = 20;
    static constexpr auto kPairFieldMask = (std::uint64_t{1} << kPairFieldBits) - 1;
    static constexpr std::size_t kMaxPairDepth = 3;
    static_assert(kMaxRows <= kPairFieldMask);

    struct PairFold {
        static constexpr std::size_t kMaxRightRows = TerminalGroupOrder::kMaxGroups;
        static_assert(std::in_range<std::uint32_t>(kMaxQueryRows));

        struct Bucket {
            std::int64_t key = 0;
            GroupSumProof proof;
            std::uint64_t representative_pair = 0;
        };

        PairFoldColumns columns;
        std::array<Bucket, kMaxRightRows> buckets{};
        std::array<std::optional<std::size_t>, kMaxRightRows> by_right{};
        std::array<std::size_t, kMaxRightRows> insertion_order{};
        std::array<std::array<std::uint32_t, kMaxRightRows>, kMaxRightRows> repeats{};
        std::size_t representatives = 0;
        std::size_t groups = 0;
        std::size_t count = 0;

        [[nodiscard]] bool record_key(std::size_t right, std::int64_t key) noexcept {
            if (right >= by_right.size() || by_right[right]) {
                return false;
            }
            std::size_t group = 0;
            while (group < groups && buckets[group].key != key) {
                ++group;
            }
            if (group == groups) {
                if (groups == buckets.size()) {
                    return false;
                }
                buckets[group].key = key;
                buckets[group].proof.column = columns.sum;
                ++groups;
            }
            by_right[right] = group;
            return true;
        }

        [[nodiscard]] bool append(std::size_t ordinal, std::size_t right, std::int64_t cell,
                                  std::uint64_t pair) noexcept {
            if (right >= by_right.size() || !by_right[right]) {
                return false;
            }
            const auto group = *by_right[right];
            auto& proof = buckets[group].proof;
            if (proof.count++ == 0) {
                assert(representatives < groups);
                insertion_order[representatives++] = group;
                proof.representative = ordinal;
                buckets[group].representative_pair = pair;
            } else {
                assert(representatives != 0 && count < kMaxQueryRows);
                ++repeats[representatives - 1][group];
            }
            if (proof.first_overflow == 0) {
                if (bigint_add_fits(proof.sum, cell)) {
                    proof.sum += cell;
                } else {
                    proof.first_overflow = proof.count;
                }
            }
            ++count;
            return true;
        }

        [[nodiscard]] std::optional<std::uint64_t> representative_pair(std::size_t ordinal) const noexcept {
            for (const auto& bucket : std::span{buckets}.first(groups)) {
                if (bucket.proof.count != 0 && bucket.proof.representative == ordinal) {
                    return bucket.representative_pair;
                }
            }
            return std::nullopt;
        }

        enum class Replay { optional, required };

        /// Recreate the qualified native map topology only at representative insertions.
        [[nodiscard]] std::optional<TerminalGroupOrder> ordered_groups(std::size_t budget,
                                                                       Replay mode) const {
            TerminalGroupOrder result;
            const auto less = [&](std::int64_t left, std::int64_t right) {
                if (mode == Replay::required && result.work == budget) {
                    reject_execution_work();
                }
                ++result.work;
                return left < right;
            };
            std::map<std::int64_t, const GroupSumProof*, std::remove_cvref_t<decltype(less)>> order(less);
            std::array<std::size_t, kMaxRightRows> accounted{};
            for (std::size_t phase = 0; phase < representatives; ++phase) {
                const auto group = insertion_order[phase];
                const auto& bucket = buckets[group];
                auto& inserted = order[bucket.key];
                if (inserted || bucket.proof.count == 0 || result.work > budget) {
                    return std::nullopt;
                }
                inserted = &bucket.proof;
                accounted[group] = 1;
                for (std::size_t repeated = 0; repeated < groups; ++repeated) {
                    const auto visits = repeats[phase][repeated];
                    if (visits == 0) {
                        continue;
                    }
                    const auto& existing = buckets[repeated];
                    const auto before = result.work;
                    const auto* proof = order[existing.key];
                    const auto debit = result.work - before;
                    if (proof != &existing.proof || debit == 0 || result.work > budget ||
                        visits > proof->count - accounted[repeated]) {
                        return std::nullopt;
                    }
                    if (visits - 1 > (budget - result.work) / debit) {
                        if (mode == Replay::required) {
                            reject_execution_work();
                        }
                        return std::nullopt;
                    }
                    result.work += (visits - 1) * debit;
                    accounted[repeated] += visits;
                }
            }
            for (std::size_t group = 0; group < groups; ++group) {
                if (accounted[group] != buckets[group].proof.count) {
                    return std::nullopt;
                }
            }
            for (const auto& entry : order) {
                result.groups[result.size++] = entry.second;
            }
            return result;
        }
    };

    struct PairedRows {
        const PagedJoinRows* left;
        const PagedJoinRows* right;
        // The coordinate pages retire before either exclusively owned child.
        std::unique_ptr<PagedJoinRows> owned_left;
        std::unique_ptr<PagedJoinRows> owned_right;
        // A complete terminal dense fold needs only its first pair for each distinct key.
        std::optional<PagedSqlCells> coordinates;
        std::size_t depth;
        std::size_t count = 0;
        mutable std::optional<std::size_t> cached_row{};
        mutable std::pair<std::size_t, std::size_t> cached_pair{};
        std::optional<PairFold> fold{};
    };

  public:
    enum class Access { indexed, sequential };

    PagedJoinRows(std::size_t width, std::size_t bytes, std::size_t max_rows,
                  ResidentOperatorBudget* authority = nullptr, std::optional<std::size_t> primary = {},
                  std::size_t consolidated = 0, PagedTableCursor* point_source = nullptr,
                  Access access = Access::indexed, bool dense_source = false)
        : width_(width), max_rows_(max_rows), byte_limit_(spool_limit(bytes, max_rows)),
          dense_stride_(dense_source ? PagedRowSpool::kRecordOverhead + width * kCatalogBigintCellBytes : 0),
          primary_(primary), consolidated_(consolidated), point_source_(point_source), row_ids_(max_rows),
          resident_(authority), dense_resident_(width, authority) {
        assert(!dense_source ||
               (access == Access::indexed && storage::paged::inline_bigint_row_extent(width) != 0));
        if (access == Access::indexed) {
            offsets_.emplace(max_rows_, byte_limit_);
        }
    }

    /// Borrow an immutable transaction-private relation without copying its rows.
    explicit PagedJoinRows(PagedSelectTable source) noexcept
        : width_(source.columns.size()), max_rows_(source.row_count), byte_limit_(0), dense_stride_(0),
          consolidated_(0), point_source_(nullptr), override_(source), row_ids_(source.row_count),
          dense_resident_(width_, nullptr) {}

    [[nodiscard]] std::size_t size() const noexcept {
        if (combined_ && combined_->memory) {
            return combined_->memory->size();
        }
        if (override_) {
            return override_->row_count;
        }
        if (borrowed_small_) {
            return borrowed_small_->row_ids.size();
        }
        if (pairs_) {
            return pairs_->count;
        }
        return has_spooled_payload() ? spooled_rows_
               : dense_stride_ != 0  ? dense_resident_.size()
                                     : resident_.size();
    }

    [[nodiscard]] bool spools_rows() const noexcept {
        return override_.has_value() || has_spooled_payload() || pairs_.has_value();
    }

    [[nodiscard]] bool stores_pairs() const noexcept {
        return pairs_.has_value();
    }

    [[nodiscard]] bool stores_dense_rows() const noexcept {
        return dense_stride_ != 0 && !pairs_;
    }

    /// Consider coordinate storage only for complete operands and an admitted bounded tree.
    [[nodiscard]] bool prefers_pairs(const PagedJoinRows& left, const PagedJoinRows& right,
                                     bool private_operand) const noexcept {
        if (left.override_ || right.override_ || pair_depth(left) >= kMaxPairDepth ||
            pair_depth(right) >= kMaxPairDepth || left.size() == 0 || right.size() == 0) {
            return false;
        }
        const auto resident_rows = ResidentOperatorRows::kMaxBytes / (sizeof(Row) + width_ * sizeof(Value));
        if (left.size() <= resident_rows / right.size()) {
            return false;
        }
        // Small derived windows are cheaper to materialize than to retain a private child tree.
        const auto dense_rows = ResidentOperatorRows::kMaxBytes / (width_ * sizeof(std::int64_t));
        return !private_operand || std::max(left.size(), right.size()) > dense_rows;
    }

    /// Borrow completed operands; the caller retains private children after matching succeeds.
    void prefer_pair_storage(const PagedJoinRows& left, const PagedJoinRows& right, std::size_t row_limit,
                             std::optional<PairFoldColumns> fold) {
        assert(!override_ && !borrowed_small_ && offsets_ && size() == 0 && !point_source_ && !primary_ &&
               row_limit <= max_rows_);
        assert(prefers_pairs(left, right, false) && width_ == left.width_ + right.width_);
        const bool bounded_fold = fold && right.size() <= PairFold::kMaxRightRows;
        const bool representatives_only =
            bounded_fold && left.stores_dense_rows() && right.stores_dense_rows();
        std::optional<PagedSqlCells> coordinates;
        if (!representatives_only) {
            auto opened = PagedSqlCells::open(row_limit);
            if (!opened) {
                return;
            }
            coordinates.emplace(std::move(*opened));
        }
        pairs_.emplace(PairedRows{&left,
                                  &right,
                                  {},
                                  {},
                                  std::move(coordinates),
                                  1 + std::max(pair_depth(left), pair_depth(right))});
        if (bounded_fold) {
            pairs_->fold.emplace(PairFold{*fold});
        }
    }

    /// The successful matcher has finished borrowing its distinct private children.
    void retain_pair_operands(std::unique_ptr<PagedJoinRows> left,
                              std::unique_ptr<PagedJoinRows> right) noexcept {
        assert(pairs_ && !pairs_->owned_left && !pairs_->owned_right);
        assert((!left || pairs_->left == left.get()) && (!right || pairs_->right == right.get()));
        if (pairs_->count == 0) {
            pairs_.reset();
            return;
        }
        pairs_->owned_left = std::move(left);
        pairs_->owned_right = std::move(right);
    }

    /// Record only keys already checked by the signed resident matcher.
    void record_fold_key(std::size_t right, std::int64_t key) {
        if (pairs_ && pairs_->fold && !pairs_->fold->record_key(right, key)) {
            if (!pairs_->coordinates) {
                fail("private JOIN fold key differs from its operand", ErrorCode::corruption);
            }
            pairs_->fold.reset();
        }
    }

    [[nodiscard]] bool has_terminal_fold(std::size_t column) const noexcept {
        return pairs_ && pairs_->fold && pairs_->fold->columns.group == column &&
               pairs_->fold->count == pairs_->count;
    }

    [[nodiscard]] std::optional<TerminalGroupOrder> terminal_group_order(std::size_t column,
                                                                         std::size_t budget) const {
        if (pairs_ && !pairs_->coordinates) {
            if (!has_terminal_fold(column)) {
                fail("private JOIN fold differs from its completed stage", ErrorCode::corruption);
            }
            // No member replay remains. Settle a failing comparison prefix before any later
            // map allocation, and let mandatory allocation errors reach the statement boundary.
            auto order = pairs_->fold->ordered_groups(budget, PairFold::Replay::required);
            if (!order) {
                fail("private JOIN fold differs from its group order", ErrorCode::corruption);
            }
            return order;
        }
        if (!platform::has_qualified_comparison_work() || !has_terminal_fold(column)) {
            return std::nullopt;
        }
        try {
            return pairs_->fold->ordered_groups(budget, PairFold::Replay::optional);
        } catch (const std::bad_alloc&) {
            // The optional fold retains all member coordinates for ordinary grouping.
            return std::nullopt;
        }
    }

    /// Called only after the completed matcher and ordinary group collection.
    [[nodiscard]] const GroupSumProof& proven_group_sum(std::size_t representative, std::size_t count) const {
        assert(pairs_ && pairs_->fold && pairs_->fold->count == size());
        const auto& fold = *pairs_->fold;
        for (std::size_t group = 0; group < fold.groups; ++group) {
            const auto& proof = fold.buckets[group].proof;
            if (proof.count == count && proof.representative == representative) {
                return proof;
            }
        }
        fail("private JOIN fold differs from group membership", ErrorCode::corruption);
    }

    /// Publish an exact pair only after the common JOIN row and cell admission.
    void append_pair(std::size_t left, std::size_t right) {
        assert(pairs_);
        if (left >= pairs_->left->size() || right >= pairs_->right->size() || left > kPairFieldMask ||
            right > kPairFieldMask) {
            fail("private JOIN pair exceeds its source extent", ErrorCode::corruption);
        }
        const auto encoded = (std::uint64_t{left} << kPairFieldBits) | std::uint64_t{right};
        if (pairs_->coordinates) {
            if (auto added = pairs_->coordinates->write(pairs_->count, static_cast<std::int64_t>(encoded));
                !added) {
                throw ExecutionFailure{std::move(added.error())};
            }
        }
        const auto ordinal = pairs_->count++;
        if (auto& fold = pairs_->fold) {
            const auto cell = pairs_->left->cached_bigint(left, fold->columns.sum);
            if (!cell || !fold->append(ordinal, right, *cell, encoded)) {
                if (!pairs_->coordinates) {
                    fail("private JOIN fold differs from its emitted pair", ErrorCode::corruption);
                }
                fold.reset();
            }
        }
    }

    [[nodiscard]] std::optional<std::size_t> ordered_primary() const noexcept {
        return consolidated_ != 0 && consolidated_ != size() ? std::nullopt : primary_;
    }

    [[nodiscard]] std::optional<std::size_t> point_column() const noexcept {
        return point_source_ ? point_source_->row_only_primary_column() : std::nullopt;
    }

    [[nodiscard]] MemoryPrimaryKeyProbe probe_primary(std::size_t column, const Value& key) const {
        assert(point_column() == column && (borrowed_small_ || row_ids_.size() == size()));
        if (std::holds_alternative<std::monostate>(key)) {
            return {true, {}};
        }
        Value scratch;
        if (const auto identity = checked_result(point_source_->find_staged_primary_identity(key))) {
            const auto ordinal = staged_identity(*identity);
            if (!ordinal || value(*ordinal, column, scratch) != key) {
                fail("paged primary index differs from its staged row", ErrorCode::corruption);
            }
            return {true, ordinal};
        }
        for (std::size_t ordinal = 0; ordinal < size(); ++ordinal) {
            if (value(ordinal, column, scratch) == key) {
                fail("paged primary index omits a matching staged row", ErrorCode::corruption);
            }
        }
        return {true, {}};
    }

    /// Borrow the immutable native binding after the cursor has admitted its exact ended state.
    void borrow_small_dense(PagedTableCursor::SmallDenseSource source) {
        assert(stores_dense_rows() && size() == 0 && !has_spooled_payload() && !borrowed_small_);
        const auto count = source.row_ids.size();
        if (width_ == 0 || count > max_rows_ || source.cells.size() % width_ != 0 ||
            source.cells.size() / width_ != count) {
            fail("private SQL source differs from its retained extent", ErrorCode::corruption);
        }
        if (point_source_ && count != 0 &&
            (source.row_ids.front() == 0 ||
             std::ranges::adjacent_find(source.row_ids, std::greater_equal{}) != source.row_ids.end())) {
            fail("SQL row identities are out of order or exceed their extent", ErrorCode::corruption);
        }
        for (std::size_t row = 0; row < count && primary_; ++row) {
            observe_primary(source.cells[row * width_ + *primary_]);
        }
        borrowed_small_ = source;
    }

    /// One final sequential receiver across both operands. Ordinary staging keeps its own limits.
    void begin_union_all(std::vector<Row>* memory) noexcept {
        assert(size() == 0 && !offsets_ && !combined_);
        combined_.emplace(CombinedAnswer{memory, 0});
    }

    void append(Row row, std::uint64_t row_id = 0) {
        assert(row.values.size() == width_);
        if (combined_) {
            admit_select_row(size(), width_);
            for (const auto& cell : row.values) {
                account_select_cell(cell, kMaxQueryBytes, combined_->bytes);
            }
            if (combined_->memory) {
                combined_->memory->push_back(std::move(row));
                return;
            }
        }
        if (stores_dense_rows()) {
            cached_.reset();
            dense_cache_.resize(width_);
            for (std::size_t column = 0; column < width_; ++column) {
                const auto* cell = std::get_if<std::int64_t>(&row.values[column]);
                if (!cell) {
                    fail("private SQL source has invalid BIGINT cell", ErrorCode::corruption);
                }
                dense_cache_[column] = *cell;
            }
            append_dense(std::span<const std::int64_t>{dense_cache_}, row_id);
            return;
        }
        admit_row(row_id);
        if (primary_) {
            const auto* key = std::get_if<std::int64_t>(&row.values[*primary_]);
            observe_primary(key ? std::optional{*key} : std::nullopt);
        }
        if (!has_spooled_payload()) {
            if (resident_.try_append(row)) {
                return;
            }
            promote();
        }
        write(row);
    }

    /// Consume a complete checked cursor input before its temporary stream expires.
    template <typename Cells>
        requires(std::same_as<Cells, std::span<const std::int64_t>> ||
                 std::same_as<Cells, storage::paged::CheckedInlineBigintStream>)
    void append_dense(Cells cells, std::uint64_t row_id = 0) {
        assert(stores_dense_rows() && cells.size() == width_);
        const auto cell = [&](std::size_t column) {
            if constexpr (std::same_as<Cells, storage::paged::CheckedInlineBigintStream>) {
                return checked_result(cells.at(column));
            } else {
                return cells[column];
            }
        };
        admit_row(row_id);
        if (primary_) {
            observe_primary(cell(*primary_));
        }
        if (!has_spooled_payload()) {
            if (dense_resident_.try_append([&](std::span<std::int64_t> output) {
                    if constexpr (std::same_as<Cells, storage::paged::CheckedInlineBigintStream>) {
                        if (auto copied = cells.copy_strided(output, 1); !copied) {
                            throw ExecutionFailure{std::move(copied.error())};
                        }
                    } else {
                        std::ranges::copy(cells, output.begin());
                    }
                })) {
                return;
            }
            promote();
        }
        write_dense(cells);
    }

    /// Copy an admitted nonnullable operand without allocating boxed row values.
    void copy_bigints(std::size_t ordinal, std::span<std::int64_t> output) const {
        assert(ordinal < size() && output.size() == width_);
        if (pairs_) {
            const auto [left, right] = pair_at(ordinal);
            const auto left_width = pairs_->left->width_;
            pairs_->left->copy_bigints(left, output.first(left_width));
            pairs_->right->copy_bigints(right, output.subspan(left_width));
            return;
        }
        if (stores_dense_rows()) {
            std::ranges::copy(dense_row(ordinal), output.begin());
            return;
        }
        Value scratch;
        for (std::size_t column = 0; column < width_; ++column) {
            const auto* cell = std::get_if<std::int64_t>(&value(ordinal, column, scratch));
            if (!cell) {
                fail("private SQL source has invalid BIGINT cell", ErrorCode::corruption);
            }
            output[column] = *cell;
        }
    }

  private:
    template <typename Cells>
        requires(std::same_as<Cells, std::span<const std::int64_t>> ||
                 std::same_as<Cells, storage::paged::CheckedInlineBigintStream>)
    void write_dense(Cells cells) {
        if (typed_pages_) {
            cached_.reset();
            if constexpr (std::same_as<Cells, storage::paged::CheckedInlineBigintStream>) {
                if (auto copied = cells.copy_strided(dense_cache_, 1); !copied) {
                    throw ExecutionFailure{std::move(copied.error())};
                }
                append_typed_row(dense_cache_);
            } else {
                append_typed_row(cells);
            }
        } else {
            admit_frame(checked_result(spool_->append_bigints(cells, 0)));
        }
    }

  public:
    /// Resolve an exact ordinal on an indexed source.
    [[nodiscard]] Row read_row(std::size_t ordinal) const {
        assert(ordinal < size());
        if (override_) {
            return checked_width(checked_result(override_->read_row(override_->owner, ordinal)));
        }
        if (pairs_) {
            Row row;
            row.values.reserve(width_);
            Value scratch;
            for (std::size_t column = 0; column < width_; ++column) {
                row.values.push_back(value(ordinal, column, scratch));
            }
            return row;
        }
        assert(offsets_);
        if (dense_stride_ != 0) {
            Row row;
            row.values.reserve(width_);
            for (const auto cell : dense_row(ordinal)) {
                row.values.emplace_back(cell);
            }
            return row;
        }
        if (!has_spooled_payload()) {
            return resident_[ordinal];
        }
        const auto offset = frame_offset(ordinal);
        return checked_width(checked_result(spool_->read(offset)));
    }

    /// Resolve the next row of a forward-only result at its admitted frame boundary.
    [[nodiscard]] Row read_next(std::size_t ordinal, std::uint64_t& offset) const {
        assert(!override_ && !pairs_ && !offsets_ && ordinal < size());
        if (!spool_) {
            return resident_[ordinal];
        }
        auto successor = offset;
        auto row = checked_width(checked_result(spool_->read(offset, &successor)));
        offset = successor;
        return row;
    }

    /// Borrow completed resident rows. A spooled cell copies into the caller's scratch.
    [[nodiscard]] const Value& value(std::size_t ordinal, std::size_t column, Value& scratch) const {
        assert(ordinal < size() && column < width_);
        if (pairs_ || dense_stride_ != 0) {
            scratch = bigint_value(ordinal, column);
            return scratch;
        }
        if (!spools_rows()) {
            return resident_[ordinal].values[column];
        }
        if (cached_ != ordinal) {
            cache_ = read_row(ordinal);
            cached_ = ordinal;
        }
        scratch = cache_.values[column];
        return scratch;
    }

    /// Resolve a checked nonnullable cell without boxing at each coordinate level.
    [[nodiscard]] std::int64_t bigint_value(std::size_t ordinal, std::size_t column) const {
        assert(ordinal < size() && column < width_);
        if (pairs_) {
            const auto [left, right] = pair_at(ordinal);
            const auto left_width = pairs_->left->width_;
            return column < left_width ? pairs_->left->bigint_value(left, column)
                                       : pairs_->right->bigint_value(right, column - left_width);
        }
        if (dense_stride_ != 0) {
            return dense_row(ordinal)[column];
        }
        Value scratch;
        const auto* key = std::get_if<std::int64_t>(&value(ordinal, column, scratch));
        if (!key) {
            fail("private JOIN pair source has invalid BIGINT cell", ErrorCode::corruption);
        }
        return *key;
    }

  private:
    static_assert(PagedSqlCells::kMaxDenseEntries == kMaxCells);

    [[nodiscard]] bool has_spooled_payload() const noexcept {
        return spool_.has_value() || typed_pages_.has_value();
    }

    [[nodiscard]] std::span<const std::int64_t> dense_row(std::size_t ordinal) const {
        assert(stores_dense_rows() && ordinal < size());
        if (borrowed_small_) {
            return borrowed_small_->cells.subspan(ordinal * width_, width_);
        }
        if (!has_spooled_payload()) {
            return dense_resident_.row(ordinal);
        }
        load_dense(ordinal);
        return dense_cache_;
    }

    /// A matcher may reuse an already checked complete row without faulting any new frame.
    [[nodiscard]] std::optional<std::int64_t> cached_bigint(std::size_t ordinal,
                                                            std::size_t column) const noexcept {
        if (override_ || pairs_ || ordinal >= size() || column >= width_) {
            return std::nullopt;
        }
        if (has_spooled_payload() && cached_ != ordinal) {
            return std::nullopt;
        }
        if (dense_stride_ != 0) {
            return has_spooled_payload()
                       ? (column < dense_cache_.size() ? std::optional{dense_cache_[column]} : std::nullopt)
                       : std::optional{dense_row(ordinal)[column]};
        }
        const auto& cells = spool_ ? cache_.values : resident_[ordinal].values;
        if (column < cells.size()) {
            if (const auto* cell = std::get_if<std::int64_t>(&cells[column])) {
                return *cell;
            }
        }
        return std::nullopt;
    }

    void admit_row(std::uint64_t row_id) {
        assert(!override_ && !pairs_ && !borrowed_small_);
        if (size() >= max_rows_) {
            fail("private SQL row count exceeds limit", ErrorCode::limit);
        }
        if (point_source_) {
            row_ids_.append(row_id);
        }
    }

    [[nodiscard]] static std::size_t pair_depth(const PagedJoinRows& rows) noexcept {
        return rows.pairs_ ? rows.pairs_->depth : 0;
    }

    [[nodiscard]] std::optional<std::size_t> staged_identity(std::uint64_t identity) const {
        if (!borrowed_small_) {
            return row_ids_.ordinal_of(identity);
        }
        const auto ids = borrowed_small_->row_ids;
        const auto found = std::ranges::lower_bound(ids, identity);
        return found != ids.end() && *found == identity
                   ? std::optional{static_cast<std::size_t>(found - ids.begin())}
                   : std::nullopt;
    }

    void observe_primary(std::optional<std::int64_t> key) {
        assert(primary_);
        if (!key || (last_primary_ && *last_primary_ >= *key)) {
            primary_.reset();
        } else {
            last_primary_ = *key;
        }
    }

    [[nodiscard]] std::uint64_t frame_offset(std::size_t ordinal) const {
        assert(offsets_);
        if (dense_stride_ != 0) {
            return checked_result(core::checked_multiply(ordinal, dense_stride_));
        }
        return checked_result(offsets_->at(ordinal));
    }

    void load_dense(std::size_t ordinal) const {
        assert(dense_stride_ != 0 && has_spooled_payload());
        if (cached_ == ordinal) {
            return;
        }
        cached_.reset();
        if (typed_pages_) {
            const auto first = checked_result(core::checked_multiply(ordinal, width_));
            if (auto read = typed_pages_->read_range(first, dense_cache_); !read) {
                throw ExecutionFailure{std::move(read.error())};
            }
            cached_ = ordinal;
            return;
        }
        const auto frame = checked_result(spool_->read_bigint_stream(frame_offset(ordinal), width_));
        if (frame.id != 0 || frame.width() != width_) {
            fail("private SQL row has invalid width", ErrorCode::corruption);
        }
        dense_cache_.resize(width_);
        if (const auto* stream = std::get_if<storage::paged::CheckedInlineBigintStream>(&frame.cells)) {
            if (auto copied = stream->copy_strided(dense_cache_, 1); !copied) {
                throw ExecutionFailure{std::move(copied.error())};
            }
        } else {
            const auto& row = std::get<Row>(frame.cells);
            for (std::size_t column = 0; column < width_; ++column) {
                const auto* value = std::get_if<std::int64_t>(&row.values[column]);
                if (!value) {
                    fail("private SQL source has invalid BIGINT cell", ErrorCode::corruption);
                }
                dense_cache_[column] = *value;
            }
        }
        cached_ = ordinal;
    }

    [[nodiscard]] std::pair<std::size_t, std::size_t> pair_at(std::size_t ordinal) const {
        assert(pairs_ && ordinal < pairs_->count);
        if (pairs_->cached_row != ordinal) {
            std::uint64_t encoded = 0;
            if (pairs_->coordinates) {
                encoded = static_cast<std::uint64_t>(checked_result(pairs_->coordinates->read(ordinal)));
            } else {
                assert(pairs_->fold);
                const auto representative = pairs_->fold->representative_pair(ordinal);
                if (!representative) {
                    fail("private JOIN fold omits its representative", ErrorCode::corruption);
                }
                encoded = *representative;
            }
            const auto left = static_cast<std::size_t>(encoded >> kPairFieldBits);
            const auto right = static_cast<std::size_t>(encoded & kPairFieldMask);
            if (left >= pairs_->left->size() || right >= pairs_->right->size()) {
                fail("private JOIN pair exceeds its source extent", ErrorCode::corruption);
            }
            pairs_->cached_row = ordinal;
            pairs_->cached_pair = {left, right};
        }
        return pairs_->cached_pair;
    }

    [[nodiscard]] Row checked_width(Row row) const {
        if (row.values.size() != width_) {
            fail("private SQL row has invalid width", ErrorCode::corruption);
        }
        return row;
    }

    [[nodiscard]] static std::uint64_t spool_limit(std::size_t bytes, std::size_t rows) {
        const auto frames = checked_result(core::checked_multiply(rows, PagedRowSpool::kRecordOverhead));
        return checked_result(core::checked_add(bytes, frames));
    }

    void admit_frame(std::uint64_t offset) {
        if (dense_stride_ != 0) {
            if (offset != frame_offset(spooled_rows_)) {
                fail("private SQL frame stride differs", ErrorCode::corruption);
            }
        } else if (offsets_) {
            if (auto added = offsets_->append(offset); !added) {
                throw ExecutionFailure{std::move(added.error())};
            }
        }
        ++spooled_rows_;
    }

    void append_typed_row(std::span<const std::int64_t> cells) {
        assert(typed_pages_ && cells.size() == width_);
        const auto first = checked_result(core::checked_multiply(spooled_rows_, width_));
        if (auto written = typed_pages_->write_range(first, cells); !written) {
            throw ExecutionFailure{std::move(written.error())};
        }
        ++spooled_rows_;
    }

    void write(const Row& row) {
        assert(dense_stride_ == 0);
        admit_frame(checked_result(spool_->append(row)));
    }

    /// Rows remain unpublished while each prefix frame is written in encounter order.
    void promote() {
        if (dense_stride_ != 0) {
            const auto rows = std::min(max_rows_, kMaxCells / width_);
            // The complete checked dense cursor admits this exact fixed-width shape.
            if (auto pages = PagedSqlCells::open_dense(rows * width_)) {
                dense_cache_.resize(width_);
                typed_pages_.emplace(std::move(*pages));
            }
        }
        if (!typed_pages_) {
            const auto transfer =
                offsets_ ? PagedRowSpool::TransferMode::windowed : PagedRowSpool::TransferMode::direct;
            spool_.emplace(checked_result(
                PagedRowSpool::open(byte_limit_, PagedRowSpool::IdentityMode::values_only, transfer)));
        }
        if (dense_stride_ != 0) {
            for (std::size_t ordinal = 0; ordinal < dense_resident_.size(); ++ordinal) {
                write_dense(dense_resident_.row(ordinal));
            }
            dense_resident_.clear();
        } else {
            for (const auto& row : resident_.span()) {
                write(row);
            }
            resident_.clear();
        }
    }

    struct CombinedAnswer {
        std::vector<Row>* memory; // Borrowed only until the two synchronous calls return.
        std::size_t bytes;
    };

    std::optional<CombinedAnswer> combined_;
    const std::size_t width_;
    const std::size_t max_rows_;
    const std::uint64_t byte_limit_;
    const std::size_t dense_stride_;
    std::optional<std::size_t> primary_;
    const std::size_t consolidated_;
    PagedTableCursor* const point_source_;
    std::optional<PagedSelectTable> override_;
    std::optional<PagedTableCursor::SmallDenseSource> borrowed_small_;
    std::optional<PairedRows> pairs_;
    PagedJoinRowIds row_ids_;
    std::optional<std::int64_t> last_primary_;
    ResidentOperatorRows resident_;
    ResidentBigintRows dense_resident_;
    mutable std::optional<PagedRowSpool> spool_;
    mutable std::optional<PagedSqlCells> typed_pages_;
    std::size_t spooled_rows_ = 0;
    std::optional<PagedRowOffsets> offsets_;
    mutable std::optional<std::size_t> cached_;
    mutable Row cache_;
    mutable std::vector<std::int64_t> dense_cache_;
};

const Value* SubqueryEntry::scalar(Value& scratch) const {
    if (paged_rows) {
        return paged_rows->size() == 0 ? nullptr : &paged_rows->value(0, 0, scratch);
    }
    return rows->empty() ? nullptr : &rows->front().values.front();
}

const Value& SubqueryEntry::candidate(const Row& row, Value& scratch) const {
    if (paged_rows) {
        const auto ordinal = static_cast<std::size_t>(std::get<std::int64_t>(row.values.front()));
        return paged_rows->value(ordinal, 0, scratch);
    }
    return row.values.front();
}

const Value& SubqueryEntry::candidate(std::size_t position, Value& scratch) const {
    const auto ordinal = checked_result(paged_coordinates->read(position));
    if (ordinal < 0 || static_cast<std::uint64_t>(ordinal) >= paged_rows->size()) {
        fail("invalid private subquery candidate ordinal", ErrorCode::corruption);
    }
    return paged_rows->value(static_cast<std::size_t>(ordinal), 0, scratch);
}

void finish_scan_step(PagedSelectGate* gate);

/// Bind named schemas in ordinary lookup order and stage each reached table once.
class PagedJoinSources {
  public:
    PagedJoinSources(const storage::paged::File& file, std::shared_ptr<const storage::paged::RootEpoch> epoch,
                     PagedJoinRangeCache& ranges, const PagedOrderedRangeCache& ordered_ranges,
                     PagedTableBindingCache& bindings, const PagedSelectOverlay* overlay,
                     std::size_t resident_bytes, PagedSelectGate* file_gate)
        : file_(file), epoch_(std::move(epoch)), ranges_(ranges), ordered_ranges_(ordered_ranges),
          bindings_(bindings), overlay_(overlay), gate_(file_gate), residency_(resident_bytes) {}

    [[nodiscard]] const storage::paged::RootEpoch& epoch() const noexcept {
        return *epoch_;
    }

    [[nodiscard]] PagedJoinRangeCache& ranges() const noexcept {
        return ranges_;
    }

    [[nodiscard]] const PagedOrderedRangeCache& ordered_ranges() const noexcept {
        return ordered_ranges_;
    }

    [[nodiscard]] ResidentOperatorBudget& resident_budget() noexcept {
        return residency_;
    }

    /// Share one statement quantum across settled source, JOIN, group and ranking steps.
    void finish_step() const {
        finish_scan_step(gate_);
    }

    [[nodiscard]] bool
    owns_epoch(const std::weak_ptr<const storage::paged::RootEpoch>& owner) const noexcept {
        return owner.lock().get() == epoch_.get() && !owner.owner_before(epoch_) &&
               !epoch_.owner_before(owner);
    }

    [[nodiscard]] const Table& table(const std::string& name) {
        auto found = sources_.find(name);
        if (found == sources_.end()) {
            const auto replacement = overlay_ ? (*overlay_)(name) : std::nullopt;
            std::optional<PagedTableCursor> cursor;
            std::span<const Column> columns;
            if (replacement) {
                columns = replacement->columns;
                if (!replacement->owner || !replacement->read_row || columns.empty() ||
                    columns.size() > kMaxColumns || replacement->row_count > kMaxRows ||
                    replacement->row_count > kMaxCells / columns.size()) {
                    fail("invalid private SELECT source", ErrorCode::execution);
                }
            } else {
                cursor.emplace(open_cursor(name));
                columns = cursor->schema().columns;
            }
            Table descriptor;
            if (cursor) {
                descriptor.columns = cursor->sql_columns();
            } else {
                descriptor.columns = std::vector<Column>(columns.begin(), columns.end());
            }
            descriptor.delta = DeltaRows(DeltaRows::format_for_schema(columns));
            found = sources_.emplace(name, Source{std::move(descriptor), std::move(cursor)}).first;
            if (replacement) {
                found->second.rows.emplace(*replacement);
            }
        }
        return found->second.table;
    }

    [[nodiscard]] bool overrides(const std::string& name) const {
        return !sources_.at(name).cursor;
    }

    [[nodiscard]] const PagedTableCursor* projected_source(const std::string& name) const {
        const auto& source = sources_.at(name);
        return source.cursor && !source.rows ? &*source.cursor : nullptr;
    }

    /// Keep a speculative range scan independent of the ordinary source cursor's position and allowance.
    [[nodiscard]] std::optional<PagedTableCursor> open_projected_operand(const std::string& name) const {
        if (!projected_source(name)) {
            return std::nullopt;
        }
        return open_cursor(name);
    }

    [[nodiscard]] const PagedJoinRows& materialize(const std::string& name) {
        auto& source = sources_.at(name);
        if (!source.rows) {
            assert(source.cursor);
            auto& cursor = *source.cursor;
            if (source.live_count) {
                if (auto rewound = cursor.rewind(); !rewound) {
                    throw ExecutionFailure{std::move(rewound.error())};
                }
            }
            const auto& schema = cursor.schema();
            std::optional<std::size_t> primary;
            if (schema.primary_key_columns.empty()) {
                const auto key = std::ranges::find(schema.columns, true, &Column::primary_key);
                if (key != schema.columns.end() && ColumnSegment::stores_dense_bigints(*key)) {
                    primary = static_cast<std::size_t>(key - schema.columns.begin());
                }
            }
            auto* point_source = cursor.row_only_primary_column() ? &cursor : nullptr;
            const bool dense_source =
                cursor.supports_projected_bigints(PagedTableCursor::BigintProjection::include_row_records) &&
                storage::paged::inline_bigint_row_extent(schema.columns.size()) != 0;
            source.rows.emplace(schema.columns.size(), kMaxCatalogBytes, kMaxRows, &residency_, primary,
                                cursor.consolidated_rows(), point_source, PagedJoinRows::Access::indexed,
                                dense_source);
            if (dense_source) {
                if (const auto retained = cursor.reuse_or_observe_small_dense_source()) {
                    source.rows->borrow_small_dense(*retained);
                    return *source.rows;
                }
                std::vector<std::int64_t> scratch(schema.columns.size());
                while (auto row = checked_result(cursor.next_dense_bigint_source(scratch))) {
                    const auto row_id = point_source ? cursor.last_row_id() : 0;
                    std::visit([&](auto cells) { source.rows->append_dense(cells, row_id); }, *row);
                    // End the cursor stream borrow before offering shared access to a writer.
                    row.reset();
                    finish_step();
                }
            } else {
                while (auto row = checked_result(cursor.next())) {
                    const auto row_id = point_source ? cursor.last_row_id() : 0;
                    source.rows->append(std::move(*row), row_id);
                    finish_step();
                }
            }
        }
        return *source.rows;
    }

    [[nodiscard]] std::size_t count(const std::string& name) {
        auto& source = sources_.at(name);
        if (source.rows) {
            return source.rows->size();
        }
        if (!source.live_count) {
            assert(source.cursor);
            source.live_count = checked_result(source.cursor->count());
        }
        return *source.live_count;
    }

  private:
    [[nodiscard]] PagedTableCursor open_cursor(std::string_view name) const {
        constexpr auto request_limit = std::uint64_t{1} << 22;
        return checked_result(PagedTableCursor::open(
            epoch_, name, file_, {.max_page_reads = request_limit, .max_row_visits = request_limit},
            &bindings_));
    }

    struct Source {
        Table table;
        std::optional<PagedTableCursor> cursor;
        std::optional<PagedJoinRows> rows{};
        std::optional<std::size_t> live_count{};
    };

    const storage::paged::File& file_;
    std::shared_ptr<const storage::paged::RootEpoch> epoch_;
    PagedJoinRangeCache& ranges_;
    const PagedOrderedRangeCache& ordered_ranges_;
    PagedTableBindingCache& bindings_;
    const PagedSelectOverlay* overlay_;
    PagedSelectGate* const gate_;
    ResidentOperatorBudget residency_;
    std::map<std::string, Source> sources_;
};

struct InputRows {
    const ColumnSegment* base;
    const DeltaRows* delta = nullptr;
    std::span<const Row> materialized{};
    const PagedJoinRows* paged_join = nullptr;

    /// Borrow the base and delta while retaining their encounter order.
    InputRows(const ColumnSegment* column_base, const DeltaRows& rows) noexcept
        : base(column_base), delta(&rows) {}

    /// Borrow the materialized rows as one contiguous delta range.
    explicit InputRows(std::span<const Row> rows) noexcept : base(nullptr), materialized(rows) {}

    explicit InputRows(const PagedJoinRows& rows) noexcept : base(nullptr), paged_join(&rows) {}

    /// Use zero base rows when the active input has no column segment.
    [[nodiscard]] std::size_t base_size() const noexcept {
        return base ? base->row_count : 0;
    }

    /// Resolve the live row count from the delta or the materialized span.
    [[nodiscard]] std::size_t delta_size() const noexcept {
        return paged_join ? paged_join->size() : delta ? delta->size() : materialized.size();
    }

    /// Use the active row representation to determine the projection width.
    [[nodiscard]] std::size_t delta_row_width(std::size_t ordinal) const noexcept {
        if (!delta) {
            return materialized[ordinal].values.size();
        }
        return delta->stores_bigints() ? delta->bigints_at(ordinal).size() : (*delta)[ordinal].size();
    }

    // A native BIGINT refers to the caller's scratch until it is reused. Generic cells stay borrowed.
    [[nodiscard]] const Value& value(std::size_t row, std::size_t column, Value& scratch) const {
        if (paged_join) {
            return paged_join->value(row, column, scratch);
        }
        const auto base_rows = base_size();
        if (row < base_rows) {
            assert(base != nullptr);
            return base->read_cell(row, column, scratch);
        }
        const auto ordinal = row - base_rows;
        return delta ? delta->read_cell(ordinal, column, scratch) : materialized[ordinal].values[column];
    }
};

/// Keep borrowed eager row-predicate cells alive without copying a repeated TEXT field.
class RowPredicatePins {
  public:
    [[nodiscard]] const Value& value(const PagedJoinRows& source, std::size_t row, std::size_t column,
                                     Value& scratch) {
        if (!source.spools_rows()) {
            return source.value(row, column, scratch);
        }
        const auto found = std::ranges::find_if(
            rows_, [&](const Pin& pin) { return pin.source == &source && pin.ordinal == row; });
        if (found != rows_.end()) {
            return found->row.values[column];
        }
        return rows_.emplace_back(&source, row, source.read_row(row)).row.values[column];
    }

    [[nodiscard]] const Value& value(const InputRows& source, std::size_t row, std::size_t column,
                                     Value& scratch) {
        return source.paged_join ? value(*source.paged_join, row, column, scratch)
                                 : source.value(row, column, scratch);
    }

  private:
    struct Pin {
        const PagedJoinRows* source;
        std::size_t ordinal;
        Row row;
    };

    std::list<Pin> rows_;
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

const Value& correlated_value(const ExpressionBindings& bindings, std::size_t index, Value& scratch,
                              RowPredicatePins* pins = nullptr) {
    const auto& column = bindings.correlations[index];
    for (auto frame = bindings.correlation_rows; frame; frame = frame->previous) {
        if (frame->owner == column.owner) {
            return pins ? pins->value(frame->input, frame->row, column.column, scratch)
                        : frame->input.value(frame->row, column.column, scratch);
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

/// Own selected cursor ordinals in increasing order with a fixed resident prefix.
class PagedCursorMembership {
  public:
    static constexpr std::size_t kWordBits = std::numeric_limits<std::uint64_t>::digits;

    [[nodiscard]] bool empty() const noexcept {
        return words_ == 0;
    }

    [[nodiscard]] static std::uint64_t mask(std::size_t ordinal) noexcept {
        return std::uint64_t{1} << (ordinal % kWordBits);
    }

    [[nodiscard]] Result<void> mark(std::size_t ordinal) {
        if (ordinal >= kMaxRows || (last_ && ordinal <= *last_)) {
            return invalid();
        }
        const auto word = ordinal / kWordBits;
        if (word < kInlineWords) {
            prefix_[word] |= mask(ordinal);
        } else {
            if (word + 1 != words_ && pending_ != 0) {
                if (!pages_) {
                    auto opened = PagedSqlCells::open(kMaxWords - kInlineWords, 2);
                    if (!opened) {
                        return std::unexpected(std::move(opened.error()));
                    }
                    pages_.emplace(std::move(*opened));
                }
                const auto previous = words_ - 1 - kInlineWords;
                if (auto stored = pages_->write(previous, std::bit_cast<std::int64_t>(pending_)); !stored) {
                    return stored;
                }
                pending_ = 0;
            }
            pending_ |= mask(ordinal);
        }
        words_ = word + 1;
        last_ = ordinal;
        return {};
    }

    [[nodiscard]] Result<std::uint64_t> at(std::size_t word) const {
        if (word >= words_) {
            return invalid();
        }
        if (word < kInlineWords) {
            return prefix_[word];
        }
        if (word + 1 == words_) {
            return pending_;
        }
        if (!pages_) {
            return std::uint64_t{0};
        }
        return pages_->read(word - kInlineWords).transform([](std::int64_t bits) {
            return std::bit_cast<std::uint64_t>(bits);
        });
    }

    /// Settle the ordinary replay's private page reads after proving every member arithmetic step.
    void verify_replay(std::size_t count) const {
        std::size_t members = 0;
        for (std::size_t word = 0; word < words_; ++word) {
            members += static_cast<std::size_t>(std::popcount(checked_result(at(word))));
        }
        if (members != count) {
            fail("paged aggregate membership differs from its snapshot", ErrorCode::corruption);
        }
    }

  private:
    static constexpr std::size_t kInlineWords = 64;
    static constexpr std::size_t kMaxWords = kMaxRows / kWordBits + (kMaxRows % kWordBits != 0);
    static_assert(kMaxWords > kInlineWords);

    [[nodiscard]] static std::unexpected<Error> invalid() noexcept {
        return failure_with_optional_text(ErrorCode::corruption,
                                          "paged aggregate membership differs from its snapshot");
    }

    std::array<std::uint64_t, kInlineWords> prefix_{};
    std::optional<PagedSqlCells> pages_;
    std::optional<std::size_t> last_;
    std::size_t words_ = 0;
    std::uint64_t pending_ = 0;
};

using PagedRowReader = Result<bool> (*)(PagedTableCursor&, Row&);

/// Select the private row reader once for a synchronous scan.
[[nodiscard]] PagedRowReader paged_row_reader(bool projected) noexcept {
    if (projected) {
        return [](PagedTableCursor& cursor, Row& row) { return cursor.next_projected_bigints_into(row); };
    }
    return [](PagedTableCursor& cursor, Row& row) { return cursor.next_into(row); };
}

/// Cooperate only after the row and its logical work are fully settled. The lane and the
/// registered epoch stay owned throughout. No mutable file metadata escapes the gate.
void finish_scan_step(PagedSelectGate* gate) {
    constexpr std::size_t kStepsPerGrant = 8192;
    if (!gate || ++gate->steps < kStepsPerGrant) {
        return;
    }
    gate->steps = 0;
    // Health and root identity remain protected by the file gate. This hint only
    // determines whether to offer a bounded scheduling opportunity.
    bool requested = gate->writer_waiting.load(std::memory_order_relaxed);
#ifdef GLIFISTORE_VFS_FAULT_TESTING
    requested = requested || (group_commit_testing::observer && group_commit_testing::observer->scan_pause);
#endif
    if (requested) {
        gate->access.unlock();
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        group_commit_testing::observe_scan_pause();
#endif
        gate->access.lock();
        if (gate->poisoned.load(std::memory_order_acquire)) {
            auto failure =
                failure_with_optional_text(ErrorCode::indeterminate, "database requires close and reopen");
            throw ExecutionFailure{std::move(failure.error())};
        }
    }
    if (auto reason = read_withdrawal(gate->execution_guard)) {
        throw ExecutionFailure{Error{*reason, {}}};
    }
}

/// Replay the selected live ordinals without retaining input row values.
struct PagedGroupRows {
    struct CachedSum {
        Value value;
        std::size_t work;
    };

    PagedTableCursor& cursor;
    const PagedCursorMembership& membership;
    bool projected = false;
    PagedSelectGate* gate = nullptr;
    mutable std::vector<std::optional<CachedSum>> bigint_sums{};
    std::optional<std::int64_t> proven_unary_sum{};

    /// Rewind and settle the same source, membership and cooperation order for each representation.
    template <typename Read, typename Visit>
        requires std::same_as<std::invoke_result_t<const Read&>, Result<bool>> && std::predicate<const Visit&>
    void for_each_member(std::size_t count, const Read& next, const Visit& visit) const {
        if (count == 0) {
            return;
        }
        if (auto restarted = cursor.rewind(); !restarted) {
            throw ExecutionFailure{std::move(restarted.error())};
        }
        const bool all_rows = membership.empty();
        std::uint64_t bits = 0;
        for (std::size_t ordinal = 0; count != 0; ++ordinal) {
            if (!checked_result(next())) {
                fail("paged aggregate membership differs from its snapshot", ErrorCode::corruption);
            }
            if (!all_rows && ordinal % PagedCursorMembership::kWordBits == 0) {
                bits = checked_result(membership.at(ordinal / PagedCursorMembership::kWordBits));
            }
            if (all_rows || (bits & PagedCursorMembership::mask(ordinal)) != 0) {
                if (!visit()) {
                    return;
                }
                --count;
            }
            if (count != 0) {
                finish_scan_step(gate);
            }
        }
    }

    template <typename Visit>
        requires std::predicate<const Visit&, const InputRows&, std::size_t>
    void for_each(std::size_t count, const Visit& visit) const {
        const auto next = paged_row_reader(projected);
        Row row;
        for_each_member(
            count, [&] { return next(cursor, row); },
            [&] { return visit(InputRows{std::span<const Row>{&row, 1}}, 0); });
    }
};

/// Own increasing live input ordinals using the bounded private coordinate directory.
class PagedGroupOrdinals {
  public:
    explicit PagedGroupOrdinals(std::size_t row_count) noexcept : row_count_(row_count) {}

    void append(std::size_t row) {
        if (row >= row_count_ || (count_ != 0 && row <= last_)) {
            fail("invalid paged group source ordinal", ErrorCode::corruption);
        }
        const auto first = first_.value_or(row);
        const auto offset = row - first;
        if (!offsets_ && offset != count_) {
            offsets_.emplace(row_count_, row_count_);
            for (std::size_t position = 0; position < count_; ++position) {
                store(position);
            }
        }
        if (offsets_) {
            store(offset);
        }
        ++count_;
        first_ = first;
        last_ = row;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return count_;
    }

    [[nodiscard]] bool identity_prefix() const noexcept {
        return !offsets_ && first_.value_or(0) == 0;
    }

    [[nodiscard]] std::size_t at(std::size_t position) const {
        if (position >= count_) {
            fail("paged group ordinal exceeds its membership", ErrorCode::corruption);
        }
        assert(first_);
        const auto offset = offsets_ ? checked_result(offsets_->at(position)) : position;
        if (offset >= row_count_ - *first_) {
            fail("invalid paged group source ordinal", ErrorCode::corruption);
        }
        return *first_ + static_cast<std::size_t>(offset);
    }

  private:
    void store(std::size_t offset) {
        if (auto added = offsets_->append(offset); !added) {
            throw ExecutionFailure{std::move(added.error())};
        }
    }

    std::size_t row_count_;
    std::size_t count_ = 0;
    std::size_t last_ = 0;
    std::optional<PagedRowOffsets> offsets_;
    std::optional<std::size_t> first_;
};

/// Borrow one selected group's membership from the statement's checked link owner.
class PagedGroupChain {
  public:
    PagedGroupChain(const PagedSqlCells& links, std::size_t input_rows, std::size_t first, std::size_t last,
                    std::size_t count) noexcept
        : links_(&links), input_rows_(input_rows), first_(first), last_(last), count_(count), row_(first) {}

    [[nodiscard]] std::size_t at(std::size_t position) const {
        if (position >= count_) {
            fail("paged group ordinal exceeds its membership", ErrorCode::corruption);
        }
        if (position < position_) {
            position_ = 0;
            row_ = first_;
        }
        while (position_ != position) {
            const auto next = checked_result(links_->read(row_));
            if (next <= 0 || static_cast<std::uint64_t>(next) > input_rows_) {
                fail("invalid paged group successor", ErrorCode::corruption);
            }
            const auto ordinal = static_cast<std::size_t>(next - 1);
            if (ordinal <= row_ || ordinal > last_) {
                fail("invalid paged group successor", ErrorCode::corruption);
            }
            ++position_;
            row_ = ordinal;
        }
        if ((position + 1 == count_) != (row_ == last_)) {
            fail("invalid paged group tail", ErrorCode::corruption);
        }
        return row_;
    }

    [[nodiscard]] std::size_t first() const noexcept {
        return first_;
    }

    [[nodiscard]] std::size_t last() const noexcept {
        return last_;
    }

  private:
    const PagedSqlCells* links_;
    std::size_t input_rows_;
    std::size_t first_;
    std::size_t last_;
    std::size_t count_;
    mutable std::size_t position_ = 0;
    mutable std::size_t row_;
};

struct PagedGroupBucket {
    std::size_t first;
    std::size_t last;
    std::size_t count;
};

/// Keep key topology, aggregate cardinalities and optional member links in independent pages.
class PagedGroupIndex {
    static constexpr unsigned kFieldBits = 20;
    static constexpr auto kFieldMask = (std::uint64_t{1} << kFieldBits) - 1;
    static_assert(kMaxRows <= kFieldMask && kMaxRows <= PagedDistinctLinks::kMaxNodes);

    struct Probe {
        std::size_t row;
    };

  public:
    [[nodiscard]] static Result<PagedGroupIndex> open(std::size_t rows, bool membership) {
        auto tree = PagedDistinctLinks::open(rows);
        if (!tree) {
            return std::unexpected(std::move(tree.error()));
        }
        auto buckets = PagedSqlCells::open(rows);
        if (!buckets) {
            return std::unexpected(std::move(buckets.error()));
        }
        std::optional<PagedSqlCells> links;
        if (membership) {
            auto opened = PagedSqlCells::open(rows);
            if (!opened) {
                return std::unexpected(std::move(opened.error()));
            }
            links.emplace(std::move(*opened));
        }
        return PagedGroupIndex(rows, std::move(*tree), std::move(*buckets), std::move(links));
    }

    /// Return the checked bucket and whether it acquired a new representative.
    template <typename Less>
        requires std::predicate<const Less&, std::size_t, std::size_t>
    std::pair<std::size_t, bool> add(std::size_t row, const Less& less) {
        if (row >= rows_) {
            fail("paged group source ordinal exceeds its input", ErrorCode::corruption);
        }
        const auto coordinate = [&](auto value) -> std::size_t {
            if constexpr (std::same_as<decltype(value), Probe>) {
                return value.row;
            } else {
                return bucket(value).first;
            }
        };
        const auto before = [&](auto left, auto right) { return less(coordinate(left), coordinate(right)); };
        const auto [node, inserted] = checked_result(tree_.find_or_insert(Probe{row}, before));
        if (inserted) {
            increment(node, {row, row, 0});
        } else {
            add_member(node, row);
        }
        return {node, inserted};
    }

    /// Append the next selected row to a witnessed existing group.
    void add_member(std::size_t node, std::size_t row) {
        if (row >= rows_) {
            fail("paged group source ordinal exceeds its input", ErrorCode::corruption);
        }
        auto group = bucket(node);
        if (links_) {
            if (group.count == rows_ || row <= group.last) {
                fail("invalid paged group member", ErrorCode::corruption);
            }
            check(links_->write(group.last, static_cast<std::int64_t>(row + 1)));
            group.last = row;
        }
        increment(node, group);
    }

    /// Advance a count-only bucket by the admitted pending matches on its existing key.
    void add_count(std::size_t node, std::size_t count) {
        assert(!links_);
        increment(node, bucket(node), count);
    }

    template <typename Emit>
        requires std::predicate<const Emit&, std::size_t, const PagedGroupBucket&>
    void for_each(const Emit& emit) const {
        check(tree_.in_order([&](std::size_t node) -> Result<bool> { return emit(node, bucket(node)); }));
    }

    [[nodiscard]] PagedGroupBucket group(std::size_t node) const {
        return bucket(node);
    }

    [[nodiscard]] PagedGroupChain chain(std::size_t first, std::size_t last, std::size_t count) const {
        if (!links_ || first > last || last >= rows_ || count == 0 || count > last - first + 1) {
            fail("invalid paged group membership", ErrorCode::corruption);
        }
        return {*links_, rows_, first, last, count};
    }

  private:
    PagedGroupIndex(std::size_t rows, PagedDistinctLinks tree, PagedSqlCells buckets,
                    std::optional<PagedSqlCells> links)
        : rows_(rows), tree_(std::move(tree)), buckets_(std::move(buckets)), links_(std::move(links)) {}

    static void check(Result<void> result) {
        if (!result) {
            throw ExecutionFailure{std::move(result.error())};
        }
    }

    void increment(std::size_t node, PagedGroupBucket group, std::size_t count = 1) {
        if (count > rows_ - group.count) {
            fail("invalid paged group member", ErrorCode::corruption);
        }
        group.count += count;
        const auto packed = std::uint64_t{group.first} | (std::uint64_t{group.last} << kFieldBits) |
                            (std::uint64_t{group.count} << (2 * kFieldBits));
        check(buckets_.write(node, static_cast<std::int64_t>(packed)));
    }

    [[nodiscard]] PagedGroupBucket bucket(std::size_t node) const {
        const auto encoded = static_cast<std::uint64_t>(checked_result(buckets_.read(node)));
        const auto field = [&](unsigned shift) {
            return static_cast<std::size_t>((encoded >> shift) & kFieldMask);
        };
        const PagedGroupBucket group{field(0), field(kFieldBits), field(2 * kFieldBits)};
        if ((encoded >> (3 * kFieldBits)) != 0 || group.first > group.last || group.last >= rows_ ||
            group.count == 0 || group.count > rows_ ||
            (links_ && group.count > group.last - group.first + 1)) {
            fail("invalid paged group bucket", ErrorCode::corruption);
        }
        return group;
    }

    std::size_t rows_;
    PagedDistinctLinks tree_;
    PagedSqlCells buckets_;
    std::optional<PagedSqlCells> links_;
};

struct GroupRows {
    std::span<const std::size_t> members;
    std::size_t count;
    DatabaseState* scan_workers = nullptr;
    const PagedGroupRows* paged = nullptr;
    const PagedGroupOrdinals* ordinals = nullptr;
    std::optional<PagedGroupChain> chain{};
    const GroupSumProof* proven_sum = nullptr;

    [[nodiscard]] bool identity() const noexcept {
        return members.empty() && ordinals == nullptr && !chain;
    }

    /// Translate explicit group membership or use the identity mapping for a full scan.
    [[nodiscard]] std::size_t row(std::size_t position) const {
        if (chain) {
            return chain->at(position);
        }
        if (ordinals) {
            return ordinals->at(position);
        }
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

    [[nodiscard]] const Value& value(std::size_t column, Value& scratch,
                                     RowPredicatePins* pins = nullptr) const {
        const bool first = column < left_width;
        const auto row = first ? left_row : right_row;
        if (row == kNoRow) {
            static const Value null{};
            return null;
        }
        const auto& input = first ? left : right;
        const auto ordinal = first ? column : column - left_width;
        return pins ? pins->value(input, row, ordinal, scratch) : input.value(row, ordinal, scratch);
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
    RowPredicatePins* row_predicate_pins = nullptr;
};

/// Reject a charge before subtracting so the remaining work cannot underflow.
void consume_work(std::size_t& budget, std::size_t units) {
    if (units > budget) {
        reject_execution_work();
    }
    budget -= units;
}

constexpr std::size_t kTextBytesPerWorkUnit = 64;

/// Charge text comparison in complete units of the shorter byte length.
std::size_t text_comparison_units(std::size_t left, std::size_t right) noexcept {
    return std::min(left, right) / kTextBytesPerWorkUnit;
}

/// Apply the text-specific work charge before comparing bound compatible operands.
int compare_expression_operands(const Value& left, const Value& right, std::size_t* work_budget) {
    if (const auto* left_text = std::get_if<std::string>(&left)) {
        // Binding admitted a compatible pair and expression evaluation has excluded NULL.
        const auto& right_text = std::get<std::string>(right);
        if (work_budget) {
            consume_work(*work_budget, text_comparison_units(left_text->size(), right_text.size()));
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
        return subject && matches_text(*subject, work);
    }

    /// The caller has settled the ordinary root/leaf debit and proved a non-NULL TEXT operand.
    [[nodiscard]] bool matches_text(std::string_view subject, std::size_t& work) {
        if (mode == TextWhereMode::comparison) {
            consume_work(work, text_comparison_units(subject.size(), constant.size()));
            return (subject == constant) != negated;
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
        const auto matched = automaton ? automaton->matches(subject, &work)
                                       : match_like(std::span(atoms).first(count), subject, &work, predicate);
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

enum class ColumnPlacement { left, either };

struct ColumnOperands {
    const sql::Expression& column;
    const sql::Expression& argument;
    bool reflected;
};

/// Read a direct column and its argument without evaluating either operand.
std::optional<ColumnOperands> column_operands(const sql::Expression* left, const sql::Expression* right,
                                              ColumnPlacement placement = ColumnPlacement::either) noexcept {
    using Kind = sql::Expression::Kind;
    if (!left || !right) {
        return std::nullopt;
    }
    if (left->kind == Kind::column) {
        return ColumnOperands{*left, *right, false};
    }
    if (placement == ColumnPlacement::either && right->kind == Kind::column) {
        return ColumnOperands{*right, *left, true};
    }
    return std::nullopt;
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
    const auto operands = column_operands(predicate->children[0].get(), predicate->children[1].get(),
                                          like ? ColumnPlacement::left : ColumnPlacement::either);
    if (!operands) {
        return std::nullopt;
    }
    const auto* text = std::get_if<std::string>(borrow_constant_operand(operands->argument, parameters));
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
    return BoundTextWhere{find_column(table, operands->column.name), *text, mode,
                          like ? name.starts_with("not ") : not_equal, escape};
}

/// Materialize a Boolean verdict in the SQL value domain.
Value truth_value(SqlTruth verdict) {
    return verdict == SqlTruth::unknown ? Value{} : Value{verdict == SqlTruth::true_value};
}

/// Reduce both checked ordering signs under the ordinary and symmetric interval rules.
Value evaluate_between_order(std::string_view operation, std::optional<int> first, std::optional<int> last) {
    constexpr auto and_ = TruthComposition::conjunction;
    constexpr auto or_ = TruthComposition::disjunction;
    auto inside = compose_truth(and_, comparison_truth(OrderRelation::at_least, first),
                                comparison_truth(OrderRelation::at_most, last));
    if (operation.ends_with(" symmetric")) {
        const auto reversed = compose_truth(and_, comparison_truth(OrderRelation::at_least, last),
                                            comparison_truth(OrderRelation::at_most, first));
        inside = compose_truth(or_, inside, reversed);
    }
    return truth_value(operation.starts_with("not ") ? negate_truth(inside) : inside);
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
const Value* borrow_leaf(const sql::Expression& node, const Evaluation& context, Value& scratch,
                         const BoundScalarColumn* source = nullptr) {
    using Kind = sql::Expression::Kind;
    if (node.kind == Kind::literal) {
        return &node.literal;
    }
    if (node.kind == Kind::subquery && node.name == "scalar") {
        const auto& entry = demand_subquery(node, *context.bindings->subqueries);
        if (context.row_predicate_pins && entry.paged_rows && entry.paged_rows->size() != 0) {
            return &context.row_predicate_pins->value(*entry.paged_rows, 0, 0, scratch);
        }
        const auto* value = entry.scalar(scratch);
        return value ? value : &node.literal;
    }
    if (node.kind == Kind::parameter) {
        return &context.parameters[node.parameter_index];
    }
    if (node.kind == Kind::correlated_column) {
        return &correlated_value(*context.bindings, node.parameter_index, scratch,
                                 context.row_predicate_pins);
    }
    if (node.kind == Kind::column || node.kind == Kind::bound_column) {
        if (!context.table || (!context.join_pair && (!context.rows || context.row == kNoRow))) {
            fail("column expression has no row context");
        }
        const auto column = [&] {
            if (node.kind == Kind::bound_column) {
                if (!context.bindings ||
                    node.parameter_index >= context.bindings->scalar_descriptors().size()) {
                    fail("invalid bound scalar column", ErrorCode::corruption);
                }
                const auto ordinal = context.bindings->scalar_descriptors()[node.parameter_index].ordinal;
                if (ordinal >= context.table->columns.size()) {
                    fail("bound scalar column differs from its source", ErrorCode::corruption);
                }
                return ordinal;
            }
            // A statement-private ON expression already carries its resolved operand ordinal.
            if (context.join_pair) {
                return node.parameter_index;
            }
            if (source && source->syntax == &node) {
                if (source->ordinal >= context.table->columns.size()) {
                    fail("bound UPDATE column differs from its source", ErrorCode::corruption);
                }
                return source->ordinal;
            }
            return find_column(*context.table, node.name);
        }();
        if (context.join_pair) {
            return &context.join_pair->value(column, scratch, context.row_predicate_pins);
        }
        return context.row_predicate_pins
                   ? &context.row_predicate_pins->value(*context.rows, context.row, column, scratch)
                   : &context.rows->value(context.row, column, scratch);
    }
    return nullptr;
}

Value evaluate_node(const sql::Expression& node, const Evaluation& context, std::size_t depth);
Value evaluate(const sql::Expr& expression, const Evaluation& context, std::size_t depth = 0,
               const BoundScalarColumn* source = nullptr);
const sql::Expr& select_case_result(const sql::Expression& node, const Evaluation& context,
                                    std::size_t depth);

/// Borrow a leaf or place a computed operand in caller-owned scratch.
const Value& evaluate_operand(const sql::Expr& expression, const Evaluation& context, std::size_t depth,
                              Value& temporary, bool* copied_leaf = nullptr) {
    const auto& node = checked_expression(expression, context, depth);
    if (const auto* leaf = borrow_leaf(node, context, temporary)) {
        if (copied_leaf) {
            *copied_leaf = leaf == &temporary;
        }
        return *leaf;
    }
    if (case_expression(node.kind)) {
        const auto& result = select_case_result(node, context, depth);
        if (!context.retained_row_text) {
            return evaluate_operand(result, context, depth + 1, temporary, copied_leaf);
        }
        // Active row predicates retain and budget a computed CASE component.
        temporary = evaluate(result, context, depth + 1);
    } else {
        temporary = evaluate_node(node, context, depth);
    }
    return temporary;
}

/// Return an owning scalar while sharing the checked leaf and node paths.
Value evaluate(const sql::Expr& expression, const Evaluation& context, std::size_t depth,
               const BoundScalarColumn* source) {
    const auto& node = checked_expression(expression, context, depth);
    Value scratch;
    if (const auto* leaf = borrow_leaf(node, context, scratch, source)) {
        charge_dependent_text_copy(*leaf, context);
        if (leaf == &scratch) {
            return scratch;
        }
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

/// Recover the relation after ordinary expression binding checked its operator.
OrderRelation bound_order_relation(std::string_view operation) noexcept {
    const auto relation = read_order_relation(operation);
    assert(relation);
    return *relation;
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
    return fold_row_order(left.size(), mode, [&](std::size_t index) {
        const auto& lhs = *left[index].value;
        const auto& rhs = *right[index].value;
        return order_field(std::holds_alternative<std::monostate>(lhs),
                           std::holds_alternative<std::monostate>(rhs),
                           [&] { return compare_expression_operands(lhs, rhs, work_budget) <=> 0; });
    });
}

enum class ComparisonQuantifier { any, all, none };

/// Bind the reduction identity independently of its comparison relation.
ComparisonQuantifier comparison_quantifier(const sql::Expression& node) noexcept {
    if (node.kind == sql::Expression::Kind::array_all) {
        return ComparisonQuantifier::all;
    }
    return node.name == "not in" ? ComparisonQuantifier::none : ComparisonQuantifier::any;
}

/// Materialize a completed quantifier while preserving UNKNOWN under negation.
Value quantified_truth_value(ComparisonQuantifier quantifier, SqlTruth verdict) {
    return truth_value(quantifier == ComparisonQuantifier::none ? negate_truth(verdict) : verdict);
}

/// Fold an eager quantifier. Negation affects determined outcomes only.
template <typename Compare>
    requires std::is_invocable_r_v<std::optional<int>, const Compare&, const sql::Expr&>
Value fold_comparisons(std::span<const sql::Expr> candidates, OrderRelation relation,
                       ComparisonQuantifier quantifier, const Compare& compare) {
    const bool universal = quantifier == ComparisonQuantifier::all;
    const auto composition = universal ? TruthComposition::conjunction : TruthComposition::disjunction;
    auto verdict = sql_truth(universal);
    for (const auto& candidate : candidates) {
        verdict = compose_truth(composition, verdict, comparison_truth(relation, compare(candidate)));
    }
    return quantified_truth_value(quantifier, verdict);
}

/// Apply the bound row predicate after evaluating each participating field exactly once.
Value evaluate_row_predicate(const sql::Expression& node, const Evaluation& outer, std::size_t depth) {
    using Kind = sql::Expression::Kind;
    auto text_allowance = kMaxQueryBytes;
    RowPredicatePins pins;
    auto context = outer;
    if (!context.retained_row_text) {
        context.retained_row_text = &text_allowance;
    }
    if (!context.row_predicate_pins) {
        context.row_predicate_pins = &pins;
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
    if (node.kind == Kind::in_list || quantified_array(node.kind)) {
        const auto comparison = node.kind == Kind::in_list
                                    ? RowComparison{RowComparisonMode::equality, OrderRelation::equal}
                                    : *read_row_comparison(node.name);
        const auto compare = [&](const sql::Expr& expression) {
            const auto right = candidate.resolve(expression, context, depth + 1);
            return compare_rows(left, right, comparison.mode, context.work_budget);
        };
        return fold_comparisons(std::span(node.children).subspan(1), comparison.relation,
                                comparison_quantifier(node), compare);
    }
    const auto right = candidate.resolve(node.children[1], context, depth + 1);
    if (node.kind == Kind::between) {
        RowPredicateStorage upper(degree, *context.retained_row_text);
        const auto last = upper.resolve(node.children[2], context, depth + 1);
        const auto lower_order = compare_rows(left, right, RowComparisonMode::ordering, context.work_budget);
        const auto upper_order = compare_rows(left, last, RowComparisonMode::ordering, context.work_budget);
        return evaluate_between_order(node.name, lower_order, upper_order);
    }
    const auto comparison = read_row_comparison(node.name);
    assert(comparison);
    const auto order = compare_rows(left, right, comparison->mode, context.work_budget);
    if (!order) {
        return std::monostate{};
    }
    return accepts_order(comparison->relation, *order <=> 0);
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
constexpr std::size_t kCountWorkPerRow = 2;
static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / kCountWorkPerRow);
static_assert(std::in_range<std::int64_t>(kMaxRows));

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
                size, std::min(kMaxSelectTasks, kSelectTasksPerWorker * (*executor)->worker_count())};
            const auto completed = (*executor)->parallel_for(
                ranges.count(), [&](std::size_t index) { fill(index, ranges.range(index)); });
            if (completed) {
                return ranges.count();
            }
        }
    } catch (const std::bad_alloc&) {
        // A scheduling diagnostic may allocate. Private batch outputs are discardable.
    } catch (const std::system_error&) {
        // Executor acquisition may fail while locking before admission.
    }
    return 0;
}

/// Reduce initialized private subtotals after completion or replay the serial range.
template <typename Count>
    requires std::is_nothrow_invocable_v<const Count&, WorkRange> &&
             std::default_initializable<std::invoke_result_t<const Count&, WorkRange>> &&
             requires(std::invoke_result_t<const Count&, WorkRange> total) {
                 { total += total } noexcept;
             }
auto reduce_select_totals(DatabaseState* workers, std::size_t size, const Count& count) {
    using Total = std::invoke_result_t<const Count&, WorkRange>;
    if (admits_parallel_scan(workers, size)) {
        std::array<Total, kMaxSelectTasks> partials;
        const auto tasks = try_select_batch(*workers, size, [&](std::size_t index, WorkRange range) noexcept {
            partials[index] = count(range);
        });
        if (tasks != 0) {
            // Successful completion guarantees one initialized subtotal per admitted task.
            Total total{};
            for (const auto& partial : std::span(partials).first(tasks)) {
                total += partial;
            }
            return total;
        }
    }
    return count({0, size});
}

/// Translate task-relative ranges back to the admitted column interval.
template <typename Matches>
    requires std::is_nothrow_invocable_r_v<bool, const Matches&, const Value&>
std::size_t count_column(const InputRows& input, std::size_t column, WorkRange rows, DatabaseState* workers,
                         const Matches& matches) {
    if (input.paged_join) {
        std::size_t count = 0;
        Value scratch;
        for (auto row = rows.begin; row < rows.end; ++row) {
            count += matches(input.value(row, column, scratch));
        }
        return count;
    }
    return reduce_select_totals(workers, rows.end - rows.begin, [&](WorkRange range) noexcept {
        return count_matching_rows(input, column, {rows.begin + range.begin, rows.begin + range.end},
                                   matches);
    });
}

/// Charge the whole group before using nullability or scanning borrowed members.
std::int64_t count_direct_column(const sql::Expression& operand, const Evaluation& context) {
    if (context.work_budget) {
        consume_work(*context.work_budget, context.group->count * kCountWorkPerRow);
    }
    const auto column = find_column(*context.table, operand.name);
    if (!context.table->columns[column].nullable) {
        return static_cast<std::int64_t>(context.group->count);
    }
    const auto present = [](const Value& value) noexcept {
        return !std::holds_alternative<std::monostate>(value);
    };
    const auto& group = *context.group;
    if (group.paged) {
        std::int64_t count = 0;
        group.paged->for_each(group.count, [&](const InputRows& input, std::size_t row) {
            Value scratch;
            count += present(input.value(row, column, scratch));
            return true;
        });
        return count;
    }
    const auto& input = *context.rows;
    assert(!group.ordinals);
    if (group.identity()) {
        return static_cast<std::int64_t>(
            count_column(input, column, {0, group.count}, group.scan_workers, present));
    }
    return static_cast<std::int64_t>(
        reduce_select_totals(group.scan_workers, group.count, [&](WorkRange range) noexcept {
            std::size_t count = 0;
            Value scratch;
            for (const auto member : group.members.subspan(range.begin, range.end - range.begin)) {
                count += present(input.value(member, column, scratch));
            }
            return count;
        }));
}

constexpr std::size_t kSumWorkPerRow = 2;

/// Fold fixed-width extrema by strict improvement, keeping earlier equal representations.
void keep_column_extremum(Value& best, const Value& candidate, bool minimum) {
    if (!std::holds_alternative<std::monostate>(candidate)) {
        if (std::holds_alternative<std::monostate>(best)) {
            best = candidate;
        } else {
            const auto order = compare(candidate, best);
            if (minimum ? order < 0 : order > 0) {
                best = candidate;
            }
        }
    }
}

/// Admit only an already bound fixed-width column and retain the original checked aggregate debit.
std::optional<Value> try_direct_extremum(const sql::Expression& operand, const Evaluation& context,
                                         bool minimum) {
    const auto& group = *context.group;
    if (group.count > kMaxRows || !admits_parallel_scan(group.scan_workers, group.count)) {
        return std::nullopt;
    }
    const auto column = find_column(*context.table, operand.name);
    if (context.table->columns[column].type == SqlType::text ||
        (context.work_budget && group.count > *context.work_budget / kCountWorkPerRow)) {
        return std::nullopt;
    }
    std::array<Value, kMaxSelectTasks> winners;
    const auto tasks =
        try_select_batch(*group.scan_workers, group.count, [&](std::size_t index, WorkRange range) {
            auto& winner = winners[index];
            Value scratch;
            for (auto position = range.begin; position < range.end; ++position) {
                keep_column_extremum(winner, context.rows->value(group.row(position), column, scratch),
                                     minimum);
            }
        });
    if (tasks == 0) {
        return std::nullopt;
    }
    Value total;
    for (const auto& winner : std::span(winners).first(tasks)) {
        keep_column_extremum(total, winner, minimum);
    }
    if (context.work_budget) {
        consume_work(*context.work_budget, group.count * kCountWorkPerRow);
    }
    return total;
}

struct BigintSumProof {
    std::uint64_t modular_sum = 0;
    std::uint64_t magnitudes = 0;
    std::size_t present = 0;

    /// Keep a signed-prefix bound without overflowing on INT64_MIN.
    void add(std::int64_t value) noexcept {
        const auto bits = std::bit_cast<std::uint64_t>(value);
        modular_sum += bits;
        magnitudes |= value < 0 ? std::uint64_t{0} - bits : bits;
        ++present;
    }

    /// Admit all prefixes of this worker's range after the preceding signed total.
    [[nodiscard]] bool fits_after(std::int64_t total) const noexcept {
        constexpr auto lowest = std::numeric_limits<std::int64_t>::min();
        constexpr auto highest = std::numeric_limits<std::int64_t>::max();
        if (present == 0) {
            return true;
        }
        if (magnitudes > static_cast<std::uint64_t>(highest) / present) {
            return false;
        }
        const auto bound = static_cast<std::int64_t>(magnitudes * present);
        return total >= lowest + bound && total <= highest - bound;
    }
};

/// Speculate on private exact summaries and charge work only after proving every signed prefix.
template <typename Scan>
    requires std::is_nothrow_invocable_r_v<BigintSumProof, const Scan&, WorkRange>
std::optional<Value> try_sum_bigint_ranges(DatabaseState* workers, std::size_t rows, std::size_t* work_budget,
                                           bool filtered, const Scan& scan) {
    static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / kSumWorkPerRow);
    if (rows > kMaxRows || !admits_parallel_scan(workers, rows) ||
        (work_budget && rows > *work_budget / kSumWorkPerRow)) {
        return std::nullopt;
    }
    std::array<BigintSumProof, kMaxSelectTasks> partials;
    const auto tasks = try_select_batch(
        *workers, rows, [&](std::size_t index, WorkRange range) noexcept { partials[index] = scan(range); });
    if (tasks == 0) {
        return std::nullopt;
    }
    std::int64_t total = 0;
    std::size_t present = 0;
    for (const auto& partial : std::span(partials).first(tasks)) {
        if (!partial.fits_after(total)) {
            return std::nullopt;
        }
        total += std::bit_cast<std::int64_t>(partial.modular_sum);
        present += partial.present;
    }
    if (work_budget) {
        consume_work(*work_budget, (filtered ? present : rows) * kSumWorkPerRow);
    }
    return present != 0 ? Value{total} : Value{};
}

/// Scan native contiguous blocks where possible and otherwise follow checked group ordinals.
BigintSumProof prove_bigint_members(const InputRows& input, const GroupRows& group, WorkRange range,
                                    std::size_t width, std::size_t column) noexcept {
    BigintSumProof proof;
    assert(!group.ordinals);
    if (group.identity()) {
        if (input.base && range.end <= input.base_size()) {
            if (const auto dense = input.base->bigint_cells(column); !dense.empty()) {
                for (const auto value : dense.subspan(range.begin, range.end - range.begin)) {
                    proof.add(value);
                }
                return proof;
            }
        }
        if (input.delta && input.delta->stores_bigints() && range.begin >= input.base_size()) {
            const auto end = range.end - input.base_size();
            for (auto row = range.begin - input.base_size(); row < end;) {
                const auto block = input.delta->bigint_block_at(row);
                const auto count = std::min(end - row, block.size() / width);
                assert(count != 0);
                for (std::size_t index = 0; index < count; ++index) {
                    proof.add(block[index * width + column]);
                }
                row += count;
            }
            return proof;
        }
    }
    Value scratch;
    for (auto position = range.begin; position < range.end; ++position) {
        if (const auto* value =
                std::get_if<std::int64_t>(&input.value(group.row(position), column, scratch))) {
            proof.add(*value);
        }
    }
    return proof;
}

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
    if (group.identity()) {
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
        const auto& rows = entry.candidates();
        if (entry.description.exists) {
            return !rows.empty();
        }
        const auto quantifier = comparison_quantifier(node);
        if (rows.empty() && entry.paged_coordinate_count == 0 && !entry.has_null) {
            return quantified_truth_value(quantifier, SqlTruth::false_value);
        }
        if (std::holds_alternative<std::monostate>(*operand)) {
            return quantified_truth_value(quantifier, SqlTruth::unknown);
        }
        const auto compare_key = [&](const auto& row, const Value& value) {
            consume_work(context);
            Value scratch;
            return compare_expression_operands(entry.candidate(row, scratch), value, context.work_budget);
        };
        const auto has_match = [&](auto begin, auto end) {
            const auto match =
                std::lower_bound(begin, end, *operand, [&](const auto& row, const Value& value) {
                    return compare_key(row, value) < 0;
                });
            return match != end && compare_key(*match, *operand) == 0;
        };
        const auto found = [&] {
            if (entry.paged_coordinates) {
                const auto positions = std::views::iota(std::size_t{0}, entry.paged_coordinate_count);
                return has_match(positions.begin(), positions.end());
            }
            return has_match(rows.begin(), rows.end());
        }();
        const auto verdict =
            found ? SqlTruth::true_value : (entry.has_null ? SqlTruth::unknown : SqlTruth::false_value);
        return quantified_truth_value(quantifier, verdict);
    }
    if (node.kind == Kind::ranking_window) {
        if (!context.bindings || !context.bindings->ranking || context.window_row == kNoRow) {
            fail("window function has no window context", ErrorCode::execution);
        }
        const auto& plan = *context.bindings->ranking;
        if (plan.ordinal_window) {
            static_assert(std::in_range<std::int64_t>(kMaxQueryRows));
            return static_cast<std::int64_t>(context.window_row + 1);
        }
        const auto slot = plan.slots.at(&node);
        if (plan.paged_values) {
            const auto rank =
                checked_result(plan.paged_values->read(slot * plan.paged_rows + context.window_row));
            if (rank <= 0 || static_cast<std::uint64_t>(rank) > plan.paged_rows) {
                fail("private window rank differs from its admitted extent", ErrorCode::corruption);
            }
            return rank;
        }
        return plan.values[slot][context.window_row];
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
        if (context.group->proven_sum && node.name == "sum" && operand.kind == Kind::column) {
            const auto& proof = *context.group->proven_sum;
            assert(proof.count == context.group->count && proof.count != 0 &&
                   proof.column == find_column(*context.table, operand.name) &&
                   proof.first_overflow <= proof.count);
            static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / kSumWorkPerRow);
            const auto reached = proof.first_overflow != 0 ? proof.first_overflow : proof.count;
            consume_work(context, reached * kSumWorkPerRow);
            if (proof.first_overflow != 0) {
                fail("BIGINT overflow");
            }
            return proof.sum;
        }
        if (node.name == "count" && operand.kind == Kind::column && context.group->count != 0 &&
            context.group->count <= kMaxRows && depth < kMaxExpressionDepth - 1 &&
            (context.group->identity() ||
             admits_parallel_scan(context.group->scan_workers, context.group->count))) {
            return count_direct_column(operand, context);
        }
        if (node.name == "sum" && operand.kind == Kind::column && depth < kMaxExpressionDepth - 1 &&
            context.group->count != 0 && context.rows) {
            const auto& input = *context.rows;
            const auto& group = *context.group;
            const auto column = find_column(*context.table, operand.name);
            const auto width = context.table->columns.size();
            const auto* base = input.delta_size() == 0 ? input.base : nullptr;
            if (context.table->columns[column].type == SqlType::bigint) {
                if (base && !base->bigint_bounds.empty() && group.identity() &&
                    group.count == input.base_size()) {
                    if (const auto total = sum_complete_bigint_column(base->bigint_bounds[column],
                                                                      group.count, context.work_budget)) {
                        return *total;
                    }
                }
                if (const auto total = try_sum_bigint_ranges(
                        group.scan_workers, group.count, context.work_budget, false,
                        [&](WorkRange range) noexcept {
                            return prove_bigint_members(input, group, range, width, column);
                        })) {
                    return *total;
                }
                if (!input.base && input.delta && input.delta->stores_bigints()) {
                    return sum_packed_bigint_delta(*input.delta, group, width, column, context.work_budget);
                }
                if (base) {
                    if (const auto integers = base->bigint_cells(column); !integers.empty()) {
                        return sum_bigint_members(group, context.work_budget,
                                                  [&](std::size_t row) { return integers[row]; });
                    }
                }
            }
        }
        const bool minimum = node.name == "min";
        const bool extrema = minimum || node.name == "max";
        if (extrema && operand.kind == Kind::column && depth < kMaxExpressionDepth - 1 && context.rows) {
            if (auto total = try_direct_extremum(operand, context, minimum)) {
                return std::move(*total);
            }
        }
        if (context.group->paged && context.work_budget && context.group->count != 0 && node.name == "sum" &&
            operand.kind == Kind::column && depth < kMaxExpressionDepth - 1) {
            const auto column = find_column(*context.table, operand.name);
            if (context.table->columns[column].type == SqlType::bigint) {
                auto& sums = context.group->paged->bigint_sums;
                if (sums.empty()) {
                    sums.resize(context.table->columns.size());
                }
                auto& cached = sums[column];
                if (cached) {
                    consume_work(context, cached->work);
                    return cached->value;
                }
                if (const auto total = context.group->paged->proven_unary_sum;
                    total && context.table->columns.size() == 1 &&
                    context.group->count <= *context.work_budget / kSumWorkPerRow) {
                    context.group->paged->membership.verify_replay(context.group->count);
                    const auto debit = context.group->count * kSumWorkPerRow;
                    consume_work(context, debit);
                    cached.emplace(Value{*total}, debit);
                    return cached->value;
                }
                const auto initial_work = *context.work_budget;
                std::optional<std::int64_t> integer_sum;
                const auto& source = *context.group->paged;
                if (source.projected && context.table->columns.size() == 1 && column == 0 &&
                    !context.table->columns[column].nullable && source.cursor.consolidated_rows() == 0) {
                    // Both checked row-record decoders visit the same unary projection. Borrow its
                    // integer directly and keep the ordinary per-member work and overflow boundary.
                    std::int64_t cell = 0;
                    source.for_each_member(
                        context.group->count, [&] { return source.cursor.next_projected_bigint_into(cell); },
                        [&] {
                            consume_work(context, kSumWorkPerRow);
                            integer_sum = checked_add(integer_sum.value_or(0), cell);
                            return true;
                        });
                } else {
                    source.for_each(context.group->count, [&](const InputRows& input, std::size_t row) {
                        consume_work(context, kSumWorkPerRow);
                        Value scratch;
                        const auto& cell = input.value(row, column, scratch);
                        if (!std::holds_alternative<std::monostate>(cell)) {
                            const auto value = std::get<std::int64_t>(cell);
                            integer_sum = checked_add(integer_sum.value_or(0), value);
                        }
                        return true;
                    });
                }
                Value value = integer_sum ? Value{*integer_sum} : Value{};
                cached.emplace(value, initial_work - *context.work_budget);
                return value;
            }
        }
        std::int64_t count = 0;
        Value total;
        const Value* extremum = nullptr;
        bool copied_extremum = false;
        const auto fold = [&](const InputRows* input, std::size_t row, bool ephemeral) {
            consume_work(context);
            const Evaluation member{
                context.table,       input, context.parameters, nullptr,
                context.work_budget, row,   context.bindings,   context.retained_row_text};
            Value temporary;
            bool copied_leaf = false;
            const auto& value =
                evaluate_operand(node.children[0], member, depth + 1, temporary, &copied_leaf);
            if (std::holds_alternative<std::monostate>(value)) {
                return;
            }
            if (extrema) {
                if (extremum) {
                    const auto order = compare_expression_operands(value, *extremum, context.work_budget);
                    if (minimum ? order >= 0 : order <= 0) {
                        return;
                    }
                }
                // A paged member's values expire after the visitor returns.
                if (&value == &temporary) {
                    total = std::move(temporary);
                    extremum = &total;
                    copied_extremum = copied_leaf;
                } else if (ephemeral) {
                    total = value;
                    extremum = &total;
                    copied_extremum = true;
                } else {
                    extremum = &value;
                }
                return;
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
        };
        if (context.group->paged) {
            context.group->paged->for_each(context.group->count,
                                           [&](const InputRows& input, std::size_t row) {
                                               fold(&input, row, true);
                                               return true;
                                           });
        } else {
            for (std::size_t position = 0; position < context.group->count; ++position) {
                fold(context.rows, context.group->row(position), false);
            }
        }
        if (node.name == "count") {
            return count;
        }
        if (extremum && (extremum != &total || copied_extremum)) {
            charge_dependent_text_copy(*extremum, context);
        }
        if (extremum && extremum != &total) {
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
    if (node.kind == Kind::in_list || quantified_array(node.kind)) {
        const bool membership = node.kind == Kind::in_list;
        const auto relation = membership ? OrderRelation::equal : bound_order_relation(node.name);
        const auto compare = [&](const sql::Expr& candidate) -> std::optional<int> {
            Value scratch;
            const auto& value = evaluate_operand(candidate, context, depth + 1, scratch);
            if (left_null || std::holds_alternative<std::monostate>(value)) {
                return std::nullopt;
            }
            return compare_expression_operands(left, value, context.work_budget);
        };
        return fold_comparisons(std::span(node.children).subspan(1), relation, comparison_quantifier(node),
                                compare);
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
            return truth_value(negate_truth(sql_truth(std::get<bool>(left))));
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
        const auto composition =
            node.name == "and" ? TruthComposition::conjunction : TruthComposition::disjunction;
        const auto lhs = left_null ? SqlTruth::unknown : sql_truth(std::get<bool>(left));
        const auto rhs = right_null ? SqlTruth::unknown : sql_truth(std::get<bool>(right));
        return truth_value(compose_truth(composition, lhs, rhs));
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
    const auto relation = bound_order_relation(node.name);
    return accepts_order(relation, compare_expression_operands(left, right, context.work_budget) <=> 0);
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

constexpr std::size_t kComparisonPredicateWork = 3;
static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / kComparisonPredicateWork);

enum class BigintMatch : unsigned {
    equal = std::to_underlying(OrderRelation::equal),
    unequal = std::to_underlying(OrderRelation::unequal),
    less = std::to_underlying(OrderRelation::less),
    at_most = std::to_underlying(OrderRelation::at_most),
    greater = std::to_underlying(OrderRelation::greater),
    at_least = std::to_underlying(OrderRelation::at_least),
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
    consume_work(budget, checked_result(core::checked_multiply(rows, where.work())));
}

/// Reverse directional comparisons when the column appears on the right operand.
std::optional<BigintMatch> bind_bigint_comparison(std::string_view operation, bool reversed) noexcept {
    if (const auto relation = column_order_relation(operation, reversed)) {
        return static_cast<BigintMatch>(*relation);
    }
    return std::nullopt;
}

// Ordinary predicate binding has already verified every operand and parameter.
[[nodiscard]] std::optional<BoundBigintWhere>
bind_bigint_where(const Table& table, const sql::Expr& predicate, std::span<const Value> parameters,
                  const ExpressionBindings* bindings = nullptr) {
    using Kind = sql::Expression::Kind;
    if (!predicate || predicate->kind != Kind::binary || predicate->children.size() != 2) {
        return std::nullopt;
    }
    const auto operands = column_operands(predicate->children[0].get(), predicate->children[1].get());
    if (!operands) {
        return std::nullopt;
    }
    const auto& [column, constant, reflected] = *operands;
    const bool captured = constant.kind == Kind::correlated_column && bindings;
    const auto* argument = borrow_constant_operand(constant, parameters);
    if (!captured && !argument) {
        return std::nullopt;
    }
    const auto index = find_column(table, column.name);
    if (table.columns[index].type != SqlType::bigint) {
        return std::nullopt;
    }
    Value scratch;
    const auto& value = captured ? correlated_value(*bindings, constant.parameter_index, scratch) : *argument;
    const bool is_null = std::holds_alternative<std::monostate>(value);
    if (!reflected && constant.kind == Kind::literal && is_null) {
        if (predicate->name == "is") {
            return BoundBigintWhere{index, BigintMatch::is_null};
        }
        if (predicate->name == "is not") {
            return BoundBigintWhere{index, BigintMatch::present};
        }
    }
    if (const auto operation = bind_bigint_comparison(predicate->name, reflected)) {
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
        const auto relation = static_cast<OrderRelation>(where.match);
        return scan([&](const Value& cell) noexcept {
            const auto* integer = std::get_if<std::int64_t>(&cell);
            return integer && accepts_order(relation, *integer <=> where.key);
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

/// Select the admitted signed comparison once for a nonnullable native lane.
template <typename Scan>
    requires std::invocable<Scan&, bool (*)(std::int64_t) noexcept>
decltype(auto) with_nonnullable_bigint_matcher(const BoundBigintWhere& where, Scan&& scan) {
    const auto compare = [&]<OrderRelation Relation>() -> decltype(auto) {
        return scan(
            [&](std::int64_t value) noexcept { return accepts_order(Relation, value <=> where.key); });
    };
    switch (where.match) {
    case BigintMatch::equal:
        return compare.template operator()<OrderRelation::equal>();
    case BigintMatch::unequal:
        return compare.template operator()<OrderRelation::unequal>();
    case BigintMatch::less:
        return compare.template operator()<OrderRelation::less>();
    case BigintMatch::at_most:
        return compare.template operator()<OrderRelation::at_most>();
    case BigintMatch::greater:
        return compare.template operator()<OrderRelation::greater>();
    case BigintMatch::at_least:
        return compare.template operator()<OrderRelation::at_least>();
    case BigintMatch::is_null:
    case BigintMatch::never:
        return scan([](std::int64_t) noexcept { return false; });
    case BigintMatch::present:
        return scan([](std::int64_t) noexcept { return true; });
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

/// Visit each matching value in its native dense span or live packed run.
template <typename Compare, typename Visit>
    requires std::predicate<Compare, std::int64_t, std::int64_t> && std::invocable<const Visit&, std::int64_t>
void visit_native_bigint_matches(const InputRows& input, WorkRange range, std::size_t width,
                                 const BoundBigintWhere& where, std::size_t column, const Visit& visit) {
    constexpr Compare compare;
    assert(where.column < width && column < width);
    const auto scan = [&](std::span<const std::int64_t> keys, std::span<const std::int64_t> values,
                          std::size_t rows, std::size_t stride) {
        for (std::size_t row = 0, offset = 0; row < rows; ++row, offset += stride) {
            if (compare(keys[offset], where.key)) {
                visit(values[offset]);
            }
        }
    };
    if (input.paged_join) {
        Value scratch;
        for (auto row = range.begin; row < range.end; ++row) {
            const auto key = std::get<std::int64_t>(input.value(row, where.column, scratch));
            if (compare(key, where.key)) {
                visit(std::get<std::int64_t>(input.value(row, column, scratch)));
            }
        }
    } else if (input.base) {
        scan(input.base->bigint_cells(where.column).subspan(range.begin),
             input.base->bigint_cells(column).subspan(range.begin), range.end - range.begin, 1);
    } else {
        for (auto row = range.begin; row < range.end;) {
            const auto cells = input.delta->bigint_block_at(row);
            const auto rows = std::min(range.end - row, cells.size() / width);
            assert(rows != 0);
            scan(cells.subspan(where.column), cells.subspan(column), rows, width);
            row += rows;
        }
    }
}

/// Prove speculative signed prefixes or replay matching cells with ordered charges.
template <typename Compare>
    requires std::predicate<Compare, std::int64_t, std::int64_t>
Value sum_native_bigint_matches(const InputRows& input, std::size_t width, std::size_t rows,
                                const BoundBigintWhere& where, std::size_t column, std::size_t& work_budget,
                                DatabaseState* workers) {
    if (const auto total =
            try_sum_bigint_ranges(workers, rows, &work_budget, true, [&](WorkRange range) noexcept {
                BigintSumProof proof;
                visit_native_bigint_matches<Compare>(input, range, width, where, column,
                                                     [&](std::int64_t value) noexcept { proof.add(value); });
                return proof;
            })) {
        return *total;
    }
    std::int64_t total = 0;
    bool matched = false;
    visit_native_bigint_matches<Compare>(input, {0, rows}, width, where, column, [&](std::int64_t value) {
        consume_work(work_budget, kSumWorkPerRow);
        total = checked_add(total, value);
        matched = true;
    });
    return matched ? Value{total} : Value{};
}

/// Keep an initial run implicit and allocate membership only after a gap in the selection.
template <typename Compare>
    requires std::predicate<Compare, std::int64_t, std::int64_t>
std::size_t collect_native_bigint_group(const InputRows& input, std::size_t width,
                                        const BoundBigintWhere& where, std::vector<std::size_t>& members,
                                        PagedGroupOrdinals* ordinals) {
    constexpr Compare compare;
    assert(members.empty() && where.column < width);
    std::size_t count = 0;
    const auto visit = [&](std::size_t selected_row, std::int64_t key) {
        if (!compare(key, where.key)) {
            return;
        }
        // After the first excluded row, every match has a higher ordinal than its group index.
        if (selected_row != count) {
            if (members.empty()) {
                members.resize(count);
                std::iota(members.begin(), members.end(), std::size_t{0});
            }
            members.push_back(selected_row);
        }
        ++count;
    };
    if (input.paged_join) {
        assert(ordinals);
        Value scratch;
        for (std::size_t row = 0; row < input.delta_size(); ++row) {
            if (compare(std::get<std::int64_t>(input.value(row, where.column, scratch)), where.key)) {
                ordinals->append(row);
            }
        }
        return ordinals->size();
    }
    const auto& delta = *input.delta;
    for (std::size_t row = 0; row < delta.size();) {
        const auto cells = delta.bigint_block_at(row);
        const auto rows = cells.size() / width;
        assert(rows != 0);
        for (std::size_t position = 0; position < rows; ++position) {
            visit(row + position, cells[position * width + where.column]);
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
        const auto inverse =
            static_cast<BigintMatch>(complement_order_relation(static_cast<OrderRelation>(where.match)));
        return !bounds.has_null && excludes_base(bounds, {where.column, inverse, where.key});
    }
    }
}

/// Settle WHERE before visiting the admitted SUM values or using a checked column summary.
Value sum_filtered_native_bigints(const InputRows& input, std::size_t width, std::size_t rows,
                                  const BoundBigintWhere& where, std::size_t column, std::size_t& work_budget,
                                  DatabaseState* workers) {
    consume_bigint_predicate_work(work_budget, rows, where);
    consume_work(work_budget, 1);
    if (rows == 0 || where.match == BigintMatch::never || where.match == BigintMatch::is_null) {
        return {};
    }
    bool complete = where.match == BigintMatch::present;
    if (input.base) {
        const auto& bounds = input.base->bigint_bounds;
        if (!bounds.empty() && excludes_base(bounds[where.column], where)) {
            return {};
        }
        complete |= !bounds.empty() && includes_base(bounds[where.column], where);
        if (complete && !bounds.empty()) {
            if (const auto total = sum_complete_bigint_column(bounds[column], rows, &work_budget)) {
                return *total;
            }
        }
    }
    if (complete) {
        const GroupRows group{{}, rows};
        if (input.paged_join) {
            Value scratch;
            return sum_bigint_members(group, &work_budget, [&](std::size_t row) {
                return std::get<std::int64_t>(input.value(row, column, scratch));
            });
        }
        if (const auto total =
                try_sum_bigint_ranges(workers, rows, &work_budget, false, [&](WorkRange range) noexcept {
                    return prove_bigint_members(input, group, range, width, column);
                })) {
            return *total;
        }
        if (input.base) {
            const auto values = input.base->bigint_cells(column);
            return sum_bigint_members(group, &work_budget, [values](std::size_t row) { return values[row]; });
        }
        return sum_packed_bigint_delta(*input.delta, group, width, column, &work_budget);
    }
    const auto sum = select_native_bigint_comparison(
        where.match, []<typename Compare>(Compare) { return sum_native_bigint_matches<Compare>; });
    assert(sum);
    return sum(input, width, rows, where, column, work_budget, workers);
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
                    return reduce_select_totals(workers, size, [&](WorkRange range) noexcept {
                        return count(integers.subspan(rows.begin + range.begin, range.end - range.begin),
                                     where.key);
                    });
                }
                return where.match == BigintMatch::present ? size : 0;
            }
            const auto select = []<typename Compare>(Compare) { return count_base_bigints<Compare>; };
            if (const auto count = select_native_bigint_comparison(where.match, select)) {
                const auto cells = std::span(input.base->columns[where.column]).subspan(rows.begin, size);
                return reduce_select_totals(workers, size, [&](WorkRange range) noexcept {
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
            return reduce_select_totals(workers, size, [&](WorkRange range) noexcept {
                return count(*input.delta, {rows.begin + range.begin, rows.begin + range.end}, where);
            });
        }
        return where.match == BigintMatch::present ? size : 0;
    }
    return with_bigint_matcher(
        where, [&](const auto& matches) { return count_column(input, where.column, rows, workers, matches); },
        []() noexcept { return std::size_t{0}; });
}

struct FilteredColumnTotals {
    std::size_t matches = 0;
    std::size_t present = 0;

    /// The disjoint ranges together fit the admitted table extent.
    void operator+=(const FilteredColumnTotals& other) noexcept {
        matches += other.matches;
        present += other.present;
    }
};

/// Count matches for the SQL work charge and present cells for a nullable COUNT result.
FilteredColumnTotals count_filtered_nullable_column(const InputRows& input, std::size_t width,
                                                    std::size_t rows, const BoundBigintWhere& where,
                                                    std::size_t column, DatabaseState* workers) {
    const auto first = input.base && !input.base->bigint_bounds.empty() &&
                               excludes_base(input.base->bigint_bounds[where.column], where)
                           ? input.base_size()
                           : std::size_t{0};
    if (column == where.column) {
        const auto count = count_filtered_bigints(input, width, where, {first, rows}, workers);
        return {count, where.match == BigintMatch::is_null ? std::size_t{0} : count};
    }
    return with_bigint_matcher(
        where,
        [&](const auto& matches) {
            const auto collect = [&](WorkRange range) {
                FilteredColumnTotals total;
                Value scratch;
                for (auto row = first + range.begin; row < first + range.end; ++row) {
                    if (matches(input.value(row, where.column, scratch))) {
                        ++total.matches;
                        total.present +=
                            !std::holds_alternative<std::monostate>(input.value(row, column, scratch));
                    }
                }
                return total;
            };
            if (input.paged_join) {
                return collect({0, rows - first});
            }
            return reduce_select_totals(workers, rows - first,
                                        [&](WorkRange range) noexcept { return collect(range); });
        },
        [] { return FilteredColumnTotals{}; });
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

/// Validate cells and keys in encounter order and report a delta-only composite order.
[[nodiscard]] std::optional<MemoryKeyOrder> validate_rows(const Table& table, const InputRows& rows) {
    const auto base_rows = rows.base_size();
    const auto row_count = core::checked_add(base_rows, rows.delta_size());
    const auto width = table.columns.size();
    if (!row_count || *row_count > kMaxRows || (width != 0 && *row_count > kMaxCells / width)) {
        fail("table exceeds row or cell limit", ErrorCode::limit);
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
    if (!table.primary_key_columns.empty()) {
        assert(rows.delta);
        CompositePrimaryKeys keys{[&](std::size_t left, std::size_t right) {
            return compare_composite_row_keys(table.columns, table.primary_key_columns, rows.base,
                                              *rows.delta, left, right);
        }};
        for (std::size_t row = 0; row < *row_count; ++row) {
            validate_row(row);
            if (!keys.insert(row)) {
                fail("duplicate PRIMARY KEY", ErrorCode::constraint);
            }
        }
        return rows.base ? std::nullopt : keys.take_order();
    }

    std::optional<std::size_t> primary;
    for (std::size_t index = 0; index < width; ++index) {
        if (table.columns[index].primary_key) {
            primary = index;
        }
    }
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
    return std::nullopt;
}

/// Require every nonaggregate column reference to belong to the group key.
void grouped_columns(const sql::Expr& expression, const std::set<std::string_view>& group_by,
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

/// Clip an ordinal interval before converting SQL's nonnegative OFFSET and FETCH.
[[nodiscard]] constexpr WorkRange slice_window(WorkRange candidates, std::uint64_t offset,
                                               std::optional<std::uint64_t> fetch) noexcept {
    assert(candidates.begin <= candidates.end);
    const auto count = candidates.end - candidates.begin;
    const auto skip = offset < count ? static_cast<std::size_t>(offset) : count;
    const auto begin = candidates.begin + skip;
    const auto available = candidates.end - begin;
    const auto size = fetch && *fetch < available ? static_cast<std::size_t>(*fetch) : available;
    return {begin, begin + size};
}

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
    const auto text_units = left && right ? text_comparison_units(left->size(), right->size()) : 0;
    consume_work(work_budget, 1 + text_units);
}

/// Compare charged tuple coordinates, using their byte order directly for TEXT.
template <typename ScalarOrder>
    requires std::same_as<std::invoke_result_t<const ScalarOrder&, const Value&, const Value&>, int>
[[nodiscard]] int compare_charged_key_cells(const Value& left, const Value& right, std::size_t& work_budget,
                                            const ScalarOrder& compare_scalar) {
    const auto* left_text = std::get_if<std::string>(&left);
    const auto* right_text = std::get_if<std::string>(&right);
    charge_key_comparison(work_budget, left_text, right_text);
    return left_text && right_text ? left_text->compare(*right_text) : compare_scalar(left, right);
}

/// Compare compatible GROUP BY cells in the canonical value order with their ordinary charge.
[[nodiscard]] int compare_group_cells(const Value& left, const Value& right, std::size_t& work) {
    return compare_charged_key_cells(left, right, work, [](const Value& lhs, const Value& rhs) {
        const auto order = lhs <=> rhs;
        return order == 0 ? 0 : order < 0 ? -1 : 1;
    });
}

/// Compare one bound key for result ordering or window ranking.
[[nodiscard]] int compare_ordered_cells(const Value& left, const Value& right, sql::WindowOrdering ordering,
                                        std::size_t& work_budget) {
    const auto* left_text = std::get_if<std::string>(&left);
    const auto* right_text = std::get_if<std::string>(&right);
    charge_key_comparison(work_budget, left_text, right_text);
    const bool left_null = std::holds_alternative<std::monostate>(left);
    const bool right_null = std::holds_alternative<std::monostate>(right);
    if (left_null != right_null) {
        return left_null == ordering.nulls_first ? -1 : 1;
    }
    if (left_null) {
        return 0;
    }
    const auto order = left_text && right_text ? left_text->compare(*right_text) : compare(left, right);
    if (order == 0) {
        return 0;
    }
    return (order < 0) != ordering.descending ? -1 : 1;
}

/// Apply the scalar comparison strategy only through the first unequal coordinate.
template <std::ranges::input_range Keys, typename Order>
    requires std::same_as<std::invoke_result_t<Order&, std::ranges::range_reference_t<Keys>>, int>
[[nodiscard]] int lexicographic_order(Keys&& keys, Order&& order) {
    for (auto&& key : keys) {
        const auto compared = std::invoke(order, std::forward<decltype(key)>(key));
        if (compared != 0) {
            return compared;
        }
    }
    return 0;
}

/// Own increasing filtered ordinals or arbitrary key-ordered representatives.
class WindowInputRows {
  public:
    WindowInputRows(std::optional<std::size_t> paged_extent, bool increasing) noexcept
        : extent_(paged_extent) {
        if (extent_ && increasing) {
            increasing_.emplace(*extent_);
        }
    }

    void append(std::size_t row) {
        if (increasing_) {
            increasing_->append(row);
            return;
        }
        if (extent_ && !representatives_ && resident_.size() == PagedSqlCells::kResidentEntries) {
            representatives_.emplace(checked_result(PagedSqlCells::open(std::min(*extent_, kMaxQueryRows))));
            for (const auto ordinal : resident_) {
                write(ordinal);
            }
            std::vector<std::size_t> retired;
            retired.swap(resident_);
        }
        if (representatives_) {
            write(row);
        } else {
            resident_.push_back(row);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return increasing_        ? increasing_->size()
               : representatives_ ? representative_count_
                                  : resident_.size();
    }

    [[nodiscard]] std::size_t operator[](std::size_t ordinal) const {
        if (increasing_) {
            return increasing_->at(ordinal);
        }
        if (!representatives_) {
            return resident_[ordinal];
        }
        if (ordinal >= representative_count_) {
            fail("private window representative exceeds its extent", ErrorCode::corruption);
        }
        const auto row = checked_result(representatives_->read(ordinal));
        if (row == -1) {
            return kNoRow;
        }
        if (row < 0 || static_cast<std::uint64_t>(row) >= *extent_) {
            fail("private window representative differs from its operand", ErrorCode::corruption);
        }
        return static_cast<std::size_t>(row);
    }

  private:
    void write(std::size_t row) {
        static_assert(std::in_range<std::int64_t>(kMaxRows));
        assert(row == kNoRow || row < *extent_);
        const auto encoded = row == kNoRow ? std::int64_t{-1} : static_cast<std::int64_t>(row);
        if (auto written = representatives_->write(representative_count_, encoded); !written) {
            throw ExecutionFailure{std::move(written.error())};
        }
        ++representative_count_;
    }

    std::optional<std::size_t> extent_;
    std::vector<std::size_t> resident_;
    std::optional<PagedGroupOrdinals> increasing_;
    std::optional<PagedSqlCells> representatives_;
    std::size_t representative_count_ = 0;
};

/// Compute ranks in private arrays indexed by the filtered or grouped encounter position.
void compute_ranking(RankingPlan& plan, const InputRows& input, const WindowInputRows& rows,
                     std::size_t& work_budget, const PagedJoinSources* sources) {
    static_assert(std::in_range<std::int64_t>(kMaxQueryRows));
    if (rows.size() == 0) {
        return;
    }
    if (rows.size() > kMaxQueryRows || plan.values.size() > kMaxQueryCells / rows.size()) {
        fail("window result exceeds row or cell limit", ErrorCode::limit);
    }
    const auto cells = rows.size() * plan.values.size();
    consume_work(work_budget, cells);
    if (input.paged_join && cells > PagedSqlCells::kResidentEntries) {
        plan.paged_values.emplace(checked_result(PagedSqlCells::open(cells)));
        plan.paged_rows = rows.size();
    } else {
        for (auto& values : plan.values) {
            values.resize(rows.size());
        }
    }
    const auto store = [&](std::size_t slot, std::size_t ordinal, std::int64_t rank) {
        if (plan.paged_values) {
            if (auto written = plan.paged_values->write(slot * rows.size() + ordinal, rank); !written) {
                throw ExecutionFailure{std::move(written.error())};
            }
        } else {
            plan.values[slot][ordinal] = rank;
        }
    };
    // The calling block keeps the source owners and private permutation. No cell borrow,
    // comparison or page callback may cross the grant, even when several functions share a key.
    const auto settle_ordinal = [&] {
        if (sources) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
            if (const auto* witness = group_commit_testing::observer; witness && witness->rank_ordinal) {
                witness->rank_ordinal(witness->context, plan.paged_values.has_value());
            }
#endif
            sources->finish_step();
        }
    };
    std::vector<std::size_t> permutation;
    std::optional<PagedSqlCells> permutation_pages;
    const bool page_permutation = input.paged_join && rows.size() > PagedSqlCells::kResidentEntries &&
                                  platform::has_qualified_comparison_work();
    for (const auto& [keys, slots] : plan.specifications) {
        if (keys.empty()) {
            const auto slot = *slots[static_cast<std::size_t>(RankingFunction::row_number)];
            for (std::size_t ordinal = 0; ordinal < rows.size(); ++ordinal) {
                store(slot, ordinal, static_cast<std::int64_t>(ordinal + 1));
                settle_ordinal();
            }
            continue;
        }
        const auto compare_keys = [&](std::size_t left, std::size_t right, std::span<const WindowKey> range) {
            Value left_scratch;
            Value right_scratch;
            return lexicographic_order(range, [&](const WindowKey& key) {
                const auto& lhs = input.value(rows[left], key.column, left_scratch);
                const auto& rhs = input.value(rows[right], key.column, right_scratch);
                return compare_ordered_cells(lhs, rhs, {key.descending, key.nulls_first}, work_budget);
            });
        };
        const auto before = [&](std::size_t left, std::size_t right) {
            const auto order = compare_keys(left, right, keys);
            const bool decision = order == 0 ? left < right : order < 0;
            // Both ordinals are owned and all key scratch is gone. The sequential sort retains
            // only its private permutation and must regain shared access before using the answer.
            if (sources) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
                if (const auto* witness = group_commit_testing::observer; witness && witness->rank_decision) {
                    witness->rank_decision(witness->context);
                }
#endif
                sources->finish_step();
            }
            return decision;
        };
        const auto split = std::ranges::find(keys, false, &WindowKey::partition);
        const std::span<const WindowKey> partition_keys{keys.begin(), split};
        const std::span<const WindowKey> order_keys{split, keys.end()};
        std::int64_t position = 0;
        std::int64_t rank = 0;
        std::int64_t dense_rank = 0;
        std::size_t previous = kNoRow;
        const bool need_peers = slots[static_cast<std::size_t>(RankingFunction::rank)] ||
                                slots[static_cast<std::size_t>(RankingFunction::dense_rank)];
        const auto rank_rows = [&](auto& order) {
            std::ranges::sort(order, before);
            for (const std::size_t ordinal : order) {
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
                        store(*slots[index], ordinal, ranks[index]);
                    }
                }
                previous = ordinal;
                settle_ordinal();
            }
        };
        if (page_permutation) {
            if (!permutation_pages) {
                permutation_pages.emplace(checked_result(PagedSqlCells::open(rows.size())));
            }
            const auto write_ordinal = [&](std::size_t slot, std::size_t ordinal) {
                if (auto written = permutation_pages->write(slot, static_cast<std::int64_t>(ordinal));
                    !written) {
                    throw ExecutionFailure{std::move(written.error())};
                }
            };
            const auto read_ordinal = [&](std::size_t slot) {
                const auto ordinal = checked_result(permutation_pages->read(slot));
                if (ordinal < 0 || static_cast<std::uint64_t>(ordinal) >= rows.size()) {
                    fail("private window sort ordinal differs from its operand", ErrorCode::corruption);
                }
                return static_cast<std::size_t>(ordinal);
            };
            for (std::size_t ordinal = 0; ordinal < rows.size(); ++ordinal) {
                write_ordinal(ordinal, ordinal);
            }
            auto order = PagedOrdinalRange{rows.size(), read_ordinal, write_ordinal};
            rank_rows(order);
        } else {
            permutation.resize(rows.size());
            std::iota(permutation.begin(), permutation.end(), std::size_t{0});
            rank_rows(permutation);
        }
    }
}

/// Read admitted sort coordinates through the original typed comparator.
bool ordered_before(std::span<const Value> left_row, std::span<const Value> right_row,
                    std::span<const BoundSortKey> keys, std::size_t& work_budget) {
    return lexicographic_order(keys, [&](const BoundSortKey& key) {
               return compare_ordered_cells(left_row[key.index], right_row[key.index],
                                            {key.descending, key.nulls_first}, work_budget);
           }) < 0;
}

/// Own statement-private payloads and qualified frame coordinates across blocking operators.
class SelectRows {
  public:
    SelectRows(std::vector<Row>& rows, bool allow_spill, std::span<const BoundSortKey> keys,
               PagedJoinRows* destination = nullptr, bool direct = false) noexcept
        : rows_(rows), keys_(keys), destination_(destination), direct_(direct),
          output_begin_(direct ? destination->size() : 0), allow_spill_(allow_spill) {}

    [[nodiscard]] std::size_t size() const noexcept {
        if (compact_payload_) {
            return compact_payload_->size;
        }
        return direct_      ? destination_->size() - output_begin_
               : positions_ ? positions_->size()
                            : rows_.size();
    }

    [[nodiscard]] bool has_paged_coordinates() const noexcept {
        return positions_.has_value();
    }

    [[nodiscard]] bool has_resident_payload() const noexcept {
        return !direct_ && !spool_ && !compact_payload_;
    }

    /// Share the existing payload and key allowances using exact-sized signed cell storage.
    void prepare_compact_payload(std::uint64_t row_id_high_water, std::size_t width) noexcept {
        assert(rows_.empty() && !spool_ && allow_spill_ && !direct_ && allow_compact_keys_ && !keys_.empty());
        static_assert(std::in_range<std::uint32_t>(kMaxQueryRows));
        constexpr auto allowance = kResidentPayloadBytes + kResidentKeyBytes;
        if (!qualified_ || width == 0 || width > (allowance - sizeof(std::uint32_t)) / sizeof(std::int64_t)) {
            return;
        }
        // The source cursor checks strictly increasing RowIds below this bound before decoding each row.
        const auto capacity = static_cast<std::size_t>(
            std::min<std::uint64_t>(row_id_high_water, std::min(kMaxQueryRows, kMaxQueryCells / width)));
        const auto row_bytes = width * sizeof(std::int64_t) + sizeof(std::uint32_t);
        if (capacity == 0 || capacity > allowance / row_bytes) {
            return;
        }
        try {
            compact_payload_.emplace(capacity, width);
        } catch (const std::bad_alloc&) {
            // Both owners are acquired before traversal. The ordinary route remains available.
        }
    }

    void append(Row row, std::size_t bytes) {
        if (compact_payload_) {
            compact_payload_->append(row);
            return;
        }
        if (direct_) {
            destination_->append(std::move(row));
            return;
        }
        if (allow_spill_ && !spool_ &&
            (bytes >= kResidentPayloadBytes || rows_.size() == PagedSqlCells::kResidentEntries)) {
            promote(row.values.size());
        }
        if (spool_) {
            stage(std::move(row));
        } else {
            rows_.push_back(std::move(row));
        }
    }

    /// Consume complete native lanes before the source cursor reuses its scratch.
    void append(std::span<const std::int64_t> cells, std::size_t bytes) {
        if (compact_payload_) {
            compact_payload_->append(cells);
            return;
        }
        Row row;
        row.values.reserve(cells.size());
        for (const auto cell : cells) {
            row.values.emplace_back(cell);
        }
        append(std::move(row), bytes);
    }

    /// The two reader slots remain independent while a comparator borrows both spans.
    [[nodiscard]] std::span<const Value> cells(std::size_t ordinal, std::size_t reader) {
        assert(!compact_payload_);
        if (positions_) {
            return frame_cells(checked_result(positions_->at(ordinal)), reader);
        }
        return cells(rows_[ordinal], reader);
    }

    void order_and_slice(std::uint64_t offset, const std::optional<std::uint64_t>& fetch, std::size_t& work) {
        if (compact_payload_) {
            selected_ = slice_window({0, compact_payload_->size}, offset, fetch);
            if (selected_->begin != compact_payload_->size) {
                compact_payload_->sort(keys_, work);
            }
            return;
        }
        if (positions_) {
            const auto output = slice_window({0, positions_->size()}, offset, fetch);
            selected_ = output;
            if (output.begin == positions_->size()) {
                return;
            }
            permutation_.emplace(checked_result(PagedSqlCells::open(positions_->size())));
            const auto write = [&](std::size_t position, std::size_t ordinal) {
                require_transfer(permutation_->write(position, static_cast<std::int64_t>(ordinal)));
            };
            for (std::size_t ordinal = 0; ordinal < positions_->size(); ++ordinal) {
                write(ordinal, ordinal);
            }
            auto permutation = paged_row_ordinal_range(
                positions_->size(), [&](std::size_t index) { return order_ordinal(index); }, write);
            std::ranges::sort(permutation, [&](std::size_t left, std::size_t right) {
                const auto first = cells(left, 0);
                const auto second = cells(right, 1);
                return ordered_before(first, second, keys_, work);
            });
            return;
        }
        const auto output = slice_window({0, rows_.size()}, offset, fetch);
        if (output.begin == rows_.size()) {
            rows_.clear();
            return;
        }
        const auto keys = compact_keys_ ? std::span<const BoundSortKey>{remapped_} : keys_;
        std::ranges::sort(rows_, [&](const Row& left, const Row& right) {
            const auto first = cells(left, 0);
            const auto second = cells(right, 1);
            return ordered_before(first, second, keys, work);
        });
        rows_.resize(output.end);
        skip(output.begin);
    }

    void skip(std::size_t prefix) {
        assert(!compact_payload_);
        if (positions_) {
            selected_ = WorkRange{prefix, positions_->size()};
        } else {
            rows_.erase(rows_.begin(), rows_.begin() + static_cast<std::ptrdiff_t>(prefix));
        }
    }

    /// Emit only rows retained by the final window, without building a second payload bag.
    void finish() {
        readers_ = {};
        if (compact_payload_) {
            assert(selected_);
            const auto output = *selected_;
            if (!destination_) {
                rows_.reserve(output.end - output.begin);
            }
            for (auto position = output.begin; position < output.end; ++position) {
                auto row = compact_payload_->gather(position);
                if (destination_) {
                    destination_->append(std::move(row));
                } else {
                    rows_.push_back(std::move(row));
                }
            }
            compact_payload_.reset();
            return;
        }
        if (positions_) {
            const auto output = selected_.value_or(WorkRange{0, positions_->size()});
            if (!destination_) {
                rows_.reserve(output.end - output.begin);
            }
            for (auto position = output.begin; position < output.end; ++position) {
                const auto frame = checked_result(positions_->at(order_ordinal(position)));
                auto row = checked_result(spool_->read(frame));
                if (destination_) {
                    destination_->append(std::move(row));
                } else {
                    rows_.push_back(std::move(row));
                }
            }
            return;
        }
        if (spool_) {
            for (auto& row : rows_) {
                row = checked_result(spool_->read(position(row)));
                if (destination_) {
                    destination_->append(std::move(row));
                }
            }
        } else if (destination_) {
            for (auto& row : rows_) {
                destination_->append(std::move(row));
            }
        }
        if (destination_) {
            rows_.clear();
        }
    }

  private:
    static constexpr std::size_t kResidentPayloadBytes = 2 * 1024 * 1024;
    static constexpr std::size_t kResidentKeyBytes = 2 * 1024 * 1024;
    static constexpr auto kSpoolBytes = kMaxQueryBytes + kMaxQueryRows * PagedRowSpool::kRecordOverhead;
    static_assert(std::in_range<std::int64_t>(kSpoolBytes));

    struct CompactPayload {
        CompactPayload(std::size_t row_capacity, std::size_t row_width)
            : values(std::make_unique_for_overwrite<std::int64_t[]>(row_capacity * row_width)),
              ordinals(std::make_unique_for_overwrite<std::uint32_t[]>(row_capacity)), capacity(row_capacity),
              width(row_width) {}

        [[nodiscard]] std::span<std::int64_t> next_cells(std::size_t columns) {
            if (size >= capacity || columns != width) {
                fail("compact SQL sort payload exceeds its admitted extent", ErrorCode::corruption);
            }
            return std::span{values.get(), capacity * width}.subspan(size * width, width);
        }

        void append(const Row& row) {
            auto output = next_cells(row.values.size());
            for (std::size_t column = 0; column < width; ++column) {
                const auto* value = std::get_if<std::int64_t>(&row.values[column]);
                if (!value) {
                    fail("compact SQL sort payload is not a non-null BIGINT", ErrorCode::corruption);
                }
                output[column] = *value;
            }
            ++size;
        }

        void append(std::span<const std::int64_t> cells) {
            std::ranges::copy(cells, next_cells(cells.size()).begin());
            ++size;
        }

        [[nodiscard]] std::span<const std::int64_t> cells(std::size_t ordinal) const noexcept {
            assert(ordinal < size);
            return std::span<const std::int64_t>{values.get(), size * width}.subspan(ordinal * width, width);
        }

        void sort(std::span<const BoundSortKey> keys, std::size_t& work) {
            auto order = std::span{ordinals.get(), size};
            std::iota(order.begin(), order.end(), std::uint32_t{0});
            auto permutation = paged_row_ordinal_range(
                size, [&](std::size_t index) { return static_cast<std::size_t>(order[index]); },
                [&](std::size_t index, std::size_t ordinal) {
                    assert(ordinal < size);
                    order[index] = static_cast<std::uint32_t>(ordinal);
                });
            std::ranges::sort(permutation, [&](std::size_t left, std::size_t right) {
                const auto first = cells(left);
                const auto second = cells(right);
                return lexicographic_order(keys, [&](const BoundSortKey& key) {
                           charge_key_comparison(work, nullptr, nullptr);
                           const auto lhs = first[key.index];
                           const auto rhs = second[key.index];
                           if (lhs == rhs) {
                               return 0;
                           }
                           return (lhs < rhs) != key.descending ? -1 : 1;
                       }) < 0;
            });
        }

        [[nodiscard]] Row gather(std::size_t position) const {
            assert(position < size);
            const auto source = cells(ordinals[position]);
            Row row;
            row.values.reserve(width);
            for (const auto cell : source) {
                row.values.emplace_back(cell);
            }
            return row;
        }

        std::unique_ptr<std::int64_t[]> values;
        std::unique_ptr<std::uint32_t[]> ordinals;
        const std::size_t capacity;
        const std::size_t width;
        std::size_t size = 0;
    };

    struct Reader {
        std::optional<std::uint64_t> position;
        Row row;
    };

    static void require_transfer(Result<void> result) {
        if (!result) {
            throw ExecutionFailure{std::move(result.error())};
        }
    }

    [[nodiscard]] std::size_t order_ordinal(std::size_t index) {
        if (!permutation_) {
            return index;
        }
        const auto ordinal = checked_result(permutation_->read(index));
        if (ordinal < 0 || static_cast<std::uint64_t>(ordinal) >= positions_->size()) {
            fail("private SQL sort ordinal is outside its input", ErrorCode::corruption);
        }
        return static_cast<std::size_t>(ordinal);
    }

    [[nodiscard]] static std::uint64_t position(const Row& slot) noexcept {
        assert(!slot.values.empty());
        const auto* offset = std::get_if<std::int64_t>(&slot.values.back());
        assert(offset && *offset >= 0);
        return static_cast<std::uint64_t>(*offset);
    }

    [[nodiscard]] std::span<const Value> cells(const Row& row, std::size_t reader) {
        if (!spool_ || compact_keys_) {
            return row.values;
        }
        return frame_cells(position(row), reader);
    }

    [[nodiscard]] std::span<const Value> frame_cells(std::uint64_t offset, std::size_t reader) {
        auto& cache = readers_[reader];
        if (cache.position != offset) {
            cache.row = checked_result(spool_->read(offset));
            cache.position = offset;
        }
        return cache.row.values;
    }

    /// Prepare a compact key projection only when no DISTINCT comparison needs the full row.
    void prepare_keys(std::size_t width) {
        if (keys_.empty() || !allow_compact_keys_) {
            return;
        }
        std::vector<std::size_t> compact_index(width, width);
        columns_.reserve(std::min(keys_.size(), width));
        remapped_.reserve(keys_.size());
        for (const auto& key : keys_) {
            auto& index = compact_index[key.index];
            if (index == width) {
                index = columns_.size();
                columns_.push_back(key.index);
            }
            remapped_.push_back({index, key.descending, key.nulls_first});
        }
        compact_keys_ = true;
    }

    void promote(std::size_t width) {
        spool_.emplace(checked_result(PagedRowSpool::open(kSpoolBytes)));
        prepare_keys(width);
        std::vector<Row> prefix;
        prefix.swap(rows_);
        for (auto& row : prefix) {
            stage(std::move(row));
        }
    }

    /// Admit each native key owner before retaining it, including any external TEXT allocation.
    [[nodiscard]] bool charge_keys(const Row& row) noexcept {
        auto remaining = key_bytes_remaining_;
        const auto fixed_bytes = (columns_.size() + 1) * sizeof(Value);
        if (fixed_bytes > remaining) {
            return false;
        }
        remaining -= fixed_bytes;
        for (const auto column : columns_) {
            if (const auto* string = std::get_if<std::string>(&row.values[column])) {
                if (string->capacity() >= remaining) {
                    return false;
                }
                remaining -= string->capacity() + 1;
            }
        }
        key_bytes_remaining_ = remaining;
        return true;
    }

    static void keep_position(Row& row) {
        Row replacement;
        replacement.values.push_back(std::move(row.values.back()));
        row = std::move(replacement);
    }

    void stage(Row row) {
        const auto offset = checked_result(spool_->append(row));
        if (compact_keys_ && !charge_keys(row)) {
            compact_keys_ = false;
            if (!qualified_) {
                for (auto& prior : rows_) {
                    keep_position(prior);
                }
            }
        }
        if (!compact_keys_ && qualified_) {
            if (!positions_) {
                positions_.emplace(kMaxQueryRows, kSpoolBytes);
                for (const auto& prior : rows_) {
                    require_transfer(positions_->append(position(prior)));
                }
                std::vector<Row> retired;
                retired.swap(rows_);
            }
            require_transfer(positions_->append(offset));
            return;
        }
        Row replacement;
        if (compact_keys_) {
            replacement.values.reserve(columns_.size() + 1);
            for (const auto column : columns_) {
                replacement.values.push_back(std::move(row.values[column]));
            }
        }
        replacement.values.emplace_back(static_cast<std::int64_t>(offset));
        rows_.push_back(std::move(replacement));
    }

  public:
    void retain_full_keys() noexcept {
        assert(!spool_ && !compact_payload_);
        allow_compact_keys_ = false;
    }

  private:
    std::vector<Row>& rows_;
    std::span<const BoundSortKey> keys_;
    PagedJoinRows* destination_;
    const bool direct_;
    // The branch-local admission precedes projection. The common receiver admits combined rows later.
    const std::size_t output_begin_;
    const bool allow_spill_;
    const bool qualified_ = platform::has_qualified_comparison_work();
    bool allow_compact_keys_ = true;
    bool compact_keys_ = false;
    std::size_t key_bytes_remaining_ = kResidentKeyBytes;
    std::optional<CompactPayload> compact_payload_;
    std::optional<PagedRowSpool> spool_;
    std::optional<PagedRowOffsets> positions_;
    std::optional<PagedSqlCells> permutation_;
    std::optional<WorkRange> selected_;
    std::array<Reader, 2> readers_;
    std::vector<std::size_t> columns_;
    std::vector<BoundSortKey> remapped_;
};

struct DistinctRowOrder {
    using is_transparent = void;
    using BorrowedKey = std::span<const Value* const>;
    SelectRows& rows;
    std::size_t& work_budget;

    /// Resolve an owning candidate or an existing result to its contiguous cell span.
    static std::span<const Value> entries(const Row& row, std::size_t) noexcept {
        return row.values;
    }

    std::span<const Value> entries(std::size_t ordinal, std::size_t reader) const {
        return rows.cells(ordinal, reader);
    }

    /// Retain the borrowed candidate's projection order.
    static BorrowedKey entries(BorrowedKey key, std::size_t) noexcept {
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
        const auto lhs_entries = entries(left, 0);
        const auto rhs_entries = entries(right, 1);
        return lexicographic_order(std::views::iota(std::size_t{0}, lhs_entries.size()),
                                   [&](std::size_t column) {
                                       const auto& lhs = cell(lhs_entries[column]);
                                       const auto& rhs = cell(rhs_entries[column]);
                                       return compare_charged_key_cells(lhs, rhs, work_budget, compare);
                                   }) < 0;
    }
};

/// Keep membership and its comparison schedule independent of spill and output ownership.
class DistinctIndex {
    using Native = std::set<std::size_t, DistinctRowOrder>;

  public:
    using Hint = std::variant<Native::const_iterator, PagedDistinctLinks::Hint>;

    DistinctIndex(DistinctRowOrder order, std::size_t capacity, bool page_links)
        : order_(order), native_(order), capacity_(capacity),
          page_links_(page_links && platform::has_qualified_comparison_work()) {
        static_assert(kMaxQueryRows <= PagedDistinctLinks::kMaxNodes);
    }

    template <class Key> [[nodiscard]] std::optional<Hint> probe(const Key& key) const {
        if (paged_) {
            const auto hint = checked_result(paged_->lower_bound(key, order_));
            if (const auto next = hint.successor(); next && !order_(key, *next)) {
                return std::nullopt;
            }
            return hint;
        }
        const auto hint = native_.lower_bound(key);
        if (hint != native_.end() && !order_(key, *hint)) {
            return std::nullopt;
        }
        return hint;
    }

    void insert(Hint hint, std::size_t ordinal) {
        if (paged_) {
            require_insert(paged_->insert(std::get<PagedDistinctLinks::Hint>(hint), ordinal, order_));
        } else {
            native_.emplace_hint(std::get<Native::const_iterator>(hint), ordinal);
            if (page_links_ &&
                (native_.size() >= PagedSqlCells::kResidentEntries || order_.rows.has_paged_coordinates())) {
                promote();
            }
        }
    }

  private:
    static void require_insert(Result<void> added) {
        if (!added) {
            throw ExecutionFailure{std::move(added.error())};
        }
    }

    void promote() {
        static_assert(PagedSqlCells::kResidentEntries <= std::numeric_limits<std::uint32_t>::max());
        std::vector<std::uint32_t> ranks(native_.size());
        std::uint32_t rank = 0;
        for (const auto ordinal : native_) {
            if (ordinal >= ranks.size()) {
                fail("private DISTINCT ordinal is outside its input", ErrorCode::corruption);
            }
            ranks[ordinal] = rank++;
        }
        const auto rank_before = [&](std::size_t left, std::size_t right) {
            return ranks[left] < ranks[right];
        };
        auto links = checked_result(PagedDistinctLinks::open(capacity_));
        for (std::size_t ordinal = 0; ordinal < ranks.size(); ++ordinal) {
            const auto hint = checked_result(links.lower_bound(ordinal, rank_before));
            require_insert(links.insert(hint, ordinal, rank_before));
        }
        native_.clear();
        paged_.emplace(std::move(links));
    }

    DistinctRowOrder order_;
    Native native_;
    const std::size_t capacity_;
    const bool page_links_;
    std::optional<PagedDistinctLinks> paged_;
};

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

[[nodiscard]] bool is_identity_projection(std::span<const SelectProjection> projections,
                                          std::size_t width) noexcept {
    return std::ranges::equal(projections, std::views::iota(std::size_t{0}, width),
                              [](const SelectProjection& projection, std::size_t column) {
                                  return !projection.expression && projection.column == column;
                              });
}

/// Copy a checked list of direct projection cells through the current input accessor.
template <typename ReadCell>
    requires std::same_as<std::invoke_result_t<ReadCell&, std::size_t>, const Value&>
Row gather_direct_projection(std::span<const SelectProjection> projections, ReadCell&& read) {
    Row row;
    row.values.reserve(projections.size());
    for (const auto& projection : projections) {
        row.values.push_back(std::invoke(read, projection.column));
    }
    return row;
}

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
        const WorkRanges ranges{rows.size(), kTasksPerWorker * executor.worker_count()};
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
        auto copied = executor.parallel_for(ranges.count(), fill_block);
        if (!copied) {
            // Busy arrives before callbacks, so the caller can borrow the original input.
            if (copied.error().code == ErrorCode::busy) {
                return std::nullopt;
            }
            return std::unexpected(std::move(copied.error()));
        }
        return std::optional{std::move(rows)};
    } catch (const std::bad_alloc&) {
        return failure_with_optional_text(ErrorCode::limit,
                                          "insufficient memory to materialize SELECT input");
    }
}

struct BigintOrderCandidate {
    std::int64_t first;
    std::int64_t second;
    std::size_t ordinal;
};

/// Own compact candidate records in encounter order until the qualified sort mutates them.
class BigintOrderCandidates {
  public:
    BigintOrderCandidates(WorkRange source, bool allow_spill) noexcept
        : source_(source), allow_spill_(allow_spill && capacity() > PagedSqlCells::kResidentEntries) {}

    void prepare_unfiltered() {
        if (allow_spill_) {
            open_pages();
        } else {
            resident_.reserve(capacity());
        }
    }

    void append(BigintOrderCandidate candidate) {
        if (allow_spill_ && !pages_ && !failure_ && count_ == PagedSqlCells::kResidentEntries) {
            open_pages();
            for (std::size_t ordinal = 0; ordinal < resident_.size() && !failure_; ++ordinal) {
                save(ordinal, resident_[ordinal]);
            }
            std::vector<BigintOrderCandidate> retired;
            retired.swap(resident_);
        }
        if (!failure_) {
            if (pages_) {
                save(count_, candidate);
            } else {
                resident_.push_back(candidate);
            }
        }
        ++count_;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return count_;
    }

    void settle_collection() {
        if (failure_) {
            throw ExecutionFailure{std::move(*failure_)};
        }
    }

    template <typename Compare>
        requires std::predicate<const Compare&, const BigintOrderCandidate&, const BigintOrderCandidate&>
    void sort(const Compare& compare) {
        if (pages_) {
            const auto write = [&](std::size_t position, const BigintOrderCandidate& candidate) {
                if (auto stored = pages_->write_record(position, encode(candidate)); !stored) {
                    throw ExecutionFailure{std::move(stored.error())};
                }
            };
            auto range =
                paged_record_range(count_, [&](std::size_t position) { return load(position); }, write);
            std::ranges::sort(range, compare);
        } else {
            std::ranges::sort(resident_, compare);
        }
    }

    [[nodiscard]] std::size_t source_ordinal(std::size_t position) const {
        return pages_ ? load(position).ordinal : resident_[position].ordinal;
    }

  private:
    static constexpr std::size_t kFields = 3;
    static_assert(kMaxQueryRows <= std::numeric_limits<std::size_t>::max() / kFields);
    static_assert(std::in_range<std::int64_t>(kMaxRows));

    [[nodiscard]] std::size_t capacity() const noexcept {
        return source_.end - source_.begin;
    }

    [[nodiscard]] static std::array<std::int64_t, kFields> encode(const BigintOrderCandidate& row) noexcept {
        return {row.first, row.second, static_cast<std::int64_t>(row.ordinal)};
    }

    [[nodiscard]] BigintOrderCandidate load(std::size_t position) const {
        assert(position < count_);
        const auto values = checked_result(pages_->read_record<kFields>(position));
        const auto ordinal = static_cast<std::uint64_t>(values[2]);
        if (ordinal < source_.begin || ordinal >= source_.end) {
            fail("private compact order ordinal differs from its source", ErrorCode::corruption);
        }
        return {values[0], values[1], static_cast<std::size_t>(ordinal)};
    }

    void open_pages() {
        auto opened = PagedSqlCells::open(capacity() * kFields);
        if (!opened) {
            failure_.emplace(std::move(opened.error()));
            return;
        }
        pages_.emplace(std::move(*opened));
    }

    void save(std::size_t position, const BigintOrderCandidate& row) {
        if (auto written = pages_->write_record(position, encode(row)); !written) {
            failure_.emplace(std::move(written.error()));
        }
    }

    const WorkRange source_;
    const bool allow_spill_;
    std::vector<BigintOrderCandidate> resident_;
    std::optional<PagedSqlCells> pages_;
    std::optional<Error> failure_;
    std::size_t count_ = 0;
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
                          BigintOrderCandidates& candidates, const auto& accepts) {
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
            candidates.append({first ^ first_mask, second ^ second_mask, row});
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
                                             BigintOrderCandidates& candidates, bool two_keys,
                                             std::uint64_t offset, std::uint64_t fetch,
                                             std::size_t& work_budget, PagedJoinRows* destination) {
    candidates.settle_collection();
    const auto output = slice_window({0, candidates.size()}, offset, fetch);
    if (output.begin == candidates.size()) {
        return {};
    }
    // Both record types enter the same comparison-driven libc++ sort.
    candidates.sort([&](const BigintOrderCandidate& left, const BigintOrderCandidate& right) {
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
    std::vector<Row> result;
    if (!destination) {
        result.reserve(output.end - output.begin);
    }
    Value scratch;
    for (auto index = output.begin; index < output.end; ++index) {
        const auto ordinal = candidates.source_ordinal(index);
        auto row = gather_direct_projection(projections, [&](std::size_t column) -> const Value& {
            return input.value(ordinal, column, scratch);
        });
        if (destination) {
            destination->append(std::move(row));
        } else {
            result.push_back(std::move(row));
        }
    }
    return result;
}

/// Collect every eligible row after charging the unfiltered projection bound.
std::optional<std::vector<Row>>
compact_bigint_order_window(const Table& table, const InputRows& input, std::size_t row_count,
                            std::span<const SelectProjection> projections, std::span<const BoundSortKey> keys,
                            std::uint64_t offset, std::uint64_t fetch, std::size_t& work_budget,
                            PagedJoinRows* destination) {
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
    BigintOrderCandidates candidates{{0, row_count}, input.paged_join != nullptr};
    candidates.prepare_unfiltered();
    collect_bigint_order(input, table.columns.size(), {0, row_count}, projections, keys, candidates,
                         [](const auto&) noexcept { return true; });
    return finish_compact_bigint_order(input, projections, candidates, keys.size() == 2, offset, fetch,
                                       work_budget, destination);
}

/// Admit guarded filters, order compact matching keys and materialize the bounded output.
std::optional<std::vector<Row>> compact_filtered_bigint_order_window(
    const Table& table, const InputRows& input, WorkRange rows, std::span<const SelectProjection> projections,
    std::span<const BoundSortKey> keys, const sql::Expr& predicate,
    const std::optional<BoundBigintWhere>& bigint_where, std::uint64_t offset, std::uint64_t fetch,
    std::size_t& work_budget, PagedJoinRows* destination) {
    const auto row_count = rows.end - rows.begin;
    if (predicate->kind == sql::Expression::Kind::literal &&
        std::holds_alternative<bool>(predicate->literal) && std::get<bool>(predicate->literal)) {
        // Literal TRUE cannot prune the base and consumes one unit per input row.
        assert(rows.begin == 0);
        if (row_count > work_budget) {
            return std::nullopt;
        }
        auto available = work_budget - row_count;
        auto window = compact_bigint_order_window(table, input, row_count, projections, keys, offset, fetch,
                                                  available, destination);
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
    BigintOrderCandidates candidates{rows, input.paged_join != nullptr};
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
                                       work_budget, destination);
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

void admit_select_row(std::size_t rows, std::size_t width) {
    if (rows >= kMaxQueryRows || rows >= kMaxQueryCells / width) {
        fail("query result exceeds row or cell limit", ErrorCode::limit);
    }
}

void account_select_cell(const Value& value, std::size_t budget, std::size_t& row_bytes) {
    const auto bytes = result_cell_bytes(value);
    if (bytes > budget - row_bytes) {
        fail("query result exceeds 64 MiB limit", ErrorCode::limit);
    }
    row_bytes += bytes;
}

/// Evaluate each projected cell before acquiring its result ownership.
Row project_select_row(std::span<const SelectProjection> projections, const Evaluation& evaluation,
                       std::span<const sql::Expr> bound_projections, std::size_t budget,
                       std::size_t& row_bytes) {
    assert(bound_projections.empty() || bound_projections.size() == projections.size());
    Row row;
    row.values.reserve(projections.size());
    for (std::size_t index = 0; index < projections.size(); ++index) {
        const auto& projection = projections[index];
        Value scratch;
        bool copied_leaf = false;
        const auto& value = [&]() -> const Value& {
            if (projection.expression) {
                const auto& expression = !bound_projections.empty() && bound_projections[index]
                                             ? bound_projections[index]
                                             : *projection.expression;
                return evaluate_operand(expression, evaluation, 0, scratch, &copied_leaf);
            }
            consume_work(evaluation);
            const auto& column = evaluation.rows->value(evaluation.row, projection.column, scratch);
            copied_leaf = &column == &scratch;
            return column;
        }();
        account_select_cell(value, budget, row_bytes);
        if (copied_leaf || &value != &scratch) {
            charge_dependent_text_copy(value, evaluation);
        }
        if (&value == &scratch) {
            row.values.push_back(std::move(scratch));
        } else {
            row.values.push_back(value);
        }
    }
    return row;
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
    RowComparison comparison;

    /// Charge the complete predicate before comparing its immutable scalar leaves.
    bool matches(const Evaluation& evaluation) const {
        consume_work(evaluation, 3 + 2 * degree);
        const auto& input = *evaluation.rows;
        const auto base_rows = input.base_size();
        const auto packed = input.delta && evaluation.row >= base_rows && input.delta->stores_bigints()
                                ? input.delta->bigints_at(evaluation.row - base_rows)
                                : std::span<const std::int64_t>{};
        Value scratch;
        const auto order = fold_row_order(degree, comparison.mode, [&](std::size_t index) {
            const auto& [column, key] = fields[index];
            const auto* value = packed.empty()
                                    ? std::get_if<std::int64_t>(&input.value(evaluation.row, column, scratch))
                                    : &packed[column];
            return order_field(!value, !key, [&] { return *value <=> *key; });
        });
        return order && accepts_order(comparison.relation, *order <=> 0);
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
    auto comparison = read_row_comparison(predicate->name);
    if (!comparison || left.size() < 2 || left.size() > kInlineRowDegree || right.size() != left.size()) {
        return std::nullopt;
    }
    const bool reversed = left.front()->kind != Kind::column;
    const auto& columns = reversed ? right : left;
    const auto& constants = reversed ? left : right;
    if (reversed) {
        comparison->relation = reflect_order_relation(comparison->relation);
    }
    BoundBigintRowWhere bound{.degree = left.size(), .comparison = *comparison};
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
    static constexpr std::size_t kWork = 1 + 2 * kComparisonPredicateWork;
    using TextBounds = RangeEndpoints<const std::string*>;

    std::size_t column;
    bool lower_inclusive;
    bool upper_inclusive;
    std::variant<RangeEndpoints<std::int64_t>, TextBounds> endpoints;

    [[nodiscard]] bool matches_bigint(std::int64_t value,
                                      const RangeEndpoints<std::int64_t>& bounds) const noexcept {
        return (lower_inclusive ? value >= bounds.lower : value > bounds.lower) &&
               (upper_inclusive ? value <= bounds.upper : value < bounds.upper);
    }

    [[nodiscard]] static std::size_t text_work(std::size_t bytes, const TextBounds& bounds) noexcept {
        return text_comparison_units(bytes, bounds.lower->size()) +
               text_comparison_units(bytes, bounds.upper->size());
    }

    [[nodiscard]] bool matches_text(std::string_view value, const TextBounds& bounds) const noexcept {
        const auto lower_order = value.compare(*bounds.lower);
        if (lower_order < 0 || (lower_order == 0 && !lower_inclusive)) {
            return false;
        }
        const auto upper_order = value.compare(*bounds.upper);
        return upper_order < 0 || (upper_order == 0 && upper_inclusive);
    }

    /// Visit the shared column once and settle both original comparisons before returning.
    [[nodiscard]] bool matches(const Evaluation& evaluation) const {
        // AND and both inequalities visit seven nodes. Their admitted leaves cannot fail.
        consume_work(*evaluation.work_budget, kWork);
        Value scratch;
        const auto& cell = evaluation.rows->value(evaluation.row, column, scratch);
        if (const auto* bounds = std::get_if<RangeEndpoints<std::int64_t>>(&endpoints)) {
            const auto* value = std::get_if<std::int64_t>(&cell);
            return value && matches_bigint(*value, *bounds);
        }
        const auto* value = std::get_if<std::string>(&cell);
        if (!value) {
            return false;
        }
        const auto& bounds = std::get<TextBounds>(endpoints);
        consume_work(*evaluation.work_budget, text_work(value->size(), bounds));
        return matches_text(*value, bounds);
    }
};

struct RangeTerm {
    std::string_view column;
    const Value* key;
    IntervalEndpoint endpoint;
};

/// Normalize a leaf inequality to column-left form after ordinary predicate binding.
std::optional<RangeTerm> bind_range_term(const sql::Expression& node,
                                         std::span<const Value> parameters) noexcept {
    using Kind = sql::Expression::Kind;
    if (node.kind != Kind::binary || node.children.size() != 2) {
        return std::nullopt;
    }
    const auto operands = column_operands(node.children[0].get(), node.children[1].get());
    if (!operands) {
        return std::nullopt;
    }
    const auto relation = column_order_relation(node.name, operands->reflected);
    const auto endpoint = relation.and_then(interval_endpoint);
    if (!endpoint) {
        return std::nullopt;
    }
    if (const auto* value = borrow_constant_operand(operands->argument, parameters)) {
        return RangeTerm{operands->column.name, value, *endpoint};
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
    if (!left || !right || left->column != right->column || left->endpoint.side == right->endpoint.side) {
        return std::nullopt;
    }
    const auto column = find_column(table, left->column);
    const bool left_is_low = left->endpoint.side == IntervalSide::lower;
    const auto& low = left_is_low ? *left : *right;
    const auto& high = left_is_low ? *right : *left;
    if (table.columns[column].type == SqlType::bigint) {
        const auto* lower = std::get_if<std::int64_t>(low.key);
        const auto* upper = std::get_if<std::int64_t>(high.key);
        if (lower && upper) {
            return BoundSelectRange{column, low.endpoint.inclusive, high.endpoint.inclusive,
                                    RangeEndpoints{*lower, *upper}};
        }
    } else if (table.columns[column].type == SqlType::text) {
        const auto* lower = std::get_if<std::string>(low.key);
        const auto* upper = std::get_if<std::string>(high.key);
        if (lower && upper) {
            return BoundSelectRange{column, low.endpoint.inclusive, high.endpoint.inclusive,
                                    RangeEndpoints{lower, upper}};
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

/// Choose the bound residual once for the whole scalar scan.
template <typename Scan>
decltype(auto) with_select_residual(ResidualWhere& residual, const sql::Expr& predicate, const Scan& scan) {
    return std::visit(
        [&](auto& matcher) -> decltype(auto) {
            if constexpr (std::same_as<std::remove_cvref_t<decltype(matcher)>, std::monostate>) {
                return scan([&](const Evaluation& evaluation) { return selected(predicate, evaluation); });
            } else {
                return scan([&](const Evaluation& evaluation) { return matcher.matches(evaluation); });
            }
        },
        residual);
}

/// Prove the exact key domain and the fixed comparison charge for one component.
bool admits_fixed_key_argument(const Column& column, const Value& value) {
    if (value.valueless_by_exception() ||
        (!std::holds_alternative<std::monostate>(value) && value_type(value) != column_type(column.type))) {
        return false;
    }
    const auto* text = std::get_if<std::string>(&value);
    return !text || text->size() < kTextBytesPerWorkUnit ||
           (column.max_length != 0 && column.max_length < kTextBytesPerWorkUnit);
}

/// Admit equality on the primary-key column in either operand order.
const Value* primary_point_argument(const Table& table, std::size_t key_column, const sql::Expr& predicate,
                                    std::span<const Value> parameters, const ExpressionBindings* bindings,
                                    Value* capture_scratch) {
    using Kind = sql::Expression::Kind;
    if (key_column >= table.columns.size() || !predicate || predicate->kind != Kind::binary ||
        predicate->name != "=" || predicate->children.size() != 2 || !predicate->children[0] ||
        !predicate->children[1]) {
        return nullptr;
    }
    const auto& left = *predicate->children[0];
    const auto& right = *predicate->children[1];
    const bool reversed = left.kind != Kind::column;
    const auto& column = reversed ? right : left;
    const auto& constant = reversed ? left : right;
    const auto& primary = table.columns[key_column];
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

/// Borrow an equality argument only from a witness owned by the current delta.
const Value* memory_point_key(const Table& table, const sql::Expr& predicate,
                              std::span<const Value> parameters, const ExpressionBindings* bindings = nullptr,
                              Value* capture_scratch = nullptr) {
    const auto& witness = table.memory_primary_key;
    if (!witness || table.base || witness->row_count != table.delta.size()) {
        return nullptr;
    }
    return primary_point_argument(table, witness->column, predicate, parameters, bindings, capture_scratch);
}

/// Resolve a NULL argument as an admitted miss without probing the index.
MemoryPrimaryKeyProbe probe_nullable_memory_primary_key(const Table& table, const Value& key) noexcept {
    return std::holds_alternative<std::monostate>(key) ? MemoryPrimaryKeyProbe{true, {}}
                                                       : probe_memory_primary_key(table, key);
}

struct BoundKeyArgument {
    std::size_t position;
    const Value* value;
};

/// Admit the exact key domain and the fixed comparison charge for a borrowed argument.
std::optional<BoundKeyArgument> bind_key_argument(const Table& table, std::span<const std::size_t> key,
                                                  const sql::Expression* column,
                                                  const sql::Expression* argument,
                                                  std::span<const Value> parameters) {
    if (!column || !argument || column->kind != sql::Expression::Kind::column) {
        return std::nullopt;
    }
    const auto member = std::ranges::find_if(
        key, [&](std::size_t ordinal) { return table.columns[ordinal].name == column->name; });
    const auto* value = borrow_constant_operand(*argument, parameters);
    if (member == key.end() || !value || !admits_fixed_key_argument(table.columns[*member], *value)) {
        return std::nullopt;
    }
    return BoundKeyArgument{static_cast<std::size_t>(member - key.begin()), value};
}

constexpr std::size_t kMaxKeyConjuncts = kInlineRowDegree + 1;

/// Charge one comparison per leaf and one AND per interior node.
constexpr std::size_t key_conjunction_work(std::size_t leaves) noexcept {
    assert(leaves != 0 && leaves <= std::numeric_limits<std::size_t>::max() / (kComparisonPredicateWork + 1));
    return leaves * kComparisonPredicateWork + (leaves - 1);
}

static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / key_conjunction_work(kMaxKeyConjuncts));
static_assert(key_conjunction_work(kMaxKeyConjuncts) <= std::numeric_limits<std::uint8_t>::max());
static_assert(kComparisonPredicateWork + 2 * kInlineRowDegree <= key_conjunction_work(kMaxKeyConjuncts));

/// Fold a bounded AND tree in source order and return the work of the complete predicate.
template <typename Visitor>
    requires requires(Visitor& visit, BoundKeyArgument argument, OrderRelation relation) {
        { visit(argument, relation) } -> std::same_as<bool>;
    }
std::optional<std::uint8_t>
visit_key_conjunction(const Table& table, std::span<const std::size_t> key, const sql::Expression& predicate,
                      std::span<const Value> parameters, std::size_t leaves, Visitor&& visit) {
    using Kind = sql::Expression::Kind;
    assert(leaves != 0 && leaves <= kMaxKeyConjuncts);
    std::array<const sql::Expression*, kMaxKeyConjuncts> terms{&predicate};
    std::size_t pending = 1;
    std::size_t settled = 0;
    while (pending != 0) {
        const auto* node = terms[--pending];
        if (!node || node->kind != Kind::binary || node->children.size() != 2) {
            return std::nullopt;
        }
        const auto* left = node->children.front().get();
        const auto* right = node->children.back().get();
        if (!left || !right) {
            return std::nullopt;
        }
        if (node->name == "and") {
            if (settled + pending + 2 > leaves) {
                return std::nullopt;
            }
            terms[pending++] = right;
            terms[pending++] = left;
            continue;
        }
        const auto operands = column_operands(left, right);
        if (!operands) {
            return std::nullopt;
        }
        const auto relation = column_order_relation(node->name, operands->reflected);
        if (!relation) {
            return std::nullopt;
        }
        const auto argument =
            bind_key_argument(table, key, &operands->column, &operands->argument, parameters);
        if (!argument || !visit(*argument, *relation)) {
            return std::nullopt;
        }
        ++settled;
    }
    if (settled != leaves) {
        return std::nullopt;
    }
    return static_cast<std::uint8_t>(key_conjunction_work(settled));
}

struct CompositePointKey {
    std::array<const Value*, kInlineRowDegree> components{};
    std::size_t degree;
    const MemoryKeyOrder* order;
    std::uint8_t predicate_visits;
    bool text_only = true;

    /// Charge all expression visits in either admitted predicate shape.
    [[nodiscard]] std::size_t work() const noexcept {
        return predicate_visits;
    }

    /// Search the checked tuple order and retain the rank for a prepared deletion.
    [[nodiscard]] MemoryPrimaryKeyProbe probe(const Table& table, std::size_t* hit_rank = nullptr) const {
        assert(order == checked_composite_key_order(table));
        const auto bound = std::span{components}.first(degree);
        if (std::ranges::any_of(
                bound, [](const Value* value) { return std::holds_alternative<std::monostate>(*value); })) {
            return {true, {}};
        }
        const auto locate = [&](const auto& compare_at) -> MemoryPrimaryKeyProbe {
            const auto ranks = std::views::iota(std::size_t{0}, static_cast<std::size_t>(order->row_count));
            const auto search = [&](const auto& row_at) -> MemoryPrimaryKeyProbe {
                const auto position = std::ranges::partition_point(
                    ranks, [&](std::size_t rank) { return compare_at(row_at(rank)) < 0; });
                if (position != ranks.end()) {
                    const auto row = row_at(*position);
                    if (compare_at(row) == 0) {
                        if (hit_rank) {
                            *hit_rank = *position;
                        }
                        return {true, row};
                    }
                }
                return {true, {}};
            };
            if (order->ordered()) {
                return search(std::identity{});
            }
            return search([&](std::size_t rank) { return order->live_ordinal(rank); });
        };
        if (text_only) {
            std::array<std::string_view, kInlineRowDegree> sought{};
            for (std::size_t part = 0; part < degree; ++part) {
                sought[part] = std::get<std::string>(*bound[part]);
            }
            // Both the stored cells and the borrowed arguments have the checked TEXT domain.
            return locate([&](std::size_t row) {
                const auto cells = table.delta[row];
                for (std::size_t part = 0; part < degree; ++part) {
                    const auto& text = std::get<std::string>(cells[table.primary_key_columns[part]]);
                    const auto comparison = std::string_view{text}.compare(sought[part]);
                    if (comparison != 0) {
                        return comparison;
                    }
                }
                return 0;
            });
        }
        return locate([&](std::size_t row) {
            // Both the native and boxed layouts borrow one complete live row for the probe.
            const auto packed =
                table.delta.stores_bigints() ? table.delta.bigints_at(row) : std::span<const std::int64_t>{};
            const auto boxed = packed.empty() ? table.delta[row] : std::span<const Value>{};
            for (std::size_t part = 0; part < degree; ++part) {
                const auto column = table.primary_key_columns[part];
                const auto& wanted = *components[part];
                const std::partial_ordering component_order =
                    packed.empty() ? boxed[column] <=> wanted
                                   : packed[column] <=> std::get<std::int64_t>(wanted);
                if (component_order != 0) {
                    return component_order;
                }
            }
            return std::partial_ordering::equivalent;
        });
    }
};

/// Bind exactly the key members and prove the ordinary predicate has a fixed work charge.
std::optional<CompositePointKey> bind_composite_point_key(const Table& table, const sql::Expr& predicate,
                                                          std::span<const Value> parameters,
                                                          bool paged_pair = false) {
    using Kind = sql::Expression::Kind;
    const auto& key = table.primary_key_columns;
    const auto* order = checked_composite_key_order(table);
    if ((!order && !paged_pair) || key.size() < 2 || key.size() > kInlineRowDegree || !predicate ||
        predicate->kind != Kind::binary || predicate->children.size() != 2) {
        return std::nullopt;
    }
    CompositePointKey bound{
        .degree = key.size(),
        .order = order,
        .predicate_visits = static_cast<std::uint8_t>(kComparisonPredicateWork + 2 * key.size()),
    };
    const auto accept_equality = [&](BoundKeyArgument argument, OrderRelation relation) {
        auto& component = bound.components[argument.position];
        if (relation != OrderRelation::equal || component) {
            return false;
        }
        component = argument.value;
        bound.text_only &= table.columns[key[argument.position]].type == SqlType::text;
        return true;
    };
    if (predicate->name == "and") {
        const auto work =
            visit_key_conjunction(table, key, *predicate, parameters, key.size(), accept_equality);
        if (!work) {
            return std::nullopt;
        }
        bound.predicate_visits = *work;
        return bound;
    }
    if (predicate->name != "=" || !row_constructor(predicate->children.front()) ||
        !row_constructor(predicate->children.back())) {
        return std::nullopt;
    }
    const auto& left = predicate->children.front()->children;
    const auto& right = predicate->children.back()->children;
    if (left.size() != key.size() || right.size() != key.size() || !left.front()) {
        return std::nullopt;
    }
    const bool reversed = left.front()->kind != Kind::column;
    const auto& columns = reversed ? right : left;
    const auto& constants = reversed ? left : right;
    for (std::size_t part = 0; part < key.size(); ++part) {
        const auto argument =
            bind_key_argument(table, key, columns[part].get(), constants[part].get(), parameters);
        if (!argument || !accept_equality(*argument, OrderRelation::equal)) {
            return std::nullopt;
        }
    }
    return bound;
}

/// Admit an ordered BIGINT key only from the active data and generation witness.
std::optional<std::size_t> ordered_bigint_primary_column(const Table& table) noexcept {
    if (table.base) {
        return table.delta.empty() ? table.base->ordered_bigint_primary : std::nullopt;
    }
    if (table.delta.size() > kMaxRows) {
        return std::nullopt;
    }
    if (has_ordered_memory_primary_key(table)) {
        return table.memory_primary_key->column;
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

enum class PagedExpressionMode { scalar, aggregate, projection, group_count };

/// Admit scalar, global aggregate and keyless ranking syntax without resident rows.
bool paged_expression(const sql::Expr& expression, PagedExpressionMode mode = PagedExpressionMode::scalar,
                      std::size_t depth = 0) noexcept {
    using Kind = sql::Expression::Kind;
    if (!expression) {
        return true;
    }
    if (depth >= kMaxExpressionDepth ||
        (mode == PagedExpressionMode::scalar && expression->kind == Kind::call) ||
        expression->kind == Kind::subquery || expression->kind == Kind::correlated_column) {
        return false;
    }
    if (expression->kind == Kind::ranking_window) {
        return mode == PagedExpressionMode::projection && expression->name == "row_number" &&
               expression->children.empty() && expression->window_order && expression->window_order->empty();
    }
    if (mode == PagedExpressionMode::group_count && expression->kind == Kind::call) {
        return expression->name == "count" && expression->children.size() == 1 &&
               expression->children.front() && expression->children.front()->kind == Kind::star;
    }
    return std::ranges::all_of(expression->children, [&](const sql::Expr& child) {
        return paged_expression(child, mode, depth + 1);
    });
}

/// A checked interval and its complete reference work, owned by a single direct strategy.
class DirectWindowPlan {
  public:
    [[nodiscard]] static constexpr std::optional<DirectWindowPlan>
    admit(WorkRange candidates, WorkRange output, std::size_t projection_width,
          std::size_t keys_per_comparison, std::size_t predicate_work, std::size_t work_budget) noexcept {
        if (candidates.begin > output.begin || output.begin > output.end || output.end > candidates.end) {
            return std::nullopt;
        }
        const bool ordered = keys_per_comparison != 0;
        const auto count = candidates.end - candidates.begin;
        const auto emitted_rows = output.end - output.begin;
        const auto charged_rows = ordered ? count : emitted_rows;
        if (projection_width == 0 || charged_rows > kMaxQueryRows ||
            charged_rows > kMaxQueryCells / projection_width || predicate_work > work_budget) {
            return std::nullopt;
        }
        const auto cells = charged_rows * projection_width;
        const auto available = work_budget - predicate_work;
        if (cells > available) {
            return std::nullopt;
        }

        std::size_t sort_work = 0;
        if (ordered && output.begin != candidates.end) {
            static_assert(kMaxQueryRows <= std::numeric_limits<std::uint32_t>::max());
            const auto comparisons = platform::ascending_row_sort_work(static_cast<std::uint32_t>(count));
            if (!comparisons || *comparisons > (available - cells) / keys_per_comparison) {
                return std::nullopt;
            }
            sort_work = *comparisons * keys_per_comparison;
        }

        const auto emitted_cells = emitted_rows * projection_width;
        return DirectWindowPlan{output, predicate_work, emitted_cells, cells - emitted_cells, sort_work};
    }

    [[nodiscard]] constexpr WorkRange output() const noexcept {
        return output_;
    }

    [[nodiscard]] constexpr std::size_t predicate_work() const noexcept {
        return predicate_work_;
    }

    [[nodiscard]] constexpr std::size_t discarded_cells() const noexcept {
        return discarded_cells_;
    }

    [[nodiscard]] constexpr std::size_t sort_work() const noexcept {
        return sort_work_;
    }

    [[nodiscard]] constexpr std::size_t total_work() const noexcept {
        return predicate_work_ + emitted_cells_ + discarded_cells_ + sort_work_;
    }

  private:
    constexpr DirectWindowPlan(WorkRange output, std::size_t predicate_work, std::size_t emitted_cells,
                               std::size_t discarded_cells, std::size_t sort_work) noexcept
        : output_(output), predicate_work_(predicate_work), emitted_cells_(emitted_cells),
          discarded_cells_(discarded_cells), sort_work_(sort_work) {}

    WorkRange output_;
    std::size_t predicate_work_;
    std::size_t emitted_cells_;
    std::size_t discarded_cells_;
    std::size_t sort_work_;
};

static_assert([] {
    constexpr auto streamed = DirectWindowPlan::admit({3, 6}, {4, 5}, 2, 0, 9, 11);
    constexpr auto exhausted = DirectWindowPlan::admit({3, 6}, {6, 6}, 2, 1, 1, 7);
    return streamed && streamed->total_work() == 11 && streamed->discarded_cells() == 0 && exhausted &&
           exhausted->total_work() == 7 && exhausted->discarded_cells() == 6 && exhausted->sort_work() == 0 &&
           !DirectWindowPlan::admit({3, 6}, {4, 5}, 2, 0, 9, 10) &&
           !DirectWindowPlan::admit({3, 6}, {2, 5}, 2, 0, 9, 30);
}());

/// Search the independently verified monotone source without constructing a resident key vector.
std::size_t ordered_paged_bigint_bound(const PagedJoinRows& source, std::size_t column, std::int64_t key,
                                       bool upper = false) {
    const auto ordinals = std::views::iota(std::size_t{0}, source.size());
    const auto key_at = [&](std::size_t row) {
        Value scratch;
        return std::get<std::int64_t>(source.value(row, column, scratch));
    };
    const auto found = upper ? std::ranges::upper_bound(ordinals, key, {}, key_at)
                             : std::ranges::lower_bound(ordinals, key, {}, key_at);
    return static_cast<std::size_t>(found - ordinals.begin());
}

/// Preserve the bounded primary-range debit through either checked navigation strategy.
[[nodiscard]] constexpr std::size_t independent_range_work(std::size_t rows, std::size_t matches) noexcept {
    static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / BoundSelectRange::kWork);
    const auto ordinary = rows * BoundSelectRange::kWork;
    const auto search = std::size_t{2} * (2 + static_cast<std::size_t>(std::bit_width(rows)));
    if (ordinary <= search) {
        return ordinary;
    }
    return search + std::min(ordinary - search, matches * BoundSelectRange::kWork);
}

static_assert(independent_range_work(0, 0) == 0);
static_assert(independent_range_work(1, 1) == BoundSelectRange::kWork);
static_assert(independent_range_work(1'000'000, 16) == 44 + 16 * BoundSelectRange::kWork);

/// Prove a key interval and the reference work before gathering its surviving rows.
std::optional<DirectWindowPlan>
primary_select_window(const Table& table, const std::optional<BoundBigintWhere>& where,
                      const BoundSelectRange* range, std::span<const SelectProjection> projections,
                      std::span<const BoundSortKey> keys, std::uint64_t offset,
                      std::optional<std::uint64_t> fetch, std::size_t work_budget, bool ordered_join_input,
                      const PagedJoinRows* paged) {
    const bool ordered = !keys.empty();
    const auto* endpoints = range ? std::get_if<RangeEndpoints<std::int64_t>>(&range->endpoints) : nullptr;
    if ((!endpoints && !(where && ordered && fetch)) || keys.size() > 1) {
        return std::nullopt;
    }
    const auto column = endpoints ? range->column : where->column;
    if (ordered) {
        const auto key = keys.front();
        const auto& order = projections[key.index];
        if (key.descending || order.expression || order.column != column) {
            return std::nullopt;
        }
    }
    if ((paged ? paged->ordered_primary() : ordered_bigint_primary_column(table)) != column) {
        return std::nullopt;
    }
    if (std::ranges::any_of(projections, [&table](const SelectProjection& projection) {
            return projection.expression || table.columns[projection.column].type == SqlType::text;
        })) {
        return std::nullopt;
    }
    const auto rows = paged ? paged->size() : table.base ? table.base->row_count : table.delta.size();
    const auto bound_for = [&](std::int64_t key, bool upper) {
        return paged ? ordered_paged_bigint_bound(*paged, column, key, upper)
                     : ordered_bigint_bound(table, column, key, upper);
    };
    WorkRange candidates;
    std::size_t work_per_row;
    if (endpoints) {
        const auto begin = bound_for(endpoints->lower, !range->lower_inclusive);
        const auto end = bound_for(endpoints->upper, range->upper_inclusive);
        candidates = {begin, std::max(begin, end)};
        work_per_row = BoundSelectRange::kWork;
    } else {
        const bool suffix = where->match == BigintMatch::greater || where->match == BigintMatch::at_least;
        if (!suffix && where->match != BigintMatch::less && where->match != BigintMatch::at_most) {
            return std::nullopt;
        }
        const bool upper = where->match == BigintMatch::greater || where->match == BigintMatch::at_most;
        const auto bound = bound_for(where->key, upper);
        candidates = suffix ? WorkRange{bound, rows} : WorkRange{0, bound};
        work_per_row = where->work();
    }
    const auto output = slice_window(candidates, offset, fetch);
    static_assert(kMaxQueryCells <= kMaxQueryBytes / kDecimalCellBytes);
    static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / BoundSelectRange::kWork);
    // Streaming stops at the last requested match only when FETCH is satisfied.
    const auto visits = !ordered && fetch && *fetch <= candidates.end - output.begin ? output.end : rows;
    auto predicate_work = visits * work_per_row;
    if (ordered_join_input && endpoints && !ordered && offset == 0 && !fetch) {
        predicate_work = independent_range_work(rows, candidates.end - candidates.begin);
    }
    return DirectWindowPlan::admit(candidates, output, projections.size(), keys.size(), predicate_work,
                                   work_budget);
}

struct BoundTextKeyInterval {
    std::array<const std::string*, kInlineRowDegree - 1> prefix{};
    RangeEndpoints<const std::string*> endpoints{};
    std::uint8_t predicate_visits = 0;
    bool lower_inclusive = false;
    bool upper_inclusive = false;
};

/// Bind equalities on the leading columns and an interval on the final TEXT key member.
std::optional<BoundTextKeyInterval> bind_text_key_interval(const Table& table,
                                                           std::span<const std::size_t> key,
                                                           const sql::Expression& predicate,
                                                           std::span<const Value> parameters) {
    BoundTextKeyInterval interval;
    const auto accept_bound = [&](BoundKeyArgument argument, OrderRelation relation) {
        const auto* value = std::get_if<std::string>(argument.value);
        if (!value || table.columns[key[argument.position]].nullable) {
            return false;
        }
        if (argument.position + 1 != key.size()) {
            auto& target = interval.prefix[argument.position];
            if (relation != OrderRelation::equal || target) {
                return false;
            }
            target = value;
            return true;
        }
        const auto boundary = interval_endpoint(relation);
        if (!boundary) {
            return false;
        }
        const bool lower = boundary->side == IntervalSide::lower;
        auto& endpoint = lower ? interval.endpoints.lower : interval.endpoints.upper;
        if (endpoint) {
            return false;
        }
        endpoint = value;
        (lower ? interval.lower_inclusive : interval.upper_inclusive) = boundary->inclusive;
        return true;
    };
    // Every accepted leaf fills a distinct leading slot or endpoint.
    const auto work = visit_key_conjunction(table, key, predicate, parameters, key.size() + 1, accept_bound);
    if (!work) {
        return std::nullopt;
    }
    interval.predicate_visits = *work;
    return interval;
}

/// Locate the first key at or past the lexicographic boundary on the validated encounter order.
std::size_t ordered_text_key_bound(const DeltaRows& rows, std::span<const std::size_t> key,
                                   const BoundTextKeyInterval& interval, std::string_view endpoint,
                                   bool after_equal) noexcept {
    const auto ordinals = std::views::iota(std::size_t{0}, rows.size());
    const auto found = std::ranges::partition_point(ordinals, [&](std::size_t ordinal) {
        const auto row = rows[ordinal];
        for (std::size_t index = 0; index + 1 < key.size(); ++index) {
            const auto order =
                std::string_view{std::get<std::string>(row[key[index]])}.compare(*interval.prefix[index]);
            if (order != 0) {
                return order < 0;
            }
        }
        const auto order = std::string_view{std::get<std::string>(row[key.back()])}.compare(endpoint);
        return order < 0 || (after_equal && order == 0);
    });
    return static_cast<std::size_t>(found - ordinals.begin());
}

/// Prove all candidate projection bytes and the varying sort key's zero text surcharge.
bool admits_ordered_text_payload(const Table& table, WorkRange candidates,
                                 std::span<const SelectProjection> projections, std::size_t varying_key,
                                 bool compares_keys) noexcept {
    const auto count = candidates.end - candidates.begin;
    auto allowance = kMaxQueryBytes - count * projections.size() * kDecimalCellBytes;
    bool check_bytes = false;
    for (const auto& projection : projections) {
        const auto& column = table.columns[projection.column];
        const auto text_bytes = column.max_length == 0 ? kMaxTextBytes : column.max_length;
        if (column.type == SqlType::text) {
            if (count != 0 && text_bytes > allowance / count) {
                check_bytes = true;
                break;
            }
            allowance -= count * text_bytes;
        }
    }
    const auto width = table.columns[varying_key].max_length;
    const bool check_sort_text = compares_keys && (width == 0 || width >= kTextBytesPerWorkUnit);
    if (!check_sort_text && !check_bytes) {
        return true;
    }
    auto available = kMaxQueryBytes;
    for (auto ordinal = candidates.begin; ordinal < candidates.end; ++ordinal) {
        const auto row = table.delta[ordinal];
        if (check_sort_text && std::get<std::string>(row[varying_key]).size() >= kTextBytesPerWorkUnit) {
            return false;
        }
        if (check_bytes) {
            for (const auto& projection : projections) {
                const auto bytes = result_cell_bytes(row[projection.column]);
                if (bytes > available) {
                    return false;
                }
                available -= bytes;
            }
        }
    }
    return true;
}

/// Replace the ordered scan and sort with a checked contiguous slice of live TEXT-key rows.
std::optional<std::vector<Row>>
select_ordered_text_interval(const Table& table, const sql::Expression& predicate,
                             std::span<const Value> parameters, std::span<const SelectProjection> projections,
                             std::span<const BoundSortKey> sort_keys, std::uint64_t offset,
                             std::optional<std::uint64_t> fetch, std::size_t& work_budget) {
    if (predicate.kind != sql::Expression::Kind::binary || predicate.name != "and" ||
        table.delta.stores_bigints() || std::ranges::any_of(projections, &SelectProjection::expression)) {
        return std::nullopt;
    }
    std::array<std::size_t, 1> unary;
    std::span<const std::size_t> key;
    if (const auto* order = checked_composite_key_order(table); order && order->ordered()) {
        key = table.primary_key_columns;
    } else if (const auto* scalar = checked_ordered_memory_primary_key(table)) {
        unary.front() = scalar->column;
        key = unary;
    }
    if (key.empty() || key.size() > kInlineRowDegree || table.columns[key.back()].type != SqlType::text) {
        return std::nullopt;
    }
    const auto leading = key.first(key.size() - 1);
    const auto varying = std::ranges::find_if(sort_keys, [&](const BoundSortKey& sort) {
        return !std::ranges::contains(leading, projections[sort.index].column);
    });
    if (varying == sort_keys.end() || projections[varying->index].column != key.back() ||
        varying->descending) {
        return std::nullopt;
    }
    const auto comparisons_per_call = static_cast<std::size_t>(varying - sort_keys.begin()) + 1;
    const auto interval = bind_text_key_interval(table, key, predicate, parameters);
    if (!interval) {
        return std::nullopt;
    }
    const auto predicate_work = table.delta.size() * interval->predicate_visits;
    if (predicate_work > work_budget) {
        return std::nullopt;
    }
    const auto begin = ordered_text_key_bound(table.delta, key, *interval, *interval->endpoints.lower,
                                              !interval->lower_inclusive);
    const auto end = ordered_text_key_bound(table.delta, key, *interval, *interval->endpoints.upper,
                                            interval->upper_inclusive);
    const WorkRange candidates{begin, std::max(begin, end)};
    const auto window =
        DirectWindowPlan::admit(candidates, slice_window(candidates, offset, fetch), projections.size(),
                                comparisons_per_call, predicate_work, work_budget);
    if (!window ||
        !admits_ordered_text_payload(table, candidates, projections, key.back(), window->sort_work() != 0)) {
        return std::nullopt;
    }

    consume_work(work_budget, window->total_work());
    const auto slice = window->output();
    std::vector<Row> output;
    output.reserve(slice.end - slice.begin);
    for (auto ordinal = slice.begin; ordinal < slice.end; ++ordinal) {
        const auto source = table.delta[ordinal];
        output.push_back(gather_direct_projection(
            projections, [&](std::size_t column) -> const Value& { return source[column]; }));
    }
    return output;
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
    std::vector<sql::Expr> bound_projections;
    sql::Expr bound_where;
    BoundScalarBudget scalar_budget;
    bool bound_where_attempted = false;
};

struct PreparedNamedSubquery {
    const Table& table;
    PreparedSelect select;
};

/// Lower only scalar roots whose evaluator does not depend on original node identity.
class BoundScalarLowerer {
  public:
    BoundScalarLowerer(std::span<const BoundScalarColumn> columns, BoundScalarBudget& budget) noexcept
        : columns_(columns), budget_(budget) {}

    [[nodiscard]] sql::Expr lower(const sql::Expr& root, std::size_t depth = 0) {
        using Kind = sql::Expression::Kind;
        if (!root || depth >= kMaxExpressionDepth || budget_.nodes == 0) {
            return {};
        }
        --budget_.nodes;
        if (root->kind == Kind::column) {
            const auto found =
                std::ranges::lower_bound(columns_, static_cast<const sql::Expression*>(root.get()),
                                         std::less<const sql::Expression*>{}, &BoundScalarColumn::syntax);
            if (found == columns_.end() || found->syntax != root.get()) {
                return {};
            }
            auto bound = std::make_shared<sql::Expression>();
            bound->kind = Kind::bound_column;
            bound->parameter_index = static_cast<std::size_t>(found - columns_.begin());
            return bound;
        }
        if (root->kind == Kind::subquery || root->kind == Kind::ranking_window ||
            root->kind == Kind::json_exists || root->kind == Kind::call ||
            root->kind == Kind::correlated_column || root->kind == Kind::bound_column ||
            root->kind == Kind::star || root->children.size() > budget_.nodes) {
            return {};
        }
        sql::Expr result;
        for (std::size_t index = 0; index < root->children.size(); ++index) {
            const auto& original = root->children[index];
            auto child = lower(original, depth + 1);
            if (!child) {
                return {};
            }
            if (child != original) {
                if (!result) {
                    const auto* literal = std::get_if<std::string>(&root->literal);
                    const auto literal_bytes = literal ? literal->size() : 0;
                    if (root->name.size() > budget_.text_bytes ||
                        literal_bytes > budget_.text_bytes - root->name.size()) {
                        return {};
                    }
                    budget_.text_bytes -= root->name.size() + literal_bytes;
                    result = std::make_shared<sql::Expression>(*root);
                }
                result->children[index] = std::move(child);
            }
        }
        return result ? result : root;
    }

  private:
    std::span<const BoundScalarColumn> columns_;
    BoundScalarBudget& budget_;
};

/// Preserve the ordinary syntax for operator admission and own optional scalar executable roots.
void lower_prepared_scalars(PreparedSelect& plan, const sql::Select& statement) noexcept {
    auto& bindings = plan.bindings;
    bindings.capture_scalar_columns = false;
    auto columns = bindings.scalar_descriptors();
    const auto discard = [&] {
        bindings.discard_scalar_descriptors();
        std::vector<sql::Expr>{}.swap(plan.bound_projections);
        plan.bound_where.reset();
    };
    if (columns.empty() || plan.group_query || !plan.group_indices.empty() || !plan.ranking.slots.empty() ||
        !bindings.correlations.empty() || plan.remaining == std::uint64_t{0}) {
        discard();
        return;
    }
    std::ranges::sort(columns, std::less<const sql::Expression*>{}, &BoundScalarColumn::syntax);
    for (std::size_t index = 1; index < columns.size(); ++index) {
        const auto& prior = columns[index - 1];
        const auto& current = columns[index];
        if (prior.syntax == current.syntax &&
            (prior.ordinal != current.ordinal || prior.type != current.type ||
             prior.nullable != current.nullable)) {
            discard();
            return;
        }
    }
    const auto end = std::unique(columns.begin(), columns.end(), [](const auto& left, const auto& right) {
        return left.syntax == right.syntax;
    });
    bindings.truncate_scalar_descriptors(static_cast<std::size_t>(end - columns.begin()));
    try {
        BoundScalarLowerer lowerer{bindings.scalar_descriptors(), plan.scalar_budget};
        for (std::size_t index = 0; index < plan.projections.size(); ++index) {
            const auto* expression = plan.projections[index].expression;
            if (expression) {
                auto lowered = lowerer.lower(*expression);
                if (lowered && lowered != *expression) {
                    if (plan.bound_projections.empty()) {
                        plan.bound_projections.resize(plan.projections.size());
                    }
                    plan.bound_projections[index] = std::move(lowered);
                }
            }
        }
    } catch (const std::bad_alloc&) {
        discard();
        return;
    }
    if (!statement.where && plan.bound_projections.empty()) {
        discard();
    }
}

/// Direct admitted predicates retain their existing matcher and incur no lowered-root allocation.
const sql::Expr& executable_scalar_predicate(PreparedSelect& plan, const sql::Expr& syntax,
                                             const ResidualWhere& residual) noexcept {
    if (!plan.bound_where_attempted && syntax && std::holds_alternative<std::monostate>(residual) &&
        !plan.bindings.scalar_descriptors().empty()) {
        plan.bound_where_attempted = true;
        try {
            BoundScalarLowerer lowerer{plan.bindings.scalar_descriptors(), plan.scalar_budget};
            auto lowered = lowerer.lower(syntax);
            if (lowered != syntax) {
                plan.bound_where = std::move(lowered);
            }
        } catch (const std::bad_alloc&) {
            // The original checked predicate remains the authoritative fallback.
        }
    }
    return plan.bound_where ? plan.bound_where : syntax;
}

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
    expression_bindings.capture_scalar_columns =
        statement.group_by.empty() && !statement.having && correlations.empty();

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
    std::set<std::string_view> group_columns;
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
    lower_prepared_scalars(prepared, statement);
    return prepared;
}

/// Settle dense signed group counts after certifying all keys and their lookup charges.
template <typename Map, typename Add>
    requires std::invocable<const Add&, std::size_t, typename Map::mapped_type&>
[[nodiscard]] bool collect_dense_group_counts(Map& groups, const Add& add, std::span<const std::int64_t> keys,
                                              const BigintColumnBounds& bounds, std::size_t& work_budget) {
    constexpr std::size_t kSlots = 16;
    const auto key_distance =
        static_cast<std::uint64_t>(bounds.maximum) - static_cast<std::uint64_t>(bounds.minimum);
    if (!bounds.has_value || key_distance >= kSlots) {
        return false;
    }

    struct Lookup {
        typename Map::mapped_type* group = nullptr;
        std::size_t work = 0;
        std::size_t generation = 0;
    };

    std::array<Lookup, kSlots> recent{};
    const auto slot_index = [](std::int64_t key) { return static_cast<std::uint64_t>(key) % kSlots; };
    std::size_t generation = 1;
    std::size_t certified = 0;
    const auto lookup = [&](std::size_t row, std::int64_t key) {
        auto& slot = recent[slot_index(key)];
        // Every possible key has its own slot. Only insertion can invalidate its comparison count.
        if (slot.generation == generation) {
            consume_work(work_budget, slot.work);
            add(row, *slot.group);
            return;
        }
        const auto before = work_budget;
        auto& group = groups[key];
        if (group.count == 0) {
            ++generation;
            certified = 0;
        } else {
            slot = {&group, before - work_budget, generation};
            ++certified;
        }
        add(row, group);
    };
    assert(keys.size() >= DeltaRows::kRowsPerBlock);
    const auto key_count = key_distance + 1;
    std::size_t next = 0;
    while (next < DeltaRows::kRowsPerBlock && certified < key_count) {
        lookup(next, keys[next]);
        ++next;
    }
    if (certified == key_count) {
        std::size_t max_work = 0;
        for (const auto& slot : recent) {
            if (slot.generation == generation) {
                max_work = std::max(max_work, slot.work);
            }
        }
        // The largest certified lookup bounds all charges in the admitted prefix.
        const auto remaining = keys.size() - next;
        const auto count = max_work == 0 ? remaining : std::min(remaining, work_budget / max_work);
        std::array<std::size_t, kSlots> counts{};
        if (key_count == 1) {
            counts[slot_index(bounds.minimum)] = count;
        } else {
            for (const auto key : keys.subspan(next, count)) {
                ++counts[slot_index(key)];
            }
        }
        for (std::size_t index = 0; index < kSlots; ++index) {
            if (counts[index] != 0) {
                const auto& slot = recent[index];
                assert(slot.generation == generation && slot.group != nullptr);
                consume_work(work_budget, counts[index] * slot.work);
                slot.group->count += counts[index];
            }
        }
        next += count;
    }
    // Keep the original row order when calibration or the budget limits batching.
    for (; next < keys.size(); ++next) {
        lookup(next, keys[next]);
    }
    return true;
}

struct JoinSelectInput {
    const PagedJoinRows* rows = nullptr;
    std::optional<std::size_t> cardinality{};
};

/// Execute with fresh row state, borrowing one completed preparation and its active capture frames.
QueryResult execute_select(const sql::Select& statement, const Table& table,
                           std::span<const Value> parameters, PreparedSelect& prepared,
                           DatabaseState* materialization_workers = nullptr,
                           DatabaseState* scan_workers = nullptr, bool published_file = false,
                           std::size_t* shared_work = nullptr,
                           const std::function<JoinSelectInput()>& fill_join = {},
                           bool ordered_join_input = false, PagedJoinRows* destination = nullptr) {
    using Kind = sql::Expression::Kind;
    QueryResult result;
    const auto complete = [&]() -> QueryResult {
        if (destination) {
            for (auto& row : result.rows) {
                destination->append(std::move(row));
            }
            result.rows.clear();
        }
        return std::move(result);
    };
    auto offset = prepared.offset;
    auto remaining = prepared.remaining;
    if (remaining == std::uint64_t{0}) {
        return complete();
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
    const auto joined = fill_join ? fill_join() : JoinSelectInput{};
    assert(!joined.rows || (!materialization_workers && !scan_workers));
    const bool ranked = !ranking.slots.empty() && (!existence || (statement.distinct && offset != 0));
    const bool ungrouped = !group_query && group_indices.empty();
    const bool ordinary_rows = ungrouped && !ranked;
    if (ordinary_rows && !statement.distinct && !existence && !sort_keys.empty() && statement.where &&
        !table.base && !fill_join && !bindings->correlation_rows) {
        if (auto window = select_ordered_text_interval(table, *statement.where, parameters, projections,
                                                       sort_keys, offset, remaining, work_budget)) {
            result.rows = std::move(*window);
            return complete();
        }
    }
    const bool direct_result =
        !statement.distinct && !existence && streaming && offset == 0 && projections.size() == 1;
    const auto* count_operand =
        statement.where && !statement.having && group_indices.empty() && projections.size() == 1
            ? direct_count_operand(statement.projections.front())
            : nullptr;
    const bool filtered_star = count_operand && count_operand->kind == Kind::star;
    const auto count_ordinal = count_operand && !filtered_star
                                   ? std::optional{find_column(table, count_operand->name)}
                                   : std::nullopt;
    const bool filtered_count = filtered_star || (count_ordinal && !table.columns[*count_ordinal].nullable);
    const bool filtered_nullable_count =
        direct_result && count_ordinal && !filtered_count && !bindings->correlation_rows;
    const bool direct_counts = scan_workers && group_query && !statement.where && !statement.having &&
                               group_indices.empty() &&
                               std::ranges::all_of(statement.projections, direct_count_operand);
    const bool local_filtered_group =
        group_query && statement.where && group_indices.empty() && !bindings->correlation_rows;
    const bool packed_group = local_filtered_group && !table.base && table.delta.stores_bigints();
    const bool materialize = materialization_workers && !direct_counts;
    const bool has_bounds = table.base && !table.base->bigint_bounds.empty();
    const auto* sum_operand = [&]() -> const sql::Expression* {
        if (!local_filtered_group || statement.having || !direct_result || !projections.front().expression) {
            return nullptr;
        }
        const auto& aggregate = **projections.front().expression;
        if (aggregate.kind != Kind::call || aggregate.name != "sum") {
            return nullptr;
        }
        const auto* operand = aggregate.children.front().get();
        return operand->kind == Kind::column ? operand : nullptr;
    }();
    const bool dense_sum = sum_operand && table.base && table.delta.empty() && !materialize;
    const auto bigint_where = (ordinary_rows && statement.where) || filtered_count ||
                                      filtered_nullable_count || packed_group || dense_sum ||
                                      (!materialize && has_bounds)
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
        return with_select_residual(residual,
                                    executable_scalar_predicate(prepared, statement.where, residual), scan);
    };
    const bool nullable_bound_count = filtered_nullable_count && bigint_where;
    const bool materialize_input =
        materialize && !nullable_bound_count && !(scan_workers && filtered_star && bigint_where);
    std::vector<Row> materialized;
    InputRows input = joined.rows ? InputRows{*joined.rows} : InputRows{table.base.get(), table.delta};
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
    auto row_count = joined.cardinality ? Result<std::size_t>{*joined.cardinality}
                                        : core::checked_add(input.base_size(), input.delta_size());
    if (!row_count) {
        throw ExecutionFailure{std::move(row_count.error())};
    }
    if (nullable_bound_count) {
        consume_bigint_predicate_work(work_budget, *row_count, *bigint_where);
        consume_work(work_budget, 1);
        const auto totals = count_filtered_nullable_column(input, table.columns.size(), *row_count,
                                                           *bigint_where, *count_ordinal, scan_workers);
        consume_work(work_budget, totals.matches * kCountWorkPerRow);
        result.rows.emplace_back().values.emplace_back(static_cast<std::int64_t>(totals.present));
        return complete();
    }
    if (sum_operand && (packed_group || dense_sum) && bigint_where &&
        *row_count <= work_budget / bigint_where->work()) {
        const auto column = find_column(table, sum_operand->name);
        if (packed_group || (!input.base->bigint_cells(bigint_where->column).empty() &&
                             !input.base->bigint_cells(column).empty())) {
            // This bound shape emits exactly one fixed-width cell, including NULL on an empty selection.
            result.rows.emplace_back().values.push_back(sum_filtered_native_bigints(
                input, table.columns.size(), *row_count, *bigint_where, column, work_budget, scan_workers));
            return complete();
        }
    }
    if (ordinary_rows && !statement.distinct && !statement.where && !streaming && remaining) {
        if (auto window = compact_bigint_order_window(table, input, *row_count, projections, sort_keys,
                                                      offset, *remaining, work_budget, destination)) {
            result.rows = std::move(*window);
            return complete();
        }
    }
    if (!statement.distinct && scan_workers && scan_workers->max_workers > 1 && !materialization_workers &&
        ordinary_rows && streaming && !statement.where && offset < *row_count) {
        const auto slice = slice_window({0, *row_count}, offset, remaining);
        auto projected = project_fixed_width(table, input, projections, slice, work_budget, *scan_workers);
        if (!projected.empty()) {
            result.rows = std::move(projected);
            return complete();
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
    auto key_point_work = kComparisonPredicateWork;
    if (statement.where &&
        ((ordinary_rows && streaming && (!statement.distinct || offset == 0)) || filtered_count)) {
        if (table.memory_primary_key) {
            Value scratch;
            if (const auto* key = memory_point_key(table, statement.where, parameters, bindings, &scratch)) {
                key_point = probe_nullable_memory_primary_key(table, *key);
            }
        } else if (const auto column = input.paged_join ? input.paged_join->point_column() : std::nullopt) {
            Value scratch;
            if (const auto* key =
                    primary_point_argument(table, *column, statement.where, parameters, bindings, &scratch)) {
                key_point = input.paged_join->probe_primary(*column, *key);
            }
        } else if (const auto key = bind_composite_point_key(table, statement.where, parameters)) {
            key_point = key->probe(table);
            key_point_work = key->work();
        } else if (bigint_where && bigint_where->match == BigintMatch::equal) {
            const auto ordered = input.paged_join ? input.paged_join->ordered_primary()
                                 : ((published_file && !table.base) || read_ordered_base)
                                     ? ordered_bigint_primary_column(table)
                                     : std::nullopt;
            if (ordered == bigint_where->column) {
                const auto ordinal =
                    input.paged_join
                        ? ordered_paged_bigint_bound(*input.paged_join, *ordered, bigint_where->key)
                        : ordered_bigint_bound(table, *ordered, bigint_where->key);
                key_point.admitted = true;
                if (ordinal < *row_count) {
                    Value scratch;
                    if (std::get<std::int64_t>(input.value(ordinal, *ordered, scratch)) ==
                        bigint_where->key) {
                        key_point.row = ordinal;
                    }
                }
            }
        }
    }
    std::size_t result_bytes = 0;
    std::optional<DistinctIndex> distinct_rows;
    const bool direct = destination && streaming && !statement.distinct && !existence;
    const bool blocking = statement.distinct || !streaming;
    const bool page_rows = joined.rows || published_file || destination;
    SelectRows staged_rows{result.rows, blocking && page_rows, sort_keys, destination, direct};
    if (joined.rows && ordinary_rows && !streaming && !sort_keys.empty() && !statement.distinct &&
        !statement.where && !existence && *row_count > PagedSqlCells::kResidentEntries &&
        std::ranges::all_of(projections, [&](const SelectProjection& projection) {
            return !projection.expression &&
                   ColumnSegment::stores_dense_bigints(table.columns[projection.column]);
        })) {
        staged_rows.prepare_compact_payload(*row_count, projections.size());
    }
    if (statement.distinct && (!existence || offset != 0)) {
        staged_rows.retain_full_keys();
        const auto capacity = std::min(kMaxQueryRows, kMaxQueryCells / projections.size());
        distinct_rows.emplace(DistinctRowOrder{staged_rows, work_budget}, capacity, page_rows);
    }
    constexpr std::size_t kMaxBorrowedDistinctColumns = 16;
    std::optional<std::array<Value, kMaxBorrowedDistinctColumns>> distinct_scratch;
    if (distinct_rows && projections.size() <= kMaxBorrowedDistinctColumns &&
        (!input.delta || !input.delta->stores_bigints()) &&
        std::ranges::none_of(projections, &SelectProjection::expression)) {
        distinct_scratch.emplace();
    }
    const auto probe_distinct = [&](const auto& candidate,
                                    std::size_t bytes) -> std::optional<DistinctIndex::Hint> {
        const auto hint = distinct_rows->probe(candidate);
        if (!hint) {
            return std::nullopt;
        }
        admit_select_row(staged_rows.size(), projections.size());
        if (bytes > kMaxQueryBytes - result_bytes) {
            fail("query result exceeds 64 MiB limit", ErrorCode::limit);
        }
        return hint;
    };
    const auto record_row = [&](Row&& row, std::size_t bytes, DistinctIndex::Hint hint) {
        result_bytes += bytes;
        staged_rows.append(std::move(row), result_bytes);
        if (distinct_rows) {
            distinct_rows->insert(hint, staged_rows.size() - 1);
        }
        if (streaming && remaining && (!distinct_rows || staged_rows.size() > offset)) {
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
            admit_select_row(staged_rows.size(), projections.size());
        }
        const auto candidate_budget = distinct_rows ? kMaxQueryBytes : kMaxQueryBytes - result_bytes;
        std::size_t row_bytes = 0;
        if (distinct_scratch) {
            std::array<const Value*, kMaxBorrowedDistinctColumns> cells;
            const auto key = std::span(cells).first(projections.size());
            for (std::size_t index = 0; index < projections.size(); ++index) {
                consume_work(evaluation);
                // Dense cells need separate scratch slots until the entire key has been compared.
                const auto& value = evaluation.rows->value(evaluation.row, projections[index].column,
                                                           (*distinct_scratch)[index]);
                account_select_cell(value, candidate_budget, row_bytes);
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
        auto row = project_select_row(projections, evaluation, prepared.bound_projections, candidate_budget,
                                      row_bytes);
        DistinctIndex::Hint hint;
        if (distinct_rows) {
            const auto candidate = probe_distinct(row, row_bytes);
            if (!candidate) {
                return;
            }
            hint = *candidate;
        }
        record_row(std::move(row), row_bytes, hint);
    };
    std::optional<PagedGroupOrdinals> paged_filtered_members;
    std::optional<PagedGroupIndex> paged_groups;
    std::optional<PagedSqlCells> window_group_nodes;
    WindowInputRows window_rows{ranked && input.paged_join ? std::optional{*row_count} : std::nullopt,
                                ungrouped};
    std::vector<GroupRows> window_groups;
    std::vector<std::vector<std::size_t>> owned_members;
    const auto retain_window_row = [&](std::size_t row) {
        if (window_rows.size() >= kMaxQueryRows ||
            window_rows.size() >= kMaxQueryCells / ranking.values.size()) {
            fail("window result exceeds row or cell limit", ErrorCode::limit);
        }
        window_rows.append(row);
    };
    const auto append_group = [&](const GroupRows& group, std::size_t row,
                                  std::vector<std::size_t>* members = nullptr,
                                  std::optional<std::size_t> paged_node = std::nullopt) {
        const Evaluation evaluation{&table, &input, parameters, &group, &work_budget, row, bindings};
        if (selected(statement.having, evaluation)) {
            if (ranked) {
                retain_window_row(row);
                if (paged_node) {
                    assert(window_group_nodes);
                    auto stored = window_group_nodes->write(window_rows.size() - 1,
                                                            static_cast<std::int64_t>(*paged_node + 1));
                    if (!stored) {
                        throw ExecutionFailure{std::move(stored.error())};
                    }
                    return;
                }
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
        const auto* range = std::get_if<BoundSelectRange>(&residual);
        if ((range || (bigint_where && !streaming && remaining)) && !existence && !statement.distinct &&
            (!table.base || read_ordered_base)) {
            if (const auto window =
                    primary_select_window(table, bigint_where, range, projections, sort_keys, offset,
                                          remaining, work_budget, ordered_join_input, input.paged_join)) {
                consume_work(work_budget, window->predicate_work());
                consume_work(work_budget, window->discarded_cells());
                const auto output = window->output();
                offset = 0;
                if (!destination) {
                    result.rows.reserve(output.end - output.begin);
                }
                for (auto row = output.begin; row < output.end; ++row) {
                    append(Evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings});
                }
                consume_work(work_budget, window->sort_work());
                staged_rows.finish();
                return complete();
            }
        }
        if (!statement.distinct && !streaming && remaining && statement.where &&
            (bigint_where || statement.where->kind == Kind::literal)) {
            if (auto window = compact_filtered_bigint_order_window(
                    table, input, {first_row, *row_count}, projections, sort_keys, statement.where,
                    bigint_where, offset, *remaining, work_budget, destination)) {
                result.rows = std::move(*window);
                return complete();
            }
        }
        if (!statement.distinct && offset != 0 && streaming && !statement.where) {
            // These rows would be discarded before any cell access or logical work.
            first_row = slice_window({0, *row_count}, offset, remaining).begin;
            offset = 0;
        }
        if (key_point.admitted) {
            const auto prefix = key_point.row ? *key_point.row + 1 : *row_count;
            consume_work(work_budget, prefix * key_point_work);
            if (key_point.row) {
                const auto row = *key_point.row;
                if (read_ordered_base && table.delta.empty() && table.delta.stores_bigints() &&
                    !distinct_rows && !existence && offset == 0 && projections.size() <= work_budget &&
                    std::ranges::none_of(projections, &SelectProjection::expression)) {
                    // This one projected row fits both result limits and every original debit.
                    static_assert(kMaxColumns <= kMaxQueryCells);
                    static_assert(kMaxColumns <= kMaxQueryBytes / kCatalogBigintCellBytes);
                    consume_work(work_budget, projections.size());
                    Row projected;
                    projected.values.reserve(projections.size());
                    for (const auto& projection : projections) {
                        projected.values.emplace_back(table.base->bigint_cell_at(row, projection.column));
                    }
                    result.rows.push_back(std::move(projected));
                    if (remaining) {
                        --*remaining;
                    }
                } else {
                    append(Evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings});
                }
                if (remaining != std::uint64_t{0}) {
                    consume_work(work_budget, (*row_count - prefix) * key_point_work);
                }
            }
            staged_rows.finish();
            return complete();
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
                consume_work(work_budget, *row_count * key_point_work);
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
        const PagedGroupOrdinals* ordinals = nullptr;
        auto count = *row_count;
        if (packed_group && bigint_where && *row_count <= work_budget / bigint_where->work()) {
            // Admitted signed predicates cannot reject a row. Settle WHERE before subsequent aggregates.
            consume_bigint_predicate_work(work_budget, *row_count, *bigint_where);
            const auto select = []<typename Compare>(Compare) {
                return collect_native_bigint_group<Compare>;
            };
            const auto collect = select_native_bigint_comparison(bigint_where->match, select);
            if (collect) {
                auto* recorded = input.paged_join ? &paged_filtered_members.emplace(*row_count) : nullptr;
                count = collect(input, table.columns.size(), *bigint_where, members, recorded);
                if (recorded && !recorded->identity_prefix()) {
                    ordinals = recorded;
                }
            } else {
                count = bigint_where->match == BigintMatch::present ? *row_count : 0;
            }
        } else if (statement.where) {
            const auto collect_members = [&](const auto& accept) {
                with_residual([&](const auto& matches) {
                    for (std::size_t row = first_row; row < *row_count; ++row) {
                        if (matches(Evaluation{&table, &input, parameters, nullptr, &work_budget, row,
                                               bindings})) {
                            accept(row);
                        }
                    }
                });
            };
            if (input.paged_join) {
                assert(!scan_workers);
                auto& recorded = paged_filtered_members.emplace(*row_count);
                collect_members([&](std::size_t row) { recorded.append(row); });
                count = recorded.size();
                ordinals = &recorded;
            } else {
                collect_members([&](std::size_t row) { members.push_back(row); });
                count = members.size();
            }
        }
        const GroupRows group{members, count, scan_workers, nullptr, ordinals};
        const auto representative = count == 0 ? kNoRow : group.row(0);
        append_group(group, representative, statement.where && !ordinals ? &members : nullptr);
    } else if (const auto order =
                   input.paged_join && !ranked && group_indices.size() == 1 && !statement.where &&
                           !statement.having
                       ? input.paged_join->terminal_group_order(group_indices.front(), work_budget)
                       : std::nullopt;
               order) {
        consume_work(work_budget, order->work);
        for (const auto* proof : std::span{order->groups}.first(order->size)) {
            GroupRows group{{}, proof->count};
            group.proven_sum = proof;
            append_group(group, proof->representative);
            if (remaining == std::uint64_t{0}) {
                break;
            }
        }
    } else {
        struct GroupCardinality {
            std::size_t representative = kNoRow;
            std::size_t count = 0;
        };

        const bool qualified_comparisons = platform::has_qualified_comparison_work();
        const bool fold_groups = qualified_comparisons && input.paged_join && group_indices.size() == 1 &&
                                 input.paged_join->has_terminal_fold(group_indices.front());
        const bool summarize_groups =
            qualified_comparisons && !ranked && !statement.having &&
            (fold_groups || std::ranges::all_of(projections, [](const SelectProjection& projection) {
                 if (!projection.expression) {
                     return true;
                 }
                 const auto* operand = direct_count_operand(*projection.expression);
                 return operand && operand->kind == Kind::star;
             }));
        // The synchronous statement owns the staged input and private groups. Finish the visit
        // only after residual borrows, membership updates and lookup witnesses have settled.
        const auto* group_sources =
            input.paged_join && bindings->subqueries ? bindings->subqueries->paged_join : nullptr;
        const auto settle_visit = [&] {
            if (group_sources) {
                group_sources->finish_step();
            }
        };
        const auto scan_selected = [&](const auto& accept) {
            if (!statement.where) {
                for (std::size_t row = first_row; row < *row_count; ++row) {
                    accept(row);
                    settle_visit();
                }
                return;
            }
            with_residual([&](const auto& matches) {
                for (std::size_t row = first_row; row < *row_count; ++row) {
                    if (matches(
                            Evaluation{&table, &input, parameters, nullptr, &work_budget, row, bindings})) {
                        accept(row);
                    }
                    settle_visit();
                }
            });
        };
        // Share membership updates and sorted emission between key scans.
        const auto collect = [&]<class Key, class Membership>(std::type_identity<Key>,
                                                              std::type_identity<Membership>,
                                                              const auto& key_less, const auto& scan) {
            using Less = std::remove_cvref_t<decltype(key_less)>;
            std::map<Key, Membership, Less> groups(key_less);
            scan(groups, [](std::size_t row, Membership& members) {
                if constexpr (std::same_as<Membership, GroupCardinality>) {
                    if (members.count++ == 0) {
                        members.representative = row;
                    }
                } else {
                    members.push_back(row);
                }
            });
            for (auto& [key, members] : groups) {
                if constexpr (std::same_as<Membership, GroupCardinality>) {
                    // Bound projections read the first row or the count, so no member span is needed.
                    GroupRows group{{}, members.count};
                    if (fold_groups) {
                        group.proven_sum =
                            &input.paged_join->proven_group_sum(members.representative, members.count);
                    }
                    append_group(group, members.representative);
                } else {
                    const GroupRows group{members, members.size(), scan_workers};
                    append_group(group, members.front(), &members);
                }
                if (remaining == std::uint64_t{0}) {
                    break;
                }
            }
        };
        const auto collect_groups = [&](auto key_type, const auto& key_less, const auto& scan) {
            if (summarize_groups) {
                collect(key_type, std::type_identity<GroupCardinality>{}, key_less, scan);
            } else {
                collect(key_type, std::type_identity<std::vector<std::size_t>>{}, key_less, scan);
            }
        };
        const bool single_group_key = group_indices.size() == 1;
        const auto dense_group_key = single_group_key && input.base && input.delta_size() == 0
                                         ? input.base->bigint_cells(group_indices.front())
                                         : std::span<const std::int64_t>{};
        const auto* packed_groups =
            single_group_key && !input.base && input.delta && input.delta->stores_bigints() ? input.delta
                                                                                            : nullptr;
        const bool paged_signed_groups =
            single_group_key && input.paged_join && input.paged_join->spools_rows() && !ranked &&
            *row_count <= PagedSqlCells::kResidentEntries &&
            ColumnSegment::stores_dense_bigints(table.columns[group_indices.front()]);
        if ((packed_groups || !dense_group_key.empty() || paged_signed_groups) && qualified_comparisons) {
            const auto group_column = group_indices.front();
            // Read signed keys once, borrowing complete live block runs for unfiltered input.
            const auto scan_keys = [&](const auto& accept) {
                if (paged_signed_groups) {
                    Value scratch;
                    scan_selected([&](std::size_t row) {
                        const auto* key = std::get_if<std::int64_t>(&input.value(row, group_column, scratch));
                        if (!key) {
                            fail("private GROUP BY source has invalid BIGINT cell", ErrorCode::corruption);
                        }
                        accept(row, *key);
                    });
                } else if (statement.where) {
                    scan_selected([&](std::size_t row) {
                        accept(row, packed_groups ? packed_groups->bigints_at(row)[group_column]
                                                  : dense_group_key[row]);
                    });
                } else if (packed_groups) {
                    const auto width = table.columns.size();
                    for (std::size_t row = 0; row < *row_count;) {
                        const auto cells = packed_groups->bigint_block_at(row);
                        for (auto cell = group_column; cell < cells.size(); cell += width) {
                            accept(row++, cells[cell]);
                        }
                    }
                } else {
                    for (std::size_t row = 0; row < dense_group_key.size(); ++row) {
                        accept(row, dense_group_key[row]);
                    }
                }
            };
            const auto key_less = [&](std::int64_t left, std::int64_t right) {
                charge_key_comparison(work_budget, nullptr, nullptr);
                return left < right;
            };
            collect_groups(std::type_identity<std::int64_t>{}, key_less, [&](auto& groups, const auto& add) {
                using Map = std::remove_reference_t<decltype(groups)>;
                if constexpr (std::same_as<typename Map::mapped_type, GroupCardinality>) {
                    if (!statement.where && *row_count >= DeltaRows::kRowsPerBlock) {
                        if (!dense_group_key.empty() && !input.base->bigint_bounds.empty() &&
                            collect_dense_group_counts(groups, add, dense_group_key,
                                                       input.base->bigint_bounds[group_column],
                                                       work_budget)) {
                            return;
                        }
                        struct Lookup {
                            GroupCardinality* group = nullptr;
                            std::int64_t key = 0;
                            std::size_t work = 0;
                            std::size_t generation = 0;
                        };
                        std::array<Lookup, 16> recent{};
                        std::size_t generation = 1;
                        scan_keys([&](std::size_t row, const std::int64_t& key) {
                            if (generation > recent.size() + 1) {
                                add(row, groups[key]);
                                return;
                            }
                            auto& slot = recent[static_cast<std::uint64_t>(key) % recent.size()];
                            if (slot.generation == generation && slot.key == key) {
                                consume_work(work_budget, slot.work);
                                add(row, *slot.group);
                                return;
                            }
                            const auto before = work_budget;
                            auto& group = groups[key];
                            // Insertion can rebalance the tree. Only existing lookups certify a reusable charge.
                            if (group.count == 0) {
                                ++generation;
                            } else if (slot.generation != generation) {
                                slot = {&group, key, before - work_budget, generation};
                            }
                            add(row, group);
                        });
                        return;
                    }
                }
                scan_keys([&](std::size_t row, const std::int64_t& key) { add(row, groups[key]); });
            });
        } else {
            const auto key_less = [&](std::size_t left, std::size_t right) {
                if (!dense_group_key.empty()) {
                    charge_key_comparison(work_budget, nullptr, nullptr);
                    return dense_group_key[left] < dense_group_key[right];
                }
                Value first_scratch;
                Value second_scratch;
                return lexicographic_order(group_indices, [&](std::size_t column) {
                           const auto& first = input.value(left, column, first_scratch);
                           const auto& second = input.value(right, column, second_scratch);
                           return compare_group_cells(first, second, work_budget);
                       }) < 0;
            };
            if (input.paged_join && qualified_comparisons &&
                (ranked || *row_count > PagedSqlCells::kResidentEntries)) {
                paged_groups.emplace(checked_result(PagedGroupIndex::open(*row_count, !summarize_groups)));
                if (ranked) {
                    window_group_nodes.emplace(
                        checked_result(PagedSqlCells::open(std::min(*row_count, kMaxQueryRows))));
                }
            }
            if (paged_groups) {
                if (single_group_key && table.columns[group_indices.front()].type == SqlType::bigint) {
                    constexpr std::size_t kSlots = 16;

                    struct Lookup {
                        std::int64_t key = 0;
                        std::size_t node = 0;
                        std::size_t work = 0;
                        std::size_t representatives = 0;
                    };

                    std::array<Lookup, kSlots> recent{};
                    std::size_t representatives = 0;
                    scan_selected([&](std::size_t row) {
                        const bool cacheable = representatives != 0 && representatives <= kSlots;
                        Value scratch;
                        const auto* key =
                            cacheable
                                ? std::get_if<std::int64_t>(&input.value(row, group_indices.front(), scratch))
                                : nullptr;
                        auto* slot = key ? &recent[static_cast<std::uint64_t>(*key) % kSlots] : nullptr;
                        if (slot && slot->representatives == representatives && slot->key == *key) {
                            consume_work(work_budget, slot->work);
                            paged_groups->add_member(slot->node, row);
                            return;
                        }
                        const auto before = work_budget;
                        const auto [node, inserted] = paged_groups->add(row, key_less);
                        if (inserted) {
                            // Insertion changes the comparison topology and invalidates earlier witnesses.
                            ++representatives;
                        } else if (slot) {
                            *slot = {*key, node, before - work_budget, representatives};
                        }
                    });
                } else {
                    scan_selected(
                        [&](std::size_t row) { static_cast<void>(paged_groups->add(row, key_less)); });
                }
                paged_groups->for_each([&](std::size_t node, const PagedGroupBucket& bucket) {
                    GroupRows group{{}, bucket.count};
                    if (!summarize_groups) {
                        group.chain.emplace(paged_groups->chain(bucket.first, bucket.last, bucket.count));
                    }
                    if (fold_groups) {
                        group.proven_sum = &input.paged_join->proven_group_sum(bucket.first, bucket.count);
                    }
                    append_group(group, bucket.first, nullptr, node);
                    return remaining != std::uint64_t{0};
                });
            } else {
                collect_groups(std::type_identity<std::size_t>{}, key_less,
                               [&](auto& groups, const auto& add) {
                                   scan_selected([&](const std::size_t row) { add(row, groups[row]); });
                               });
            }
        }
    }
    if (ranked) {
        const auto* sources = bindings->subqueries ? bindings->subqueries->paged_join : nullptr;
        compute_ranking(ranking, input, window_rows, work_budget, sources);
        for (std::size_t ordinal = 0; ordinal < window_rows.size(); ++ordinal) {
            if (window_group_nodes && !distinct_rows && streaming && offset != 0) {
                --offset;
                continue;
            }
            const auto row = window_rows[ordinal];
            std::optional<GroupRows> paged_group;
            const GroupRows* group = nullptr;
            if (window_group_nodes) {
                assert(paged_groups);
                const auto encoded = checked_result(window_group_nodes->read(ordinal));
                if (encoded <= 0 || static_cast<std::uint64_t>(encoded) > *row_count) {
                    fail("invalid private window group coordinate", ErrorCode::corruption);
                }
                const auto bucket = paged_groups->group(static_cast<std::size_t>(encoded - 1));
                if (bucket.first != row) {
                    fail("private window group representative differs", ErrorCode::corruption);
                }
                paged_group.emplace(GroupRows{{}, bucket.count});
                paged_group->chain.emplace(paged_groups->chain(bucket.first, bucket.last, bucket.count));
                group = &*paged_group;
            } else if (!ungrouped) {
                group = &window_groups[ordinal];
            }
            append(
                Evaluation{&table, &input, parameters, group, &work_budget, row, bindings, nullptr, ordinal});
            if (remaining == std::uint64_t{0}) {
                break;
            }
        }
        for (auto& values : ranking.values) {
            values.clear();
        }
        ranking.paged_values.reset();
        ranking.paged_rows = 0;
    }
    distinct_rows.reset();
    if (!streaming) {
        staged_rows.order_and_slice(offset, remaining, work_budget);
    } else if (statement.distinct && offset != 0) {
        const auto slice = slice_window({0, staged_rows.size()}, offset, std::nullopt);
        staged_rows.skip(slice.begin);
    }
    staged_rows.finish();
    return complete();
}

/// Prepare and execute the ordinary one-shot SELECT route.
QueryResult select(const sql::Select& statement, const Table& table, std::span<const Value> parameters,
                   std::size_t& parameter_count, DatabaseState* materialization_workers = nullptr,
                   DatabaseState* scan_workers = nullptr, bool published_file = false,
                   SubqueryScope* subqueries = nullptr, SubqueryDescription* description = nullptr,
                   std::size_t* shared_work = nullptr, std::span<const Type> source_types = {}) {
    auto prepared =
        prepare_select(statement, table, parameters, parameter_count, subqueries, description, source_types);
    auto result = description && description->describe
                      ? QueryResult{}
                      : execute_select(statement, table, parameters, prepared, materialization_workers,
                                       scan_workers, published_file, shared_work);
    result.columns = std::move(prepared.columns);
    return result;
}

QueryResult select_from_catalog(const sql::Select& statement, const CatalogState& state,
                                std::span<const Value> parameters, std::size_t& parameter_count,
                                DatabaseState* materialization_workers, DatabaseState* scan_workers,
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
        if (scope.paged_join) {
            describe_paged_subquery(*node.subquery, entry, scope);
            return description;
        }
        const auto* table = node.subquery->from ? nullptr : &find_table(scope.catalog, node.subquery->table);
        std::optional<PreparedSelect> prepared;
        if (table) {
            prepared.emplace(prepare_select(*node.subquery, *table, scope.parameters, scope.parameter_count,
                                            &scope, &description, {}));
        } else {
            description.describe = true;
            static_cast<void>(select_from_catalog(*node.subquery, scope.catalog, scope.parameters,
                                                  scope.parameter_count, nullptr, nullptr, false, &scope,
                                                  &description, &scope.work));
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

/// Check retained row count before inspecting payloads, in the ordinary result order.
template <typename Read>
    requires std::invocable<Read&, std::size_t>
void admit_retained_subquery(std::size_t count, SubqueryScope& scope, const Read& read) {
    if (count > kMaxQueryRows - scope.retained_rows) {
        fail("retained subquery rows exceed statement limit", ErrorCode::limit);
    }
    scope.retained_rows += count;
    for (std::size_t row = 0; row < count; ++row) {
        const auto bytes = result_cell_bytes(read(row));
        if (bytes > kMaxQueryBytes - scope.retained_bytes) {
            fail("retained subquery values exceed statement byte limit", ErrorCode::limit);
        }
        scope.retained_bytes += bytes;
    }
}

/// Execute once per occurrence and index private membership results using the ordinary comparator.
const SubqueryEntry& demand_subquery(const sql::Expression& node, SubqueryScope& scope) {
    auto& entry = scope.entries.at(node.subquery.get());
    if (entry.rows || entry.paged_rows) {
        return entry;
    }
    if (scope.paged_join) {
        demand_paged_subquery(entry, scope);
        return entry;
    }
    auto rows = [&] {
        if (auto named = std::move(entry.named)) {
            return execute_select(*node.subquery, named->table, scope.parameters, named->select, nullptr,
                                  nullptr, scope.published_file, &scope.work)
                .rows;
        }
        return select_from_catalog(*node.subquery, scope.catalog, scope.parameters, scope.parameter_count,
                                   nullptr, nullptr, false, &scope, &entry.description, &scope.work)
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
    admit_retained_subquery(rows.size(), scope,
                            [&](std::size_t row) -> const Value& { return rows[row].values.front(); });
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
                              DatabaseState* scan_workers = nullptr, bool published_file = false,
                              bool prune_windows = false) {
    std::size_t work = kStatementWorkBudget;
    std::optional<SubqueryScope> scope;
    if (statement.from || !statement.subqueries.empty()) {
        scope.emplace(SubqueryScope{state, parameters, parameter_count, work, published_file, scan_workers});
        scope->prune_windows = prune_windows;
    }
    return select_from_catalog(statement, state, parameters, parameter_count, materialization_workers,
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

struct ResolvedJoinSelect {
    sql::Select statement;
    std::vector<std::string> labels;
};

/// Map projections to private source ordinals and return them with their visible labels.
[[nodiscard]] ResolvedJoinSelect resolve_join_select(const sql::Select& statement, const JoinScope& scope,
                                                     const Table& schema,
                                                     const ResolveCorrelations& correlations,
                                                     ProjectionLabelLease& label_lease) {
    // Keep the parsed owner immutable and construct the rewritten fields only once.
    ResolvedJoinSelect resolved{.statement = {.table = statement.table,
                                              .projections = {},
                                              .aliases = {},
                                              .where = {},
                                              .group_by = {},
                                              .offset = statement.offset,
                                              .fetch = statement.fetch,
                                              .distinct = statement.distinct,
                                              .table_alias = "join",
                                              .subqueries = statement.subqueries},
                                .labels = {}};
    auto& result = resolved.statement;
    const auto written = statement.projections.size();
    result.projections.reserve(written);
    result.aliases.reserve(written);
    resolved.labels.reserve(written);
    const auto admit_width = [&](std::size_t width) {
        if (width > kMaxColumns - result.projections.size()) {
            fail("projection count exceeds limit", ErrorCode::limit);
        }
    };
    const auto append = [&](sql::Expr expression, std::string_view alias,
                            std::convertible_to<std::string_view> auto&& label) {
        admit_width(1);
        label_lease.admit(alias.size());
        label_lease.admit(label.size());
        result.projections.push_back(std::move(expression));
        result.aliases.emplace_back(alias);
        resolved.labels.emplace_back(std::forward<decltype(label)>(label));
    };
    for (std::size_t index = 0; index < written; ++index) {
        const auto& expression = statement.projections[index];
        const auto& alias = statement.aliases[index];
        if (expression->kind != sql::Expression::Kind::star) {
            auto projected = resolve_join_expression(expression, scope, schema, correlations);
            if (!alias.empty() || expression->kind == sql::Expression::Kind::column) {
                const auto& name = alias.empty() ? expression->name : alias;
                append(std::move(projected), name, name);
            } else {
                append(std::move(projected), {}, projection_name(expression));
            }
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
    result.group_by.reserve(statement.group_by.size());
    for (std::size_t index = 0; index < statement.group_by.size(); ++index) {
        const auto qualifier = statement.group_by_qualifiers.empty()
                                   ? std::string_view{}
                                   : std::string_view{statement.group_by_qualifiers[index]};
        result.group_by.push_back(schema.columns[scope.column(qualifier, statement.group_by[index])].name);
    }
    result.order_by.reserve(statement.order_by.size());
    for (const auto& key : statement.order_by) {
        if (key.qualifier.empty()) {
            result.order_by.push_back(key);
        } else {
            result.order_by.push_back({.name = schema.columns[scope.column(key.qualifier, key.name)].name,
                                       .descending = key.descending,
                                       .nulls_first = key.nulls_first,
                                       .qualifier = result.table_alias});
        }
    }
    return resolved;
}

struct JoinKey {
    std::size_t left;
    std::size_t right;

    [[nodiscard]] std::size_t column(bool right_side) const noexcept {
        return right_side ? right : left;
    }
};

constexpr std::size_t kMaxSignedJoinKeys = 8;
using SignedJoinTuple = std::array<std::int64_t, kMaxSignedJoinKeys>;

/// A separate ON descriptor retains its original eager predicate work contract.
struct BoundJoinConjunction {
    std::array<JoinKey, kMaxSignedJoinKeys> keys{};
    std::size_t size = 0;
    std::optional<OrderRelation> range_residual;

    [[nodiscard]] std::span<const JoinKey> components() const noexcept {
        return std::span{keys}.first(size);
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
    std::optional<BoundJoinConjunction> conjunction;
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

struct JoinComparison {
    JoinKey key;
    OrderRelation relation;
};

/// Keep local coordinates and the determined relation in physical left-to-right order.
std::optional<JoinComparison> join_comparison(const RelationPlan& stage, const sql::Expr& node,
                                              std::size_t split) {
    using Kind = sql::Expression::Kind;
    if (!node || node->kind != Kind::binary || node->children.size() != 2 ||
        node->children[0]->kind != Kind::column || node->children[1]->kind != Kind::column) {
        return std::nullopt;
    }
    auto relation = read_order_relation(node->name);
    if (!relation) {
        return std::nullopt;
    }
    auto left = find_column(stage.local, node->children[0]->name);
    auto right = find_column(stage.local, node->children[1]->name);
    if (right < split) {
        std::swap(left, right);
        *relation = reflect_order_relation(*relation);
    }
    if (left >= split || right < split) {
        return std::nullopt;
    }
    return JoinComparison{{left, right - split}, *relation};
}

std::optional<JoinKey> join_equality(const RelationPlan& stage, const sql::Expr& node, std::size_t split) {
    if (node && node->name == "=") {
        if (const auto bound = join_comparison(stage, node, split)) {
            return bound->key;
        }
    }
    return std::nullopt;
}

/// Preserve equality order and keep the optional range comparison in the final lane.
[[nodiscard]] bool collect_join_conjunction(const RelationPlan& stage, const sql::Expr& expression,
                                            std::size_t split, BoundJoinConjunction& result,
                                            std::size_t depth = 0) {
    if (!expression || depth >= kMaxExpressionDepth || result.size == result.keys.size()) {
        return false;
    }
    if (expression->kind == sql::Expression::Kind::binary && expression->name == "and" &&
        expression->children.size() == 2) {
        return collect_join_conjunction(stage, expression->children[0], split, result, depth + 1) &&
               collect_join_conjunction(stage, expression->children[1], split, result, depth + 1);
    }
    const auto bound = join_comparison(stage, expression, split);
    if (!bound) {
        return false;
    }
    auto next = bound->key;
    if (bound->relation != OrderRelation::equal) {
        if (result.range_residual || !interval_endpoint(bound->relation)) {
            return false;
        }
        result.range_residual = bound->relation;
    } else if (result.range_residual) {
        // Move only the trailing range lane. Binding and ordinary fallback retain SQL order.
        assert(result.size != 0);
        std::swap(next, result.keys[result.size - 1]);
    }
    result.keys[result.size++] = next;
    return true;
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
    plan.local.delta = DeltaRows(DeltaRows::format_for_schema(columns));
    plan.local.columns = std::move(columns);
}

/// Bind every operand before evaluating rows, keeping aliases and catalog names in separate scopes.
std::unique_ptr<RelationPlan> prepare_relation(const sql::TableReference& source, const sql::Select& block,
                                               SubqueryScope& query, const CorrelationScope* outer,
                                               const CorrelationScope* prefix) {
    using Kind = sql::TableReference::Kind;
    auto plan = std::make_unique<RelationPlan>(source);
    if (source.kind == Kind::named) {
        plan->base = query.paged_join ? &query.paged_join->table(source.table)
                                      : &find_table(query.catalog, source.table);
        expose_relation(*plan);
    } else if (source.kind == Kind::derived) {
        SubqueryDescription description{.describe = true, .column_types = &plan->types};
        plan->derived = prepare_query(*source.query, query, source.lateral ? prefix : nullptr, &description);
        plan->labels = std::move(plan->derived->prepared.columns);
        plan->dependencies = plan->derived->dependencies;
        const auto& prepared = plan->derived->prepared;
        const auto& input = plan->derived->table->columns;
        const bool direct_rows = !prepared.group_query && prepared.group_indices.empty() &&
                                 prepared.ranking.slots.empty() && !prepared.existence;
        std::vector<Column> columns;
        columns.reserve(plan->types.size());
        for (const auto type : plan->types) {
            const auto& projection = prepared.projections[columns.size()];
            const bool nonnull_bigint = direct_rows && !projection.expression && type == Type::integer &&
                                        ColumnSegment::stores_dense_bigints(input[projection.column]);
            columns.push_back({.name = std::to_string(columns.size()),
                               .type = type == Type::null ? SqlType::text : sql_type(type),
                               .nullable = !nonnull_bigint});
        }
        plan->local.delta = DeltaRows(DeltaRows::format_for_schema(columns));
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
            const auto split = plan->left->table().columns.size();
            if (const auto key = join_equality(*plan, plan->condition, split)) {
                plan->keys.push_back(*key);
            } else if (source.join.kind == sql::Join::Kind::inner && plan->local.delta.stores_bigints() &&
                       !plan->dependent_right && plan->dependencies.empty()) {
                BoundJoinConjunction candidate;
                if (collect_join_conjunction(*plan, plan->condition, split, candidate) &&
                    candidate.size > 1) {
                    plan->conjunction = candidate;
                }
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
        plan->table = query.paged_join ? &query.paged_join->table(statement.table)
                                       : &find_table(query.catalog, statement.table);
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
        auto resolved =
            resolve_join_select(statement, *scope, *plan->table, {outer, plan->captures}, plan->labels);
        plan->resolved.emplace(std::move(resolved.statement));
        labels = std::move(resolved.labels);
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

    [[nodiscard]] const Value& value(const JoinKey& key, Value& scratch) const {
        return input.value(ordinal, key.column(right_side), scratch);
    }
};

/// Capture the complete typed key in its bound component order, retaining the caller's debit law.
template <typename Debit>
    requires std::invocable<const Debit&>
[[nodiscard]] std::optional<SignedJoinTuple> read_signed_join_tuple(const InputRows& input, std::size_t row,
                                                                    std::span<const JoinKey> keys,
                                                                    bool right_side, const Debit& debit) {
    assert(!keys.empty() && keys.size() <= kMaxSignedJoinKeys);
    SignedJoinTuple tuple{};
    for (std::size_t lane = 0; lane < keys.size(); ++lane) {
        if (lane != 0) {
            debit();
        }
        if (input.paged_join && (input.paged_join->stores_dense_rows() || input.paged_join->stores_pairs())) {
            tuple[lane] = input.paged_join->bigint_value(row, keys[lane].column(right_side));
            continue;
        }
        Value scratch;
        const auto& cell = input.value(row, keys[lane].column(right_side), scratch);
        if (const auto* integer = std::get_if<std::int64_t>(&cell)) {
            tuple[lane] = *integer;
        } else if (std::holds_alternative<std::monostate>(cell)) {
            return std::nullopt;
        } else {
            fail("private JOIN tuple differs from its BIGINT binding", ErrorCode::corruption);
        }
    }
    return tuple;
}

template <typename Debit>
    requires std::invocable<const Debit&>
[[nodiscard]] int compare_signed_join_tuples(const SignedJoinTuple& lhs, const SignedJoinTuple& rhs,
                                             std::size_t width, const Debit& debit) {
    assert(width <= kMaxSignedJoinKeys);
    return lexicographic_order(std::views::iota(std::size_t{0}, width), [&](std::size_t lane) {
        debit();
        return static_cast<int>(lhs[lane] > rhs[lane]) - static_cast<int>(lhs[lane] < rhs[lane]);
    });
}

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

/// Copy a live operand row admitted as entirely BIGINT without boxing packed cells.
void copy_join_bigints(const InputRows& input, std::size_t row, std::span<std::int64_t> output) {
    if (input.paged_join) {
        input.paged_join->copy_bigints(row, output);
        return;
    }
    const auto base_rows = input.base_size();
    if (row < base_rows) {
        for (std::size_t column = 0; column < output.size(); ++column) {
            output[column] = input.base->bigint_cell_at(row, column);
        }
        return;
    }
    const auto ordinal = row - base_rows;
    if (input.delta && input.delta->stores_bigints()) {
        const auto cells = input.delta->bigints_at(ordinal);
        assert(cells.size() == output.size());
        std::ranges::copy(cells, output.begin());
    } else {
        const auto cells =
            input.delta ? (*input.delta)[ordinal] : std::span{input.materialized[ordinal].values};
        assert(cells.size() == output.size());
        std::ranges::transform(cells, output.begin(),
                               [](const Value& cell) { return std::get<std::int64_t>(cell); });
    }
}

/// Own the per-stage row, cell and payload admission used by both join schedules.
struct JoinOutput {
    RelationPlan& stage;
    std::size_t ordinary_width;
    std::size_t row_limit;
    std::size_t& work;
    std::size_t* cardinality = nullptr;
    std::size_t bytes_remaining = kMaxQueryBytes;
    PagedJoinRows* paged = nullptr;
    std::vector<std::int64_t> native_scratch{};

    void emit(const JoinPair& pair) {
        const auto row_count = cardinality ? *cardinality : paged ? paged->size() : stage.local.delta.size();
        if (row_count >= row_limit) {
            fail("JOIN intermediate exceeds row or cell limit", ErrorCode::limit);
        }
        const auto width = stage.local.columns.size();
        consume_work(work, width);
        if (cardinality) {
            assert(stage.local.delta.stores_bigints());
            ++*cardinality;
            return;
        }
        if (stage.local.delta.stores_bigints() &&
            (!paged || paged->stores_pairs() || paged->stores_dense_rows())) {
            // Admitted BIGINT cells fit the byte cap and add no per-cell work units.
            static_assert(kMaxQueryCells <= kMaxQueryBytes / kCatalogBigintCellBytes);
            static_assert(kCatalogBigintCellBytes < kTextBytesPerWorkUnit);
            assert(width == ordinary_width && pair.left_row != kNoRow && pair.right_row != kNoRow);
            if (paged && paged->stores_pairs()) {
                paged->append_pair(pair.left_row, pair.right_row);
                return;
            }
            if (paged && native_scratch.empty()) {
                native_scratch.resize(width);
            }
            const auto cells =
                paged ? std::span{native_scratch} : stage.local.delta.append_bigints_row(width);
            copy_join_bigints(pair.left, pair.left_row, cells.first(pair.left_width));
            copy_join_bigints(pair.right, pair.right_row, cells.subspan(pair.left_width));
            if (paged) {
                paged->append_dense(std::span<const std::int64_t>{cells});
            }
            return;
        }
        Row row;
        if (paged) {
            row.values.resize(width);
        }
        auto cells = paged ? std::span<Value>{row.values} : stage.local.delta.append_empty_row(width);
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
        if (paged) {
            paged->append(std::move(row));
        }
    }
};

struct OnJoinPreview {
    std::vector<std::size_t> permutation;
    std::vector<WorkRange> windows;
    std::vector<std::int64_t> left_residual;
    std::vector<std::int64_t> right_residual;
    std::size_t predicate_work = 0;
};

/// A right equality run has one attained best residual. Its head's final lane is no longer
/// compared for equality. The original, ordinal-indexed values remain intact for pair replay.
[[nodiscard]] bool prune_disjoint_windows(OnJoinPreview& preview, std::span<SignedJoinTuple> tuples,
                                          std::size_t equality_width, OrderRelation relation,
                                          std::size_t remaining) {
    const auto endpoint = interval_endpoint(relation);
    assert(endpoint && equality_width > 0 && equality_width < kMaxSignedJoinKeys);
    const bool greatest = endpoint->side == IntervalSide::upper;
    const auto& order = preview.permutation;
    for (std::size_t start = 0; start < order.size();) {
        auto& head = tuples[order[start]];
        auto& best = head[equality_width];
        auto stop = start + 1;
        while (stop < order.size()) {
            const auto& next = tuples[order[stop]];
            if (compare_signed_join_tuples(head, next, equality_width, []() noexcept {}) != 0) {
                break;
            }
            const auto cell = next[equality_width];
            best = greatest ? std::max(best, cell) : std::min(best, cell);
            ++stop;
        }
        start = stop;
    }
    for (std::size_t left = 0; left < preview.windows.size(); ++left) {
        auto& range = preview.windows[left];
        if (range.begin == range.end) {
            continue;
        }
        const auto best = tuples[order[range.begin]][equality_width];
        if (!accepts_order(relation, preview.left_residual[left] <=> best)) {
            range.end = range.begin;
            continue;
        }
        const auto count = range.end - range.begin;
        if (count > remaining) {
            return false;
        }
        remaining -= count;
    }
    return true;
}

/// Prove all ordinary eager conjunction and output debits before settling any of them.
[[nodiscard]] std::optional<OnJoinPreview>
prepare_on_join_preview(const BoundJoinConjunction& condition, const InputRows& first,
                        const InputRows& second, std::size_t first_count, std::size_t second_count,
                        std::size_t width, std::size_t row_limit, std::size_t work, bool prune_windows) try {
    constexpr std::size_t kMaxLeftRows = 4'096;
    constexpr std::size_t kMaxRightRows = 1'024;
    constexpr std::size_t kMinRows = 32;
    static_assert(kMaxLeftRows <= std::numeric_limits<std::size_t>::max() / kMaxRightRows);
    static_assert(kMaxLeftRows + kMaxRightRows <=
                  std::numeric_limits<std::size_t>::max() /
                      (4 * static_cast<std::size_t>(std::bit_width(kMaxRightRows))));
    if (first_count < kMinRows || first_count > kMaxLeftRows || second_count < kMinRows ||
        second_count > kMaxRightRows || first_count > work) {
        return std::nullopt;
    }
    const auto candidates = first_count * second_count;
    // This estimated comparison scale chooses a strategy only; it confers no logical work authority.
    const auto index_scale =
        (first_count + second_count) * static_cast<std::size_t>(std::bit_width(second_count));
    const auto keys = condition.components();
    assert(keys.size() > 1 && keys.size() <= kMaxSignedJoinKeys && width != 0);
    const auto per_candidate = key_conjunction_work(keys.size());
    if (candidates < 4 * index_scale || candidates > (work - first_count) / per_candidate) {
        return std::nullopt;
    }
    const auto predicate_work = first_count + candidates * per_candidate;
    const auto pair_limit = std::min(row_limit, (work - predicate_work) / width);
    const auto no_debit = []() noexcept {};
    OnJoinPreview result;
    result.predicate_work = predicate_work;
    result.permutation.resize(second_count);
    result.windows.reserve(first_count);
    // Validate all lanes, but preserve right encounter order across residual values.
    const auto equality_width = keys.size() - static_cast<std::size_t>(condition.range_residual.has_value());
    if (condition.range_residual) {
        result.left_residual.reserve(first_count);
        result.right_residual.reserve(second_count);
    }
    std::vector<SignedJoinTuple> tuples;
    tuples.reserve(second_count);
    for (std::size_t row = 0; row < second_count; ++row) {
        const auto tuple = read_signed_join_tuple(second, row, keys, true, no_debit);
        if (!tuple) {
            return std::nullopt;
        }
        if (condition.range_residual) {
            result.right_residual.push_back((*tuple)[equality_width]);
        }
        tuples.push_back(*tuple);
    }
    std::iota(result.permutation.begin(), result.permutation.end(), std::size_t{0});
    const auto compare = [&](const SignedJoinTuple& lhs, const SignedJoinTuple& rhs) {
        return compare_signed_join_tuples(lhs, rhs, equality_width, no_debit);
    };
    std::ranges::sort(result.permutation, [&](std::size_t lhs, std::size_t rhs) {
        const auto order = compare(tuples[lhs], tuples[rhs]);
        return order == 0 ? lhs < rhs : order < 0;
    });
    std::size_t matched = 0;
    for (std::size_t row = 0; row < first_count; ++row) {
        const auto tuple = read_signed_join_tuple(first, row, keys, false, no_debit);
        if (!tuple) {
            return std::nullopt;
        }
        if (condition.range_residual) {
            result.left_residual.push_back((*tuple)[equality_width]);
        }
        const auto begin = std::lower_bound(result.permutation.cbegin(), result.permutation.cend(), *tuple,
                                            [&](std::size_t ordinal, const SignedJoinTuple& key) {
                                                return compare(tuples[ordinal], key) < 0;
                                            });
        const auto end = std::upper_bound(begin, result.permutation.cend(), *tuple,
                                          [&](const SignedJoinTuple& key, std::size_t ordinal) {
                                              return compare(key, tuples[ordinal]) < 0;
                                          });
        const auto count = static_cast<std::size_t>(end - begin);
        // All windows together contain at most the checked candidate product.
        matched += count;
        if (matched > pair_limit && (!prune_windows || !condition.range_residual ||
                                     (first.paged_join && first.paged_join->spools_rows()) ||
                                     (second.paged_join && second.paged_join->spools_rows()))) {
            return std::nullopt;
        }
        result.windows.push_back({static_cast<std::size_t>(begin - result.permutation.cbegin()),
                                  static_cast<std::size_t>(end - result.permutation.cbegin())});
    }
    if (matched > pair_limit &&
        !prune_disjoint_windows(result, tuples, equality_width, *condition.range_residual, pair_limit)) {
        return std::nullopt;
    }
    return result;
} catch (const std::bad_alloc&) {

    return std::nullopt;
} catch (const ExecutionFailure&) {
    // A speculative private read has no logical debit or output. The ordinary route owns its error.
    return std::nullopt;
}

bool matches_join_condition(const RelationPlan& stage, const JoinPair& pair,
                            std::span<const Value> parameters, std::size_t& work) {
    return selected(stage.condition, Evaluation{.table = &stage.local,
                                                .rows = nullptr,
                                                .parameters = parameters,
                                                .work_budget = &work,
                                                .bindings = &stage.bindings,
                                                .join_pair = &pair});
}

/// Borrow a non-null BIGINT after the packed join schema admits both operands.
const std::int64_t& packed_join_key(const InputRows& input, std::size_t row, std::size_t column) noexcept {
    const auto base_rows = input.base_size();
    if (row < base_rows) {
        return input.base->bigint_cell_at(row, column);
    }
    const auto ordinal = row - base_rows;
    return input.delta ? input.delta->bigint_cell_at(ordinal, column)
                       : std::get<std::int64_t>(input.materialized[ordinal].values[column]);
}

/// Count stable key runs independently, then prove all original logical charges on the caller.
bool try_parallel_join_count(const JoinPair& pair, const JoinKey& key, const std::vector<std::size_t>& index,
                             std::size_t left_count, JoinOutput& output, DatabaseState* workers) {
    if (index.empty() || !admits_parallel_scan(workers, left_count)) {
        return false;
    }
    assert(output.cardinality && *output.cardinality == 0 && output.stage.local.delta.stores_bigints());
    const auto width = output.ordinary_width;
    const auto row_limit = output.row_limit;
    const auto work_limit = output.work;
    const auto right_key = [&](std::size_t ordinal) noexcept -> const std::int64_t& {
        return packed_join_key(pair.right, ordinal, key.right);
    };

    struct Count {
        std::size_t rows = 0;
        std::size_t work = 0;
    };

    const auto probe = [&](WorkRange range) noexcept -> std::optional<Count> {
        Count total;
        for (auto row = range.begin; row < range.end; ++row) {
            const auto left_key = packed_join_key(pair.left, row, key.left);
            std::size_t steps = 1;
            const auto begin = std::lower_bound(index.begin(), index.end(), left_key,
                                                [&](std::size_t other, std::int64_t value) {
                                                    ++steps;
                                                    return right_key(other) < value;
                                                });
            auto end = begin;
            constexpr std::ptrdiff_t linear_run = 4;
            while (end != index.end() && end - begin < linear_run && right_key(*end) == left_key) {
                ++end;
            }
            if (end != index.end() && end - begin == linear_run) {
                end =
                    std::upper_bound(end, index.end(), left_key, [&](std::int64_t value, std::size_t other) {
                        return value < right_key(other);
                    });
            }
            const auto matches = static_cast<std::size_t>(end - begin);
            if (matches > row_limit - total.rows) {
                return std::nullopt;
            }
            // Row admission bounds matched cells. The scalar walk compares every match and at most one miss.
            steps += matches * (width + 1) + static_cast<std::size_t>(end != index.end());
            if (steps > work_limit - total.work) {
                return std::nullopt;
            }
            total.rows += matches;
            total.work += steps;
        }
        return total;
    };
    std::array<std::optional<Count>, kMaxSelectTasks> partials;
    const auto tasks =
        try_select_batch(*workers, left_count,
                         [&](std::size_t task, WorkRange range) noexcept { partials[task] = probe(range); });
    if (tasks == 0) {
        return false;
    }
    Count total;
    for (const auto& partial : std::span(partials).first(tasks)) {
        if (!partial || partial->rows > row_limit - total.rows || partial->work > work_limit - total.work) {
            return false;
        }
        total.rows += partial->rows;
        total.work += partial->work;
    }
    consume_work(output.work, total.work);
    *output.cardinality = total.rows;
    return true;
}

std::size_t join_row_limit(std::size_t left, std::size_t right, std::size_t width) {
    if (left > kMaxRows || right > kMaxRows || width == 0) {
        fail("JOIN input exceeds row or column limit", ErrorCode::limit);
    }
    return std::min(kMaxQueryRows, kMaxQueryCells / width);
}

std::size_t checked_join_product(std::size_t left, std::size_t right, std::size_t row_limit) {
    if (right != 0 && left > row_limit / right) {
        fail("JOIN intermediate exceeds row or cell limit", ErrorCode::limit);
    }
    return left * right;
}

void charge_join_product(std::size_t left, std::size_t joined, std::size_t width, std::size_t& work) {
    // The product and its cells fit the checked extent. Each left row charges one visit.
    consume_work(work, left);
    consume_work(work, joined * width);
}

/// Retain the right rows that produced an accepted pair before NULL extension.
class PreservedRightRows {
    static constexpr std::size_t kWordBits = std::numeric_limits<std::uint64_t>::digits;
    static constexpr std::size_t kResidentRows = 64 * 1024;

  public:
    PreservedRightRows(std::size_t rows, bool paged) {
        const auto words = rows / kWordBits + static_cast<std::size_t>(rows % kWordBits != 0);
        if (paged && rows > kResidentRows) {
            pages_.emplace(checked_result(PagedSqlCells::open(words, 2)));
        } else {
            resident_.resize(words);
        }
    }

    void mark(std::size_t row) {
        const auto index = row / kWordBits;
        const auto bit = mask(row);
        if (!pages_) {
            resident_[index] |= bit;
            return;
        }
        const auto old = word(index);
        if (old & bit) {
            return;
        }
        if (auto written = pages_->write(index, std::bit_cast<std::int64_t>(old | bit)); !written) {
            throw ExecutionFailure{std::move(written.error())};
        }
    }

    [[nodiscard]] bool contains(std::size_t row) const {
        return (word(row / kWordBits) & mask(row)) != 0;
    }

  private:
    [[nodiscard]] static std::uint64_t mask(std::size_t row) noexcept {
        return std::uint64_t{1} << (row % kWordBits);
    }

    [[nodiscard]] std::uint64_t word(std::size_t index) const {
        return pages_ ? std::bit_cast<std::uint64_t>(checked_result(pages_->read(index))) : resident_[index];
    }

    std::vector<std::uint64_t> resident_;
    std::optional<PagedSqlCells> pages_;
};

/// One completed search against the immutable signed right-key permutation.
struct SignedJoinMatchRun {
    WorkRange run{};
    std::size_t lower_work = 0;
};

/// Reuse checked ordinal intervals without changing the ordinary pair emitter.
class SignedJoinMatchRuns {
  public:
    using Iterator = std::vector<std::size_t>::const_iterator;
    static constexpr std::size_t kRecentRuns = 16;

    template <std::invocable<std::size_t> ReadRight>
    void prepare_dense(Iterator first, Iterator last, std::size_t left_count, const ReadRight& key) {
        if (first == last) {
            return;
        }
        constexpr std::size_t kMaxSlots = 4096;
        const auto count = static_cast<std::size_t>(last - first);
        const auto minimum = key(*first);
        const auto maximum = key(*(last - 1));
        assert(minimum <= maximum);
        // The signed order and the enclosing unsigned domain prove the exact distance.
        const auto distance = static_cast<std::uint64_t>(maximum) - static_cast<std::uint64_t>(minimum);
        if (distance >= kMaxSlots) {
            return;
        }
        const auto span = static_cast<std::size_t>(distance) + 1;
        if ((span + 3) / 4 > count || left_count / span < 4) {
            return;
        }
        if (span > inline_runs_.size()) {
            try {
                allocated_runs_.resize(span);
            } catch (const std::bad_alloc&) {
                return;
            }
        }
        const auto witness = [&](std::int64_t probe) {
            std::size_t comparisons = 0;
            const auto begin = std::lower_bound(first, last, probe, [&](std::size_t ordinal, auto value) {
                ++comparisons;
                return key(ordinal) < value;
            });
            const auto end = std::upper_bound(
                begin, last, probe, [&](auto value, std::size_t ordinal) { return value < key(ordinal); });
            return SignedJoinMatchRun{
                {static_cast<std::size_t>(begin - first), static_cast<std::size_t>(end - first)},
                comparisons};
        };
        auto runs =
            allocated_runs_.empty() ? std::span{inline_runs_}.first(span) : std::span{allocated_runs_};
        for (std::size_t index = 0; index < span; ++index) {
            // The checked span establishes minimum + index <= maximum.
            runs[index] = witness(minimum + static_cast<std::int64_t>(index));
        }
        below_ = SignedJoinMatchRun{{0, 0}, runs.front().lower_work};
        if (maximum != std::numeric_limits<std::int64_t>::max()) {
            above_ = witness(maximum + 1);
        }
        minimum_ = minimum;
        maximum_ = maximum;
        size_ = span;
    }

    [[nodiscard]] const SignedJoinMatchRun* find(std::int64_t key, bool reuse_sparse) const noexcept {
        if (size_ != 0) {
            if (key < minimum_) {
                return &below_;
            }
            if (key > maximum_) {
                return &above_;
            }
            const auto offset = static_cast<std::size_t>(static_cast<std::uint64_t>(key) -
                                                         static_cast<std::uint64_t>(minimum_));
            const auto runs =
                allocated_runs_.empty() ? std::span{inline_runs_}.first(size_) : std::span{allocated_runs_};
            assert(offset < runs.size());
            return &runs[offset];
        }
        if (reuse_sparse) {
            const auto& witness = recent_[slot(key)];
            return witness.key == key ? &witness.match : nullptr;
        }
        return nullptr;
    }

    void remember(std::int64_t key, const SignedJoinMatchRun& match) noexcept {
        assert(size_ == 0);
        recent_[slot(key)] = {key, match};
    }

  private:
    struct Lookup {
        std::optional<std::int64_t> key;
        SignedJoinMatchRun match;
    };

    [[nodiscard]] static std::size_t slot(std::int64_t key) noexcept {
        return static_cast<std::uint64_t>(key) % kRecentRuns;
    }

    std::array<Lookup, kRecentRuns> recent_{};
    std::array<SignedJoinMatchRun, DeltaRows::kRowsPerBlock> inline_runs_{};
    std::vector<SignedJoinMatchRun> allocated_runs_;
    SignedJoinMatchRun below_;
    SignedJoinMatchRun above_;
    std::int64_t minimum_ = 0;
    std::int64_t maximum_ = 0;
    std::size_t size_ = 0;
};

/// Only the synchronous caller may offer the gate, after all reached cell and scratch operations.
void finish_join_step(const SubqueryScope& query) {
    if (query.paged_join) {
        query.paged_join->finish_step();
    }
}

/// Materialize accepted pairs only. All candidate cell reads borrow the retained source tables.
void build_join_stage(RelationPlan& stage, const InputRows& first, const InputRows& second,
                      SubqueryScope& query, std::size_t* cardinality, PagedJoinRows* paged = nullptr,
                      bool borrow_pairs = false, std::optional<PairFoldColumns> fold = std::nullopt) {
    const auto& left = stage.left->table();
    const auto& right = stage.right->table();
    const auto kind = stage.source.join.kind;
    auto& work = query.work;
    const auto first_count = checked_result(core::checked_add(first.base_size(), first.delta_size()));
    const auto second_count = checked_result(core::checked_add(second.base_size(), second.delta_size()));
    const auto width = stage.local.columns.size();
    const auto row_limit = join_row_limit(first_count, second_count, width);
    if (!stage.condition && stage.keys.empty()) {
        const auto joined = checked_join_product(first_count, second_count, row_limit);
        if (cardinality) {
            charge_join_product(first_count, joined, width, work);
            *cardinality = joined;
            return;
        }
        // Fixed-width cells alone fit the byte limit throughout the admitted cell extent.
        if (first_count != 0 && second_count != 0 &&
            std::ranges::any_of(stage.local.columns,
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
    const auto& keys = stage.keys;
    const bool small_signed_keys =
        keys.size() == 1 && second_count != 0 && second_count <= DeltaRows::kRowsPerBlock &&
        first_count >= SignedJoinMatchRuns::kRecentRuns && first_count / second_count >= 2 &&
        platform::has_qualified_comparison_work();
    const bool reuse_small_runs = small_signed_keys && first_count >= DeltaRows::kRowsPerBlock &&
                                  first_count / second_count >= SignedJoinMatchRuns::kRecentRuns;
    if (borrow_pairs) {
        assert(paged && !cardinality && first.paged_join && second.paged_join);
        paged->prefer_pair_storage(*first.paged_join, *second.paged_join, row_limit,
                                   reuse_small_runs ? fold : std::nullopt);
    }
    JoinOutput output{
        stage, left.columns.size() + right.columns.size(), row_limit, work, cardinality, kMaxQueryBytes,
        paged};
    const bool preserve_left = kind == sql::Join::Kind::left || kind == sql::Join::Kind::full;
    const bool preserve_right = kind == sql::Join::Kind::right || kind == sql::Join::Kind::full;
    PreservedRightRows matched_right{preserve_right ? second_count : 0, second.paged_join != nullptr};
    JoinPair pair{first, second, left.columns.size(), kNoRow, kNoRow};
    if (stage.conjunction) {
        assert(!preserve_left && !preserve_right && keys.empty() && stage.local.delta.stores_bigints());
        if (auto preview =
                prepare_on_join_preview(*stage.conjunction, first, second, first_count, second_count, width,
                                        row_limit, work, query.prune_windows)) {
            // The complete checked candidate debit and every emitted-cell debit fit together.
            consume_work(work, preview->predicate_work);
#ifdef GLIFISTORE_VFS_FAULT_TESTING
            if (const auto* witness = group_commit_testing::observer; witness && witness->join_preview) {
                std::size_t retained = 0;
                for (const auto& range : preview->windows) {
                    // Disjoint left ordinals bound this sum by the checked Cartesian product.
                    retained += range.end - range.begin;
                }
                witness->join_preview(witness->context, retained);
            }
#endif
            for (std::size_t row = 0; row < preview->windows.size(); ++row) {
                pair.left_row = row;
                const auto range = preview->windows[row];
                if (range.begin == range.end) {
                    // Settle one prepaid miss, including a run eliminated by a residual proof.
                    // Stay outside the speculative catch so a failed grant cannot trigger replay.
                    finish_join_step(query);
                    continue;
                }
                for (auto position = range.begin; position < range.end; ++position) {
                    pair.right_row = preview->permutation[position];
                    // Settle the prepaid range comparison without a second, fallible page read.
                    const auto relation = stage.conjunction->range_residual;
                    if (!relation || accepts_order(*relation, preview->left_residual[row] <=>
                                                                  preview->right_residual[pair.right_row])) {
                        output.emit(pair);
                    }
                    finish_join_step(query);
                }
            }
            return;
        }
    }
    std::vector<std::size_t> sorted;
    std::optional<ResidentOperatorArray<std::size_t>> sorted_resident;
    std::optional<PagedSqlCells> sorted_pages;
    if (!keys.empty() && first_count != 0) {
        consume_work(work, second_count);
        if (second.paged_join && second_count > PagedSqlCells::kResidentEntries &&
            (!cardinality || !admits_parallel_scan(query.scan_workers, first_count)) &&
            platform::has_qualified_comparison_work()) {
            assert(query.paged_join);
            if (auto resident = ResidentOperatorArray<std::size_t>::try_open(
                    query.paged_join->resident_budget(), second_count)) {
                sorted_resident.emplace(std::move(*resident));
            } else {
                sorted_pages.emplace(checked_result(PagedSqlCells::open(second_count)));
            }
        } else {
            sorted.reserve(second_count);
        }
    }

    const auto enumerate = [&]<std::predicate<std::size_t> AdmitRight, std::invocable<std::size_t> ReadRight,
                               std::invocable<std::size_t> FindLeft, typename Compare>(
                               const AdmitRight& admit_right, const ReadRight& right_key,
                               const FindLeft& find_left, const Compare& compare_keys,
                               bool resident_signed = false) {
        const auto before = [&](std::size_t lhs, std::size_t rhs) {
            const auto order = compare_keys(right_key(lhs), right_key(rhs));
            return order == 0 ? lhs < rhs : order < 0;
        };
        const auto collect = [&](const auto& append) {
            for (std::size_t row = 0; row < second_count; ++row) {
                if (admit_right(row)) {
                    append(row);
                }
                finish_join_step(query);
            }
        };
        const auto match_rows = [&](auto first_right, auto end_right) {
            // Only the qualified resident signed-key matcher can certify repeated search work.
            constexpr bool signed_runs =
                std::same_as<std::invoke_result_t<const FindLeft&, std::size_t>,
                             std::optional<std::int64_t>> &&
                std::same_as<decltype(first_right), std::vector<std::size_t>::const_iterator>;
            std::conditional_t<signed_runs, SignedJoinMatchRuns, std::monostate> runs;
            if constexpr (signed_runs) {
                if (resident_signed && platform::has_qualified_comparison_work()) {
                    runs.prepare_dense(first_right, end_right, first_count, right_key);
                }
            }
            const auto walk = [&](const auto& probe, const auto& accept) {
                const auto before_search = work;
                const auto begin =
                    std::lower_bound(first_right, end_right, probe, [&](std::size_t other, const auto& key) {
                        return compare_keys(right_key(other), key) < 0;
                    });
                const auto lower_work = before_search - work;
                auto it = begin;
                for (; it != end_right; ++it) {
                    const std::size_t other = *it;
                    if (compare_keys(right_key(other), probe) != 0) {
                        break;
                    }
                    accept(other);
                }
                return SignedJoinMatchRun{{static_cast<std::size_t>(begin - first_right),
                                           static_cast<std::size_t>(it - first_right)},
                                          lower_work};
            };
            const auto match_key = [&](const auto& probe, const auto& accept) {
                if constexpr (signed_runs) {
                    if (const auto* match = runs.find(probe, reuse_small_runs)) {
                        using Difference = std::iter_difference_t<decltype(first_right)>;
                        assert(match->run.begin <= match->run.end &&
                               match->run.end <= static_cast<std::size_t>(end_right - first_right));
                        auto it = first_right + static_cast<Difference>(match->run.begin);
                        const auto end = first_right + static_cast<Difference>(match->run.end);
                        consume_work(work, match->lower_work);
                        for (; it != end; ++it) {
                            // Keep the equality debit immediately before the original pair admission.
                            consume_work(work, 1);
                            accept(*it);
                        }
                        if (end != end_right) {
                            consume_work(work, 1);
                        }
                        return;
                    }
                    if (reuse_small_runs) {
                        runs.remember(probe, walk(probe, accept));
                        return;
                    }
                }
                static_cast<void>(walk(probe, accept));
            };
            for (std::size_t row = 0; row < first_count; ++row) {
                pair.left_row = row;
                consume_work(work, 1);
                bool matched = false;
                const auto accept = [&](std::size_t other) {
                    pair.right_row = other;
                    output.emit(pair);
                    matched = true;
                    if (preserve_right) {
                        matched_right.mark(other);
                    }
                    // Settle each duplicate here, including a replayed signed-key run.
                    finish_join_step(query);
                };
                if (!keys.empty()) {
                    if (const auto probe = find_left(row)) {
                        match_key(*probe, accept);
                    }
                } else {
                    for (std::size_t other = 0; other < second_count; ++other) {
                        pair.right_row = other;
                        if (matches_join_condition(stage, pair, query.parameters, work)) {
                            accept(other);
                        } else {
                            finish_join_step(query);
                        }
                    }
                }
                if (preserve_left && !matched) {
                    pair.right_row = kNoRow;
                    output.emit(pair);
                }
                if (!matched && !keys.empty()) {
                    finish_join_step(query);
                }
            }
            if (preserve_right) {
                pair.left_row = kNoRow;
                for (std::size_t row = 0; row < second_count; ++row) {
                    if (!matched_right.contains(row)) {
                        pair.right_row = row;
                        output.emit(pair);
                    }
                    finish_join_step(query);
                }
            }
        };
        const auto enumerate_indexed = [&](const auto& load, const auto& store) {
            std::size_t size = 0;
            collect([&](std::size_t row) { store(size++, row); });
            auto right_index = PagedOrdinalRange{size, load, store};
            std::ranges::sort(right_index, before);
            match_rows(right_index.begin(), right_index.end());
        };
        if (sorted_resident) {
            const auto entries = sorted_resident->cells();
            enumerate_indexed(
                [&](std::size_t position) { return entries[position]; },
                [&](std::size_t position, std::size_t ordinal) { entries[position] = ordinal; });
            return;
        }
        if (sorted_pages) {
            const auto store = [&](std::size_t position, std::size_t ordinal) {
                static_assert(std::in_range<std::int64_t>(kMaxRows));
                if (auto written = sorted_pages->write(position, static_cast<std::int64_t>(ordinal));
                    !written) {
                    throw ExecutionFailure{std::move(written.error())};
                }
            };
            const auto load = [&](std::size_t position) {
                const auto ordinal = checked_result(sorted_pages->read(position));
                if (ordinal < 0 || static_cast<std::uint64_t>(ordinal) >= second_count) {
                    fail("private JOIN sort ordinal differs from its operand", ErrorCode::corruption);
                }
                return static_cast<std::size_t>(ordinal);
            };
            enumerate_indexed(load, store);
            return;
        }
        if (!keys.empty() && first_count != 0) {
            collect([&](std::size_t row) { sorted.push_back(row); });
            std::ranges::sort(sorted, before);
        }
        if (cardinality && keys.size() == 1 &&
            try_parallel_join_count(pair, keys.front(), sorted, first_count, output, query.scan_workers)) {
            return;
        }
        match_rows(sorted.cbegin(), sorted.cend());
    };

    if (keys.size() == 1 && first_count != 0 &&
        (second_count > DeltaRows::kRowsPerBlock || small_signed_keys) &&
        (!cardinality || !admits_parallel_scan(query.scan_workers, first_count)) &&
        stage.types[keys.front().left] == Type::integer &&
        stage.types[pair.left_width + keys.front().right] == Type::integer) {
        const auto read = [](const InputRows& input, std::size_t row,
                             std::size_t column) -> std::optional<std::int64_t> {
            if (input.paged_join &&
                (input.paged_join->stores_dense_rows() || input.paged_join->stores_pairs())) {
                return input.paged_join->bigint_value(row, column);
            }
            Value scratch;
            const auto& value = input.value(row, column, scratch);
            if (const auto* key = std::get_if<std::int64_t>(&value)) {
                return *key;
            }
            assert(std::holds_alternative<std::monostate>(value));
            return std::nullopt;
        };
        const auto& key = keys.front();
        const auto enumerate_cached = [&](const auto& record_right, const auto& probe_right,
                                          bool resident_signed) {
            enumerate(
                [&](std::size_t row) {
                    const auto value = read(second, row, key.right);
                    if (value) {
                        record_right(row, *value);
                    }
                    return value.has_value();
                },
                probe_right, [&](std::size_t row) { return read(first, row, key.left); },
                [&](std::int64_t lhs, std::int64_t rhs) {
                    consume_work(work, 1);
                    return static_cast<int>(lhs > rhs) - static_cast<int>(lhs < rhs);
                },
                resident_signed);
        };
        if (small_signed_keys) {
            std::array<std::int64_t, DeltaRows::kRowsPerBlock> right_keys{};
            enumerate_cached(
                [&](std::size_t row, std::int64_t value) {
                    right_keys[row] = value;
                    if (paged && reuse_small_runs && fold) {
                        paged->record_fold_key(row, value);
                    }
                },
                [&](std::size_t row) { return right_keys[row]; }, true);
            return;
        }
        if (second.paged_join && second_count > PagedSqlCells::kResidentEntries) {
            assert(query.paged_join);
            if (auto resident = ResidentOperatorArray<std::int64_t>::try_open(
                    query.paged_join->resident_budget(), second_count)) {
                const auto right_keys = resident->cells();
                enumerate_cached([&](std::size_t row, std::int64_t value) { right_keys[row] = value; },
                                 [&](std::size_t row) { return right_keys[row]; }, false);
                return;
            }
            if (auto right_keys = PagedSqlCells::open(second_count)) {
                enumerate_cached(
                    [&](std::size_t row, std::int64_t value) {
                        if (auto written = right_keys->write(row, value); !written) {
                            throw ExecutionFailure{std::move(written.error())};
                        }
                    },
                    [&](std::size_t row) { return checked_result(right_keys->read(row)); }, false);
                return;
            }
        } else {
            std::vector<std::int64_t> right_keys;
            try {
                right_keys.resize(second_count);
            } catch (const std::bad_alloc&) {
                // The optional key slots have no logical charge. Replay before reading any key.
            }
            if (!right_keys.empty()) {
                enumerate_cached([&](std::size_t row, std::int64_t value) { right_keys[row] = value; },
                                 [&](std::size_t row) { return right_keys[row]; }, true);
                return;
            }
        }
    }

    // The complete bound tuple has the same lexicographic comparison and NULL admission as JoinKeyRow.
    const bool inline_tuples = second_count != 0 && second_count <= DeltaRows::kRowsPerBlock &&
                               first_count >= SignedJoinMatchRuns::kRecentRuns &&
                               first_count / second_count >= 2;
    const bool paged_tuples =
        second_count > DeltaRows::kRowsPerBlock && second.paged_join && second.paged_join->spools_rows();
    if (keys.size() > 1 && keys.size() <= kMaxSignedJoinKeys && first_count != 0 &&
        (inline_tuples || paged_tuples) && second_count <= kMaxCells / keys.size() &&
        std::ranges::all_of(keys, [&](const JoinKey& key) {
            return stage.types[key.left] == Type::integer &&
                   stage.types[pair.left_width + key.right] == Type::integer;
        })) {
        const auto debit = [&] { consume_work(work, 1); };
        const auto read_tuple = [&](const InputRows& input, std::size_t row, bool right_side) {
            return read_signed_join_tuple(input, row, keys, right_side, debit);
        };
        const auto enumerate_tuples = [&](const auto& write_right, const auto& read_right) {
            const auto record_right = [&](std::size_t row) {
                const auto tuple = read_tuple(second, row, true);
                if (!tuple) {
                    return false;
                }
                write_right(row, *tuple);
                return true;
            };
            enumerate(
                record_right, read_right, [&](std::size_t row) { return read_tuple(first, row, false); },
                [&](const SignedJoinTuple& lhs, const SignedJoinTuple& rhs) {
                    return compare_signed_join_tuples(lhs, rhs, keys.size(), debit);
                });
        };
        if (inline_tuples) {
            std::array<SignedJoinTuple, DeltaRows::kRowsPerBlock> native_tuples{};
            enumerate_tuples(
                [&](std::size_t row, const SignedJoinTuple& tuple) { native_tuples[row] = tuple; },
                [&](std::size_t row) { return native_tuples[row]; });
            return;
        }
        assert(paged_tuples && query.paged_join);
        const auto key_width = keys.size();
        const auto extent = second_count * key_width;
        if (auto resident =
                ResidentOperatorArray<std::int64_t>::try_open(query.paged_join->resident_budget(), extent)) {
            const auto cells = resident->cells();
            enumerate_tuples(
                [&](std::size_t row, const SignedJoinTuple& tuple) {
                    std::ranges::copy(std::span{tuple}.first(key_width),
                                      cells.subspan(row * key_width).begin());
                },
                [&](std::size_t row) {
                    SignedJoinTuple tuple{};
                    std::ranges::copy(cells.subspan(row * key_width, key_width), tuple.begin());
                    return tuple;
                });
            return;
        }
        if (auto tuple_pages = PagedSqlCells::open_dense(extent)) {
            enumerate_tuples(
                [&](std::size_t row, const SignedJoinTuple& tuple) {
                    if (auto written =
                            tuple_pages->write_range(row * key_width, std::span{tuple}.first(key_width));
                        !written) {
                        throw ExecutionFailure{std::move(written.error())};
                    }
                },
                [&](std::size_t row) {
                    SignedJoinTuple tuple{};
                    if (auto loaded =
                            tuple_pages->read_range(row * key_width, std::span{tuple}.first(key_width));
                        !loaded) {
                        throw ExecutionFailure{std::move(loaded.error())};
                    }
                    return tuple;
                });
            return;
        }
    }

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
    enumerate([&](std::size_t row) { return complete_key({second, row, true}); },
              [&](std::size_t row) { return JoinKeyRow{second, row, true}; },
              [&](std::size_t row) -> std::optional<JoinKeyRow> {
                  const JoinKeyRow probe{first, row, false};
                  return complete_key(probe) ? std::optional{probe} : std::nullopt;
              },
              [&](JoinKeyRow lhs, JoinKeyRow rhs) {
                  return lexicographic_order(keys, [&](const JoinKey& key) {
                      consume_work(work, 1);
                      Value a, b;
                      return compare_expression_operands(lhs.value(key, a), rhs.value(key, b), &work);
                  });
              });
}

/// Owns retirement of one private materialized relation through its last read.
class PrivateJoinRows {
  public:
    explicit PrivateJoinRows(DeltaRows& rows) noexcept : rows_(rows) {
        assert(rows_.empty());
    }

    PrivateJoinRows(const PrivateJoinRows&) = delete;
    PrivateJoinRows& operator=(const PrivateJoinRows&) = delete;

    ~PrivateJoinRows() {
        rows_.clear();
    }

    [[nodiscard]] const DeltaRows& rows() const& noexcept {
        return rows_;
    }

    const DeltaRows& rows() const&& = delete;

  private:
    DeltaRows& rows_;
};

/// Keep exactly one input representation alive through matching and callback acknowledgment.
class JoinOperand {
  public:
    explicit JoinOperand(std::reference_wrapper<const Table> table) noexcept : input_(table) {}

    explicit JoinOperand(std::vector<Row>&& rows) noexcept : input_(std::move(rows)) {}

    JoinOperand(const JoinOperand&) = delete;
    JoinOperand& operator=(const JoinOperand&) = delete;

    /// Retire the private delta if its synchronous preparation fails partway.
    template <std::invocable Build>
    JoinOperand(DeltaRows& staged, Build&& build) : input_(std::in_place_type<PrivateJoinRows>, staged) {
        std::forward<Build>(build)();
    }

    /// Borrow an input only after its owning join frame is in scope.
    [[nodiscard]] InputRows borrow() const& noexcept {
        if (const auto* named = std::get_if<std::reference_wrapper<const Table>>(&input_)) {
            const auto& table = named->get();
            return InputRows{table.base.get(), table.delta};
        }
        if (const auto* rows = std::get_if<std::vector<Row>>(&input_)) {
            return InputRows{*rows};
        }
        return InputRows{nullptr, std::get<PrivateJoinRows>(input_).rows()};
    }

    InputRows borrow() const&& = delete;

  private:
    std::variant<std::reference_wrapper<const Table>, std::vector<Row>, PrivateJoinRows> input_;
};

static_assert(!std::is_constructible_v<JoinOperand, Table&&>);

void materialize_relation(RelationPlan& plan, SubqueryScope& query, const CorrelationRow* rows,
                          std::size_t* cardinality = nullptr);

/// Recognize a terminal cardinality whose evaluator will never demand a source cell.
[[nodiscard]] bool counts_query_without_rows(const sql::Select& statement,
                                             const PreparedSelect& prepared) noexcept {
    if (!prepared.group_query || prepared.existence || statement.where || statement.having ||
        statement.distinct || !prepared.sort_keys.empty() || !prepared.group_indices.empty() ||
        !prepared.ranking.slots.empty() || statement.projections.size() != 1) {
        return false;
    }
    const auto* operand = direct_count_operand(statement.projections.front());
    return operand && operand->kind == sql::Expression::Kind::star;
}

[[nodiscard]] bool counts_join_without_rows(const PreparedQuery& plan) noexcept {
    return plan.from && plan.from->source.kind == sql::TableReference::Kind::joined &&
           !plan.from->dependent_right && plan.from->local.delta.stores_bigints() &&
           counts_query_without_rows(plan.statement(), plan.prepared);
}

/// Bind a direct terminal grouped fold to the original operand lanes before source traversal.
[[nodiscard]] std::optional<PairFoldColumns> terminal_pair_fold(const PreparedQuery& plan) {
    using Kind = sql::Expression::Kind;
    const auto& statement = plan.statement();
    const auto& prepared = plan.prepared;
    if (!plan.from || plan.from->source.kind != sql::TableReference::Kind::joined || !plan.captures.empty() ||
        !plan.dependencies.empty() || !prepared.group_query || prepared.existence ||
        prepared.group_indices.size() != 1 || !prepared.ranking.slots.empty() || statement.where ||
        statement.having || statement.distinct || statement.offset || statement.fetch) {
        return std::nullopt;
    }
    const auto& stage = *plan.from;
    if (!stage.left->base || !stage.right->base || stage.dependent_right || !stage.captures.empty() ||
        stage.source.join.kind != sql::Join::Kind::inner || stage.keys.size() != 1 || !stage.merges.empty() ||
        !stage.local.delta.stores_bigints()) {
        return std::nullopt;
    }
    const auto left_width = stage.left->table().columns.size();
    const auto group = prepared.group_indices.front();
    if (group != left_width + stage.keys.front().right) {
        return std::nullopt;
    }
    std::optional<std::size_t> sum;
    for (const auto& projection : prepared.projections) {
        if (!projection.expression) {
            if (projection.column != group) {
                return std::nullopt;
            }
            continue;
        }
        const auto& expression = *projection.expression;
        const auto* count = direct_count_operand(expression);
        if (count && count->kind == Kind::star) {
            continue;
        }
        if (expression->kind != Kind::call || expression->name != "sum" || expression->children.size() != 1 ||
            expression->children.front()->kind != Kind::column) {
            return std::nullopt;
        }
        const auto column = stage.local.columns.find_ordinal(expression->children.front()->name);
        if (!column || *column >= left_width || (sum && *column != *sum)) {
            return std::nullopt;
        }
        sum = column;
    }
    return sum ? std::optional{PairFoldColumns{group, *sum}} : std::nullopt;
}

QueryResult execute_query(PreparedQuery& plan, SubqueryScope& query, const CorrelationRow* rows,
                          bool independent_join_operand = false, PagedJoinRows* destination = nullptr);

[[nodiscard]] bool try_projected_join_range(const PreparedQuery& plan, SubqueryScope& query,
                                            std::optional<PagedJoinRows>& destination_owner);

void build_dependent_join(RelationPlan& stage, const InputRows& first, SubqueryScope& query,
                          const CorrelationRow* rows, PagedJoinRows* output = nullptr);

void materialize_paged_join(RelationPlan& stage, SubqueryScope& query, const CorrelationRow* rows,
                            PagedJoinRows* output, std::size_t* cardinality = nullptr,
                            std::optional<PairFoldColumns> fold = std::nullopt);

/// Keep named sources available through the statement and scope each private operand result.
const PagedJoinRows& paged_join_operand(RelationPlan& operand, SubqueryScope& query,
                                        const CorrelationRow* rows, std::optional<PagedJoinRows>& owner,
                                        std::optional<PairFoldColumns> fold = std::nullopt) {
    if (operand.base) {
        return query.paged_join->materialize(operand.source.table);
    }
    const auto width = operand.table().columns.size();
    const bool dense =
        operand.table().delta.stores_bigints() && storage::paged::inline_bigint_row_extent(width) != 0;
    owner.emplace(width, kMaxQueryBytes, kMaxQueryRows, &query.paged_join->resident_budget(), std::nullopt, 0,
                  nullptr, PagedJoinRows::Access::indexed, dense);
    if (operand.derived) {
        const bool independent = !rows && !operand.source.lateral;
        if (!independent || !try_projected_join_range(*operand.derived, query, owner)) {
            static_cast<void>(execute_query(*operand.derived, query, rows, independent, &*owner));
        }
    } else {
        materialize_paged_join(operand, query, rows, &*owner, nullptr, fold);
    }
    return *owner;
}

/// Keep child page owners through the ordinary matcher, then retire temporary stages.
void materialize_paged_join(RelationPlan& stage, SubqueryScope& query, const CorrelationRow* rows,
                            PagedJoinRows* output, std::size_t* cardinality,
                            std::optional<PairFoldColumns> fold) {
    assert(query.paged_join && stage.left && stage.right);
    if (cardinality && stage.left->base && stage.right->base && !stage.condition && stage.keys.empty()) {
        const auto left = query.paged_join->count(stage.left->source.table);
        const auto right = query.paged_join->count(stage.right->source.table);
        const auto width = stage.table().columns.size();
        *cardinality = checked_join_product(left, right, join_row_limit(left, right, width));
        charge_join_product(left, *cardinality, width, query.work);
        return;
    }
    const ActiveCorrelation active(stage.bindings, rows);
    std::optional<PagedJoinRows> left;
    const auto* first = &paged_join_operand(*stage.left, query, rows, left);
    if (stage.dependent_right) {
        build_dependent_join(stage, InputRows{*first}, query, rows, output);
    } else {
        std::optional<PagedJoinRows> right;
        const auto* second = &paged_join_operand(*stage.right, query, rows, right);
        const auto kind = stage.source.join.kind;
        bool borrow_pairs = output && !cardinality && !rows && stage.dependencies.empty() &&
                            (kind == sql::Join::Kind::inner || kind == sql::Join::Kind::cross) &&
                            stage.merges.empty() && stage.local.delta.stores_bigints() &&
                            output->prefers_pairs(*first, *second, left.has_value() || right.has_value());
        std::unique_ptr<PagedJoinRows> owned_left;
        std::unique_ptr<PagedJoinRows> owned_right;
        if (borrow_pairs) {
            // A stable address is needed only for a retained private operand. Allocation
            // decline keeps both completed source bags in this scope, even after one move.
            static_assert(std::is_nothrow_move_constructible_v<PagedJoinRows>);
            try {
                if (left) {
                    owned_left = std::make_unique<PagedJoinRows>(std::move(*left));
                    left.reset();
                    first = owned_left.get();
                }
                if (right) {
                    owned_right = std::make_unique<PagedJoinRows>(std::move(*right));
                    right.reset();
                    second = owned_right.get();
                }
            } catch (const std::bad_alloc&) {
                borrow_pairs = false;
            }
        }
        build_join_stage(stage, InputRows{*first}, InputRows{*second}, query, cardinality, output,
                         borrow_pairs,
                         borrow_pairs && stage.left->base && stage.right->base ? fold : std::nullopt);
        if (output && output->stores_pairs()) {
            output->retain_pair_operands(std::move(owned_left), std::move(owned_right));
        }
    }
}

/// Settle the same direct window work for a checked scan or its exact replay.
[[nodiscard]] bool charge_projected_join_range(std::size_t live, std::size_t count, std::size_t width,
                                               std::size_t& work) {
    const WorkRange matches{0, count};
    const auto window =
        DirectWindowPlan::admit(matches, matches, width, 0, independent_range_work(live, count), work);
    if (!window) {
        return false;
    }
    consume_work(work, window->total_work());
    return true;
}

/// Normalize signed endpoints without arithmetic at an excluded extreme.
[[nodiscard]] std::optional<PagedTableCursor::DenseBigintRange>
normalized_dense_bigint_range(std::size_t column, const RangeEndpoints<std::int64_t>& bounds,
                              bool lower_inclusive, bool upper_inclusive) noexcept {
    if ((!lower_inclusive && bounds.lower == std::numeric_limits<std::int64_t>::max()) ||
        (!upper_inclusive && bounds.upper == std::numeric_limits<std::int64_t>::min())) {
        return std::nullopt;
    }
    const auto lower = bounds.lower + (lower_inclusive ? 0 : 1);
    const auto upper = bounds.upper - (upper_inclusive ? 0 : 1);
    if (lower > upper) {
        return std::nullopt;
    }
    return PagedTableCursor::DenseBigintRange{column, lower, upper};
}

/// The selected-row cache and direct reread retain their original bounded key span.
[[nodiscard]] std::optional<PagedTableCursor::DenseBigintRange>
bounded_dense_bigint_range(std::size_t column, const RangeEndpoints<std::int64_t>& bounds,
                           bool lower_inclusive, bool upper_inclusive) noexcept {
    const auto range = normalized_dense_bigint_range(column, bounds, lower_inclusive, upper_inclusive);
    if (!range || bigint_key_distance(range->lower, range->upper) >= PagedJoinRangeCache::kMaxRows) {
        return std::nullopt;
    }
    return range;
}

[[nodiscard]] bool map_retained_join_lanes(std::span<const std::size_t> retained,
                                           std::span<const SelectProjection> projections,
                                           std::span<std::size_t> lanes) {
    assert(projections.size() == lanes.size());
    for (std::size_t index = 0; index < projections.size(); ++index) {
        const auto lane = std::ranges::find(retained, projections[index].column);
        if (lane == retained.end()) {
            return false;
        }
        lanes[index] = static_cast<std::size_t>(lane - retained.begin());
    }
    return true;
}

/// Transfer checked packed cells only after the original independent range admission.
[[nodiscard]] bool replay_retained_join_rows(std::span<const std::int64_t> values, std::size_t width,
                                             std::size_t live, WorkRange selected,
                                             std::span<const std::size_t> lanes, std::size_t& work,
                                             PagedJoinRows& destination) {
    assert(width != 0 && values.size() % width == 0 && selected.end <= values.size() / width);
    if (!charge_projected_join_range(live, selected.end - selected.begin, lanes.size(), work)) {
        return false;
    }
    if (destination.stores_dense_rows()) {
        std::array<std::int64_t, PagedJoinRangeCache::kMaxProjections> cells{};
        const auto row = std::span{cells}.first(lanes.size());
        for (auto position = selected.begin; position < selected.end; ++position) {
            for (std::size_t column = 0; column < lanes.size(); ++column) {
                row[column] = values[position * width + lanes[column]];
            }
            destination.append_dense(std::span<const std::int64_t>{row});
        }
        return true;
    }
    for (auto position = selected.begin; position < selected.end; ++position) {
        Row row;
        row.values.reserve(lanes.size());
        for (const auto lane : lanes) {
            row.values.emplace_back(values[position * width + lane]);
        }
        destination.append(std::move(row));
    }
    return true;
}

/// Project a contained interval of a completed ordered window in its witnessed encounter order.
[[nodiscard]] bool reuse_monotone_join_range(const PagedJoinSources& sources, const std::string& name,
                                             const BoundSelectRange& range,
                                             const RangeEndpoints<std::int64_t>& bounds,
                                             std::span<const SelectProjection> projections, std::size_t& work,
                                             PagedJoinRows& destination) {
    const auto* cursor = sources.projected_source(name);
    constexpr auto mode = PagedTableCursor::BigintProjection::include_row_records;
    if (!cursor || !cursor->supports_projected_bigints(mode) ||
        !cursor->schema().primary_key_columns.empty() ||
        projections.size() > PagedJoinRangeCache::kMaxProjections) {
        return false;
    }
    const auto& epoch = sources.epoch();
    for (const auto& retained : sources.ordered_ranges().entries) {
        if (!retained || !retained->monotone || !sources.owns_epoch(retained->monotone->epoch)) {
            continue;
        }
        const auto& key = retained->key;
        if (key.anchor != epoch.anchor() || key.catalog != epoch.roots().catalog ||
            key.table != cursor->table_id() || key.primary != range.column || key.descending || key.offset ||
            key.fetch || key.lower > bounds.lower || key.upper < bounds.upper ||
            (key.lower == bounds.lower && range.lower_inclusive && !key.lower_inclusive) ||
            (key.upper == bounds.upper && range.upper_inclusive && !key.upper_inclusive)) {
            continue;
        }
        const auto key_slot = std::ranges::find(retained->projections, range.column);
        if (key_slot == retained->projections.end()) {
            continue;
        }
        std::array<std::size_t, PagedJoinRangeCache::kMaxProjections> lanes{};
        const auto output_lanes = std::span{lanes}.first(projections.size());
        if (!map_retained_join_lanes(retained->projections, projections, output_lanes)) {
            continue;
        }
        const auto width = retained->projections.size();
        assert(width != 0 && retained->values.size() % width == 0);
        const auto count = retained->values.size() / width;
        const auto primary = static_cast<std::size_t>(key_slot - retained->projections.begin());
        const auto ordinals = std::views::iota(std::size_t{0}, count);
        const auto key_at = [&](std::size_t ordinal) { return retained->values[ordinal * width + primary]; };
        const auto first = range.lower_inclusive
                               ? std::ranges::lower_bound(ordinals, bounds.lower, {}, key_at)
                               : std::ranges::upper_bound(ordinals, bounds.lower, {}, key_at);
        const auto last = range.upper_inclusive
                              ? std::ranges::upper_bound(ordinals, bounds.upper, {}, key_at)
                              : std::ranges::lower_bound(ordinals, bounds.upper, {}, key_at);
        const auto end = std::max(first, last);
        return replay_retained_join_rows(retained->values, width, retained->monotone->live,
                                         {static_cast<std::size_t>(first - ordinals.begin()),
                                          static_cast<std::size_t>(end - ordinals.begin())},
                                         output_lanes, work, destination);
    }
    return false;
}

/// Reserve matching complete row-record cells before starting a narrow checked scan.
[[nodiscard]] std::optional<PagedJoinRange> prepare_complete_join_range(
    const PagedTableCursor& cursor, const std::string& name, const storage::paged::RootEpoch& epoch,
    const BoundSelectRange& range, const RangeEndpoints<std::int64_t>& bounds,
    const PagedTableCursor::DenseBigintRange& admitted, std::size_t projection_width,
    std::span<const std::size_t> requested = {}, bool allow_consolidated = false) try {
    static_assert(PagedJoinRangeCache::kMaxRows <= kMaxQueryRows);
    static_assert(PagedJoinRangeCache::kMaxRows <= kMaxQueryCells / PagedJoinRangeCache::kMaxProjections);
    const auto source_width = cursor.schema().columns.size();
    const auto width = requested.empty() ? source_width : requested.size();
    const auto keys = static_cast<std::size_t>(bigint_key_distance(admitted.lower, admitted.upper)) + 1;
    const auto owner = cursor.registered_epoch();
    if ((!allow_consolidated && cursor.consolidated_rows() != 0) ||
        source_width > storage::paged::kMaxInlineBigintRowColumns ||
        width > PagedJoinRangeCache::kMaxProjections ||
        projection_width > PagedJoinRangeCache::kMaxProjections ||
        keys > PagedJoinRangeCache::kMaxValues / width || name.size() > PagedJoinRangeCache::kMaxNameBytes ||
        owner.lock().get() != &epoch) {
        return std::nullopt;
    }
    PagedJoinRange retained{epoch.anchor(),
                            epoch.roots().catalog,
                            name,
                            range.column,
                            bounds.lower,
                            bounds.upper,
                            range.lower_inclusive,
                            range.upper_inclusive,
                            {},
                            0,
                            {},
                            owner};
    if (requested.empty()) {
        retained.projections.resize(width);
        std::iota(retained.projections.begin(), retained.projections.end(), std::size_t{0});
        retained.values.reserve(keys * width);
    } else {
        retained.projections.assign(requested.begin(), requested.end());
    }
    return retained;
} catch (const std::bad_alloc&) {

    return std::nullopt;
}

/// Copy the complete selected cells only after exact construction and independent work admission.
[[nodiscard]] bool transfer_constructed_join_range(const PagedTableCursor& cursor,
                                                   const PagedTableCursor::DenseBigintRange& range,
                                                   PagedTableCursor::ConstructedRange window,
                                                   std::span<const SelectProjection> projections,
                                                   std::size_t& work, PagedJoinRows& destination,
                                                   PagedJoinRange& retained) {
    const WorkRange matches{0, window.end - window.begin};
    if (!DirectWindowPlan::admit(matches, matches, projections.size(), 0,
                                 independent_range_work(window.live, matches.end), work)) {
        return false;
    }
    std::array<std::size_t, PagedJoinRangeCache::kMaxProjections> lane_slots{};
    const auto output_lanes = std::span{lane_slots}.first(projections.size());
    if (!map_retained_join_lanes(retained.projections, projections, output_lanes)) {
        return false;
    }
    auto selected = cursor.read_constructed_range(range, window, retained.projections);
    if (!selected || selected->size() != matches.end || selected->width != retained.projections.size()) {
        return false;
    }
    retained.live = window.live;
    retained.values = std::move(selected->cells);
    return replay_retained_join_rows(retained.values, retained.projections.size(), window.live, matches,
                                     output_lanes, work, destination);
}

/// Validate the same inline carriers and retain complete cells only for a matching monotone range.
[[nodiscard]] bool collect_complete_join_range(PagedJoinSources& sources, PagedTableCursor& cursor,
                                               const PagedTableCursor::DenseBigintRange& range,
                                               PagedJoinRange& retained,
                                               std::invocable<std::span<std::int64_t>> auto&& read) {
    using Step = PagedTableCursor::DenseBigintStep;
    std::array<std::int64_t, storage::paged::kMaxInlineBigintRowColumns> scratch{};
    const auto cells = std::span{scratch}.first(retained.projections.size());
    const auto primary = std::ranges::lower_bound(retained.projections, range.column);
    assert(primary != retained.projections.end() && *primary == range.column);
    const auto key_slot = static_cast<std::size_t>(primary - retained.projections.begin());
    try {
        const auto count = static_cast<std::size_t>(bigint_key_distance(range.lower, range.upper)) + 1;
        retained.values.reserve(count * cells.size());
    } catch (const std::bad_alloc&) {
        return false;
    }
    std::int64_t previous = 0;
    const auto consolidated = cursor.consolidated_rows();
    for (;;) {
        const auto step = checked_result(read(cells));
        if (step == Step::end) {
            return true;
        }
        const auto key = cells[key_slot];
        if ((retained.live != 0 && key <= previous) || (consolidated != 0 && retained.live == consolidated)) {
            return false;
        }
        previous = key;
        ++retained.live;
        if (step == Step::selected) {
            assert(cells.size() <= retained.values.capacity() - retained.values.size());
            retained.values.insert(retained.values.end(), cells.begin(), cells.end());
        }
        sources.finish_step();
    }
}

/// Verify an eligible independent range on projected page lanes and transfer only its retained rows.
bool try_projected_join_range(const PreparedQuery& plan, SubqueryScope& query,
                              std::optional<PagedJoinRows>& destination_owner) {
    assert(destination_owner && destination_owner->size() == 0);
    auto& destination = *destination_owner;
    const auto& prepared = plan.prepared;
    const auto& statement = plan.statement();
    const auto& table = *plan.table;
    if ((plan.from && !plan.from->base) || prepared.group_query || prepared.existence || statement.distinct ||
        !prepared.group_indices.empty() || !prepared.sort_keys.empty() || !prepared.ranking.slots.empty() ||
        prepared.offset != 0 || prepared.remaining ||
        !std::ranges::all_of(table.columns, ColumnSegment::stores_dense_bigints)) {
        return false;
    }
    const auto range = bind_select_range(table, statement.where, query.parameters);
    const auto* bounds = range ? std::get_if<RangeEndpoints<std::int64_t>>(&range->endpoints) : nullptr;
    if (!bounds || !table.columns[range->column].primary_key ||
        std::ranges::any_of(prepared.projections, &SelectProjection::expression)) {
        return false;
    }
    const auto& name = plan.from ? plan.from->source.table : plan.original.table;
    if (query.paged_join->overrides(name)) {
        return false;
    }
    const auto width = prepared.projections.size();
    const auto& epoch = query.paged_join->epoch();
    auto& cache = query.paged_join->ranges();
    if (width <= PagedJoinRangeCache::kMaxProjections) {
        std::array<std::size_t, PagedJoinRangeCache::kMaxProjections> lanes{};
        const auto output_lanes = std::span{lanes}.first(width);
        for (const auto& entry : cache.entries) {
            if (entry && query.paged_join->owns_epoch(entry->epoch) && entry->anchor == epoch.anchor() &&
                entry->catalog == epoch.roots().catalog && entry->table == name &&
                entry->primary == range->column && entry->lower == bounds->lower &&
                entry->upper == bounds->upper && entry->lower_inclusive == range->lower_inclusive &&
                entry->upper_inclusive == range->upper_inclusive &&
                map_retained_join_lanes(entry->projections, prepared.projections, output_lanes)) {
                const auto retained_width = entry->projections.size();
                return replay_retained_join_rows(entry->values, retained_width, entry->live,
                                                 {0, entry->values.size() / retained_width}, output_lanes,
                                                 query.work, destination);
            }
        }
    }
    if (reuse_monotone_join_range(*query.paged_join, name, *range, *bounds, prepared.projections, query.work,
                                  destination)) {
        return true;
    }
    constexpr auto projection_mode = PagedTableCursor::BigintProjection::include_row_records;
    const auto* source = query.paged_join->projected_source(name);
    if (!source || !source->supports_projected_bigints(projection_mode) ||
        !source->schema().primary_key_columns.empty()) {
        return false;
    }
    std::vector<std::size_t> lanes{range->column};
    lanes.reserve(prepared.projections.size() + 1);
    for (const auto& projection : prepared.projections) {
        lanes.push_back(projection.column);
    }
    std::ranges::sort(lanes);
    lanes.erase(std::ranges::unique(lanes).begin(), lanes.end());
    const auto narrow =
        bounded_dense_bigint_range(range->column, *bounds, range->lower_inclusive, range->upper_inclusive);
    const auto transfer = [&](const PagedTableCursor& cursor, PagedTableCursor::ConstructedRange window) {
        assert(narrow);
        std::array<std::size_t, storage::paged::kMaxInlineBigintRowColumns> complete{};
        std::span<const std::size_t> requested = lanes;
        // Inline row bytes already validate the whole carrier. Reuse its complete proof
        // when available, retaining the original cross-projection row cache.
        if (cursor.consolidated_rows() == 0 && cursor.schema().columns.size() <= complete.size() &&
            cursor.constructed_range(*narrow) == window) {
            const auto ordinals = std::span{complete}.first(cursor.schema().columns.size());
            std::iota(ordinals.begin(), ordinals.end(), std::size_t{0});
            requested = ordinals;
        }
        auto retained = prepare_complete_join_range(cursor, name, epoch, *range, *bounds, *narrow, width,
                                                    requested, true);
        if (!retained || !transfer_constructed_join_range(cursor, *narrow, window, prepared.projections,
                                                          query.work, destination, *retained)) {
            return false;
        }
        cache.entries[cache.next].emplace(std::move(*retained));
        cache.next = (cache.next + 1) % PagedJoinRangeCache::kMaxEntries;
        return true;
    };
    const auto construction = narrow ? source->constructed_range(*narrow, lanes) : std::nullopt;
    if (construction && transfer(*source, *construction)) {
        return true;
    }
    auto cursor = query.paged_join->open_projected_operand(name);
    if (!cursor || !cursor->supports_projected_bigints(projection_mode) ||
        !cursor->schema().primary_key_columns.empty()) {
        return false;
    }
    if (narrow) {
        if (!construction) {
            if (const auto fresh = cursor->constructed_range(*narrow, lanes);
                fresh && transfer(*cursor, *fresh)) {
                return true;
            }
        }
        auto retained = prepare_complete_join_range(*cursor, name, epoch, *range, *bounds, *narrow, width, {},
                                                    lanes.size() == cursor->schema().columns.size());
        bool projected_range = false;
        if (!retained && cursor->schema().columns.size() <= PagedTableCursor::kMaxDenseRangeColumns) {
            retained = prepare_complete_join_range(*cursor, name, epoch, *range, *bounds, *narrow, width,
                                                   lanes, true);
            projected_range = retained.has_value();
        }
        if (retained) {
            std::array<std::size_t, PagedJoinRangeCache::kMaxProjections> lane_slots{};
            const auto output_lanes = std::span{lane_slots}.first(width);
            if (!map_retained_join_lanes(retained->projections, prepared.projections, output_lanes)) {
                return false;
            }
            if (projected_range) {
                if (auto admitted = cursor->prepare_projected_bigints(lanes, projection_mode); !admitted) {
                    throw ExecutionFailure{std::move(admitted.error())};
                }
                if (auto admitted = cursor->prepare_projected_dense_range(*narrow); !admitted) {
                    throw ExecutionFailure{std::move(admitted.error())};
                }
            }
            const auto collected =
                projected_range
                    ? collect_complete_join_range(*query.paged_join, *cursor, *narrow, *retained,
                                                  [&](std::span<std::int64_t> cells) {
                                                      return cursor->next_projected_dense_range(cells);
                                                  })
                    : collect_complete_join_range(*query.paged_join, *cursor, *narrow, *retained,
                                                  [&](std::span<std::int64_t> cells) {
                                                      return cursor->next_dense_bigints(cells, *narrow);
                                                  });
            if (!collected ||
                !replay_retained_join_rows(retained->values, retained->projections.size(), retained->live,
                                           {0, retained->values.size() / retained->projections.size()},
                                           output_lanes, query.work, destination)) {
                return false;
            }
            cache.entries[cache.next].emplace(std::move(*retained));
            cache.next = (cache.next + 1) % PagedJoinRangeCache::kMaxEntries;
            return true;
        }
    }
    if (auto admitted = cursor->prepare_projected_bigints(lanes, projection_mode); !admitted) {
        throw ExecutionFailure{std::move(admitted.error())};
    }
    const auto lane_for = [&](std::size_t ordinal) {
        return static_cast<std::size_t>(std::ranges::lower_bound(lanes, ordinal) - lanes.begin());
    };
    const auto key_lane = lane_for(range->column);
    std::vector<std::size_t> output_lanes;
    output_lanes.reserve(prepared.projections.size());
    for (const auto& projection : prepared.projections) {
        output_lanes.push_back(lane_for(projection.column));
    }
    const auto limit = std::min(kMaxQueryRows, kMaxQueryCells / width);
    const auto consolidated = cursor->consolidated_rows();
    const bool dense = destination.stores_dense_rows();
    PagedJoinRows candidates{width,         kMaxQueryBytes,
                             kMaxQueryRows, &query.paged_join->resident_budget(),
                             std::nullopt,  0,
                             nullptr,       PagedJoinRows::Access::indexed,
                             dense};
    std::vector<std::int64_t> projected(dense ? width : 0);
    std::size_t live = 0;
    std::optional<std::int64_t> previous;
    const auto accept = [&](std::int64_t key, bool selected,
                            const std::invocable<std::size_t> auto& read_cell) {
        ++live;
        if ((previous && key <= *previous) || (consolidated != 0 && live > consolidated)) {
            return false;
        }
        previous = key;
        if (!selected) {
            return true;
        }
        if (candidates.size() == limit) {
            return false;
        }
        if (dense) {
            std::ranges::transform(output_lanes, projected.begin(), read_cell);
            candidates.append_dense(std::span<const std::int64_t>{projected});
        } else {
            Row row;
            row.values.reserve(width);
            for (const auto lane : output_lanes) {
                row.values.emplace_back(read_cell(lane));
            }
            candidates.append(std::move(row));
        }
        return true;
    };
    const auto normalized =
        normalized_dense_bigint_range(range->column, *bounds, range->lower_inclusive, range->upper_inclusive);
    if (normalized && cursor->schema().columns.size() <= PagedTableCursor::kMaxDenseRangeColumns) {
        if (auto admitted = cursor->prepare_projected_dense_range(*normalized); !admitted) {
            throw ExecutionFailure{std::move(admitted.error())};
        }
        std::array<std::int64_t, PagedTableCursor::kMaxDenseRangeColumns> scratch{};
        const auto cells = std::span{scratch}.first(lanes.size());
        const auto read_cell = [&](std::size_t lane) { return cells[lane]; };
        for (;;) {
            const auto next = checked_result(cursor->next_projected_dense_range(cells));
            if (next == PagedTableCursor::DenseBigintStep::end) {
                break;
            }
            if (!accept(cells[key_lane], next == PagedTableCursor::DenseBigintStep::selected, read_cell)) {
                return false;
            }
            query.paged_join->finish_step();
        }
    } else {
        cursor->observe_projected_bigint_order(range->column);
        Row scratch;
        const auto read_cell = [&](std::size_t lane) { return std::get<std::int64_t>(scratch.values[lane]); };
        while (checked_result(cursor->next_projected_bigints_into(scratch))) {
            const auto key = read_cell(key_lane);
            if (!accept(key, range->matches_bigint(key, *bounds), read_cell)) {
                return false;
            }
            query.paged_join->finish_step();
        }
    }
    if (!charge_projected_join_range(live, candidates.size(), width, query.work)) {
        return false;
    }
    std::optional<PagedJoinRange> retained;
    const auto owner = cursor->registered_epoch();
    if (!owner.expired() && candidates.size() <= PagedJoinRangeCache::kMaxRows &&
        width <= PagedJoinRangeCache::kMaxProjections &&
        candidates.size() <= PagedJoinRangeCache::kMaxValues / width &&
        name.size() <= PagedJoinRangeCache::kMaxNameBytes) {
        try {
            retained.emplace(PagedJoinRange{epoch.anchor(),
                                            epoch.roots().catalog,
                                            name,
                                            range->column,
                                            bounds->lower,
                                            bounds->upper,
                                            range->lower_inclusive,
                                            range->upper_inclusive,
                                            {},
                                            live,
                                            {},
                                            owner});
            retained->projections.reserve(width);
            for (const auto& projection : prepared.projections) {
                retained->projections.push_back(projection.column);
            }
            retained->values.resize(candidates.size() * width);
        } catch (const std::bad_alloc&) {
            // Optional reuse does not change ordinary result admission.
            retained.reset();
        }
    }
    if (retained) {
        for (std::size_t ordinal = 0; ordinal < candidates.size(); ++ordinal) {
            candidates.copy_bigints(ordinal, std::span{retained->values}.subspan(ordinal * width, width));
        }
    }
    // The independently prepared destination has no borrower until this operand returns.
    static_assert(std::is_nothrow_move_constructible_v<PagedJoinRows>);
    destination_owner.emplace(std::move(candidates));
    if (retained) {
        static_assert(std::is_nothrow_move_constructible_v<PagedJoinRange>);
        cache.entries[cache.next].emplace(std::move(*retained));
        cache.next = (cache.next + 1) % PagedJoinRangeCache::kMaxEntries;
    }
    return true;
}

constexpr std::size_t kRankedDenseRangeRows = 128;

/// Propose a short inclusive interval without overflowing either signed endpoint.
[[nodiscard]] std::optional<PagedTableCursor::DenseBigintRange>
ranked_dense_range(BoundBigintWhere where) noexcept {
    constexpr auto distance = static_cast<std::int64_t>(kRankedDenseRangeRows - 1);
    constexpr auto lowest = std::numeric_limits<std::int64_t>::min();
    constexpr auto highest = std::numeric_limits<std::int64_t>::max();
    switch (where.match) {
    case BigintMatch::equal:
        return PagedTableCursor::DenseBigintRange{where.column, where.key, where.key};
    case BigintMatch::less:
        if (where.key == lowest) {
            return std::nullopt;
        }
        --where.key;
        [[fallthrough]];
    case BigintMatch::at_most:
        return PagedTableCursor::DenseBigintRange{
            where.column, std::max(where.key, lowest + distance) - distance, where.key};
    case BigintMatch::greater:
        if (where.key == highest) {
            return std::nullopt;
        }
        ++where.key;
        [[fallthrough]];
    case BigintMatch::at_least:
        return PagedTableCursor::DenseBigintRange{where.column, where.key,
                                                  std::min(where.key, highest - distance) + distance};
    default:
        return std::nullopt;
    }
}

/// Check every source row when no direct extent was admitted, retaining only an exact short subsequence.
[[nodiscard]] std::optional<std::size_t>
scan_ranked_dense_input(PagedJoinSources& sources, const std::string& name, const PagedTableCursor& source,
                        const BoundBigintWhere& where, const PagedTableCursor::DenseBigintRange& range,
                        std::size_t work, std::optional<PagedJoinRows>& destination) {
    constexpr auto mode = PagedTableCursor::BigintProjection::include_row_records;
    constexpr std::size_t max_width = 32;
    const auto width = source.schema().columns.size();
    const auto high_water = source.row_id_high_water();
    if (!source.supports_projected_bigints(mode) || !source.schema().primary_key_columns.empty() ||
        source.indexed_primary_column() != range.column || width == 0 || width > max_width ||
        high_water < 4 * kRankedDenseRangeRows || high_water > kMaxRows || high_water > kMaxCells / width ||
        high_water > work / where.work() ||
        (source.consolidated_rows() != 0 && source.consolidated_rows() != high_water)) {
        return std::nullopt;
    }
    auto cursor = sources.open_projected_operand(name);
    if (!cursor) {
        return std::nullopt;
    }
    destination.emplace(width, kMaxCatalogBytes, kRankedDenseRangeRows, &sources.resident_budget());
    std::array<std::int64_t, max_width> scratch{};
    const auto cells = std::span{scratch}.first(width);
    const auto relation = static_cast<OrderRelation>(where.match);
    std::size_t live = 0;
    using Step = PagedTableCursor::DenseBigintStep;
    for (;;) {
        const auto step = cursor->next_dense_bigints(cells, range);
        if (!step) {
            return std::nullopt;
        }
        if (*step == Step::end) {
            return live;
        }
        ++live;
        const bool matches = accepts_order(relation, cells[range.column] <=> where.key);
        if (matches != (*step == Step::selected)) {
            return std::nullopt;
        }
        if (matches) {
            if (destination->size() == kRankedDenseRangeRows) {
                return std::nullopt;
            }
            Row row;
            row.values.reserve(width);
            for (const auto cell : cells) {
                row.values.emplace_back(cell);
            }
            destination->append(std::move(row));
        }
        sources.finish_step();
    }
}

/// Acquire a complete selected subsequence before the ordinary ranking and projection phases.
[[nodiscard]] bool try_ranked_dense_input(const PreparedQuery& plan, SubqueryScope& query,
                                          const std::string& name,
                                          std::optional<PagedJoinRows>& destination) {
    const auto& prepared = plan.prepared;
    if (prepared.ranking.slots.empty() || prepared.group_query || !prepared.group_indices.empty() ||
        prepared.existence || !plan.captures.empty() || !query.entries.empty() ||
        query.parameter_count != query.parameters.size()) {
        return false;
    }
    const auto where = bind_bigint_where(*plan.table, plan.statement().where, query.parameters);
    if (!where) {
        return false;
    }
    const auto range = ranked_dense_range(*where);
    const auto* cursor = query.paged_join->projected_source(name);
    if (!range || !cursor) {
        return false;
    }
    const auto window = cursor->constructed_range(*range);
    std::size_t live = 0;
    try {
        if (window) {
            if (window->live > query.work / where->work()) {
                return false;
            }
            const auto count = window->end - window->begin;
            if (where->match != BigintMatch::equal) {
                const bool prefix = where->match == BigintMatch::less || where->match == BigintMatch::at_most;
                if (count == 0 || (prefix ? window->begin != 0 : window->end != window->live)) {
                    return false;
                }
            }
            auto selected = cursor->read_constructed_range(*range, *window);
            if (!selected || selected->size() != count) {
                return false;
            }
            destination.emplace(plan.table->columns.size(), kMaxCatalogBytes, count,
                                &query.paged_join->resident_budget(), std::nullopt, 0, nullptr,
                                PagedJoinRows::Access::indexed, true);
            for (std::size_t row = 0; row < count; ++row) {
                destination->append_dense(selected->row(row));
            }
            live = window->live;
        } else {
            const auto scanned = scan_ranked_dense_input(*query.paged_join, name, *cursor, *where, *range,
                                                         query.work, destination);
            if (!scanned) {
                destination.reset();
                return false;
            }
            live = *scanned;
        }
    } catch (const std::bad_alloc&) {
        destination.reset();
        return false;
    } catch (const ExecutionFailure& failure) {
        // A cooperative exit is terminal even during a speculative range scan.
        if (failure.error.code == ErrorCode::indeterminate || failure.error.code == ErrorCode::cancelled ||
            failure.error.code == ErrorCode::timed_out) {
            throw;
        }
        destination.reset();
        return false;
    }
    const auto count = destination->size();
    assert(!prepared.ranking.values.empty());
    if (live > query.work / where->work() || count > kMaxQueryRows ||
        count > kMaxQueryCells / prepared.ranking.values.size()) {
        destination.reset();
        return false;
    }
    // All omitted comparisons are total on the checked extent. The original filter still visits
    // every selected row, and its complete debit and window admission have already been proved.
    consume_bigint_predicate_work(query.work, live - count, *where);
    return true;
}

/// Evaluate a prepared block without rebinding SQL, catalog names or column types.
QueryResult execute_query(PreparedQuery& plan, SubqueryScope& query, const CorrelationRow* rows,
                          bool independent_join_operand, PagedJoinRows* destination) {
    const ActiveCorrelation active(plan.prepared.bindings, rows);
    std::optional<PagedJoinRows> paged_input;
    std::optional<PrivateJoinRows> private_input;
    if (!query.paged_join && plan.from && !plan.from->base) {
        private_input.emplace(plan.from->local.delta);
    }
    const auto fill = [&]() -> JoinSelectInput {
        if (query.paged_join) {
            if (!plan.from || plan.from->base) {
                const auto& name = plan.from ? plan.from->source.table : plan.original.table;
                if (counts_query_without_rows(plan.statement(), plan.prepared)) {
                    return {.cardinality = query.paged_join->count(name)};
                }
                if (!rows && try_ranked_dense_input(plan, query, name, paged_input)) {
                    return {.rows = &*paged_input};
                }
                return {.rows = &query.paged_join->materialize(name)};
            }
            if (counts_join_without_rows(plan)) {
                std::size_t cardinality = 0;
                materialize_paged_join(*plan.from, query, rows, nullptr, &cardinality);
                return {.cardinality = cardinality};
            }
            return {.rows = &paged_join_operand(*plan.from, query, rows, paged_input,
                                                rows ? std::nullopt : terminal_pair_fold(plan))};
        }
        if (!plan.from) {
            return {};
        }
        if (counts_join_without_rows(plan)) {
            std::size_t cardinality = 0;
            materialize_relation(*plan.from, query, rows, &cardinality);
            return {.cardinality = cardinality};
        }
        materialize_relation(*plan.from, query, rows);
        return {};
    };
    const bool published_input = query.published_file && (!plan.from || plan.from->base);
    const bool ordered_join_input = independent_join_operand && (!plan.from || plan.from->base);
    return execute_select(plan.statement(), *plan.table, query.parameters, plan.prepared, nullptr, nullptr,
                          published_input, &query.work, fill, ordered_join_input, destination);
}

/// Describe only decisions already made by the binder. Input rows and runtime guards stay untouched.
class SelectExplanation {
  public:
    [[nodiscard]] static QueryResult describe(const PreparedSelect& prepared, std::size_t bound,
                                              std::size_t supplied, const PreparedQuery* plan = nullptr,
                                              bool paged = false,
                                              std::string_view access = "access guarded") {
        if (bound != supplied) {
            fail("SQL parameter count mismatch");
        }
        SelectExplanation output;
        output.block(prepared, plan, kNoRow, paged, access);
        return std::move(output.result_);
    }

    [[nodiscard]] static QueryResult describe_union(const PreparedQuery& first, const PreparedQuery& second,
                                                    bool paged) {
        SelectExplanation output;
        const auto parent = output.emit(kNoRow, "UNION ALL", 0, "append");
        output.block(first.prepared, &first, parent, paged);
        output.block(second.prepared, &second, parent, paged);
        return std::move(output.result_);
    }

  private:
    QueryResult result_{.columns = {"step", "parent", "operator", "keys", "detail"}};
    std::size_t bytes_ = 0;

    [[nodiscard]] std::size_t emit(std::size_t parent, std::string_view operation, std::size_t keys,
                                   std::string_view detail) {
        static_assert(std::in_range<std::int64_t>(kMaxQueryRows));
        static_assert(std::in_range<std::int64_t>(kMaxColumns));
        const auto step = result_.rows.size();
        admit_select_row(step, result_.columns.size());
        assert((parent == kNoRow || parent < step) && keys <= kMaxColumns);
        Row row;
        row.values.reserve(result_.columns.size());
        row.values.emplace_back(static_cast<std::int64_t>(step));
        if (parent == kNoRow) {
            row.values.emplace_back(std::monostate{});
        } else {
            row.values.emplace_back(static_cast<std::int64_t>(parent));
        }
        row.values.emplace_back(std::string{operation});
        row.values.emplace_back(static_cast<std::int64_t>(keys));
        row.values.emplace_back(std::string{detail});
        for (const auto& cell : row.values) {
            account_select_cell(cell, kMaxQueryBytes, bytes_);
        }
        result_.rows.push_back(std::move(row));
        return step;
    }

    void block(const PreparedSelect& prepared, const PreparedQuery* plan, std::size_t parent, bool paged,
               std::string_view access = "access guarded") {
        std::string_view detail = "runtime guarded";
        if (prepared.remaining == std::uint64_t{0}) {
            detail = "empty";
        } else if (plan) {
            if (counts_join_without_rows(*plan) || (paged && (!plan->from || plan->from->base) &&
                                                    counts_query_without_rows(plan->statement(), prepared))) {
                detail = "cardinality only";
            } else if (paged && terminal_pair_fold(*plan)) {
                detail = "guarded pair fold";
            }
        }
        const auto step = emit(parent, "SELECT", 0, detail);
        if (plan && plan->from) {
            relation(*plan->from, step, paged);
        } else {
            static_cast<void>(emit(step, "TABLE", 0, access));
        }
    }

    [[nodiscard]] static std::string_view join_name(sql::Join::Kind kind) {
        using Kind = sql::Join::Kind;
        switch (kind) {
        case Kind::inner:
            return "INNER JOIN";
        case Kind::left:
            return "LEFT JOIN";
        case Kind::right:
            return "RIGHT JOIN";
        case Kind::full:
            return "FULL JOIN";
        case Kind::cross:
            return "CROSS JOIN";
        }
        fail("invalid bound JOIN kind", ErrorCode::execution);
    }

    void relation(const RelationPlan& stage, std::size_t parent, bool paged) {
        if (stage.base) {
            static_cast<void>(emit(parent, "TABLE", 0, "access guarded"));
            return;
        }
        if (stage.derived) {
            const auto step =
                emit(parent, "DERIVED", 0, stage.dependencies.empty() ? "independent" : "correlated");
            block(stage.derived->prepared, stage.derived.get(), step, paged);
            return;
        }
        auto keys = stage.keys.size();
        std::string_view detail;
        if (stage.dependent_right) {
            detail = "dependent right";
        } else if (!stage.keys.empty()) {
            detail = "ordered keys";
        } else if (stage.conjunction) {
            const bool range = stage.conjunction->range_residual.has_value();
            keys = stage.conjunction->size - static_cast<std::size_t>(range);
            detail =
                range ? "guarded equality plus range, fallback pairs" : "guarded equality, fallback pairs";
        } else {
            detail = stage.condition ? "predicate pairs" : "product";
        }
        const auto step = emit(parent, join_name(stage.source.join.kind), keys, detail);
        relation(*stage.left, step, paged);
        relation(*stage.right, step, paged);
    }
};

/// Bind syntax at its ordinary description point and keep the plan for a later demand.
void describe_paged_subquery(const sql::Select& statement, SubqueryEntry& entry, SubqueryScope& scope) {
    auto plan = prepare_query(statement, scope, nullptr, &entry.description);
    if (!entry.description.exists && entry.description.width != 1) {
        fail("scalar and membership subqueries require exactly one result column");
    }
    entry.paged_query = std::move(plan);
}

/// Keep complete expression results private and sort membership ordinals through the ordinary comparison.
void demand_paged_subquery(SubqueryEntry& entry, SubqueryScope& scope) {
    auto plan = std::move(entry.paged_query);
    const auto& description = entry.description;
    const bool unit = description.exists && (!plan->statement().distinct || plan->prepared.offset == 0);
    auto rows = std::make_unique<PagedJoinRows>(unit ? 0 : description.width, kMaxQueryBytes, kMaxQueryRows,
                                                &scope.paged_join->resident_budget());
    static_cast<void>(execute_query(*plan, scope, nullptr, false, rows.get()));
    if (description.scalar && rows->size() > 1) {
        fail("scalar subquery returned more than one row", ErrorCode::execution);
    }
    if (description.exists) {
        entry.rows.emplace(static_cast<std::size_t>(rows->size() != 0));
        return;
    }

    Value scratch;
    admit_retained_subquery(rows->size(), scope,
                            [&](std::size_t row) -> const Value& { return rows->value(row, 0, scratch); });
    if (!description.scalar) {
        consume_work(scope.work, rows->size());
        static_assert(std::in_range<std::int64_t>(kMaxQueryRows));
        const auto collect = [&](const auto& admit) {
            for (std::size_t ordinal = 0; ordinal < rows->size(); ++ordinal) {
                if (std::holds_alternative<std::monostate>(rows->value(ordinal, 0, scratch))) {
                    entry.has_null = true;
                } else {
                    admit(ordinal);
                }
            }
        };
        const auto before = [&](std::size_t first, std::size_t second) {
            consume_work(scope.work, 1);
            Value first_scratch;
            Value second_scratch;
            const auto& lhs = rows->value(first, 0, first_scratch);
            const auto& rhs = rows->value(second, 0, second_scratch);
            return compare_expression_operands(lhs, rhs, &scope.work) < 0;
        };
        if (rows->size() > PagedSqlCells::kResidentEntries && platform::has_qualified_comparison_work()) {
            auto& cells = entry.paged_coordinates.emplace(checked_result(PagedSqlCells::open(rows->size())));
            const auto store = [&](std::size_t position, std::size_t ordinal) {
                if (auto written = cells.write(position, static_cast<std::int64_t>(ordinal)); !written) {
                    throw ExecutionFailure{std::move(written.error())};
                }
            };
            const auto load = [&](std::size_t position) {
                const auto ordinal = checked_result(cells.read(position));
                if (ordinal < 0 || static_cast<std::uint64_t>(ordinal) >= rows->size()) {
                    fail("private membership sort ordinal differs from its operand", ErrorCode::corruption);
                }
                return static_cast<std::size_t>(ordinal);
            };
            collect([&](std::size_t ordinal) { store(entry.paged_coordinate_count++, ordinal); });
            auto coordinates = paged_row_ordinal_range(entry.paged_coordinate_count, load, store);
            std::ranges::sort(coordinates, before);
        } else {
            entry.paged_order.reserve(rows->size());
            collect([&](std::size_t ordinal) {
                // Keep the ordinary Row sort record for unqualified comparison implementations.
                entry.paged_order.push_back(Row{{static_cast<std::int64_t>(ordinal)}});
            });
            std::ranges::sort(entry.paged_order, [&](const Row& left, const Row& right) {
                return before(static_cast<std::size_t>(std::get<std::int64_t>(left.values.front())),
                              static_cast<std::size_t>(std::get<std::int64_t>(right.values.front())));
            });
        }
    }
    entry.paged_rows = std::move(rows);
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

/// Acquire one operand in its original evaluation position and keep its existing row layout.
[[nodiscard]] JoinOperand materialize_join_operand(RelationPlan& operand, SubqueryScope& query,
                                                   const CorrelationRow* rows,
                                                   std::size_t direct_row_limit = DeltaRows::kRowsPerBlock) {
    if (operand.base) {
        return JoinOperand{std::cref(*operand.base)};
    }
    if (operand.derived) {
        auto result = execute_query(*operand.derived, query, rows, !rows && !operand.source.lateral);
        if (result.rows.size() <= direct_row_limit) {
            return JoinOperand{std::move(result.rows)};
        }
        return JoinOperand{operand.local.delta,
                           [&] { operand.local.delta = DeltaRows(std::move(result.rows)); }};
    }
    return JoinOperand{operand.local.delta, [&] { materialize_relation(operand, query, rows); }};
}

/// Demand the right row bag in left encounter order, with one active row per invocation.
void build_dependent_join(RelationPlan& stage, const InputRows& first, SubqueryScope& query,
                          const CorrelationRow* rows, PagedJoinRows* destination) {
    const auto& left = stage.left->table();
    const auto& right = stage.right->table();
    const auto first_count = checked_result(core::checked_add(first.base_size(), first.delta_size()));
    const auto width = stage.local.columns.size();
    if (first_count > kMaxRows || width == 0) {
        fail("JOIN input exceeds row or column limit", ErrorCode::limit);
    }
    const auto row_limit = std::min(kMaxQueryRows, kMaxQueryCells / width);
    JoinOutput output{stage,      left.columns.size() + right.columns.size(),
                      row_limit,  query.work,
                      nullptr,    kMaxQueryBytes,
                      destination};
    const bool preserve_left = stage.source.join.kind == sql::Join::Kind::left;
    if (stage.right->derived) {
        stage.right->derived->prepared.estimated_invocations = first_count;
    }
    for (std::size_t row = 0; row < first_count; ++row) {
        consume_work(query.work, 1);
        const CorrelationRow supplied{stage.left.get(), first, row, rows};
        const ActiveCorrelation active(stage.bindings, &supplied);
        const auto match = [&](const InputRows& second) {
            const auto second_count =
                checked_result(core::checked_add(second.base_size(), second.delta_size()));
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
                finish_join_step(query);
            }
            if (preserve_left && !matched) {
                pair.right_row = kNoRow;
                output.emit(pair);
            }
            if (second_count == 0) {
                finish_join_step(query);
            }
        };
        if (query.paged_join) {
            std::optional<PagedJoinRows> right_owner;
            match(InputRows{paged_join_operand(*stage.right, query, &supplied, right_owner)});
        } else {
            const auto operand = materialize_join_operand(*stage.right, query, &supplied, kMaxQueryRows);
            match(operand.borrow());
        }
    }
}

/// Evaluate required children under scoped owners before settling the current relation.
void materialize_relation(RelationPlan& plan, SubqueryScope& query, const CorrelationRow* rows,
                          std::size_t* cardinality) {
    using Kind = sql::TableReference::Kind;
    assert(!cardinality ||
           (plan.source.kind == Kind::joined && !plan.dependent_right && plan.local.delta.stores_bigints()));
    if (plan.source.kind == Kind::derived) {
        plan.local.delta = DeltaRows(execute_query(*plan.derived, query, rows).rows);
    } else if (plan.source.kind == Kind::joined) {
        const ActiveCorrelation active(plan.bindings, rows);
        const auto left = materialize_join_operand(*plan.left, query, rows);
        const auto first = left.borrow();
        if (plan.dependent_right) {
            build_dependent_join(plan, first, query, rows);
        } else {
            const auto right = materialize_join_operand(*plan.right, query, rows);
            const auto second = right.borrow();
            build_join_stage(plan, first, second, query, cardinality);
        }
    }
}

/// Bind source scopes against the same snapshot used for every nested and outer SELECT.
QueryResult select_from_catalog(const sql::Select& statement, const CatalogState& state,
                                std::span<const Value> parameters, std::size_t& parameter_count,
                                DatabaseState* materialization_workers = nullptr,
                                DatabaseState* scan_workers = nullptr, bool published_file = false,
                                SubqueryScope* subqueries = nullptr,
                                SubqueryDescription* description = nullptr,
                                std::size_t* shared_work = nullptr) {
    if (!statement.from) {
        const auto& table = find_table(state, statement.table);
        return select(statement, table, parameters, parameter_count, materialization_workers, scan_workers,
                      published_file, subqueries, description, shared_work);
    }
    assert(subqueries != nullptr);
    auto plan = prepare_query(statement, *subqueries, nullptr, description);
    auto result =
        description && description->describe ? QueryResult{} : execute_query(*plan, *subqueries, nullptr);
    result.columns = std::move(plan->prepared.columns);
    return result;
}

/// Check catalog capacity, unique names and column constraints before acquiring a new table.
[[nodiscard]] Table bind_created_table(const sql::CreateTable& statement, std::size_t existing_tables,
                                       bool name_taken) {
    if (name_taken) {
        fail("table already exists", ErrorCode::constraint);
    }
    if (existing_tables >= kMaxTables || statement.columns.empty() ||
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
        fail("multiple PRIMARY KEY declarations", ErrorCode::constraint);
    }
    if (!statement.primary_key_columns.empty() &&
        !valid_composite_primary_key(statement.columns, statement.primary_key_columns)) {
        fail("invalid composite PRIMARY KEY", ErrorCode::constraint);
    }
    Table table;
    table.columns = statement.columns;
    table.storage = statement.storage;
    table.delta = DeltaRows(DeltaRows::format_for_schema(statement.columns));
    table.primary_key_columns = statement.primary_key_columns;
    return table;
}

QueryResult create(CatalogState& state, const sql::CreateTable& statement) {
    auto table = bind_created_table(statement, state.tables.size(), state.tables.contains(statement.table));
    state.tables.emplace(statement.table, std::move(table));
    return {};
}

/// Resolve the destination even when the source query produced no rows.
std::vector<std::size_t> insert_columns(const sql::Insert& statement, const Table& table) {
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
    return indices;
}

void check_insert_degree(std::size_t supplied, std::size_t expected) {
    if (supplied != expected) {
        fail("SELECT count does not match INSERT columns");
    }
}

/// Coerce each admitted row before passing it to the caller. The complete SELECT result
/// outlives every borrowed cell, including a retry through ordinary private staging.
template <typename Append>
    requires std::invocable<Append&, Row&&>
void evaluate_insert_rows(const sql::Insert& statement, const Table& table, std::size_t previous_rows,
                          std::span<const Value> parameters, std::size_t& parameter_count,
                          const QueryResult* selected, Append append) {
    if (static_cast<bool>(statement.query) != (selected != nullptr)) {
        fail("INSERT source differs from its evaluated query", ErrorCode::invalid_argument);
    }
    const auto indices = insert_columns(statement, table);
    const auto count = insert_row_count(statement, selected);
    if (previous_rows > kMaxRows || count > kMaxRows - previous_rows) {
        fail("table exceeds row limit", ErrorCode::limit);
    }
    // The admitted schema has positive width, including for a sparse INSERT.
    const auto cell_row_limit = kMaxCells / table.columns.size();
    if (previous_rows > cell_row_limit || count > cell_row_limit - previous_rows) {
        fail("table exceeds row or cell limit", ErrorCode::limit);
    }
    auto text_budget = kMaxStatementTextBytes;
    std::size_t work_budget = kStatementWorkBudget;
    const auto emit = [&](auto read_cell) {
        Row row;
        row.values.resize(table.columns.size());
        std::vector<std::size_t> omitted_text;
        for (std::size_t index = 0; index < indices.size(); ++index) {
            Value scratch;
            const auto& value = read_cell(index, scratch);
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
    };
    if (selected) {
        check_insert_degree(selected->columns.size(), indices.size());
        for (const auto& source : selected->rows) {
            check_insert_degree(source.values.size(), indices.size());
            emit([&](std::size_t index, Value&) -> const Value& {
                consume_work(work_budget, 1);
                return source.values[index];
            });
        }
        return;
    }
    ExpressionBindings bindings;
    const Evaluation evaluation{nullptr, nullptr, parameters, nullptr, &work_budget, kNoRow, &bindings};
    for (const auto& source : statement.rows) {
        if (source.size() != indices.size()) {
            fail("VALUES count does not match INSERT columns");
        }
        emit([&](std::size_t index, Value& scratch) -> const Value& {
            static_cast<void>(
                bind_expression(source[index], nullptr, parameters, parameter_count, bindings, false));
            return evaluate_operand(source[index], evaluation, 0, scratch);
        });
    }
}

/// Append owned rows to the private delta and validate the resulting table constraints.
QueryResult insert(const sql::Insert& statement, Table& table, std::span<const Value> parameters,
                   std::size_t& parameter_count, const QueryResult* selected) {
    const auto previous_rows = table.delta.size() + (table.base ? table.base->row_count : 0);
    evaluate_insert_rows(statement, table, previous_rows, parameters, parameter_count, selected,
                         [&table](Row&& row) { table.delta.push_back(std::move(row)); });
    table.composite_key_order = validate_rows(table, {table.base.get(), table.delta});
    QueryResult result;
    result.affected_rows = insert_row_count(statement, selected);
    return result;
}

/// Bind the predicate first and resolve unique assignment targets in source order.
template <typename AddTarget>
    requires std::invocable<AddTarget&, std::size_t>
void bind_update(const sql::Update& statement, const Table& table, std::span<const Value> parameters,
                 std::size_t& parameter_count, ExpressionBindings& bindings, AddTarget add_target) {
    bindings.discard_scalar_descriptors();
    bind_predicate(statement.where, table, parameters, parameter_count, bindings);
    std::set<std::size_t> used;
    for (std::size_t slot = 0; slot < statement.assignments.size(); ++slot) {
        const auto& assignment = statement.assignments[slot];
        const auto index = find_column(table, assignment.column);
        if (statement.assignments.size() > 1 && !used.insert(index).second) {
            fail("duplicate UPDATE assignment");
        }
        add_target(index);
        // Reserve the assignment position even for a computed RHS. Only a direct leaf fills it.
        if (slot < bindings.inline_scalar_columns.size()) {
            bindings.inline_scalar_columns[slot] = {};
            bindings.inline_scalar_count = slot;
            bindings.capture_scalar_columns =
                assignment.value && assignment.value->kind == sql::Expression::Kind::column;
        } else {
            bindings.capture_scalar_columns = false;
        }
        static_cast<void>(
            bind_expression(assignment.value, &table, parameters, parameter_count, bindings, false));
    }
    bindings.capture_scalar_columns = false;
}

/// Evaluate and coerce a replacement before reserving its retained text bytes.
Value evaluate_update_value(const sql::Assignment& assignment, std::size_t slot, const Column& column,
                            const Evaluation& context, std::size_t& replacement_text_budget) {
    const auto* source = context.bindings && slot < context.bindings->inline_scalar_columns.size()
                             ? &context.bindings->inline_scalar_columns[slot]
                             : nullptr;
    auto value = coerce(evaluate(assignment.value, context, 0, source), column);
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

/// Count the canonical bytes of one fully typed row under the admitted width and cell bounds.
[[nodiscard]] std::size_t encoded_row_bytes(const Row& row) noexcept {
    std::size_t size = 0;
    for (const auto& cell : row.values) {
        size += encoded_cell_bytes(cell);
    }
    return size;
}

/// Copy the retained boxed columns of one source row into private destinations.
template <typename Retain>
    requires std::predicate<Retain, std::size_t>
void copy_rebuilt_boxed_row(std::span<Value> cells, const InputRows& input, std::size_t ordinal,
                            Retain retain) {
    Value scratch;
    for (std::size_t column = 0; column < cells.size(); ++column) {
        if (retain(column)) {
            cells[column] = input.value(ordinal, column, scratch);
        }
    }
}

/// Copy a borrowed row directly into its unpublished successor block.
void append_rebuilt_row(DeltaRows& successor, const InputRows& input, std::size_t ordinal,
                        std::size_t width) {
    if (successor.stores_bigints()) {
        Value scratch;
        auto cells = successor.append_bigints_row(width);
        for (std::size_t column = 0; column < width; ++column) {
            cells[column] = std::get<std::int64_t>(input.value(ordinal, column, scratch));
        }
    } else {
        copy_rebuilt_boxed_row(successor.append_empty_row(width), input, ordinal,
                               [](std::size_t) noexcept { return true; });
    }
}

constexpr std::size_t kWriteMaskWordRows = std::numeric_limits<std::uint64_t>::digits;
constexpr std::size_t kWriteTestWork = 2;

struct BoundWriteWhere {
    std::size_t column;
    BigintMatch match;
    std::size_t visits;
    const Value* key = nullptr;
    bool matches_null = false;
};

/// Bind only direct leaves after the ordinary SQL binder has checked their arguments.
std::optional<BoundWriteWhere> bind_write_where(const Table& table, const sql::Expr& predicate,
                                                std::span<const Value> parameters) {
    using Kind = sql::Expression::Kind;
    if (!predicate || predicate->children.empty() || !predicate->children.front()) {
        return std::nullopt;
    }
    const auto& left = *predicate->children.front();
    if (predicate->kind == Kind::truth_test && predicate->children.size() == 1 && left.kind == Kind::column) {
        const auto column = find_column(table, left.name);
        const bool negated = predicate->name == "is not";
        if (std::holds_alternative<std::monostate>(predicate->literal)) {
            return BoundWriteWhere{column, negated ? BigintMatch::present : BigintMatch::is_null,
                                   kWriteTestWork};
        }
        return BoundWriteWhere{column, negated ? BigintMatch::unequal : BigintMatch::equal, kWriteTestWork,
                               &predicate->literal, negated};
    }
    if (predicate->kind != Kind::binary || predicate->children.size() != 2) {
        return std::nullopt;
    }
    const auto operands = column_operands(&left, predicate->children.back().get());
    if (!operands) {
        return std::nullopt;
    }
    const auto& [column, constant, reflected] = *operands;
    const auto* key = borrow_constant_operand(constant, parameters);
    if (!key) {
        return std::nullopt;
    }
    const bool key_null = std::holds_alternative<std::monostate>(*key);
    if (!reflected && constant.kind == Kind::literal && key_null &&
        (predicate->name == "is" || predicate->name == "is not")) {
        const auto match = predicate->name == "is" ? BigintMatch::is_null : BigintMatch::present;
        return BoundWriteWhere{find_column(table, column.name), match, kWriteTestWork};
    }
    const bool distinct = predicate->name == "is distinct from";
    const bool not_distinct = predicate->name == "is not distinct from";
    const auto match = bind_bigint_comparison(predicate->name, reflected);
    if (!match && !distinct && !not_distinct) {
        return std::nullopt;
    }
    const auto ordinal = find_column(table, column.name);
    if (key_null) {
        const auto selection = distinct       ? BigintMatch::present
                               : not_distinct ? BigintMatch::is_null
                                              : BigintMatch::never;
        return BoundWriteWhere{ordinal, selection, kComparisonPredicateWork};
    }
    const auto domain = column_type(table.columns[ordinal].type);
    const auto key_type = value_type(*key);
    if (domain != key_type && !(numeric(domain) && numeric(key_type))) {
        return std::nullopt;
    }
    const auto selection = match.value_or(distinct ? BigintMatch::unequal : BigintMatch::equal);
    return BoundWriteWhere{ordinal, selection, kComparisonPredicateWork, key, distinct};
}

/// A joined mask owns one bit per logical row. Zero visits selects ordinary evaluation.
struct PreparedWriteMatches {
    std::vector<std::uint64_t> words{};
    std::size_t visits = 0;
    bool constant = false;
    std::size_t text_column = 0;
    std::size_t text_key_bytes = 0;

    /// Charge the predicate at its original encounter position before any mutation effect.
    [[nodiscard]] bool matches(const sql::Expr& predicate, const Evaluation& context) const {
        if (visits == 0) {
            return selected(predicate, context);
        }
        consume_work(context, visits);
        if (text_key_bytes != 0) {
            // This row is still untouched when the caller reaches its predicate charge.
            Value scratch;
            const auto& cell = context.rows->value(context.row, text_column, scratch);
            if (const auto* text = std::get_if<std::string>(&cell)) {
                consume_work(context, std::min(text->size(), text_key_bytes) / kTextBytesPerWorkUnit);
            }
        }
        if (words.empty()) {
            return constant;
        }
        const auto row = context.row;
        return (words[row / kWriteMaskWordRows] & (std::uint64_t{1} << (row % kWriteMaskWordRows))) != 0;
    }
};

/// Partition complete mask words so workers can write privately without sharing a bit or a row owner.
template <typename Test>
    requires std::is_nothrow_invocable_r_v<bool, const Test&, const Value&>
PreparedWriteMatches mark_write_matches(const InputRows& input, const BoundWriteWhere& where,
                                        std::size_t rows, DatabaseState& workers, const Test& test,
                                        std::size_t text_key_bytes = 0) try {
    const auto count = 1 + (rows - 1) / kWriteMaskWordRows;
    std::vector<std::uint64_t> words(count);
    const auto tasks = try_select_batch(workers, count, [&](std::size_t, WorkRange range) noexcept {
        Value scratch;
        for (auto word = range.begin; word < range.end; ++word) {
            const auto first = word * kWriteMaskWordRows;
            const auto bits = std::min(rows - first, kWriteMaskWordRows);
            std::uint64_t matches = 0;
            for (std::size_t bit = 0; bit < bits; ++bit) {
                matches |= static_cast<std::uint64_t>(test(input.value(first + bit, where.column, scratch)))
                           << bit;
            }
            words[word] = matches;
        }
    });
    if (tasks == 0) {
        return {};
    }
    return {.words = std::move(words),
            .visits = where.visits,
            .text_column = where.column,
            .text_key_bytes = text_key_bytes};
} catch (const std::bad_alloc&) {

    // Optional mask preparation cannot decide whether a statement succeeds.
    return {};
}

/// Read only checked cells and finish the optional batch before the caller can edit a block.
PreparedWriteMatches prepare_write_matches(const Table& table, const InputRows& input,
                                           const sql::Expr& predicate, std::span<const Value> parameters,
                                           std::size_t rows, DatabaseState* workers) {
    if (!workers || !workers->enable_parallel_writes || workers->max_workers <= 1 ||
        rows < workers->parallel_thresholds.write_preparation_min_rows || rows <= kWriteMaskWordRows ||
        rows > kMaxRows) {
        return {};
    }
    const auto where = bind_write_where(table, predicate, parameters);
    if (!where) {
        return {};
    }
    if (where->match == BigintMatch::never) {
        return {.visits = where->visits};
    }
    const auto& column = table.columns[where->column];
    const bool null_test = where->match == BigintMatch::present || where->match == BigintMatch::is_null;
    if (null_test && !column.nullable) {
        return {.visits = where->visits, .constant = where->match == BigintMatch::present};
    }
    const auto* integer = where->key ? std::get_if<std::int64_t>(where->key) : nullptr;
    if (column.type == SqlType::bigint && (null_test || integer) && !where->matches_null) {
        const BoundBigintWhere bigint{where->column, where->match, integer ? *integer : 0};
        if (input.base && input.delta_size() == 0 && !input.base->bigint_bounds.empty()) {
            const auto& bounds = input.base->bigint_bounds[where->column];
            if (excludes_base(bounds, bigint)) {
                return {.visits = where->visits};
            }
            if (includes_base(bounds, bigint)) {
                return {.visits = where->visits, .constant = true};
            }
        }
        return with_bigint_matcher(
            bigint, [&](const auto& test) { return mark_write_matches(input, *where, rows, *workers, test); },
            [&] { return PreparedWriteMatches{.visits = where->visits}; });
    }
    if (null_test) {
        const bool want_null = where->match == BigintMatch::is_null;
        return mark_write_matches(input, *where, rows, *workers, [want_null](const Value& cell) noexcept {
            return std::holds_alternative<std::monostate>(cell) == want_null;
        });
    }
    const auto accepts = [relation = static_cast<OrderRelation>(where->match)](int order) noexcept {
        return accepts_order(relation, order <=> 0);
    };
    if (const auto* text = std::get_if<std::string>(where->key)) {
        const auto debit = text->size() >= kTextBytesPerWorkUnit &&
                                   (column.max_length == 0 || column.max_length >= kTextBytesPerWorkUnit)
                               ? text->size()
                               : 0;
        return mark_write_matches(
            input, *where, rows, *workers,
            [&](const Value& cell) noexcept {
                const auto* bytes = std::get_if<std::string>(&cell);
                return bytes ? accepts(bytes->compare(*text)) : where->matches_null;
            },
            debit);
    }
    return mark_write_matches(input, *where, rows, *workers, [&](const Value& cell) noexcept {
        return std::holds_alternative<std::monostate>(cell) ? where->matches_null
                                                            : accepts(compare(cell, *where->key));
    });
}

/// Own all replacements for a row before editing it and validate before replacing the base.
QueryResult update(const sql::Update& statement, Table& table, std::span<const Value> parameters,
                   std::size_t& parameter_count, DatabaseState* write_workers) {
    std::size_t work_budget = kStatementWorkBudget;
    ExpressionBindings bindings;
    std::vector<std::size_t> indices;
    bind_update(statement, table, parameters, parameter_count, bindings,
                [&indices](std::size_t index) { indices.push_back(index); });
    const bool has_base = static_cast<bool>(table.base);
    const InputRows input{table.base.get(), table.delta};
    auto row_count = core::checked_add(input.base_size(), input.delta_size());
    if (!row_count) {
        throw ExecutionFailure{std::move(row_count.error())};
    }
    const auto width = table.columns.size();
    DeltaRows rebuilt(table.delta.format());
    std::optional<std::bitset<kMaxColumns>> overwritten;
    if (has_base) {
        rebuilt.reserve(*row_count, width);
        if (!rebuilt.stores_bigints() && std::ranges::any_of(indices, [&](std::size_t column) {
                return table.columns[column].type == SqlType::text;
            })) {
            auto& mask = overwritten.emplace();
            for (const auto column : indices) {
                mask[column] = true;
            }
        }
    }
    auto& output = has_base ? rebuilt : table.delta;
    QueryResult result;
    auto replacement_text_budget = kMaxStatementTextBytes;
    std::vector<Value> prepared;
    prepared.reserve(indices.size());
    const auto predicate =
        prepare_write_matches(table, input, statement.where, parameters, *row_count, write_workers);
    static_assert(std::is_nothrow_move_assignable_v<Value>);
    for (std::size_t ordinal = 0; ordinal < *row_count; ++ordinal) {
        const Evaluation context{&table, &input, parameters, nullptr, &work_budget, ordinal, &bindings};
        const auto matches = predicate.matches(statement.where, context);
        if (matches) {
            // Own every RHS value before detaching the selected block or changing any cell.
            prepared.clear();
            for (std::size_t index = 0; index < indices.size(); ++index) {
                prepared.push_back(evaluate_update_value(statement.assignments[index], index,
                                                         table.columns[indices[index]], context,
                                                         replacement_text_budget));
            }
        }
        if (matches && overwritten) {
            // Every assigned value is already owned. Copy only its untouched neighbors.
            const auto cells = rebuilt.append_empty_row(width);
            copy_rebuilt_boxed_row(cells, input, ordinal,
                                   [&](std::size_t column) { return !std::as_const(*overwritten)[column]; });
            for (std::size_t index = 0; index < indices.size(); ++index) {
                cells[indices[index]] = std::move(prepared[index]);
            }
        } else {
            if (has_base) {
                append_rebuilt_row(rebuilt, input, ordinal, width);
            }
            if (matches) {
                output.update_row(ordinal, indices, prepared);
            }
        }
        result.affected_rows += matches;
    }
    table.composite_key_order = validate_rows(table, InputRows{nullptr, output});
    if (has_base) {
        table.delta = std::move(rebuilt);
        table.base.reset();
    }
    return result;
}

/// Find the first deletion, then gather survivors without revisiting earlier predicates.
QueryResult erase(const sql::Delete& statement, Table& table, std::span<const Value> parameters,
                  std::size_t& parameter_count, DatabaseState* write_workers) {
    std::size_t work_budget = kStatementWorkBudget;
    ExpressionBindings bindings;
    bind_predicate(statement.where, table, parameters, parameter_count, bindings);
    const InputRows input{table.base.get(), table.delta};
    const auto base_rows = input.base_size();
    auto row_count = core::checked_add(base_rows, input.delta_size());
    if (!row_count) {
        throw ExecutionFailure{std::move(row_count.error())};
    }
    const auto predicate =
        prepare_write_matches(table, input, statement.where, parameters, *row_count, write_workers);
    const auto matches = [&](std::size_t ordinal) {
        return predicate.matches(statement.where, Evaluation{&table, &input, parameters, nullptr,
                                                             &work_budget, ordinal, &bindings});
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
    const bool retain_ids = table.row_ids.active() && first_deleted < *row_count;
    if (retain_ids && table.row_ids.size() != *row_count) {
        fail("SQL row identity count differs from the table", ErrorCode::execution);
    }
    SqlRowIds survivors;
    std::size_t next_id_run = 0;
    const auto retain_row = [&](std::size_t ordinal) {
        append_rebuilt_row(remaining, input, ordinal, width);
        if (retain_ids) {
            if (auto added = survivors.append_recovered(table.row_ids.id_at_increasing(ordinal, next_id_run));
                !added) {
                throw ExecutionFailure{std::move(added.error())};
            }
        }
    };
    for (std::size_t ordinal = 0; ordinal < first_deleted; ++ordinal) {
        retain_row(ordinal);
    }
    if (first_deleted < *row_count) {
        result.affected_rows = 1;
        for (std::size_t ordinal = first_deleted + 1; ordinal < *row_count; ++ordinal) {
            if (matches(ordinal)) {
                ++result.affected_rows;
            } else {
                retain_row(ordinal);
            }
        }
    }
    if (retain_ids) {
        if (auto sealed = survivors.finish_recovery(table.row_ids.high_water()); !sealed) {
            throw ExecutionFailure{std::move(sealed.error())};
        }
        table.row_ids = std::move(survivors);
    }
    const auto* order = checked_composite_key_order(table);
    if (order && order->ordered()) {
        // The surviving subsequence retains strict encounter order after rebuilding.
        table.composite_key_order = MemoryKeyOrder{.row_count = static_cast<std::uint32_t>(remaining.size())};
    } else {
        table.composite_key_order.reset();
    }
    table.base.reset();
    table.delta = std::move(remaining);
    return result;
}
} // namespace

Result<void> validate_empty_insert(const sql::Insert& statement, std::span<const Column> columns,
                                   std::size_t width) try {
    if (statement.columns.empty()) {
        check_insert_degree(width, columns.size());
    } else {
        Table table;
        table.columns = std::vector<Column>(columns.begin(), columns.end());
        check_insert_degree(width, insert_columns(statement, table).size());
    }
    return {};
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<CatalogState> prepare_paged_create(const sql::CreateTable& statement,
                                          std::span<const Value> parameters, std::size_t existing_table_count,
                                          bool name_taken) try {
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    CatalogState additions;
    auto table = bind_created_table(statement, existing_table_count, name_taken);
    auto& added = additions.tables.emplace(statement.table, std::move(table)).first->second;
    if (!parameters.empty()) {
        fail("SQL parameter count mismatch");
    }
    if (auto active = added.row_ids.finish_recovery(0); !active) {
        return std::unexpected(std::move(active.error()));
    }
    const auto extent = validate_catalog(additions);
    if (!extent) {
        return std::unexpected(extent.error());
    }
    additions.canonical_catalog_extent = *extent;
    return additions;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

namespace {

/// Prove each input cell corresponds to one exact positional argument.
template <typename Admit>
    requires std::is_nothrow_invocable_r_v<bool, Admit&, const Value&, std::size_t>
bool admit_positional_append(const sql::Insert& statement, std::span<const Value> parameters,
                             std::size_t width, Admit admit) noexcept {
    // Checking the work bounds the multiplication. Every admitted parameter leaf charges one step.
    if (statement.query || !statement.columns.empty() || statement.rows.empty() || width == 0 ||
        statement.rows.size() > kStatementWorkBudget / width ||
        parameters.size() != statement.rows.size() * width) {
        return false;
    }
    std::size_t index = 0;
    for (const auto& row : statement.rows) {
        if (row.size() != width) {
            return false;
        }
        for (std::size_t column = 0; column < width; ++column) {
            const auto& expression = row[column];
            if (!expression || expression->kind != sql::Expression::Kind::parameter ||
                expression->parameter_index != index || !admit(parameters[index], column)) {
                return false;
            }
            ++index;
        }
    }
    return true;
}

/// A point rewrite needs both typed streams to fit the inline record format.
bool fits_paged_point_record(const Row& row, std::span<const Column> columns) {
    return std::ranges::none_of(row.values,
                                [](const Value& cell) {
                                    const auto* text = std::get_if<std::string>(&cell);
                                    return text && text->size() > storage::paged::kInlineTextBytes;
                                }) &&
           storage::paged::measure_row_value_stream(row.values, columns,
                                                    storage::paged::kMaxInlineRowValueStreamBytes)
               .has_value();
}

/// Count each complete candidate row even when private transfer reports a deferred failure.
struct PagedMutationRows {
    const PagedDmlEmitRow& emit;
    PagedDmlResult& result;
    std::optional<Error> staging_failure;

    template <typename Write>
        requires std::same_as<std::invoke_result_t<const Write&>, Result<void>>
    void retain(std::size_t encoded, const Write& write) {
        result.row_bytes = checked_result(core::checked_add(result.row_bytes, encoded));
        ++result.rows;
        if (staging_failure) {
            return;
        }
        try {
            if (auto written = write(); !written) {
                staging_failure.emplace(std::move(written.error()));
            }
        } catch (const std::bad_alloc&) {
            staging_failure.emplace(Error{ErrorCode::limit, {}});
        }
    }

    void retain(std::uint64_t id, const Row& row, std::size_t encoded) {
        retain(encoded, [&] { return emit(id, row); });
    }

    void settle(const PagedDmlValidate& validate, std::size_t bound, std::size_t supplied,
                bool exhausted = false) {
        if (validate && !staging_failure) {
            if (auto valid = validate(result); !valid) {
                throw ExecutionFailure{std::move(valid.error())};
            }
        }
        if (bound != supplied) {
            fail("SQL parameter count mismatch");
        }
        if (exhausted) {
            fail("SQL row identity exhausted", ErrorCode::limit);
        }
        if (staging_failure) {
            throw ExecutionFailure{std::move(*staging_failure)};
        }
    }
};

} // namespace

Result<PagedDmlResult> transform_paged_dml(const PagedDmlTable& source, const sql::Statement& statement,
                                           std::span<const Value> parameters, const PagedDmlNextRow& next,
                                           const PagedDmlEmitRow& emit, const PagedDmlValidate& validate,
                                           const QueryResult* insert_source) try {
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    const auto* insertion = std::get_if<sql::Insert>(&statement);
    const auto* update = std::get_if<sql::Update>(&statement);
    const auto* deletion = std::get_if<sql::Delete>(&statement);
    const auto width = source.schema.columns.size();
    if ((!insertion && !update && !deletion) || !next || !emit || width == 0 || width > kMaxColumns ||
        source.base_rows > source.rows || source.rows > kMaxRows || source.rows > kMaxCells / width ||
        source.rows > source.row_id_high_water) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "invalid paged mutation source");
    }
    Table table;
    table.columns = source.schema.columns;
    table.primary_key_columns = source.schema.primary_key_columns;
    table.storage = source.storage;
    const auto keyed =
        !table.primary_key_columns.empty() || std::ranges::any_of(table.columns, &Column::primary_key);
    if (keyed && !deletion && !validate) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "paged mutation needs key validation");
    }
    PagedDmlResult result{.rows = 0,
                          .base_rows = insertion ? source.base_rows : 0,
                          .old_row_bytes = 0,
                          .row_bytes = 0,
                          .row_id_high_water = source.row_id_high_water,
                          .affected_rows = 0};
    std::size_t parameter_count = 0;
    PagedMutationRows staged{emit, result, {}};
    const bool exhausted =
        insertion && insert_row_count(*insertion, insert_source) >
                         std::numeric_limits<std::uint64_t>::max() - source.row_id_high_water;
    const auto retain = [&](std::uint64_t id, const Row& row, std::size_t encoded) {
        if (exhausted) {
            id = result.rows + 1;
            result.row_id_high_water = id;
        }
        staged.retain(id, row, encoded);
    };
    const auto scan = [&](const auto& process) {
        std::uint64_t previous_id = 0;
        for (std::size_t ordinal = 0; ordinal < source.rows; ++ordinal) {
            auto row = checked_result(next());
            if (!row || row->id <= previous_id || row->id > source.row_id_high_water ||
                row->values.values.size() != width) {
                fail("paged mutation row differs from its admitted source", ErrorCode::corruption);
            }
            previous_id = row->id;
            const auto prior = encoded_row_bytes(row->values);
            result.old_row_bytes = checked_result(core::checked_add(result.old_row_bytes, prior));
            process(*row, prior, ordinal);
        }
        if (checked_result(next())) {
            fail("paged mutation source exceeds its admitted row count", ErrorCode::corruption);
        }
    };
    if (insertion) {
        scan([&](const PagedWriteRow& row, std::size_t prior, std::size_t) {
            retain(row.id, row.values, prior);
        });
        evaluate_insert_rows(*insertion, table, source.rows, parameters, parameter_count, insert_source,
                             [&](Row&& row) {
                                 ++result.affected_rows;
                                 const auto id = exhausted ? std::uint64_t{0} : ++result.row_id_high_water;
                                 retain(id, row, encoded_row_bytes(row));
                             });
    } else {
        ExpressionBindings bindings;
        std::vector<std::size_t> columns;
        const auto& predicate = update ? update->where : deletion->where;
        if (update) {
            bind_update(*update, table, parameters, parameter_count, bindings,
                        [&](std::size_t column) { columns.push_back(column); });
        } else {
            bind_predicate(predicate, table, parameters, parameter_count, bindings);
        }
        const auto primary = std::ranges::find(table.columns, true, &Column::primary_key);
        const auto primary_column = static_cast<std::size_t>(primary - table.columns.begin());
        const bool point_layout = source.base_rows == 0 ||
                                  (update && source.physical_segment && source.base_rows == source.rows &&
                                   std::ranges::all_of(table.columns, ColumnSegment::stores_dense_bigints));
        const bool point_shape =
            point_layout && width <= kMaxPagedPrimaryPointColumns && table.primary_key_columns.empty() &&
            primary != table.columns.end() &&
            (primary->type == SqlType::bigint || (source.base_rows == 0 && primary->type == SqlType::text)) &&
            std::ranges::find(columns, primary_column) == columns.end();
        const auto* argument = point_shape ? primary_point_argument(table, primary_column, predicate,
                                                                    parameters, &bindings, nullptr)
                                           : nullptr;
        const auto* point_key =
            argument && !std::holds_alternative<std::monostate>(*argument) ? argument : nullptr;
        const auto pair =
            source.base_rows == 0 && !source.physical_segment &&
                    (deletion || (update && width <= kMaxPagedPrimaryPointColumns))
                ? storage::paged::bigint_pair_index_binding(1, 1, table.columns, table.primary_key_columns)
                : std::nullopt;
        const auto pair_key = [&](const Row& row) -> std::optional<storage::paged::BigintPairKey> {
            assert(pair);
            const auto* first = std::get_if<std::int64_t>(&row.values[pair->key_column]);
            const auto* second = std::get_if<std::int64_t>(&row.values[*pair->second_key_column]);
            if (first && second) {
                return storage::paged::BigintPairKey{*first, *second};
            }
            return std::nullopt;
        };
        std::size_t work = kStatementWorkBudget;
        std::size_t text_budget = kMaxStatementTextBytes;
        std::vector<Value> replacements;
        replacements.reserve(columns.size());
        scan([&](PagedWriteRow& row, std::size_t prior, std::size_t ordinal) {
            const InputRows input{std::span<const Row>{&row.values, 1}};
            const Evaluation context{&table, &input, parameters, nullptr, &work, 0, &bindings};
            if (!selected(predicate, context)) {
                retain(row.id, row.values, prior);
                return;
            }
            ++result.affected_rows;
            bool point_match =
                point_key && row.values.values[primary_column] == *point_key && result.affected_rows == 1;
            const auto original_pair =
                pair && result.affected_rows == 1 &&
                        (!update || fits_paged_point_record(row.values, source.schema.columns))
                    ? pair_key(row.values)
                    : std::nullopt;
            if (update) {
                replacements.clear();
                for (std::size_t index = 0; index < columns.size(); ++index) {
                    replacements.push_back(evaluate_update_value(update->assignments[index], index,
                                                                 table.columns[columns[index]], context,
                                                                 text_budget));
                }
                point_match = point_match && fits_paged_point_record(row.values, source.schema.columns);
                for (std::size_t index = 0; index < columns.size(); ++index) {
                    row.values.values[columns[index]] = std::move(replacements[index]);
                }
                point_match = point_match && fits_paged_point_record(row.values, source.schema.columns);
                retain(row.id, row.values, encoded_row_bytes(row.values));
            } else if (point_match && primary->type == SqlType::text) {
                point_match = fits_paged_point_record(row.values, source.schema.columns);
            }
            if (point_match) {
                // The synchronous sink has consumed the row. Transfer its unassigned key without allocating.
                result.point = PagedDmlPoint{.key = std::move(row.values.values[primary_column]),
                                             .row_id = row.id,
                                             .ordinal = ordinal};
            } else if (original_pair) {
                const auto successor_pair =
                    update && fits_paged_point_record(row.values, source.schema.columns)
                        ? pair_key(row.values)
                        : std::nullopt;
                if (!update || successor_pair) {
                    result.point = PagedDmlPoint{.key = {},
                                                 .row_id = row.id,
                                                 .ordinal = ordinal,
                                                 .pair_key = original_pair,
                                                 .pair_successor = successor_pair};
                } else {
                    result.point.reset();
                }
            } else {
                result.point.reset();
            }
        });
        if (update && argument && (result.affected_rows == 0 || result.point)) {
            result.base_rows = source.base_rows;
        }
    }
    staged.settle(validate, parameter_count, parameters.size(), exhausted);
    return result;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<PagedDmlResult> extend_paged_insert(const PagedDmlTable& source, const sql::Insert& statement,
                                           std::size_t old_row_bytes, std::span<const Value> parameters,
                                           const PagedDmlEmitRow& emit, const PagedDmlValidate& validate,
                                           const PagedDmlEmitBigints& emit_bigints,
                                           const QueryResult* selected) try {
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    const auto width = source.schema.columns.size();
    if (!emit || width == 0 || width > kMaxColumns || source.base_rows > source.rows ||
        source.rows > source.row_id_high_water || old_row_bytes > kMaxCatalogBytes ||
        insert_row_count(statement, selected) >
            std::numeric_limits<std::uint64_t>::max() - source.row_id_high_water) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "invalid paged append source");
    }
    Table table;
    table.columns = source.schema.columns;
    table.primary_key_columns = source.schema.primary_key_columns;
    table.storage = source.storage;
    const auto keyed =
        !table.primary_key_columns.empty() || std::ranges::any_of(table.columns, &Column::primary_key);
    if (keyed && !validate) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "paged mutation needs key validation");
    }
    PagedDmlResult result{.rows = source.rows,
                          .base_rows = source.base_rows,
                          .old_row_bytes = old_row_bytes,
                          .row_bytes = old_row_bytes,
                          .row_id_high_water = source.row_id_high_water,
                          .affected_rows = 0};
    PagedMutationRows staged{emit, result, {}};
    std::size_t parameter_count = 0;
    const auto row_limit = std::min(kMaxRows, kMaxCells / width);
    if (!selected && emit_bigints && width <= storage::paged::kMaxInlineBigintRowColumns &&
        source.rows <= row_limit && statement.rows.size() <= row_limit - source.rows &&
        std::ranges::all_of(table.columns,
                            [](const Column& column) {
                                return ColumnSegment::stores_dense_bigints(column) &&
                                       valid_temporal_column_modifiers(column);
                            }) &&
        admit_positional_append(statement, parameters, width, [](const Value& value, std::size_t) noexcept {
            return std::holds_alternative<std::int64_t>(value);
        })) {
        std::array<std::int64_t, storage::paged::kMaxInlineBigintRowColumns> scratch;
        const auto cells = std::span{scratch}.first(width);
        for (std::size_t offset = 0; offset < parameters.size(); offset += width) {
            ++result.affected_rows;
            const auto id = ++result.row_id_high_water;
            staged.retain(width * kCatalogBigintCellBytes, [&] {
                std::ranges::transform(parameters.subspan(offset, width), cells.begin(),
                                       [](const Value& value) { return std::get<std::int64_t>(value); });
                return emit_bigints(id, cells);
            });
        }
        parameter_count = parameters.size();
    } else {
        evaluate_insert_rows(statement, table, source.rows, parameters, parameter_count, selected,
                             [&](Row&& row) {
                                 ++result.affected_rows;
                                 staged.retain(++result.row_id_high_water, row, encoded_row_bytes(row));
                             });
    }
    staged.settle(validate, parameter_count, parameters.size());
    return result;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Own one completed result independently of a catalog snapshot and its file lock.
struct QueryPageState {
    explicit QueryPageState(bool spill) noexcept : disk(spill) {}

    [[nodiscard]] PagedJoinRows& start(std::size_t width) {
        if (!paged) {
            paged.emplace(width, kMaxQueryBytes, kMaxQueryRows, nullptr, std::nullopt, 0, nullptr,
                          PagedJoinRows::Access::sequential);
        }
        return *paged;
    }

    const bool disk;
    std::uint64_t affected_rows = 0;
    std::uint64_t spool_position = 0;
    std::size_t position = 0;
    std::vector<std::string> columns;
    std::vector<Row> memory;
    std::optional<PagedJoinRows> paged;
};

namespace {

/// Bind both roots before producing either prefix. The catalog, work counter, parameter ordinals
/// and checked output allowance belong to the statement. Neither root can capture its sibling.
QueryResult run_union_all(const sql::Select& statement, SubqueryScope& scope, QueryPageState* page_state,
                          SelectPurpose purpose) {
    std::vector<Type> first_types;
    std::vector<Type> second_types;
    SubqueryDescription left{.describe = true, .column_types = &first_types};
    SubqueryDescription right{.describe = true, .column_types = &second_types};
    auto first = prepare_query(statement, scope, nullptr, &left);
    auto second = prepare_query(*statement.union_all, scope, nullptr, &right);
    if (first_types.size() != second_types.size()) {
        fail("UNION ALL column count mismatch");
    }
    for (std::size_t ordinal = 0; ordinal < first_types.size(); ++ordinal) {
        if (first_types[ordinal] != second_types[ordinal] && first_types[ordinal] != Type::null &&
            second_types[ordinal] != Type::null) {
            fail("UNION ALL column type mismatch");
        }
    }
    if (scope.parameter_count != scope.parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    if (purpose == SelectPurpose::explain) {
        return SelectExplanation::describe_union(*first, *second, scope.paged_join != nullptr);
    }

    QueryResult answer;
    QueryPageState local{false};
    const bool spill = page_state && page_state->disk;
    auto& output = (spill ? *page_state : local).start(first_types.size());
    output.begin_union_all(spill ? nullptr : &answer.rows);
    static_cast<void>(execute_query(*first, scope, nullptr, false, &output));
    static_cast<void>(execute_query(*second, scope, nullptr, false, &output));
    answer.columns = std::move(first->prepared.columns);
    return answer;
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

Result<void> validate_select_parameters(std::span<const Value> parameters) try {
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    return {};
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Validate arguments, evaluate the supplied catalog view and settle the final parameter count.
[[nodiscard]] Result<QueryResult>
run_select(const CatalogState& state, const sql::Select& statement, std::span<const Value> parameters,
           DatabaseState* materialization_workers, DatabaseState* scan_workers, bool published_file,
           QueryPageState* page_state, SelectPurpose purpose, bool prune_windows) {
    try {
        if (auto admitted = validate_select_parameters(parameters); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        std::size_t parameter_count = 0;
        auto result = [&] {
            if (statement.union_all) {
                auto work = kStatementWorkBudget;
                SubqueryScope scope{state, parameters, parameter_count, work, published_file, scan_workers};
                scope.prune_windows = prune_windows;
                return run_union_all(statement, scope, page_state, purpose);
            }
            if (purpose == SelectPurpose::execute && (!page_state || !page_state->disk)) {
                return select_root_block(statement, state, parameters, parameter_count,
                                         materialization_workers, scan_workers, published_file,
                                         prune_windows);
            }
            auto work = kStatementWorkBudget;
            SubqueryScope scope{state, parameters, parameter_count, work, published_file, scan_workers};
            scope.prune_windows = prune_windows;
            auto plan = prepare_query(statement, scope, nullptr, nullptr);
            if (purpose == SelectPurpose::explain) {
                return SelectExplanation::describe(plan->prepared, parameter_count, parameters.size(),
                                                   plan.get());
            }
            auto& destination = page_state->start(plan->prepared.columns.size());
            auto completed = execute_query(*plan, scope, nullptr, false, &destination);
            completed.columns = std::move(plan->prepared.columns);
            return completed;
        }();
        if (parameter_count != parameters.size()) {
            fail("SQL parameter count mismatch");
        }
        return result;
    } catch (ExecutionFailure& failure) {
        return std::unexpected(std::move(failure.error));
    }
}

bool supports_paged_select(const sql::Select& statement) noexcept {
    const bool keyed = !statement.group_by.empty();
    if (statement.union_all || statement.table.empty() || statement.from || !statement.subqueries.empty() ||
        statement.projections.empty() || (!keyed && !statement.group_by_qualifiers.empty()) ||
        (keyed && !platform::has_qualified_comparison_work()) || !paged_expression(statement.where) ||
        !paged_expression(statement.offset) || !paged_expression(statement.fetch) ||
        !paged_expression(statement.having,
                          keyed ? PagedExpressionMode::group_count : PagedExpressionMode::aggregate)) {
        return false;
    }
    return std::ranges::all_of(statement.projections, [keyed](const auto& expression) {
        return expression && paged_expression(expression, keyed ? PagedExpressionMode::group_count
                                                                : PagedExpressionMode::projection);
    });
}

Result<QueryResult> run_paged_query(const storage::paged::File& file,
                                    std::shared_ptr<const storage::paged::RootEpoch> epoch,
                                    const sql::Select& statement, std::span<const Value> parameters,
                                    PagedJoinRangeCache& ranges, const PagedOrderedRangeCache& ordered_ranges,
                                    PagedTableBindingCache& bindings, ResidentOperatorPool& resident_pool,
                                    QueryPageState* page_state, const PagedSelectOverlay* overlay,
                                    PagedSelectGate* file_gate, SelectPurpose purpose,
                                    bool prune_windows) try {
    assert(statement.from || !statement.table.empty());
    const auto run = [&](std::size_t row_budget) {
        PagedJoinSources sources{file,     std::move(epoch), ranges,     ordered_ranges,
                                 bindings, overlay,          row_budget, file_gate};
        const CatalogState resident;
        std::size_t parameter_count = 0;
        std::size_t work = kStatementWorkBudget;
        SubqueryScope scope{resident, parameters, parameter_count, work, false, nullptr};
        scope.paged_join = &sources;
        scope.prune_windows = prune_windows;
        if (statement.union_all) {
            return run_union_all(statement, scope, page_state, purpose);
        }
        auto plan = prepare_query(statement, scope, nullptr, nullptr);
        if (purpose == SelectPurpose::explain) {
            return SelectExplanation::describe(plan->prepared, parameter_count, parameters.size(), plan.get(),
                                               true);
        }
        auto* destination = page_state ? &page_state->start(plan->prepared.columns.size()) : nullptr;
        auto result = execute_query(*plan, scope, nullptr, false, destination);
        if (parameter_count != parameters.size()) {
            fail("SQL parameter count mismatch");
        }
        result.columns = std::move(plan->prepared.columns);
        return result;
    };
    if (purpose == SelectPurpose::explain) {
        return run(0);
    }
    const auto claim = resident_pool.claim();
    return run(claim.bytes());
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {
    return std::unexpected(Error{ErrorCode::limit, {}});
}

namespace {

/// Keep only a representative key and count per selected GROUP BY equivalence class.
template <typename Scan, typename Emit>
    requires std::invocable<const Scan&, bool (*)(const Evaluation&, std::size_t)> &&
             std::predicate<const Emit&, const Row&, std::size_t>
void collect_paged_group_counts(std::span<const std::size_t> columns, bool unary_bigint, std::size_t& work,
                                std::size_t upper_bound, const Scan& scan, const Emit& emit) {
    PagedJoinRows keys{columns.size(), kMaxCatalogBytes, kMaxRows};
    const Evaluation* incoming = nullptr;
    const auto key_cell = [&](std::size_t key, std::size_t slot, Value& scratch) -> const Value& {
        if (key == keys.size()) {
            assert(incoming);
            return incoming->rows->value(incoming->row, columns[slot], scratch);
        }
        return keys.value(key, slot, scratch);
    };
    const auto less = [&](std::size_t left, std::size_t right) {
        Value left_scratch;
        Value right_scratch;
        return lexicographic_order(std::views::iota(std::size_t{0}, columns.size()), [&](std::size_t slot) {
                   return compare_group_cells(key_cell(left, slot, left_scratch),
                                              key_cell(right, slot, right_scratch), work);
               }) < 0;
    };
    const auto append_key = [&](const Evaluation& evaluation) {
        Row key;
        key.values.reserve(columns.size());
        Value scratch;
        for (const auto column : columns) {
            key.values.push_back(evaluation.rows->value(evaluation.row, column, scratch));
        }
        keys.append(std::move(key));
    };
    if (upper_bound > PagedSqlCells::kResidentEntries && platform::has_qualified_comparison_work()) {
        auto groups = checked_result(PagedGroupIndex::open(upper_bound, false));
        constexpr std::size_t kSlots = 16;
        static_assert(kSlots <= PagedSqlCells::kEntriesPerPage);

        struct Lookup {
            std::int64_t key = 0;
            std::size_t node = 0;
            std::size_t work = 0;
            std::size_t representatives = 0;
            std::size_t pending = 0;
        };

        std::array<Lookup, kSlots> recent{};
        const auto transfer = [&](Lookup& slot) {
            if (slot.pending != 0) {
                groups.add_count(slot.node, slot.pending);
                slot.pending = 0;
            }
        };
        const auto transfer_all = [&] { std::ranges::for_each(recent, transfer); };
        scan([&](const Evaluation& evaluation, std::size_t) {
            const auto representatives = keys.size();
            const bool cacheable =
                unary_bigint && representatives != 0 && representatives <= kSlots && !keys.spools_rows();
            Value scratch;
            const auto* key = cacheable ? std::get_if<std::int64_t>(&evaluation.rows->value(
                                              evaluation.row, columns.front(), scratch))
                                        : nullptr;
            auto* slot = key ? &recent[static_cast<std::uint64_t>(*key) % kSlots] : nullptr;
            if (slot && slot->representatives == representatives && slot->key == *key) {
                consume_work(work, slot->work);
                // Admitted live ordinals bound the sum of all pending and stored counts.
                ++slot->pending;
                return true;
            }
            if (slot) {
                transfer(*slot);
            }
            const auto before = work;
            incoming = &evaluation;
            const auto [node, inserted] = groups.add(representatives, less);
            if (inserted) {
                append_key(evaluation);
                if (keys.size() == kSlots + 1) {
                    transfer_all();
                }
            } else if (slot) {
                // Every insertion invalidates earlier lookup costs, even if the cached key stayed put.
                *slot = {*key, node, before - work, representatives};
            }
            incoming = nullptr;
            return true;
        });
        transfer_all();
        groups.for_each([&](std::size_t, const PagedGroupBucket& group) {
            return emit(keys.read_row(group.first), group.count);
        });
        return;
    }

    std::map<std::size_t, std::size_t, decltype(less)> groups(less);
    scan([&](const Evaluation& evaluation, std::size_t) {
        incoming = &evaluation;
        if (groups[keys.size()]++ == 0) {
            append_key(evaluation);
        }
        incoming = nullptr;
        return true;
    });
    for (const auto& [ordinal, count] : groups) {
        const auto key = keys.read_row(ordinal);
        if (!emit(key, count)) {
            break;
        }
    }
}

/// Derive compact coordinates from the already admitted expression and projection inputs.
bool prepare_paged_lanes(PagedTableCursor& cursor, const sql::Select& statement, Table& table,
                         PreparedSelect& prepared, bool narrow_ordered) {
    using Projection = PagedTableCursor::BigintProjection;
    const auto mode = prepared.group_query || !prepared.group_indices.empty() || narrow_ordered
                          ? Projection::include_row_records
                          : Projection::segment_only;
    if (!cursor.supports_projected_bigints(mode)) {
        return false;
    }
    std::vector<bool> selected(table.columns.size());
    const auto visit = [&](const auto& self, const sql::Expr& expression) -> void {
        if (!expression) {
            return;
        }
        if (expression->kind == sql::Expression::Kind::column) {
            selected[find_column(table, expression->name)] = true;
        }
        for (const auto& child : expression->children) {
            self(self, child);
        }
    };
    visit(visit, statement.where);
    visit(visit, statement.having);
    for (const auto& projection : prepared.projections) {
        if (projection.expression) {
            visit(visit, *projection.expression);
        } else {
            selected[projection.column] = true;
        }
    }
    for (const auto group : prepared.group_indices) {
        selected[group] = true;
    }
    const auto width = static_cast<std::size_t>(std::ranges::count(selected, true));
    if (width == selected.size()) {
        return false;
    }
    std::vector<std::size_t> ordinals;
    std::vector<Column> columns;
    ordinals.reserve(width);
    columns.reserve(width);
    for (std::size_t source = 0; source < selected.size(); ++source) {
        if (selected[source]) {
            ordinals.push_back(source);
            columns.push_back(table.columns[source]);
        }
    }
    if (auto admitted = cursor.prepare_projected_bigints(ordinals, mode); !admitted) {
        throw ExecutionFailure{std::move(admitted.error())};
    }
    const auto compact = [&](std::size_t source) {
        const auto position = std::ranges::lower_bound(ordinals, source);
        assert(position != ordinals.end() && *position == source);
        return static_cast<std::size_t>(position - ordinals.begin());
    };
    for (auto& projection : prepared.projections) {
        if (!projection.expression) {
            projection.column = compact(projection.column);
        }
    }
    for (auto& column : prepared.bindings.scalar_descriptors()) {
        column.ordinal = compact(column.ordinal);
    }
    for (auto& group : prepared.group_indices) {
        group = compact(group);
    }
    table.columns = std::move(columns);
    return true;
}

/// Bind the exact immutable input identity for one direct filtered BIGINT SUM.
[[nodiscard]] std::optional<PagedCheckedSumKey>
bind_paged_checked_sum(const PagedTableCursor& cursor, const storage::paged::RootEpoch& epoch,
                       const PreparedSelect& prepared, const Table& table, const sql::Select& statement,
                       const std::optional<BoundBigintWhere>& where) {
    using Kind = sql::Expression::Kind;
    if (!where || !prepared.group_query || prepared.existence || statement.having || statement.distinct ||
        statement.offset || statement.fetch || !prepared.group_indices.empty() ||
        !prepared.sort_keys.empty() || !prepared.ranking.slots.empty() || statement.projections.size() != 1 ||
        !cursor.supports_projected_bigints(PagedTableCursor::BigintProjection::include_row_records)) {
        return std::nullopt;
    }
    const auto& projection = *statement.projections.front();
    if (projection.kind != Kind::call || projection.name != "sum" || projection.children.size() != 1 ||
        projection.children.front()->kind != Kind::column ||
        find_column(table, projection.children.front()->name) != where->column) {
        return std::nullopt;
    }
    return PagedCheckedSumKey{epoch.anchor(),
                              epoch.roots().catalog,
                              cursor.table_id(),
                              where->column,
                              std::to_underlying(where->match),
                              where->key};
}

[[nodiscard]] std::optional<PagedOrderedRangeKey>
bind_paged_ordered_window(const PagedTableCursor& cursor, const storage::paged::RootEpoch& epoch,
                          const PreparedSelect& prepared, const Table& table, const sql::Select& statement,
                          std::span<const Value> parameters) {
    if (prepared.group_query || !prepared.group_indices.empty() || !prepared.ranking.slots.empty() ||
        statement.distinct || prepared.sort_keys.size() != 1 ||
        prepared.projections.size() > PagedJoinRangeCache::kMaxProjections ||
        !cursor.supports_projected_bigints(PagedTableCursor::BigintProjection::include_row_records) ||
        !cursor.schema().primary_key_columns.empty() ||
        std::ranges::any_of(prepared.projections, &SelectProjection::expression)) {
        return std::nullopt;
    }
    const auto range = bind_select_range(table, statement.where, parameters);
    const auto* bounds = range ? std::get_if<RangeEndpoints<std::int64_t>>(&range->endpoints) : nullptr;
    const auto& order = prepared.sort_keys.front();
    if (!bounds || !table.columns[range->column].primary_key ||
        prepared.projections[order.index].column != range->column) {
        return std::nullopt;
    }
    return PagedOrderedRangeKey{epoch.anchor(),         epoch.roots().catalog,  cursor.table_id(),
                                range->column,          bounds->lower,          bounds->upper,
                                range->lower_inclusive, range->upper_inclusive, order.descending,
                                prepared.offset,        prepared.remaining};
}

void replay_paged_ordered_window(const PagedOrderedRange& cached, QueryResult& result,
                                 QueryPageState* page_state, std::size_t& work) {
    consume_work(work, cached.work);
    const auto width = result.columns.size();
    assert(width != 0 && cached.values.size() % width == 0);
    auto* destination = page_state ? &page_state->start(width) : nullptr;
    if (!destination) {
        result.rows.reserve(cached.values.size() / width);
    }
    for (std::size_t offset = 0; offset < cached.values.size(); offset += width) {
        Row row;
        row.values.reserve(width);
        for (const auto value : std::span{cached.values}.subspan(offset, width)) {
            row.values.emplace_back(value);
        }
        if (destination) {
            destination->append(std::move(row));
        } else {
            result.rows.push_back(std::move(row));
        }
    }
}

/// Settle a direct ascending short-key range only after its complete ordinary SQL admission.
[[nodiscard]] bool try_observed_text_window(PagedTableCursor& cursor, const PreparedSelect& prepared,
                                            const Table& table, const sql::Select& statement,
                                            std::span<const Value> parameters, std::size_t& work,
                                            QueryResult& result, QueryPageState* page_state) {
    if (prepared.group_query || !prepared.group_indices.empty() || !prepared.ranking.slots.empty() ||
        prepared.streaming || prepared.bindings.correlation_rows || statement.distinct ||
        prepared.sort_keys.size() != 1 || prepared.sort_keys.front().descending ||
        std::ranges::any_of(prepared.projections, &SelectProjection::expression)) {
        return false;
    }
    const auto primary = cursor.indexed_primary_column();
    if (!primary || table.columns[*primary].type != SqlType::text ||
        prepared.projections[prepared.sort_keys.front().index].column != *primary) {
        return false;
    }
    const auto range = bind_select_range(table, statement.where, parameters);
    const auto* bounds = range ? std::get_if<BoundSelectRange::TextBounds>(&range->endpoints) : nullptr;
    if (!bounds || range->column != *primary) {
        return false;
    }
    auto selected = cursor.read_observed_text_range(
        range->column, {*bounds->lower, *bounds->upper, range->lower_inclusive, range->upper_inclusive});
    if (!selected) {
        cursor.observe_text_order(range->column);
        return false;
    }
    static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / BoundSelectRange::kWork);
    const WorkRange candidates{0, selected->rows.size()};
    const auto output = slice_window(candidates, prepared.offset, prepared.remaining);
    const auto window = DirectWindowPlan::admit(candidates, output, prepared.projections.size(), 1,
                                                selected->live * BoundSelectRange::kWork, work);
    if (!window) {
        return false;
    }
    std::size_t byte_allowance = kMaxQueryBytes;
    for (const auto& row : selected->rows) {
        for (const auto& projection : prepared.projections) {
            const auto bytes = result_cell_bytes(row.values[projection.column]);
            if (bytes > byte_allowance) {
                return false;
            }
            byte_allowance -= bytes;
        }
    }
    const bool identity_projection = is_identity_projection(prepared.projections, table.columns.size());
    consume_work(work, window->total_work());
    auto* destination = page_state ? &page_state->start(prepared.projections.size()) : nullptr;
    if (!destination) {
        result.rows.reserve(output.end - output.begin);
    }
    for (auto ordinal = output.begin; ordinal < output.end; ++ordinal) {
        auto& source = selected->rows[ordinal];
        auto row = identity_projection ? std::move(source)
                                       : gather_direct_projection(prepared.projections,
                                                                  [&](std::size_t column) -> const Value& {
                                                                      return source.values[column];
                                                                  });
        if (destination) {
            destination->append(std::move(row));
        } else {
            result.rows.push_back(std::move(row));
        }
    }
    return true;
}

/// Capture the checked resident slice before a page destination takes its row owners.
void retain_paged_ordered_window(std::optional<PagedOrderedRange>& pending, const SelectRows& staged,
                                 std::span<const Row> rows, std::size_t work) {
    if (!pending) {
        return;
    }
    const auto width = pending->projections.size();
    assert(width != 0);
    if (!staged.has_resident_payload() || rows.size() > PagedJoinRangeCache::kMaxRows ||
        rows.size() > PagedJoinRangeCache::kMaxValues / width) {
        pending.reset();
        return;
    }
    try {
        pending->values.reserve(rows.size() * width);
        for (const auto& row : rows) {
            assert(row.values.size() == width);
            for (const auto& value : row.values) {
                pending->values.push_back(std::get<std::int64_t>(value));
            }
        }
        pending->work = kStatementWorkBudget - work;
    } catch (const std::bad_alloc&) {
        // Optional retention does not change statement admission.
        pending.reset();
    }
}

/// A unary argument borrows the statement or caller. A pair owns its coordinates in schema order.
struct PagedSelectProbe {
    const Value* point = nullptr;
    std::optional<std::array<std::int64_t, 2>> pair_point;
};

/// Bind only metadata and operands. Both routes must cover the reference scan's worst work.
[[nodiscard]] PagedSelectProbe bind_paged_probe(const PagedTableCursor& cursor, Table& table,
                                                const PreparedSelect& prepared, const sql::Select& statement,
                                                std::span<const Value> parameters,
                                                std::size_t parameter_count, std::size_t work) {
    if (prepared.group_query || !prepared.group_indices.empty() || !prepared.ranking.slots.empty() ||
        !prepared.streaming || statement.distinct || prepared.offset != 0 ||
        std::ranges::any_of(prepared.projections, &SelectProjection::expression)) {
        return {};
    }
    const auto upper_bound = cursor.row_id_high_water();
    const auto projection_work = prepared.projections.size();
    const auto fits = [&](std::size_t predicate_work) {
        return upper_bound <= kMaxRows && projection_work <= work &&
               upper_bound <= (work - projection_work) / predicate_work;
    };
    if (const auto column = cursor.indexed_primary_column(); column && fits(kComparisonPredicateWork)) {
        const auto* argument =
            primary_point_argument(table, *column, statement.where, parameters, &prepared.bindings, nullptr);
        if (argument && !std::holds_alternative<std::monostate>(*argument)) {
            return {.point = argument};
        }
    }
    if (parameter_count != parameters.size() || !cursor.has_bigint_pair_index()) {
        return {};
    }
    table.primary_key_columns = cursor.schema().primary_key_columns;
    const auto key = bind_composite_point_key(table, statement.where, parameters, true);
    if (!key || key->degree != 2 || !fits(key->work())) {
        return {};
    }
    const auto* first = std::get_if<std::int64_t>(key->components[0]);
    const auto* second = std::get_if<std::int64_t>(key->components[1]);
    if (!first || !second) {
        return {};
    }
    return {.pair_point = std::array{*first, *second}};
}

} // namespace

/// Evaluate each cursor row through the ordinary scalar SELECT preparation and projector.
Result<QueryResult> run_paged_select(PagedTableCursor& cursor, const sql::Select& statement,
                                     std::span<const Value> parameters,
                                     const storage::paged::RootEpoch& epoch, PagedScalarSelectCache& cache,
                                     QueryPageState* page_state, PagedSelectGate* file_gate,
                                     SelectPurpose purpose) try {
    if (!supports_paged_select(statement) || cursor.schema().table_name != statement.table) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "invalid paged SELECT binding");
    }
    Table table;
    table.columns = cursor.sql_columns();
    std::size_t parameter_count = 0;
    auto prepared = prepare_select(statement, table, parameters, parameter_count, nullptr, nullptr, {});
    if (purpose == SelectPurpose::explain) {
        std::string_view access = "access guarded";
        if (prepared.remaining != std::uint64_t{0} && parameter_count == parameters.size()) {
            const auto probe = bind_paged_probe(cursor, table, prepared, statement, parameters,
                                                parameter_count, kStatementWorkBudget);
            if (probe.point) {
                access = "guarded primary probe";
            } else if (probe.pair_point) {
                access = "guarded pair probe";
            }
        }
        return SelectExplanation::describe(prepared, parameter_count, parameters.size(), nullptr, true,
                                           access);
    }
    const bool ranked = !prepared.ranking.slots.empty();
    if (ranked) {
        assert(prepared.ranking.values.size() == 1);
        prepared.ranking.ordinal_window = true;
        prepared.bindings.ranking = &prepared.ranking;
    }
    QueryResult result;
    result.columns = std::move(prepared.columns);
    auto remaining = prepared.remaining;
    auto& ranges = cache.ranges;
    std::optional<PagedOrderedRange> pending;
    std::optional<PagedCheckedCount> pending_count;
    std::optional<PagedCheckedSum> pending_sum;
    std::optional<PagedCheckedGrouping> pending_grouping;
    std::optional<PagedTextPrimaryGap> pending_text_gap;
    if (remaining != std::uint64_t{0}) {
        std::size_t work = kStatementWorkBudget;
        if (parameter_count == parameters.size() &&
            try_observed_text_window(cursor, prepared, table, statement, parameters, work, result,
                                     page_state)) {
            return result;
        }
        std::optional<PagedOrderedRangeKey> ordered_key;
        if (parameter_count == parameters.size()) {
            ordered_key = bind_paged_ordered_window(cursor, epoch, prepared, table, statement, parameters);
            if (ordered_key) {
                const auto cached = std::ranges::find_if(ranges.entries, [&](const auto& entry) {
                    return entry && entry->key == *ordered_key &&
                           std::ranges::equal(entry->projections, prepared.projections, {}, std::identity{},
                                              &SelectProjection::column);
                });
                if (cached != ranges.entries.end()) {
                    replay_paged_ordered_window(**cached, result, page_state, work);
                    return result;
                }
                try {
                    pending.emplace(PagedOrderedRange{*ordered_key, {}});
                    pending->projections.reserve(prepared.projections.size());
                    for (const auto& projection : prepared.projections) {
                        pending->projections.push_back(projection.column);
                    }
                } catch (const std::bad_alloc&) {
                    pending.reset();
                }
            }
        }
        std::size_t result_bytes = 0;
        auto offset = prepared.offset;
        auto* destination = page_state ? &page_state->start(result.columns.size()) : nullptr;
        const bool direct = destination && !statement.distinct && prepared.streaming;
        const bool complete_identity = !statement.where && !statement.distinct && !prepared.group_query &&
                                       prepared.group_indices.empty() && !ranked &&
                                       !prepared.bindings.correlation_rows &&
                                       is_identity_projection(prepared.projections, table.columns.size());
        const bool owns_complete_order =
            complete_identity && !page_state && !prepared.streaming && !statement.offset &&
            !statement.fetch && platform::has_qualified_comparison_work() &&
            std::ranges::any_of(table.columns, [](const Column& c) { return c.type == SqlType::text; });
        SelectRows staged_rows{result.rows,
                               !owns_complete_order && (statement.distinct || !prepared.streaming),
                               prepared.sort_keys, destination, direct};
        if (!prepared.streaming && !prepared.sort_keys.empty() && !statement.distinct && !statement.where &&
            !prepared.group_query && prepared.group_indices.empty() && !ranked &&
            cursor.row_id_high_water() > PagedSqlCells::kResidentEntries &&
            std::ranges::all_of(prepared.projections, [&](const SelectProjection& projection) {
                if (projection.expression) {
                    return false;
                }
                const auto& column = table.columns[projection.column];
                return column.type == SqlType::bigint && !column.nullable;
            })) {
            staged_rows.prepare_compact_payload(cursor.row_id_high_water(), prepared.projections.size());
        }
        std::optional<DistinctIndex> distinct_rows;
        if (statement.distinct) {
            staged_rows.retain_full_keys();
            const auto capacity = std::min(kMaxQueryRows, kMaxQueryCells / prepared.projections.size());
            distinct_rows.emplace(DistinctRowOrder{staged_rows, work}, capacity, true);
        }
        const auto record_row =
            [&]<typename Payload>(Payload&& row, std::size_t row_bytes, DistinctIndex::Hint hint)
            requires(std::same_as<std::remove_cvref_t<Payload>, Row> ||
                     std::same_as<std::remove_cvref_t<Payload>, std::span<const std::int64_t>>)
        {
            result_bytes += row_bytes;
            staged_rows.append(std::forward<Payload>(row), result_bytes);
            if (distinct_rows) {
                distinct_rows->insert(hint, staged_rows.size() - 1);
            }
            if (prepared.streaming && remaining && (!distinct_rows || staged_rows.size() > offset)) {
                --*remaining;
            }
        };
        const auto append = [&](const Evaluation& evaluation) {
            if (!distinct_rows && prepared.streaming && offset != 0) {
                --offset;
                return;
            }
            if (!distinct_rows) {
                admit_select_row(staged_rows.size(), prepared.projections.size());
            }
            std::size_t row_bytes = 0;
            const auto budget = distinct_rows ? kMaxQueryBytes : kMaxQueryBytes - result_bytes;
            auto row = project_select_row(prepared.projections, evaluation, prepared.bound_projections,
                                          budget, row_bytes);
            DistinctIndex::Hint hint;
            if (distinct_rows) {
                const auto candidate = distinct_rows->probe(row);
                if (!candidate) {
                    return;
                }
                hint = *candidate;
                admit_select_row(staged_rows.size(), prepared.projections.size());
                if (row_bytes > kMaxQueryBytes - result_bytes) {
                    fail("query result exceeds 64 MiB limit", ErrorCode::limit);
                }
            }
            record_row(std::move(row), row_bytes, hint);
        };
        auto bigint = bind_bigint_where(table, statement.where, parameters, &prepared.bindings);
        const auto sum_epoch = bigint && prepared.group_query ? cursor.registered_epoch().lock() : nullptr;
        const auto sum_key = parameter_count == parameters.size() && sum_epoch.get() == &epoch
                                 ? bind_paged_checked_sum(cursor, epoch, prepared, table, statement, bigint)
                                 : std::nullopt;
        const auto [point, pair_point] =
            bind_paged_probe(cursor, table, prepared, statement, parameters, parameter_count, work);
        const auto grouping_column =
            prepared.group_indices.size() == 1 ? std::optional{prepared.group_indices.front()} : std::nullopt;
        const bool terminal_count = counts_query_without_rows(statement, prepared);
        const auto ordered_narrow =
            ordered_key
                ? bounded_dense_bigint_range(ordered_key->primary,
                                             RangeEndpoints{ordered_key->lower, ordered_key->upper},
                                             ordered_key->lower_inclusive, ordered_key->upper_inclusive)
                : std::nullopt;
        const bool typed_ordered_range =
            ordered_narrow && table.columns.size() <= PagedTableCursor::kMaxDenseRangeColumns;
        const bool projected = !point && !pair_point && !terminal_count &&
                               prepare_paged_lanes(cursor, statement, table, prepared, typed_ordered_range);
        if (projected && ordered_key && !typed_ordered_range) {
            cursor.observe_projected_bigint_order(ordered_key->primary);
        }
        if (projected && bigint) {
            bigint->column = find_column(table, cursor.schema().columns[bigint->column].name);
        }
        const bool owns_identity_row = !projected && complete_identity;
        assert(!owns_complete_order || owns_identity_row);
        const bool dense_identity_row =
            owns_identity_row && cursor.row_id_high_water() >= DeltaRows::kRowsPerBlock &&
            table.columns.size() <= storage::paged::kMaxInlineBigintRowColumns &&
            cursor.supports_projected_bigints(PagedTableCursor::BigintProjection::include_row_records);
        const auto next = paged_row_reader(projected);
        const bool unary_grouping = projected && grouping_column && table.columns.size() == 1 &&
                                    prepared.group_indices.front() == 0 && !statement.where;
        const auto scan = [&](const auto& accept, bool allow_inline_text = false) {
            if (unary_grouping) {
                Row row;
                row.values.emplace_back(std::int64_t{});
                auto& cell = std::get<std::int64_t>(row.values.front());
                std::size_t ordinal = 0;
                while (checked_result(cursor.next_projected_bigint_into(cell))) {
                    const InputRows input{std::span<const Row>{&row, 1}};
                    const Evaluation evaluation{&table, &input, parameters,        nullptr,
                                                &work,  0,      &prepared.bindings};
                    if (!accept(evaluation, ordinal++)) {
                        return;
                    }
                    finish_scan_step(file_gate);
                }
                return;
            }
            const auto visit = [&]<std::predicate<const Evaluation&> Matches>(const Matches& matches) {
                std::size_t ordinal = 0;
                Row row;
                while (checked_result(next(cursor, row))) {
                    const InputRows input{std::span<const Row>{&row, 1}};
                    const Evaluation evaluation{&table, &input, parameters,        nullptr,
                                                &work,  0,      &prepared.bindings};
                    if (matches(evaluation) && !accept(evaluation, ordinal)) {
                        return;
                    }
                    ++ordinal;
                    finish_scan_step(file_gate);
                }
            };
            if (bigint) {
                const auto debit = bigint->work();
                with_bigint_matcher(
                    *bigint,
                    [&]<std::predicate<const Value&> Matches>(const Matches& matches) {
                        visit([&](const Evaluation& evaluation) {
                            consume_work(evaluation, debit);
                            Value scratch;
                            return matches(evaluation.rows->value(0, bigint->column, scratch));
                        });
                    },
                    [&] {
                        visit([&](const Evaluation& evaluation) {
                            consume_work(evaluation, debit);
                            return false;
                        });
                    });
            } else {
                auto residual = bind_residual_where(table, statement.where, parameters);
                // This cursor emits no ordinal for an excluded row.
                if (allow_inline_text) {
                    const auto visit_inline = [&](std::size_t column,
                                                  const PagedTableCursor::TextMatcher& matches,
                                                  const auto& debit) {
                        while (const auto step = checked_result(cursor.next_inline_text(column, matches))) {
                            debit(step->text_bytes);
                            if (step->row) {
                                const InputRows input{std::span<const Row>{&*step->row, 1}};
                                const Evaluation evaluation{&table, &input, parameters,        nullptr,
                                                            &work,  0,      &prepared.bindings};
                                if (!accept(evaluation, 0)) {
                                    return;
                                }
                            }
                            finish_scan_step(file_gate);
                        }
                    };
                    if (const auto* range = std::get_if<BoundSelectRange>(&residual);
                        range && cursor.supports_inline_text(range->column)) {
                        const auto& bounds = std::get<BoundSelectRange::TextBounds>(range->endpoints);
                        const PagedTableCursor::TextMatcher matches = [&](std::string_view value) noexcept {
                            return range->matches_text(value, bounds);
                        };
                        visit_inline(range->column, matches, [&](std::size_t bytes) {
                            consume_work(work, BoundSelectRange::kWork);
                            consume_work(work, BoundSelectRange::text_work(bytes, bounds));
                        });
                        return;
                    }
                    if (auto* text = std::get_if<BoundTextWhere>(&residual);
                        text && cursor.supports_inline_text(text->column)) {
                        const PagedTableCursor::TextMatcher matches =
                            [&](std::string_view value) -> Result<bool> {
                            try {
                                consume_work(work, text->escape ? 4 : 3);
                                return text->matches_text(value, work);
                            } catch (ExecutionFailure& failure) {
                                return std::unexpected(std::move(failure.error));
                            } catch (const std::bad_alloc&) {
                                return std::unexpected(Error{ErrorCode::limit, {}});
                            }
                        };
                        visit_inline(text->column, matches, [](std::size_t) noexcept {});
                        return;
                    }
                }
                with_select_residual(residual,
                                     executable_scalar_predicate(prepared, statement.where, residual), visit);
            }
        };
        PagedCursorMembership membership;
        const auto count_members = [&](std::size_t maximum, const auto& visit_members) {
            if (!statement.where) {
                const auto admission =
                    maximum == kMaxRows && parameter_count == parameters.size() && terminal_count
                        ? cursor.terminal_count_admission()
                        : std::nullopt;
                const auto reuse = admission && admission->owner.get() == &epoch;
                if (reuse) {
                    const auto cached = std::ranges::find_if(cache.counts, [&](const auto& entry) {
                        return entry && entry->anchor == epoch.anchor() &&
                               entry->catalog == epoch.roots().catalog && entry->table == cursor.table_id() &&
                               !entry->epoch.owner_before(admission->owner) &&
                               !admission->owner.owner_before(entry->epoch) &&
                               entry->page_allowance <= admission->page_reads &&
                               entry->visit_allowance <= admission->row_visits;
                    });
                    if (cached != cache.counts.end()) {
                        return (*cached)->rows;
                    }
                }
                const auto constructed = reuse ? cursor.terminal_constructed_count() : std::nullopt;
                const auto count = constructed ? *constructed : checked_result(cursor.count());
                if (count > maximum) {
                    fail("window result exceeds row or cell limit", ErrorCode::limit);
                }
                if (reuse) {
                    pending_count = PagedCheckedCount{
                        epoch.anchor(),   epoch.roots().catalog, cursor.table_id(),    count,
                        admission->owner, admission->page_reads, admission->row_visits};
                }
                return count;
            }
            std::size_t count = 0;
            std::optional<Error> transfer_failure;
            visit_members([&](std::size_t ordinal) {
                if (count == maximum) {
                    fail("window result exceeds row or cell limit", ErrorCode::limit);
                }
                if (!transfer_failure) {
                    if (auto marked = membership.mark(ordinal); !marked) {
                        transfer_failure.emplace(std::move(marked.error()));
                    }
                }
                ++count;
            });
            if (transfer_failure) {
                throw ExecutionFailure{std::move(*transfer_failure)};
            }
            return count;
        };
        const auto count_ordinary = [&](std::size_t maximum) {
            return count_members(maximum, [&](const auto& member) {
                scan([&](const Evaluation&, std::size_t ordinal) {
                    member(ordinal);
                    return true;
                });
            });
        };
        if (!prepared.group_indices.empty()) {
            Table group_table;
            std::vector<Column> columns;
            columns.reserve(prepared.group_indices.size());
            for (const auto ordinal : prepared.group_indices) {
                columns.push_back(table.columns[ordinal]);
            }
            group_table.columns = std::move(columns);
            for (auto& projection : prepared.projections) {
                if (!projection.expression) {
                    projection.column = find_column(group_table, table.columns[projection.column].name);
                }
            }
            const bool unary_bigint =
                prepared.group_indices.size() == 1 && group_table.columns[0].type == SqlType::bigint;
            const auto grouping_epoch =
                projected && unary_bigint && table.columns.size() == 1 &&
                        prepared.group_indices.front() == 0 && !group_table.columns[0].nullable &&
                        !statement.where && !statement.having && !statement.distinct && !statement.offset &&
                        !statement.fetch && offset == 0 && !remaining && parameter_count == parameters.size()
                    ? cursor.registered_epoch().lock()
                    : nullptr;
            const auto cached = [&] {
                if (grouping_epoch.get() != &epoch) {
                    return cache.groupings.end();
                }
                assert(grouping_column);
                const PagedCheckedGrouping::Key key{epoch.anchor(), epoch.roots().catalog, cursor.table_id(),
                                                    *grouping_column};
                const auto found = std::ranges::find_if(cache.groupings, [&](const auto& entry) {
                    return entry && entry->key == key && entry->epoch.lock() == grouping_epoch &&
                           !entry->epoch.owner_before(grouping_epoch) &&
                           !grouping_epoch.owner_before(entry->epoch);
                });
                if (found == cache.groupings.end()) {
                    pending_grouping.emplace(key, grouping_epoch);
                }
                return found;
            }();
            const auto emit = [&](const Row& key, std::size_t count) {
                const InputRows input{std::span<const Row>{&key, 1}};
                const GroupRows group{{}, count};
                const Evaluation evaluation{&group_table, &input, parameters,        &group,
                                            &work,        0,      &prepared.bindings};
                if (selected(statement.having, evaluation)) {
                    append(evaluation);
                }
                return remaining != std::uint64_t{0};
            };
            if (cached == cache.groupings.end()) {
                const auto initial_work = work;
                collect_paged_group_counts(
                    prepared.group_indices, unary_bigint, work,
                    static_cast<std::size_t>(std::min<std::uint64_t>(cursor.row_id_high_water(), kMaxRows)),
                    scan, [&](const Row& key, std::size_t count) {
                        if (pending_grouping) {
                            auto& witness = *pending_grouping;
                            if (witness.size == witness.groups.size()) {
                                pending_grouping.reset();
                            } else {
                                if (witness.size == 0) {
                                    witness.work = initial_work - work;
                                }
                                witness.groups[witness.size++] = {std::get<std::int64_t>(key.values[0]),
                                                                  count};
                            }
                        }
                        return emit(key, count);
                    });
            } else {
                const auto& witness = **cached;
                consume_work(work, witness.work);
                if (witness.size != 0) {
                    Row key;
                    key.values.emplace_back(std::int64_t{});
                    for (const auto& group : std::span{witness.groups}.first(witness.size)) {
                        std::get<std::int64_t>(key.values[0]) = group.key;
                        if (!emit(key, group.count)) {
                            break;
                        }
                    }
                }
            }
        } else if (prepared.group_query) {
            const auto cached = sum_key
                                    ? std::ranges::find_if(cache.sums,
                                                           [&](const auto& entry) {
                                                               return entry && entry->key == *sum_key &&
                                                                      entry->epoch.lock() == sum_epoch &&
                                                                      !entry->epoch.owner_before(sum_epoch) &&
                                                                      !sum_epoch.owner_before(entry->epoch);
                                                           })
                                    : cache.sums.end();
            const auto* retained = cached == cache.sums.end() ? nullptr : &**cached;
            const auto initial_work = work;
            std::optional<std::int64_t> speculative_sum;
            const auto count = [&] {
                if (retained) {
                    return retained->count;
                }
                if (sum_key && projected && table.columns.size() == 1 && bigint->column == 0) {
                    speculative_sum.emplace(0);
                    return count_members(kMaxRows, [&](const auto& member) {
                        const auto debit = bigint->work();
                        with_nonnullable_bigint_matcher(*bigint, [&](const auto& matches) {
                            std::int64_t value = 0;
                            std::size_t ordinal = 0;
                            while (checked_result(cursor.next_projected_bigint_into(value))) {
                                consume_work(work, debit);
                                if (matches(value)) {
                                    member(ordinal);
                                    if (speculative_sum) {
                                        if (bigint_add_fits(*speculative_sum, value)) {
                                            *speculative_sum += value;
                                        } else {
                                            speculative_sum.reset();
                                        }
                                    }
                                }
                                ++ordinal;
                                finish_scan_step(file_gate);
                            }
                        });
                    });
                }
                return count_ordinary(kMaxRows);
            }();
            if (retained) {
                consume_work(work, retained->filter_work);
            }
            const auto filter_work = initial_work - work;
            const PagedGroupRows input{
                cursor,
                membership,
                projected,
                file_gate,
                {},
                speculative_sum && count != 0 && cursor.completed_projected_replay_fits() ? speculative_sum
                                                                                          : std::nullopt};
            if (retained && count != 0) {
                input.bigint_sums.resize(table.columns.size());
                input.bigint_sums[bigint->column].emplace(Value{retained->total}, retained->fold_work);
            }
            const GroupRows group{{}, count, nullptr, &input};
            Evaluation evaluation{&table, nullptr, parameters, &group, &work, kNoRow, &prepared.bindings};
            if (selected(statement.having, evaluation)) {
                if (ranked) {
                    consume_work(work, 1);
                    evaluation.window_row = 0;
                }
                append(evaluation);
                if (sum_key && !retained) {
                    if (count == 0) {
                        pending_sum = PagedCheckedSum{*sum_key, sum_epoch, count, 0, filter_work, 0};
                    } else if (!input.bigint_sums.empty()) {
                        const auto& fold = input.bigint_sums[bigint->column];
                        if (fold && std::holds_alternative<std::int64_t>(fold->value)) {
                            pending_sum = PagedCheckedSum{*sum_key,    sum_epoch,
                                                          count,       std::get<std::int64_t>(fold->value),
                                                          filter_work, fold->work};
                        }
                    }
                }
            }
        } else if (ranked) {
            static_assert(kMaxQueryRows <= kMaxQueryCells);
            const auto count = count_ordinary(kMaxQueryRows);
            consume_work(work, count);
            std::size_t ordinal = 0;
            PagedGroupRows{cursor, membership, projected, file_gate}.for_each(
                count, [&](const InputRows& input, std::size_t row) {
                    const Evaluation evaluation{&table,   &input, parameters,         nullptr,
                                                &work,    row,    &prepared.bindings, nullptr,
                                                ordinal++};
                    append(evaluation);
                    return remaining != std::uint64_t{0};
                });
        } else if (pair_point) {
            const auto row = checked_result(std::move(cursor).find_bigint_pair_terminal(*pair_point));
            if (row) {
                const InputRows input{std::span<const Row>{&*row, 1}};
                append(Evaluation{&table, &input, parameters, nullptr, &work, 0, &prepared.bindings});
            }
        } else if (point) {
            const auto row = checked_result(
                parameter_count == parameters.size() && std::holds_alternative<std::string>(*point)
                    ? std::move(cursor).find_primary(*point, cache.text_primary_gaps, pending_text_gap)
                    : cursor.find_primary(*point));
            if (row) {
                const InputRows input{std::span<const Row>{&*row, 1}};
                append(Evaluation{&table, &input, parameters, nullptr, &work, 0, &prepared.bindings});
            }
        } else if (ordered_key && table.columns.size() <= storage::paged::kMaxInlineBigintRowColumns) {
            const auto& key = *ordered_key;
            const RangeEndpoints bounds{key.lower, key.upper};
            const BoundSelectRange range{key.primary, key.lower_inclusive, key.upper_inclusive, bounds};
            std::array<std::int64_t, storage::paged::kMaxInlineBigintRowColumns> scratch{};
            const auto cells = std::span{scratch}.first(table.columns.size());
            const auto project = [&] {
                Row row;
                row.values.reserve(cells.size());
                for (const auto cell : cells) {
                    row.values.emplace_back(cell);
                }
                const InputRows input{std::span<const Row>{&row, 1}};
                append(Evaluation{&table, &input, parameters, nullptr, &work, 0, &prepared.bindings});
            };
            const auto& narrow = ordered_narrow;
            const auto bind_monotone = [&] {
                std::optional<PagedOrderedRange::Monotone> monotone;
                if (pending && !key.descending && key.offset == 0 && !key.fetch) {
                    const auto owner = cursor.registered_epoch();
                    if (owner.lock().get() == &epoch) {
                        monotone.emplace(owner, 0);
                    }
                }
                return monotone;
            };
            const auto try_constructed_window = [&] {
                if (!narrow || key.descending || key.offset != 0 || key.fetch) {
                    return false;
                }
                const auto window = cursor.constructed_range(*narrow);
                if (!window || window->live > work / BoundSelectRange::kWork) {
                    return false;
                }
                const WorkRange matches{0, window->end - window->begin};
                if (!DirectWindowPlan::admit(matches, matches, prepared.projections.size(), 1,
                                             window->live * BoundSelectRange::kWork, work)) {
                    return false;
                }
                const auto selected_rows = cursor.read_constructed_range(*narrow, *window);
                if (!selected_rows || selected_rows->width != table.columns.size() ||
                    selected_rows->size() != matches.end) {
                    return false;
                }
                consume_work(work, window->begin * BoundSelectRange::kWork);
                std::array<std::int64_t, PagedJoinRangeCache::kMaxProjections> projected_cells{};
                const auto output = std::span{projected_cells}.first(prepared.projections.size());
                for (std::size_t ordinal = 0; ordinal < selected_rows->size(); ++ordinal) {
                    consume_work(work, BoundSelectRange::kWork);
                    admit_select_row(staged_rows.size(), output.size());
                    consume_work(work, output.size());
                    const auto row = selected_rows->row(ordinal);
                    for (std::size_t lane = 0; lane < output.size(); ++lane) {
                        output[lane] = row[prepared.projections[lane].column];
                    }
                    record_row(std::span<const std::int64_t>{output}, output.size() * kCatalogBigintCellBytes,
                               {});
                }
                consume_work(work, (window->live - window->end) * BoundSelectRange::kWork);
                if (auto monotone = bind_monotone()) {
                    monotone->live = window->live;
                    pending->monotone = std::move(monotone);
                }
                return true;
            };
            if (!try_constructed_window()) {
                constexpr std::size_t kMinSelectiveColumns = 8;
                if (narrow && (typed_ordered_range || (!projected && cells.size() >= kMinSelectiveColumns))) {
                    using Step = PagedTableCursor::DenseBigintStep;
                    const auto key_slot = projected
                                              ? find_column(table, cursor.schema().columns[key.primary].name)
                                              : key.primary;
                    const auto scan_range = [&](const auto& read_range) {
                        auto monotone = bind_monotone();
                        std::int64_t previous = 0;
                        const auto consolidated = cursor.consolidated_rows();
                        for (;;) {
                            const auto step = checked_result(read_range());
                            if (step == Step::end) {
                                break;
                            }
                            consume_work(work, BoundSelectRange::kWork);
                            if (monotone) {
                                const auto value = cells[key_slot];
                                if ((monotone->live != 0 && value <= previous) ||
                                    (consolidated != 0 && monotone->live == consolidated)) {
                                    monotone.reset();
                                } else {
                                    previous = value;
                                    ++monotone->live;
                                }
                            }
                            if (step == Step::selected) {
                                project();
                            }
                            finish_scan_step(file_gate);
                        }
                        if (monotone) {
                            pending->monotone = std::move(monotone);
                        }
                    };
                    if (projected) {
                        if (auto admitted = cursor.prepare_projected_dense_range(*narrow); !admitted) {
                            throw ExecutionFailure{std::move(admitted.error())};
                        }
                        scan_range([&] { return cursor.next_projected_dense_range(cells); });
                    } else {
                        scan_range([&] { return cursor.next_dense_bigints(cells, *narrow); });
                    }
                } else if (projected) {
                    scan(
                        [&](const Evaluation& evaluation, std::size_t) {
                            append(evaluation);
                            return remaining != std::uint64_t{0};
                        },
                        true);
                } else {
                    while (checked_result(cursor.next_dense_bigints(cells))) {
                        consume_work(work, BoundSelectRange::kWork);
                        if (range.matches_bigint(cells[key.primary], bounds)) {
                            project();
                        }
                        finish_scan_step(file_gate);
                    }
                }
            }
        } else if (!projected && bigint && !distinct_rows &&
                   cursor.row_id_high_water() >= DeltaRows::kRowsPerBlock &&
                   table.columns.size() <= storage::paged::kMaxInlineBigintRowColumns &&
                   prepared.projections.size() <= storage::paged::kMaxInlineBigintRowColumns &&
                   cursor.supports_projected_bigints(
                       PagedTableCursor::BigintProjection::include_row_records) &&
                   std::ranges::none_of(prepared.projections, &SelectProjection::expression)) {
            static_assert(kMaxQueryCells <= kMaxQueryBytes / kCatalogBigintCellBytes);
            std::array<std::int64_t, storage::paged::kMaxInlineBigintRowColumns> source_scratch{};
            std::array<std::int64_t, storage::paged::kMaxInlineBigintRowColumns> output_scratch{};
            const auto source = std::span{source_scratch}.first(table.columns.size());
            const auto output = std::span{output_scratch}.first(prepared.projections.size());
            const auto debit = bigint->work();
            with_nonnullable_bigint_matcher(*bigint, [&](const auto& matches) {
                while (const auto row = checked_result(cursor.next_dense_bigint_source(source))) {
                    const auto more = std::visit(
                        [&](auto cells) {
                            const auto cell = [&](std::size_t column) -> std::int64_t {
                                if constexpr (std::same_as<decltype(cells),
                                                           storage::paged::CheckedInlineBigintStream>) {
                                    return checked_result(cells.at(column));
                                } else {
                                    return cells[column];
                                }
                            };
                            consume_work(work, debit);
                            if (!matches(cell(bigint->column))) {
                                return true;
                            }
                            if (prepared.streaming && offset != 0) {
                                --offset;
                                return true;
                            }
                            admit_select_row(staged_rows.size(), output.size());
                            // The complete checked row and fixed cell bound prove every direct lane and byte debit.
                            consume_work(work, output.size());
                            for (std::size_t index = 0; index < output.size(); ++index) {
                                output[index] = cell(prepared.projections[index].column);
                            }
                            record_row(std::span<const std::int64_t>{output},
                                       output.size() * kCatalogBigintCellBytes, {});
                            return remaining != std::uint64_t{0};
                        },
                        *row);
                    if (!more) {
                        break;
                    }
                    finish_scan_step(file_gate);
                }
            });
        } else if (dense_identity_row) {
            static_assert(kMaxQueryCells <= kMaxQueryBytes / kCatalogBigintCellBytes);
            std::array<std::int64_t, storage::paged::kMaxInlineBigintRowColumns> scratch{};
            const auto cells = std::span{scratch}.first(table.columns.size());
            while (checked_result(cursor.next_dense_bigints(cells))) {
                if (prepared.streaming && offset != 0) {
                    --offset;
                    finish_scan_step(file_gate);
                    continue;
                }
                admit_select_row(staged_rows.size(), cells.size());
                // Cell admission proves that all fixed-size result bytes fit before the bulk debit.
                consume_work(work, cells.size());
                record_row(std::span<const std::int64_t>{cells}, cells.size() * kCatalogBigintCellBytes, {});
                if (remaining == std::uint64_t{0}) {
                    break;
                }
                finish_scan_step(file_gate);
            }
        } else if (owns_identity_row) {
            while (auto row = checked_result(cursor.next())) {
                if (prepared.streaming && offset != 0) {
                    --offset;
                    finish_scan_step(file_gate);
                    continue;
                }
                admit_select_row(staged_rows.size(), prepared.projections.size());
                if (row->values.size() != prepared.projections.size()) {
                    fail("paged cursor row differs from its bound projection", ErrorCode::corruption);
                }
                const auto budget = kMaxQueryBytes - result_bytes;
                std::size_t row_bytes = 0;
                for (const auto& cell : row->values) {
                    consume_work(work, 1);
                    account_select_cell(cell, budget, row_bytes);
                }
                record_row(std::move(*row), row_bytes, {});
                if (remaining == std::uint64_t{0}) {
                    break;
                }
                finish_scan_step(file_gate);
            }
        } else {
            scan(
                [&](const Evaluation& evaluation, std::size_t) {
                    append(evaluation);
                    return remaining != std::uint64_t{0};
                },
                true);
        }
        // Terminal handoff. The cursor is quiescent and every remaining row, key and spool is
        // statement-private. The caller retains its epoch and lane until completion, including
        // on late rejection. Only the disjoint bindings member is accessible to the writer.
        if (file_gate) {
            assert(file_gate->access.owns_lock());
            file_gate->access.unlock();
#ifdef GLIFISTORE_VFS_FAULT_TESTING
            group_commit_testing::observe_detached();
#endif
        }
        distinct_rows.reset();
        if (!prepared.streaming) {
            staged_rows.order_and_slice(offset, remaining, work);
        } else if (statement.distinct && offset != 0) {
            const auto slice = slice_window({0, staged_rows.size()}, offset, std::nullopt);
            staged_rows.skip(slice.begin);
        }
        retain_paged_ordered_window(pending, staged_rows, result.rows, work);
        staged_rows.finish();
    }
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    if (pending) {
        static_assert(std::is_nothrow_move_constructible_v<PagedOrderedRange>);
        ranges.entries[ranges.next].emplace(std::move(*pending));
        ranges.next = (ranges.next + 1) % ranges.entries.size();
    }
    if (pending_count) {
        cache.counts[cache.next_count] = pending_count;
        cache.next_count = (cache.next_count + 1) % cache.counts.size();
    }
    if (pending_sum) {
        cache.sums[cache.next_sum] = pending_sum;
        cache.next_sum = (cache.next_sum + 1) % cache.sums.size();
    }
    if (pending_grouping) {
        cache.groupings[cache.next_grouping] = pending_grouping;
        cache.next_grouping = (cache.next_grouping + 1) % cache.groupings.size();
    }
    if (pending_text_gap) {
        auto& gaps = cache.text_primary_gaps;
        gaps.gaps[gaps.next] = std::move(pending_text_gap);
        gaps.next = (gaps.next + 1) % gaps.gaps.size();
    }
    return result;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {
    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Bind a keyed row edit and own its replacements and encoded size totals.
[[nodiscard]] Result<std::optional<MemoryPointUpdate>>
prepare_memory_point(const Table& table, const sql::Update& statement,
                     std::span<const Value> parameters) try {
    const auto ordered_base = table.base && table.delta.empty() && table.delta.stores_bigints()
                                  ? ordered_bigint_primary_column(table)
                                  : std::nullopt;
    const auto* key = ordered_base ? primary_point_argument(table, *ordered_base, statement.where, parameters,
                                                            nullptr, nullptr)
                                   : memory_point_key(table, statement.where, parameters);
    const auto composite = key ? std::nullopt : bind_composite_point_key(table, statement.where, parameters);
    if ((!key && !composite) || statement.assignments.empty()) {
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
    const auto primary =
        ordered_base ? *ordered_base : (key ? table.memory_primary_key->column : kMaxColumns);
    bind_update(statement, table, parameters, parameter_count, bindings, [&](std::size_t column) {
        // A key write must validate the completed tuple against the entire successor.
        writes_key = writes_key || column == primary ||
                     (composite && std::ranges::find(table.primary_key_columns, column) !=
                                       table.primary_key_columns.end());
        if (multiple) {
            multiple->push_back(MemoryPointCell{.column = column});
        } else {
            std::get<MemoryPointCell>(plan.replacements).column = column;
        }
    });
    if (writes_key) {
        return std::nullopt;
    }
    const auto row_count = ordered_base ? table.base->row_count : table.delta.size();
    const auto probe = [&]() noexcept {
        if (ordered_base) {
            std::optional<std::size_t> row;
            if (const auto* integer = std::get_if<std::int64_t>(key)) {
                const auto ordinal = ordered_bigint_bound(table, *ordered_base, *integer);
                if (ordinal < row_count && table.base->bigint_cell_at(ordinal, *ordered_base) == *integer) {
                    row = ordinal;
                }
            }
            return MemoryPrimaryKeyProbe{true, row};
        }
        return composite ? composite->probe(table) : probe_nullable_memory_primary_key(table, *key);
    }();
    if (!probe.admitted) {
        return std::nullopt;
    }

    std::size_t work_budget = kStatementWorkBudget;
    const auto predicate_work = composite ? composite->work() : kComparisonPredicateWork;
    plan.row = probe.row;
    const auto edits = plan.edits();
    std::size_t prefix = 0;
    if (plan.row) {
        prefix = *plan.row + 1;
        // Settle all preceding predicates before evaluating the matched row's RHS.
        consume_work(work_budget, predicate_work * prefix);
        const InputRows input{table.base.get(), table.delta};
        const Evaluation context{&table, &input, parameters, nullptr, &work_budget, *plan.row, &bindings};
        auto replacement_text_budget = kMaxStatementTextBytes;
        for (std::size_t index = 0; index < edits.size(); ++index) {
            auto& target = edits[index];
            target.value =
                evaluate_update_value(statement.assignments[index], index, table.columns[target.column],
                                      context, replacement_text_budget);
        }
    }
    consume_work(work_budget, predicate_work * (row_count - prefix));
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
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return failure_with_optional_text(ErrorCode::limit, "insufficient memory to prepare point UPDATE");
}

/// Bind, locate and charge the ordinary predicate before returning the row's encoded extent.
Result<std::optional<MemoryPointDelete>> prepare_memory_delete(const Table& table,
                                                               const sql::Delete& statement,
                                                               std::span<const Value> parameters) try {
    const auto* key = memory_point_key(table, statement.where, parameters);
    const auto composite = key ? std::nullopt : bind_composite_point_key(table, statement.where, parameters);
    if (!key && !composite) {
        return std::nullopt;
    }
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    std::size_t parameter_count = 0;
    ExpressionBindings bindings;
    bind_predicate(statement.where, table, parameters, parameter_count, bindings);
    std::size_t composite_rank = 0;
    const auto probe =
        composite ? composite->probe(table, &composite_rank) : probe_nullable_memory_primary_key(table, *key);
    if (!probe.admitted) {
        return std::nullopt;
    }
    std::size_t work_budget = kStatementWorkBudget;
    const auto predicate_work = composite ? composite->work() : kComparisonPredicateWork;
    consume_work(work_budget, predicate_work * table.delta.size());
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }

    MemoryPointDelete plan{.row = probe.row};
    if (plan.row) {
        if (composite) {
            plan.composite_rank = composite_rank;
        }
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
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {
    return failure_with_optional_text(ErrorCode::limit, "insufficient memory to prepare point DELETE");
}

namespace {

/// Validate exact TEXT and BIGINT arguments, computing their canonical extent in the same pass.
[[nodiscard]] std::optional<std::size_t> admit_boxed_append(const sql::Insert& statement,
                                                            std::span<const Value> parameters,
                                                            std::span<const Column> columns,
                                                            std::size_t text_key,
                                                            const std::string* previous) noexcept {
    if (!std::ranges::all_of(columns, [](const Column& column) {
            return column.type == SqlType::text || column.type == SqlType::bigint;
        })) {
        return std::nullopt;
    }
    auto text_budget = kMaxStatementTextBytes;
    std::size_t bytes = 0;
    constexpr auto text_header_bytes = kCatalogValueTagBytes + sizeof(std::uint32_t);
    static_assert(text_header_bytes <= kCatalogBigintCellBytes);
    static_assert(kStatementWorkBudget <= (std::numeric_limits<std::size_t>::max() - kMaxStatementTextBytes) /
                                              kCatalogBigintCellBytes);
    const auto admit = [&](const Value& value, std::size_t index) noexcept {
        const auto& column = columns[index];
        if (column.type == SqlType::text) {
            if (const auto* text = std::get_if<std::string>(&value)) {
                if (text->size() > kMaxTextBytes || text->size() > text_budget ||
                    (column.max_length != 0 && text->size() > column.max_length)) {
                    return false;
                }
                if (index == text_key) {
                    if (previous && !(*previous < *text)) {
                        return false;
                    }
                    previous = text;
                }
                text_budget -= text->size();
                bytes += text_header_bytes + text->size();
                return true;
            }
        } else if (std::holds_alternative<std::int64_t>(value)) {
            bytes += kCatalogBigintCellBytes;
            return true;
        }
        if (column.nullable && index != text_key && std::holds_alternative<std::monostate>(value)) {
            bytes += kCatalogValueTagBytes;
            return true;
        }
        return false;
    };
    if (!admit_positional_append(statement, parameters, columns.size(), admit)) {
        return std::nullopt;
    }
    return bytes;
}

/// Compare one existing tuple against an incoming row after resolving its logical ordinal once.
std::partial_ordering compare_composite_append_row(const Table& table, std::size_t old_row,
                                                   std::span<const Value> incoming) {
    if (table.delta.stores_bigints()) {
        const auto cells = table.delta.bigints_at(old_row);
        return compare_composite_key_members(
            table.primary_key_columns, [&](std::size_t column) -> std::partial_ordering {
                return cells[column] <=> std::get<std::int64_t>(incoming[column]);
            });
    }
    const auto cells = table.delta[old_row];
    return compare_composite_key_members(
        table.primary_key_columns, [&](std::size_t column) { return cells[column] <=> incoming[column]; });
}

/// Find the insertion rank in the remaining old suffix and reject equality along the search.
template <typename Compare>
    requires std::same_as<std::invoke_result_t<const Compare&, std::size_t>, std::partial_ordering>
std::optional<std::size_t> find_composite_append_rank(std::size_t start, std::size_t end,
                                                      const Compare& compare) {
    static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / 2);
    if (start == end) {
        return start;
    }
    const auto first = compare(start);
    if (first == 0) {
        return std::nullopt;
    }
    if (first > 0) {
        return start;
    }

    auto lower = start + 1;
    auto upper = end;
    // Exponential steps skip runs between nearby incoming keys without rereading their TEXT.
    for (std::size_t step = 1; step < end - start; step *= 2) {
        const auto rank = start + step;
        const auto order = compare(rank);
        if (order == 0) {
            return std::nullopt;
        }
        if (order > 0) {
            upper = rank;
            break;
        }
        lower = rank + 1;
    }
    while (lower < upper) {
        const auto middle = std::midpoint(lower, upper);
        const auto order = compare(middle);
        if (order == 0) {
            return std::nullopt;
        }
        if (order < 0) {
            lower = middle + 1;
        } else {
            upper = middle;
        }
    }
    return lower;
}

constexpr std::size_t kMaxAppendPartitions = 16;
constexpr std::size_t kMinimumAppendPartitionRows = 128;
constexpr std::size_t kMinimumAppendPartitionCells = 1024;

struct CompositeAppendSchedule {
    concurrency::ParallelExecutor* executor = nullptr;
    std::size_t partitions = 1;
};

/// Keep worker admission proportional to incoming keys and bounded by the database's owner.
CompositeAppendSchedule composite_append_schedule(DatabaseState* workers, std::size_t rows,
                                                  std::size_t key_cells) {
    if (!workers || workers->max_workers < 2 ||
        key_cells < workers->parallel_thresholds.append_preparation_min_key_cells) {
        return {};
    }
    const auto partitions = std::bit_floor(
        std::min({workers->max_workers, kMaxAppendPartitions, rows / kMinimumAppendPartitionRows,
                  key_cells / kMinimumAppendPartitionCells}));
    if (partitions < 2) {
        return {};
    }
    if (const auto executor = acquire_executor(*workers); executor) {
        return {*executor, partitions};
    }
    return {};
}

enum class AppendOrder : std::uint8_t { strict, duplicate, inverted };

/// Settle the same first input pair across schedules.
template <typename Compare>
    requires std::same_as<std::invoke_result_t<const Compare&, std::size_t, std::size_t>,
                          std::partial_ordering>
AppendOrder classify_append_order(std::size_t count, CompositeAppendSchedule schedule,
                                  const Compare& compare) {
    const auto classify = [&](std::size_t first, std::size_t end) {
        for (auto ordinal = first; ordinal < end; ++ordinal) {
            const auto order = compare(ordinal - 1, ordinal);
            if (order >= 0) {
                return order == 0 ? AppendOrder::duplicate : AppendOrder::inverted;
            }
        }
        return AppendOrder::strict;
    };
    if (!schedule.executor) {
        return classify(1, count);
    }
    constexpr std::size_t prefix = 32;
    if (const auto order = classify(1, prefix); order != AppendOrder::strict) {
        return order;
    }
    const WorkRanges ranges{count - prefix, schedule.partitions};
    std::array<AppendOrder, kMaxAppendPartitions> outcomes{};
    const auto completed = schedule.executor->parallel_for(ranges.count(), [&](std::size_t index) {
        const auto range = ranges.range(index);
        outcomes[index] = classify(prefix + range.begin, prefix + range.end);
    });
    if (!completed) {
        return classify(prefix, count);
    }
    for (const auto order : std::span{outcomes}.first(ranges.count())) {
        if (order != AppendOrder::strict) {
            return order;
        }
    }
    return AppendOrder::strict;
}

/// Sort disjoint runs, then merge adjacent runs through one reusable ordinal buffer.
template <typename Less>
    requires std::predicate<const Less&, std::uint32_t, std::uint32_t>
void sort_append_ordinals(std::vector<std::uint32_t>& order, CompositeAppendSchedule schedule,
                          const Less& less) {
    if (!schedule.executor) {
        std::ranges::sort(order, less);
        return;
    }
    std::vector<std::uint32_t> scratch;
    try {
        scratch.resize(order.size());
    } catch (const std::bad_alloc&) {
        std::ranges::sort(order, less);
        return;
    }
    const WorkRanges ranges{order.size(), schedule.partitions};
    const auto sorted = schedule.executor->parallel_for(ranges.count(), [&](std::size_t index) {
        const auto range = ranges.range(index);
        std::ranges::sort(std::span{order}.subspan(range.begin, range.end - range.begin), less);
    });
    if (!sorted) {
        std::ranges::sort(order, less);
        return;
    }
    for (std::size_t width = 1; width < ranges.count(); width *= 2) {
        const auto pairs = ranges.count() / (2 * width);
        const auto merge = [&](std::size_t index) {
            const auto first = index * 2 * width;
            const auto begin = ranges.range(first).begin;
            const auto middle = ranges.range(first + width).begin;
            const auto end = ranges.range(first + 2 * width - 1).end;
            const auto cells = std::span<const std::uint32_t>{order};
            std::ranges::merge(cells.subspan(begin, middle - begin), cells.subspan(middle, end - middle),
                               std::span{scratch}.subspan(begin).begin(), less);
        };
        if (pairs == 1 || !schedule.executor->parallel_for(pairs, merge)) {
            for (std::size_t index = 0; index < pairs; ++index) {
                merge(index);
            }
        }
        order.swap(scratch);
    }
}

/// Extend encounter order or merge only the incoming key order with the checked predecessor.
template <typename ReadRow>
    requires std::same_as<std::invoke_result_t<const ReadRow&, std::size_t>, std::span<const Value>>
std::optional<MemoryKeyOrder> prepare_composite_append_order(const Table& table, const MemoryKeyOrder& prior,
                                                             std::size_t count, const ReadRow& read_row,
                                                             DatabaseState* write_workers) try {
    static_assert(kMaxRows <= std::numeric_limits<std::uint32_t>::max());
    assert(!table.base && !table.primary_key_columns.empty() && prior.row_count == table.delta.size());
    if (count == 0) {
        return prior;
    }
    const auto compare_incoming = [&](std::size_t left, std::size_t right) {
        const auto first = read_row(left);
        const auto second = read_row(right);
        return compare_composite_key_members(
            table.primary_key_columns, [&](std::size_t column) { return first[column] <=> second[column]; });
    };
    const std::size_t previous = prior.row_count;
    const auto total = static_cast<std::uint32_t>(previous + count);
    std::optional<AppendOrder> tail_order;
    if (prior.ordered()) {
        const auto boundary = previous == 0 ? std::partial_ordering::less
                                            : compare_composite_append_row(table, previous - 1, read_row(0));
        if (boundary == 0) {
            return std::nullopt;
        }
        if (boundary < 0) {
            // Extending encounter order needs one adjacent check and no worker or ordinal buffer.
            tail_order = classify_append_order(count, {}, compare_incoming);
            if (*tail_order == AppendOrder::strict) {
                return MemoryKeyOrder{.row_count = total};
            }
            if (*tail_order == AppendOrder::duplicate) {
                return std::nullopt;
            }
        }
    }
    // The staged row limit already bounds this smaller key-cell extent.
    const auto schedule =
        composite_append_schedule(write_workers, count, count * table.primary_key_columns.size());
    const auto order_kind =
        tail_order ? *tail_order : classify_append_order(count, schedule, compare_incoming);
    if (order_kind == AppendOrder::duplicate) {
        return std::nullopt;
    }
    const bool sorted = order_kind == AppendOrder::strict;
    std::vector<std::uint32_t> incoming_order;
    if (!sorted) {
        incoming_order.resize(count);
        std::iota(incoming_order.begin(), incoming_order.end(), std::uint32_t{0});
        sort_append_ordinals(incoming_order, schedule, [&](std::uint32_t left, std::uint32_t right) {
            return compare_incoming(left, right) < 0;
        });
        if (std::ranges::adjacent_find(incoming_order, [&](std::uint32_t left, std::uint32_t right) {
                return compare_incoming(left, right) == 0;
            }) != incoming_order.end()) {
            return std::nullopt;
        }
        if (previous == 0) {
            return MemoryKeyOrder{
                .row_count = total,
                .order = std::make_shared<const std::vector<std::uint32_t>>(std::move(incoming_order))};
        }
    }

    const auto incoming_at = [&](std::size_t index) -> std::size_t {
        return sorted ? index : incoming_order[index];
    };
    const auto position = [&](WorkRange old, std::size_t ordinal) {
        const auto cells = read_row(ordinal);
        return find_composite_append_rank(old.begin, old.end, [&](std::size_t candidate) {
            return compare_composite_append_row(table, prior.live_ordinal(candidate), cells);
        });
    };
    const auto merge_slice = [&](WorkRange incoming, WorkRange old, const auto& copy_old,
                                 const auto& emit_new) {
        auto next = old.begin;
        for (auto index = incoming.begin; index < incoming.end; ++index) {
            const auto ordinal = incoming_at(index);
            const auto rank = position({next, old.end}, ordinal);
            if (!rank) {
                return false;
            }
            // The skipped interval is strictly smaller than the next tuple.
            copy_old(next, *rank);
            emit_new(static_cast<std::uint32_t>(previous + ordinal));
            next = *rank;
        }
        copy_old(next, old.end);
        return true;
    };
    if (schedule.executor && previous > 0) {
        try {
            const WorkRanges ranges{count, schedule.partitions};
            std::array<std::size_t, kMaxAppendPartitions + 1> boundaries{};
            boundaries[ranges.count()] = previous;
            for (std::size_t index = 1; index < ranges.count(); ++index) {
                const auto rank =
                    position({boundaries[index - 1], previous}, incoming_at(ranges.range(index).begin));
                if (!rank) {
                    return std::nullopt;
                }
                boundaries[index] = *rank;
            }
            auto merged = std::make_shared<std::vector<std::uint32_t>>(total);
            std::array<bool, kMaxAppendPartitions> accepted{};
            const auto completed = schedule.executor->parallel_for(ranges.count(), [&](std::size_t index) {
                const auto incoming = ranges.range(index);
                const WorkRange old{boundaries[index], boundaries[index + 1]};
                auto output = std::span{*merged}.subspan(incoming.begin + old.begin,
                                                         incoming.end - incoming.begin + old.end - old.begin);
                const auto copy_old = [&](std::size_t from, std::size_t to) {
                    if (prior.order && !prior.deletions) {
                        std::ranges::copy(std::span{*prior.order}.subspan(from, to - from), output.begin());
                    } else {
                        for (auto rank = from; rank < to; ++rank) {
                            output[rank - from] = prior.live_ordinal(rank);
                        }
                    }
                    output = output.subspan(to - from);
                };
                const auto emit_new = [&](std::uint32_t ordinal) {
                    output.front() = ordinal;
                    output = output.subspan(1);
                };
                accepted[index] = merge_slice(incoming, old, copy_old, emit_new);
            });
            if (completed) {
                if (!std::ranges::all_of(std::span{accepted}.first(ranges.count()), std::identity{})) {
                    return std::nullopt;
                }
                return MemoryKeyOrder{.row_count = total, .order = std::move(merged)};
            }
        } catch (const std::bad_alloc&) {
            // The serial merge can still prepare a correctly bounded ordinal vector.
        }
    }

    auto merged = std::make_shared<std::vector<std::uint32_t>>();
    merged->reserve(total);
    const auto append_prior = [&](std::size_t from, std::size_t to) {
        if (prior.order && !prior.deletions) {
            const auto part = std::span{*prior.order}.subspan(from, to - from);
            merged->insert(merged->end(), part.begin(), part.end());
        } else {
            for (auto rank = from; rank < to; ++rank) {
                merged->push_back(prior.live_ordinal(rank));
            }
        }
    };
    if (!merge_slice({0, count}, {0, previous}, append_prior,
                     [&](std::uint32_t ordinal) { merged->push_back(ordinal); })) {
        return std::nullopt;
    }
    return MemoryKeyOrder{.row_count = total, .order = std::move(merged)};
} catch (const std::bad_alloc&) {

    // Retaining a new permutation is speculative. Ordinary validation owns the diagnostic.
    return std::nullopt;
}

} // namespace

/// Stage an append and borrow positional BIGINT values when admissible.
[[nodiscard]] Result<std::optional<AppendBatch>>
prepare_catalog_append(const Table& table, const sql::Insert& statement, std::span<const Value> parameters,
                       bool ordered_prefix, DatabaseState* write_workers, const QueryResult* selected) {
    const bool composite = !table.primary_key_columns.empty();
    const auto* existing = composite ? checked_composite_key_order(table) : nullptr;
    if (composite && (table.base || (!existing && !table.delta.empty()))) {
        return std::nullopt;
    }
    const MemoryKeyOrder empty_order{};
    const auto& prior = existing ? *existing : empty_order;
    const auto primary =
        composite ? table.columns.end() : std::ranges::find(table.columns, true, &Column::primary_key);
    const bool keyed = primary != table.columns.end();
    if (table.columns.empty() ||
        (keyed && (table.base || (primary->type != SqlType::bigint && primary->type != SqlType::text)))) {
        return std::nullopt;
    }
    // The existing candidate passed catalog validation, which bounds sums and width.
    const auto previous_rows = table.delta.size() + (table.base ? table.base->row_count : 0);
    const auto row_limit = std::min(kMaxRows, kMaxCells / table.columns.size());
    if (previous_rows > row_limit || insert_row_count(statement, selected) > row_limit - previous_rows) {
        return std::nullopt;
    }
    const auto key_index = static_cast<std::size_t>(primary - table.columns.begin());
    const bool text_key = keyed && primary->type == SqlType::text;
    const std::string* last_text = nullptr;
    const auto accept_text = [](const std::string*& previous, const std::string& value) {
        if (previous && !(*previous < value)) {
            return false;
        }
        previous = &value;
        return true;
    };
    std::optional<std::int64_t> previous;
    const auto accept_key = [&previous](std::int64_t key) {
        if (previous && key <= *previous) {
            return false;
        }
        previous = key;
        return true;
    };
    if (text_key) {
        if (ordered_prefix && !table.delta.empty()) {
            last_text = &std::get<std::string>(table.delta[table.delta.size() - 1][key_index]);
        } else {
            for (const auto row : table.delta.view()) {
                if (!accept_text(last_text, std::get<std::string>(row[key_index]))) {
                    return std::nullopt;
                }
            }
        }
    } else if (keyed) {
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

    const bool native_arguments =
        table.delta.stores_bigints() ||
        (keyed && !text_key && std::ranges::all_of(table.columns, [](const Column& column) {
             return column.type == SqlType::bigint;
         }));
    const auto width = table.columns.size();
    if (!selected && native_arguments &&
        admit_positional_append(statement, parameters, width, [](const Value& value, std::size_t) noexcept {
            return std::holds_alternative<std::int64_t>(value);
        })) {
        if (keyed) {
            for (auto index = key_index; index < parameters.size(); index += width) {
                if (!accept_key(std::get<std::int64_t>(parameters[index]))) {
                    // Complete validation decides whether an inversion is a duplicate.
                    return std::nullopt;
                }
            }
        }
        auto order = composite ? prepare_composite_append_order(
                                     table, prior, statement.rows.size(),
                                     [&](std::size_t row) { return parameters.subspan(row * width, width); },
                                     write_workers)
                               : std::nullopt;
        if (composite && !order) {
            return std::nullopt;
        }
        static_assert(kMaxCells <= std::numeric_limits<std::size_t>::max() / kCatalogBigintCellBytes);
        return AppendBatch{
            AppendBatch::BorrowedCells{parameters, parameters.size() * kCatalogBigintCellBytes, false},
            std::move(order)};
    }
    if (!selected && (text_key || composite)) {
        const auto bytes =
            admit_boxed_append(statement, parameters, table.columns, text_key ? key_index : width, last_text);
        if (bytes) {
            auto order = composite
                             ? prepare_composite_append_order(
                                   table, prior, statement.rows.size(),
                                   [&](std::size_t row) { return parameters.subspan(row * width, width); },
                                   write_workers)
                             : std::nullopt;
            if (composite && !order) {
                return std::nullopt;
            }
            return AppendBatch{AppendBatch::BorrowedCells{parameters, *bytes, true}, std::move(order)};
        }
    }

    try {
        for (const auto& parameter : parameters) {
            validate_value(parameter);
        }
        std::size_t parameter_count = 0;
        std::vector<Row> rows;
        rows.reserve(insert_row_count(statement, selected));
        evaluate_insert_rows(statement, table, previous_rows, parameters, parameter_count, selected,
                             [&rows](Row&& row) { rows.push_back(std::move(row)); });
        if (keyed) {
            for (const auto& row : rows) {
                const auto& key = row.values[key_index];
                const auto ordered = text_key ? accept_text(last_text, std::get<std::string>(key))
                                              : accept_key(std::get<std::int64_t>(key));
                if (!ordered) {
                    return std::nullopt;
                }
            }
        }
        auto order = composite
                         ? prepare_composite_append_order(
                               table, prior, rows.size(),
                               [&](std::size_t row) { return std::span<const Value>{rows[row].values}; },
                               write_workers)
                         : std::nullopt;
        if (composite && !order) {
            return std::nullopt;
        }
        if (parameter_count != parameters.size()) {
            fail("SQL parameter count mismatch");
        }
        return AppendBatch{std::move(rows), std::move(order)};
    } catch (ExecutionFailure& failure) {
        return std::unexpected(std::move(failure.error));
    }
}

struct PagedInsertRows::State {
    State(std::size_t width, std::size_t count)
        : rows(width, kMaxCatalogBytes, count, nullptr, std::nullopt, 0, nullptr,
               PagedJoinRows::Access::sequential) {}

    PagedJoinRows rows;
    std::size_t ordinal = 0;
    std::uint64_t position = 0;
};

PagedInsertRows::PagedInsertRows(std::unique_ptr<State> state, std::size_t bytes,
                                 std::optional<Error> staging_error) noexcept
    : state_(std::move(state)), encoded_bytes_(bytes), staging_error_(std::move(staging_error)) {}

PagedInsertRows::PagedInsertRows(PagedInsertRows&&) noexcept = default;
PagedInsertRows& PagedInsertRows::operator=(PagedInsertRows&&) noexcept = default;
PagedInsertRows::~PagedInsertRows() = default;

std::optional<Error> PagedInsertRows::take_staging_error() noexcept {
    return std::exchange(staging_error_, std::nullopt);
}

Result<Row> PagedInsertRows::next() try {
    if (!state_ || state_->ordinal == state_->rows.size()) {
        return failure_with_optional_text(ErrorCode::corruption, "paged INSERT source ended early");
    }
    auto row = state_->rows.read_next(state_->ordinal, state_->position);
    ++state_->ordinal;
    return row;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<PagedInsertRows> prepare_paged_insert(const storage::paged::SchemaDefinition& schema,
                                             std::size_t previous_rows, const sql::Insert& statement,
                                             std::span<const Value> parameters) try {
    Table table;
    table.columns = schema.columns;
    std::size_t encoded = 0;
    std::optional<Error> staging_failure;
    std::unique_ptr<PagedInsertRows::State> staged;
    std::size_t parameter_count = 0;
    const auto append = [&](Row&& row) {
        for (const auto& cell : row.values) {
            const auto bytes = encoded_cell_bytes(cell);
            if (encoded > kMaxCatalogBytes || bytes > kMaxCatalogBytes - encoded) {
                encoded = kMaxCatalogBytes + 1;
                break;
            }
            encoded += bytes;
        }
        if (staging_failure || encoded > kMaxCatalogBytes) {
            return;
        }
        try {
            if (!staged) {
                staged =
                    std::make_unique<PagedInsertRows::State>(table.columns.size(), statement.rows.size());
            }
            staged->rows.append(std::move(row));
        } catch (ExecutionFailure& failure) {
            staging_failure.emplace(std::move(failure.error));
        } catch (const std::bad_alloc&) {
            staging_failure.emplace(Error{ErrorCode::limit, {}});
        }
    };
    evaluate_insert_rows(statement, table, previous_rows, parameters, parameter_count, nullptr, append);
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    return PagedInsertRows(std::move(staged), encoded, std::move(staging_failure));
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Bind the ordinary DELETE once. Discard its private selection on the first failure.
Result<PagedDeleteSelection> prepare_paged_delete(PagedTableCursor& cursor, const sql::Delete& statement,
                                                  std::span<const Value> parameters) try {
    Table table;
    table.columns = cursor.schema().columns;
    std::size_t parameter_count = 0;
    ExpressionBindings bindings;
    bind_predicate(statement.where, table, parameters, parameter_count, bindings);
    auto work = kStatementWorkBudget;
    PagedDeleteSelection result;
    const bool dense = std::ranges::all_of(table.columns, ColumnSegment::stores_dense_bigints);
    const auto pair =
        storage::paged::bigint_pair_index_binding(1, 1, table.columns, cursor.schema().primary_key_columns);
    while (auto row = checked_result(cursor.next())) {
        const InputRows input{std::span<const Row>{&*row, 1}};
        const Evaluation context{&table, &input, parameters, nullptr, &work, 0, &bindings};
        assert(result.visited < kMaxRows);
        if (selected(statement.where, context)) {
            if (statement.where) {
                if (!result.removed) {
                    result.removed = std::make_unique<std::bitset<kMaxRows>>();
                }
                (*result.removed)[result.visited] = true;
            }
            ++result.affected;
            // Charge selected cells while the predicate still owns the checked row. Excessive
            // accounting can only decline reuse, never preempt a later predicate diagnostic.
            if (!dense && result.removed_bytes <= kMaxCatalogBytes) {
                const auto bytes = encoded_row_bytes(*row);
                result.removed_bytes = bytes <= kMaxCatalogBytes - result.removed_bytes
                                           ? result.removed_bytes + bytes
                                           : kMaxCatalogBytes + 1;
            }
            if (pair && result.affected == 1) {
                const auto* first = std::get_if<std::int64_t>(&row->values[pair->key_column]);
                const auto* second = std::get_if<std::int64_t>(&row->values[*pair->second_key_column]);
                if (first && second) {
                    result.selected_pair.emplace(cursor.last_row_id(), std::array{*first, *second});
                }
            } else {
                result.selected_pair.reset();
            }
        }
        ++result.visited;
    }
    if (dense) {
        static_assert(kMaxRows <=
                      std::numeric_limits<std::size_t>::max() / kMaxColumns / kCatalogBigintCellBytes);
        result.removed_bytes = result.affected * table.columns.size() * kCatalogBigintCellBytes;
    }
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    return result;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

namespace {

/// Bound the exact visits of the ordinary fixed-width scalar evaluator after binding.
bool fixed_bigint_scalar_work(const sql::Expr& expression, std::span<const Value> parameters,
                              std::size_t depth, std::size_t& remaining) noexcept {
    if (!expression || depth >= kMaxExpressionDepth || remaining == 0) {
        return false;
    }
    --remaining;
    using Kind = sql::Expression::Kind;
    const auto& node = *expression;
    const auto scalar = [](const Value& value) {
        return std::holds_alternative<std::int64_t>(value) || std::holds_alternative<std::monostate>(value);
    };
    if (node.kind == Kind::literal) {
        return node.children.empty() && scalar(node.literal);
    }
    if (node.kind == Kind::parameter) {
        return node.children.empty() && node.parameter_index < parameters.size() &&
               scalar(parameters[node.parameter_index]);
    }
    if (node.kind == Kind::column) {
        return node.children.empty(); // The checked binding has only nonnullable BIGINT columns.
    }
    if (node.kind == Kind::unary && node.children.size() == 1 && (node.name == "+" || node.name == "-")) {
        return fixed_bigint_scalar_work(node.children.front(), parameters, depth + 1, remaining);
    }
    if (node.kind == Kind::binary && node.children.size() == 2 &&
        (node.name == "+" || node.name == "-" || node.name == "*" || node.name == "/")) {
        return fixed_bigint_scalar_work(node.children.front(), parameters, depth + 1, remaining) &&
               fixed_bigint_scalar_work(node.children.back(), parameters, depth + 1, remaining);
    }
    return false;
}

[[nodiscard]] std::optional<std::size_t> fixed_bigint_update_work(const sql::Update& statement,
                                                                  std::span<const Value> parameters,
                                                                  std::size_t max_work) noexcept {
    auto remaining = max_work;
    for (const auto& assignment : statement.assignments) {
        if (!fixed_bigint_scalar_work(assignment.value, parameters, 0, remaining)) {
            return std::nullopt;
        }
    }
    return max_work - remaining;
}

struct BoundPrimaryMutationRange {
    std::int64_t first;
    std::size_t keys;
    std::size_t predicate_work;
};

/// Establish the maximum work before choosing either private range preparation or the scan.
[[nodiscard]] std::optional<BoundPrimaryMutationRange>
bind_primary_mutation_range(const Table& table, std::size_t primary, const sql::Expr& predicate,
                            std::span<const Value> parameters, std::size_t rows, std::size_t max_keys) {
    constexpr std::size_t kMaxRangeKeys = 64;
    static_assert(kMaxRows <= kStatementWorkBudget / BoundSelectRange::kWork);
    if (rows > kMaxRows || max_keys == 0) {
        return std::nullopt;
    }
    const auto range = bind_select_range(table, predicate, parameters);
    const auto* bounds = range ? std::get_if<RangeEndpoints<std::int64_t>>(&range->endpoints) : nullptr;
    if (!bounds || range->column != primary) {
        return std::nullopt;
    }
    const auto work = rows * BoundSelectRange::kWork;
    auto first = bounds->lower;
    auto last = bounds->upper;
    // An exclusive endpoint at the signed boundary denotes an empty interval.
    const bool empty = first > last ||
                       (!range->lower_inclusive && first == std::numeric_limits<std::int64_t>::max()) ||
                       (!range->upper_inclusive && last == std::numeric_limits<std::int64_t>::min());
    std::size_t keys = 0;
    if (!empty) {
        first += static_cast<std::int64_t>(!range->lower_inclusive);
        last -= static_cast<std::int64_t>(!range->upper_inclusive);
        if (first <= last) {
            const auto distance = static_cast<std::uint64_t>(last) - static_cast<std::uint64_t>(first);
            if (distance >= std::min(max_keys, kMaxRangeKeys)) {
                return std::nullopt;
            }
            keys = static_cast<std::size_t>(distance) + 1;
        }
    }
    return BoundPrimaryMutationRange{first, keys, work};
}

/// Own the exact bounded original matches before evaluating or admitting any change.
[[nodiscard]] std::optional<std::vector<PagedDmlProbeRow>>
collect_primary_mutation_range(const PagedDmlTable& source, std::size_t key_column,
                               const BoundPrimaryMutationRange& range,
                               const PagedDmlPrimaryProbe& probe) try {
    std::vector<PagedDmlProbeRow> rows;
    rows.reserve(std::min(range.keys, source.rows));
    if (source.rows != 0) {
        for (std::size_t index = 0; index < range.keys; ++index) {
            // The normalized interval proves the signed addition.
            const Value key{range.first + static_cast<std::int64_t>(index)};
            auto found = probe(key);
            if (!found) {
                // Settle any reached failure in ordinary encounter order after declining.
                return std::nullopt;
            }
            if (!*found) {
                continue;
            }
            auto& row = (**found).row;
            if (rows.size() == source.rows || row.id == 0 || row.id > source.row_id_high_water ||
                row.values.values.size() != source.schema.columns.size() ||
                row.values.values[key_column] != key ||
                !std::ranges::all_of(row.values.values, [](const Value& cell) {
                    return std::holds_alternative<std::int64_t>(cell);
                })) {
                return std::nullopt;
            }
            rows.push_back(std::move(**found));
        }
    }
    const auto identity = [](const PagedDmlProbeRow& row) { return row.row.id; };
    std::ranges::sort(rows, {}, identity);
    if (std::ranges::adjacent_find(rows, {}, identity) != rows.end()) {
        return std::nullopt;
    }
    return rows;
} catch (const std::bad_alloc&) {

    // Candidate ownership precedes every assignment and work settlement.
    return std::nullopt;
}

} // namespace

std::optional<std::size_t> paged_inline_text_payload(const PagedDmlTable& source) noexcept {
    const auto& schema = source.schema;
    if (source.storage != StorageMode::row || source.base_rows != 0 || source.physical_segment ||
        schema.columns.size() != 2 || !schema.primary_key_columns.empty()) {
        return std::nullopt;
    }
    const auto primary = schema.columns[0].primary_key ? std::size_t{0} : std::size_t{1};
    const auto payload = 1 - primary;
    const auto& key = schema.columns[primary];
    const auto& text = schema.columns[payload];
    if (!key.primary_key || !ColumnSegment::stores_dense_bigints(key) || text.primary_key || text.nullable ||
        text.type != SqlType::text) {
        return std::nullopt;
    }
    return payload;
}

Result<std::optional<PagedPointUpdate>> prepare_paged_point_update(const PagedDmlTable& source,
                                                                   const sql::Update& statement,
                                                                   std::span<const Value> parameters,
                                                                   const PagedDmlPrimaryProbe& probe,
                                                                   bool exact_encounter_rank) try {
    const auto& schema = source.schema;
    const auto primary = std::ranges::find(schema.columns, true, &Column::primary_key);
    const auto text_payload = paged_inline_text_payload(source);
    if (text_payload && (!exact_encounter_rank || statement.assignments.size() != 1 ||
                         statement.assignments.front().column != schema.columns[*text_payload].name)) {
        return std::nullopt;
    }
    if (!probe || !schema.primary_key_columns.empty() || primary == schema.columns.end() ||
        schema.columns.size() > kMaxPagedPrimaryPointColumns || source.rows > kMaxRows ||
        source.rows > source.row_id_high_water || (!exact_encounter_rank && source.physical_segment) ||
        (source.base_rows != 0 && (!source.physical_segment || source.base_rows != source.rows)) ||
        (!text_payload && !std::ranges::all_of(schema.columns, ColumnSegment::stores_dense_bigints))) {
        return std::nullopt;
    }

    Table table;
    table.columns = schema.columns;
    const auto key_column = static_cast<std::size_t>(primary - schema.columns.begin());
    const auto* key =
        primary_point_argument(table, key_column, statement.where, parameters, nullptr, nullptr);
    if (!key) {
        return std::nullopt;
    }
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    std::size_t parameter_count = 0;
    ExpressionBindings bindings;
    std::vector<std::size_t> columns;
    bind_update(statement, table, parameters, parameter_count, bindings,
                [&](std::size_t column) { columns.push_back(column); });
    if (std::ranges::find(columns, key_column) != columns.end()) {
        return std::nullopt;
    }

    const auto predicate_work = source.rows * kComparisonPredicateWork;
    static_assert(kMaxRows * kComparisonPredicateWork <= kStatementWorkBudget);
    // A lack of encounter rank may reorder only charges which cannot exhaust the budget.
    // Prove the bound before any optional lookup so a declined proof retains ordinary errors.
    if (!exact_encounter_rank &&
        !fixed_bigint_update_work(statement, parameters, kStatementWorkBudget - predicate_work)) {
        return std::nullopt;
    }

    PagedPointUpdate result;
    auto work = kStatementWorkBudget;
    std::size_t prefix = 0;
    if (source.rows != 0 && !std::holds_alternative<std::monostate>(*key)) {
        auto found = checked_result(probe(*key));
        // A declined TEXT probe (including an out-of-line predecessor) must reach the
        // ordinary scan before any trailing parameter diagnostic can be settled.
        if (text_payload && !found) {
            return std::nullopt;
        }
        if (found) {
            if (exact_encounter_rank && !found->ordinal) {
                return std::nullopt;
            }
            auto& row = found->row;
            if (row.id == 0 || row.id > source.row_id_high_water ||
                (found->ordinal && *found->ordinal >= source.rows) ||
                row.values.values.size() != schema.columns.size() || row.values.values[key_column] != *key) {
                fail("paged point UPDATE differs from its checked row", ErrorCode::corruption);
            }
            prefix = found->ordinal ? *found->ordinal + 1 : source.rows;
            consume_work(work, prefix * kComparisonPredicateWork);
            const InputRows input{std::span<const Row>{&row.values, 1}};
            const Evaluation context{&table, &input, parameters, nullptr, &work, 0, &bindings};
            auto text_budget = kMaxStatementTextBytes;
            std::vector<Value> replacements;
            replacements.reserve(columns.size());
            for (std::size_t index = 0; index < columns.size(); ++index) {
                replacements.push_back(evaluate_update_value(statement.assignments[index], index,
                                                             table.columns[columns[index]], context,
                                                             text_budget));
            }
            for (std::size_t index = 0; index < columns.size(); ++index) {
                row.values.values[columns[index]] = std::move(replacements[index]);
            }
            result.row.emplace(std::move(row));
        }
    }
    consume_work(work, (source.rows - prefix) * kComparisonPredicateWork);
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    result.rebase_rows = source.rows + std::min(kMaxRows - source.rows, work / kComparisonPredicateWork);
    return result;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<std::optional<PagedRangeUpdate>>
prepare_paged_range_update(const PagedDmlTable& source, const sql::Update& statement,
                           std::span<const Value> parameters, const PagedDmlPrimaryProbe& probe,
                           std::size_t max_keys, bool exact_encounter_rank) try {
    const auto& schema = source.schema;
    const auto primary = std::ranges::find(schema.columns, true, &Column::primary_key);
    if (!probe || !schema.primary_key_columns.empty() || primary == schema.columns.end() ||
        schema.columns.size() > kMaxPagedPrimaryPointColumns || source.rows > source.row_id_high_water ||
        source.base_rows != 0 || !std::ranges::all_of(schema.columns, ColumnSegment::stores_dense_bigints) ||
        !statement.where || statement.where->kind != sql::Expression::Kind::binary ||
        statement.where->name != "and") {
        return std::nullopt;
    }
    Table table;
    table.columns = schema.columns;
    const auto key_column = static_cast<std::size_t>(primary - schema.columns.begin());
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    std::size_t parameter_count = 0;
    ExpressionBindings bindings;
    std::vector<std::size_t> columns;
    bind_update(statement, table, parameters, parameter_count, bindings,
                [&](std::size_t column) { columns.push_back(column); });
    if (std::ranges::find(columns, key_column) != columns.end()) {
        return std::nullopt;
    }
    const auto range =
        bind_primary_mutation_range(table, key_column, statement.where, parameters, source.rows, max_keys);
    if (!range) {
        return std::nullopt;
    }
    const auto matches = std::min(range->keys, source.rows);
    const auto available = kStatementWorkBudget - range->predicate_work;
    const auto fixed_work =
        fixed_bigint_update_work(statement, parameters, matches == 0 ? available : available / matches);
    if (!exact_encounter_rank && !fixed_work) {
        return std::nullopt;
    }
    auto rows = collect_primary_mutation_range(source, key_column, *range, probe);
    if (!rows) {
        return std::nullopt;
    }
    bool ranked = exact_encounter_rank;
    std::size_t prefix = 0;
    if (ranked) {
        for (const auto& hit : *rows) {
            if (!hit.ordinal || *hit.ordinal < prefix || *hit.ordinal >= source.rows) {
                ranked = false;
                break;
            }
            prefix = *hit.ordinal + 1;
        }
    }
    if (!ranked && !fixed_work) {
        return std::nullopt;
    }
    PagedRangeUpdate result;
    result.rows.reserve(rows->size());
    auto work = kStatementWorkBudget;
    if (!ranked) {
        consume_work(work, range->predicate_work);
    }
    prefix = 0;
    auto text_budget = kMaxStatementTextBytes;
    std::vector<Value> replacements;
    replacements.reserve(columns.size());
    for (auto& hit : *rows) {
        if (ranked) {
            consume_work(work, (*hit.ordinal + 1 - prefix) * BoundSelectRange::kWork);
            prefix = *hit.ordinal + 1;
        }
        auto& row = hit.row;
        const InputRows input{std::span<const Row>{&row.values, 1}};
        const Evaluation context{&table, &input, parameters, nullptr, &work, 0, &bindings};
        replacements.clear();
        for (std::size_t index = 0; index < columns.size(); ++index) {
            replacements.push_back(evaluate_update_value(
                statement.assignments[index], index, table.columns[columns[index]], context, text_budget));
        }
        for (std::size_t index = 0; index < columns.size(); ++index) {
            row.values.values[columns[index]] = std::move(replacements[index]);
        }
        result.rows.push_back(std::move(row));
    }
    if (ranked) {
        consume_work(work, (source.rows - prefix) * BoundSelectRange::kWork);
    }
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    result.rebase_rows = source.rows + std::min(kMaxRows - source.rows, work / BoundSelectRange::kWork);
    return result;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<std::optional<PagedPointDelete>> prepare_paged_point_delete(const PagedDmlTable& source,
                                                                   const sql::Delete& statement,
                                                                   std::span<const Value> parameters,
                                                                   const PagedDmlPrimaryProbe& probe) try {
    const auto& schema = source.schema;
    const auto primary = std::ranges::find(schema.columns, true, &Column::primary_key);
    if (!probe || !schema.primary_key_columns.empty() || primary == schema.columns.end() ||
        schema.columns.size() > kMaxPagedPrimaryPointColumns || source.rows > kMaxRows ||
        source.rows > source.row_id_high_water || source.base_rows != 0 ||
        !std::ranges::all_of(schema.columns, ColumnSegment::stores_dense_bigints)) {
        return std::nullopt;
    }
    Table table;
    table.columns = schema.columns;
    const auto key_column = static_cast<std::size_t>(primary - schema.columns.begin());
    const auto* key =
        primary_point_argument(table, key_column, statement.where, parameters, nullptr, nullptr);
    if (!key) {
        return std::nullopt;
    }
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    std::size_t parameter_count = 0;
    ExpressionBindings bindings;
    bind_predicate(statement.where, table, parameters, parameter_count, bindings);
    PagedPointDelete result;
    if (source.rows != 0 && !std::holds_alternative<std::monostate>(*key)) {
        auto found = checked_result(probe(*key));
        if (found) {
            if (found->row.id == 0 || found->row.id > source.row_id_high_water ||
                found->row.values.values.size() != schema.columns.size() ||
                found->row.values.values[key_column] != *key) {
                fail("paged point DELETE differs from its checked row", ErrorCode::corruption);
            }
            result.row.emplace(std::move(found->row));
        }
    }
    auto work = kStatementWorkBudget;
    // A checked fixed-width equality has no fallible per-row coercion or secondary work.
    // Every ordinary comparison is still charged, for either a hit or a miss.
    consume_work(work, source.rows * kComparisonPredicateWork);
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    return result;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

namespace {

bool dense_pair_mutation_schema(const storage::paged::SchemaDefinition& schema) noexcept {
    return schema.columns.size() <= kMaxPagedPrimaryPointColumns &&
           std::ranges::all_of(schema.columns, ColumnSegment::stores_dense_bigints) &&
           storage::paged::bigint_pair_index_binding(1, 1, schema.columns, schema.primary_key_columns)
               .has_value();
}

} // namespace

bool admits_paged_pair_point(const storage::paged::SchemaDefinition& schema, const sql::Expr& predicate,
                             std::span<const Value> parameters) {
    if (!dense_pair_mutation_schema(schema)) {
        return false;
    }
    Table table;
    table.columns = schema.columns;
    table.primary_key_columns = schema.primary_key_columns;
    return bind_composite_point_key(table, predicate, parameters, true).has_value();
}

Result<std::optional<PagedPairPointMutation>>
prepare_paged_pair_point_mutation(const PagedDmlTable& source, const sql::Statement& statement,
                                  std::span<const Value> parameters, const PagedDmlPairProbe& probe) try {
    const auto* update = std::get_if<sql::Update>(&statement);
    const auto* erase = std::get_if<sql::Delete>(&statement);
    if ((!update && !erase) || !probe || source.rows > kMaxRows || source.rows > source.row_id_high_water ||
        source.base_rows != 0 || source.physical_segment || !dense_pair_mutation_schema(source.schema)) {
        return std::nullopt;
    }
    Table table;
    table.columns = source.schema.columns;
    table.primary_key_columns = source.schema.primary_key_columns;
    const auto& predicate = update ? update->where : erase->where;
    const auto bound = bind_composite_point_key(table, predicate, parameters, true);
    if (!bound || bound->degree != 2 || source.rows > kStatementWorkBudget / bound->work()) {
        return std::nullopt;
    }
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    std::size_t parameter_count = 0;
    ExpressionBindings bindings;
    std::vector<std::size_t> columns;
    if (update) {
        bind_update(*update, table, parameters, parameter_count, bindings,
                    [&](std::size_t column) { columns.push_back(column); });
    } else {
        bind_predicate(predicate, table, parameters, parameter_count, bindings);
    }
    auto work = kStatementWorkBudget;
    consume_work(work, source.rows * bound->work());
    // The total fixed assignment charge must fit before the selected row can move ahead
    // of the ordinary encounter suffix. All actual assignment failures retain their order.
    if (update && !fixed_bigint_update_work(*update, parameters, work)) {
        return std::nullopt;
    }
    PagedPairPointMutation result;
    const auto* first = std::get_if<std::int64_t>(bound->components[0]);
    const auto* second = std::get_if<std::int64_t>(bound->components[1]);
    if (source.rows != 0 && first && second) {
        const auto key = std::array{*first, *second};
        auto found = probe(key);
        if (!found) {
            // Replay the ordinary iterator on a failed optional physical probe.
            return std::nullopt;
        }
        if (*found) {
            auto& row = **found;
            const auto& ordinals = table.primary_key_columns;
            if (row.id == 0 || row.id > source.row_id_high_water ||
                row.values.values.size() != table.columns.size() ||
                !std::ranges::all_of(
                    row.values.values,
                    [](const Value& value) { return std::holds_alternative<std::int64_t>(value); }) ||
                std::get<std::int64_t>(row.values.values[ordinals[0]]) != key[0] ||
                std::get<std::int64_t>(row.values.values[ordinals[1]]) != key[1]) {
                return std::nullopt;
            }
            result.row_id = row.id;
            result.original_key = key;
            if (update) {
                const InputRows input{std::span<const Row>{&row.values, 1}};
                const Evaluation context{&table, &input, parameters, nullptr, &work, 0, &bindings};
                auto text_budget = kMaxStatementTextBytes;
                std::vector<Value> replacements;
                replacements.reserve(columns.size());
                for (std::size_t index = 0; index < columns.size(); ++index) {
                    replacements.push_back(evaluate_update_value(update->assignments[index], index,
                                                                 table.columns[columns[index]], context,
                                                                 text_budget));
                }
                for (std::size_t index = 0; index < columns.size(); ++index) {
                    row.values.values[columns[index]] = std::move(replacements[index]);
                }
                const auto next = std::array{std::get<std::int64_t>(row.values.values[ordinals[0]]),
                                             std::get<std::int64_t>(row.values.values[ordinals[1]])};
                if (next != key) {
                    const auto duplicate = probe(next);
                    if (!duplicate) {
                        return std::nullopt;
                    }
                    if (*duplicate) {
                        fail("duplicate PRIMARY KEY", ErrorCode::constraint);
                    }
                }
                result.replacement.emplace(std::move(row));
            }
        }
    }
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    return result;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<std::optional<std::vector<PagedWriteRow>>>
prepare_paged_range_delete(const PagedDmlTable& source, const sql::Delete& statement,
                           std::span<const Value> parameters, const PagedDmlPrimaryProbe& probe,
                           std::size_t max_keys) try {
    const auto& schema = source.schema;
    const auto primary = std::ranges::find(schema.columns, true, &Column::primary_key);
    if (!probe || !schema.primary_key_columns.empty() || primary == schema.columns.end() ||
        schema.columns.size() > kMaxPagedPrimaryPointColumns || source.rows > source.row_id_high_water ||
        source.base_rows != 0 || !std::ranges::all_of(schema.columns, ColumnSegment::stores_dense_bigints) ||
        !statement.where || statement.where->kind != sql::Expression::Kind::binary ||
        statement.where->name != "and") {
        return std::nullopt;
    }
    Table table;
    table.columns = schema.columns;
    const auto key_column = static_cast<std::size_t>(primary - schema.columns.begin());
    for (const auto& parameter : parameters) {
        validate_value(parameter);
    }
    std::size_t parameter_count = 0;
    ExpressionBindings bindings;
    bind_predicate(statement.where, table, parameters, parameter_count, bindings);
    const auto range =
        bind_primary_mutation_range(table, key_column, statement.where, parameters, source.rows, max_keys);
    if (!range) {
        return std::nullopt;
    }
    auto rows = collect_primary_mutation_range(source, key_column, *range, probe);
    if (!rows) {
        return std::nullopt;
    }
    auto work = kStatementWorkBudget;
    consume_work(work, range->predicate_work);
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    std::vector<PagedWriteRow> selected;
    selected.reserve(rows->size());
    for (auto& hit : *rows) {
        selected.push_back(std::move(hit.row));
    }
    return selected;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Bind and evaluate the ordinary UPDATE against one immutable decoded row per step.
Result<std::optional<PagedUpdateSelection>> prepare_paged_update(PagedTableCursor& cursor,
                                                                 const sql::Update& statement,
                                                                 std::span<const Value> parameters,
                                                                 std::optional<std::size_t> key_column) try {
    Table table;
    table.columns = cursor.schema().columns;
    if (key_column && table.columns.size() <= kMaxPagedPrimaryPointColumns &&
        primary_point_argument(table, *key_column, statement.where, parameters, nullptr, nullptr)) {
        // Preserve the established sparse ancestor update for an exact key.
        return std::nullopt;
    }
    ExpressionBindings bindings;
    std::vector<std::size_t> columns;
    std::size_t parameter_count = 0;
    bind_update(statement, table, parameters, parameter_count, bindings,
                [&columns](std::size_t column) { columns.push_back(column); });
    if (key_column && std::ranges::find(columns, *key_column) != columns.end()) {
        return std::nullopt;
    }
    PagedUpdateSelection result;
    result.stride = checked_result(core::checked_add(
        PagedRowSpool::kRecordOverhead,
        checked_result(core::checked_multiply(table.columns.size(), kCatalogBigintCellBytes))));
    constexpr auto spool_limit = kMaxCatalogBytes + kMaxRows * PagedRowSpool::kRecordOverhead;
    std::optional<Error> staging_failure;
    const auto stage = [&](const Row& row) -> Result<void> {
        if (!result.staged) {
            auto opened = PagedRowSpool::open(spool_limit);
            if (!opened) {
                return std::unexpected(std::move(opened.error()));
            }
            result.staged.emplace(std::move(*opened));
            result.rewrite = std::make_unique<std::bitset<kMaxRows>>();
        }
        auto offset = core::checked_multiply(result.rewritten, result.stride);
        if (!offset) {
            return std::unexpected(std::move(offset.error()));
        }
        auto appended = result.staged->append(row);
        if (!appended) {
            return std::unexpected(std::move(appended.error()));
        }
        if (*appended != *offset) {
            return failure_with_optional_text(ErrorCode::corruption, "paged UPDATE scratch stride differs");
        }
        (*result.rewrite)[result.visited] = true;
        ++result.rewritten;
        return {};
    };

    auto work = kStatementWorkBudget;
    auto text_budget = kMaxStatementTextBytes;
    std::vector<Value> replacements;
    replacements.reserve(columns.size());
    while (auto row = checked_result(cursor.next())) {
        const InputRows input{std::span<const Row>{&*row, 1}};
        const Evaluation context{&table, &input, parameters, nullptr, &work, 0, &bindings};
        assert(result.visited < kMaxRows && row->values.size() == table.columns.size());
        const auto matches = selected(statement.where, context);
        if (matches) {
            replacements.clear();
            for (std::size_t index = 0; index < columns.size(); ++index) {
                replacements.push_back(evaluate_update_value(statement.assignments[index], index,
                                                             table.columns[columns[index]], context,
                                                             text_budget));
            }
            for (std::size_t index = 0; index < columns.size(); ++index) {
                row->values[columns[index]] = std::move(replacements[index]);
            }
            ++result.affected;
        }
        if (!staging_failure && (matches || cursor.last_row_is_segment())) {
            if (auto staged = stage(*row); !staged) {
                staging_failure.emplace(std::move(staged.error()));
            }
        }
        ++result.visited;
    }
    if (parameter_count != parameters.size()) {
        fail("SQL parameter count mismatch");
    }
    if (staging_failure) {
        return std::unexpected(std::move(*staging_failure));
    }
    return result;
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

namespace {

constexpr std::size_t kKeyRunRows = 512;
constexpr std::size_t kKeyRunBytes = 4U * 1024U * 1024U;
constexpr std::size_t kKeySortBytes =
    2 * kMaxCatalogBytes + kMaxRows * (PagedRowSpool::kRecordOverhead + PagedRowSpool::kIdentityBytes);

/// Scratch keys carry a positive source ordinal outside their typed comparison components.
struct PagedSortKey {
    Row key;
    std::uint64_t coordinate;
};

[[nodiscard]] bool valid_paged_key_extent(std::span<const Column> columns, std::size_t count) noexcept {
    return !columns.empty() && columns.size() <= kMaxColumns && count <= kMaxRows &&
           count <= kMaxCells / columns.size();
}

[[nodiscard]] std::span<const std::size_t> bind_paged_key_columns(std::span<const Column> columns,
                                                                  std::span<const std::size_t> composite,
                                                                  std::array<std::size_t, 1>& unary) {
    if (!composite.empty()) {
        if (!valid_composite_primary_key(columns, composite)) {
            fail("invalid composite PRIMARY KEY", ErrorCode::invalid_argument);
        }
        return composite;
    }
    const auto primary = std::ranges::find(columns, true, &Column::primary_key);
    if (primary == columns.end()) {
        return {};
    }
    unary.front() = static_cast<std::size_t>(primary - columns.begin());
    return unary;
}

[[nodiscard]] PagedSortKey owned_paged_key(std::span<const Column> columns, std::span<const std::size_t> key,
                                           const PagedKeyRead& read, std::size_t ordinal) {
    auto source = checked_result(read(ordinal));
    if (source.values.values.size() != columns.size()) {
        fail("record width mismatch", ErrorCode::corruption);
    }
    Row result;
    result.values.reserve(key.size());
    for (const auto column : key) {
        auto& value = source.values.values[column];
        validate_column_value(value, columns[column]);
        result.values.push_back(std::move(value));
    }
    return PagedSortKey{std::move(result), ordinal + 1};
}

/// A cell reader is admitted only after the same unary BIGINT key binding.
[[nodiscard]] bool use_paged_key_cell(std::span<const Column> columns, std::span<const std::size_t> composite,
                                      std::span<const std::size_t> key, const PagedKeyCellRead* cell) {
    return cell && *cell && composite.empty() && key.size() == 1 &&
           ColumnSegment::stores_dense_bigints(columns[key.front()]);
}

[[nodiscard]] Value read_paged_key_cell(const PagedKeyCellRead& read, const Column& column,
                                        std::size_t ordinal) {
    auto key = checked_result(read(ordinal));
    validate_column_value(key, column);
    return key;
}

[[nodiscard]] std::partial_ordering compare_paged_keys(const PagedSortKey& left, const PagedSortKey& right) {
    assert(left.key.values.size() == right.key.values.size() && !left.key.values.empty());
    for (std::size_t component = 0; component < left.key.values.size(); ++component) {
        if (const auto order = left.key.values[component] <=> right.key.values[component]; order != 0) {
            return order;
        }
    }
    return std::partial_ordering::equivalent;
}

[[noreturn]] void reject_paged_duplicate(ErrorCode code) {
    fail(code == ErrorCode::corruption ? "duplicate persisted PRIMARY KEY" : "duplicate PRIMARY KEY", code);
}

struct PagedKeyRun {
    std::uint64_t begin{};
    std::size_t count{};
};

struct PagedKeyRuns {
    explicit PagedKeyRuns(PagedRowSpool owner) noexcept : spool(std::move(owner)) {}

    PagedRowSpool spool;
    std::vector<PagedKeyRun> runs;
};

/// The returned scratch row is owning and the cursor advances only after a checked transfer.
[[nodiscard]] std::optional<PagedSortKey> read_paged_key(PagedRowSpool& spool, PagedKeyRun& cursor,
                                                         std::size_t components) {
    if (cursor.count == 0) {
        return std::nullopt;
    }
    std::uint64_t coordinate = 0;
    auto key = checked_result(spool.read(cursor.begin, &cursor.begin, &coordinate));
    if (key.values.size() != components || coordinate == 0 || coordinate > kMaxRows) {
        fail("invalid private PRIMARY KEY record", ErrorCode::corruption);
    }
    --cursor.count;
    return PagedSortKey{std::move(key), coordinate};
}

/// Write one checked ordinal record and retain its run's first byte and exact count.
void append_paged_key(PagedRowSpool& spool, PagedKeyRun& run, const PagedSortKey& row) {
    const auto offset = checked_result(spool.append(row.key, row.coordinate));
    if (run.count == 0) {
        run.begin = offset;
    }
    ++run.count;
}

void flush_paged_key_run(PagedKeyRuns& owner, std::span<PagedSortKey> rows, ErrorCode duplicate_code) {
    std::ranges::sort(
        rows, [](const auto& left, const auto& right) { return compare_paged_keys(left, right) < 0; });
    PagedKeyRun run;
    const PagedSortKey* previous = nullptr;
    for (const auto& row : rows) {
        if (previous && compare_paged_keys(*previous, row) == 0) {
            reject_paged_duplicate(duplicate_code);
        }
        append_paged_key(owner.spool, run, row);
        previous = &row;
    }
    owner.runs.push_back(run);
}

[[nodiscard]] std::unique_ptr<PagedKeyRuns> merge_paged_key_runs(PagedKeyRuns& source, std::size_t components,
                                                                 ErrorCode duplicate_code) {
    auto output = std::make_unique<PagedKeyRuns>(
        checked_result(PagedRowSpool::open(kKeySortBytes, PagedRowSpool::IdentityMode::row_id)));
    output->runs.reserve(1 + (source.runs.size() - 1) / 2);
    for (std::size_t index = 0; index < source.runs.size(); index += 2) {
        auto left = source.runs[index];
        auto right = index + 1 < source.runs.size() ? source.runs[index + 1] : PagedKeyRun{};
        auto first = read_paged_key(source.spool, left, components);
        auto second = read_paged_key(source.spool, right, components);
        PagedKeyRun target;
        while (first || second) {
            const auto order = first && second ? compare_paged_keys(*first, *second)
                               : first         ? std::partial_ordering::less
                                               : std::partial_ordering::greater;
            if (order == 0) {
                reject_paged_duplicate(duplicate_code);
            }
            if (order == std::partial_ordering::unordered) {
                fail("private PRIMARY KEY components are unordered", ErrorCode::corruption);
            }
            auto& current = order < 0 ? first : second;
            auto& cursor = order < 0 ? left : right;
            append_paged_key(output->spool, target, *current);
            current = read_paged_key(source.spool, cursor, components);
        }
        output->runs.push_back(target);
    }
    return output;
}

} // namespace

struct PagedKeyOrder::Tape {
    static constexpr std::size_t kEntries = 256;
    static constexpr std::size_t kStride =
        PagedRowSpool::kRecordOverhead + kEntries * kCatalogBigintCellBytes;

    explicit Tape(PagedRowSpool owner) noexcept : spool(std::move(owner)) {}

    PagedRowSpool spool;
    std::optional<std::size_t> block;
    Row cached;
};

PagedKeyOrder::PagedKeyOrder(std::size_t rows, std::unique_ptr<Tape> tape) noexcept
    : rows_(rows), tape_(std::move(tape)) {}

PagedKeyOrder::PagedKeyOrder(PagedKeyOrder&& other) noexcept
    : rows_(std::exchange(other.rows_, 0)), tape_(std::move(other.tape_)) {}

PagedKeyOrder& PagedKeyOrder::operator=(PagedKeyOrder&& other) noexcept {
    if (this != &other) {
        rows_ = std::exchange(other.rows_, 0);
        tape_ = std::move(other.tape_);
    }
    return *this;
}

PagedKeyOrder::~PagedKeyOrder() = default;

Result<std::size_t> PagedKeyOrder::at(std::size_t ordinal) const {
    if (ordinal >= rows_) {
        return failure_with_optional_text(ErrorCode::invalid_argument,
                                          "PRIMARY KEY ordinal exceeds its order");
    }
    if (!tape_) {
        return ordinal;
    }
    const auto block = ordinal / Tape::kEntries;
    if (tape_->block != block) {
        auto loaded = tape_->spool.read(block * Tape::kStride);
        if (!loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        const auto expected = std::min(Tape::kEntries, rows_ - block * Tape::kEntries);
        if (loaded->values.size() != expected) {
            return failure_with_optional_text(ErrorCode::corruption,
                                              "private PRIMARY KEY tape width differs");
        }
        tape_->cached = std::move(*loaded);
        tape_->block = block;
    }
    const auto* value = std::get_if<std::int64_t>(&tape_->cached.values[ordinal % Tape::kEntries]);
    if (!value || *value < 0 || static_cast<std::uint64_t>(*value) >= rows_) {
        return failure_with_optional_text(ErrorCode::corruption, "invalid private PRIMARY KEY ordinal value");
    }
    return static_cast<std::size_t>(*value);
}

Result<PagedKeyOrder> prepare_paged_key_order(std::span<const Column> columns,
                                              std::span<const std::size_t> composite, std::size_t count,
                                              const PagedKeyRead& read, ErrorCode duplicate_code,
                                              const PagedKeyCellRead* cell) try {
    if (!valid_paged_key_extent(columns, count) ||
        (duplicate_code != ErrorCode::constraint && duplicate_code != ErrorCode::corruption)) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "invalid paged PRIMARY KEY owner");
    }
    std::array<std::size_t, 1> unary{};
    const auto key = bind_paged_key_columns(columns, composite, unary);
    if (key.empty() || count == 0) {
        return PagedKeyOrder(count, nullptr);
    }
    if (!read) {
        return failure_with_optional_text(ErrorCode::invalid_argument,
                                          "paged PRIMARY KEY needs a row source");
    }
    const auto use_cell = use_paged_key_cell(columns, composite, key, cell);
    const auto read_cell = [&](std::size_t ordinal) {
        return read_paged_key_cell(*cell, columns[key.front()], ordinal);
    };
    const auto read_key = [&](std::size_t ordinal) {
        if (use_cell) {
            Row projected;
            projected.values.push_back(read_cell(ordinal));
            return PagedSortKey{std::move(projected), ordinal + 1};
        }
        return owned_paged_key(columns, key, read, ordinal);
    };
    const auto strictly_ordered = [&](const auto& reader, const auto& compare) {
        auto previous = reader(0);
        for (std::size_t row = 1; row < count; ++row) {
            auto current = reader(row);
            const auto order = compare(previous, current);
            if (order == 0) {
                reject_paged_duplicate(duplicate_code);
            }
            if (!(order < 0)) {
                return false;
            }
            previous = std::move(current);
        }
        return true;
    };
    const auto ordered =
        use_cell ? strictly_ordered(read_cell,
                                    [](const Value& left, const Value& right) { return left <=> right; })
                 : strictly_ordered(read_key, compare_paged_keys);
    if (ordered) {
        return PagedKeyOrder(count, nullptr);
    }

    auto runs = std::make_unique<PagedKeyRuns>(
        checked_result(PagedRowSpool::open(kKeySortBytes, PagedRowSpool::IdentityMode::row_id)));
    {
        std::vector<PagedSortKey> batch;
        batch.reserve(std::min(count, kKeyRunRows));
        std::size_t bytes = 0;
        for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
            auto row = read_key(ordinal);
            const auto row_bytes = encoded_row_bytes(row.key);
            if (!batch.empty() &&
                (batch.size() == kKeyRunRows || bytes > kKeyRunBytes || row_bytes > kKeyRunBytes - bytes)) {
                flush_paged_key_run(*runs, batch, duplicate_code);
                batch.clear();
                bytes = 0;
            }
            bytes += row_bytes;
            batch.push_back(std::move(row));
        }
        if (!batch.empty()) {
            flush_paged_key_run(*runs, batch, duplicate_code);
        }
    }
    while (runs->runs.size() > 1) {
        runs = merge_paged_key_runs(*runs, key.size(), duplicate_code);
    }

    const auto blocks = 1 + (count - 1) / PagedKeyOrder::Tape::kEntries;
    const auto tape_limit = count * kCatalogBigintCellBytes + blocks * PagedRowSpool::kRecordOverhead;
    auto tape = std::make_unique<PagedKeyOrder::Tape>(checked_result(PagedRowSpool::open(tape_limit)));
    auto sorted = runs->runs.front();
    Row block;
    block.values.reserve(PagedKeyOrder::Tape::kEntries);
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        auto row = read_paged_key(runs->spool, sorted, key.size());
        if (!row || row->coordinate > count) {
            fail("private PRIMARY KEY proof lacks a sorted row", ErrorCode::corruption);
        }
        static_assert(std::in_range<std::int64_t>(kMaxRows));
        block.values.emplace_back(static_cast<std::int64_t>(row->coordinate - 1));
        if (block.values.size() == PagedKeyOrder::Tape::kEntries || ordinal + 1 == count) {
            const auto expected = (ordinal / PagedKeyOrder::Tape::kEntries) * PagedKeyOrder::Tape::kStride;
            if (checked_result(tape->spool.append(block)) != expected) {
                fail("private PRIMARY KEY tape coordinate differs", ErrorCode::corruption);
            }
            block.values.clear();
        }
    }
    if (sorted.count != 0) {
        fail("private PRIMARY KEY proof contains surplus rows", ErrorCode::corruption);
    }
    return PagedKeyOrder(count, std::move(tape));
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<bool> proves_paged_key_extension(std::span<const Column> columns,
                                        std::span<const std::size_t> composite, std::size_t prior,
                                        std::size_t total, const PagedKeyRead& read,
                                        const PagedKeyCellRead* cell) try {
    if (!valid_paged_key_extent(columns, total) || prior > total) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "invalid paged PRIMARY KEY extension");
    }
    std::array<std::size_t, 1> unary{};
    const auto key = bind_paged_key_columns(columns, composite, unary);
    if (key.empty() || prior == total) {
        return true;
    }
    if (!read) {
        return failure_with_optional_text(ErrorCode::invalid_argument,
                                          "paged PRIMARY KEY needs a row source");
    }
    const auto first = prior == 0 ? 0 : prior - 1;
    const auto strictly_ordered = [&](const auto& reader, const auto& compare) {
        auto previous = reader(first);
        for (std::size_t ordinal = first + 1; ordinal < total; ++ordinal) {
            auto current = reader(ordinal);
            if (!(compare(previous, current) < 0)) {
                return false;
            }
            previous = std::move(current);
        }
        return true;
    };
    if (use_paged_key_cell(columns, composite, key, cell)) {
        const auto read_cell = [&](std::size_t ordinal) {
            return read_paged_key_cell(*cell, columns[key.front()], ordinal);
        };
        return strictly_ordered(read_cell,
                                [](const Value& left, const Value& right) { return left <=> right; });
    }
    const auto read_key = [&](std::size_t ordinal) { return owned_paged_key(columns, key, read, ordinal); };
    return strictly_ordered(read_key, compare_paged_keys);
} catch (ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Share the const selector and admit a mutable table only for a write target.
[[nodiscard]] Result<QueryResult> run_statement(CatalogState& state, const sql::Statement& statement,
                                                std::span<const Value> parameters,
                                                DatabaseState* write_workers, const QueryResult* selected) {
    try {
        return std::visit(
            [&](const auto& command) -> Result<QueryResult> {
                using Command = std::decay_t<decltype(command)>;
                if constexpr (std::same_as<Command, sql::Select>) {
                    return run_select(state, command, parameters);
                } else {
                    for (const auto& parameter : parameters) {
                        validate_value(parameter);
                    }
                    std::size_t parameter_count = 0;
                    auto result = [&] {
                        if constexpr (std::same_as<Command, sql::CreateTable>) {
                            return create(state, command);
                        } else {
                            auto& table = find_table(state, command.table);
                            if constexpr (std::same_as<Command, sql::Insert>) {
                                return insert(command, table, parameters, parameter_count, selected);
                            } else if constexpr (std::same_as<Command, sql::Update>) {
                                return update(command, table, parameters, parameter_count, write_workers);
                            } else {
                                return erase(command, table, parameters, parameter_count, write_workers);
                            }
                        }
                    }();
                    if (parameter_count != parameters.size()) {
                        fail("SQL parameter count mismatch");
                    }
                    return result;
                }
            },
            statement);
    } catch (ExecutionFailure& failure) {
        return std::unexpected(std::move(failure.error));
    }
}

} // namespace glifistore::detail

namespace glifistore {

QueryPages::QueryPages(std::unique_ptr<detail::QueryPageState> state) noexcept : state_(std::move(state)) {}

QueryPages::QueryPages(QueryPages&&) noexcept = default;
QueryPages& QueryPages::operator=(QueryPages&&) noexcept = default;
QueryPages::~QueryPages() = default;

std::span<const std::string> QueryPages::columns() const noexcept {
    return state_ ? std::span<const std::string>{state_->columns} : std::span<const std::string>{};
}

std::uint64_t QueryPages::affected_rows() const noexcept {
    return state_ ? state_->affected_rows : 0;
}

Result<QueryPages> QueryPages::prepare(bool disk) try {
    return QueryPages{std::make_unique<detail::QueryPageState>(disk)};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<void> QueryPages::publish(QueryResult result) try {
    assert(state_);
    state_->affected_rows = result.affected_rows;
    state_->columns = std::move(result.columns);
    if (state_->disk && !result.rows.empty()) {
        auto& destination = state_->start(state_->columns.size());
        for (auto& row : result.rows) {
            destination.append(std::move(row));
        }
    } else if (!state_->disk) {
        state_->memory = std::move(result.rows);
    }
    return {};
} catch (detail::ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {
    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<std::optional<std::vector<Row>>> QueryPages::next() try {
    if (!state_) {
        return detail::failure_with_optional_text(ErrorCode::closed, "SQL result page reader is closed");
    }
    constexpr std::size_t kPageRows = 256;
    constexpr std::size_t kPageBytes = 2 * 1024 * 1024;
    const auto& state = *state_;
    const auto total = state.paged ? state.paged->size() : state.memory.size();
    if (state.position == total) {
        return std::nullopt;
    }
    const auto count = std::min(total - state.position, kPageRows);
    std::vector<Row> page;
    page.reserve(count);
    auto remaining = kPageBytes;
    auto spool_position = state.spool_position;
    for (std::size_t index = 0; index < count; ++index) {
        const auto ordinal = state.position + index;
        auto next_position = spool_position;
        auto row = state.paged ? state.paged->read_next(ordinal, next_position) : state.memory[ordinal];
        std::size_t bytes = 0;
        for (const auto& cell : row.values) {
            bytes += detail::result_cell_bytes(cell);
        }
        if (!page.empty() && bytes > remaining) {
            break;
        }
        page.push_back(std::move(row));
        spool_position = next_position;
        if (bytes >= remaining) {
            break;
        }
        remaining -= bytes;
    }
    state_->position += page.size();
    state_->spool_position = spool_position;
    return std::optional{std::move(page)};
} catch (detail::ExecutionFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {
    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore
