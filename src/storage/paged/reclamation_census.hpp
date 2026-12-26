// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/file.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace glifistore::storage::paged {

inline constexpr std::uint64_t kMaxMaintenancePageIds = std::uint64_t{1} << 26;
inline constexpr std::uint64_t kMaxMaintenancePageReads = std::uint64_t{1} << 22;

/// Protect allocation anchors and existing credits outside the content graph.
[[nodiscard]] bool reclamation_protected(PageRef root, const RootSet& roots, std::uint64_t id) noexcept;

/// Private, serialized address census. Selection borrows the same unchanged allocation boundary.
class ReclamationCensus {
  public:
    [[nodiscard]] static Result<ReclamationCensus> create(std::uint64_t high_water);

    /// Record one reached physical ID. Duplicate visits have the effect of a single visit.
    [[nodiscard]] Result<void> mark(std::uint64_t id);

    /// Fill the prefix of destinations with the lowest absent and unprotected IDs.
    [[nodiscard]] Result<std::size_t> select(PageRef root, const RootSet& roots,
                                             std::span<std::uint64_t> destinations) const;

    /// Submit each maximal absent run in order after the caller marks all protected roles.
    using VisitAbsent = std::function<Result<void>(std::uint64_t first, std::uint64_t count)>;
    [[nodiscard]] Result<std::size_t> visit_absent_runs(const VisitAbsent& visit) const;

  private:
    static constexpr std::size_t kBandCount = 16;

    struct Band {
        std::unique_ptr<PageImage> pending;
        std::size_t used = 0;
        std::uint32_t tail = 0;
        std::size_t frames = 0;
    };

    explicit ReclamationCensus(std::uint64_t high_water) noexcept;

    [[nodiscard]] Result<void> spill(Band& band, std::size_t index);
    [[nodiscard]] Result<void> load(std::size_t index, std::uint64_t first, std::uint64_t last,
                                    std::span<std::uint64_t> bitmap) const;

    std::uint64_t high_water_;
    std::uint64_t band_size_ = 0;
    std::uint64_t recorded_ = 0;
    std::vector<std::uint64_t> direct_;
    std::array<Band, kBandCount> bands_;
    std::optional<StagedPageImages> staged_;
};

} // namespace glifistore::storage::paged
