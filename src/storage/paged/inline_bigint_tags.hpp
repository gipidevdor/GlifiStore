// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace glifistore::storage::detail {

/// Check the tag byte of every complete fixed-width cell in the borrowed stream.
[[nodiscard]] bool matches_inline_bigint_tags(std::span<const std::byte> bytes, std::byte tag) noexcept;

/// Write complete signed 32-bit little-endian lanes into detached scratch.
/// A declined range may leave a private prefix written.
[[nodiscard]] bool encode_compact_bigint_lanes(std::span<const std::int64_t> values,
                                               std::span<std::byte> bytes) noexcept;

/// Widen every complete signed 32-bit lane into a bounded native destination.
/// Reject an incompatible extent before changing the destination.
[[nodiscard]] bool decode_compact_bigint_lanes(std::span<const std::byte> bytes,
                                               std::span<std::int64_t> values) noexcept;

struct ExceptionalBigintLane {
    std::size_t ordinal = 0; // One-based, with zero meaning every lane fits.
    std::int64_t value = 0;
};

/// Narrow complete signed lanes, permitting one exact exceptional value.
/// A declined range leaves only detached scratch; no encoded record is admitted.
[[nodiscard]] std::optional<ExceptionalBigintLane>
encode_narrow_bigint_lanes(std::span<const std::int64_t> values, std::span<std::byte> bytes) noexcept;

/// The same narrowing operation over an already checked canonical nine-byte stream.
[[nodiscard]] std::optional<ExceptionalBigintLane>
encode_narrow_bigint_tagged_lanes(std::span<const std::byte> cells, std::span<std::byte> bytes) noexcept;

/// Widen every complete signed 16-bit lane, rejecting shape before changing output.
[[nodiscard]] bool decode_narrow_bigint_lanes(std::span<const std::byte> bytes,
                                              std::span<std::int64_t> values) noexcept;

} // namespace glifistore::storage::detail
