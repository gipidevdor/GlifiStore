// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace glifistore::storage::detail {

/// Admit complete relative row slots and return their checked final payload extent.
/// The caller binds the page birth and separately checks for trailing payload bytes.
[[nodiscard]] std::optional<std::size_t> validate_relative_row_slots(std::span<const std::byte> slots,
                                                                     std::uint64_t first_row,
                                                                     std::size_t body_size) noexcept;

/// Scalar reference with the same coordinate predicate, for native differential checks.
[[nodiscard]] std::optional<std::size_t> validate_relative_row_slots_scalar(std::span<const std::byte> slots,
                                                                            std::uint64_t first_row,
                                                                            std::size_t body_size) noexcept;

} // namespace glifistore::storage::detail
