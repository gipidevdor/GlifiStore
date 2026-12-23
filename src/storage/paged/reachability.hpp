// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>

namespace glifistore::storage::paged {

using ReachablePageReader = std::function<Result<void>(PageRef, PageKind, std::span<std::byte>)>;

/// A checked live subgraph witness is private to the exclusively held file owner.
class TableReachabilityCache {
  public:
    static constexpr std::size_t kMaxReads = 32'768;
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

    [[nodiscard]] const Witness* find(const Anchor& owner, PageRef descriptor,
                                      std::uint64_t table_id) const noexcept;
    void remember(Witness witness) noexcept;
    /// Only successful publication can overwrite an old address while the owner is healthy.
    void invalidate(std::span<const std::uint64_t> reused) noexcept;

  private:
    std::array<Witness, 4> witnesses_{};
    std::size_t next_{};
};

/// Reuse must re-admit the current allocation boundary and charge the original logical visits.
using ReachableTableReplay = std::function<Result<bool>(const TableReachabilityCache::Witness&)>;

/// Visit each catalog content edge through the supplied checked reader. The catalog scan admits
/// structural ownership and reachability. It does not expose rows or publish a catalog.
[[nodiscard]] Result<void> walk_reachable_content(const Anchor& anchor, const RootSet& roots,
                                                  const ReachablePageReader& read,
                                                  TableReachabilityCache* cache = nullptr,
                                                  const ReachableTableReplay& replay = {});

} // namespace glifistore::storage::paged
