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
#include <utility>

namespace glifistore::detail {
namespace {

static_assert(kMaxRows <= std::numeric_limits<std::uint32_t>::max());
static_assert(kMaxColumns <= std::numeric_limits<std::uint32_t>::max());

/// Checks that the supplied column is a supported non-null primary key in a delta-only table.
bool valid_primary(const Table& table, std::size_t column) noexcept {
    return !table.base && table.delta.size() <= kMaxRows && table.columns.size() <= kMaxColumns &&
           column < table.columns.size() && table.columns[column].primary_key &&
           !table.columns[column].nullable && table.columns[column].type <= SqlType::day_time_interval;
}

/// Records physical order and detects a dense BIGINT span from its endpoints.
MemoryPrimaryKeyLookup make_ordered_lookup(const Table& table, std::size_t column) noexcept {
    const auto rows = table.delta.size();
    bool dense_bigint = false;
    if (rows != 0 && table.columns[column].type == SqlType::bigint) {
        const auto first = std::get<std::int64_t>(table.delta[0][column]);
        const auto last = std::get<std::int64_t>(table.delta.back()[column]);
        dense_bigint = bigint_key_distance(first, last) == rows - 1;
    }
    return {static_cast<std::uint32_t>(column), static_cast<std::uint32_t>(rows), {}, dense_bigint};
}

/// Checks the lookup against the table's current row owner before borrowing it.
const MemoryPrimaryKeyLookup* checked_lookup(const Table& table) noexcept {
    if (!table.memory_primary_key) {
        return nullptr;
    }
    const auto& lookup = *table.memory_primary_key;
    if (!valid_primary(table, lookup.column) || lookup.row_count != table.delta.size() ||
        (lookup.order && lookup.order->size() != lookup.row_count)) {
        return nullptr;
    }
    return std::addressof(lookup);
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
    const auto key_at = [&](std::uint32_t row) -> const Value& { return table.delta[row][column]; };
    std::ranges::sort(*order, {}, key_at);
    if (std::ranges::adjacent_find(*order, {}, key_at) != order->end()) {
        return std::unexpected(Error{ErrorCode::corruption, "duplicate persisted PRIMARY KEY"});
    }
    return MemoryPrimaryKeyLookup{static_cast<std::uint32_t>(column), static_cast<std::uint32_t>(rows),
                                  std::move(order)};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory for primary-key lookup"});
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

/// Checks that the current witness orders physical BIGINT rows directly.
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
        const auto first = std::get<std::int64_t>(table.delta[0][lookup->column]);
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
    const auto key_at = [&](std::size_t row) -> const Value& { return table.delta[row][lookup->column]; };
    if (lookup->order) {
        const auto row = std::ranges::lower_bound(*lookup->order, key, {}, key_at);
        if (row != lookup->order->end() && key_at(*row) == key) {
            return {true, *row};
        }
    } else {
        const auto rows = std::views::iota(std::size_t{0}, lookup->row_count);
        const auto row = std::ranges::lower_bound(rows, key, {}, key_at);
        if (row != rows.end() && key_at(*row) == key) {
            return {true, *row};
        }
    }
    return {true, std::nullopt};
}

} // namespace glifistore::detail
