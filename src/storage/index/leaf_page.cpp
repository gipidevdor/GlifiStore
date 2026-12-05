// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/index/leaf_page.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/snapshot_checksum.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstring>
#include <limits>
#include <type_traits>

namespace glifistore::storage::detail {

namespace {

constexpr std::array kLeafTag{std::byte{'G'}, std::byte{'S'}, std::byte{'L'}, std::byte{'1'}};
constexpr std::size_t kCountOffset = 4;
constexpr std::size_t kStartOffset = 6;
constexpr std::size_t kNextOffset = 8;
constexpr std::size_t kSlotBytes = sizeof(std::uint16_t);
constexpr std::size_t kCellHeaderBytes = sizeof(std::uint16_t) + sizeof(std::uint64_t);

static_assert(kMaxIndexPageBytes <= std::numeric_limits<std::uint16_t>::max());
static_assert(kIndexLeafEntryOverhead == kSlotBytes + kCellHeaderBytes);

/// Decode an admitted fixed-width leaf field in little-endian order.
template <core::UnsignedInteger T> [[nodiscard]] T number_at(IndexKey page, std::size_t offset) noexcept {
    return core::read_le<T>(page.subspan(offset).first<sizeof(T)>());
}

/// Encode a leaf field at the checked offset.
template <core::UnsignedInteger T>
void put_number(std::span<std::byte> page, std::size_t offset, T value) noexcept {
    core::write_le<T>(page.subspan(offset).first<sizeof(T)>(), value);
}

/// Narrow a bounded page coordinate to its canonical directory width.
void put_offset(std::span<std::byte> page, std::size_t at, std::size_t offset) noexcept {
    assert(offset <= kMaxIndexPageBytes);
    put_number(page, at, static_cast<std::uint16_t>(offset));
}

/// Locate the end of the fixed-width slot prefix.
[[nodiscard]] constexpr std::size_t directory_end(std::size_t slots) noexcept {
    return kIndexPageHeaderBytes + slots * kSlotBytes;
}

/// Read the packed entry offset from an admitted slot.
[[nodiscard]] std::size_t cell_start(IndexKey page, std::size_t index) noexcept {
    return number_at<std::uint16_t>(page, directory_end(index));
}

/// Decode the record ID and borrow the key bytes behind its header.
[[nodiscard]] IndexLeafEntry read_cell(IndexKey page, std::size_t start) noexcept {
    const auto length = number_at<std::uint16_t>(page, start);
    const auto record = number_at<std::uint64_t>(page, start + sizeof(length));
    return {page.subspan(start + kCellHeaderBytes, length), record};
}

/// Charge the packed cell header and key length.
[[nodiscard]] std::size_t cell_bytes(IndexLeafEntry entry) noexcept {
    return kCellHeaderBytes + entry.key.size();
}

/// Write the key length and record ID before copying the admitted key bytes.
void write_cell(std::span<std::byte> page, std::size_t start, IndexLeafEntry entry) noexcept {
    put_offset(page, start, entry.key.size());
    put_number(page, start + sizeof(std::uint16_t), entry.record_id);
    std::ranges::copy(entry.key, page.subspan(start + kCellHeaderBytes).begin());
}

/// Emit the leaf signature, directory extent and successor link.
void write_header(std::span<std::byte> page, std::size_t count, std::size_t start, PageId next) noexcept {
    std::ranges::copy(kLeafTag, page.begin());
    put_offset(page, kCountOffset, count);
    put_offset(page, kStartOffset, start);
    put_number(page, kNextOffset, next);
}

/// Reject empty keys, zero record IDs, oversize keys and aliases before writes.
[[nodiscard]] Result<void> admit_entry(IndexKey page, IndexLeafEntry entry) {
    if (entry.key.empty() || entry.record_id == 0 || index_page_spans_overlap(page, entry.key)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index leaf entry"});
    }
    if (entry.key.size() > max_index_key_bytes(page.size())) {
        return std::unexpected(Error{ErrorCode::limit, "index leaf key exceeds page limit"});
    }
    return {};
}

/// Require distinct equal-sized pages and a nonzero right sibling reference.
[[nodiscard]] Result<void> admit_pair(IndexKey left, IndexKey right, PageId right_id) {
    if (!index_page_extent(left.size()) || left.size() != right.size() || right_id == 0 ||
        index_page_spans_overlap(left, right)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index leaf page pair"});
    }
    return {};
}

template <typename Access>
concept LeafEntries = std::regular_invocable<const Access&, std::size_t> &&
                      std::same_as<std::invoke_result_t<const Access&, std::size_t>, IndexLeafEntry>;

/// Scan feasible partitions and choose the least difference in packed bytes.
template <LeafEntries Access>
[[nodiscard]] std::optional<std::size_t> choose_cut(std::size_t count, std::size_t total,
                                                    std::size_t capacity, const Access& entry_at) noexcept {
    std::optional<std::size_t> best;
    auto best_difference = std::numeric_limits<std::size_t>::max();
    std::size_t prefix = 0;
    for (std::size_t cut = 1; cut < count; ++cut) {
        prefix += kIndexLeafEntryOverhead + entry_at(cut - 1).key.size();
        const auto suffix = total - prefix;
        if (prefix <= capacity && suffix <= capacity) {
            const auto difference = std::max(prefix, suffix) - std::min(prefix, suffix);
            if (difference < best_difference) {
                best = cut;
                best_difference = difference;
            }
        }
    }
    return best;
}

/// Write cells from the page end backward while preserving sorted slot order.
template <LeafEntries Access>
void write_entries(std::span<std::byte> page, std::size_t first, std::size_t last, PageId next,
                   const Access& entry_at) noexcept {
    std::ranges::fill(page, std::byte{});
    auto start = page.size();
    for (auto remaining = last; remaining > first; --remaining) {
        const auto index = remaining - 1;
        const auto entry = entry_at(index);
        start -= cell_bytes(entry);
        put_offset(page, directory_end(index - first), start);
        write_cell(page, start, entry);
    }
    write_header(page, last - first, start, next);
}

/// Prepare both private leaf images before replacing bytes in either page.
template <LeafEntries Access>
void apply_pair(std::span<std::byte> left, std::span<std::byte> right, std::size_t count, std::size_t cut,
                PageId left_next, PageId right_next, const Access& entry_at) noexcept {
    std::array<std::byte, kMaxIndexPageBytes> left_storage;
    std::array<std::byte, kMaxIndexPageBytes> right_storage;
    const auto left_image = std::span{left_storage}.first(left.size());
    const auto right_image = std::span{right_storage}.first(right.size());
    write_entries(left_image, 0, cut, left_next, entry_at);
    write_entries(right_image, cut, count, right_next, entry_at);
    std::ranges::copy(left_image, left.begin());
    std::ranges::copy(right_image, right.begin());
}

} // namespace

/// Check leaf geometry, key order and canonical packing before lending a view.
Result<IndexLeafView> IndexLeafView::open(IndexKey page) {
    if (!index_page_extent(page.size())) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index leaf page extent"});
    }
    if (!std::ranges::equal(page.first(kLeafTag.size()), kLeafTag)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid index leaf tag"});
    }
    const std::size_t count = number_at<std::uint16_t>(page, kCountOffset);
    const std::size_t start = number_at<std::uint16_t>(page, kStartOffset);
    const auto slots_end = directory_end(count);
    if (slots_end > start || start > page.size()) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid index leaf extent"});
    }
    if (!padding_is_zero(page.subspan(slots_end, start - slots_end))) {
        return std::unexpected(Error{ErrorCode::corruption, "nonzero index leaf free space", slots_end});
    }

    const auto max_key = max_index_key_bytes(page.size());
    auto cursor = start;
    IndexKey previous;
    for (std::size_t index = 0; index < count; ++index) {
        if (cell_start(page, index) != cursor || page.size() - cursor < kCellHeaderBytes) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid index leaf cell offset", cursor});
        }
        const auto length = number_at<std::uint16_t>(page, cursor);
        if (length == 0 || length > max_key || length > page.size() - cursor - kCellHeaderBytes) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid index leaf key length", cursor});
        }
        const auto entry = read_cell(page, cursor);
        if (entry.record_id == 0 || (!previous.empty() && compare_index_keys(previous, entry.key) >= 0)) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid index leaf key or record", cursor});
        }
        previous = entry.key;
        cursor += cell_bytes(entry);
    }
    if (cursor != page.size()) {
        return std::unexpected(Error{ErrorCode::corruption, "trailing index leaf bytes", cursor});
    }
    return IndexLeafView{page, count, start, number_at<PageId>(page, kNextOffset)};
}

