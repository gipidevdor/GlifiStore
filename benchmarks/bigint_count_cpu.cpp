// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "bigint_count_cpu.hpp"

#include <algorithm>
#include <bit>
#include <limits>
#include <new>
#include <utility>

namespace glifistore::benchmarks {
namespace {

using platform::BigintCountThreshold;
using platform::kMaxMetalBigintCountRows;
using platform::kMaxMetalBigintCountThresholds;

constexpr std::size_t kWordBits = 64;
constexpr std::uint64_t kAllValid = std::numeric_limits<std::uint64_t>::max();
constexpr auto kMaxIndexLevels = std::bit_width(kMaxMetalBigintCountRows - 1) + 1;
static_assert(kMaxMetalBigintCountRows <= std::numeric_limits<std::uint32_t>::max());
static_assert(kMaxMetalBigintCountRows <=
              std::numeric_limits<std::size_t>::max() / ((kMaxIndexLevels + 1) * sizeof(std::int64_t)));

/// Rounds the row count up to its number of validity words.
std::size_t bitmap_words(std::size_t rows) noexcept {
    return (rows + kWordBits - 1) / kWordBits;
}

/// Checks row caps, matched column lengths and optional bitmap extents.
[[nodiscard]] Result<void> check_column_extents(ColumnVector<const std::int64_t> left,
                                                ColumnVector<const std::int64_t> right) {
    const auto rows = left.values.size();
    if (rows > kMaxMetalBigintCountRows || right.values.size() > kMaxMetalBigintCountRows) {
        return std::unexpected(Error{ErrorCode::limit, "BIGINT count row limit exceeded"});
    }
    const auto words = bitmap_words(rows);
    if (rows != right.values.size() || (!left.validity.empty() && left.validity.size() != words) ||
        (!right.validity.empty() && right.validity.size() != words)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "BIGINT count column extent mismatch"});
    }
    return {};
}

/// Intersects validity words and masks the unused bits in the last word.
std::uint64_t joint_validity(ColumnVector<const std::int64_t> left, ColumnVector<const std::int64_t> right,
                             std::size_t word) noexcept {
    const auto left_word = left.validity.empty() ? kAllValid : left.validity[word];
    const auto right_word = right.validity.empty() ? kAllValid : right.validity[word];
    const auto used_bits = std::min(kWordBits, left.values.size() - word * kWordBits);
    return (left_word & right_word) & (kAllValid >> (kWordBits - used_bits));
}

/// Checks the threshold cap and the matching result extent.
[[nodiscard]] Result<void> check_result_extent(std::size_t requested, std::size_t supplied) {
    if (requested > kMaxMetalBigintCountThresholds) {
        return std::unexpected(Error{ErrorCode::limit, "BIGINT count threshold limit exceeded"});
    }
    if (requested != supplied) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "BIGINT count result extent mismatch"});
    }
    return {};
}

/// Combines strict signed comparisons into a count contribution.
std::uint32_t matches(std::int64_t left, std::int64_t right, BigintCountThreshold threshold) noexcept {
    const auto left_matches = static_cast<std::uint32_t>(left > threshold.left_min);
    const auto right_matches = static_cast<std::uint32_t>(right > threshold.right_min);
    return left_matches & right_matches;
}

/// Accumulates each threshold's count over adjacent dense column pairs.
void count_dense(std::span<const std::int64_t> left, std::span<const std::int64_t> right,
                 std::span<const BigintCountThreshold> thresholds, std::span<std::uint32_t> counts) noexcept {
    for (std::size_t query = 0; query < thresholds.size(); ++query) {
        const auto threshold = thresholds[query];
        std::uint32_t count = 0;
        for (std::size_t row = 0; row < left.size(); ++row) {
            count += matches(left[row], right[row], threshold);
        }
        counts[query] = count;
    }
}

} // namespace

/// Counts borrowed pairs directly, visiting only jointly valid bits when needed.
[[nodiscard]] Result<void> count_borrowed_bigints(ColumnVector<const std::int64_t> left,
                                                  ColumnVector<const std::int64_t> right,
                                                  std::span<const BigintCountThreshold> thresholds,
                                                  std::span<std::uint32_t> counts) {
    if (const auto checked = check_column_extents(left, right); !checked) {
        return checked;
    }
    if (const auto checked = check_result_extent(thresholds.size(), counts.size()); !checked) {
        return checked;
    }
    if (left.validity.empty() && right.validity.empty()) {
        count_dense(left.values, right.values, thresholds, counts);
        return {};
    }

    const auto words = bitmap_words(left.values.size());
    for (std::size_t query = 0; query < thresholds.size(); ++query) {
        const auto threshold = thresholds[query];
        std::uint32_t count = 0;
        for (std::size_t word = 0; word < words; ++word) {
            for (auto valid = joint_validity(left, right, word); valid != 0; valid &= valid - 1) {
                const auto row = word * kWordBits + static_cast<std::size_t>(std::countr_zero(valid));
                count += matches(left.values[row], right.values[row], threshold);
            }
        }
        counts[query] = count;
    }
    return {};
}

