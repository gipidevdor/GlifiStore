// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <algorithm>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <type_traits>

namespace glifistore::detail {

/// Boundaries are the survivor counts before removed positions, in nondecreasing order.
template <typename Entry, std::size_t Extent, typename Projection = std::identity>
    requires std::same_as<std::remove_cvref_t<std::invoke_result_t<Projection&, const Entry&>>,
                          std::uint32_t> &&
             std::is_nothrow_invocable_v<Projection&, const Entry&>
[[nodiscard]] constexpr auto first_deletion_after(std::span<const Entry, Extent> boundaries, std::size_t rank,
                                                  Projection projection = {}) noexcept {
    return std::ranges::upper_bound(boundaries, rank, std::ranges::less{}, projection);
}

/// Later boundaries lose one survivor when the removed live rank precedes them.
[[nodiscard]] constexpr std::uint32_t shift_later_deletion(std::uint32_t boundary) noexcept {
    assert(boundary != 0);
    return boundary - 1U;
}

} // namespace glifistore::detail
