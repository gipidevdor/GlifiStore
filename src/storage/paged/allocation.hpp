// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

#include <optional>
#include <vector>

namespace glifistore::storage::paged {

struct ReusableRange {
    std::uint64_t first;
    std::uint64_t last;

    [[nodiscard]] bool operator==(const ReusableRange&) const = default;
};

struct RetiredPage {
    PageRef ref;
    std::uint64_t retired;

    [[nodiscard]] bool operator==(const RetiredPage&) const = default;
};

[[nodiscard]] Result<PageImage> encode_reusable_leaf(const Anchor& anchor, PageRef ref,
                                                     std::span<const ReusableRange> ranges);
[[nodiscard]] Result<std::vector<ReusableRange>> decode_reusable_leaf(const Anchor& anchor, PageRef ref,
                                                                      std::span<const std::byte> image);
[[nodiscard]] Result<PageImage> encode_retirement_leaf(const Anchor& anchor, PageRef ref,
                                                       std::span<const RetiredPage> entries);
[[nodiscard]] Result<std::vector<RetiredPage>> decode_retirement_leaf(const Anchor& anchor, PageRef ref,
                                                                      std::span<const std::byte> image);

enum class ClaimSource { credit, reusable, tail };

struct PageClaim {
    ReusableRange pages;
    ClaimSource source;

    [[nodiscard]] bool operator==(const PageClaim&) const = default;
};

struct AllocationPlan {
    std::uint64_t generation;
    std::uint64_t high_water;
    std::vector<PageClaim> claims;
    std::vector<ReusableRange> remaining_reusable;
    std::vector<std::uint64_t> remaining_credits;
};

struct AllocationBudget {
    std::uint64_t high_water;
    std::uint64_t frames;
};

/// Plan private after-image destinations from one leaf per allocation role. The
/// durable writer must verify the base ledgers and complete reachability proof.
[[nodiscard]] Result<AllocationPlan> plan_allocation(const Anchor& base, const RootSet& roots,
                                                     std::span<const ReusableRange> reusable,
                                                     std::span<const RetiredPage> retirement,
                                                     std::uint64_t requested, AllocationBudget budget);

struct ReuseHorizon {
    std::uint64_t durable_anchors;
    std::optional<std::uint64_t> oldest_reader;
    std::optional<std::uint64_t> oldest_redo;
};

struct ReclamationPlan {
    std::uint64_t generation;
    std::size_t reclaimed;
    std::vector<ReusableRange> reusable;
    std::vector<RetiredPage> retirement;
};

/// Plan one private ledger transition under the caller's writer authority.
/// Drained witnesses name exactly the retired incarnations with no pins or I/O.
[[nodiscard]] Result<ReclamationPlan> plan_reclamation(const Anchor& base, const RootSet& roots,
                                                       std::span<const ReusableRange> reusable,
                                                       std::span<const RetiredPage> retirement,
                                                       ReuseHorizon horizon, std::span<const PageRef> drained,
                                                       std::size_t page_budget);

} // namespace glifistore::storage::paged
