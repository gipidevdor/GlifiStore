// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/types.hpp"

#include <cstddef>
#include <span>
#include <string_view>

namespace glifistore::detail {

struct CatalogState;

inline constexpr std::size_t kCatalogEnvelopeBytes = 20;

/// Count the canonical table and schema header, including both fixed row counters.
[[nodiscard]] Result<std::size_t> measure_catalog_table_header(std::string_view name,
                                                               std::span<const Column> columns,
                                                               std::span<const std::size_t> composite);

/// Complete admission of a private native recovery whose physical unary keys have been verified.
/// A failure leaves only the caller's discardable private state.
[[nodiscard]] Result<std::size_t> validate_recovered_catalog(CatalogState& state);

} // namespace glifistore::detail