/// Count occupied bytes on both sides of the canonical free gap.
std::size_t IndexLeafView::used_bytes() const noexcept {
    return count_ * kSlotBytes + (page_.size() - start_);
}

/// Borrow the entry behind the selected admitted slot.
IndexLeafEntry IndexLeafView::operator[](std::size_t index) const noexcept {
    assert(index < size());
    return read_cell(page_, cell_start(page_, index));
}

/// Binary-search the first key that is not less than the probe.
std::size_t IndexLeafView::lower_bound(IndexKey key) const noexcept {
    return partition_ordinal(
        size(), [&](std::size_t ordinal) { return compare_index_keys((*this)[ordinal].key, key) < 0; });
}

/// Check equality at the lower bound before returning its record ID.
std::optional<std::uint64_t> IndexLeafView::find(IndexKey key) const noexcept {
    const auto index = lower_bound(key);
    if (index == size()) {
        return std::nullopt;
    }
    const auto entry = (*this)[index];
    auto record = std::optional{entry.record_id};
    if (compare_index_keys(entry.key, key) != 0) {
        record.reset();
    }
    return record;
}

/// Initialize a canonical empty leaf with the supplied sibling link.
Result<void> initialize_index_leaf(std::span<std::byte> page, PageId next_page) {
    if (!index_page_extent(page.size())) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index leaf page extent"});
    }
    std::ranges::fill(page, std::byte{});
    write_header(page, 0, page.size(), next_page);
    return {};
}

