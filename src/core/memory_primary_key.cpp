// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/memory_primary_key.hpp"

#include "core/state.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <numeric>
#include <ranges>
#include <span>
#include <utility>

namespace glifistore::detail {
namespace {

static_assert(kMaxRows <= std::numeric_limits<std::uint32_t>::max());
static_assert(kMaxColumns <= std::numeric_limits<std::uint32_t>::max());
constexpr std::uint32_t kMaxCompactPermutationRows = 256;

/// Checks that the supplied column is a supported non-null primary key in a delta-only table.
bool valid_primary(const Table& table, std::size_t column) noexcept {
    return !table.base && table.delta.size() <= kMaxRows && table.columns.size() <= kMaxColumns &&
           column < table.columns.size() && table.columns[column].primary_key &&
           !table.columns[column].nullable && table.columns[column].type <= SqlType::day_time_interval &&
           (!table.delta.stores_bigints() || table.columns[column].type == SqlType::bigint);
}

/// Detects a dense BIGINT span from the retained endpoints of a strictly ordered sequence.
MemoryPrimaryKeyLookup make_ordered_lookup(const Table& table, std::size_t column,
                                           std::optional<std::size_t> removed = std::nullopt) noexcept {
    const auto rows = table.delta.size() - removed.has_value();
    bool dense_bigint = false;
    if (rows != 0 && table.columns[column].type == SqlType::bigint) {
        const auto last_ordinal = table.delta.size() - 1;
        const auto first = table.delta.bigint_cell_at(removed == 0 ? 1 : 0, column);
        const auto last = table.delta.bigint_cell_at(last_ordinal - (removed == last_ordinal), column);
        dense_bigint = bigint_key_distance(first, last) == rows - 1;
    }
    return {static_cast<std::uint32_t>(column), static_cast<std::uint32_t>(rows), {}, {}, dense_bigint};
}

/// Checks the lookup against the table's current row owner before borrowing it.
const MemoryPrimaryKeyLookup* checked_lookup(const Table& table) noexcept {
    if (!table.memory_primary_key) {
        return nullptr;
    }
    const auto& lookup = *table.memory_primary_key;
    const auto removed = lookup.deletions ? lookup.deletions->size() : 0;
    if (!valid_primary(table, lookup.column) || lookup.row_count != table.delta.size() ||
        removed > DeltaRows::kRowsPerBlock ||
        (lookup.order ? lookup.order->size() != lookup.row_count + removed : removed != 0)) {
        return nullptr;
    }
    return std::addressof(lookup);
}

/// Skip deleted sorted ranks and recover the original encounter ordinal.
std::uint32_t original_permuted_ordinal(const MemoryPrimaryKeyLookup& lookup, std::size_t rank) noexcept {
    if (lookup.deletions) {
        const auto& deletions = *lookup.deletions;
        if (rank >= deletions.front().rank_boundary) {
            const auto upper =
                std::ranges::upper_bound(deletions, rank, {}, &PermutedKeyDeletion::rank_boundary);
            rank += static_cast<std::size_t>(upper - deletions.begin());
        }
    }
    return (*lookup.order)[rank];
}

/// Convert an original survivor ordinal to its current live encounter position.
std::uint32_t visible_original_ordinal(const MemoryPrimaryKeyLookup& lookup, std::uint32_t ordinal) noexcept {
    if (!lookup.deletions) {
        return ordinal;
    }
    const auto& deletions = *lookup.deletions;
    const auto lower =
        std::ranges::lower_bound(deletions, ordinal, {}, &PermutedKeyDeletion::original_ordinal);
    return ordinal - static_cast<std::uint32_t>(lower - deletions.begin());
}

/// A permutation built before the first hole still indexes the retained physical slots.
bool borrows_original_physical_rows(const Table& table, const MemoryPrimaryKeyLookup& lookup) noexcept {
    return lookup.deletions && lookup.order->size() == table.delta.physical_row_count();
}

/// Search live ranks and borrow directly from physical slots when the owner proves the coordinates.
template <typename Key, typename KeyAt, typename PhysicalKeyAt>
std::size_t lower_permuted_rank(const MemoryPrimaryKeyLookup& lookup, const Key& key, const KeyAt& key_at,
                                const PhysicalKeyAt& physical_key_at, bool physical) noexcept {
    if (!lookup.deletions) {
        const auto& order = *lookup.order;
        const auto found = std::ranges::lower_bound(order, key, {}, key_at);
        return static_cast<std::size_t>(found - order.begin());
    }
    const auto ranks = std::views::iota(std::size_t{0}, static_cast<std::size_t>(lookup.row_count));
    const auto found =
        physical
            ? std::ranges::lower_bound(ranks, key, {},
                                       [&](std::size_t rank) -> const Key& {
                                           return physical_key_at(original_permuted_ordinal(lookup, rank));
                                       })
            : std::ranges::lower_bound(ranks, key, {}, [&](std::size_t rank) -> const Key& {
                  return key_at(visible_original_ordinal(lookup, original_permuted_ordinal(lookup, rank)));
              });
    return static_cast<std::size_t>(found - ranks.begin());
}

/// Preserve direct lookup by remapping a short permutation in one bounded copy.
std::shared_ptr<const std::vector<std::uint32_t>> compact_permutation(const MemoryPrimaryKeyLookup& lookup,
                                                                      std::size_t rank, std::uint32_t row) {
    const auto order = std::span<const std::uint32_t>{*lookup.order};
    auto next = std::make_shared<std::vector<std::uint32_t>>(lookup.row_count - 1);
    const auto remap = [row](std::uint32_t ordinal) noexcept {
        return ordinal - static_cast<std::uint32_t>(ordinal > row);
    };
    std::ranges::transform(order.first(rank), next->begin(), remap);
    std::ranges::transform(order.subspan(rank + 1), next->begin() + static_cast<std::ptrdiff_t>(rank), remap);
    return next;
}

/// Insert each deletion coordinate in its own sorted sequence without moving permutation contents.
std::shared_ptr<const std::vector<PermutedKeyDeletion>>
prepare_permuted_deletions(const MemoryPrimaryKeyLookup& lookup, std::uint32_t rank, std::uint32_t row) {
    const auto existing = lookup.deletions ? std::span<const PermutedKeyDeletion>{*lookup.deletions}
                                           : std::span<const PermutedKeyDeletion>{};
    const auto rank_position = static_cast<std::size_t>(
        std::ranges::upper_bound(existing, rank, {}, &PermutedKeyDeletion::rank_boundary) - existing.begin());
    const auto row_position = static_cast<std::size_t>(
        std::ranges::lower_bound(existing, row, {}, &PermutedKeyDeletion::original_ordinal) -
        existing.begin());
    auto next = std::make_shared<std::vector<PermutedKeyDeletion>>();
    next->reserve(existing.size() + 1);
    for (std::size_t index = 0; index <= existing.size(); ++index) {
        // Later rank boundaries lose one more live key. The stored original ordinals stay fixed.
        const auto boundary = index < rank_position    ? existing[index].rank_boundary
                              : index == rank_position ? rank
                                                       : existing[index - 1].rank_boundary - 1U;
        const auto ordinal = index < row_position    ? existing[index].original_ordinal
                             : index == row_position ? row
                                                     : existing[index - 1].original_ordinal;
        next->push_back({boundary, ordinal});
    }
    return next;
}

} // namespace

/// Keeps an ordered witness or sorts row ordinals and rejects duplicate keys.
Result<MemoryPrimaryKeyLookup> build_memory_primary_key(const Table& table, std::size_t column,
                                                        bool ordered) try {
    if (!valid_primary(table, column)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid memory primary-key owner"});
    }
    const auto rows = table.delta.size();
    if (ordered) {
        return make_ordered_lookup(table, column);
    }

    auto order = std::make_shared<std::vector<std::uint32_t>>(rows);
    std::iota(order->begin(), order->end(), std::uint32_t{0});
    const auto duplicate = [&](const auto& key_at) {
        std::ranges::sort(*order, {}, key_at);
        return std::ranges::adjacent_find(*order, {}, key_at) != order->end();
    };
    const auto repeated =
        table.columns[column].type == SqlType::bigint
            ? duplicate([&](std::uint32_t row) -> const std::int64_t& {
                  return table.delta.bigint_cell_at(row, column);
              })
            : duplicate([&](std::uint32_t row) -> const Value& { return table.delta[row][column]; });
    if (repeated) {
        return std::unexpected(Error{ErrorCode::corruption, "duplicate persisted PRIMARY KEY"});
    }
    return MemoryPrimaryKeyLookup{static_cast<std::uint32_t>(column), static_cast<std::uint32_t>(rows),
                                  std::move(order)};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory for primary-key lookup"});
}

/// Prepares a bounded rank and ordinal mask while sharing the original permutation.
Result<MemoryPrimaryKeyLookup> prepare_primary_key_after_delete(const Table& table, std::size_t row) try {
    const auto* lookup = checked_lookup(table);
    if (!lookup || row >= lookup->row_count) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid primary-key deletion owner or row"});
    }
    const auto remaining = lookup->row_count - 1;
    if (!lookup->order || remaining <= 1) {
        return make_ordered_lookup(table, lookup->column, row);
    }

