// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"
#include "storage/paged/wire_fields.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <variant>

namespace glifistore::storage::paged {

inline constexpr std::uint8_t kMaxRowDirectoryHeight = 32;
inline constexpr std::size_t kRowDirectoryHeaderBytes = 16;
inline constexpr std::size_t kLegacyRowDirectoryLeafEntryBytes = 48;
inline constexpr std::size_t kRowDirectoryLeafEntryBytes = 33;
inline constexpr std::size_t kRowDirectoryBranchEntryBytes = 24;
inline constexpr std::size_t kCountedRowDirectoryBranchEntryBytes = 32;
inline constexpr std::size_t kRowPageHeaderBytes = 24;
inline constexpr std::size_t kRowPageSlotBytes = 20;
inline constexpr std::size_t kRelativeRowPageHeaderBytes = 32;
inline constexpr std::size_t kRelativeRowPageSlotBytes = 6;
inline constexpr std::size_t kMaxRowPageSlots =
    (kPagePayloadBytes - kRowPageHeaderBytes) / (kRowPageSlotBytes + 1);
inline constexpr std::size_t kMaxRowDirectoryLeafEntries =
    (kPagePayloadBytes - kRowDirectoryHeaderBytes) / kRowDirectoryLeafEntryBytes;
inline constexpr std::size_t kMaxRowDirectoryBranchEntries =
    (kPagePayloadBytes - kRowDirectoryHeaderBytes) / kRowDirectoryBranchEntryBytes;
inline constexpr std::size_t kMaxCountedRowDirectoryBranchEntries =
    (kPagePayloadBytes - kRowDirectoryHeaderBytes) / kCountedRowDirectoryBranchEntryBytes;
inline constexpr std::size_t kMaxInlineRowBytes = kPagePayloadBytes - kRowPageHeaderBytes - kRowPageSlotBytes;

enum class RowPagePacking : std::uint16_t { ordinary, relative_birth };

[[nodiscard]] constexpr std::size_t row_page_header_bytes(RowPagePacking packing) noexcept {
    return packing == RowPagePacking::relative_birth ? kRelativeRowPageHeaderBytes : kRowPageHeaderBytes;
}

[[nodiscard]] constexpr std::size_t row_page_slot_bytes(RowPagePacking packing) noexcept {
    return packing == RowPagePacking::relative_birth ? kRelativeRowPageSlotBytes : kRowPageSlotBytes;
}

struct RowRecordImage {
    std::uint64_t row_id;
    std::uint64_t version;
    std::span<const std::byte> bytes;
};

/// A checked row page. The view and its record spans borrow immutable page bytes.
class RowPageView {
  public:
    [[nodiscard]] static Result<RowPageView> open(std::span<const std::byte> page, PageRef ref,
                                                  Identity identity, std::uint64_t table,
                                                  std::uint64_t schema_version);

    /// Expose the admitted slot count used to bound direct record access.
    [[nodiscard]] std::size_t size() const noexcept {
        return count_;
    }

    /// Strictly increasing relative identities with unit average step must all have unit step.
    [[nodiscard]] bool covers_dense_birth(std::uint16_t first, std::size_t count, std::uint64_t row_id,
                                          std::uint64_t version) const noexcept {
        if (packing_ != RowPagePacking::relative_birth || version != birth_ || first == 0 || first > count_ ||
            count == 0 || count - 1 > count_ - first) {
            return false;
        }
        // Both one-based slots fit the admitted page. Its checked RowIds cannot wrap.
        const auto last = static_cast<std::uint16_t>(first + (count - 1));
        const auto start = record(first);
        const auto end = record(last);
        return start && end && start->row_id == row_id && end->row_id - row_id == count - 1;
    }

    /// Borrow consecutive payloads of exactly one width. Identity and value checks remain separate.
    [[nodiscard]] std::span<const std::byte> uniform_records(std::uint16_t first, std::size_t count,
                                                             std::size_t width) const noexcept {
        if (packing_ != RowPagePacking::relative_birth || first == 0 || first > count_ || count == 0 ||
            count - 1 > count_ - first || width == 0 || width > body_.size() / count) {
            return {};
        }
        using wire_fields::get;
        constexpr auto stride = kRelativeRowPageSlotBytes;
        const auto start = kRelativeRowPageHeaderBytes + (static_cast<std::size_t>(first) - 1) * stride;
        // Opening the page proved that adjacent slots have contiguous, bounded payloads.
        // Equal total extent alone would also admit compensating short and long records.
        for (std::size_t index = 0; index < count; ++index) {
            if (get<std::uint16_t>(body_, start + index * stride + stride - 2) != width) {
                return {};
            }
        }
        return body_.subspan(get<std::uint16_t>(body_, start + stride - 4), count * width);
    }

