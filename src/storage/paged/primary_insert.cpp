// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/primary_insert.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/paged/row_values.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <concepts>
#include <functional>
#include <limits>
#include <new>
#include <optional>
#include <string_view>
#include <utility>

namespace glifistore::storage::paged {
namespace {

struct LeafRow {
    std::int64_t key;
    std::uint64_t row;
};

struct IndexChild {
    std::int64_t minimum;
    PageRef ref;
};

struct BranchFrame {
    PageRef ref;
    std::uint8_t height;
    std::size_t selected{};
    std::vector<IndexChild> children;
    std::optional<std::int64_t> upper{};
};

struct IndexPath {
    PageRef leaf;
    std::vector<LeafRow> rows;
    std::vector<BranchFrame> branches;
};

struct Replacement {
    IndexChild left;
    std::optional<IndexChild> right;
};

/// Decode the admitted eight-byte key from a BIGINT-bound checked view.
[[nodiscard]] std::int64_t bigint_key(const PrimaryIndexView& node, std::size_t ordinal) noexcept {
    return std::bit_cast<std::int64_t>(
        core::read_le<std::uint64_t>(node.key(ordinal).inline_bytes.first<8>()));
}

/// Keep all copied branch links inside the base and reject local aliases.
[[nodiscard]] Result<BranchFrame> read_branch(const Anchor& base, PageRef current,
                                              const PrimaryIndexView& node, std::int64_t key,
                                              std::span<const BranchFrame> ancestors) {
    BranchFrame branch{current, node.height(), 0, {}};
    branch.children.reserve(node.size() + 1);
    std::array<std::uint64_t, kMaxBigintPrimaryIndexBranchEntries> ids;
    auto seen = std::span(ids).first(node.size());
    for (std::size_t ordinal = 0; ordinal < node.size(); ++ordinal) {
        const auto child = *node.child(ordinal);
        if (!valid_content_ref(base, child)) {
            return std::unexpected(Error{ErrorCode::corruption, "paged primary index child is outside base"});
        }
        seen[ordinal] = child.id;
        branch.children.push_back({bigint_key(node, ordinal), child});
    }
    std::ranges::sort(seen);
    if (std::ranges::adjacent_find(seen) != seen.end() ||
        std::ranges::any_of(ancestors, [seen](const BranchFrame& ancestor) {
            return std::ranges::binary_search(seen, ancestor.ref.id);
        })) {
        return std::unexpected(Error{ErrorCode::corruption, "paged primary index child aliases"});
    }
    // The first edge also owns insertions below the old node minimum.
    const auto boundary = std::ranges::upper_bound(branch.children, key, {}, &IndexChild::minimum);
    if (boundary != branch.children.begin()) {
        branch.selected = static_cast<std::size_t>(boundary - branch.children.begin() - 1);
    }
    return branch;
}

/// Trace the old path once, retaining decoded ancestors for private rewrites.
[[nodiscard]] Result<IndexPath> trace_path(const Anchor& base, PageRef root, PrimaryIndexBinding binding,
                                           std::int64_t key, const PrimaryIndexPageReader& reader) {
    IndexPath path{};
    if (root.is_null()) {
        return path;
    }
    PageImage scratch;
    std::optional<std::int64_t> lower;
    std::optional<std::int64_t> upper;
    std::optional<std::uint8_t> expected_height;
    auto ref = root;
    for (std::size_t depth = 0; depth <= kMaxPrimaryIndexHeight; ++depth) {
        if (auto read = reader(ref, PageKind::index, scratch); !read) {
            return std::unexpected(std::move(read.error()));
        }
        auto node = PrimaryIndexView::open(scratch, ref, base.identity, binding);
        if (!node) {
            return std::unexpected(std::move(node.error()));
        }
        if ((expected_height && node->height() != *expected_height) ||
            (lower && bigint_key(*node, 0) != *lower) ||
            (upper && bigint_key(*node, node->size() - 1) >= *upper)) {
            return std::unexpected(Error{ErrorCode::corruption, "paged primary index route does not match"});
        }
        if (node->height() == 0) {
            path.leaf = ref;
            path.rows.reserve(node->size() + 1);
            for (std::size_t ordinal = 0; ordinal < node->size(); ++ordinal) {
                path.rows.push_back({bigint_key(*node, ordinal), *node->row_id(ordinal)});
            }
            return path;
        }
        if (depth == 0) {
            path.branches.reserve(node->height());
        }
        auto branch = read_branch(base, ref, *node, key, path.branches);
        if (!branch) {
            return std::unexpected(std::move(branch.error()));
        }
        branch->upper = upper;
        const auto selected = branch->selected;
        const auto child = branch->children[selected];
        lower = child.minimum;
        if (selected + 1 < branch->children.size()) {
            upper = branch->children[selected + 1].minimum;
        }
        expected_height = static_cast<std::uint8_t>(node->height() - 1);
        ref = child.ref;
        path.branches.push_back(std::move(*branch));
    }
    return std::unexpected(Error{ErrorCode::corruption, "paged primary index route exceeds height"});
}

/// Reject retained child edges into any page displaced by the completed path.
[[nodiscard]] bool aliases_displaced_page(const IndexPath& path) noexcept {
    if (path.branches.size() < 2) {
        return false;
    }
    std::array<std::uint64_t, kMaxPrimaryIndexHeight + 1U> ids;
    auto active = std::span(ids).first(path.branches.size() + 1);
    active.front() = path.leaf.id;
    std::ranges::transform(path.branches, active.subspan(1).begin(),
                           [](const BranchFrame& frame) { return frame.ref.id; });
    std::ranges::sort(active);
    // The last branch's local duplicate and ancestor checks already cover every routed ID.
    for (const auto& branch : std::span(path.branches).first(path.branches.size() - 1)) {
        const auto routed = branch.children[branch.selected].ref.id;
        if (std::ranges::any_of(branch.children, [&](const IndexChild& child) {
                return child.ref.id != routed && std::ranges::binary_search(active, child.ref.id);
            })) {
            return true;
        }
    }
    return false;
}

/// Compute the exact reservation prefix using the admitted occupancy of each node.
[[nodiscard]] Result<std::size_t> required_images(const IndexPath& path) {
    bool split = path.rows.size() > kMaxBigintPrimaryIndexLeafEntries;
    std::size_t count = split ? 2 : 1;
    for (auto branch = path.branches.rbegin(); branch != path.branches.rend(); ++branch) {
        split = split && branch->children.size() == kMaxBigintPrimaryIndexBranchEntries;
        count += split ? 2 : 1;
    }
    if (split) {
        if (path.branches.size() == kMaxPrimaryIndexHeight) {
            return std::unexpected(Error{ErrorCode::limit, "paged primary index height limit"});
        }
        ++count;
    }
    return count;
}

/// Append one typed image and retain its smallest key as a successor fence.
class ImageWriter {
  public:
    ImageWriter(std::vector<PageImage>& images, Identity identity, PrimaryIndexBinding binding,
                std::span<const PageRef> destinations)
        : images_(images), identity_(identity), binding_(binding), destinations_(destinations) {}

