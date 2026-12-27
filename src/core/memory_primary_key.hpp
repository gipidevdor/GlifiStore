// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/types.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace glifistore::detail {

struct Table;

/// Each field is sorted independently in the immutable deletion coordinates.
struct PermutedKeyDeletion {
    std::uint32_t rank_boundary;
    std::uint32_t original_ordinal;
};

/// Describes key order within one validated delta owner.
struct MemoryKeyOrder {
    std::uint32_t row_count = 0;
    // A null order witnesses strict encounter order. Otherwise each original ordinal occurs once.
    std::shared_ptr<const std::vector<std::uint32_t>> order{};
    std::shared_ptr<const std::vector<PermutedKeyDeletion>> deletions{};

    [[nodiscard]] bool ordered() const noexcept {
        return !order;
    }

    /// Resolve a checked rank through only the coordinate layers it uses.
    [[nodiscard]] std::uint32_t live_ordinal(std::size_t rank) const noexcept {
        if (!order) {
            return static_cast<std::uint32_t>(rank);
        }
        return deletions ? live_ordinal_with_deletions(rank) : (*order)[rank];
    }

  private:
    [[nodiscard]] std::uint32_t live_ordinal_with_deletions(std::size_t rank) const noexcept;
};

/// Adds unary-column and dense-address information to the shared key order.
struct MemoryPrimaryKeyLookup : MemoryKeyOrder {
    MemoryPrimaryKeyLookup(std::uint32_t key_column, std::uint32_t rows,
                           std::shared_ptr<const std::vector<std::uint32_t>> permutation = {},
                           std::shared_ptr<const std::vector<PermutedKeyDeletion>> removed = {},
                           bool dense = false) noexcept
        : MemoryKeyOrder{rows, std::move(permutation), std::move(removed)}, column(key_column),
          dense_bigint(dense) {}

    MemoryPrimaryKeyLookup(std::uint32_t key_column, MemoryKeyOrder key_order) noexcept
        : MemoryKeyOrder(std::move(key_order)), column(key_column) {}

    std::uint32_t column;
    bool dense_bigint = false;
};

struct MemoryPrimaryKeyProbe {
    bool admitted = false;
    std::optional<std::size_t> row{};
};

/// When the signed keys are ordered, their full distance fits in uint64_t.
[[nodiscard]] constexpr std::uint64_t bigint_key_distance(std::int64_t first, std::int64_t last) noexcept {
    return static_cast<std::uint64_t>(last) - static_cast<std::uint64_t>(first);
}

/// Build from a checked row sequence after every key has passed schema admission.
/// The ordered flag witnesses strictly increasing homogeneous keys in encounter order.
[[nodiscard]] Result<MemoryPrimaryKeyLookup> build_memory_primary_key(const Table& table, std::size_t column,
                                                                      bool ordered);

/// Prepare the lookup for survivors in their current order before deleting the live row.
[[nodiscard]] Result<MemoryPrimaryKeyLookup> prepare_primary_key_after_delete(const Table& table,
                                                                              std::size_t row);

/// Borrow the order retained by a composite delta with a matching live extent.
[[nodiscard]] const MemoryKeyOrder* checked_composite_key_order(const Table& table) noexcept;

/// Use the rank from the checked point probe to prepare the same owner's successor.
[[nodiscard]] Result<MemoryKeyOrder> prepare_composite_key_after_delete(const Table& table, std::size_t row,
                                                                        std::size_t rank);

/// Keeps direct ranks after a caller proves every live unary key is strictly increasing.
void record_ordered_memory_primary_key(Table& table) noexcept;
/// Borrows a checked unary key witness whose ranks are the live encounter ordinals.
[[nodiscard]] const MemoryPrimaryKeyLookup* checked_ordered_memory_primary_key(const Table& table) noexcept;
[[nodiscard]] bool has_ordered_memory_primary_key(const Table& table) noexcept;

/// The table owner and its checked key sequence must remain stable throughout the borrow.
[[nodiscard]] MemoryPrimaryKeyProbe probe_memory_primary_key(const Table& table, const Value& key) noexcept;

} // namespace glifistore::detail
