// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint>

namespace glifistore::detail {

/// Classify a validated non-ASCII scalar against the platform's Unicode letter, mark and number set.
[[nodiscard]] bool fulltext_unicode_word(std::uint32_t scalar) noexcept;

} // namespace glifistore::detail
