// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/index/branch_page.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/snapshot_checksum.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <utility>

namespace glifistore::storage::detail {
namespace {

constexpr std::array kMagic{std::byte{'G'}, std::byte{'S'}, std::byte{'B'}, std::byte{'1'}};
constexpr std::size_t kCountOffset = 4;
constexpr std::size_t kStartOffset = 6;
constexpr std::size_t kLeftmostOffset = 8;
constexpr std::size_t kSlotBytes = 12;
constexpr std::size_t kSlotLengthOffset = 2;
constexpr std::size_t kSlotChildOffset = 4;

static_assert(32768 <= std::numeric_limits<std::uint16_t>::max());

/// Decode a fixed-width field after branch geometry admission.
template <core::UnsignedInteger Field>
Field read_field(std::span<const std::byte> page, std::size_t offset) noexcept {
    return core::read_le<Field>(page.subspan(offset).first<sizeof(Field)>());
}

/// Encode an admitted branch field in little-endian order.
template <core::UnsignedInteger Field>
void write_field(std::span<std::byte> page, std::size_t offset, Field value) noexcept {
    core::write_le<Field>(page.subspan(offset).first<sizeof(Field)>(), value);
}

/// Locate the fixed directory slot preceding the packed keys.
constexpr std::size_t slot_offset(std::size_t index) noexcept {
    return kIndexPageHeaderBytes + index * kSlotBytes;
}

/// Account for both a separator's directory slot and packed key.
constexpr std::size_t occupied_bytes(const BranchSeparator& separator) noexcept {
    return kSlotBytes + separator.key.size();
}

/// Check count, key order, references and output aliasing before reserving space.
[[nodiscard]] Result<std::size_t> inspect_separators(std::span<const BranchSeparator> separators,
                                                     IndexKey left, IndexKey right) {
    const auto available = left.size() - kIndexPageHeaderBytes;
    const auto maximum_count =
        right.empty() ? available / (kSlotBytes + 1) : 2 * available / (kSlotBytes + 1) + 1;
    if (separators.size() > maximum_count) {
        return std::unexpected(Error{ErrorCode::limit, "too many index branch separators"});
    }

    const auto descriptors = std::as_bytes(separators);
    if (index_page_spans_overlap(left, descriptors) || index_page_spans_overlap(right, descriptors)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "branch descriptors overlap an output"});
    }

    const auto maximum_key = max_index_key_bytes(left.size());
    std::size_t total = 0;
    IndexKey preceding;
    for (const auto& separator : separators) {
        if (separator.key.empty() || separator.key.size() > maximum_key || separator.right_child == 0 ||
            index_page_spans_overlap(left, separator.key) || index_page_spans_overlap(right, separator.key) ||
            (!preceding.empty() && compare_index_keys(preceding, separator.key) >= 0)) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index branch separator"});
        }
        // The descriptor count is bounded by two pages and each key by one quarter of a page.
        total += occupied_bytes(separator);
        preceding = separator.key;
    }
    return total;
}

/// Pack the ordered keys at the end and zero the unused directory gap.
void write_branch(std::span<std::byte> page, PageId leftmost, std::span<const BranchSeparator> separators,
                  std::size_t total) noexcept {
    std::ranges::fill(page, std::byte{});
    std::ranges::copy(kMagic, page.begin());
    auto cursor = page.size() - (total - separators.size() * kSlotBytes);
    write_field(page, kCountOffset, static_cast<std::uint16_t>(separators.size()));
    write_field(page, kStartOffset, static_cast<std::uint16_t>(cursor));
    write_field(page, kLeftmostOffset, leftmost);
    for (std::size_t index = 0; index < separators.size(); ++index) {
        const auto& entry = separators[index];
        const auto slot = slot_offset(index);
        write_field(page, slot, static_cast<std::uint16_t>(cursor));
        write_field(page, slot + kSlotLengthOffset, static_cast<std::uint16_t>(entry.key.size()));
        write_field(page, slot + kSlotChildOffset, entry.right_child);
        std::ranges::copy(entry.key, page.subspan(cursor).begin());
        cursor += entry.key.size();
    }
}

} // namespace

/// Borrow the branch bytes with an admitted count and leftmost reference.
IndexBranchView::IndexBranchView(std::span<const std::byte> page, std::size_t count, PageId leftmost) noexcept
    : page_(page), count_(count), leftmost_(leftmost) {}

