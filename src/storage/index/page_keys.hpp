#pragma once

#include <algorithm>
#include <compare>
#include <cstddef>
#include <functional>
#include <span>

namespace glifistore::storage::detail {

using IndexKey = std::span<const std::byte>;

inline constexpr std::size_t kIndexPageHeaderBytes = 16;
inline constexpr std::size_t kMaxIndexPageBytes = 32768;

[[nodiscard]] constexpr bool index_page_extent(std::size_t bytes) noexcept {
    return bytes == 4096 || bytes == 8192 || bytes == 16384 || bytes == kMaxIndexPageBytes;
}

[[nodiscard]] constexpr std::size_t max_index_key_bytes(std::size_t bytes) noexcept {
    return index_page_extent(bytes) ? (bytes - kIndexPageHeaderBytes) / 4 - 12 : 0;
}

[[nodiscard]] constexpr std::strong_ordering compare_index_keys(IndexKey left, IndexKey right) noexcept {
    return std::lexicographical_compare_three_way(left.begin(), left.end(), right.begin(), right.end());
}

[[nodiscard]] inline bool index_page_spans_overlap(IndexKey left, IndexKey right) noexcept {
    if (left.empty() || right.empty()) {
        return false;
    }
    const auto before = std::less<const std::byte*>{};
    return before(left.data(), right.data() + right.size()) &&
           before(right.data(), left.data() + left.size());
}

} // namespace glifistore::storage::detail
