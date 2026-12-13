// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <span>

namespace glifistore::storage::detail {

/// Check the tag byte of every complete fixed-width cell in the borrowed stream.
[[nodiscard]] bool matches_inline_bigint_tags(std::span<const std::byte> bytes, std::byte tag) noexcept;

} // namespace glifistore::storage::detail
