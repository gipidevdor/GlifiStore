#pragma once

#include "glifistore/storage/buffer_pool.hpp"
#include "storage/index/page_keys.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace glifistore::storage::detail {

/// The caller supplies a stable root and exact height. Retains at most one page pin.
[[nodiscard]] Result<std::optional<std::uint64_t>> find_index_record(BufferPool& pool, PageId root,
                                                                     std::size_t height, IndexKey key);

} // namespace glifistore::storage::detail