    /// A slot is one-based and local to this physical incarnation.
    [[nodiscard]] std::optional<RowRecordImage> record(std::uint16_t slot) const noexcept {
        using wire_fields::get;
        if (slot == 0 || slot > count_) {
            return std::nullopt;
        }
        const auto slot_bytes = row_page_slot_bytes(packing_);
        const auto offset =
            row_page_header_bytes(packing_) + (static_cast<std::size_t>(slot) - 1) * slot_bytes;
        const auto bytes = body_.subspan(get<std::uint16_t>(body_, offset + slot_bytes - 4),
                                         get<std::uint16_t>(body_, offset + slot_bytes - 2));
        if (packing_ == RowPagePacking::relative_birth) {
            return RowRecordImage{first_row_ + get<std::uint16_t>(body_, offset), birth_, bytes};
        }
        return RowRecordImage{get<std::uint64_t>(body_, offset), get<std::uint64_t>(body_, offset + 8),
                              bytes};
    }

  private:
    friend class File;

    /// Validate the contents of the exact row body whose envelope has already passed.
    [[nodiscard]] static Result<RowPageView> open_body(std::span<const std::byte> body, PageRef ref,
                                                       std::uint64_t table, std::uint64_t schema_version);

    /// Keep the validated row payload borrowed and retain the decoded count.
    RowPageView(std::span<const std::byte> body, std::size_t count, RowPagePacking packing,
                std::uint64_t first_row, std::uint64_t birth) noexcept
        : body_(body), count_(count), first_row_(first_row), birth_(birth), packing_(packing) {}

    std::span<const std::byte> body_;
    std::size_t count_;
    std::uint64_t first_row_;
    std::uint64_t birth_;
    RowPagePacking packing_;
};

[[nodiscard]] Result<PageImage> encode_row_page(PageRef ref, Identity identity, std::uint64_t table,
                                                std::uint64_t schema_version,
                                                std::span<const RowRecordImage> records,
                                                RowPagePacking packing = RowPagePacking::ordinary);

struct RowTombstone {
    bool operator==(const RowTombstone&) const = default;
};

struct RowRecordLocation {
    PageRef page;
    std::uint16_t slot;
    bool operator==(const RowRecordLocation&) const = default;
};

struct SegmentRowLocation {
    std::uint64_t segment;
    std::uint64_t ordinal;
    bool operator==(const SegmentRowLocation&) const = default;
};

namespace row_directory_detail {

enum class LocationTag : std::uint8_t { tombstone, record, segment };
inline constexpr unsigned kPackedSlotBits = 10;
inline constexpr std::uint64_t kPackedSlotMask = (std::uint64_t{1} << kPackedSlotBits) - 1;

/// Unpack the two fields shared by full validation and an already admitted record.
[[nodiscard]] inline RowRecordLocation unpack_record(std::uint64_t address, std::uint64_t birth) noexcept {
    return {{address >> kPackedSlotBits, birth}, static_cast<std::uint16_t>(address & kPackedSlotMask)};
}

} // namespace row_directory_detail

using RowLocation = std::variant<RowTombstone, RowRecordLocation, SegmentRowLocation>;

struct RowDirectoryEntry {
    std::uint64_t row_id;
    std::uint64_t version;
    RowLocation location;
    bool operator==(const RowDirectoryEntry&) const = default;
};

/// A checked prefix of consecutive identities and slots within one page incarnation.
struct RowRecordRun {
    RowRecordLocation first;
    std::uint64_t row_id;
    std::uint64_t version;
    std::size_t count;
};

struct RowDirectoryChild {
    std::uint64_t minimum;
    PageRef page;
    std::optional<std::uint64_t> live_rows{};
    bool operator==(const RowDirectoryChild&) const = default;
};

struct RowDirectoryRoute {
    RowDirectoryChild child;
    std::optional<std::uint64_t> upper;
};

/// A checked directory node with numeric lower fences. The bytes remain immutable while borrowed.
class RowDirectoryView {
  public:
    [[nodiscard]] static Result<RowDirectoryView> open(std::span<const std::byte> page, PageRef ref,
                                                       Identity identity, std::uint64_t table);

