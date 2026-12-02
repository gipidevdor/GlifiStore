// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/rows.hpp"

#include <functional>
#include <vector>

namespace glifistore::storage::paged {

using RowUpdatePageReader = std::function<Result<void>(PageRef, PageKind, std::span<std::byte>)>;

struct RowUpdatePlan {
    PageRef directory_root;
    RowDirectoryEntry previous;
    RowDirectoryEntry replacement;
    std::vector<PageImage> images;
    std::vector<PageRef> displaced_directory;
};

/// Prepare private after-images for a known row-backed entry and its directory path.
/// The destinations are fresh, strictly increasing tail IDs at the successor generation.
/// They place the row first, then the directory from root to leaf.
/// The caller binds the replacement record, old reader and unchanged indexed key.
[[nodiscard]] Result<RowUpdatePlan> plan_row_update(const Anchor& base, PageRef directory,
                                                    std::uint64_t table, std::uint64_t schema_version,
                                                    std::uint64_t row_id, std::uint64_t expected_version,
                                                    std::span<const std::byte> canonical_record,
                                                    std::span<const PageRef> destinations,
                                                    const RowUpdatePageReader& reader);

} // namespace glifistore::storage::paged
