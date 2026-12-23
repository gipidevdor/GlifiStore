// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/primary_index.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace glifistore::storage::paged {

inline constexpr std::size_t kMaxBigintPrimaryIndexLeafEntries =
    (kPagePayloadBytes - kPrimaryIndexHeaderBytes) / (kPrimaryIndexLeafSlotBytes + 8);
inline constexpr std::size_t kMaxBigintPrimaryIndexBranchEntries =
    (kPagePayloadBytes - kPrimaryIndexHeaderBytes) / (kPrimaryIndexBranchSlotBytes + 8);
inline constexpr std::size_t kMaxPrimaryIndexInsertImages = 2 * (kMaxPrimaryIndexHeight + 1U) + 1;
inline constexpr std::size_t kMaxPrimaryIndexEraseImages = kMaxPrimaryIndexHeight + 1U;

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