/// Plan the leaf before touching the destination, then emit each cell and slot once.
Result<void> encode_ordered_index_leaf(std::span<std::byte> page, std::span<const IndexLeafEntry> entries,
                                       PageId next_page) {
    if (!index_page_extent(page.size()) || index_page_spans_overlap(page, std::as_bytes(entries))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid ordered index leaf destination"});
    }
    auto remaining = page.size() - kIndexPageHeaderBytes;
    IndexKey previous;
    for (const auto& entry : entries) {
        if (auto admitted = admit_entry(page, entry); !admitted) {
            return admitted;
        }
        if (!previous.empty() && compare_index_keys(previous, entry.key) >= 0) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "index leaf keys are not ordered"});
        }
        const auto required = kIndexLeafEntryOverhead + entry.key.size();
        if (required > remaining) {
            return std::unexpected(Error{ErrorCode::limit, "index leaf has insufficient space"});
        }
        remaining -= required;
        previous = entry.key;
    }
    write_entries(page, 0, entries.size(), next_page,
                  [entries](std::size_t index) { return entries[index]; });
    return {};
}

/// Check uniqueness and capacity, then shift the packed region and directory.
Result<void> insert_index_leaf(std::span<std::byte> page, IndexLeafEntry entry) {
    const auto view = IndexLeafView::open(page);
    if (!view) {
        return std::unexpected(view.error());
    }
    if (auto admitted = admit_entry(page, entry); !admitted) {
        return admitted;
    }
    const auto index = view->lower_bound(entry.key);
    const auto count = view->size();
    if (index < count && compare_index_keys((*view)[index].key, entry.key) == 0) {
        return std::unexpected(Error{ErrorCode::constraint, "duplicate index leaf key"});
    }
    const auto start = std::size_t{number_at<std::uint16_t>(page, kStartOffset)};
    const auto required = cell_bytes(entry);
    if (required + kSlotBytes > start - directory_end(count)) {
        return std::unexpected(Error{ErrorCode::limit, "index leaf has insufficient space"});
    }

    const auto position = index == count ? page.size() : cell_start(page, index);
    const auto insertion_slot = directory_end(index);
    std::memmove(page.data() + start - required, page.data() + start, position - start);
    std::memmove(page.data() + insertion_slot + kSlotBytes, page.data() + insertion_slot,
                 (count - index) * kSlotBytes);
    for (std::size_t slot = 0; slot < index; ++slot) {
        put_offset(page, directory_end(slot), cell_start(page, slot) - required);
    }
    put_offset(page, insertion_slot, position - required);
    write_cell(page, position - required, entry);
    put_offset(page, kStartOffset, start - required);
    put_offset(page, kCountOffset, count + 1);
    return {};
}

