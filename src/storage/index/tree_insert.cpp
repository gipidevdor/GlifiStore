#include "storage/index/tree_insert.hpp"

#include "storage/index/branch_page.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <new>
#include <utility>

namespace glifistore::storage::detail {
namespace {

constexpr std::size_t kMaximumHeight = 16;
constexpr std::size_t kMaximumImages = 2 * kMaximumHeight + 1;

struct Replacement {
    PageId left = 0;
    PageId right = 0;
    std::array<std::byte, max_index_key_bytes(kMaxIndexPageBytes)> promoted;
    std::size_t promoted_size = 0;

    [[nodiscard]] IndexKey separator() const noexcept {
        return std::span{promoted}.first(promoted_size);
    }

    void split(PageId left_id, PageId right_id, IndexKey separator_key) noexcept {
        assert(!separator_key.empty() && separator_key.size() <= promoted.size());
        // A parent split can promote the same separator just carried by its child.
        std::memmove(promoted.data(), separator_key.data(), separator_key.size());
        promoted_size = separator_key.size();
        left = left_id;
        right = right_id;
    }
};

[[nodiscard]] Result<std::span<std::byte>>
append_image(IndexInsertPlan& plan, std::span<const PageId> reserved_ids, std::size_t page_bytes) {
    if (plan.images.size() == reserved_ids.size()) {
        return std::unexpected(Error{ErrorCode::limit, "index insertion needs more reserved pages"});
    }
    plan.images.push_back({reserved_ids[plan.images.size()], std::vector<std::byte>(page_bytes)});
    return std::span{plan.images.back().bytes};
}

[[nodiscard]] Result<void> prepare_leaf(IndexKey source, IndexLeafEntry entry,
                                        std::span<const PageId> reserved_ids,
                                        std::span<const PageId> sorted_reservations, IndexInsertPlan& plan,
                                        Replacement& replacement) {
    const auto leaf = IndexLeafView::open(source);
    if (!leaf) {
        return std::unexpected(leaf.error());
    }
    if (std::ranges::binary_search(sorted_reservations, leaf->next_page())) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "index reservation names a live successor"});
    }
    if (leaf->find(entry.key)) {
        return std::unexpected(Error{ErrorCode::constraint, "duplicate index leaf key"});
    }

    auto left = append_image(plan, reserved_ids, source.size());
    if (!left) {
        return std::unexpected(std::move(left.error()));
    }
    const auto left_id = plan.images.back().id;
    std::ranges::copy(source, left->begin());
    auto inserted = insert_index_leaf(*left, entry);
    if (inserted) {
        replacement.left = left_id;
        return {};
    }
    if (inserted.error().code != ErrorCode::limit) {
        return inserted;
    }
    auto right = append_image(plan, reserved_ids, source.size());
    if (!right) {
        return std::unexpected(std::move(right.error()));
    }
    const auto right_id = plan.images.back().id;
    auto split = insert_split_index_leaf(*left, *right, right_id, entry);
    if (!split) {
        return split;
    }
    const auto new_right = IndexLeafView::open(*right);
    if (!new_right) {
        return std::unexpected(new_right.error());
    }
    assert(new_right->size() != 0);
    replacement.split(left_id, right_id, (*new_right)[0].key);
    return {};
}

[[nodiscard]] Result<void> reject_reserved_children(const IndexBranchView& branch,
                                                    std::span<const PageId> sorted_reservations) {
    if (std::ranges::binary_search(sorted_reservations, branch.leftmost_child())) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "index reservation names a live child"});
    }
    for (std::size_t index = 0; index < branch.size(); ++index) {
        if (std::ranges::binary_search(sorted_reservations, branch[index].right_child)) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "index reservation names a live child"});
        }
    }
    return {};
}

[[nodiscard]] Result<void> prepare_parent(IndexKey source, PageId old_child,
                                          std::span<const PageId> reserved_ids, IndexInsertPlan& plan,
                                          Replacement& replacement) {
    const auto parent = IndexBranchView::open(source);
    if (!parent) {
        return std::unexpected(parent.error());
    }

    std::size_t child_ordinal = 0;
    std::size_t child_mentions = 0;
    const auto replace_child = [&](PageId child, std::size_t ordinal) {
        if (child != old_child) {
            return child;
        }
        child_ordinal = ordinal;
        ++child_mentions;
        return replacement.left;
    };
    const auto leftmost = replace_child(parent->leftmost_child(), 0);
    std::vector<BranchSeparator> separators;
    separators.reserve(parent->size() + (replacement.right != 0 ? 1 : 0));
    for (std::size_t index = 0; index < parent->size(); ++index) {
        auto separator = (*parent)[index];
        separator.right_child = replace_child(separator.right_child, index + 1);
        separators.push_back(separator);
    }
    if (child_mentions != 1) {
        return std::unexpected(Error{ErrorCode::corruption, "index parent lacks a unique selected child"});
    }
    if (replacement.right != 0) {
        // The validated branch slot count fits ptrdiff_t on supported page geometries.
        separators.insert(separators.begin() + static_cast<std::ptrdiff_t>(child_ordinal),
                          BranchSeparator{replacement.separator(), replacement.right});
    }

    auto left = append_image(plan, reserved_ids, source.size());
    if (!left) {
        return std::unexpected(std::move(left.error()));
    }
    const auto left_id = plan.images.back().id;
    auto rebuilt = build_index_branch(*left, leftmost, separators);
    if (rebuilt) {
        replacement.left = left_id;
        replacement.right = 0;
        replacement.promoted_size = 0;
        return {};
    }
    if (rebuilt.error().code == ErrorCode::invalid_argument) {
        return std::unexpected(Error{ErrorCode::corruption, "index subtree violates its parent fences"});
    }
    if (rebuilt.error().code != ErrorCode::limit) {
        return rebuilt;
    }
    auto right = append_image(plan, reserved_ids, source.size());
    if (!right) {
        return std::unexpected(std::move(right.error()));
    }
    const auto right_id = plan.images.back().id;
    auto split = split_index_branch(*left, *right, leftmost, separators);
    if (!split) {
        if (split.error().code == ErrorCode::invalid_argument) {
            return std::unexpected(Error{ErrorCode::corruption, "index subtree violates its parent fences"});
        }
        return std::unexpected(std::move(split.error()));
    }
    replacement.split(left_id, right_id, separators[*split].key);
    return {};
}

} // namespace

