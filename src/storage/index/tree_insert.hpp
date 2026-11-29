#pragma once

#include "glifistore/storage/buffer_pool.hpp"
#include "storage/index/leaf_page.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace glifistore::storage::detail {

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

} // namespace glifistore::storage::detail
