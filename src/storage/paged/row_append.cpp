// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/row_append.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <new>
#include <ranges>

namespace glifistore::storage::paged {
namespace {

/// An immediate storage link cannot lead outside the base or into a routed ancestor.
bool valid_link(const Anchor& base, PageRef ref, std::span<const std::uint64_t> ancestors) noexcept {
    return valid_content_ref(base, ref) && !std::ranges::binary_search(ancestors, ref.id);
}

struct BranchFrame {
    PageRef previous;
    std::uint8_t height;
    bool counted;
    std::vector<RowDirectoryChild> children;
};

/// Retain the checked branch entries without reading or retaining unrelated pages.
[[nodiscard]] Result<BranchFrame> capture_branch(const Anchor& base, PageRef current,
                                                 const RowDirectoryView& branch,
                                                 std::span<const std::uint64_t> ancestors) {
    std::array<std::uint64_t, kMaxRowDirectoryBranchEntries> ids;
    BranchFrame frame{current, branch.height(), branch.counted_branch(), {}};
    frame.children.reserve(branch.size() + 1);
    for (std::size_t index = 0; index < branch.size(); ++index) {
        const auto child = *branch.child(index);
        if (!valid_link(base, child.page, ancestors)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged append branch link is outside the base"});
        }
        ids[index] = child.page.id;
        frame.children.push_back(child);
    }
    auto active_ids = std::span(ids).first(branch.size());
    std::ranges::sort(active_ids);
    if (std::ranges::adjacent_find(active_ids) != active_ids.end()) {
        return std::unexpected(Error{ErrorCode::corruption, "paged append branch aliases a child"});
    }
    return frame;
}

/// Capture the old leaf, including its qualified record links and tombstones.
[[nodiscard]] Result<void> capture_leaf(const Anchor& base, const RowDirectoryView& leaf,
                                        std::span<const std::uint64_t> ancestors,
                                        std::span<RowDirectoryEntry> entries) {
    for (std::size_t index = 0; index < leaf.size(); ++index) {
        const auto entry = *leaf.entry(index);
        const auto* record = std::get_if<RowRecordLocation>(&entry.location);
        if (record && !valid_link(base, record->page, ancestors)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged append leaf record is outside the base"});
        }
        entries[index] = entry;
    }
    return {};
}

/// Detect a preserved sibling link into the completed route by physical page ID.
[[nodiscard]] bool aliases_right_path(std::span<const BranchFrame> path,
                                      std::span<const std::uint64_t> route_ids) noexcept {
    if (path.size() < 2) {
        return false;
    }
    // The last branch has already checked its direct children and every ancestor.
    for (const auto& frame : path.first(path.size() - 1)) {
        const auto siblings = std::span(frame.children).first(frame.children.size() - 1);
        if (std::ranges::any_of(siblings, [route_ids](const RowDirectoryChild& child) {
                return std::ranges::binary_search(route_ids, child.page.id);
            })) {
            return true;
        }
    }
    return false;
}

/// Compute the exact destination prefix, including a new root only if its old node splits.
[[nodiscard]] Result<std::size_t> required_images(std::span<const BranchFrame> path, bool carry_split) {
    std::size_t required = 1;
    for (const auto& branch : path | std::views::reverse) {
        const auto capacity =
            branch.counted ? kMaxCountedRowDirectoryBranchEntries : kMaxRowDirectoryBranchEntries;
        carry_split = carry_split && branch.children.size() == capacity;
        required += carry_split ? 2 : 1;
    }
    if (carry_split && path.size() == kMaxRowDirectoryHeight) {
        return std::unexpected(Error{ErrorCode::limit, "paged append would exceed maximum directory height"});
    }
    return required + static_cast<std::size_t>(carry_split);
}

/// Transfer one checked image into the caller's exact output sequence.
[[nodiscard]] Result<RowDirectoryChild> stage_image(RowDirectoryAppendPlan& plan, PageRef destination,
                                                    std::uint64_t minimum, Result<PageImage> image,
                                                    std::optional<std::uint64_t> live_rows) {
    if (!image) {
        return std::unexpected(std::move(image.error()));
    }
    plan.images.push_back(std::move(*image));
    return RowDirectoryChild{minimum, destination, live_rows};
}

} // namespace

/// Prepare the right-edge copy and any propagated splits without changing the source owner.
Result<RowDirectoryAppendPlan> plan_row_directory_append(const Anchor& base, PageRef directory,
                                                         std::uint64_t table, const RowDirectoryEntry& entry,
                                                         std::span<const PageRef> destinations,
                                                         const RowUpdatePageReader& reader) try {
    const auto* record = std::get_if<RowRecordLocation>(&entry.location);
    if (!valid_anchor(base) || base.generation == 0 || table == 0 || entry.row_id == 0 || !record ||
        record->slot == 0 || record->slot > kMaxRowPageSlots ||
        (!directory.is_null() && (!valid_link(base, directory, {}) || !reader))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row append input"});
    }
    if (base.generation == std::numeric_limits<std::uint64_t>::max() || base.high_water == kMaxPageId ||
        destinations.empty() || destinations.size() > kMaxRowDirectoryAppendImages) {
        return std::unexpected(
            Error{ErrorCode::limit, "paged row append exceeds generation or frame bounds"});
    }
    const auto generation = base.generation + 1;
    if (entry.version != generation || !valid_tail_ref(record->page, base.high_water, generation)) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged row append record placement"});
    }
    auto last = base.high_water;
    for (const auto ref : destinations) {
        if (!valid_tail_ref(ref, last, generation) || ref.id == record->page.id) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid paged row append destination"});
        }
        last = ref.id;
    }

    std::vector<BranchFrame> path;
    std::array<RowDirectoryEntry, kMaxRowDirectoryLeafEntries> entries;
    PageRef leaf_ref;
    std::size_t leaf_size = 0;
    if (!directory.is_null()) {
        PageImage scratch;
        std::array<std::uint64_t, static_cast<std::size_t>(kMaxRowDirectoryHeight) + 1> ancestor_ids;
        auto current = directory;
        std::uint8_t expected_height{};
        std::uint64_t minimum{};
        std::optional<std::uint64_t> expected_count;
        for (std::size_t depth = 0; depth <= kMaxRowDirectoryHeight; ++depth) {
            if (auto read = reader(current, PageKind::row_directory, scratch); !read) {
                return std::unexpected(std::move(read.error()));
            }
            const auto view = RowDirectoryView::open(scratch, current, base.identity, table);
            if (!view) {
                return std::unexpected(view.error());
            }
            if (depth == 0) {
                path.reserve(view->height());
            } else if (view->height() != expected_height || view->minimum() != minimum) {
                return std::unexpected(Error{ErrorCode::corruption, "paged append directory edge mismatch"});
            }
            if (expected_count && view->live_rows() != expected_count) {
                return page_error(ErrorCode::corruption, "paged append directory child count differs");
            }
            const auto end = ancestor_ids.begin() + static_cast<std::ptrdiff_t>(depth);
            const auto position = std::ranges::upper_bound(ancestor_ids.begin(), end, current.id);
            std::move_backward(position, end, end + 1);
            *position = current.id;
            const auto ancestors = std::span(ancestor_ids).first(depth + 1);
            if (view->height() == 0) {
                if (auto copied = capture_leaf(base, *view, ancestors, entries); !copied) {
                    return std::unexpected(std::move(copied.error()));
                }
                if (aliases_right_path(path, ancestors)) {
                    return page_error(ErrorCode::corruption,
                                      "paged copied directory child aliases the append path");
                }
                if (entry.row_id <= view->maximum_fence()) {
                    return std::unexpected(
                        Error{ErrorCode::conflict, "paged append RowId is not beyond the leaf"});
                }
                leaf_ref = current;
                leaf_size = view->size();
                break;
            }
            auto frame = capture_branch(base, current, *view, ancestors);
            if (!frame) {
                return std::unexpected(std::move(frame.error()));
            }
            const auto edge = frame->children.back();
            current = edge.page;
            minimum = edge.minimum;
            expected_height = static_cast<std::uint8_t>(view->height() - 1);
            expected_count = edge.live_rows;
            path.push_back(std::move(*frame));
        }
        if (leaf_size == 0) {
            return std::unexpected(Error{ErrorCode::corruption, "paged append directory height exceeded"});
        }
    }

    const bool retain_leaf = leaf_size == kMaxRowDirectoryLeafEntries;
    const auto needed = required_images(path, retain_leaf);
    if (!needed) {
        return std::unexpected(needed.error());
    }
    if (*needed > destinations.size()) {
        return std::unexpected(Error{ErrorCode::limit, "insufficient paged row append destinations"});
    }

    RowDirectoryAppendPlan plan{};
    plan.images.reserve(*needed);
    plan.displaced_directory.reserve(path.size() + static_cast<std::size_t>(leaf_size > 0 && !retain_leaf));
    const auto stage_leaf = [&](std::span<const RowDirectoryEntry> rows) {
        const auto destination = destinations[plan.images.size()];
        return stage_image(plan, destination, rows.front().row_id,
                           encode_row_directory_leaf(destination, base.identity, table, rows),
                           row_directory_live_rows(rows));
    };
    const auto stage_branch = [&](std::uint8_t height, std::span<const RowDirectoryChild> children,
                                  bool counted) {
        const auto destination = destinations[plan.images.size()];
        return stage_image(
            plan, destination, children.front().minimum,
            encode_row_directory_branch(destination, base.identity, table, height, children, counted),
            counted ? row_directory_child_total(children) : std::nullopt);
    };

    RowDirectoryChild left{};
    std::optional<RowDirectoryChild> right;
    if (retain_leaf) {
        left = {entries.front().row_id, leaf_ref,
                row_directory_live_rows(std::span(entries).first(leaf_size))};
        const auto sibling = stage_leaf(std::span(&entry, 1));
        if (!sibling) {
            return std::unexpected(sibling.error());
        }
        right = *sibling;
    } else {
        entries[leaf_size] = entry;
        const auto leaf = stage_leaf(std::span(entries).first(leaf_size + 1));
        if (!leaf) {
            return std::unexpected(leaf.error());
        }
        left = *leaf;
        if (!leaf_ref.is_null()) {
            plan.displaced_directory.push_back(leaf_ref);
        }
    }

    for (auto& frame : path | std::views::reverse) {
        frame.children.back() = left;
        if (right) {
            frame.children.push_back(*right);
            right.reset();
        }
        const auto children = std::span<const RowDirectoryChild>(frame.children);
        const auto capacity =
            frame.counted ? kMaxCountedRowDirectoryBranchEntries : kMaxRowDirectoryBranchEntries;
        const bool split = children.size() > capacity;
        const auto branch =
            stage_branch(frame.height, split ? children.first(children.size() - 2) : children, frame.counted);
        if (!branch) {
            return std::unexpected(branch.error());
        }
        left = *branch;
        if (split) {
            const auto sibling = stage_branch(frame.height, children.last(2), frame.counted);
            if (!sibling) {
                return std::unexpected(sibling.error());
            }
            right = *sibling;
        }
        plan.displaced_directory.push_back(frame.previous);
    }
    if (right) {
        const std::array children{left, *right};
        const auto root = stage_branch(static_cast<std::uint8_t>(path.size() + 1), children,
                                       row_directory_child_total(children).has_value());
        if (!root) {
            return std::unexpected(root.error());
        }
        left = *root;
    }
    plan.directory_root = left.page;
    std::ranges::reverse(plan.displaced_directory);
    return plan;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore::storage::paged
