// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

#include <cstddef>
#include <span>

namespace glifistore::storage::detail {

/// Prove all fixed-width BIGINT index slots and signed keys canonical.
/// The caller checks the node envelope, binding and header independently.
[[nodiscard]] bool validate_primary_bigint_slots(std::span<const std::byte> body, std::size_t count,
                                                 bool leaf, paged::PageRef ref) noexcept;

/// Scalar fixed-coordinate reference used by the native differential witnesses.
[[nodiscard]] bool validate_primary_bigint_slots_scalar(std::span<const std::byte> body, std::size_t count,
                                                        bool leaf, paged::PageRef ref) noexcept;

} // namespace glifistore::storage::detail
