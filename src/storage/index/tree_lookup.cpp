#include "storage/index/tree_lookup.hpp"

#include "storage/index/branch_page.hpp"
#include "storage/index/leaf_page.hpp"

#include <utility>

namespace glifistore::storage::detail {

Result<std::optional<std::uint64_t>> find_index_record(BufferPool& pool, PageId root, std::size_t height,
                                                       IndexKey key) {
    constexpr std::size_t kMaximumHeight = 16;
    if (root == 0 || height == 0 || height > kMaximumHeight) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index root or height"});
    }

    auto page_id = root;
    for (auto remaining = height;; --remaining) {
        auto pin = pool.pin(page_id);
        if (!pin) {
            if (remaining != height && pin.error().code == ErrorCode::invalid_argument) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "index branch references an invalid child"});
            }
            return std::unexpected(std::move(pin.error()));
        }
        if (remaining == 1) {
            auto leaf = IndexLeafView::open(pin->bytes());
            if (!leaf) {
                return std::unexpected(std::move(leaf.error()));
            }
            return leaf->find(key);
        }

        auto branch = IndexBranchView::open(pin->bytes());
        if (!branch) {
            return std::unexpected(std::move(branch.error()));
        }
        page_id = branch->child_for(key);
    }
}

} // namespace glifistore::storage::detail
