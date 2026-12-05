// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/types.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace glifistore::detail {

struct Table;

/// Each field is sorted independently in the immutable deletion coordinates.
struct PermutedKeyDeletion {
    std::uint32_t rank_boundary;
    std::uint32_t original_ordinal;
};

/// Binds the key order to the validated row sequence of a table owner.
struct MemoryPrimaryKeyLookup {
    std::uint32_t column;
    std::uint32_t row_count;
    // A null order witnesses strict encounter order. Otherwise each original ordinal occurs once.
    std::shared_ptr<const std::vector<std::uint32_t>> order;
    std::shared_ptr<const std::vector<PermutedKeyDeletion>> deletions{};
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

/// Called only after a checked ascending BIGINT append installed its rows.
void record_ordered_memory_primary_key(Table& table) noexcept;
[[nodiscard]] bool has_ordered_memory_primary_key(const Table& table) noexcept;

/// The table owner and its checked key sequence must remain stable throughout the borrow.
[[nodiscard]] MemoryPrimaryKeyProbe probe_memory_primary_key(const Table& table, const Value& key) noexcept;

} // namespace glifistore::detail
