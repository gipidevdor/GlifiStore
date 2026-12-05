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

/// Check the exact incarnation and address admission of a base reference.
[[nodiscard]] bool in_base(const Anchor& base, PageRef ref) noexcept {
    return ref.id > 0 && ref.id <= base.high_water && ref.birth > 0 && ref.birth <= base.generation;
}

/// Check the enclosing root witness and canonical initial empty generation.
[[nodiscard]] bool valid_base(const Anchor& base) noexcept {
    if (base.identity == Identity{} || base.high_water > kMaxPageId) {
        return false;
    }
    if (base.generation == 0) {
        return base.high_water == 0 && base.root.is_null();
    }
    return in_base(base, base.root) && base.root.birth == base.generation;
}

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
        if (!in_base(base, child) || child.id == base.root.id) {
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
    ImageWriter(PrimaryIndexInsertPlan& plan, Identity identity, PrimaryIndexBinding binding,
                std::span<const PageRef> destinations)
        : plan_(plan), identity_(identity), binding_(binding), destinations_(destinations) {}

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
        // The size comes from the same slot capacity rule as required_images().
        assert(plan_.images.size() < destinations_.size());
        return destinations_[plan_.images.size()];
    }

    [[nodiscard]] Result<IndexChild> retain(Result<PageImage> image, std::int64_t minimum, PageRef ref) {
        if (!image) {
            return std::unexpected(std::move(image.error()));
        }
        plan_.images.push_back(std::move(*image));
        return IndexChild{minimum, ref};
    }

    PrimaryIndexInsertPlan& plan_;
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

} // namespace

/// Prepare the admitted successor path and commit none of its images.
Result<PrimaryIndexInsertPlan> plan_bigint_primary_insert(const Anchor& base, PageRef root,
                                                          PrimaryIndexBinding binding, std::int64_t key,
                                                          std::uint64_t row_id,
                                                          std::span<const PageRef> destinations,
                                                          const PrimaryIndexPageReader& reader) try {
    if (!valid_base(base) || binding.table_id == 0 || binding.schema_version == 0 ||
        binding.key_column >= kMaxRowValueColumns || row_id == 0 || !reader ||
        (!root.is_null() && (!in_base(base, root) || root.id == base.root.id))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index insertion"});
    }
    if (binding.key_type != SqlType::bigint) {
        return std::unexpected(Error{ErrorCode::unsupported, "paged insertion requires a BIGINT key"});
    }
    if (base.generation == std::numeric_limits<std::uint64_t>::max() ||
        destinations.size() > kMaxPrimaryIndexInsertImages) {
        return std::unexpected(Error{ErrorCode::limit, "paged insertion exceeds generation or frame bounds"});
    }
    auto previous = base.high_water;
    for (const auto ref : destinations) {
        if (ref.id <= previous || ref.id > kMaxPageId || ref.birth != base.generation + 1) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged index destination"});
        }
        previous = ref.id;
    }

    auto path = trace_path(base, root, binding, key, reader);
    if (!path) {
        return std::unexpected(std::move(path.error()));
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
    ImageWriter writer(plan, base.identity, binding, destinations.first(*count));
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

} // namespace glifistore::storage::paged