    /// Expose the admitted directory count without scanning its keys.
    [[nodiscard]] std::size_t size() const noexcept {
        return count_;
    }

    /// Expose the checked level used to select the wire slot format.
    [[nodiscard]] std::uint8_t height() const noexcept {
        return height_;
    }

    /// Locally checked count claim for a counted branch, or the actual leaf count.
    /// Only a complete checked directory authority establishes equality to descendants.
    [[nodiscard]] std::optional<std::uint64_t> live_rows() const noexcept {
        return live_rows_;
    }

    [[nodiscard]] bool counted_branch() const noexcept {
        return height_ != 0 && live_rows_.has_value();
    }

    [[nodiscard]] std::size_t branch_capacity() const noexcept {
        return counted_branch() ? kMaxCountedRowDirectoryBranchEntries : kMaxRowDirectoryBranchEntries;
    }

    /// Return the count claim for the preceding children; the position is at most size().
    [[nodiscard]] std::optional<std::uint64_t> prefix_live_rows(std::size_t position) const noexcept;

    [[nodiscard]] std::uint64_t minimum() const noexcept;
    [[nodiscard]] std::uint64_t maximum_fence() const noexcept;

    /// A checked leaf orders every RowId and bounds every slot's version by its page birth.
    [[nodiscard]] bool covers_table_bounds(std::uint64_t previous, std::uint64_t high_water,
                                           std::uint64_t revision) const noexcept {
        return height_ == 0 && ref_.birth <= revision && minimum() > previous &&
               maximum_fence() <= high_water;
    }

    /// Read one admitted leaf slot. Keep the compact record in its concrete location type.
    [[nodiscard]] std::optional<RowDirectoryEntry> entry(std::size_t position) const noexcept {
        if (height_ != 0 || position >= count_) {
            return std::nullopt;
        }
        const auto bytes = body_.subspan(kRowDirectoryHeaderBytes + position * entry_bytes_, entry_bytes_);
        using wire_fields::get;
        if (entry_bytes_ == kRowDirectoryLeafEntryBytes &&
            get<std::uint8_t>(bytes, 16) ==
                static_cast<std::uint8_t>(row_directory_detail::LocationTag::record)) {
            const auto location = row_directory_detail::unpack_record(get<std::uint64_t>(bytes, 17),
                                                                      get<std::uint64_t>(bytes, 25));
            return RowDirectoryEntry{get<std::uint64_t>(bytes, 0), get<std::uint64_t>(bytes, 8), location};
        }
        return ordinary_entry(bytes);
    }

    /// Recognize adjacent compact locators without touching payloads or authorizing their page.
    [[nodiscard]] std::optional<RowRecordRun> record_run(std::size_t first) const noexcept {
        if (height_ != 0 || entry_bytes_ != kRowDirectoryLeafEntryBytes || first >= count_ ||
            count_ - first < 2) {
            return std::nullopt;
        }
        using wire_fields::get;
        constexpr auto tag = static_cast<std::uint8_t>(row_directory_detail::LocationTag::record);
        const auto suffix = body_.subspan(kRowDirectoryHeaderBytes + first * kRowDirectoryLeafEntryBytes);
        if (get<std::uint8_t>(suffix, 16) != tag) {
            return std::nullopt;
        }
        const auto row = get<std::uint64_t>(suffix, 0);
        const auto version = get<std::uint64_t>(suffix, 8);
        const auto address = get<std::uint64_t>(suffix, 17);
        const auto birth = get<std::uint64_t>(suffix, 25);
        const auto start = row_directory_detail::unpack_record(address, birth);
        // A unit step cannot carry into the page number. RowIds are already strictly increasing.
        const auto slots = static_cast<std::size_t>(row_directory_detail::kPackedSlotMask - start.slot + 1);
        const auto bound = std::min(count_ - first, slots);
        std::size_t count = 1;
        for (; count < bound; ++count) {
            const auto next =
                suffix.subspan(count * kRowDirectoryLeafEntryBytes, kRowDirectoryLeafEntryBytes);
            if (get<std::uint8_t>(next, 16) != tag || get<std::uint64_t>(next, 0) - row != count ||
                get<std::uint64_t>(next, 8) != version || get<std::uint64_t>(next, 17) != address + count ||
                get<std::uint64_t>(next, 25) != birth) {
                break;
            }
        }
        if (count < 2) {
            return std::nullopt;
        }
        return RowRecordRun{start, row, version, count};
    }