/// Remove a matching key and close its slot and payload gaps.
Result<bool> erase_index_leaf(std::span<std::byte> page, IndexKey key) {
    const auto view = IndexLeafView::open(page);
    if (!view) {
        return std::unexpected(view.error());
    }
    const auto index = view->lower_bound(key);
    const auto count = view->size();
    if (index == count || compare_index_keys((*view)[index].key, key) != 0) {
        return false;
    }

    const auto start = std::size_t{number_at<std::uint16_t>(page, kStartOffset)};
    const auto position = cell_start(page, index);
    const auto removed = cell_bytes((*view)[index]);
    const auto old_slot = directory_end(index);
    std::memmove(page.data() + start + removed, page.data() + start, position - start);
    std::memmove(page.data() + old_slot, page.data() + old_slot + kSlotBytes,
                 (count - index - 1) * kSlotBytes);
    for (std::size_t slot = 0; slot < index; ++slot) {
        put_offset(page, directory_end(slot), cell_start(page, slot) + removed);
    }
    const auto free_start = directory_end(count - 1);
    const auto new_start = start + removed;
    std::ranges::fill(page.subspan(free_start, new_start - free_start), std::byte{});
    put_offset(page, kStartOffset, new_start);
    put_offset(page, kCountOffset, count - 1);
    return true;
}

/// Insert into the ordered stream and balance the resulting two leaf images.
Result<void> insert_split_index_leaf(std::span<std::byte> left, std::span<std::byte> right, PageId right_id,
                                     IndexLeafEntry entry) {
    if (auto admitted = admit_pair(left, right, right_id); !admitted) {
        return admitted;
    }
    const auto view = IndexLeafView::open(left);
    if (!view) {
        return std::unexpected(view.error());
    }
    if (right_id == view->next_page() || index_page_spans_overlap(right, entry.key)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index leaf split destination"});
    }
    if (auto admitted = admit_entry(left, entry); !admitted) {
        return admitted;
    }
    const auto index = view->lower_bound(entry.key);
    if (index < view->size() && compare_index_keys((*view)[index].key, entry.key) == 0) {
        return std::unexpected(Error{ErrorCode::constraint, "duplicate index leaf key"});
    }

    const auto entry_at = [&](std::size_t ordinal) noexcept -> IndexLeafEntry {
        if (ordinal == index) {
            return entry;
        }
        return (*view)[ordinal - (ordinal > index ? 1 : 0)];
    };
    const auto count = view->size() + 1;
    const auto total = view->used_bytes() + kIndexLeafEntryOverhead + entry.key.size();
    const auto cut = choose_cut(count, total, left.size() - kIndexPageHeaderBytes, entry_at);
    if (!cut) {
        return std::unexpected(Error{ErrorCode::limit, "cannot split index leaf into two nonempty pages"});
    }
    apply_pair(left, right, count, *cut, right_id, view->next_page(), entry_at);
    return {};
}

/// Balance two adjacent sorted leaves while keeping the original rightmost link.
Result<IndexLeafBalance> rebalance_index_leaves(std::span<std::byte> left, std::span<std::byte> right,
                                                PageId right_id) {
    if (const auto admitted = admit_pair(left, right, right_id); !admitted) {
        return std::unexpected(admitted.error());
    }
    const auto first = IndexLeafView::open(left);
    if (!first) {
        return std::unexpected(first.error());
    }
    const auto second = IndexLeafView::open(right);
    if (!second) {
        return std::unexpected(second.error());
    }
    if (first->next_page() != right_id || second->next_page() == right_id) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "index leaf pages are not adjacent"});
    }
    if (first->size() != 0 && second->size() != 0 &&
        compare_index_keys((*first)[first->size() - 1].key, (*second)[0].key) >= 0) {
        return std::unexpected(Error{ErrorCode::corruption, "index leaf ranges overlap or are out of order"});
    }

    const auto count = first->size() + second->size();
    const auto total = first->used_bytes() + second->used_bytes();
    const auto capacity = left.size() - kIndexPageHeaderBytes;
    const auto entry_at = [&](std::size_t ordinal) noexcept {
        return ordinal < first->size() ? (*first)[ordinal] : (*second)[ordinal - first->size()];
    };
    if (total <= capacity) {
        apply_pair(left, right, count, count, second->next_page(), 0, entry_at);
        return IndexLeafBalance::merged;
    }
    const auto cut = choose_cut(count, total, capacity, entry_at);
    assert(cut); // The original two valid nonempty leaves give a feasible cut.
    apply_pair(left, right, count, *cut, right_id, second->next_page(), entry_at);
    return IndexLeafBalance::redistributed;
}

} // namespace glifistore::storage::detail
