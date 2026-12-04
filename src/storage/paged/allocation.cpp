// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/allocation.hpp"

#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <limits>
#include <new>

namespace glifistore::storage::paged {
namespace {

constexpr std::size_t kLeafHeader = 8;
constexpr std::size_t kRangeWidth = 16;
constexpr std::size_t kRetiredWidth = 24;
constexpr std::size_t kMaxRanges = (kPagePayloadBytes - kLeafHeader) / kRangeWidth;
constexpr std::size_t kMaxRetired = (kPagePayloadBytes - kLeafHeader) / kRetiredWidth;
constexpr std::uint16_t kLeafVersion = 1;

/// Decode a little-endian allocation field from an admitted offset.
template <core::UnsignedInteger T>
[[nodiscard]] T load(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return core::read_le<T>(std::span<const std::byte, sizeof(T)>{bytes.data() + offset, sizeof(T)});
}

/// Write a fixed-width field into a checked ledger slot.
template <core::UnsignedInteger T>
void store(std::span<std::byte> bytes, std::size_t offset, T value) noexcept {
    core::write_le<T>(std::span<std::byte, sizeof(T)>{bytes.data() + offset, sizeof(T)}, value);
}

/// Check a reference against the owner's high-water mark, generation and identity.
[[nodiscard]] bool in_scope(const Anchor& anchor, PageRef ref) noexcept {
    return anchor.high_water <= kMaxPageId && ref.id != 0 && ref.id <= anchor.high_water && ref.birth != 0 &&
           ref.birth <= anchor.generation && (anchor.identity.low != 0 || anchor.identity.high != 0);
}

/// Require nonempty, ordered, nonadjacent reusable ranges within the admitted extent.
[[nodiscard]] bool valid_ranges(std::span<const ReusableRange> ranges, std::uint64_t high_water) noexcept {
    std::uint64_t previous_last = 0;
    for (const auto& range : ranges) {
        if (range.first == 0 || range.last < range.first || range.last > high_water ||
            (previous_last != 0 && range.first <= previous_last + 1)) {
            return false;
        }
        previous_last = range.last;
    }
    return true;
}

/// Require ordered retired entries with bounded lifetimes and no leaf self-reference.
[[nodiscard]] bool valid_retirement(std::span<const RetiredPage> entries, std::uint64_t high_water,
                                    PageRef leaf) noexcept {
    std::uint64_t previous = 0;
    for (const auto& entry : entries) {
        if (entry.ref.id <= previous || entry.ref.id > high_water || entry.ref.id == leaf.id ||
            entry.ref.birth == 0 || entry.ref.birth >= entry.retired || entry.retired > leaf.birth) {
            return false;
        }
        previous = entry.ref.id;
    }
    return true;
}

/// Write the version and entry count into the canonical ledger prefix.
void write_leaf_header(std::span<std::byte> body, std::size_t entries) noexcept {
    store(body, 0, kLeafVersion);
    store(body, 4, static_cast<std::uint16_t>(entries));
}

/// Decode a ledger page and bound its slot count against the exact payload.
[[nodiscard]] Result<std::span<const std::byte>> read_leaf(const Anchor& anchor, PageRef ref,
                                                           std::span<const std::byte> image, PageKind kind,
                                                           std::size_t width, std::size_t max_entries) {
    const auto header = decode_page(image);
    if (!header) {
        return std::unexpected(header.error());
    }
    if (!in_scope(anchor, ref) || header->kind != kind || header->ref != ref ||
        header->identity != anchor.identity || header->payload_size < kLeafHeader) {
        return std::unexpected(Error{ErrorCode::corruption, "paged allocation leaf binding mismatch"});
    }
    const auto body = image.subspan(kPageHeaderBytes, header->payload_size);
    const auto count = load<std::uint16_t>(body, 4);
    if (load<std::uint16_t>(body, 0) != kLeafVersion || load<std::uint16_t>(body, 2) != 0 ||
        load<std::uint16_t>(body, 6) != 0 || count == 0 || count > max_entries ||
        body.size() != kLeafHeader + count * width) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged allocation leaf body"});
    }
    return body.subspan(kLeafHeader);
}

/// Binary-search the first reusable range whose upper endpoint could contain the page.
[[nodiscard]] bool contains(std::span<const ReusableRange> ranges, std::uint64_t id) noexcept {
    const auto entry = std::ranges::lower_bound(ranges, id, {}, &ReusableRange::last);
    return entry != ranges.end() && entry->first <= id;
}

// Callers visit ascending ids, so each discarded interval is behind every later query.
[[nodiscard]] bool contains_and_advance(std::span<const ReusableRange>& ranges, std::uint64_t id) noexcept {
    while (!ranges.empty() && ranges.front().last < id) {
        ranges = ranges.subspan(1);
    }
    return !ranges.empty() && ranges.front().first <= id;
}

/// Check reusable ranges, credits, retired pages and reserved roots for intersections.
[[nodiscard]] bool disjoint(const Anchor& base, const RootSet& roots, std::span<const ReusableRange> reusable,
                            std::span<const RetiredPage> retirement) noexcept {
    const auto credits = std::span(roots.credits).first(roots.credit_count);
    const std::array fixed{base.root.id, roots.catalog.id, roots.reusable.id, roots.retirement.id};
    if (std::ranges::any_of(fixed, [&](auto id) { return contains(reusable, id); })) {
        return false;
    }
    auto credit_ranges = reusable;
    for (const auto id : credits) {
        if (contains_and_advance(credit_ranges, id)) {
            return false;
        }
    }
    auto credit = credits.begin();
    for (const auto& entry : retirement) {
        const auto id = entry.ref.id;
        while (credit != credits.end() && *credit < id) {
            ++credit;
        }
        if (contains_and_advance(reusable, id) || (credit != credits.end() && *credit == id) ||
            std::ranges::find(fixed, id) != fixed.end()) {
            return false;
        }
    }
    return true;
}

/// Validate the base and the independent ledgers before admitting their joint partition.
[[nodiscard]] bool valid_partition(const Anchor& base, const RootSet& roots,
                                   std::span<const ReusableRange> reusable,
                                   std::span<const RetiredPage> retirement) {
    if (reusable.size() > kMaxRanges || retirement.size() > kMaxRetired ||
        reusable.empty() != roots.reusable.is_null() || retirement.empty() != roots.retirement.is_null()) {
        return false;
    }
    const bool valid_base = base.generation != 0 ? encode_root_set(base, roots).has_value()
                                                 : encode_anchor(base).has_value() && roots.generation == 0 &&
                                                       roots.high_water == 0 && roots.catalog.is_null() &&
                                                       roots.credit_count == 0;
    return valid_base && valid_ranges(reusable, base.high_water) &&
           valid_retirement(retirement, base.high_water, roots.retirement) &&
           disjoint(base, roots, reusable, retirement);
}

/// Coalesce the next adjacent range or append a new disjoint range.
void merge_range(std::vector<ReusableRange>& result, ReusableRange range) {
    if (!result.empty() && result.back().last + 1 == range.first) {
        result.back().last = range.last;
    } else {
        result.push_back(range);
    }
}

} // namespace