    [[nodiscard]] Result<IndexChild> leaf(std::span<const LeafRow> rows) {
        const auto ref = next();
        keys_.clear();
        rows_.clear();
        keys_.reserve(rows.size());
        rows_.reserve(rows.size());
        for (const auto& row : rows) {
            keys_.emplace_back(row.key);
            rows_.push_back({std::cref(keys_.back()), row.row});
        }
        return retain(encode_primary_index_leaf(ref, identity_, binding_, rows_), rows.front().key, ref);
    }

    [[nodiscard]] Result<IndexChild> branch(std::uint8_t height, std::span<const IndexChild> children) {
        const auto ref = next();
        keys_.clear();
        children_.clear();
        keys_.reserve(children.size());
        children_.reserve(children.size());
        for (const auto& child : children) {
            keys_.emplace_back(child.minimum);
            children_.push_back({std::cref(keys_.back()), child.ref});
        }
        return retain(encode_primary_index_branch(ref, identity_, binding_, height, children_),
                      children.front().minimum, ref);
    }

  private:
    [[nodiscard]] PageRef next() const noexcept {
        assert(images_.size() < destinations_.size());
        return destinations_[images_.size()];
    }

    [[nodiscard]] Result<IndexChild> retain(Result<PageImage> image, std::int64_t minimum, PageRef ref) {
        if (!image) {
            return std::unexpected(std::move(image.error()));
        }
        images_.push_back(std::move(*image));
        return IndexChild{minimum, ref};
    }

