// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/state.hpp"
#include "types/composite_key_members.hpp"

#include <algorithm>
#include <cassert>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <new>
#include <set>
#include <span>
#include <type_traits>
#include <utility>

namespace glifistore::detail {

/// Check ordered members before they can address the schema or a row.
[[nodiscard]] inline bool valid_composite_primary_key(std::span<const Column> schema,
                                                      std::span<const std::size_t> key) noexcept {
    if (!CompositeKeyMembers<kMaxColumns>::valid_count(schema.size(), key.size()) ||
        std::ranges::any_of(schema, &Column::primary_key)) {
        return false;
    }
    CompositeKeyMembers<kMaxColumns> members(schema);
    return std::ranges::all_of(key, [&](std::size_t column) { return members.add(column); });
}

/// Compare admitted components in constraint order, stopping at the first difference.
template <typename Compare>
    requires std::invocable<Compare&, std::size_t> &&
             std::same_as<std::invoke_result_t<Compare&, std::size_t>, std::partial_ordering>
[[nodiscard]] std::partial_ordering compare_composite_key_members(std::span<const std::size_t> key,
                                                                  Compare&& compare) {
    for (const auto column : key) {
        if (const auto order = compare(column); order != 0) {
            return order;
        }
    }
    return std::partial_ordering::equivalent;
}

/// Borrow two typed components independently, including while either reader uses scratch.
template <typename Left, typename Right>
    requires std::same_as<std::invoke_result_t<Left&, std::size_t, Value&>, const Value&> &&
             std::same_as<std::invoke_result_t<Right&, std::size_t, Value&>, const Value&>
[[nodiscard]] std::partial_ordering compare_composite_primary_keys(std::span<const std::size_t> key,
                                                                   Left&& left, Right&& right) {
    Value left_scratch;
    Value right_scratch;
    return compare_composite_key_members(key, [&](std::size_t column) {
        const auto& first = left(column, left_scratch);
        const auto& second = right(column, right_scratch);
        return first <=> second;
    });
}

/// Compare base and delta rows directly, using signed cells for fixed-width BIGINT components.
[[nodiscard]] inline std::partial_ordering compare_composite_row_keys(std::span<const Column> schema,
                                                                      std::span<const std::size_t> key,
                                                                      const ColumnSegment* base,
                                                                      const DeltaRows& delta,
                                                                      std::size_t left, std::size_t right) {
    const auto base_rows = base ? base->row_count : 0;
    if (left >= base_rows && right >= base_rows) {
        // Resolve logical ordinals once, even when the directory has gaps.
        if (delta.stores_bigints()) {
            const auto first = delta.bigints_at(left - base_rows);
            const auto second = delta.bigints_at(right - base_rows);
            return compare_composite_key_members(key, [&](std::size_t column) -> std::partial_ordering {
                return first[column] <=> second[column];
            });
        }
        const auto first = delta[left - base_rows];
        const auto second = delta[right - base_rows];
        return compare_composite_key_members(
            key, [&](std::size_t column) { return first[column] <=> second[column]; });
    }
    return compare_composite_key_members(key, [&](std::size_t column) -> std::partial_ordering {
        if (schema[column].type == SqlType::bigint) {
            const auto bigint = [&](std::size_t row) -> const std::int64_t& {
                return row < base_rows ? base->bigint_cell_at(row, column)
                                       : delta.bigint_cell_at(row - base_rows, column);
            };
            return bigint(left) <=> bigint(right);
        }
        const auto scalar = [&](std::size_t row) -> const Value& {
            return row < base_rows ? base->columns[column][row] : delta[row - base_rows][column];
        };
        return scalar(left) <=> scalar(right);
    });
}

/// Borrow the original schema and row owners without building a key value.
[[nodiscard]] inline std::partial_ordering compare_composite_table_keys(const Table& table, std::size_t left,
                                                                        std::size_t right) {
    return compare_composite_row_keys(table.columns, table.primary_key_columns, table.base.get(), table.delta,
                                      left, right);
}

/// Admit consecutive logical rows while borrowing their checked key cells from a stable owner.
template <typename Compare>
    requires std::same_as<std::invoke_result_t<const Compare&, std::size_t, std::size_t>,
                          std::partial_ordering>
class CompositePrimaryKeys {
  public:
    explicit CompositePrimaryKeys(Compare compare) : members_(Less{std::move(compare)}) {}

