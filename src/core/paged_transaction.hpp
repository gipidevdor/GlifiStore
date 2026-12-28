// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_catalog_writer.hpp"
#include "core/state.hpp"
#include "execution/paged_dml.hpp"

#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>

namespace glifistore::detail {

struct PreparedPagedWrite {
    PagedCatalogCommitPlan plan;
    PagedCatalogExtent extent;
};

/// Borrow under exclusive file and writer ownership, until the caller replaces the checkpoint.
[[nodiscard]] const PagedCatalogExtent*
current_measured_extent(const storage::paged::File& file, const PagedCheckpointCache& cache,
                        std::uint64_t allowance = kCurrentCatalogPageLimit) noexcept;

/// Own all acknowledged changed tables from one durable transaction's retained root.
class PagedWorkingCatalog {
    struct State;

  public:
    /// Adopt a prepared private state. Only the factory can construct that state.
    explicit PagedWorkingCatalog(std::unique_ptr<State>) noexcept;
    PagedWorkingCatalog(const PagedWorkingCatalog&) = delete;
    PagedWorkingCatalog& operator=(const PagedWorkingCatalog&) = delete;
    ~PagedWorkingCatalog();

    [[nodiscard]] static Result<std::shared_ptr<PagedWorkingCatalog>>
    open(const storage::paged::File& file, std::shared_ptr<const storage::paged::RootEpoch> epoch,
         const PagedCatalogExtent* checked = nullptr, PagedCheckpointCache* cache = nullptr);

    [[nodiscard]] Result<QueryResult> stage(const sql::Statement& statement,
                                            std::span<const Value> parameters,
                                            PagedTableBindingCache& bindings,
                                            bool* bounded_primary_write = nullptr,
                                            const QueryResult* selected = nullptr);

    [[nodiscard]] Result<void> stage_consolidation(std::set<std::string, std::less<>>& observed,
                                                   bool inspect_overlays);

    /// Resolve a complete private source. The borrower serializes access for the entire query.
    [[nodiscard]] std::optional<PagedSelectTable> select_table(std::string_view name) const;

    [[nodiscard]] bool empty() const noexcept;

    /// With writer ownership, qualify each member and try the ordinary checkpoint slot once.
    [[nodiscard]] bool allows_private_group(const storage::paged::File& file,
                                            const std::shared_ptr<const storage::paged::RootEpoch>& owner,
                                            const std::set<std::string, std::less<>>& observed,
                                            const PagedWorkingCatalog& first) const noexcept;

    /// Requires the checkpoint mutex. The first member retains the immutable hit after release.
    [[nodiscard]] bool matches_group_checkpoint(const PagedCheckpointCache& slot,
                                                const PagedCatalogExtent* checked) const noexcept;

    /// Under writer authority combine compatible bounded primary mutation histories into one generation.
    /// Pass no cache only when every captured member allows private planning on this same predecessor.
    /// Ordinary planning needs the exclusive file gate. An empty plan delegates the entire group.
    [[nodiscard]] static Result<std::optional<PreparedPagedWrite>>
    plan_group(const storage::paged::File& file, const storage::paged::RootEpoch& latest,
               std::span<const PagedWorkingCatalog* const> members, const PagedCatalogExtent* checked,
               PagedCheckpointCache* cache);

    /// Settle conflicts, merged capacity, and physical staging against the exact current root.
    [[nodiscard]] Result<PreparedPagedWrite> plan_commit(const storage::paged::RootEpoch& latest,
                                                         const std::set<std::string, std::less<>>& observed,
                                                         const PagedCatalogExtent* checked = nullptr,
                                                         PagedCheckpointCache* cache = nullptr,
                                                         bool allow_row_rebase = false) const;

  private:
    std::unique_ptr<State> state_;
};

} // namespace glifistore::detail
