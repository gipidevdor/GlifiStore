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

/// Owns the geometry of a balanced partition with no empty ranges.
class WorkRanges {
  public:
    /// Bounds the requested number of ranges by the available extent.
    constexpr WorkRanges(std::size_t items, std::size_t maximum_ranges) noexcept
        : count_(std::min(items, maximum_ranges)), width_(count_ == 0 ? 0 : items / count_),
          extra_(count_ == 0 ? 0 : items % count_) {}

    [[nodiscard]] constexpr std::size_t count() const noexcept {
        return count_;
    }

    /// Starts at the total length of preceding ranges and ends at the next prefix.
    [[nodiscard]] constexpr WorkRange range(std::size_t index) const noexcept {
        assert(index < count_);
        const auto begin = index * width_ + std::min(index, extra_);
        return {begin, begin + width_ + (index < extra_ ? 1U : 0U)};
    }

  private:
    std::size_t count_;
    std::size_t width_;
    std::size_t extra_;
};

} // namespace glifistore::detail
