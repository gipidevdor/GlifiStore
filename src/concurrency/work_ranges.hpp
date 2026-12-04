// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>

namespace glifistore::detail {

struct WorkRange {
    std::size_t begin;
    std::size_t end;
};

struct WorkRanges {
    std::size_t items;
    std::size_t count;

    /// Maps a partition index to its contiguous item range.
    // At most one extra item per range. Intermediate endpoints are bounded by items.
    [[nodiscard]] constexpr WorkRange range(std::size_t index) const noexcept {
        assert(count <= items && index < count);
        const auto size = items / count;
        const auto remainder = items % count;
        const auto begin = index * size + std::min(index, remainder);
        return {begin, begin + size + (index < remainder ? 1U : 0U)};
    }
};

} // namespace glifistore::detail
