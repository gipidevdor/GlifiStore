// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/index/tree_lookup.hpp"

#include "glifistore/storage/snapshot_file.hpp"
#include "storage/index/branch_page.hpp"
#include "storage/index/leaf_page.hpp"

#include <array>
#include <concepts>
#include <type_traits>
#include <utility>

namespace glifistore::storage::detail {
namespace {

struct LookupStep {
    PageId child;
    std::optional<std::uint64_t> record;
};

/// Decode the admitted page as a leaf or branch using its wire tag.
[[nodiscard]] Result<LookupStep> inspect_index_page(IndexKey bytes, bool last, IndexKey key) {
    if (last) {
        auto leaf = IndexLeafView::open(bytes);
        if (!leaf) {
            return std::unexpected(std::move(leaf.error()));
        }
        return LookupStep{0, leaf->find(key)};
    }
    auto branch = IndexBranchView::open(bytes);
    if (!branch) {
        return std::unexpected(std::move(branch.error()));
    }
    return LookupStep{branch->child_for(key), std::nullopt};
}

/// Follow checked branch links while retaining the bounded search path.
template <typename Source>
    requires std::same_as<std::invoke_result_t<Source&, PageId, bool, IndexKey>, Result<LookupStep>>
[[nodiscard]] Result<std::optional<std::uint64_t>> trace_index_path(PageId root, std::size_t height,
                                                                    IndexKey key, Source&& source) {
    constexpr std::size_t kMaximumHeight = 16;
    if (root == 0 || height == 0 || height > kMaximumHeight) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index root or height"});
    }

    auto page_id = root;
    for (auto remaining = height;; --remaining) {
        auto step = source(page_id, remaining == 1, key);
        if (!step) {
            if (remaining != height && step.error().code == ErrorCode::invalid_argument) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "index branch references an invalid child"});
            }
            return std::unexpected(std::move(step.error()));
        }
        if (remaining == 1) {
            return step->record;
        }
        page_id = step->child;
    }
}

} // namespace

/// Resolve the final leaf and check exact key equality before returning a record.
Result<std::optional<std::uint64_t>> find_index_record(BufferPool& pool, PageId root, std::size_t height,
                                                       IndexKey key) {
    return trace_index_path(root, height, key,
                            [&](PageId id, bool last, IndexKey probe) -> Result<LookupStep> {
                                auto pin = pool.pin(id);
                                if (!pin) {
                                    return std::unexpected(std::move(pin.error()));
                                }
                                return inspect_index_page(pin->bytes(), last, probe);
                            });
}

/// Adapt an owned page file to the checked index path reader.
Result<std::optional<std::uint64_t>> find_index_record(const SnapshotFile& file, PageId root,
                                                       std::size_t height, IndexKey key,
                                                       std::uint64_t generation) {
    auto layout = file.layout();
    if (!layout) {
        return std::unexpected(std::move(layout.error()));
    }
    if (layout->generation != generation) {
        return std::unexpected(Error{ErrorCode::conflict, "snapshot generation changed before index lookup"});
    }

    const auto full_pages = layout->payload_bytes / kSnapshotPageBytes;
    std::array<std::byte, kSnapshotPageBytes> page;
    return trace_index_path(root, height, key,
                            [&](PageId id, bool last, IndexKey probe) -> Result<LookupStep> {
                                if (id > full_pages) {
                                    return std::unexpected(Error{ErrorCode::invalid_argument,
                                                                 "index page exceeds full snapshot extent"});
                                }
                                if (auto read = file.read_page(id - 1, generation, page); !read) {
                                    return std::unexpected(std::move(read.error()));
                                }
                                return inspect_index_page(page, last, probe);
                            });
}

} // namespace glifistore::storage::detail
