// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/core/codec.hpp"
#include "storage/paged/primary_index.hpp"

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace glifistore::storage::paged {

inline constexpr std::size_t kMaxBigintPrimaryIndexLeafEntries =
    (kPagePayloadBytes - kPrimaryIndexHeaderBytes) / (kPrimaryIndexLeafSlotBytes + 8);
inline constexpr std::size_t kMaxBigintPrimaryIndexBranchEntries =
    (kPagePayloadBytes - kPrimaryIndexHeaderBytes) / (kPrimaryIndexBranchSlotBytes + 8);
inline constexpr std::size_t kMaxPrimaryIndexInsertImages = 2 * (kMaxPrimaryIndexHeight + 1U) + 1;
inline constexpr std::size_t kMaxPrimaryIndexEraseImages = kMaxPrimaryIndexHeight + 1U;

/// Common fixed-width key algebra and wire strategy for point and union-of-paths writers.
namespace fixed_primary {

template <typename Key>
concept FixedIndexKey = std::same_as<Key, std::int64_t> || std::same_as<Key, BigintPairKey>;

template <FixedIndexKey Key>
using LeafRow =
    std::conditional_t<std::same_as<Key, BigintPairKey>, BigintPairIndexEntry, BigintPrimaryIndexEntry>;

template <FixedIndexKey Key>
using IndexChild =
    std::conditional_t<std::same_as<Key, BigintPairKey>, BigintPairIndexChild, BigintPrimaryIndexChild>;

template <FixedIndexKey Key>
inline constexpr std::size_t kLeafCapacity =
    std::same_as<Key, BigintPairKey> ? kMaxBigintPairLeafEntries : kMaxBigintPrimaryIndexLeafEntries;

template <FixedIndexKey Key>
inline constexpr std::size_t kBranchCapacity =
    std::same_as<Key, BigintPairKey> ? kMaxBigintPairBranchEntries : kMaxBigintPrimaryIndexBranchEntries;

/// Decode the fixed-width key after the node parser checks the binding and extent.
template <FixedIndexKey Key>
[[nodiscard]] Key fixed_key(const PrimaryIndexView& node, std::size_t ordinal) noexcept {
    const auto bytes = node.key(ordinal).inline_bytes;
    const auto first = std::bit_cast<std::int64_t>(core::read_le<std::uint64_t>(bytes.first<8>()));
    if constexpr (std::same_as<Key, BigintPairKey>) {
        return {first, std::bit_cast<std::int64_t>(core::read_le<std::uint64_t>(bytes.subspan<8, 8>()))};
    } else {
        return first;
    }
}

template <FixedIndexKey Key>
[[nodiscard]] Result<PageImage> encode_leaf(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                                            std::span<const LeafRow<Key>> entries) {
    if constexpr (std::same_as<Key, BigintPairKey>) {
        return encode_bigint_pair_index_leaf(ref, identity, binding, entries);
    } else {
        return encode_bigint_primary_index_leaf(ref, identity, binding, entries);
    }
}

template <FixedIndexKey Key>
[[nodiscard]] Result<PageImage> encode_branch(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                                              std::uint8_t height,
                                              std::span<const IndexChild<Key>> children) {
    if constexpr (std::same_as<Key, BigintPairKey>) {
        return encode_bigint_pair_index_branch(ref, identity, binding, height, children);
    } else {
        return encode_bigint_primary_index_branch(ref, identity, binding, height, children);
    }
}

} // namespace fixed_primary

struct PrimaryIndexInsertPlan {
    PageRef index_root;
    std::vector<PageImage> images;
    std::vector<PageRef> displaced_index;
};

struct PrimaryIndexErasePlan {
    PageRef index_root;
    std::vector<PageImage> images;
    std::vector<PageRef> displaced_index;
};

/// Prepare one distinct BIGINT key without modifying the base index.
/// The destinations are fresh, strictly increasing tail IDs at the successor generation.
/// The images occupy a prefix in leaf-to-root order, with left before right at a split.
[[nodiscard]] Result<PrimaryIndexInsertPlan>
plan_bigint_primary_insert(const Anchor& base, PageRef root, PrimaryIndexBinding binding, std::int64_t key,
                           std::uint64_t row_id, std::span<const PageRef> destinations,
                           const PrimaryIndexPageReader& reader);

/// Prepare the same checked insertion using the two-coordinate signed order and pair fanout.
[[nodiscard]] Result<PrimaryIndexInsertPlan> plan_bigint_pair_insert(const Anchor& base, PageRef root,
                                                                     PrimaryIndexBinding binding,
                                                                     BigintPairKey key, std::uint64_t row_id,
                                                                     std::span<const PageRef> destinations,
                                                                     const PrimaryIndexPageReader& reader);

/// Prepare removal of the exact key-to-row mapping without modifying the base index.
/// The images occupy a fresh destination prefix, leaf to root and left before right.
/// A collapsed root can retain an earlier image. Removing the final key needs no image.
[[nodiscard]] Result<PrimaryIndexErasePlan>
plan_bigint_primary_erase(const Anchor& base, PageRef root, PrimaryIndexBinding binding, std::int64_t key,
                          std::uint64_t expected_row_id, std::span<const PageRef> destinations,
                          const PrimaryIndexPageReader& reader);

/// Prepare the same exact removal and branch repair for a two-coordinate key.
[[nodiscard]] Result<PrimaryIndexErasePlan>
plan_bigint_pair_erase(const Anchor& base, PageRef root, PrimaryIndexBinding binding, BigintPairKey key,
                       std::uint64_t expected_row_id, std::span<const PageRef> destinations,
                       const PrimaryIndexPageReader& reader);

/// Copy a typed inline path without changing its interior occupancy.
/// Decline external fences, an empty nonroot leaf or a larger fence that cannot fit.
[[nodiscard]] Result<std::optional<PrimaryIndexErasePlan>>
plan_inline_text_primary_erase(const Anchor& base, PageRef root, PrimaryIndexBinding binding,
                               std::string_view key, std::uint64_t expected_row_id,
                               std::span<const PageRef> destinations, const PrimaryIndexPageReader& reader);

} // namespace glifistore::storage::paged
