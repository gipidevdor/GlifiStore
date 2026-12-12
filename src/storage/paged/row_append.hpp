// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/row_update.hpp"

namespace glifistore::storage::paged {

/// A split that reaches the maximum height must stop before growing the root.
inline constexpr std::size_t kMaxRowDirectoryAppendImages = 2 * kMaxRowDirectoryHeight;

struct RowDirectoryAppendPlan {
    PageRef directory_root;
    std::vector<PageImage> images;
    std::vector<PageRef> displaced_directory;
};

/// Append one increasing RowId to a checked snapshot directory or a null empty root.
/// The caller binds the entry to a fresh successor row page outside the destination pool.
/// Images occupy the increasing destination prefix from the leaf toward the root.
/// Displaced directory references are ordered from the old root toward the old leaf.
[[nodiscard]] Result<RowDirectoryAppendPlan> plan_row_directory_append(const Anchor& base, PageRef directory,
                                                                       std::uint64_t table,
                                                                       const RowDirectoryEntry& entry,
                                                                       std::span<const PageRef> destinations,
                                                                       const RowUpdatePageReader& reader);

} // namespace glifistore::storage::paged