/// Validate the header, ordered slots and canonical packing before exposing separators.
Result<IndexBranchView> IndexBranchView::open(std::span<const std::byte> page) {
    if (!index_page_extent(page.size())) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "unsupported index branch page extent"});
    }
    if (!std::ranges::equal(kMagic, page.first(kMagic.size()))) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid index branch tag"});
    }
    const auto count = read_field<std::uint16_t>(page, kCountOffset);
    const auto start = read_field<std::uint16_t>(page, kStartOffset);
    const auto leftmost = read_field<PageId>(page, kLeftmostOffset);
    const auto directory_end = slot_offset(count);
    if (leftmost == 0 || directory_end > start || start > page.size()) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid index branch header"});
    }

    std::size_t cursor = start;
    IndexKey preceding;
    const auto maximum_key = max_index_key_bytes(page.size());
    for (std::size_t index = 0; index < count; ++index) {
        const auto slot = slot_offset(index);
        const auto key_offset = read_field<std::uint16_t>(page, slot);
        const auto key_length = read_field<std::uint16_t>(page, slot + kSlotLengthOffset);
        if (key_offset != cursor || key_length == 0 || key_length > maximum_key ||
            key_length > page.size() - cursor || read_field<PageId>(page, slot + kSlotChildOffset) == 0) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid index branch slot", slot});
        }
        const auto key = page.subspan(cursor, key_length);
        if (!preceding.empty() && compare_index_keys(preceding, key) >= 0) {
            return std::unexpected(
                Error{ErrorCode::corruption, "index branch separators are out of order", slot});
        }
        cursor += key_length;
        preceding = key;
    }
    if (cursor != page.size() || !padding_is_zero(page.subspan(directory_end, start - directory_end))) {
        return std::unexpected(Error{ErrorCode::corruption, "noncanonical index branch packing"});
    }
    return IndexBranchView{page, count, leftmost};
}

/// Return the admitted separator count, excluding the leftmost link.
std::size_t IndexBranchView::size() const noexcept {
    return count_;
}

/// Expose the child used below the first separator.
PageId IndexBranchView::leftmost_child() const noexcept {
    return leftmost_;
}

/// Borrow the packed key and read its paired right-child reference.
BranchSeparator IndexBranchView::operator[](std::size_t index) const noexcept {
    assert(index < count_);
    const auto slot = slot_offset(index);
    return {page_.subspan(read_field<std::uint16_t>(page_, slot),
                          read_field<std::uint16_t>(page_, slot + kSlotLengthOffset)),
            read_field<PageId>(page_, slot + kSlotChildOffset)};
}

/// Binary-search the first greater separator and select the preceding child.
PageId IndexBranchView::child_for(IndexKey key) const noexcept {
    const auto first = partition_ordinal(
        count_, [&](std::size_t ordinal) { return compare_index_keys((*this)[ordinal].key, key) <= 0; });
    return first == 0 ? leftmost_ : (*this)[first - 1].right_child;
}

/// Validate geometry, aliases and total capacity before emitting a branch.
Result<void> build_index_branch(std::span<std::byte> output, PageId leftmost,
                                std::span<const BranchSeparator> separators) {
    if (!index_page_extent(output.size()) || leftmost == 0) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid index branch output or first child"});
    }
    auto total = inspect_separators(separators, output, {});
    if (!total) {
        return std::unexpected(std::move(total.error()));
    }
    if (*total > output.size() - kIndexPageHeaderBytes) {
        return std::unexpected(Error{ErrorCode::limit, "index branch separators exceed the page capacity"});
    }
    write_branch(output, leftmost, separators, *total);
    return {};
}

/// Choose a size-balanced pivot and promote its separator between the two pages.
Result<std::size_t> split_index_branch(std::span<std::byte> left, std::span<std::byte> right, PageId leftmost,
                                       std::span<const BranchSeparator> separators) {
    if (!index_page_extent(left.size()) || right.size() != left.size() || leftmost == 0 ||
        separators.size() < 3 || index_page_spans_overlap(left, right)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid index branch split arguments"});
    }
    auto total = inspect_separators(separators, left, right);
    if (!total) {
        return std::unexpected(std::move(total.error()));
    }
    const auto available = left.size() - kIndexPageHeaderBytes;
    std::size_t promoted = separators.size();
    auto best_difference = available + 1;
    auto best_left = std::size_t{0};
    auto best_right = std::size_t{0};
    auto prefix = occupied_bytes(separators.front());
    for (std::size_t index = 1; index < separators.size() - 1; ++index) {
        const auto current = occupied_bytes(separators[index]);
        const auto suffix = *total - prefix - current;
        const auto difference = prefix < suffix ? suffix - prefix : prefix - suffix;
        if (prefix <= available && suffix <= available && difference < best_difference) {
            promoted = index;
            best_difference = difference;
            best_left = prefix;
            best_right = suffix;
        }
        prefix += current;
    }
    if (promoted == separators.size()) {
        return std::unexpected(Error{ErrorCode::limit, "no representable index branch split"});
    }
    write_branch(left, leftmost, separators.first(promoted), best_left);
    write_branch(right, separators[promoted].right_child, separators.subspan(promoted + 1), best_right);
    return promoted;
}

} // namespace glifistore::storage::detail
