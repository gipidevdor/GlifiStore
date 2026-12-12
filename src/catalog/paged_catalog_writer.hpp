// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "storage/paged/file.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore::sql {
struct Delete;
struct Update;
} // namespace glifistore::sql

namespace glifistore::detail {

struct CatalogState;
struct Table;

inline constexpr std::size_t kMaxPagedPrimaryPointColumns = 32;

enum class PagedCatalogChange { logical, consolidation };

using PagedCatalogImages =
    std::variant<std::vector<storage::paged::PageImage>, storage::paged::StagedPageImages>;

class PagedCatalogCommitPlan {
  public:
    PagedCatalogCommitPlan(PagedCatalogCommitPlan&&) noexcept = default;
    PagedCatalogCommitPlan& operator=(PagedCatalogCommitPlan&&) noexcept = default;
    PagedCatalogCommitPlan(const PagedCatalogCommitPlan&) = delete;
    PagedCatalogCommitPlan& operator=(const PagedCatalogCommitPlan&) = delete;

    [[nodiscard]] storage::paged::Anchor base() const noexcept {
        return base_;
    }

    [[nodiscard]] storage::paged::Anchor target() const noexcept {
        return target_;
    }

    [[nodiscard]] std::uint64_t page_count() const noexcept {
        return std::visit([](const auto& source) -> std::uint64_t { return source.size(); }, images_);
    }

  private:
    PagedCatalogCommitPlan(const storage::paged::File& owner, storage::paged::Anchor base,
                           storage::paged::Anchor target, PagedCatalogImages images) noexcept
        : owner_(&owner), base_(base), target_(target), images_(std::move(images)) {}

    friend Result<PagedCatalogCommitPlan> plan_catalog_additions(const storage::paged::File&,
                                                                 const CatalogState&);
    friend Result<PagedCatalogCommitPlan> plan_catalog_publication(const storage::paged::File&,
                                                                   const CatalogState&,
                                                                   const std::set<std::string, std::less<>>&,
                                                                   PagedCatalogChange);
    friend Result<std::optional<PagedCatalogCommitPlan>>
    plan_catalog_paged_delete(const storage::paged::File&, std::shared_ptr<const storage::paged::RootEpoch>,
                              const sql::Delete&, std::span<const Value>, std::uint64_t&);
    friend Result<std::optional<PagedCatalogCommitPlan>>
    plan_catalog_paged_update(const storage::paged::File&, std::shared_ptr<const storage::paged::RootEpoch>,
                              const sql::Update&, std::span<const Value>, std::uint64_t&);
    friend Result<std::optional<PagedCatalogCommitPlan>>
    plan_catalog_primary_erase(storage::paged::File&, std::string_view, std::int64_t,
                               std::optional<std::uint64_t>);
    friend Result<std::optional<PagedCatalogCommitPlan>>
    plan_catalog_primary_update(storage::paged::File&, std::string_view, const Table&, const Table&,
                                std::size_t);
    friend Result<std::optional<PagedCatalogCommitPlan>>
    plan_catalog_primary_append(storage::paged::File&, std::string_view, const Table&, const Table&);
    friend Result<void> publish_paged_catalog(storage::paged::File&, const PagedCatalogCommitPlan&);

    const storage::paged::File* owner_;
    storage::paged::Anchor base_;
    storage::paged::Anchor target_;
    PagedCatalogImages images_;
};

/// Prepare typed additions without writing. The retained file must outlive the plan.
/// The caller serializes access to the file during both preparation and publication.
[[nodiscard]] Result<PagedCatalogCommitPlan> plan_catalog_additions(const storage::paged::File& file,
                                                                    const CatalogState& additions);

/// Prepare one validated SQL successor with the caller's exact set of changed tables.
/// The caller owns the SQL commit authority for the file and keeps the catalog immutable.
[[nodiscard]] Result<PagedCatalogCommitPlan>
plan_catalog_publication(const storage::paged::File& file, const CatalogState& candidate,
                         const std::set<std::string, std::less<>>& changed_tables,
                         PagedCatalogChange change = PagedCatalogChange::logical);

/// Prepare an unconditional DELETE or a row-backed unkeyed filter under the current epoch.
/// A disengaged plan leaves affected untouched and requests ordinary transaction execution.
[[nodiscard]] Result<std::optional<PagedCatalogCommitPlan>> plan_catalog_paged_delete(
    const storage::paged::File& file, std::shared_ptr<const storage::paged::RootEpoch> epoch,
    const sql::Delete& statement, std::span<const Value> parameters, std::uint64_t& affected);

/// Prepare row-backed fixed-width non-key changes under the current epoch.
/// A disengaged plan leaves affected untouched and requests ordinary transaction execution.
[[nodiscard]] Result<std::optional<PagedCatalogCommitPlan>> plan_catalog_paged_update(
    const storage::paged::File& file, std::shared_ptr<const storage::paged::RootEpoch> epoch,
    const sql::Update& statement, std::span<const Value> parameters, std::uint64_t& affected);

/// Prepare the checked tombstone, key removal and successor catalog as one commit.
/// A required RowId binds the checked SQL key witness. Without one, an exact miss returns no candidate.
[[nodiscard]] Result<std::optional<PagedCatalogCommitPlan>>
plan_catalog_primary_erase(storage::paged::File& file, std::string_view table, std::int64_t key,
                           std::optional<std::uint64_t> expected_row = std::nullopt);

/// Prepare the replacement of one non-key row in a checked unary BIGINT table.
/// The immutable original and validated successor share the same logical row ordinal and identity.
/// A disengaged result requests ordinary preparation before any file traversal.
[[nodiscard]] Result<std::optional<PagedCatalogCommitPlan>>
plan_catalog_primary_update(storage::paged::File& file, std::string_view table, const Table& before,
                            const Table& after, std::size_t ordinal);

/// Prepare the checked first singleton append through the existing V3 ancestor paths.
/// The immutable original and validated SQL successor share their schema and ordered prefix.
/// A disengaged result requests ordinary catalog publication.
[[nodiscard]] Result<std::optional<PagedCatalogCommitPlan>>
plan_catalog_primary_append(storage::paged::File& file, std::string_view table, const Table& before,
                            const Table& after);

/// Under the same exclusive owner, publish a plan whose base is still current.
[[nodiscard]] Result<void> publish_paged_catalog(storage::paged::File& file,
                                                 const PagedCatalogCommitPlan& plan);

} // namespace glifistore::detail