    [[nodiscard]] std::optional<RowDirectoryEntry> find(std::uint64_t row_id) const noexcept;
    [[nodiscard]] std::optional<RowDirectoryChild> child(std::size_t position) const noexcept;
    [[nodiscard]] std::optional<RowDirectoryRoute> route(std::uint64_t row_id) const noexcept;
    /// Return the exact leaf slot or the branch predecessor slot for the supplied key.
    [[nodiscard]] std::optional<std::size_t> seek_slot(std::uint64_t row_id) const noexcept;

  private:
    friend class File;

    /// Validate the exact immutable role body after its envelope has passed.
    [[nodiscard]] static Result<RowDirectoryView> open_body(std::span<const std::byte> body, PageRef ref,
                                                            std::uint64_t table);

    /// Borrow the admitted directory bytes with their validated binding and level.
    RowDirectoryView(std::span<const std::byte> body, PageRef ref, std::size_t count, std::uint8_t height,
                     std::size_t entry_bytes, std::optional<std::uint64_t> live_rows) noexcept
        : body_(body), ref_(ref), count_(count), entry_bytes_(entry_bytes), height_(height),
          live_rows_(live_rows) {}

    /// Decode a legacy or non-record slot within a checked leaf.
    [[nodiscard]] std::optional<RowDirectoryEntry>
    ordinary_entry(std::span<const std::byte> bytes) const noexcept;

    [[nodiscard]] std::uint64_t key(std::size_t position) const noexcept;

    std::span<const std::byte> body_;
    PageRef ref_;
    std::size_t count_;
    std::size_t entry_bytes_;
    std::uint8_t height_;
    std::optional<std::uint64_t> live_rows_;
};

[[nodiscard]] Result<PageImage> encode_row_directory_leaf(PageRef ref, Identity identity, std::uint64_t table,
                                                          std::span<const RowDirectoryEntry> entries);
[[nodiscard]] Result<PageImage> encode_row_directory_branch(PageRef ref, Identity identity,
                                                            std::uint64_t table, std::uint8_t height,
                                                            std::span<const RowDirectoryChild> children,
                                                            bool counted = false);

/// Count the actual live entries of a complete leaf staging buffer.
[[nodiscard]] std::uint64_t row_directory_live_rows(std::span<const RowDirectoryEntry> entries) noexcept;

/// Combine an exact ordered child count sequence, declining absent or overflowing contributions.
[[nodiscard]] std::optional<std::uint64_t>
row_directory_child_total(std::span<const RowDirectoryChild> children) noexcept;

/// A reader borrows one externally admitted immutable snapshot and fills the supplied scratch page.
template <typename Reader>
concept RowPageReader = requires(Reader& reader, PageRef ref, PageKind kind, std::span<std::byte> output) {
    { reader(ref, kind, output) } -> std::same_as<Result<void>>;
};

/// A caller-owned exact directory-count proof. The caller must independently
/// establish all skipped child totals under this directory's immutable owner.
struct RowDirectoryRankLookup {
    std::uint64_t live_rows;
    std::uint64_t high_water;
    std::optional<std::uint64_t> rank{};
};

/// Adapt a caller-owned reader to the checked row-directory traversal.
template <RowPageReader Reader>
[[nodiscard]] Result<std::optional<RowDirectoryEntry>>
lookup_row_directory(PageRef root, Identity identity, std::uint64_t table, std::uint64_t row_id,
                     Reader&& read_page, RowDirectoryRankLookup* rank = nullptr) {
    if (rank) {
        rank->rank.reset();
    }
    if (identity == Identity{} || table == 0 || row_id == 0 || root.id > kMaxPageId ||
        (root.id == 0) != (root.birth == 0)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row-directory lookup"});
    }
    if (root.is_null()) {
        return std::nullopt;
    }
    if (rank) {
        if (rank->live_rows > rank->high_water || row_id > rank->high_water) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row rank bound"});
        }
    }