Result<IndexInsertPlan> plan_index_insert(BufferPool& pool, PageId root, std::size_t height,
                                          IndexLeafEntry entry, std::span<const PageId> reserved_ids) {
    try {
        if (root == 0 || height == 0 || height > kMaximumHeight || reserved_ids.size() > kMaximumImages ||
            entry.key.empty() || entry.record_id == 0) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index insertion arguments"});
        }
        std::array<PageId, kMaximumImages> scratch{};
        auto sorted = std::span{scratch}.first(reserved_ids.size());
        std::ranges::copy(reserved_ids, sorted.begin());
        std::ranges::sort(sorted);
        if ((!sorted.empty() && sorted.front() == 0) || std::ranges::binary_search(sorted, root) ||
            std::ranges::adjacent_find(sorted) != sorted.end()) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index page reservations"});
        }

        IndexInsertPlan plan{0, height, {}};
        plan.images.reserve(reserved_ids.size());
        Replacement replacement;
        std::array<PageId, kMaximumHeight> path{};
        auto current = root;
        std::size_t page_bytes = 0;
        for (std::size_t depth = 0; depth < height; ++depth) {
            const auto ancestors = std::span{path}.first(depth);
            if (std::ranges::find(ancestors, current) != ancestors.end()) {
                return std::unexpected(Error{ErrorCode::corruption, "index insertion found a path cycle"});
            }
            auto pin = pool.pin(current);
            if (!pin) {
                if (depth != 0 && pin.error().code == ErrorCode::invalid_argument) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "index branch references an invalid child"});
                }
                return std::unexpected(std::move(pin.error()));
            }
            const auto bytes = pin->bytes();
            if (depth == 0) {
                page_bytes = bytes.size();
                if (!index_page_extent(page_bytes)) {
                    return std::unexpected(Error{ErrorCode::corruption, "unsupported index page geometry"});
                }
                if (entry.key.size() > max_index_key_bytes(page_bytes)) {
                    return std::unexpected(Error{ErrorCode::limit, "index insertion key exceeds page bound"});
                }
            }
            path[depth] = current;
            if (depth + 1 == height) {
                auto leaf = prepare_leaf(bytes, entry, reserved_ids, sorted, plan, replacement);
                if (!leaf) {
                    return std::unexpected(std::move(leaf.error()));
                }
                break;
            }
            const auto branch = IndexBranchView::open(bytes);
            if (!branch) {
                return std::unexpected(branch.error());
            }
            auto admitted = reject_reserved_children(*branch, sorted);
            if (!admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
            current = branch->child_for(entry.key);
        }

        for (std::size_t depth = height - 1; depth > 0; --depth) {
            auto pin = pool.pin(path[depth - 1]);
            if (!pin) {
                if (depth > 1 && pin.error().code == ErrorCode::invalid_argument) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "index parent is no longer readable"});
                }
                return std::unexpected(std::move(pin.error()));
            }
            auto parent = prepare_parent(pin->bytes(), path[depth], reserved_ids, plan, replacement);
            if (!parent) {
                return std::unexpected(std::move(parent.error()));
            }
        }

        plan.root = replacement.left;
        if (replacement.right != 0) {
            if (height == kMaximumHeight) {
                return std::unexpected(Error{ErrorCode::limit, "index insertion exceeds tree height limit"});
            }
            auto image = append_image(plan, reserved_ids, page_bytes);
            if (!image) {
                return std::unexpected(std::move(image.error()));
            }
            const std::array separators{BranchSeparator{replacement.separator(), replacement.right}};
            auto rebuilt = build_index_branch(*image, replacement.left, separators);
            if (!rebuilt) {
                return std::unexpected(std::move(rebuilt.error()));
            }
            plan.root = plan.images.back().id;
            ++plan.height;
        }
        return plan;
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, "insufficient memory for index insertion plan"});
    }
}

} // namespace glifistore::storage::detail
