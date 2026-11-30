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

} // namespace glifistore::storage::detail