    PageImage scratch;
    auto current = root;
    std::optional<std::uint8_t> expected_height;
    std::optional<std::uint64_t> lower;
    std::optional<std::uint64_t> upper;
    std::optional<std::uint64_t> expected_count = rank ? std::optional{rank->live_rows} : std::nullopt;
    std::uint64_t before = 0;
    for (std::size_t depth = 0; depth <= kMaxRowDirectoryHeight; ++depth) {
        if (auto read = read_page(current, PageKind::row_directory, scratch); !read) {
            return std::unexpected(std::move(read.error()));
        }
        auto node = RowDirectoryView::open(scratch, current, identity, table);
        if (!node) {
            return std::unexpected(std::move(node.error()));
        }
        if ((lower && node->minimum() != *lower) || (upper && node->maximum_fence() >= *upper) ||
            (expected_height && node->height() != *expected_height)) {
            return std::unexpected(Error{ErrorCode::corruption, "paged row-directory edge does not match"});
        }
        if (rank &&
            (node->live_rows() != expected_count || node->maximum_fence() > rank->high_water ||
             *expected_count > (upper ? *upper - node->minimum() : rank->high_water - node->minimum() + 1))) {
            return std::unexpected(Error{ErrorCode::corruption, "paged row rank count differs"});
        }
        if (node->height() == 0) {
            const auto slot = node->seek_slot(row_id);
            const auto found = slot ? node->entry(*slot) : std::nullopt;
            if (rank && found && !std::holds_alternative<RowTombstone>(found->location)) {
                for (std::size_t index = 0; index < *slot; ++index) {
                    before += static_cast<std::uint64_t>(
                        !std::holds_alternative<RowTombstone>(node->entry(index)->location));
                }
                if (before >= rank->live_rows) {
                    return std::unexpected(Error{ErrorCode::corruption, "paged row rank exceeds its extent"});
                }
                rank->rank = before;
            }
            return found;
        }
        const auto next = node->route(row_id);
        if (!next) {
            return std::nullopt;
        }
        if (rank) {
            const auto prefix = node->prefix_live_rows(*node->seek_slot(row_id));
            if (!prefix || !next->child.live_rows || *prefix > rank->live_rows - before ||
                *next->child.live_rows > rank->live_rows - before - *prefix) {
                return std::unexpected(Error{ErrorCode::corruption, "paged row rank prefix differs"});
            }
            before += *prefix;
            expected_count = next->child.live_rows;
        }
        current = next->child.page;
        lower = next->child.minimum;
        if (next->upper) {
            upper = next->upper;
        }
        expected_height = static_cast<std::uint8_t>(node->height() - 1);
    }
    return std::unexpected(Error{ErrorCode::corruption, "paged row-directory height exceeded"});
}

/// Returns a record borrowing scratch. The reader may overwrite scratch on failure.
template <RowPageReader Reader>
[[nodiscard]] Result<RowRecordImage> resolve_row_record(const RowDirectoryEntry& entry, Identity identity,
                                                        std::uint64_t table, std::uint64_t schema_version,
                                                        std::span<std::byte, kPageBytes> scratch,
                                                        Reader&& read_page) {
    const auto* location = std::get_if<RowRecordLocation>(&entry.location);
    if (!location || location->page.id == 0 || location->page.id > kMaxPageId || location->page.birth == 0 ||
        location->slot == 0 || identity == Identity{} || table == 0 || schema_version == 0 ||
        entry.row_id == 0 || entry.version == 0 || entry.version > location->page.birth) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row-record witness"});
    }
    if (auto read = read_page(location->page, PageKind::row, scratch); !read) {
        return std::unexpected(std::move(read.error()));
    }
    const auto page = RowPageView::open(scratch, location->page, identity, table, schema_version);
    if (!page) {
        return std::unexpected(page.error());
    }
    const auto record = page->record(location->slot);
    if (!record || record->row_id != entry.row_id || record->version != entry.version) {
        return std::unexpected(Error{ErrorCode::corruption, "paged directory and row witness do not match"});
    }
    return *record;
}

} // namespace glifistore::storage::paged
