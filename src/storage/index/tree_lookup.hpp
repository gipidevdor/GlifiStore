// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/storage/buffer_pool.hpp"
#include "storage/index/page_keys.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace glifistore::storage {
class SnapshotFile;
}

namespace glifistore::storage::detail {

/// The caller supplies a stable root and exact height. Retains at most one page pin.
[[nodiscard]] Result<std::optional<std::uint64_t>> find_index_record(BufferPool& pool, PageId root,
                                                                     std::size_t height, IndexKey key);

/// Index page 1 maps to SnapshotFile logical page 0. Only complete payload pages are admitted.
[[nodiscard]] Result<std::optional<std::uint64_t>> find_index_record(const SnapshotFile& file, PageId root,
                                                                     std::size_t height, IndexKey key,
                                                                     std::uint64_t generation);

} // namespace glifistore::storage::detail
