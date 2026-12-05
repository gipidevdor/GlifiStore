// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/storage/page_file.hpp"
#include "storage/index/page_keys.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace glifistore::storage::detail {

struct IndexLeafEntry {
    IndexKey key;
    std::uint64_t record_id;
};

inline constexpr std::size_t kIndexLeafEntryOverhead = 2 * sizeof(std::uint16_t) + sizeof(std::uint64_t);

/// Bound the number of entries of a common admitted width in one leaf.
[[nodiscard]] constexpr std::size_t max_fixed_index_leaf_entries(std::size_t page_bytes,
                                                                 std::size_t key_bytes) noexcept {
    return key_bytes != 0 && key_bytes <= max_index_key_bytes(page_bytes)
               ? (page_bytes - kIndexPageHeaderBytes) / (kIndexLeafEntryOverhead + key_bytes)
               : 0;
}

/// Borrows an immutable checked page. Every mutation invalidates the view and its keys.
class IndexLeafView {
  public:
    [[nodiscard]] static Result<IndexLeafView> open(IndexKey page);

    /// Return the decoded number of ordered slots.
    [[nodiscard]] std::size_t size() const noexcept {
        return count_;
    }

    /// Expose the continuation used by ordered index scans.
    [[nodiscard]] PageId next_page() const noexcept {
        return next_page_;
    }

    [[nodiscard]] std::size_t used_bytes() const noexcept;

    /// The ordinal must be below size().
    [[nodiscard]] IndexLeafEntry operator[](std::size_t index) const noexcept;
    [[nodiscard]] std::size_t lower_bound(IndexKey key) const noexcept;
    [[nodiscard]] std::optional<std::uint64_t> find(IndexKey key) const noexcept;

  private:
    /// Retain a borrowed page image and its checked directory metadata.
    IndexLeafView(IndexKey page, std::size_t count, std::size_t start, PageId next_page) noexcept
        : page_(page), count_(count), start_(start), next_page_(next_page) {}

    IndexKey page_;
    std::size_t count_;
    std::size_t start_;
    PageId next_page_;
};

/// The caller exclusively owns writable page spans for the operation.
/// Inserted key bytes and two-page destinations must be disjoint.
[[nodiscard]] Result<void> initialize_index_leaf(std::span<std::byte> page, PageId next_page = 0);
/// Emit one leaf after checking the complete ordered sequence. Entries and their keys must be disjoint
/// from the page. A rejection leaves the destination unchanged.
[[nodiscard]] Result<void> encode_ordered_index_leaf(std::span<std::byte> page,
                                                     std::span<const IndexLeafEntry> entries,
                                                     PageId next_page = 0);
/// Reject an existing key or insufficient space before changing the exclusive page.
[[nodiscard]] Result<void> insert_index_leaf(std::span<std::byte> page, IndexLeafEntry entry);
/// Return false if the key is absent and preserve the successor link on deletion.
[[nodiscard]] Result<bool> erase_index_leaf(std::span<std::byte> page, IndexKey key);

/// right is disposable output. Its first key supplies the parent separator on success.
[[nodiscard]] Result<void> insert_split_index_leaf(std::span<std::byte> left, std::span<std::byte> right,
                                                   PageId right_id, IndexLeafEntry entry);

enum class IndexLeafBalance { merged, redistributed };

/// On merge the right frame becomes a canonical empty leaf. The caller owns its retirement.
[[nodiscard]] Result<IndexLeafBalance> rebalance_index_leaves(std::span<std::byte> left,
                                                              std::span<std::byte> right, PageId right_id);

} // namespace glifistore::storage::detail
