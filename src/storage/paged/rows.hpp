// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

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

    /// A slot is one-based and local to this physical incarnation.
    [[nodiscard]] std::optional<RowRecordImage> record(std::uint16_t slot) const noexcept;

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

using RowLocation = std::variant<RowTombstone, RowRecordLocation, SegmentRowLocation>;

struct RowDirectoryEntry {
    std::uint64_t row_id;
    std::uint64_t version;
    RowLocation location;
    bool operator==(const RowDirectoryEntry&) const = default;
};

struct RowDirectoryChild {
    std::uint64_t minimum;
    PageRef page;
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

    [[nodiscard]] std::uint64_t minimum() const noexcept;
    [[nodiscard]] std::uint64_t maximum_fence() const noexcept;
    [[nodiscard]] std::optional<RowDirectoryEntry> entry(std::size_t position) const noexcept;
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
                     std::size_t entry_bytes) noexcept
        : body_(body), ref_(ref), count_(count), entry_bytes_(entry_bytes), height_(height) {}

    [[nodiscard]] std::uint64_t key(std::size_t position) const noexcept;

    std::span<const std::byte> body_;
    PageRef ref_;
    std::size_t count_;
    std::size_t entry_bytes_;
    std::uint8_t height_;
};

[[nodiscard]] Result<PageImage> encode_row_directory_leaf(PageRef ref, Identity identity, std::uint64_t table,
                                                          std::span<const RowDirectoryEntry> entries);
[[nodiscard]] Result<PageImage> encode_row_directory_branch(PageRef ref, Identity identity,
                                                            std::uint64_t table, std::uint8_t height,
                                                            std::span<const RowDirectoryChild> children);

/// A reader borrows one externally admitted immutable snapshot and fills the supplied scratch page.
template <typename Reader>
concept RowPageReader = requires(Reader& reader, PageRef ref, PageKind kind, std::span<std::byte> output) {
    { reader(ref, kind, output) } -> std::same_as<Result<void>>;
};

/// Adapt a caller-owned reader to the checked row-directory traversal.
template <RowPageReader Reader>
[[nodiscard]] Result<std::optional<RowDirectoryEntry>>
lookup_row_directory(PageRef root, Identity identity, std::uint64_t table, std::uint64_t row_id,
                     Reader&& read_page) {
    if (identity == Identity{} || table == 0 || row_id == 0 || root.id > kMaxPageId ||
        (root.id == 0) != (root.birth == 0)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row-directory lookup"});
    }
    if (root.is_null()) {
        return std::nullopt;
    }

    PageImage scratch;
    auto current = root;
    std::optional<std::uint8_t> expected_height;
    std::optional<std::uint64_t> lower;
    std::optional<std::uint64_t> upper;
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
        if (node->height() == 0) {
            return node->find(row_id);
        }
        const auto next = node->route(row_id);
        if (!next) {
            return std::nullopt;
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
