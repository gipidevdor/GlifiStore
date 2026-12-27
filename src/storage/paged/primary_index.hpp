// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "storage/paged/rows.hpp"
#include "storage/paged/wire_fields.hpp"

#include <array>
#include <bit>
#include <compare>
#include <concepts>
#include <functional>
#include <limits>
#include <type_traits>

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
    std::optional<std::uint32_t> second_key_column{};
};

using BigintPairKey = std::array<std::int64_t, 2>;
inline constexpr std::size_t kBigintPairKeyBytes = 2 * sizeof(std::int64_t);
inline constexpr std::size_t kMaxBigintPairLeafEntries =
    (kPagePayloadBytes - kPrimaryIndexHeaderBytes) / (kPrimaryIndexLeafSlotBytes + kBigintPairKeyBytes);
inline constexpr std::size_t kMaxBigintPairBranchEntries =
    (kPagePayloadBytes - kPrimaryIndexHeaderBytes) / (kPrimaryIndexBranchSlotBytes + kBigintPairKeyBytes);

[[nodiscard]] std::optional<PrimaryIndexBinding>
bigint_pair_index_binding(std::uint64_t table, std::uint64_t schema, std::span<const Column> columns,
                          std::span<const std::size_t> key) noexcept;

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

/// Already typed planner coordinates, with no SQL value or overflow owner to reconstruct.
struct BigintPrimaryIndexEntry {
    std::int64_t key;
    std::uint64_t row_id;
};

struct BigintPrimaryIndexChild {
    std::int64_t minimum;
    PageRef ref;
};

struct BigintPairIndexEntry {
    BigintPairKey key;
    std::uint64_t row_id;
};

struct BigintPairIndexChild {
    BigintPairKey minimum;
    PageRef ref;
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

[[nodiscard]] Result<BigintPairKey> read_bigint_pair_key(PrimaryIndexKeyView key);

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

    /// Bind an immutable lent view to the exact requested node and schema.
    [[nodiscard]] bool matches(PageRef ref, Identity identity, PrimaryIndexBinding binding) const noexcept {
        return ref_ == ref && identity_ == identity && binding_.table_id == binding.table_id &&
               binding_.schema_version == binding.schema_version && binding_.key_type == binding.key_type &&
               binding_.key_column == binding.key_column &&
               binding_.second_key_column == binding.second_key_column;
    }

    /// An ordinal must be less than size().
    [[nodiscard]] PrimaryIndexKeyView key(std::size_t ordinal) const noexcept;
    [[nodiscard]] std::optional<std::uint64_t> row_id(std::size_t ordinal) const noexcept;
    [[nodiscard]] std::optional<PageRef> child(std::size_t ordinal) const noexcept;

    /// Count exact consecutive pair hits in this leaf. Read borrows a checked two-column run
    /// for the duration of this call. No admission credit or traversal state is changed here.
    template <typename Read>
        requires std::same_as<std::invoke_result_t<const Read&, std::size_t, std::size_t>, std::int64_t>
    [[nodiscard]] std::size_t matching_pair_prefix(std::size_t first, std::uint64_t first_id,
                                                   std::size_t count, const Read& read) const {
        if (height_ != 0 || !binding_.second_key_column || first >= count_ || count == 0 ||
            count > count_ - first || count - 1 > std::numeric_limits<std::uint64_t>::max() - first_id) {
            return 0;
        }
        // open_body verified every slot offset, exact pair extent and strict key order.
        // The entire admitted leaf fits one page, bounding both strides independently.
        using wire_fields::get;
        const auto keys = kPrimaryIndexHeaderBytes + count_ * kPrimaryIndexLeafSlotBytes;
        for (std::size_t lane = 0; lane < count; ++lane) {
            const auto ordinal = first + lane;
            const auto key = keys + ordinal * kBigintPairKeyBytes;
            const auto row = kPrimaryIndexHeaderBytes + ordinal * kPrimaryIndexLeafSlotBytes + 4;
            if (get<std::uint64_t>(body_, key) != std::bit_cast<std::uint64_t>(read(lane, 0)) ||
                get<std::uint64_t>(body_, key + sizeof(std::uint64_t)) !=
                    std::bit_cast<std::uint64_t>(read(lane, 1)) ||
                get<std::uint64_t>(body_, row) != first_id + lane) {
                return lane;
            }
        }
        return count;
    }

    /// A leaf locates an exact key. A branch locates the last fence at or below the key.
    [[nodiscard]] Result<std::optional<std::size_t>> locate(std::span<const std::byte> probe,
                                                            const PrimaryIndexPageReader& reader = {}) const;

  private:
    friend class File;

