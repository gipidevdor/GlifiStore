// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>

namespace glifistore::detail {

struct CatalogState;

/// Complete admission of a private native recovery whose physical unary keys have been verified.
/// A failure leaves only the caller's discardable private state.
[[nodiscard]] Result<std::size_t> validate_recovered_catalog(CatalogState& state);

} // namespace glifistore::detail
