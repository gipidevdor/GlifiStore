// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/row_update.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <new>

namespace glifistore::storage::paged {
namespace {

/// Copy checked row locations while replacing only the selected logical row.
Result<PageImage> copy_leaf(const Anchor& base, const RowDirectoryView& leaf, PageRef destination,
                            std::uint64_t table, const RowDirectoryEntry& replacement,
                            std::span<const std::uint64_t> directory_ids) {
    std::array<RowDirectoryEntry, kMaxRowDirectoryLeafEntries> entries;
    for (std::size_t ordinal = 0; ordinal < leaf.size(); ++ordinal) {
        const auto entry = *leaf.entry(ordinal);
        const auto* row = std::get_if<RowRecordLocation>(&entry.location);
        if (row && !valid_content_ref(base, row->page)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged copied row lies outside the base anchor"});
        }
        if (row && std::ranges::binary_search(directory_ids, row->page.id)) {
            return page_error(ErrorCode::corruption, "paged copied row aliases the update path");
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
    std::optional<std::uint64_t> previous_count;
    std::optional<std::uint64_t> replacement_count;
};

/// Copy the ancestor and retarget exactly one matching qualified child edge.
Result<PageImage> copy_branch(const Anchor& base, const RowDirectoryView& branch, PageRef destination,
                              std::uint64_t table, DirectoryEdge edge,
                              std::span<const std::uint64_t> directory_ids) {
    std::array<RowDirectoryChild, kMaxRowDirectoryBranchEntries> children;
    bool copied{};
    for (std::size_t ordinal = 0; ordinal < branch.size(); ++ordinal) {
        auto child = *branch.child(ordinal);
        if (!valid_content_ref(base, child.page)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged copied directory child lies outside the base anchor"});
        }
        if (child.page.id == edge.previous.id) {
            if (child.page != edge.previous || child.minimum != edge.minimum || copied) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged row update directory child aliases"});
            }
            if (child.live_rows && child.live_rows != edge.previous_count) {
                return page_error(ErrorCode::corruption, "paged row update child count differs");
            }
            child.live_rows = branch.counted_branch() ? edge.replacement_count : std::nullopt;
            child.page = edge.replacement;
            copied = true;
        } else if (std::ranges::binary_search(directory_ids, child.page.id)) {
            return page_error(ErrorCode::corruption, "paged copied directory child aliases the update path");
        }
        children[ordinal] = child;
    }
    if (!copied) {
        return std::unexpected(Error{ErrorCode::corruption, "paged row update directory child is missing"});
    }
    return encode_row_directory_branch(destination, base.identity, table, branch.height(),
                                       std::span(children).first(branch.size()), branch.counted_branch());
}

/// Verify the row revision and copy the path for the selected successor location.
template <bool Erase>
[[nodiscard]] Result<RowUpdatePlan>
plan_row_change(const Anchor& base, PageRef directory, std::uint64_t table, std::uint64_t schema_version,
                std::uint64_t row_id, std::uint64_t expected_version,
                std::span<const std::byte> canonical_record, std::span<const PageRef> destinations,
                const RowUpdatePageReader& reader, std::optional<SegmentRowLocation> expected_segment) try {
    constexpr std::size_t record_frames = Erase ? 0 : 1;
    if (!valid_anchor(base) || base.generation == 0 || table == 0 || schema_version == 0 || row_id == 0 ||
        expected_version == 0 || expected_version > base.generation || (!Erase && canonical_record.empty()) ||
        !reader || (expected_segment && expected_segment->segment == 0) ||
        (!directory.is_null() && !valid_content_ref(base, directory))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, Erase ? "invalid paged row erasure input"
                                                                        : "invalid paged row update input"});
    }
    if (base.generation == std::numeric_limits<std::uint64_t>::max() ||
        canonical_record.size() > kMaxInlineRowBytes || destinations.size() < 1 + record_frames ||
        destinations.size() > kMaxRowDirectoryEraseImages + record_frames) {
        return std::unexpected(
            Error{ErrorCode::limit, Erase ? "paged row erasure exceeds generation or frame bounds"
                                          : "paged row update exceeds generation or frame bounds"});
    }
    if (directory.is_null()) {
        return std::unexpected(Error{ErrorCode::conflict, "paged row update has no existing row"});
    }
    const auto generation = base.generation + 1;
    auto previous_id = base.high_water;
    for (const auto destination : destinations) {
        if (!valid_tail_ref(destination, previous_id, generation)) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid paged row update destination"});
        }
        previous_id = destination.id;
    }
    auto read_base = [&](PageRef ref, PageKind kind, std::span<std::byte> output) -> Result<void> {
        if (!valid_content_ref(base, ref)) {
            return std::unexpected(Error{ErrorCode::corruption, "paged row update read is outside the base"});
        }
        return reader(ref, kind, output);
    };