/// Encode the sorted reusable intervals with owner and extent checks.
[[nodiscard]] Result<PageImage> encode_reusable_leaf(const Anchor& anchor, PageRef ref,
                                                     std::span<const ReusableRange> ranges) {
    if (ranges.size() > kMaxRanges) {
        return std::unexpected(Error{ErrorCode::limit, "paged reusable leaf exceeds page capacity"});
    }
    if (!in_scope(anchor, ref) || ranges.empty() || !valid_ranges(ranges, anchor.high_water) ||
        contains(ranges, ref.id)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged reusable ranges"});
    }
    std::array<std::byte, kPagePayloadBytes> body;
    std::ranges::fill(std::span(body).first(kLeafHeader), std::byte{});
    write_leaf_header(body, ranges.size());
    std::size_t offset = kLeafHeader;
    for (const auto& range : ranges) {
        store(body, offset, range.first);
        store(body, offset + 8, range.last);
        offset += kRangeWidth;
    }
    return encode_page(PageKind::reusable, ref, anchor.identity, std::span(body).first(offset));
}

/// Read exact reusable slots and reject noncanonical range geometry.
[[nodiscard]] Result<std::vector<ReusableRange>> decode_reusable_leaf(const Anchor& anchor, PageRef ref,
                                                                      std::span<const std::byte> image) try {
    const auto records = read_leaf(anchor, ref, image, PageKind::reusable, kRangeWidth, kMaxRanges);
    if (!records) {
        return std::unexpected(records.error());
    }
    std::vector<ReusableRange> ranges;
    ranges.reserve(records->size() / kRangeWidth);
    for (std::size_t offset = 0; offset < records->size(); offset += kRangeWidth) {
        ranges.push_back({load<std::uint64_t>(*records, offset), load<std::uint64_t>(*records, offset + 8)});
    }
    if (!valid_ranges(ranges, anchor.high_water) || contains(ranges, ref.id)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged reusable ranges"});
    }
    return ranges;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory for paged reusable ranges"});
}

