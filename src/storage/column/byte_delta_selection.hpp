// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/column/bigint_column_block.hpp"

namespace glifistore::storage::detail {

// The checked caller supplies at most 256 whole little-endian deltas of the given
// width (1, 2, 4, or 8 bytes), with both bounds representable in that width.
// An absent result selects the portable block path on other targets.
[[nodiscard]] std::optional<BigintBlockSelection> select_byte_deltas(std::span<const std::byte> bytes,
                                                                     unsigned width_bytes,
                                                                     std::uint64_t lower,
                                                                     std::uint64_t upper) noexcept;

// The checked caller supplies the exact packed extent of up to 256 2- or 4-bit
// deltas, with lower <= upper and both bounds representable as deltas.
[[nodiscard]] std::optional<BigintBlockSelection> select_subbyte_deltas(std::span<const std::byte> bytes,
                                                                        std::size_t rows, unsigned width_bits,
                                                                        std::uint8_t lower,
                                                                        std::uint8_t upper) noexcept;

inline constexpr std::size_t kSplitDeltaVectorRows = 16;

// Exact packed extent of 16 to 256 deltas of width 3, 5, 6 or 7. The inclusive
// bounds are ordered and representable at the checked width.
[[nodiscard]] std::optional<BigintBlockSelection> select_split_byte_deltas(std::span<const std::byte> bytes,
                                                                           std::size_t rows, unsigned width,
                                                                           std::uint8_t lower,
                                                                           std::uint8_t upper) noexcept;

} // namespace glifistore::storage::detail