    const bool physical = borrows_original_physical_rows(table, *lookup);
    const auto column = lookup->column;
    const auto find = [&](const auto& key_at, const auto& physical_key_at) {
        return lower_permuted_rank(*lookup, key_at(row), key_at, physical_key_at, physical);
    };
    const auto rank =
        table.columns[column].type == SqlType::bigint
            ? find(
                  [&](std::size_t ordinal) -> const std::int64_t& {
                      return table.delta.bigint_cell_at(ordinal, column);
                  },
                  [&](std::size_t ordinal) -> const std::int64_t& {
                      return table.delta.bigint_physical_key(ordinal, column);
                  })
            : find([&](std::size_t ordinal) -> const Value& { return table.delta[ordinal][column]; },
                   [&](std::size_t ordinal) -> const Value& {
                       return table.delta.boxed_physical_key(ordinal, column);
                   });
    if (rank == lookup->row_count) {
        return std::unexpected(Error{ErrorCode::execution, "missing row in primary-key lookup"});
    }
    const auto ordinal = original_permuted_ordinal(*lookup, rank);
    if (visible_original_ordinal(*lookup, ordinal) != row) {
        return std::unexpected(Error{ErrorCode::execution, "missing row in primary-key lookup"});
    }
    if (!lookup->deletions && lookup->row_count <= kMaxCompactPermutationRows) {
        return MemoryPrimaryKeyLookup{column, remaining, compact_permutation(*lookup, rank, ordinal)};
    }
    auto deletions = prepare_permuted_deletions(*lookup, static_cast<std::uint32_t>(rank), ordinal);
    return MemoryPrimaryKeyLookup{column, remaining, lookup->order, std::move(deletions)};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory for primary-key deletion"});
}