/// Encode a generation-stamped leaf of canonical retirement entries.
[[nodiscard]] Result<PageImage> encode_retirement_leaf(const Anchor& anchor, PageRef ref,
                                                       std::span<const RetiredPage> entries) {
    if (entries.size() > kMaxRetired) {
        return std::unexpected(Error{ErrorCode::limit, "paged retirement leaf exceeds page capacity"});
    }
    if (!in_scope(anchor, ref) || entries.empty() || !valid_retirement(entries, anchor.high_water, ref)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged retirement entries"});
    }
    std::array<std::byte, kPagePayloadBytes> body;
    std::ranges::fill(std::span(body).first(kLeafHeader), std::byte{});
    write_leaf_header(body, entries.size());
    std::size_t offset = kLeafHeader;
    for (const auto& entry : entries) {
        store(body, offset, entry.ref.id);
        store(body, offset + 8, entry.ref.birth);
        store(body, offset + 16, entry.retired);
        offset += kRetiredWidth;
    }
    return encode_page(PageKind::retirement, ref, anchor.identity, std::span(body).first(offset));
}

/// Decode retirement entries before validating their order and epoch bounds.
[[nodiscard]] Result<std::vector<RetiredPage>> decode_retirement_leaf(const Anchor& anchor, PageRef ref,
                                                                      std::span<const std::byte> image) try {
    const auto records = read_leaf(anchor, ref, image, PageKind::retirement, kRetiredWidth, kMaxRetired);
    if (!records) {
        return std::unexpected(records.error());
    }
    std::vector<RetiredPage> entries;
    entries.reserve(records->size() / kRetiredWidth);
    for (std::size_t offset = 0; offset < records->size(); offset += kRetiredWidth) {
        entries.push_back({{load<std::uint64_t>(*records, offset), load<std::uint64_t>(*records, offset + 8)},
                           load<std::uint64_t>(*records, offset + 16)});
    }
    if (!valid_retirement(entries, anchor.high_water, ref)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged retirement entries"});
    }
    return entries;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory for paged retirement entries"});
}

