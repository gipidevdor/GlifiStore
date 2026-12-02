// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/storage/page_file.hpp"
#include "storage/index/page_keys.hpp"

#include <cstddef>
#include <span>

namespace glifistore::storage::detail {

struct BranchSeparator {
    IndexKey key;
    PageId right_child;
};

/// Borrows one checked immutable page. Every returned key expires with that borrow.
class IndexBranchView {
  public:
    [[nodiscard]] static Result<IndexBranchView> open(std::span<const std::byte> page);
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] PageId leftmost_child() const noexcept;
    /// Requires index < size().
    [[nodiscard]] BranchSeparator operator[](std::size_t index) const noexcept;
    [[nodiscard]] PageId child_for(IndexKey key) const noexcept;

  private:
    IndexBranchView(std::span<const std::byte> page, std::size_t count, PageId leftmost) noexcept;

    std::span<const std::byte> page_;
    std::size_t count_;
    PageId leftmost_;
};

/// All errors preserve the destination bytes. Inputs cannot overlap the destination.
[[nodiscard]] Result<void> build_index_branch(std::span<std::byte> output, PageId leftmost,
                                              std::span<const BranchSeparator> separators);

/// Strong in-memory update of two disjoint pages. Returns the promoted separator's input ordinal.
[[nodiscard]] Result<std::size_t> split_index_branch(std::span<std::byte> left, std::span<std::byte> right,
                                                     PageId leftmost,
                                                     std::span<const BranchSeparator> separators);

} // namespace glifistore::storage::detail
