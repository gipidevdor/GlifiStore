// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/row_update.hpp"

#include <array>
#include <limits>
#include <new>

namespace glifistore::storage::paged {
namespace {

constexpr std::size_t kMaxUpdateImages = static_cast<std::size_t>(kMaxRowDirectoryHeight) + 2;

/// Check the page address and birth against the admitted base generation.
bool in_base(const Anchor& base, PageRef ref) noexcept {
    return ref.id > 0 && ref.id <= base.high_water && ref.birth > 0 && ref.birth <= base.generation;
}

/// Copy checked row locations while replacing only the selected logical row.
Result<PageImage> copy_leaf(const Anchor& base, const RowDirectoryView& leaf, PageRef destination,
                            std::uint64_t table, const RowDirectoryEntry& replacement) {
    std::array<RowDirectoryEntry, kMaxRowDirectoryLeafEntries> entries;
    for (std::size_t ordinal = 0; ordinal < leaf.size(); ++ordinal) {
        const auto entry = *leaf.entry(ordinal);
        const auto* row = std::get_if<RowRecordLocation>(&entry.location);
        if (row && (!in_base(base, row->page) || row->page.id == base.root.id)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged copied row lies outside the base anchor"});
        }
        entries[ordinal] = entry.row_id == replacement.row_id ? replacement : entry;
    }
    return encode_row_directory_leaf(destination, base.identity, table,
                                     std::span(entries).first(leaf.size()));
}

struct DirectoryEdge {
    std::uint64_t minimum;
    PageRef previous;
    PageRef replacement;
};

/// Copy the ancestor and retarget exactly one matching qualified child edge.
Result<PageImage> copy_branch(const Anchor& base, const RowDirectoryView& branch, PageRef destination,
                              std::uint64_t table, DirectoryEdge edge) {
    std::array<RowDirectoryChild, kMaxRowDirectoryBranchEntries> children;
    bool copied{};
    for (std::size_t ordinal = 0; ordinal < branch.size(); ++ordinal) {
        auto child = *branch.child(ordinal);
        if (!in_base(base, child.page) || child.page.id == base.root.id) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged copied directory child lies outside the base anchor"});
        }
        if (child.page.id == edge.previous.id) {
            if (child.page != edge.previous || child.minimum != edge.minimum || copied) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged row update directory child aliases"});
            }
            child.page = edge.replacement;
            copied = true;
        }
        children[ordinal] = child;
    }
    if (!copied) {
        return std::unexpected(Error{ErrorCode::corruption, "paged row update directory child is missing"});
    }
    return encode_row_directory_branch(destination, base.identity, table, branch.height(),
                                       std::span(children).first(branch.size()));
}

} // namespace

