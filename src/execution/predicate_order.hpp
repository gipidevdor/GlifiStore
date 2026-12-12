// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/sql_order_relation.hpp"

#include <algorithm>
#include <compare>
#include <concepts>
#include <cstddef>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

namespace glifistore::detail {

/// Exchange less and greater while preserving equality.
[[nodiscard]] constexpr OrderRelation reflect_order_relation(OrderRelation relation) noexcept {
    constexpr auto less = std::to_underlying(OrderRelation::less);
    constexpr auto equal = std::to_underlying(OrderRelation::equal);
    constexpr auto greater = std::to_underlying(OrderRelation::greater);
    const auto mask = std::to_underlying(relation);
    const auto reflected_less = (mask & greater) != 0 ? less : 0U;
    const auto reflected_greater = (mask & less) != 0 ? greater : 0U;
    return static_cast<OrderRelation>(reflected_less | (mask & equal) | reflected_greater);
}

/// Normalize the relation when the reader puts the column first.
[[nodiscard]] constexpr std::optional<OrderRelation> column_order_relation(std::string_view name,
                                                                           bool reflected) noexcept {
    const auto relation = read_order_relation(name);
    return relation && reflected ? std::optional{reflect_order_relation(*relation)} : relation;
}

/// Complement a relation in the determined order domain.
[[nodiscard]] constexpr OrderRelation complement_order_relation(OrderRelation relation) noexcept {
    constexpr auto determined =
        std::to_underlying(OrderRelation::equal) | std::to_underlying(OrderRelation::unequal);
    return static_cast<OrderRelation>(determined ^ std::to_underlying(relation));
}

/// Apply a bound relation after the caller has resolved SQL NULL.
[[nodiscard]] constexpr bool accepts_order(OrderRelation relation, std::strong_ordering order) noexcept {
    const auto sign = order < 0    ? OrderRelation::less
                      : order == 0 ? OrderRelation::equal
                                   : OrderRelation::greater;
    return (std::to_underlying(relation) & std::to_underlying(sign)) != 0;
}

enum class IntervalSide { lower, upper };

struct IntervalEndpoint {
    IntervalSide side;
    bool inclusive;
};

/// Interpret an inequality as one boundary of a column's ordered interval.
[[nodiscard]] constexpr std::optional<IntervalEndpoint> interval_endpoint(OrderRelation relation) noexcept {
    switch (relation) {
    case OrderRelation::less:
        return IntervalEndpoint{IntervalSide::upper, false};
    case OrderRelation::at_most:
        return IntervalEndpoint{IntervalSide::upper, true};
    case OrderRelation::greater:
        return IntervalEndpoint{IntervalSide::lower, false};
    case OrderRelation::at_least:
        return IntervalEndpoint{IntervalSide::lower, true};
    case OrderRelation::equal:
    case OrderRelation::unequal:
        return std::nullopt;
    }
    std::unreachable();
}

enum class SqlTruth { false_value, unknown, true_value };
enum class TruthComposition { conjunction, disjunction };

/// Embed a determined result in the three-valued Boolean chain.
[[nodiscard]] constexpr SqlTruth sql_truth(bool value) noexcept {
    return value ? SqlTruth::true_value : SqlTruth::false_value;
}

/// AND takes the lesser verdict. OR takes the greater verdict.
[[nodiscard]] constexpr SqlTruth compose_truth(TruthComposition composition, SqlTruth left,
                                               SqlTruth right) noexcept {
    return composition == TruthComposition::conjunction ? std::min(left, right) : std::max(left, right);
}

/// Negation exchanges the extremes of the chain and fixes UNKNOWN.
[[nodiscard]] constexpr SqlTruth negate_truth(SqlTruth value) noexcept {
    return value == SqlTruth::unknown ? value : sql_truth(value == SqlTruth::false_value);
}

/// Apply a relation to a determined sign or propagate the undetermined verdict.
[[nodiscard]] constexpr SqlTruth comparison_truth(OrderRelation relation, std::optional<int> order) noexcept {
    return order ? sql_truth(accepts_order(relation, *order <=> 0)) : SqlTruth::unknown;
}

enum class RowComparisonMode { equality, ordering, null_safe };

struct RowComparison {
    RowComparisonMode mode;
    OrderRelation relation;
};

/// Keep NULL policy separate from the accepted signs.
[[nodiscard]] constexpr std::optional<RowComparison> read_row_comparison(std::string_view name) noexcept {
    if (const auto relation = read_order_relation(name)) {
        const auto mode = *relation == OrderRelation::equal || *relation == OrderRelation::unequal
                              ? RowComparisonMode::equality
                              : RowComparisonMode::ordering;
        return RowComparison{mode, *relation};
    }
    if (name == "is distinct from") {
        return RowComparison{RowComparisonMode::null_safe, OrderRelation::unequal};
    }
    if (name == "is not distinct from") {
        return RowComparison{RowComparisonMode::null_safe, OrderRelation::equal};
    }
    return std::nullopt;
}

enum class FieldOrder { less, equal, greater, one_null, both_null };

/// Read no scalar ordering for NULL fields. The supplied comparator retains its own checks.
template <typename Compare>
    requires std::same_as<std::invoke_result_t<const Compare&>, std::strong_ordering>
[[nodiscard]] constexpr FieldOrder order_field(bool left_null, bool right_null, const Compare& compare) {
    if (left_null || right_null) {
        return left_null == right_null ? FieldOrder::both_null : FieldOrder::one_null;
    }
    const auto order = compare();
    return order < 0 ? FieldOrder::less : order == 0 ? FieldOrder::equal : FieldOrder::greater;
}

/// Fold a row using an ordinary or typed field reader and the same decisive-prefix policy.
template <typename Read>
    requires std::same_as<std::invoke_result_t<const Read&, std::size_t>, FieldOrder>
[[nodiscard]] constexpr std::optional<int> fold_row_order(std::size_t degree, RowComparisonMode mode,
                                                          const Read& read) {
    bool unknown = false;
    for (std::size_t index = 0; index < degree; ++index) {
        const auto order = read(index);
        switch (order) {
        case FieldOrder::equal:
            break;
        case FieldOrder::less:
            return -1;
        case FieldOrder::greater:
            return 1;
        case FieldOrder::one_null:
        case FieldOrder::both_null:
            if (mode == RowComparisonMode::ordering) {
                return std::nullopt;
            }
            if (mode == RowComparisonMode::null_safe) {
                if (order == FieldOrder::one_null) {
                    // This mode observes only equality. Either nonzero sign denotes distinctness.
                    return 1;
                }
            } else {
                unknown = true;
            }
            break;
        }
    }
    return unknown ? std::nullopt : std::optional{0};
}

} // namespace glifistore::detail