    PageImage scratch;
    RowUpdatePlan plan{};
    std::array<std::uint64_t, kMaxRowDirectoryEraseImages> minima;
    std::array<std::uint64_t, kMaxRowDirectoryEraseImages> path_ids;
    auto current = directory;
    std::optional<std::uint8_t> expected_height;
    std::optional<std::uint64_t> lower;
    std::optional<std::uint64_t> upper;
    std::optional<std::uint64_t> old_count;
    std::optional<std::uint64_t> new_count;
    for (std::size_t depth = 0; depth <= kMaxRowDirectoryHeight; ++depth) {
        if (auto read = read_base(current, PageKind::row_directory, scratch); !read) {
            return std::unexpected(std::move(read.error()));
        }
        auto node = RowDirectoryView::open(scratch, current, base.identity, table);
        if (!node) {
            return std::unexpected(std::move(node.error()));
        }
        if ((expected_height && node->height() != *expected_height) || (lower && node->minimum() != *lower) ||
            (upper && node->maximum_fence() >= *upper)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged row update directory edge does not match"});
        }
        if (depth == 0) {
            const auto required = static_cast<std::size_t>(node->height()) + 1 + record_frames;
            if (destinations.size() < required || (!Erase && destinations.size() != required)) {
                const auto code =
                    destinations.size() < required ? ErrorCode::limit : ErrorCode::invalid_argument;
                return std::unexpected(
                    Error{code, Erase ? "paged row erasure destination count does not match height"
                                      : "paged row update destination count does not match height"});
            }
            destinations = destinations.first(required);
            plan.images.reserve(required);
            plan.displaced_directory.reserve(required - record_frames);
            if constexpr (!Erase) {
                plan.images.emplace_back();
            }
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
        old_count = node->live_rows();
        if (!old_count || *old_count == 0) {
            return page_error(ErrorCode::corruption, "paged row update leaf count differs");
        }
        new_count = *old_count - static_cast<std::uint64_t>(Erase);
        if (expected_segment) {
            const auto* observed = std::get_if<SegmentRowLocation>(&prior->location);
            if (!observed || *observed != *expected_segment) {
                return page_error(ErrorCode::conflict, "paged row update segment location no longer matches");
            }
        } else if (!std::holds_alternative<RowRecordLocation>(prior->location)) {
            return std::unexpected(Error{ErrorCode::unsupported, "paged row update requires a row page"});
        }
        if constexpr (Erase) {
            // The new leaf's private frame can hold the old record witness until encoding.
            plan.images.emplace_back();
        }
        auto& row_image = plan.images[Erase ? depth : 0];
        if (!expected_segment) {
            if (auto witness =
                    resolve_row_record(*prior, base.identity, table, schema_version, row_image, read_base);
                !witness) {
                return std::unexpected(std::move(witness.error()));
            }
        }

        plan.previous = *prior;
        if constexpr (Erase) {
            plan.replacement = {row_id, generation, RowTombstone{}};
        } else {
            plan.replacement = {row_id, generation, RowRecordLocation{destinations.front(), 1}};
            const RowRecordImage record{row_id, generation, canonical_record};
            auto encoded_row = encode_row_page(destinations.front(), base.identity, table, schema_version,
                                               std::span(&record, 1));
            if (!encoded_row) {
                return std::unexpected(std::move(encoded_row.error()));
            }
            row_image = std::move(*encoded_row);
        }
        // Every copied link is checked against the entire routed path by physical ID.
        const auto directory_ids = std::span{path_ids}.first(plan.displaced_directory.size());
        std::ranges::transform(plan.displaced_directory, directory_ids.begin(), &PageRef::id);
        std::ranges::sort(directory_ids);
        auto leaf = copy_leaf(base, *node, destinations[depth + record_frames], table, plan.replacement,
                              directory_ids);
        if (!leaf) {
            return std::unexpected(std::move(leaf.error()));
        }
        if constexpr (Erase) {
            row_image = std::move(*leaf);
        } else {
            plan.images.push_back(std::move(*leaf));
        }
        break;
    }
    if (plan.images.size() != destinations.size()) {
        return std::unexpected(Error{ErrorCode::corruption, "paged row update directory height exceeded"});
    }

    const auto directory_ids = std::span{path_ids}.first(plan.displaced_directory.size());
    for (auto depth = plan.displaced_directory.size() - 1; depth != 0; --depth) {
        const auto frame = depth - 1 + record_frames;
        auto& image = plan.images[frame];
        auto branch =
            RowDirectoryView::open(image, plan.displaced_directory[depth - 1], base.identity, table);
        if (!branch) {
            return std::unexpected(std::move(branch.error()));
        }
        const DirectoryEdge edge{minima[depth], plan.displaced_directory[depth],
                                 destinations[depth + record_frames], old_count, new_count};
        auto updated = copy_branch(base, *branch, destinations[frame], table, edge, directory_ids);
        if (!updated) {
            return std::unexpected(std::move(updated.error()));
        }
        old_count = branch->live_rows();
        if (old_count && Erase && *old_count == 0) {
            return page_error(ErrorCode::corruption, "paged row erasure branch count differs");
        }
        new_count = old_count ? std::optional{*old_count - static_cast<std::uint64_t>(Erase)} : std::nullopt;
        image = std::move(*updated);
    }
    plan.directory_root = destinations[record_frames];
    return plan;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace

/// Verify the row revision and stage its replacement record and copied directory path.
Result<RowUpdatePlan>
plan_row_update(const Anchor& base, PageRef directory, std::uint64_t table, std::uint64_t schema_version,
                std::uint64_t row_id, std::uint64_t expected_version,
                std::span<const std::byte> canonical_record, std::span<const PageRef> destinations,
                const RowUpdatePageReader& reader, std::optional<SegmentRowLocation> expected_segment) {
    return plan_row_change<false>(base, directory, table, schema_version, row_id, expected_version,
                                  canonical_record, destinations, reader, expected_segment);
}

/// Verify the row revision and stage its successor tombstone and copied directory path.
Result<RowUpdatePlan> plan_row_erase(const Anchor& base, PageRef directory, std::uint64_t table,
                                     std::uint64_t schema_version, std::uint64_t row_id,
                                     std::uint64_t expected_version, std::span<const PageRef> destinations,
                                     const RowUpdatePageReader& reader) {
    return plan_row_change<true>(base, directory, table, schema_version, row_id, expected_version, {},
                                 destinations, reader, std::nullopt);
}

} // namespace glifistore::storage::paged
