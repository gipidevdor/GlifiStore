// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "catalog/paged_catalog.hpp"
#include "catalog/paged_rows.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace glifistore::detail {

inline constexpr std::size_t kMaxPagedRowReplacementImages = kMaxPagedCatalogRecordPages + 1;

/// The caller serializes the published file owner and supplies its current catalog and a validated successor.
/// Success owns complete images in ascending one-based page order. An absent plan requests complete encoding.
[[nodiscard]] Result<std::optional<std::vector<PagedRowImage>>>
plan_paged_row_replacements(const storage::SnapshotFile& file, const CatalogState& current,
                            const CatalogState& target);

} // namespace glifistore::detail