/// Verify the row revision and stage its replacement record and copied directory path.
Result<RowUpdatePlan> plan_row_update(const Anchor& base, PageRef directory, std::uint64_t table,
                                      std::uint64_t schema_version, std::uint64_t row_id,
                                      std::uint64_t expected_version,
                                      std::span<const std::byte> canonical_record,
                                      std::span<const PageRef> destinations,
                                      const RowUpdatePageReader& reader) try {
    if (base.identity == Identity{} || base.high_water > kMaxPageId || !in_base(base, base.root) ||
        base.root.birth != base.generation || table == 0 || schema_version == 0 || row_id == 0 ||
        expected_version == 0 || expected_version > base.generation || canonical_record.empty() || !reader ||
        (!directory.is_null() && (!in_base(base, directory) || directory.id == base.root.id))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row update input"});
    }
    if (base.generation == std::numeric_limits<std::uint64_t>::max() ||
        canonical_record.size() > kMaxInlineRowBytes || destinations.size() < 2 ||
        destinations.size() > kMaxUpdateImages) {
        return std::unexpected(
            Error{ErrorCode::limit, "paged row update exceeds generation or frame bounds"});
    }
    if (directory.is_null()) {
        return std::unexpected(Error{ErrorCode::conflict, "paged row update has no existing row"});
    }
    const auto generation = base.generation + 1;
    auto previous_id = base.high_water;
    for (const auto destination : destinations) {
        if (destination.id <= previous_id || destination.id > kMaxPageId || destination.birth != generation) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid paged row update destination"});
        }
        previous_id = destination.id;
    }
    auto read_base = [&](PageRef ref, PageKind kind, std::span<std::byte> output) -> Result<void> {
        if (!in_base(base, ref) || ref.id == base.root.id) {
            return std::unexpected(Error{ErrorCode::corruption, "paged row update read is outside the base"});
        }
        return reader(ref, kind, output);
    };

    PageImage scratch;
    RowUpdatePlan plan{};
    std::array<std::uint64_t, kMaxUpdateImages - 1> minima;
    auto current = directory;
    std::optional<std::uint8_t> expected_height;
    std::optional<std::uint64_t> lower;
    std::optional<std::uint64_t> upper;
    for (std::size_t depth = 0; depth <= kMaxRowDirectoryHeight; ++depth) {
        if (auto read = read_base(current, PageKind::row_directory, scratch); !read) {
            return std::unexpected(std::move(read.error()));
        }
        const auto node = RowDirectoryView::open(scratch, current, base.identity, table);
        if (!node) {
            return std::unexpected(node.error());
        }
        if ((expected_height && node->height() != *expected_height) || (lower && node->minimum() != *lower) ||
            (upper && node->maximum_fence() >= *upper)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged row update directory edge does not match"});
        }
        if (depth == 0) {
            const auto required = static_cast<std::size_t>(node->height()) + 2;
            if (destinations.size() != required) {
                const auto code =
                    destinations.size() < required ? ErrorCode::limit : ErrorCode::invalid_argument;
                return std::unexpected(
                    Error{code, "paged row update destination count does not match height"});
            }
            plan.images.reserve(required);
            plan.displaced_directory.reserve(required - 1);
            plan.images.emplace_back();
        }
        minima[depth] = node->minimum();
        plan.displaced_directory.push_back(current);
        if (node->height() != 0) {
            const auto route = node->route(row_id);
            if (!route) {
                return std::unexpected(Error{ErrorCode::conflict, "paged row update has no existing row"});
            }
            plan.images.push_back(scratch);
            current = route->child.page;
            lower = route->child.minimum;
            if (route->upper) {
                upper = route->upper;
            }
            expected_height = static_cast<std::uint8_t>(node->height() - 1);
            continue;
        }

        const auto prior = node->find(row_id);
        if (!prior || prior->version != expected_version ||
            std::holds_alternative<RowTombstone>(prior->location)) {
            return std::unexpected(Error{ErrorCode::conflict, "paged row update version no longer matches"});
        }
        if (!std::holds_alternative<RowRecordLocation>(prior->location)) {
            return std::unexpected(Error{ErrorCode::unsupported, "paged row update requires a row page"});
        }
        auto& row_image = plan.images.front();
        if (auto witness =
                resolve_row_record(*prior, base.identity, table, schema_version, row_image, read_base);
            !witness) {
            return std::unexpected(std::move(witness.error()));
        }

        plan.previous = *prior;
        plan.replacement = {row_id, generation, RowRecordLocation{destinations.front(), 1}};
        const RowRecordImage record{row_id, generation, canonical_record};
        auto encoded_row = encode_row_page(destinations.front(), base.identity, table, schema_version,
                                           std::span(&record, 1));
        if (!encoded_row) {
            return std::unexpected(std::move(encoded_row.error()));
        }
        row_image = std::move(*encoded_row);
        auto leaf = copy_leaf(base, *node, destinations[depth + 1], table, plan.replacement);
        if (!leaf) {
            return std::unexpected(std::move(leaf.error()));
        }
        plan.images.push_back(std::move(*leaf));
        break;
    }
    if (plan.images.size() != destinations.size()) {
        return std::unexpected(Error{ErrorCode::corruption, "paged row update directory height exceeded"});
    }

    for (auto depth = plan.displaced_directory.size() - 1; depth != 0; --depth) {
        auto& image = plan.images[depth];
        const auto branch =
            RowDirectoryView::open(image, plan.displaced_directory[depth - 1], base.identity, table);
        if (!branch) {
            return std::unexpected(branch.error());
        }
        const DirectoryEdge edge{minima[depth], plan.displaced_directory[depth], destinations[depth + 1]};
        auto updated = copy_branch(base, *branch, destinations[depth], table, edge);
        if (!updated) {
            return std::unexpected(std::move(updated.error()));
        }
        image = std::move(*updated);
    }
    plan.directory_root = destinations[1];
    return plan;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "cannot allocate paged row update plan"});
}

} // namespace glifistore::storage::paged