/// Compacts jointly valid pairs into two contiguous column spans.
[[nodiscard]] Result<BigintCountRows> BigintCountRows::prepare(ColumnVector<const std::int64_t> left,
                                                               ColumnVector<const std::int64_t> right) {
    if (auto checked = check_column_extents(left, right); !checked) {
        return std::unexpected(std::move(checked.error()));
    }

    const auto rows = left.values.size();
    try {
        BigintCountRows prepared;
        if (left.validity.empty() && right.validity.empty()) {
            prepared.values_.reserve(2 * rows);
            prepared.values_.append_range(left.values);
            prepared.values_.append_range(right.values);
            return prepared;
        }

        const auto words = bitmap_words(rows);
        std::size_t present = 0;
        for (std::size_t word = 0; word < words; ++word) {
            present += static_cast<std::size_t>(std::popcount(joint_validity(left, right, word)));
        }
        prepared.values_.resize(2 * present);
        std::size_t output = 0;
        for (std::size_t word = 0; word < words; ++word) {
            for (auto valid = joint_validity(left, right, word); valid != 0; valid &= valid - 1) {
                const auto row = word * kWordBits + static_cast<std::size_t>(std::countr_zero(valid));
                prepared.values_[output] = left.values[row];
                prepared.values_[present + output] = right.values[row];
                ++output;
            }
        }
        return prepared;
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, "allocate compact BIGINT count rows"});
    }
}

/// Runs the dense counting kernel on the compact owned pairs.
[[nodiscard]] Result<void> BigintCountRows::count(std::span<const BigintCountThreshold> thresholds,
                                                  std::span<std::uint32_t> counts) const {
    if (const auto checked = check_result_extent(thresholds.size(), counts.size()); !checked) {
        return checked;
    }
    const auto values = std::span{values_};
    count_dense(values.first(size()), values.subspan(size()), thresholds, counts);
    return {};
}

/// Reports the number of packed pairs across the two columns.
std::size_t BigintCountRows::size() const noexcept {
    return values_.size() / 2;
}

/// Reports the bytes occupied by the packed values.
std::size_t BigintCountRows::storage_bytes() const noexcept {
    return values_.size() * sizeof(std::int64_t);
}

/// Builds sorted left keys and successive merge levels for the right keys.
[[nodiscard]] Result<IndexedBigintCounts> IndexedBigintCounts::prepare(const BigintCountRows& points) {
    const auto rows = points.size();
    try {
        IndexedBigintCounts prepared;
        if (rows == 0) {
            return prepared;
        }

        struct Point {
            std::int64_t left;
            std::int64_t right;
        };

        std::vector<Point> sorted;
        sorted.reserve(rows);
        for (std::size_t row = 0; row < rows; ++row) {
            sorted.push_back(Point{points.values_[row], points.values_[rows + row]});
        }
        std::ranges::sort(sorted, {}, &Point::left);

        const auto levels = static_cast<std::size_t>(std::bit_width(rows - 1)) + 1;
        prepared.sorted_left_.resize(rows);
        prepared.right_levels_.resize(rows * levels);
        for (std::size_t row = 0; row < rows; ++row) {
            prepared.sorted_left_[row] = sorted[row].left;
            prepared.right_levels_[row] = sorted[row].right;
        }

        const auto layers = std::span{prepared.right_levels_};
        for (std::size_t level = 1; level < levels; ++level) {
            const auto width = std::size_t{1} << level;
            const auto previous = layers.subspan((level - 1) * rows, rows);
            const auto current = layers.subspan(level * rows, rows);
            for (std::size_t begin = 0; begin < rows; begin += width) {
                const auto middle = std::min(rows, begin + width / 2);
                const auto end = std::min(rows, begin + width);
                std::ranges::merge(previous.subspan(begin, middle - begin),
                                   previous.subspan(middle, end - middle), current.subspan(begin).begin());
            }
        }
        return prepared;
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, "allocate BIGINT count index"});
    }
}

/// Searches the left suffix and counts right-key matches in aligned sorted blocks.
[[nodiscard]] Result<void> IndexedBigintCounts::count(std::span<const BigintCountThreshold> thresholds,
                                                      std::span<std::uint32_t> counts) const {
    if (const auto checked = check_result_extent(thresholds.size(), counts.size()); !checked) {
        return checked;
    }
    const auto rows = sorted_left_.size();
    if (rows == 0) {
        std::ranges::fill(counts, 0);
        return {};
    }
    const auto depth = right_levels_.size() / rows - 1;
    const auto layers = std::span{right_levels_};
    for (std::size_t query = 0; query < thresholds.size(); ++query) {
        const auto threshold = thresholds[query];
        const auto first = std::ranges::upper_bound(sorted_left_, threshold.left_min);
        auto begin = static_cast<std::size_t>(first - sorted_left_.begin());
        std::uint32_t count = 0;
        while (begin < rows) {
            const auto alignment = static_cast<std::size_t>(std::countr_zero(begin));
            const auto level = std::min(depth, alignment);
            const auto width = std::min(rows - begin, std::size_t{1} << level);
            const auto block = layers.subspan(level * rows + begin, width);
            const auto match = std::ranges::upper_bound(block, threshold.right_min);
            count += static_cast<std::uint32_t>(block.end() - match);
            begin += width;
        }
        counts[query] = count;
    }
    return {};
}

/// Reports the bytes occupied by keys and sorted right-key levels.
std::size_t IndexedBigintCounts::storage_bytes() const noexcept {
    return (sorted_left_.size() + right_levels_.size()) * sizeof(std::int64_t);
}

} // namespace glifistore::benchmarks
