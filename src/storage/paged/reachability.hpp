// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>

namespace glifistore::storage::paged {

using ReachablePageReader = std::function<Result<void>(PageRef, PageKind, std::span<std::byte>)>;

/// A checked live subgraph witness is private to the exclusively held file owner.
class TableReachabilityCache {
  public:
    static constexpr std::size_t kMaxReads = 32'768;
    static constexpr std::size_t kMaxRowPages = 8'192;
    using Marks = std::array<std::uint32_t, kMaxReads>;

    struct Witness {
        Anchor owner;
        PageRef descriptor;
        std::uint64_t table_id{};
        std::unique_ptr<Marks> marks;
        std::size_t read_count{};
        std::size_t unique_count{};

        [[nodiscard]] std::span<const std::uint32_t> ids() const noexcept {
            return std::span{*marks}.first(unique_count);
        }
    };

    /// The complete dense relation certified by a reached inline BIGINT row page.
    struct RowPageWitness {
        Anchor owner;
        PageRef page;
        PageRef schema;
        std::uint64_t table_id{};
        std::uint64_t schema_version{};
        std::uint64_t first_row{};
        std::uint64_t version{};
        std::size_t columns{};
        std::size_t slots{};

        [[nodiscard]] bool matches(std::uint16_t slot, std::uint64_t row,
                                   std::uint64_t record_version) const noexcept {
            return slot != 0 && slot <= slots && row >= first_row &&
                   row - first_row == static_cast<std::uint64_t>(slot - 1) && record_version == version;
        }
    };

    [[nodiscard]] const Witness* find(const Anchor& owner, PageRef descriptor,
                                      std::uint64_t table_id) const noexcept;
    void remember(Witness witness) noexcept;
    [[nodiscard]] const RowPageWitness* find_row_page(const Anchor& owner, PageRef page, PageRef schema,
                                                      std::uint64_t table_id, std::uint64_t schema_version,
                                                      std::size_t columns) const noexcept;
    void remember_row_page(RowPageWitness witness) noexcept;
    /// Only successful publication can overwrite an old address while the owner is healthy.
    void invalidate(std::span<const std::uint64_t> reused) noexcept;

  private:
    struct RowPageWitnessSet {
        PageRef schema;
        std::uint64_t table_id{};
        std::uint64_t schema_version{};
        std::map<std::uint64_t, RowPageWitness> pages;
    };

    std::array<Witness, 4> witnesses_{};
    std::size_t next_{};
    std::array<RowPageWitnessSet, 4> row_sets_{};
    std::size_t next_row_set_{};
    std::size_t row_page_count_{};
};

/// Reuse must re-admit the current allocation boundary and charge the original logical visits.
using ReachableContentReplay = std::function<Result<bool>(std::span<const std::uint32_t>, std::size_t)>;

/// Visit each catalog content edge through the supplied checked reader. The catalog scan admits
/// structural ownership and reachability. It does not expose rows or publish a catalog.
[[nodiscard]] Result<void> walk_reachable_content(const Anchor& anchor, const RootSet& roots,
                                                  const ReachablePageReader& read,
                                                  TableReachabilityCache* cache = nullptr,
                                                  const ReachableContentReplay& replay = {});

} // namespace glifistore::storage::paged
