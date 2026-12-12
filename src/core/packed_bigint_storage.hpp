// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

namespace glifistore::platform {

inline constexpr std::size_t kPackedBigintSlabCells = 64 * 1024 / sizeof(std::int64_t);
inline constexpr std::size_t kMinimumDenseBigintMapping = 128 * 1024 / sizeof(std::int64_t);
inline constexpr std::size_t kMaximumDenseBigintMapping = 1024 * 1024;

/// Own one bounded private, writable extent. An unavailable mapping returns an empty owner.
[[nodiscard]] std::shared_ptr<std::int64_t[]> map_packed_bigint_cells(std::size_t count);

/// Own an admitted dense column capacity. A refused mapping yields a null pointer.
[[nodiscard]] std::int64_t* map_dense_bigint_cells(std::size_t capacity) noexcept;

/// Release a dense column mapping using the exact capacity supplied at allocation.
void unmap_dense_bigint_cells(std::int64_t* cells, std::size_t capacity) noexcept;

} // namespace glifistore::platform
