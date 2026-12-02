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

/// Binds the key order to the validated row sequence of a table owner.
struct MemoryPrimaryKeyLookup {
    std::uint32_t column;
    std::uint32_t row_count;
    // A null order witnesses strict physical order. Otherwise each ordinal occurs once.
    std::shared_ptr<const std::vector<std::uint32_t>> order;
    bool dense_bigint = false;
};

struct MemoryPrimaryKeyProbe {
    bool admitted = false;
    std::optional<std::size_t> row{};
};

/// Build from a checked row sequence after every key has passed schema admission.
/// The ordered flag witnesses strictly increasing homogeneous keys in physical order.
[[nodiscard]] Result<MemoryPrimaryKeyLookup> build_memory_primary_key(const Table& table, std::size_t column,
                                                                      bool ordered);

/// Called only after a checked ascending BIGINT append installed its rows.
void record_ordered_memory_primary_key(Table& table) noexcept;
[[nodiscard]] bool has_ordered_memory_primary_key(const Table& table) noexcept;

/// The table owner and its checked key sequence must remain stable throughout the borrow.
[[nodiscard]] MemoryPrimaryKeyProbe probe_memory_primary_key(const Table& table, const Value& key) noexcept;

} // namespace glifistore::detail
