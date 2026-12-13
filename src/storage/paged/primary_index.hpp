// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "storage/paged/rows.hpp"

#include <compare>
#include <functional>

namespace glifistore::storage::paged {

inline constexpr std::size_t kPrimaryIndexHeaderBytes = 24;
inline constexpr std::size_t kPrimaryIndexLeafSlotBytes = 12;
inline constexpr std::size_t kPrimaryIndexBranchSlotBytes = 20;
inline constexpr std::size_t kMaxInlinePrimaryKeyBytes =
    (kPagePayloadBytes - kPrimaryIndexHeaderBytes) / 4 - kPrimaryIndexBranchSlotBytes;
inline constexpr std::size_t kMaxPrimaryKeyBytes = 1024 * 1024;
inline constexpr std::size_t kPrimaryIndexOverflowKeyBytes = 28;
inline constexpr std::uint8_t kMaxPrimaryIndexHeight = 32;

struct PrimaryIndexBinding {
    std::uint64_t table_id;
    std::uint64_t schema_version;
    SqlType key_type;
    std::uint32_t key_column{};
};

struct PrimaryIndexOverflow {
    std::uint64_t row_id;
    PageRef index;
    bool operator==(const PrimaryIndexOverflow&) const = default;
};

struct PrimaryIndexEntry {
    std::reference_wrapper<const Value> key;
    std::uint64_t row_id;
    std::optional<PrimaryIndexOverflow> overflow{};
};

struct PrimaryIndexChild {
    std::reference_wrapper<const Value> minimum;
    PageRef page;
    std::optional<PrimaryIndexOverflow> overflow{};
};

struct PrimaryIndexExternalKey {
    std::uint32_t logical_size;
    PrimaryIndexOverflow owner;
    bool operator==(const PrimaryIndexExternalKey&) const = default;
};

struct PrimaryIndexKeyView {
    std::span<const std::byte> inline_bytes;
    std::optional<PrimaryIndexExternalKey> external{};
};

using PrimaryIndexPageReader = std::function<Result<void>(PageRef, PageKind, std::span<std::byte>)>;

[[nodiscard]] Result<std::size_t> primary_key_size(SqlType type, const Value& value);
/// Packed extent on the index page. External keys also require a row overflow placement.
[[nodiscard]] Result<std::size_t> primary_index_key_extent(SqlType type, const Value& value);
[[nodiscard]] Result<Value> decode_primary_key(SqlType type, std::span<const std::byte> bytes);
[[nodiscard]] Result<std::strong_ordering> compare_primary_keys(SqlType type, const Value& left,
                                                                const Value& right);
/// Owning decode for full-graph verification. The reader belongs to the view's snapshot.
[[nodiscard]] Result<Value> read_primary_index_key(PrimaryIndexKeyView key, Identity identity,
                                                   PrimaryIndexBinding binding,
                                                   const PrimaryIndexPageReader& reader = {});
[[nodiscard]] Result<std::strong_ordering>
compare_primary_index_keys(PrimaryIndexKeyView left, PrimaryIndexKeyView right, Identity identity,
                           PrimaryIndexBinding binding, const PrimaryIndexPageReader& reader = {});

/// A checked index view. The page and all borrowed encoded keys remain immutable.
class PrimaryIndexView {
  public:
    [[nodiscard]] static Result<PrimaryIndexView> open(std::span<const std::byte> page, PageRef ref,
                                                       Identity identity, PrimaryIndexBinding binding,
                                                       const PrimaryIndexPageReader& reader = {});

    /// Expose the admitted slot count used to bound binary search.
    [[nodiscard]] std::size_t size() const noexcept {
        return count_;
    }

    /// Expose the checked height used to distinguish rows from child links.
    [[nodiscard]] std::uint8_t height() const noexcept {
        return height_;
    }

    [[nodiscard]] bool has_external_keys() const noexcept {
        return external_keys_;
    }

    /// An ordinal must be less than size().
    [[nodiscard]] PrimaryIndexKeyView key(std::size_t ordinal) const noexcept;
    [[nodiscard]] std::optional<std::uint64_t> row_id(std::size_t ordinal) const noexcept;
    [[nodiscard]] std::optional<PageRef> child(std::size_t ordinal) const noexcept;

    /// A leaf locates an exact key. A branch locates the last fence at or below the key.
    [[nodiscard]] Result<std::optional<std::size_t>> locate(std::span<const std::byte> probe,
                                                            const PrimaryIndexPageReader& reader = {}) const;

  private:
    /// Keep the verified node payload borrowed and retain its binding by value.
    PrimaryIndexView(std::span<const std::byte> body, std::size_t count, std::uint8_t height,
                     Identity identity, PrimaryIndexBinding binding, bool external_keys) noexcept
        : body_(body), count_(count), height_(height), identity_(identity), binding_(binding),
          external_keys_(external_keys) {}

    [[nodiscard]] std::size_t slot(std::size_t ordinal) const noexcept;

    std::span<const std::byte> body_;
    std::size_t count_;
    std::uint8_t height_;
    Identity identity_;
    PrimaryIndexBinding binding_;
    bool external_keys_;
};

[[nodiscard]] Result<PageImage> encode_primary_index_leaf(PageRef ref, Identity identity,
                                                          PrimaryIndexBinding binding,
                                                          std::span<const PrimaryIndexEntry> entries);
[[nodiscard]] Result<PageImage> encode_primary_index_branch(PageRef ref, Identity identity,
                                                            PrimaryIndexBinding binding, std::uint8_t height,
                                                            std::span<const PrimaryIndexChild> children);

namespace primary_index_detail {

[[nodiscard]] Result<std::optional<std::uint64_t>> lookup(PageRef root, Identity identity,
                                                          PrimaryIndexBinding binding, const Value& key,
                                                          const PrimaryIndexPageReader& reader);

} // namespace primary_index_detail

/// Adapt a caller-owned reader to the checked primary-key traversal.
template <RowPageReader Reader>
[[nodiscard]] Result<std::optional<std::uint64_t>>
lookup_primary_index(PageRef root, Identity identity, PrimaryIndexBinding binding, const Value& key,
                     Reader&& read_page) {
    return primary_index_detail::lookup(root, identity, binding, key, std::ref(read_page));
}

} // namespace glifistore::storage::paged
