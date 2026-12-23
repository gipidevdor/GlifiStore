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
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace glifistore::storage::paged {
namespace {

template <typename Key>
concept FixedIndexKey = std::same_as<Key, std::int64_t> || std::same_as<Key, BigintPairKey>;

template <FixedIndexKey Key>
using LeafRow =
    std::conditional_t<std::same_as<Key, BigintPairKey>, BigintPairIndexEntry, BigintPrimaryIndexEntry>;

template <FixedIndexKey Key>
using IndexChild =
    std::conditional_t<std::same_as<Key, BigintPairKey>, BigintPairIndexChild, BigintPrimaryIndexChild>;

template <FixedIndexKey Key>
inline constexpr std::size_t kLeafCapacity =
    std::same_as<Key, BigintPairKey> ? kMaxBigintPairLeafEntries : kMaxBigintPrimaryIndexLeafEntries;

template <FixedIndexKey Key>
inline constexpr std::size_t kBranchCapacity =
    std::same_as<Key, BigintPairKey> ? kMaxBigintPairBranchEntries : kMaxBigintPrimaryIndexBranchEntries;

template <FixedIndexKey Key> struct BranchFrame {
    PageRef ref;
    std::uint8_t height;
    std::size_t selected{};
    std::vector<IndexChild<Key>> children;
    std::optional<Key> upper{};
};

template <FixedIndexKey Key> struct IndexPath {
    PageRef leaf;
    std::vector<LeafRow<Key>> rows;
    std::vector<BranchFrame<Key>> branches;
};

template <FixedIndexKey Key> struct Replacement {
    IndexChild<Key> left;
    std::optional<IndexChild<Key>> right;
};

/// Decode the fixed-width key after the node parser checks the binding and extent.
template <FixedIndexKey Key>
[[nodiscard]] Key fixed_key(const PrimaryIndexView& node, std::size_t ordinal) noexcept {
    const auto bytes = node.key(ordinal).inline_bytes;
    const auto first = std::bit_cast<std::int64_t>(core::read_le<std::uint64_t>(bytes.first<8>()));
    if constexpr (std::same_as<Key, BigintPairKey>) {
        return {first, std::bit_cast<std::int64_t>(core::read_le<std::uint64_t>(bytes.subspan<8, 8>()))};
    } else {
        return first;
    }
}

/// Keep all copied branch links inside the base and reject local aliases.
template <FixedIndexKey Key>
[[nodiscard]] Result<BranchFrame<Key>> read_branch(const Anchor& base, PageRef current,
                                                   const PrimaryIndexView& node, Key key,
                                                   std::span<const BranchFrame<Key>> ancestors) {
    BranchFrame<Key> branch{current, node.height(), 0, {}};
    branch.children.reserve(node.size() + 1);
    std::array<std::uint64_t, kBranchCapacity<Key>> ids;
    auto seen = std::span(ids).first(node.size());
    for (std::size_t ordinal = 0; ordinal < node.size(); ++ordinal) {
        const auto child = *node.child(ordinal);
        if (!valid_content_ref(base, child)) {
            return std::unexpected(Error{ErrorCode::corruption, "paged primary index child is outside base"});
        }
        seen[ordinal] = child.id;
        branch.children.push_back({fixed_key<Key>(node, ordinal), child});
    }
    std::ranges::sort(seen);
    if (std::ranges::adjacent_find(seen) != seen.end() ||
        std::ranges::any_of(ancestors, [seen](const BranchFrame<Key>& ancestor) {
            return std::ranges::binary_search(seen, ancestor.ref.id);
        })) {
        return std::unexpected(Error{ErrorCode::corruption, "paged primary index child aliases"});
    }
    // The first edge also owns insertions below the old node minimum.
    const auto boundary = std::ranges::upper_bound(branch.children, key, {}, &IndexChild<Key>::minimum);
    if (boundary != branch.children.begin()) {
        branch.selected = static_cast<std::size_t>(boundary - branch.children.begin() - 1);
    }
    return branch;
}

/// Trace the old path once, retaining decoded ancestors for private rewrites.
template <FixedIndexKey Key>
[[nodiscard]] Result<IndexPath<Key>> trace_path(const Anchor& base, PageRef root, PrimaryIndexBinding binding,
                                                Key key, const PrimaryIndexPageReader& reader) {
    IndexPath<Key> path{};
    if (root.is_null()) {
        return path;
    }
    PageImage scratch;
    std::optional<Key> lower;
    std::optional<Key> upper;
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
            (lower && fixed_key<Key>(*node, 0) != *lower) ||
            (upper && fixed_key<Key>(*node, node->size() - 1) >= *upper)) {
            return std::unexpected(Error{ErrorCode::corruption, "paged primary index route does not match"});
        }
        if (node->height() == 0) {
            path.leaf = ref;
            path.rows.reserve(node->size() + 1);
            for (std::size_t ordinal = 0; ordinal < node->size(); ++ordinal) {
                path.rows.push_back({fixed_key<Key>(*node, ordinal), *node->row_id(ordinal)});
            }
            return path;
        }
        if (depth == 0) {
            path.branches.reserve(node->height());
        }
        auto branch = read_branch<Key>(base, ref, *node, key, path.branches);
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
template <FixedIndexKey Key> [[nodiscard]] bool aliases_displaced_page(const IndexPath<Key>& path) noexcept {
    if (path.branches.size() < 2) {
        return false;
    }
    std::array<std::uint64_t, kMaxPrimaryIndexHeight + 1U> ids;
    auto active = std::span(ids).first(path.branches.size() + 1);
    active.front() = path.leaf.id;
    std::ranges::transform(path.branches, active.subspan(1).begin(),
                           [](const BranchFrame<Key>& frame) { return frame.ref.id; });
    std::ranges::sort(active);
    // The last branch's local duplicate and ancestor checks already cover every routed ID.
    for (const auto& branch : std::span(path.branches).first(path.branches.size() - 1)) {
        const auto routed = branch.children[branch.selected].ref.id;
        if (std::ranges::any_of(branch.children, [&](const IndexChild<Key>& child) {
                return child.ref.id != routed && std::ranges::binary_search(active, child.ref.id);
            })) {
            return true;
        }
    }
    return false;
}

/// Compute the exact reservation prefix using the admitted occupancy of each node.
template <FixedIndexKey Key> [[nodiscard]] Result<std::size_t> required_images(const IndexPath<Key>& path) {
    bool split = path.rows.size() > kLeafCapacity<Key>;
    std::size_t count = split ? 2 : 1;
    for (auto branch = path.branches.rbegin(); branch != path.branches.rend(); ++branch) {
        split = split && branch->children.size() == kBranchCapacity<Key>;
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
template <FixedIndexKey Key> class ImageWriter {
  public:
    ImageWriter(std::vector<PageImage>& images, Identity identity, PrimaryIndexBinding binding,
                std::span<const PageRef> destinations)
        : images_(images), identity_(identity), binding_(binding), destinations_(destinations) {}

    [[nodiscard]] Result<IndexChild<Key>> leaf(std::span<const LeafRow<Key>> rows) {
        const auto ref = next();
        if constexpr (std::same_as<Key, BigintPairKey>) {
            return retain(encode_bigint_pair_index_leaf(ref, identity_, binding_, rows), rows.front().key,
                          ref);
        } else {
            return retain(encode_bigint_primary_index_leaf(ref, identity_, binding_, rows), rows.front().key,
                          ref);
        }
    }

    [[nodiscard]] Result<IndexChild<Key>> branch(std::uint8_t height,
                                                 std::span<const IndexChild<Key>> children) {
        const auto ref = next();
        if constexpr (std::same_as<Key, BigintPairKey>) {
            return retain(encode_bigint_pair_index_branch(ref, identity_, binding_, height, children),
                          children.front().minimum, ref);
        } else {
            return retain(encode_bigint_primary_index_branch(ref, identity_, binding_, height, children),
                          children.front().minimum, ref);
        }
    }

  private:
    [[nodiscard]] PageRef next() const noexcept {
        assert(images_.size() < destinations_.size());
        return destinations_[images_.size()];
    }

    [[nodiscard]] Result<IndexChild<Key>> retain(Result<PageImage> image, Key minimum, PageRef ref) {
        if (!image) {
            return std::unexpected(std::move(image.error()));
        }
        images_.push_back(std::move(*image));
        return IndexChild<Key>{minimum, ref};
    }

    std::vector<PageImage>& images_;
    Identity identity_;
    PrimaryIndexBinding binding_;
    std::span<const PageRef> destinations_;
};

/// Emit one complete replacement or two contiguous halves of a full node.
template <FixedIndexKey Key, typename Append>
    requires requires(Append append, std::size_t offset, std::size_t count) {
        { append(offset, count) } -> std::same_as<Result<IndexChild<Key>>>;
    }
[[nodiscard]] Result<Replacement<Key>> append_node(std::size_t count, std::size_t capacity, Append append) {
    const auto left_size = count > capacity ? count / 2 : count;
    auto left = append(0, left_size);
    if (!left) {
        return std::unexpected(std::move(left.error()));
    }
    if (left_size == count) {
        return Replacement<Key>{*left, std::nullopt};
    }
    auto right = append(left_size, count - left_size);
    if (!right) {
        return std::unexpected(std::move(right.error()));
    }
    return Replacement<Key>{*left, *right};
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

template <FixedIndexKey Key> struct BranchRepair {
    BranchFrame<Key> sibling;
    std::size_t slot;
};

template <FixedIndexKey Key> struct EraseShape {
    std::vector<std::optional<BranchRepair<Key>>> repairs;
    std::size_t images{};
};

/// Read the adjacent sibling through its original role, height and inherited fences.
template <FixedIndexKey Key>
[[nodiscard]] Result<BranchRepair<Key>>
read_erase_sibling(const Anchor& base, PrimaryIndexBinding binding, std::size_t depth,
                   std::span<const BranchFrame<Key>> path, const PrimaryIndexPageReader& reader) {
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
    if (node->height() != path[depth].height || fixed_key<Key>(*node, 0) != child.minimum ||
        (upper && fixed_key<Key>(*node, node->size() - 1) >= *upper)) {
        return page_error(ErrorCode::corruption, "paged index repair sibling does not match");
    }
    auto branch = read_branch<Key>(base, child.ref, *node, child.minimum, path);
    if (!branch) {
        return std::unexpected(std::move(branch.error()));
    }
    return BranchRepair<Key>{std::move(*branch), slot};
}

/// Establish the occupancy effects before encoding any replacement image.
template <FixedIndexKey Key>
[[nodiscard]] Result<EraseShape<Key>> prepare_erase_shape(const Anchor& base, PrimaryIndexBinding binding,
                                                          const IndexPath<Key>& path,
                                                          const PrimaryIndexPageReader& reader) {
    EraseShape<Key> shape;
    shape.repairs.resize(path.branches.size());
    bool removed_edge = path.rows.empty();
    shape.images = removed_edge ? 0 : 1;
    for (auto remaining = path.branches.size(); remaining != 0; --remaining) {
        const auto depth = remaining - 1;
        if (!removed_edge || path.branches[depth].children.size() > 2) {
            ++shape.images;
            removed_edge = false;
        } else if (depth != 0) {
            auto repair = read_erase_sibling<Key>(base, binding, depth, path.branches, reader);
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
[[nodiscard]] bool aliases_erase_edges(std::span<std::uint64_t> replaced, std::span<std::uint64_t> retained) {
    std::ranges::sort(replaced);
    std::ranges::sort(retained);
    return std::ranges::adjacent_find(replaced) != replaced.end() ||
           std::ranges::adjacent_find(retained) != retained.end() ||
           std::ranges::any_of(
               retained, [replaced](std::uint64_t id) { return std::ranges::binary_search(replaced, id); });
}

template <FixedIndexKey Key>
[[nodiscard]] bool aliases_erase_edges(const IndexPath<Key>& path, const EraseShape<Key>& shape) {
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
    return aliases_erase_edges(std::span(displaced).first(count), retained);
}

/// Replace two neighboring parent links after merging or borrowing.
template <FixedIndexKey Key>
[[nodiscard]] Result<void> repair_erase_branch(BranchFrame<Key>& branch, BranchFrame<Key>& parent,
                                               BranchRepair<Key>& repair, ImageWriter<Key>& writer) {
    const bool sibling_left = repair.slot < parent.selected;
    auto& left = sibling_left ? repair.sibling : branch;
    auto& right = sibling_left ? branch : repair.sibling;
    const auto slot = std::min(repair.slot, parent.selected);
    static_assert(kBranchCapacity<Key> >= 3);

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
template <FixedIndexKey Key>
[[nodiscard]] Result<PrimaryIndexErasePlan> stage_erase(const Anchor& base, PrimaryIndexBinding binding,
                                                        IndexPath<Key>& path, EraseShape<Key>& shape,
                                                        std::span<const PageRef> destinations) {
    PrimaryIndexErasePlan plan{};
    plan.images.reserve(shape.images);
    plan.displaced_index.reserve(2 * path.branches.size() + 1);
    ImageWriter<Key> writer(plan.images, base.identity, binding, destinations.first(shape.images));
    plan.displaced_index.push_back(path.leaf);
    std::optional<IndexChild<Key>> replacement;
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

/// Prepare the admitted successor path and commit none of its images.
template <FixedIndexKey Key>
[[nodiscard]] Result<PrimaryIndexInsertPlan>
plan_fixed_primary_insert(const Anchor& base, PageRef root, PrimaryIndexBinding binding, Key key,
                          std::uint64_t row_id, std::span<const PageRef> destinations,
                          const PrimaryIndexPageReader& reader) try {
    if (!valid_anchor(base) || binding.table_id == 0 || binding.schema_version == 0 ||
        binding.key_column >= kMaxRowValueColumns || row_id == 0 || !reader ||
        (!root.is_null() && !valid_content_ref(base, root))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index insertion"});
    }
    if (binding.key_type != SqlType::bigint ||
        binding.second_key_column.has_value() != std::same_as<Key, BigintPairKey> ||
        (binding.second_key_column && (*binding.second_key_column >= kMaxRowValueColumns ||
                                       *binding.second_key_column == binding.key_column))) {
        return page_error(ErrorCode::unsupported, std::same_as<Key, BigintPairKey>
                                                      ? "paged insertion requires a BIGINT pair"
                                                      : "paged insertion requires a BIGINT key");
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
    const auto position = std::ranges::lower_bound(rows, key, {}, &LeafRow<Key>::key);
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
    ImageWriter<Key> writer(plan.images, base.identity, binding, destinations.first(*count));
    auto replacement =
        append_node<Key>(rows.size(), kLeafCapacity<Key>, [&](std::size_t offset, std::size_t size) {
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
        replacement = append_node<Key>(
            children.size(), kBranchCapacity<Key>, [&](std::size_t offset, std::size_t size) {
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

template <FixedIndexKey Key>
[[nodiscard]] Result<PrimaryIndexErasePlan>
plan_fixed_primary_erase(const Anchor& base, PageRef root, PrimaryIndexBinding binding, Key key,
                         std::uint64_t expected_row_id, std::span<const PageRef> destinations,
                         const PrimaryIndexPageReader& reader) try {
    if (!valid_anchor(base) || base.generation == 0 || binding.table_id == 0 || binding.schema_version == 0 ||
        binding.key_column >= kMaxRowValueColumns || expected_row_id == 0 || !reader ||
        (!root.is_null() && !valid_content_ref(base, root))) {
        return page_error(ErrorCode::invalid_argument, "invalid paged primary index erasure");
    }
    if (binding.key_type != SqlType::bigint ||
        binding.second_key_column.has_value() != std::same_as<Key, BigintPairKey> ||
        (binding.second_key_column && (*binding.second_key_column >= kMaxRowValueColumns ||
                                       *binding.second_key_column == binding.key_column))) {
        return page_error(ErrorCode::unsupported, std::same_as<Key, BigintPairKey>
                                                      ? "paged erasure requires a BIGINT pair"
                                                      : "paged erasure requires a BIGINT key");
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
    const auto position = std::ranges::lower_bound(rows, key, {}, &LeafRow<Key>::key);
    if (position == rows.end() || position->key != key || position->row_id != expected_row_id) {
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

} // namespace

Result<PrimaryIndexInsertPlan> plan_bigint_primary_insert(const Anchor& base, PageRef root,
                                                          PrimaryIndexBinding binding, std::int64_t key,
                                                          std::uint64_t row_id,
                                                          std::span<const PageRef> destinations,
                                                          const PrimaryIndexPageReader& reader) {
    return plan_fixed_primary_insert(base, root, binding, key, row_id, destinations, reader);
}

Result<PrimaryIndexInsertPlan> plan_bigint_pair_insert(const Anchor& base, PageRef root,
                                                       PrimaryIndexBinding binding, BigintPairKey key,
                                                       std::uint64_t row_id,
                                                       std::span<const PageRef> destinations,
                                                       const PrimaryIndexPageReader& reader) {
    return plan_fixed_primary_insert(base, root, binding, key, row_id, destinations, reader);
}

Result<PrimaryIndexErasePlan> plan_bigint_primary_erase(const Anchor& base, PageRef root,
                                                        PrimaryIndexBinding binding, std::int64_t key,
                                                        std::uint64_t expected_row_id,
                                                        std::span<const PageRef> destinations,
                                                        const PrimaryIndexPageReader& reader) {
    return plan_fixed_primary_erase(base, root, binding, key, expected_row_id, destinations, reader);
}

Result<PrimaryIndexErasePlan> plan_bigint_pair_erase(const Anchor& base, PageRef root,
                                                     PrimaryIndexBinding binding, BigintPairKey key,
                                                     std::uint64_t expected_row_id,
                                                     std::span<const PageRef> destinations,
                                                     const PrimaryIndexPageReader& reader) {
    return plan_fixed_primary_erase(base, root, binding, key, expected_row_id, destinations, reader);
}

namespace {

struct TextEraseBranch {
    PageRef ref;
    std::uint8_t height;
    std::size_t selected;
    std::size_t used;
    std::vector<Value> minima;
    std::vector<PageRef> children;
};

[[nodiscard]] PrimaryIndexKeyView text_key_view(std::string_view key) noexcept {
    return {std::as_bytes(std::span{key.data(), key.size()})};
}

[[nodiscard]] Result<TextEraseBranch> read_text_erase_branch(const Anchor& base, PageRef ref,
                                                             const PrimaryIndexView& node,
                                                             PrimaryIndexBinding binding,
                                                             std::size_t selected) {
    TextEraseBranch branch{ref,      node.height(),
                           selected, kPrimaryIndexHeaderBytes + node.size() * kPrimaryIndexBranchSlotBytes,
                           {},       {}};
    branch.minima.reserve(node.size());
    branch.children.reserve(node.size());
    for (std::size_t ordinal = 0; ordinal < node.size(); ++ordinal) {
        const auto child = *node.child(ordinal);
        if (!valid_content_ref(base, child)) {
            return page_error(ErrorCode::corruption, "paged TEXT index child is outside base");
        }
        auto value = read_primary_index_key(node.key(ordinal), base.identity, binding);
        if (!value) {
            return std::unexpected(std::move(value.error()));
        }
        branch.used += node.key(ordinal).inline_bytes.size();
        branch.minima.push_back(std::move(*value));
        branch.children.push_back(child);
    }
    return branch;
}

[[nodiscard]] bool aliases_text_erase_path(PageRef leaf, std::span<const TextEraseBranch> path) {
    std::array<std::uint64_t, kMaxPrimaryIndexHeight + 1U> displaced;
    auto active = std::span(displaced).first(path.size() + 1);
    active.front() = leaf.id;
    std::vector<std::uint64_t> retained;
    for (std::size_t depth = 0; depth < path.size(); ++depth) {
        const auto& branch = path[depth];
        active[depth + 1] = branch.ref.id;
        for (std::size_t slot = 0; slot < branch.children.size(); ++slot) {
            if (slot != branch.selected) {
                retained.push_back(branch.children[slot].id);
            }
        }
    }
    return aliases_erase_edges(active, retained);
}

[[nodiscard]] Result<std::optional<PrimaryIndexErasePlan>>
stage_text_erase(const Anchor& base, PageRef leaf, const PrimaryIndexView& node, std::size_t selected,
                 PrimaryIndexBinding binding, std::span<TextEraseBranch> path,
                 std::span<const PageRef> destinations) {
    if (aliases_text_erase_path(leaf, path)) {
        return page_error(ErrorCode::corruption, "paged TEXT index erasure aliases the base graph");
    }
    if (node.size() == 1) {
        if (!path.empty()) {
            return std::nullopt;
        }
        return std::optional{PrimaryIndexErasePlan{{}, {}, {leaf}}};
    }

    std::vector<Value> keys;
    std::vector<PrimaryIndexEntry> entries;
    keys.reserve(node.size() - 1);
    entries.reserve(node.size() - 1);
    for (std::size_t ordinal = 0; ordinal < node.size(); ++ordinal) {
        if (ordinal != selected) {
            auto key = read_primary_index_key(node.key(ordinal), base.identity, binding);
            if (!key) {
                return std::unexpected(std::move(key.error()));
            }
            keys.push_back(std::move(*key));
            entries.push_back({std::cref(keys.back()), *node.row_id(ordinal)});
        }
    }
    const Value* lower = &keys.front();
    for (auto branch = path.rbegin(); branch != path.rend(); ++branch) {
        auto& fence = branch->minima[branch->selected];
        const auto old_extent = std::get<std::string>(fence).size();
        const auto next_extent = std::get<std::string>(*lower).size();
        if (next_extent > kPagePayloadBytes - branch->used + old_extent) {
            return std::nullopt;
        }
        fence = *lower;
        lower = &branch->minima.front();
    }
    if (destinations.size() < path.size() + 1) {
        return page_error(ErrorCode::limit, "paged TEXT index erasure needs more pages");
    }

    PrimaryIndexErasePlan plan{};
    plan.images.reserve(path.size() + 1);
    plan.displaced_index.reserve(path.size() + 1);
    plan.index_root = destinations.front();
    auto leaf_image = encode_primary_index_leaf(plan.index_root, base.identity, binding, entries);
    if (!leaf_image) {
        return std::unexpected(std::move(leaf_image.error()));
    }
    plan.images.push_back(std::move(*leaf_image));
    plan.displaced_index.push_back(leaf);
    std::vector<PrimaryIndexChild> links;
    for (auto branch = path.rbegin(); branch != path.rend(); ++branch) {
        branch->children[branch->selected] = plan.index_root;
        links.clear();
        links.reserve(branch->children.size());
        for (std::size_t slot = 0; slot < branch->children.size(); ++slot) {
            links.push_back({std::cref(branch->minima[slot]), branch->children[slot]});
        }
        plan.index_root = destinations[plan.images.size()];
        auto image =
            encode_primary_index_branch(plan.index_root, base.identity, binding, branch->height, links);
        if (!image) {
            return std::unexpected(std::move(image.error()));
        }
        plan.images.push_back(std::move(*image));
        plan.displaced_index.push_back(branch->ref);
    }
    return std::optional{std::move(plan)};
}

} // namespace

Result<std::optional<PrimaryIndexErasePlan>>
plan_inline_text_primary_erase(const Anchor& base, PageRef root, PrimaryIndexBinding binding,
                               std::string_view key, std::uint64_t expected_row_id,
                               std::span<const PageRef> destinations,
                               const PrimaryIndexPageReader& reader) try {
    if (!valid_anchor(base) || base.generation == 0 || binding.table_id == 0 || binding.schema_version == 0 ||
        binding.key_column >= kMaxRowValueColumns || expected_row_id == 0 || !reader ||
        (!root.is_null() && !valid_content_ref(base, root))) {
        return page_error(ErrorCode::invalid_argument, "invalid paged primary index erasure");
    }
    if (binding.key_type != SqlType::text || key.size() > kMaxInlinePrimaryKeyBytes) {
        return std::nullopt;
    }
    if (auto admitted = admit_destinations(base, destinations, kMaxPrimaryIndexEraseImages,
                                           "paged erasure exceeds generation or frame bounds");
        !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    if (root.is_null()) {
        return page_error(ErrorCode::conflict, "paged primary key mapping changed");
    }

    // Let the checked decoder admit each inline node without reading external key payloads.
    const PrimaryIndexPageReader decline_external = [](PageRef, PageKind, std::span<std::byte>) {
        return Result<void>{page_error(ErrorCode::unsupported, "paged TEXT erase needs inline fences")};
    };
    const auto probe = text_key_view(key);
    std::vector<TextEraseBranch> path;
    std::optional<PrimaryIndexKeyView> lower;
    std::optional<PrimaryIndexKeyView> upper;
    std::optional<std::uint8_t> expected_height;
    PageImage scratch;
    auto ref = root;
    for (std::size_t depth = 0; depth <= kMaxPrimaryIndexHeight; ++depth) {
        if (auto read = reader(ref, PageKind::index, scratch); !read) {
            return std::unexpected(std::move(read.error()));
        }
        auto node = PrimaryIndexView::open(scratch, ref, base.identity, binding, decline_external);
        if (!node) {
            if (node.error().code == ErrorCode::unsupported) {
                return std::nullopt;
            }
            return std::unexpected(std::move(node.error()));
        }
        if (expected_height && node->height() != *expected_height) {
            return page_error(ErrorCode::corruption, "paged TEXT index height does not match");
        }
        if (node->has_external_keys()) {
            // A singleton or empty inline neighbor may require no external comparison read.
            return std::nullopt;
        }
        const auto edge = [&](PrimaryIndexKeyView reached, const std::optional<PrimaryIndexKeyView>& fence,
                              std::strong_ordering required) -> Result<void> {
            if (fence) {
                auto order = compare_primary_index_keys(reached, *fence, base.identity, binding);
                if (!order) {
                    return std::unexpected(std::move(order.error()));
                }
                if (*order != required) {
                    return page_error(ErrorCode::corruption, "paged TEXT index edge does not match");
                }
            }
            return {};
        };
        if (auto checked = edge(node->key(0), lower, std::strong_ordering::equal); !checked) {
            return std::unexpected(std::move(checked.error()));
        }
        if (auto checked = edge(node->key(node->size() - 1), upper, std::strong_ordering::less); !checked) {
            return std::unexpected(std::move(checked.error()));
        }
        const auto position = node->locate(probe.inline_bytes);
        if (!position) {
            return std::unexpected(position.error());
        }
        if (!*position || (node->height() == 0 && node->row_id(**position) != expected_row_id)) {
            return page_error(ErrorCode::conflict, "paged primary key mapping changed");
        }
        if (node->height() == 0) {
            return stage_text_erase(base, ref, *node, **position, binding, path, destinations);
        }
        if (depth == 0) {
            path.reserve(node->height());
        }
        auto branch = read_text_erase_branch(base, ref, *node, binding, **position);
        if (!branch) {
            return std::unexpected(std::move(branch.error()));
        }
        path.push_back(std::move(*branch));
        const auto& owner = path.back();
        lower = text_key_view(std::get<std::string>(owner.minima[owner.selected]));
        if (owner.selected + 1 < owner.minima.size()) {
            upper = text_key_view(std::get<std::string>(owner.minima[owner.selected + 1]));
        }
        expected_height = static_cast<std::uint8_t>(owner.height - 1);
        ref = owner.children[owner.selected];
    }
    return page_error(ErrorCode::corruption, "paged primary index height exceeded");
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore::storage::paged
