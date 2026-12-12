// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace glifistore::platform {

inline constexpr std::size_t kPackedBigintMatchRows = std::numeric_limits<std::uint64_t>::digits;

/// Report whether this native build has the admitted vector implementation.
[[nodiscard]] bool packed_bigint_match_neon_available() noexcept;

/// Produce one equality bit per row in a span previously bounded to one mask.
[[nodiscard]] std::uint64_t packed_bigint_equal_mask(std::span<const std::int64_t> rows,
                                                     std::int64_t key) noexcept;

/// Reference mask over the same bounded input domain.
[[nodiscard]] std::uint64_t packed_bigint_equal_mask_scalar(std::span<const std::int64_t> rows,
                                                            std::int64_t key) noexcept;

} // namespace glifistore::platform
