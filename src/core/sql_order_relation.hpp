// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <optional>
#include <string_view>

namespace glifistore::detail {

/// An ordinary relation accepts a subset of the three determined order signs.
enum class OrderRelation : unsigned {
    less = 1U,
    equal = 2U,
    greater = 4U,
    at_most = 1U | 2U,
    at_least = 2U | 4U,
    unequal = 1U | 4U,
};

/// Interpret an admitted comparison spelling in the determined order domain.
[[nodiscard]] constexpr std::optional<OrderRelation> read_order_relation(std::string_view name) noexcept {
    if (name == "=") {
        return OrderRelation::equal;
    }
    if (name == "!=" || name == "<>") {
        return OrderRelation::unequal;
    }
    if (name == "<") {
        return OrderRelation::less;
    }
    if (name == "<=") {
        return OrderRelation::at_most;
    }
    if (name == ">") {
        return OrderRelation::greater;
    }
    if (name == ">=") {
        return OrderRelation::at_least;
    }
    return std::nullopt;
}

} // namespace glifistore::detail
