// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/storage/page_file.hpp"
#include "glifistore/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace glifistore::storage {
class SnapshotFile;
}

namespace glifistore::detail {

struct PagedRowTree {
    storage::PageId root;
    std::size_t height;
    std::uint64_t generation;
};

struct PagedRowImage {
    storage::PageId id;
    std::vector<std::byte> bytes;
};

struct PagedRowInsertPlan {
    PagedRowTree successor;
    /// Owns full after-images sorted by one-based page ID for the legacy page writer.
    std::vector<PagedRowImage> images;
};

/// The index treats this little-endian token as opaque bytes for point equality.
[[nodiscard]] std::array<std::byte, sizeof(std::uint64_t)> paged_bigint_key(std::int64_t key) noexcept;

[[nodiscard]] Result<std::uint64_t> pack_paged_row_locator(storage::PageId page, std::uint16_t slot);

/// Borrows an externally serialized legacy owner and its row schema and returns an owning row.
[[nodiscard]] Result<std::optional<Row>> find_paged_bigint_row(const storage::SnapshotFile& file,
                                                               PagedRowTree tree,
                                                               std::span<const Column> columns,
                                                               std::int64_t key);

/// The caller retains the file, schema and exclusive reservations disjoint from all live pages.
/// Submit a successful plan only to the source owner at the intended next generation.
[[nodiscard]] Result<PagedRowInsertPlan>
plan_paged_bigint_insert(const storage::SnapshotFile& file, PagedRowTree tree,
                         std::span<const Column> columns, std::span<const Value> values,
                         storage::PageId records, std::span<const storage::PageId> reserved_ids);

} // namespace glifistore::detail
