// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/state.hpp"
#include "execution/paged_row_spool.hpp"

namespace glifistore::detail {

/// A selection and complete fixed-width replacements in directory order.
struct PagedUpdateSelection {
    std::size_t visited = 0;
    std::size_t affected = 0;
    std::size_t rewritten = 0;
    std::unique_ptr<std::bitset<kMaxRows>> rewrite;
    std::optional<PagedRowSpool> staged;
    std::size_t stride = 0;
};

/// Bind ordinary expressions and stage one replacement at a time after a typed read.
[[nodiscard]] Result<std::optional<PagedUpdateSelection>>
prepare_paged_update(PagedTableCursor& cursor, const sql::Update& statement,
                     std::span<const Value> parameters, std::optional<std::size_t> key_column);

} // namespace glifistore::detail
