// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace glifistore::platform {

/// Decode the valid tagged prefix into disjoint live cells. The input has exactly nine bytes per cell.
[[nodiscard]] std::size_t decode_tagged_bigint_prefix(std::span<const std::byte> bytes,
                                                      std::span<std::int64_t> cells, std::byte tag) noexcept;

} // namespace glifistore::platform