    CompositePrimaryKeys(const CompositePrimaryKeys&) = delete;
    CompositePrimaryKeys& operator=(const CompositePrimaryKeys&) = delete;

    /// Keep a strict prefix without allocations and replay it only on an inversion.
    [[nodiscard]] bool insert(std::size_t row) {
        assert(row == accepted_ && row < kMaxRows);
        const auto ordinal = static_cast<std::uint32_t>(row);
        if (ordered_) {
            if (row == 0) {
                ++accepted_;
                return true;
            }
            const auto order = members_.key_comp().compare(row - 1, row);
            if (order < 0) {
                ++accepted_;
                return true;
            }
            if (order == 0) {
                return false;
            }
            // The checked prefix is already increasing in key order.
            for (std::uint32_t prior = 0; prior < ordinal; ++prior) {
                recent_ = members_.emplace_hint(members_.end(), prior);
            }
            ordered_ = false;
        }
        const auto compare = members_.key_comp().compare;
        const auto after_recent = compare(*recent_, ordinal);
        if (after_recent == 0) {
            return false;
        }
        if (after_recent < 0) {
            // An ascending run can use the interval immediately following its last admitted node.
            const auto next = std::next(recent_);
            const auto before_next =
                next == members_.end() ? std::partial_ordering::less : compare(ordinal, *next);
            if (before_next < 0) {
                recent_ = members_.emplace_hint(next, ordinal);
                ++accepted_;
                return true;
            }
            if (before_next == 0) {
                return false;
            }
        }
        const auto [position, inserted] = members_.insert(ordinal);
        if (inserted) {
            recent_ = position;
            ++accepted_;
        }
        return inserted;
    }

    /// Report whether encounter order already witnesses the complete key order.
    [[nodiscard]] bool ordered() const noexcept {
        return ordered_;
    }

    /// Keep a retained permutation only if it matches the freshly validated ranks exactly.
    [[nodiscard]] bool matches_permutation(const MemoryKeyOrder& order) const {
        assert(!ordered_ && order.order && order.row_count == accepted_);
        if (!order.deletions) {
            return std::ranges::equal(members_, *order.order);
        }
        std::size_t rank = 0;
        return std::ranges::all_of(
            members_, [&](std::uint32_t ordinal) { return ordinal == order.live_ordinal(rank++); });
    }

    /// Reuse the validated in-order traversal without reading any tuple cells again.
    [[nodiscard]] std::optional<MemoryKeyOrder> take_order() const {
        const auto count = static_cast<std::uint32_t>(accepted_);
        if (ordered_) {
            return MemoryKeyOrder{count};
        }
        try {
            auto order = std::make_shared<std::vector<std::uint32_t>>();
            order->reserve(accepted_);
            std::ranges::copy(members_, std::back_inserter(*order));
            return MemoryKeyOrder{count, std::move(order)};
        } catch (const std::bad_alloc&) {
            return std::nullopt;
        }
    }

  private:
    static_assert(kMaxRows <= std::numeric_limits<std::uint32_t>::max());

    struct Less {
        Compare compare;

        /// Both keys belong to the same admitted schema and have total scalar order.
        bool operator()(std::uint32_t left, std::uint32_t right) const {
            return compare(left, right) < 0;
        }
    };

    using Members = std::set<std::uint32_t, Less>;
    Members members_;
    typename Members::const_iterator recent_ = members_.end();
    std::size_t accepted_ = 0;
    bool ordered_ = true;
};

} // namespace glifistore::detail