/// Records an ordered BIGINT witness after a validated append.
void record_ordered_memory_primary_key(Table& table) noexcept {
    const auto primary = std::ranges::find(table.columns, true, &Column::primary_key);
    if (primary != table.columns.end() && primary->type == SqlType::bigint) {
        const auto column = static_cast<std::size_t>(primary - table.columns.begin());
        if (valid_primary(table, column)) {
            table.memory_primary_key = make_ordered_lookup(table, column);
            return;
        }
    }
    table.memory_primary_key.reset();
}

/// Check that the current witness orders visible BIGINT rows directly.
bool has_ordered_memory_primary_key(const Table& table) noexcept {
    const auto* lookup = checked_lookup(table);
    return lookup && !lookup->order && table.columns[lookup->column].type == SqlType::bigint;
}

/// Uses direct offsets for dense keys and binary search for sparse or indirect order.
MemoryPrimaryKeyProbe probe_memory_primary_key(const Table& table, const Value& key) noexcept {
    const auto* lookup = checked_lookup(table);
    if (!lookup || key.index() != static_cast<std::size_t>(table.columns[lookup->column].type) + 1) {
        return {};
    }
    if (lookup->dense_bigint) {
        const auto first = table.delta.bigint_cell_at(0, lookup->column);
        const auto probe = std::get<std::int64_t>(key);
        if (probe >= first) {
            const auto offset = bigint_key_distance(first, probe);
            if (offset < lookup->row_count) {
                return {true, static_cast<std::size_t>(offset)};
            }
        }
        return {true, std::nullopt};
    }
    if (const auto* real = std::get_if<double>(&key); real && !std::isfinite(*real)) {
        return {};
    }
    const auto locate = [&](const auto& value, const auto& key_at,
                            const auto& physical_key_at) -> MemoryPrimaryKeyProbe {
        if (lookup->order && !lookup->deletions) {
            const auto row = std::ranges::lower_bound(*lookup->order, value, {}, key_at);
            if (row != lookup->order->end() && key_at(*row) == value) {
                return {true, *row};
            }
            return {true, std::nullopt};
        }
        if (lookup->order) {
            const bool physical = borrows_original_physical_rows(table, *lookup);
            const auto rank = lower_permuted_rank(*lookup, value, key_at, physical_key_at, physical);
            if (rank < lookup->row_count) {
                const auto ordinal = original_permuted_ordinal(*lookup, rank);
                if (physical) {
                    if (physical_key_at(ordinal) == value) {
                        return {true, visible_original_ordinal(*lookup, ordinal)};
                    }
                } else {
                    const auto row = visible_original_ordinal(*lookup, ordinal);
                    if (key_at(row) == value) {
                        return {true, row};
                    }
                }
            }
        } else {
            const auto rows = std::views::iota(std::size_t{0}, lookup->row_count);
            const auto row = std::ranges::lower_bound(rows, value, {}, key_at);
            if (row != rows.end() && key_at(*row) == value) {
                return {true, *row};
            }
        }
        return {true, std::nullopt};
    };
    if (const auto* integer = std::get_if<std::int64_t>(&key)) {
        return locate(
            *integer,
            [&](std::size_t row) -> const std::int64_t& {
                return table.delta.bigint_cell_at(row, lookup->column);
            },
            [&](std::size_t row) -> const std::int64_t& {
                return table.delta.bigint_physical_key(row, lookup->column);
            });
    }
    return locate(
        key, [&](std::size_t row) -> const Value& { return table.delta[row][lookup->column]; },
        [&](std::size_t row) -> const Value& { return table.delta.boxed_physical_key(row, lookup->column); });
}

} // namespace glifistore::detail