/// Consume credits, reusable ranges and then bounded append space in that order.
[[nodiscard]] Result<AllocationPlan> plan_allocation(const Anchor& base, const RootSet& roots,
                                                     std::span<const ReusableRange> reusable,
                                                     std::span<const RetiredPage> retirement,
                                                     std::uint64_t requested, AllocationBudget budget) try {
    if (requested == 0 || budget.high_water > kMaxPageId || budget.frames > kMaxWalFrames) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged allocation request"});
    }
    if (!valid_partition(base, roots, reusable, retirement)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged allocation partition"});
    }
    if (base.generation == std::numeric_limits<std::uint64_t>::max() || base.high_water > budget.high_water ||
        requested > budget.frames) {
        return std::unexpected(Error{ErrorCode::limit, "paged allocation exceeds generation or file budget"});
    }

    AllocationPlan plan{base.generation + 1, base.high_water, {}, {}, {}};
    auto remaining = requested;
    const auto credits = std::span(roots.credits).first(roots.credit_count);
    const auto consumed_credits =
        static_cast<std::size_t>(std::min<std::uint64_t>(remaining, credits.size()));
    plan.claims.reserve(consumed_credits + reusable.size() + 1);
    for (const auto credit : credits.first(consumed_credits)) {
        plan.claims.push_back({{credit, credit}, ClaimSource::credit});
    }
    remaining -= consumed_credits;
    const auto unused_credits = credits.subspan(consumed_credits);
    plan.remaining_credits.assign(unused_credits.begin(), unused_credits.end());
    plan.remaining_reusable.reserve(reusable.size());
    for (const auto& range : reusable) {
        const auto claimed = std::min(remaining, range.last - range.first + 1);
        const auto split = range.first + claimed;
        if (claimed != 0) {
            plan.claims.push_back({{range.first, split - 1}, ClaimSource::reusable});
            remaining -= claimed;
        }
        if (split <= range.last) {
            plan.remaining_reusable.push_back({split, range.last});
        }
    }
    if (remaining > budget.high_water - plan.high_water) {
        return std::unexpected(Error{ErrorCode::limit, "insufficient paged reusable or tail pages"});
    }
    if (remaining != 0) {
        plan.claims.push_back({{plan.high_water + 1, plan.high_water + remaining}, ClaimSource::tail});
        plan.high_water += remaining;
    }
    return plan;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory for paged allocation plan"});
}

/// Release drained pages at or before the reader, anchor and redo horizon and merge their ranges.
[[nodiscard]] Result<ReclamationPlan> plan_reclamation(const Anchor& base, const RootSet& roots,
                                                       std::span<const ReusableRange> reusable,
                                                       std::span<const RetiredPage> retirement,
                                                       ReuseHorizon horizon, std::span<const PageRef> drained,
                                                       std::size_t page_budget) try {
    const auto reader = horizon.oldest_reader.value_or(base.generation);
    const auto redo = horizon.oldest_redo.value_or(base.generation);
    if (horizon.durable_anchors > base.generation || reader > base.generation || redo > base.generation ||
        drained.size() > retirement.size() || !valid_partition(base, roots, reusable, retirement)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged reclamation inputs"});
    }
    const auto floor = std::min({horizon.durable_anchors, reader, redo});
    std::vector<std::uint64_t> released;
    released.reserve(std::min(page_budget, drained.size()));
    std::uint64_t last = 0;
    auto entry = retirement.begin();
    for (const auto ref : drained) {
        while (entry != retirement.end() && entry->ref.id < ref.id) {
            ++entry;
        }
        if (ref.id <= last || entry == retirement.end() || entry->ref != ref) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid paged retirement drain witness"});
        }
        last = ref.id;
        if (entry->retired <= floor && released.size() < page_budget) {
            released.push_back(ref.id);
        }
    }

    ReclamationPlan result{base.generation, released.size(), {}, {}};
    if (released.empty()) {
        result.reusable.assign(reusable.begin(), reusable.end());
        result.retirement.assign(retirement.begin(), retirement.end());
        return result;
    }
    if (base.generation == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(Error{ErrorCode::limit, "paged reclamation generation exhausted"});
    }
    ++result.generation;
    result.reusable.reserve(reusable.size() + released.size());
    auto range = reusable.begin();
    for (const auto page : released) {
        while (range != reusable.end() && range->first < page) {
            merge_range(result.reusable, *range);
            ++range;
        }
        merge_range(result.reusable, {page, page});
    }
    while (range != reusable.end()) {
        merge_range(result.reusable, *range);
        ++range;
    }
    if (result.reusable.size() > kMaxRanges) {
        return std::unexpected(Error{ErrorCode::limit, "paged reclamation exceeds reusable leaf capacity"});
    }
    result.retirement.reserve(retirement.size() - released.size());
    auto released_id = released.begin();
    for (const auto& pending : retirement) {
        if (released_id != released.end() && *released_id == pending.ref.id) {
            ++released_id;
        } else {
            result.retirement.push_back(pending);
        }
    }
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory for paged reclamation plan"});
}

} // namespace glifistore::storage::paged