    std::vector<PageImage>& images_;
    Identity identity_;
    PrimaryIndexBinding binding_;
    std::span<const PageRef> destinations_;
    std::vector<Value> keys_;
    std::vector<PrimaryIndexEntry> rows_;
    std::vector<PrimaryIndexChild> children_;
};

/// Emit one complete replacement or two contiguous halves of a full node.
template <typename Append>
    requires requires(Append append, std::size_t offset, std::size_t count) {
        { append(offset, count) } -> std::same_as<Result<IndexChild>>;
    }
[[nodiscard]] Result<Replacement> append_node(std::size_t count, std::size_t capacity, Append append) {
    const auto left_size = count > capacity ? count / 2 : count;
    auto left = append(0, left_size);
    if (!left) {
        return std::unexpected(std::move(left.error()));
    }
    if (left_size == count) {
        return Replacement{*left, std::nullopt};
    }
    auto right = append(left_size, count - left_size);
    if (!right) {
        return std::unexpected(std::move(right.error()));
    }
    return Replacement{*left, *right};
}

/// Check the complete offered prefix before reading source pages.
[[nodiscard]] Result<void> admit_destinations(const Anchor& base, std::span<const PageRef> destinations,
                                              std::size_t maximum, std::string_view limit_message) {
    if (base.generation == std::numeric_limits<std::uint64_t>::max() || destinations.size() > maximum) {
        return page_error(ErrorCode::limit, limit_message);
    }
    const auto generation = base.generation + 1;
    auto previous = base.high_water;
    for (const auto ref : destinations) {
        if (!valid_tail_ref(ref, previous, generation)) {
            return page_error(ErrorCode::invalid_argument, "invalid paged index destination");
        }
        previous = ref.id;
    }
    return {};
}

struct BranchRepair {
    BranchFrame sibling;
    std::size_t slot;
};

struct EraseShape {
    std::vector<std::optional<BranchRepair>> repairs;
    std::size_t images{};
};

/// Read the adjacent sibling through its original role, height and inherited fences.
[[nodiscard]] Result<BranchRepair> read_erase_sibling(const Anchor& base, PrimaryIndexBinding binding,
                                                      std::size_t depth, std::span<const BranchFrame> path,
                                                      const PrimaryIndexPageReader& reader) {
    const auto& parent = path[depth - 1];
    const auto slot = parent.selected == 0 ? 1 : parent.selected - 1;
    const auto child = parent.children[slot];
    const auto upper =
        slot + 1 < parent.children.size() ? std::optional{parent.children[slot + 1].minimum} : parent.upper;
    PageImage scratch;
    if (auto read = reader(child.ref, PageKind::index, scratch); !read) {
        return std::unexpected(std::move(read.error()));
    }
    const auto node = PrimaryIndexView::open(scratch, child.ref, base.identity, binding);
    if (!node) {
        return std::unexpected(node.error());
    }
    if (node->height() != path[depth].height || bigint_key(*node, 0) != child.minimum ||
        (upper && bigint_key(*node, node->size() - 1) >= *upper)) {
        return page_error(ErrorCode::corruption, "paged index repair sibling does not match");
    }
    auto branch = read_branch(base, child.ref, *node, child.minimum, path);
    if (!branch) {
        return std::unexpected(std::move(branch.error()));
    }
    return BranchRepair{std::move(*branch), slot};
}

/// Establish the occupancy effects before encoding any replacement image.
[[nodiscard]] Result<EraseShape> prepare_erase_shape(const Anchor& base, PrimaryIndexBinding binding,
                                                     const IndexPath& path,
                                                     const PrimaryIndexPageReader& reader) {
    EraseShape shape;
    shape.repairs.resize(path.branches.size());
    bool removed_edge = path.rows.empty();
    shape.images = removed_edge ? 0 : 1;
    for (auto remaining = path.branches.size(); remaining != 0; --remaining) {
        const auto depth = remaining - 1;
        if (!removed_edge || path.branches[depth].children.size() > 2) {
            ++shape.images;
            removed_edge = false;
        } else if (depth != 0) {
            auto repair = read_erase_sibling(base, binding, depth, path.branches, reader);
            if (!repair) {
                return std::unexpected(std::move(repair.error()));
            }
            // A merge removes one parent edge. Borrowing stops propagation.
            removed_edge = repair->sibling.children.size() == 2;
            shape.images += removed_edge ? 1 : 2;
            shape.repairs[depth] = std::move(*repair);
        }
    }
    assert(shape.images <= kMaxPrimaryIndexEraseImages);
    return shape;
}

/// Verify that every physical edge retained by the copied nodes has one owner.
[[nodiscard]] bool aliases_erase_edges(const IndexPath& path, const EraseShape& shape) {
    std::array<std::uint64_t, 2 * kMaxPrimaryIndexHeight + 1U> displaced;
    displaced[0] = path.leaf.id;
    std::size_t count = 1;
    std::vector<std::uint64_t> retained;
    for (std::size_t depth = 0; depth < path.branches.size(); ++depth) {
        const auto& branch = path.branches[depth];
        displaced[count++] = branch.ref.id;
        if (const auto& repair = shape.repairs[depth]; repair) {
            displaced[count++] = repair->sibling.ref.id;
            for (const auto& child : repair->sibling.children) {
                retained.push_back(child.ref.id);
            }
        }
        const auto sibling = depth + 1 < shape.repairs.size() && shape.repairs[depth + 1]
                                 ? std::optional{shape.repairs[depth + 1]->slot}
                                 : std::nullopt;
        for (std::size_t slot = 0; slot < branch.children.size(); ++slot) {
            if (slot != branch.selected && (!sibling || slot != *sibling)) {
                retained.push_back(branch.children[slot].ref.id);
            }
        }
    }
    auto replaced = std::span(displaced).first(count);
    std::ranges::sort(replaced);
    std::ranges::sort(retained);
    return std::ranges::adjacent_find(replaced) != replaced.end() ||
           std::ranges::adjacent_find(retained) != retained.end() ||
           std::ranges::any_of(
               retained, [replaced](std::uint64_t id) { return std::ranges::binary_search(replaced, id); });
}

/// Replace two neighboring parent links after merging or borrowing.
[[nodiscard]] Result<void> repair_erase_branch(BranchFrame& branch, BranchFrame& parent, BranchRepair& repair,
                                               ImageWriter& writer) {
    const bool sibling_left = repair.slot < parent.selected;
    auto& left = sibling_left ? repair.sibling : branch;
    auto& right = sibling_left ? branch : repair.sibling;
    const auto slot = std::min(repair.slot, parent.selected);
    static_assert(kMaxBigintPrimaryIndexBranchEntries >= 3);

    if (repair.sibling.children.size() == 2) {
        left.children.insert(left.children.end(), right.children.begin(), right.children.end());
        const auto merged = writer.branch(left.height, left.children);
        if (!merged) {
            return std::unexpected(merged.error());
        }
        parent.children[slot] = *merged;
        parent.children.erase(parent.children.begin() + static_cast<std::ptrdiff_t>(slot + 1));
        return {};
    }
    if (sibling_left) {
        right.children.insert(right.children.begin(), left.children.back());
        left.children.pop_back();
    } else {
        left.children.push_back(right.children.front());
        right.children.erase(right.children.begin());
    }
    const auto left_image = writer.branch(left.height, left.children);
    if (!left_image) {
        return std::unexpected(left_image.error());
    }
    const auto right_image = writer.branch(right.height, right.children);
    if (!right_image) {
        return std::unexpected(right_image.error());
    }
    parent.children[slot] = *left_image;
    parent.children[slot + 1] = *right_image;
    return {};
}

/// Encode the admitted path bottom up without further reads.
[[nodiscard]] Result<PrimaryIndexErasePlan> stage_erase(const Anchor& base, PrimaryIndexBinding binding,
                                                        IndexPath& path, EraseShape& shape,
                                                        std::span<const PageRef> destinations) {
    PrimaryIndexErasePlan plan{};
    plan.images.reserve(shape.images);
    plan.displaced_index.reserve(2 * path.branches.size() + 1);
    ImageWriter writer(plan.images, base.identity, binding, destinations.first(shape.images));
    plan.displaced_index.push_back(path.leaf);
    std::optional<IndexChild> replacement;
    if (!path.rows.empty()) {
        const auto leaf = writer.leaf(path.rows);
        if (!leaf) {
            return std::unexpected(leaf.error());
        }
        replacement = *leaf;
        plan.index_root = leaf->ref;
    }
    if (path.branches.empty()) {
        return plan;
    }

    auto& leaf_parent = path.branches.back();
    if (replacement) {
        leaf_parent.children[leaf_parent.selected] = *replacement;
    } else {
        leaf_parent.children.erase(leaf_parent.children.begin() +
                                   static_cast<std::ptrdiff_t>(leaf_parent.selected));
    }
    for (auto remaining = path.branches.size(); remaining != 0; --remaining) {
        const auto depth = remaining - 1;
        auto& branch = path.branches[depth];
        plan.displaced_index.push_back(branch.ref);
        if (branch.children.size() == 1) {
            if (depth == 0) {
                plan.index_root = branch.children.front().ref;
            } else {
                auto& repair = *shape.repairs[depth];
                plan.displaced_index.push_back(repair.sibling.ref);
                if (auto fixed = repair_erase_branch(branch, path.branches[depth - 1], repair, writer);
                    !fixed) {
                    return std::unexpected(std::move(fixed.error()));
                }
            }
        } else {
            const auto next = writer.branch(branch.height, branch.children);
            if (!next) {
                return std::unexpected(next.error());
            }
            if (depth == 0) {
                plan.index_root = next->ref;
            } else {
                auto& parent = path.branches[depth - 1];
                parent.children[parent.selected] = *next;
            }
        }
    }
    assert(plan.images.size() == shape.images);
    return plan;
}

} // namespace

/// Prepare the admitted successor path and commit none of its images.
Result<PrimaryIndexInsertPlan> plan_bigint_primary_insert(const Anchor& base, PageRef root,
                                                          PrimaryIndexBinding binding, std::int64_t key,
                                                          std::uint64_t row_id,
                                                          std::span<const PageRef> destinations,
                                                          const PrimaryIndexPageReader& reader) try {
    if (!valid_anchor(base) || binding.table_id == 0 || binding.schema_version == 0 ||
        binding.key_column >= kMaxRowValueColumns || row_id == 0 || !reader ||
        (!root.is_null() && !valid_content_ref(base, root))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index insertion"});
    }
    if (binding.key_type != SqlType::bigint) {
        return std::unexpected(Error{ErrorCode::unsupported, "paged insertion requires a BIGINT key"});
    }
    if (auto admitted = admit_destinations(base, destinations, kMaxPrimaryIndexInsertImages,
                                           "paged insertion exceeds generation or frame bounds");
        !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }

    auto path = trace_path(base, root, binding, key, reader);
    if (!path) {
        return std::unexpected(std::move(path.error()));
    }
    if (aliases_displaced_page(*path)) {
        return page_error(ErrorCode::corruption, "paged copied index child aliases the insert path");
    }
    auto& rows = path->rows;
    const auto position = std::ranges::lower_bound(rows, key, {}, &LeafRow::key);
    if (position != rows.end() && position->key == key) {
        return std::unexpected(Error{ErrorCode::constraint, "duplicate paged primary index key"});
    }
    rows.insert(position, {key, row_id});
    auto count = required_images(*path);
    if (!count) {
        return std::unexpected(std::move(count.error()));
    }
    if (*count > destinations.size()) {
        return std::unexpected(Error{ErrorCode::limit, "paged primary index insertion needs more pages"});
    }

    PrimaryIndexInsertPlan plan{};
    plan.images.reserve(*count);
    plan.displaced_index.reserve(path->branches.size() + 1);
    ImageWriter writer(plan.images, base.identity, binding, destinations.first(*count));
    auto replacement = append_node(rows.size(), kMaxBigintPrimaryIndexLeafEntries,
                                   [&](std::size_t offset, std::size_t size) {
                                       return writer.leaf(std::span(rows).subspan(offset, size));
                                   });
    if (!replacement) {
        return std::unexpected(std::move(replacement.error()));
    }
    if (!path->leaf.is_null()) {
        plan.displaced_index.push_back(path->leaf);
    }
    for (auto branch = path->branches.rbegin(); branch != path->branches.rend(); ++branch) {
        auto& children = branch->children;
        children[branch->selected] = replacement->left;
        if (replacement->right) {
            const auto next = children.begin() + static_cast<std::ptrdiff_t>(branch->selected + 1);
            children.insert(next, *replacement->right);
        }
        replacement = append_node(
            children.size(), kMaxBigintPrimaryIndexBranchEntries, [&](std::size_t offset, std::size_t size) {
                return writer.branch(branch->height, std::span(children).subspan(offset, size));
            });
        if (!replacement) {
            return std::unexpected(std::move(replacement.error()));
        }
        plan.displaced_index.push_back(branch->ref);
    }
    plan.index_root = replacement->left.ref;
    if (replacement->right) {
        const std::array children{replacement->left, *replacement->right};
        auto new_root = writer.branch(static_cast<std::uint8_t>(path->branches.size() + 1), children);
        if (!new_root) {
            return std::unexpected(std::move(new_root.error()));
        }
        plan.index_root = new_root->ref;
    }
    assert(plan.images.size() == *count);
    return plan;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<PrimaryIndexErasePlan> plan_bigint_primary_erase(const Anchor& base, PageRef root,
                                                        PrimaryIndexBinding binding, std::int64_t key,
                                                        std::uint64_t expected_row_id,
                                                        std::span<const PageRef> destinations,
                                                        const PrimaryIndexPageReader& reader) try {
    if (!valid_anchor(base) || base.generation == 0 || binding.table_id == 0 || binding.schema_version == 0 ||
        binding.key_column >= kMaxRowValueColumns || expected_row_id == 0 || !reader ||
        (!root.is_null() && !valid_content_ref(base, root))) {
        return page_error(ErrorCode::invalid_argument, "invalid paged primary index erasure");
    }
    if (binding.key_type != SqlType::bigint) {
        return page_error(ErrorCode::unsupported, "paged erasure requires a BIGINT key");
    }
    if (auto admitted = admit_destinations(base, destinations, kMaxPrimaryIndexEraseImages,
                                           "paged erasure exceeds generation or frame bounds");
        !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    auto path = trace_path(base, root, binding, key, reader);
    if (!path) {
        return std::unexpected(std::move(path.error()));
    }
    if (aliases_displaced_page(*path)) {
        return page_error(ErrorCode::corruption, "paged copied index child aliases the erase path");
    }
    auto& rows = path->rows;
    const auto position = std::ranges::lower_bound(rows, key, {}, &LeafRow::key);
    if (position == rows.end() || position->key != key || position->row != expected_row_id) {
        return page_error(ErrorCode::conflict, "paged primary key mapping changed");
    }
    rows.erase(position);
    auto shape = prepare_erase_shape(base, binding, *path, reader);
    if (!shape) {
        return std::unexpected(std::move(shape.error()));
    }
    if (aliases_erase_edges(*path, *shape)) {
        return page_error(ErrorCode::corruption, "paged index erasure aliases the base graph");
    }
    if (shape->images > destinations.size()) {
        return page_error(ErrorCode::limit, "paged primary index erasure needs more pages");
    }
    return stage_erase(base, binding, *path, *shape, destinations);
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore::storage::paged
