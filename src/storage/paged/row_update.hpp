// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/rows.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

namespace glifistore::storage::paged {

using RowUpdatePageReader = std::function<Result<void>(PageRef, PageKind, std::span<std::byte>)>;

/// One fresh directory image per node on the longest admitted erasure path.
inline constexpr std::size_t kMaxRowDirectoryEraseImages =
    static_cast<std::size_t>(kMaxRowDirectoryHeight) + 1;

struct RowUpdatePlan {
    PageRef directory_root;
    RowDirectoryEntry previous;
    RowDirectoryEntry replacement;
    std::vector<PageImage> images;
    std::vector<PageRef> displaced_directory;
};

/// Prepare private after-images for a known entry and its directory path.
/// The destinations are fresh, strictly increasing tail IDs at the successor generation.
/// They place the row first, then the directory from root to leaf.
/// The caller binds the replacement record and old reader. A changed indexed key requires
/// its independently checked successor index in the same catalog publication.
/// A segment witness binds already checked old column values to the exact prior locator.
[[nodiscard]] Result<RowUpdatePlan>
plan_row_update(const Anchor& base, PageRef directory, std::uint64_t table, std::uint64_t schema_version,
                std::uint64_t row_id, std::uint64_t expected_version,
                std::span<const std::byte> canonical_record, std::span<const PageRef> destinations,
                const RowUpdatePageReader& reader, std::optional<SegmentRowLocation> expected_segment = {});

/// Verify the old record and prepare a successor tombstone and copied directory path.
/// Check the fresh successor tail reservation before reading. Images occupy its
/// root-to-leaf prefix and contain no row record frame.
[[nodiscard]] Result<RowUpdatePlan> plan_row_erase(const Anchor& base, PageRef directory, std::uint64_t table,
                                                   std::uint64_t schema_version, std::uint64_t row_id,
                                                   std::uint64_t expected_version,
                                                   std::span<const PageRef> destinations,
                                                   const RowUpdatePageReader& reader);

} // namespace glifistore::storage::paged