    /// Validate the body of a page whose exact envelope the caller has checked.
    [[nodiscard]] static Result<PrimaryIndexView> open_body(std::span<const std::byte> body, PageRef ref,
                                                            Identity identity, PrimaryIndexBinding binding,
                                                            const PrimaryIndexPageReader& reader);

    /// Keep the verified node payload borrowed and retain its binding by value.
    PrimaryIndexView(std::span<const std::byte> body, std::size_t count, std::uint8_t height, PageRef ref,
                     Identity identity, PrimaryIndexBinding binding, bool external_keys) noexcept
        : body_(body), count_(count), height_(height), ref_(ref), identity_(identity), binding_(binding),
          external_keys_(external_keys) {}

    [[nodiscard]] std::size_t slot(std::size_t ordinal) const noexcept;

    std::span<const std::byte> body_;
    std::size_t count_;
    std::uint8_t height_;
    PageRef ref_;
    Identity identity_;
    PrimaryIndexBinding binding_;
    bool external_keys_;
};

/// A checked node view borrows the caller's scratch or an immutable retained frame
/// until the next node open. External-key validation uses the ordinary reader.
using PrimaryIndexNodeReader =
    std::function<Result<PrimaryIndexView>(PageRef, PageImage&, const PrimaryIndexPageReader&)>;

/// Selected slots from one ordinary checked lookup. A failure may leave a private prefix.
struct PrimaryIndexPathObservation {
    struct Slot {
        PageRef ref;
        std::size_t ordinal;
        std::size_t count;
    };

    std::array<Slot, kMaxPrimaryIndexHeight + 1U> slots{};
    std::size_t size{};
};

[[nodiscard]] Result<PageImage> encode_primary_index_leaf(PageRef ref, Identity identity,
                                                          PrimaryIndexBinding binding,
                                                          std::span<const PrimaryIndexEntry> entries);
[[nodiscard]] Result<PageImage> encode_primary_index_branch(PageRef ref, Identity identity,
                                                            PrimaryIndexBinding binding, std::uint8_t height,
                                                            std::span<const PrimaryIndexChild> children);

[[nodiscard]] Result<PageImage>
encode_bigint_primary_index_leaf(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                                 std::span<const BigintPrimaryIndexEntry> entries);
[[nodiscard]] Result<PageImage>
encode_bigint_primary_index_branch(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                                   std::uint8_t height, std::span<const BigintPrimaryIndexChild> children);

[[nodiscard]] Result<PageImage> encode_bigint_pair_index_leaf(PageRef ref, Identity identity,
                                                              PrimaryIndexBinding binding,
                                                              std::span<const BigintPairIndexEntry> entries);
[[nodiscard]] Result<PageImage>
encode_bigint_pair_index_branch(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                                std::uint8_t height, std::span<const BigintPairIndexChild> children);

namespace primary_index_detail {

[[nodiscard]] Result<std::optional<std::uint64_t>> lookup(PageRef root, Identity identity,
                                                          PrimaryIndexBinding binding, const Value& key,
                                                          const PrimaryIndexPageReader& reader,
                                                          const PrimaryIndexNodeReader* open = nullptr,
                                                          PrimaryIndexPathObservation* path = nullptr);

[[nodiscard]] Result<std::optional<std::uint64_t>> lookup_pair(PageRef root, Identity identity,
                                                               PrimaryIndexBinding binding, BigintPairKey key,
                                                               const PrimaryIndexPageReader& reader,
                                                               const PrimaryIndexNodeReader* open = nullptr,
                                                               PrimaryIndexPathObservation* path = nullptr);

} // namespace primary_index_detail

/// Adapt a caller-owned reader to the checked primary-key traversal.
template <RowPageReader Reader>
[[nodiscard]] Result<std::optional<std::uint64_t>>
lookup_primary_index(PageRef root, Identity identity, PrimaryIndexBinding binding, const Value& key,
                     Reader&& read_page, const PrimaryIndexNodeReader* open = nullptr,
                     PrimaryIndexPathObservation* path = nullptr) {
    return primary_index_detail::lookup(root, identity, binding, key, std::ref(read_page), open, path);
}

template <RowPageReader Reader>
[[nodiscard]] Result<std::optional<std::uint64_t>>
lookup_bigint_pair_index(PageRef root, Identity identity, PrimaryIndexBinding binding, BigintPairKey key,
                         Reader&& reader, const PrimaryIndexNodeReader* open = nullptr,
                         PrimaryIndexPathObservation* path = nullptr) {
    return primary_index_detail::lookup_pair(root, identity, binding, key, std::ref(reader), open, path);
}

} // namespace glifistore::storage::paged
