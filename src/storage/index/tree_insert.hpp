// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/storage/buffer_pool.hpp"
#include "storage/index/leaf_page.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace glifistore::storage {
class SnapshotFile;
}

namespace glifistore::storage::detail {

inline constexpr std::size_t kMaxIndexInsertImages = 33;

struct IndexPageImage {
    PageId id;
    std::vector<std::byte> bytes;
};

struct IndexInsertPlan {
    PageId root;
    std::size_t height;
    /// Owns images in child-before-parent order, using a prefix of the reservations.
    std::vector<IndexPageImage> images;
};

/// Borrows a stable point-lookup tree and caller-owned reservations disjoint from every live tree.
/// The result contains unpublished images. The caller owns installation, visibility and retirement.
[[nodiscard]] Result<IndexInsertPlan> plan_index_insert(BufferPool& pool, PageId root, std::size_t height,
                                                        IndexLeafEntry entry,
                                                        std::span<const PageId> reserved_ids);

/// Borrows one externally serialized snapshot generation. Index page 1 is logical page 0.
/// Reads and reservations are confined to complete payload pages. The caller owns publication.
[[nodiscard]] Result<IndexInsertPlan> plan_index_insert(const SnapshotFile& file, PageId root,
                                                        std::size_t height, IndexLeafEntry entry,
                                                        std::span<const PageId> reserved_ids,
                                                        std::uint64_t generation);

} // namespace glifistore::storage::detail
