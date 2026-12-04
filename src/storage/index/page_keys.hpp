// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <bit>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>

namespace glifistore::storage::detail {

using IndexKey = std::span<const std::byte>;

inline constexpr std::size_t kIndexPageHeaderBytes = 16;
inline constexpr std::size_t kMaxIndexPageBytes = 32768;

/// Accept only the supported power-of-two index page extents.
[[nodiscard]] constexpr bool index_page_extent(std::size_t bytes) noexcept {
    return bytes == 4096 || bytes == 8192 || bytes == 16384 || bytes == kMaxIndexPageBytes;
}

/// Reserve enough room for several keys by bounding each key to a quarter page.
[[nodiscard]] constexpr std::size_t max_index_key_bytes(std::size_t bytes) noexcept {
    return index_page_extent(bytes) ? (bytes - kIndexPageHeaderBytes) / 4 - 12 : 0;
}

/// Compare keys as unsigned bytes, resolving equal prefixes by length.
[[nodiscard]] constexpr std::strong_ordering compare_index_keys(IndexKey left, IndexKey right) noexcept {
    if (left.size() == sizeof(std::uint64_t) && right.size() == sizeof(std::uint64_t)) {
        const auto left_value =
            std::byteswap(core::read_le<std::uint64_t>(left.first<sizeof(std::uint64_t)>()));
        const auto right_value =
            std::byteswap(core::read_le<std::uint64_t>(right.first<sizeof(std::uint64_t)>()));
        return left_value <=> right_value;
    }
    if (left.size() == sizeof(std::uint16_t) && right.size() == sizeof(std::uint16_t)) {
        const auto left_value =
            std::byteswap(core::read_le<std::uint16_t>(left.first<sizeof(std::uint16_t)>()));
        const auto right_value =
            std::byteswap(core::read_le<std::uint16_t>(right.first<sizeof(std::uint16_t)>()));
        return left_value <=> right_value;
    }
    return std::lexicographical_compare_three_way(left.begin(), left.end(), right.begin(), right.end());
}

/// Binary-search the first ordinal outside a monotone prefix.
template <std::predicate<std::size_t> Before>
[[nodiscard]] constexpr std::size_t partition_ordinal(std::size_t count, Before before) {
    std::size_t first = 0;
    while (count != 0) {
        const auto half = count / 2;
        const auto middle = first + half;
        const auto discard_prefix = before(middle);
        first = discard_prefix ? middle + 1 : first;
        count = discard_prefix ? count - half - 1 : half;
    }
    return first;
}

/// Detect intersection between borrowed and writable byte extents before mutation.
[[nodiscard]] inline bool index_page_spans_overlap(IndexKey left, IndexKey right) noexcept {
    if (left.empty() || right.empty()) {
        return false;
    }
    const auto before = std::less<const std::byte*>{};
    return before(left.data(), right.data() + right.size()) &&
           before(right.data(), left.data() + left.size());
}

} // namespace glifistore::storage::detail
