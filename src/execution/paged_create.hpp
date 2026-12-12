// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/state.hpp"
#include "glifistore/sql/ast.hpp"

#include <cstddef>
#include <span>

namespace glifistore::detail {

/// Prepare one empty table and its standalone canonical catalog charge.
/// Duplicate and count witnesses belong to the caller's checked existing catalog.
[[nodiscard]] Result<CatalogState> prepare_paged_create(const sql::CreateTable& statement,
                                                        std::span<const Value> parameters,
                                                        std::size_t existing_table_count, bool name_taken);

} // namespace glifistore::detail
