// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "catalog/paged_catalog_reader.hpp"
#include "execution/paged_table.hpp"
#include "glifistore/types.hpp"
#include "storage/paged/file.hpp"

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <shared_mutex>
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

namespace glifistore::concurrency {
class ParallelExecutor;
}

namespace glifistore::detail {

struct CatalogState;
struct PagedCatalogExtent;
struct Table;
class PagedConsolidationPlan;
struct PagedSqlGeneration;
class PagedWorkingCatalog;

inline constexpr std::size_t kMaxPagedPrimaryPointColumns = 32;

enum class PagedCatalogChange { logical, consolidation };

using PagedCatalogImages =
    std::variant<std::vector<storage::paged::PageImage>, storage::paged::StagedPageImages>;
using PagedInsertRowReader = std::function<Result<Row>()>;

/// One checked difference from the exact predecessor table.
struct PagedPointWrite {
    enum class Kind { insert, update, erase, unchanged };

    Kind kind;
    Value key;
    std::uint64_t row_id;
    std::size_t ordinal;
    std::optional<storage::paged::BigintPairKey> pair_key{};
    std::optional<storage::paged::BigintPairKey> pair_successor{};
};

/// One checked row-backed logical placement captured by a private catalog checkpoint.
class PagedRetainedPlacement {
  public:
    [[nodiscard]] const std::shared_ptr<const storage::paged::RootEpoch>& epoch() const noexcept {
        return epoch_;
    }

    [[nodiscard]] const storage::paged::TableDescriptor& predecessor() const noexcept {
        return predecessor_;
    }

    [[nodiscard]] std::size_t rows() const noexcept {
        return rows_;
    }

  private:
    friend class PagedWorkingCatalog;

    PagedRetainedPlacement(std::shared_ptr<const storage::paged::RootEpoch> epoch,
                           storage::paged::TableDescriptor predecessor, std::size_t rows) noexcept
        : epoch_(std::move(epoch)), predecessor_(predecessor), rows_(rows) {}

    std::shared_ptr<const storage::paged::RootEpoch> epoch_;
    storage::paged::TableDescriptor predecessor_;
    std::size_t rows_;
};

/// Exact pure consolidation authority, including placements that rewrite the data graph.
class PagedLayoutRevisionWitness {
  public:
    [[nodiscard]] const std::shared_ptr<const storage::paged::RootEpoch>& epoch() const noexcept {
        return epoch_;
    }

    [[nodiscard]] const storage::paged::TableDescriptor& predecessor() const noexcept {
        return predecessor_;
    }

    [[nodiscard]] std::size_t rows() const noexcept {
        return rows_;
    }

  private:
    friend class PagedWorkingCatalog;

    PagedLayoutRevisionWitness(std::shared_ptr<const storage::paged::RootEpoch> epoch,
                               storage::paged::TableDescriptor predecessor, std::size_t rows) noexcept
        : epoch_(std::move(epoch)), predecessor_(predecessor), rows_(rows) {}

    std::shared_ptr<const storage::paged::RootEpoch> epoch_;
    storage::paged::TableDescriptor predecessor_;
    std::size_t rows_;
};

/// Exact predecessor evidence retained only by the checked sparse transaction owner.
class PagedSparseWriteWitness {
  public:
    [[nodiscard]] const std::shared_ptr<const storage::paged::RootEpoch>& epoch() const noexcept {
        return epoch_;
    }

    [[nodiscard]] const storage::paged::TableDescriptor& predecessor() const noexcept {
        return predecessor_;
    }

    [[nodiscard]] std::size_t rows() const noexcept {
        return rows_;
    }

  private:
    friend class PagedWorkingCatalog;

    PagedSparseWriteWitness(std::shared_ptr<const storage::paged::RootEpoch> epoch,
                            storage::paged::TableDescriptor predecessor, std::size_t rows) noexcept
        : epoch_(std::move(epoch)), predecessor_(predecessor), rows_(rows) {}

    std::shared_ptr<const storage::paged::RootEpoch> epoch_;
    storage::paged::TableDescriptor predecessor_;
    std::size_t rows_;
};

/// Capability minted after one checked private pair mutation with a verified predecessor relation.
class PagedPairMutationWitness {
  public:
    [[nodiscard]] const std::shared_ptr<const storage::paged::RootEpoch>& epoch() const noexcept {
        return epoch_;
    }

    [[nodiscard]] const storage::paged::TableDescriptor& predecessor() const noexcept {
        return predecessor_;
    }

    [[nodiscard]] std::size_t rows() const noexcept {
        return rows_;
    }

    [[nodiscard]] std::uint64_t row_id() const noexcept {
        return row_id_;
    }

    [[nodiscard]] storage::paged::BigintPairKey key() const noexcept {
        return key_;
    }

    [[nodiscard]] std::optional<storage::paged::BigintPairKey> successor() const noexcept {
        return successor_;
    }

    [[nodiscard]] bool bounded_source() const noexcept {
        return bounded_source_;
    }

    /// The bounded UPDATE owns its exact replacement independently of the lazy source.
    [[nodiscard]] const PagedWriteRow* prepared_row() const noexcept {
        return prepared_row_ ? &*prepared_row_ : nullptr;
    }

  private:
    friend class PagedWorkingCatalog;

    PagedPairMutationWitness(std::shared_ptr<const storage::paged::RootEpoch> epoch,
                             storage::paged::TableDescriptor predecessor, std::size_t rows,
                             std::uint64_t row_id, storage::paged::BigintPairKey key,
                             std::optional<storage::paged::BigintPairKey> successor = {},
                             bool bounded_source = false,
                             std::optional<PagedWriteRow> prepared_row = {}) noexcept
        : epoch_(std::move(epoch)), predecessor_(predecessor), rows_(rows), row_id_(row_id), key_(key),
          successor_(successor), bounded_source_(bounded_source), prepared_row_(std::move(prepared_row)) {}

    std::shared_ptr<const storage::paged::RootEpoch> epoch_;
    storage::paged::TableDescriptor predecessor_;
    std::size_t rows_;
    std::uint64_t row_id_;
    storage::paged::BigintPairKey key_;
    std::optional<storage::paged::BigintPairKey> successor_;
    bool bounded_source_;
    std::optional<PagedWriteRow> prepared_row_;
};

inline constexpr std::size_t kMaxSparseUpdateBatch = 64;

struct PagedSparseUpdatedRow {
    std::int64_t key;
    std::uint64_t row_id;
    std::reference_wrapper<const Row> replacement;
};

struct PagedSparseCurrentRow {
    std::uint64_t row_id;
    std::reference_wrapper<const Row> values;
};

/// The original and current sides of one admitted key edit. Current rows outlive planning.
struct PagedSparseNetEdit {
    std::int64_t key;
    std::optional<std::uint64_t> original;
    std::optional<PagedSparseCurrentRow> successor;
};

/// Use the same physical placement rule as the ordinary complete replacement.
[[nodiscard]] bool retains_row_placement(const storage::paged::TableDescriptor& predecessor,
                                         std::size_t live_rows, std::span<const Column> columns);
/// Determine whether the checked schema and row extent admit a physical column segment.
[[nodiscard]] bool admits_paged_column_placement(std::size_t rows, std::span<const Column> columns);

/// Borrows the caller's checked and immutable successor through synchronous planning.
struct PagedTableWrite {
    std::string_view name;
    std::span<const Column> columns;
    std::span<const std::size_t> primary_key_columns;
    StorageMode storage;
    std::uint64_t row_id_high_water;
    std::size_t consolidated_rows;
    std::size_t row_count;
    std::function<Result<PagedWriteRow>(std::size_t)> read;
    /// Required for a nonempty unary index. Each invocation returns an original row ordinal.
    std::function<Result<std::size_t>(std::size_t)> read_key_ordinal;
    std::optional<PagedPointWrite> point{};
    /// Optional sole row owner, in place of the ordinary row callback. It
    /// outlives this planning call and enables checked dense stream borrows.
    const PagedTableBuffer* private_rows = nullptr;
    /// An admitted placement-only source has neither a row nor a key callback.
    const PagedRetainedPlacement* retained_placement = nullptr;
    /// Direct sparse preparation and exact predecessor/row-count authority.
    const PagedSparseWriteWitness* sparse_witness = nullptr;
    /// Ordered unchanged-key replacements owned by the exact private write set.
    std::span<const PagedSparseUpdatedRow> sparse_updates{};
    /// Strictly key-ordered original and current witnesses for mixed net edits.
    std::span<const PagedSparseNetEdit> sparse_net_edits{};
    /// Minted only by exact private consolidation, never by logical DML.
    const PagedLayoutRevisionWitness* layout_revision = nullptr;
    /// One exact verified predecessor and selected compound mutation, when available.
    const PagedPairMutationWitness* pair_witness = nullptr;

    [[nodiscard]] Result<PagedWriteRow> read_row(std::size_t ordinal) const {
        return private_rows ? private_rows->read(ordinal) : read(ordinal);
    }
};

/// A checked construction or exact path-copy of one directory in a private plan.
/// Only acknowledged publication may transfer the corresponding rank authority.
struct PagedDirectoryRankCandidate {
    std::uint64_t table_id;
    storage::paged::PageRef directory;
    bool complete_construction;
};

/// Synchronous proof borrowed only while the checked private transaction owns this exact catalog.
class PagedReplacementInventory {
  public:
    PagedReplacementInventory(const PagedReplacementInventory&) = delete;
    PagedReplacementInventory& operator=(const PagedReplacementInventory&) = delete;

    [[nodiscard]] const PagedCatalogMetadata*
    for_epoch(const storage::paged::RootEpoch& latest) const noexcept {
        return epoch_ == std::addressof(latest) ? metadata_ : nullptr;
    }

  private:
    friend class PagedWorkingCatalog;

    PagedReplacementInventory(const storage::paged::RootEpoch& epoch,
                              const PagedCatalogMetadata& metadata) noexcept
        : epoch_(std::addressof(epoch)), metadata_(std::addressof(metadata)) {}

    const storage::paged::RootEpoch* epoch_;
    const PagedCatalogMetadata* metadata_;
};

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

    /// Issued only by direct plans that keep every other existing table reference unchanged.
    struct DirectMutation {
        std::uint64_t table_id;
        std::size_t visited;
        std::size_t removed;
        std::size_t width;
        std::size_t removed_bytes = 0;
    };

    [[nodiscard]] std::optional<DirectMutation> direct_mutation() const noexcept {
        return direct_mutation_;
    }

    using PlacementTables = std::bitset<PagedCatalogReadLimits{}.max_tables>;

    /// Exact existing identities written with unchanged requested layouts. Empty declines transfer.
    [[nodiscard]] PlacementTables placement_changes() const noexcept {
        if (!direct_mutation_) {
            return replacements_;
        }
        PlacementTables changed;
        const auto id = direct_mutation_->table_id;
        if (id != 0 && id <= changed.size()) {
            changed[static_cast<std::size_t>(id - 1)] = true;
        }
        return changed;
    }

    /// Full physical coverage, with bit TableId - 1 for each exempt ROW table.
    [[nodiscard]] std::optional<PlacementTables> complete_placement() const noexcept {
        return complete_placement_;
    }

    [[nodiscard]] PlacementTables placed_columns() const noexcept {
        return placed_columns_;
    }

    [[nodiscard]] std::uint64_t page_count() const noexcept {
        return std::visit([](const auto& source) -> std::uint64_t { return source.size(); }, images_);
    }

    [[nodiscard]] const PagedDenseTableConstructions& constructions() const& noexcept {
        return constructions_;
    }

    const PagedDenseTableConstructions& constructions() const&& = delete;

    [[nodiscard]] const PagedPairTableConstructions& pair_constructions() const& noexcept {
        return pair_constructions_;
    }

    const PagedPairTableConstructions& pair_constructions() const&& = delete;

    [[nodiscard]] std::span<const PagedDirectoryRankCandidate> ranked_directories() const noexcept {
        return ranked_directories_;
    }

  private:
    PagedCatalogCommitPlan(const storage::paged::File& owner, storage::paged::Anchor base,
                           storage::paged::Anchor target, PagedCatalogImages images,
                           PagedDenseTableConstructions constructions = {},
                           std::vector<PagedDirectoryRankCandidate> ranked_directories = {},
                           PagedPairTableConstructions pair_constructions = {}) noexcept
        : owner_(&owner), base_(base), target_(target), images_(std::move(images)),
          constructions_(constructions), ranked_directories_(std::move(ranked_directories)),
          pair_constructions_(pair_constructions) {}

    friend Result<PagedCatalogCommitPlan> plan_catalog_additions(const storage::paged::File&,
                                                                 const CatalogState&);
    friend Result<PagedCatalogCommitPlan> plan_catalog_paged_create(const storage::paged::File&,
                                                                    const storage::paged::RootEpoch&,
                                                                    const CatalogState&, std::uint64_t&);
    friend Result<PagedCatalogCommitPlan> plan_catalog_publication(const storage::paged::File&,
                                                                   const CatalogState&,
                                                                   const std::set<std::string, std::less<>>&,
                                                                   PagedCatalogChange);
    friend Result<PagedCatalogCommitPlan> plan_paged_consolidation_commit(const storage::paged::File&,
                                                                          const PagedConsolidationPlan&,
                                                                          concurrency::ParallelExecutor*);
    friend Result<PagedCatalogCommitPlan> plan_paged_table_replacements(const storage::paged::File&,
                                                                        const storage::paged::RootEpoch&,
                                                                        std::span<const PagedTableWrite>,
                                                                        const PagedReplacementInventory*);
    friend Result<PagedCatalogCommitPlan>
    plan_catalog_paged_insert(const storage::paged::File&, std::shared_ptr<const storage::paged::RootEpoch>,
                              std::string_view, std::size_t, std::size_t, const PagedInsertRowReader&);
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
    friend Result<void> publish_paged_catalog(storage::paged::File&, const PagedCatalogCommitPlan&,
                                              PagedTableBindingCache*, std::unique_lock<std::shared_mutex>*);
    friend Result<void> publish_paged_catalog(storage::paged::File&, PagedCatalogCommitPlan&&,
                                              PagedTableBindingCache*, std::unique_lock<std::shared_mutex>*);
    [[nodiscard]] static Result<void> publish_checked(storage::paged::File&, const PagedCatalogCommitPlan&,
                                                      storage::paged::StagedPageImages*,
                                                      PagedTableBindingCache*,
                                                      std::unique_lock<std::shared_mutex>*);

    const storage::paged::File* owner_;
    storage::paged::Anchor base_;
    storage::paged::Anchor target_;
    PagedCatalogImages images_;
    PagedDenseTableConstructions constructions_{};
    std::vector<PagedDirectoryRankCandidate> ranked_directories_;
    PagedPairTableConstructions pair_constructions_{};
    std::optional<DirectMutation> direct_mutation_;
    PlacementTables replacements_{};
    std::optional<PlacementTables> complete_placement_;
    PlacementTables placed_columns_{};
};

/// A checked row-ordered typed source without assigned durable page addresses.
class PagedConsolidationPlan {
  public:
    PagedConsolidationPlan(PagedConsolidationPlan&&) noexcept;
    PagedConsolidationPlan& operator=(PagedConsolidationPlan&&) noexcept;
    PagedConsolidationPlan(const PagedConsolidationPlan&) = delete;
    PagedConsolidationPlan& operator=(const PagedConsolidationPlan&) = delete;
    ~PagedConsolidationPlan();

    /// Only the writer holding the inspected generation may consume this result.
    [[nodiscard]] bool verified_noop() const noexcept;
    [[nodiscard]] bool has_parallel_work() const noexcept;

  private:
    struct Impl;
    explicit PagedConsolidationPlan(std::unique_ptr<Impl> impl) noexcept;

    friend Result<std::optional<PagedConsolidationPlan>>
    prepare_paged_consolidation(const storage::paged::File&, std::shared_ptr<const storage::paged::RootEpoch>,
                                const PagedCatalogExtent*, const PagedSqlGeneration*);
    friend Result<PagedCatalogCommitPlan> plan_paged_consolidation_commit(const storage::paged::File&,
                                                                          const PagedConsolidationPlan&,
                                                                          concurrency::ParallelExecutor*);
    std::unique_ptr<Impl> impl_;
};

/// Prepare the full supported consolidation request under the serialized file owner.
/// A disengaged result delegates the request to ordinary consolidation.
/// An engaged verified no-op must be consumed immediately under that same writer.
/// A checked extent must belong to this file and is reusable only at the retained anchor.
/// The optional writer-owned publication is borrowed only during preparation.
[[nodiscard]] Result<std::optional<PagedConsolidationPlan>> prepare_paged_consolidation(
    const storage::paged::File& file, std::shared_ptr<const storage::paged::RootEpoch> epoch,
    const PagedCatalogExtent* checked = nullptr, const PagedSqlGeneration* publication = nullptr);

/// Recheck selected table revisions and assign durable addresses against the latest checkpoint.
[[nodiscard]] Result<PagedCatalogCommitPlan>
plan_paged_consolidation_commit(const storage::paged::File& file, const PagedConsolidationPlan& prepared,
                                concurrency::ParallelExecutor* workers = nullptr);

/// Prepare typed additions without writing. The retained file must outlive the plan.
/// The caller serializes access to the file during both preparation and publication.
[[nodiscard]] Result<PagedCatalogCommitPlan> plan_catalog_additions(const storage::paged::File& file,
                                                                    const CatalogState& additions);

/// Prepare one checked empty table under the current serialized and registered epoch.
/// The issued TableId changes only after the complete private candidate is ready.
[[nodiscard]] Result<PagedCatalogCommitPlan> plan_catalog_paged_create(const storage::paged::File& file,
                                                                       const storage::paged::RootEpoch& epoch,
                                                                       const CatalogState& additions,
                                                                       std::uint64_t& issued_table_id);

/// Prepare one validated SQL successor with the caller's exact set of changed tables.
/// The caller owns the SQL commit authority for the file and keeps the catalog immutable.
[[nodiscard]] Result<PagedCatalogCommitPlan>
plan_catalog_publication(const storage::paged::File& file, const CatalogState& candidate,
                         const std::set<std::string, std::less<>>& changed_tables,
                         PagedCatalogChange change = PagedCatalogChange::logical);

/// Prepare one WAL plan under the serialized current owner. Write names are strictly increasing.
/// The caller checks dependencies, logical capacity, key constraints and callback ownership before planning.
[[nodiscard]] Result<PagedCatalogCommitPlan>
plan_paged_table_replacements(const storage::paged::File& file, const storage::paged::RootEpoch& latest,
                              std::span<const PagedTableWrite> writes,
                              const PagedReplacementInventory* inventory = nullptr);

/// Prepare a checked keyless append. The caller has settled logical SQL errors and catalog limits.
/// The synchronous reader supplies exactly the admitted rows under the current serialized epoch.
[[nodiscard]] Result<PagedCatalogCommitPlan>
plan_catalog_paged_insert(const storage::paged::File& file,
                          std::shared_ptr<const storage::paged::RootEpoch> epoch, std::string_view table,
                          std::size_t existing_rows, std::size_t added_rows,
                          const PagedInsertRowReader& read_row);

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
                                                 const PagedCatalogCommitPlan& plan,
                                                 PagedTableBindingCache* bindings = nullptr,
                                                 std::unique_lock<std::shared_mutex>* read_gate = nullptr);
/// Release a solely owned staged image source after its final physical transfer.
[[nodiscard]] Result<void> publish_paged_catalog(storage::paged::File& file, PagedCatalogCommitPlan&& plan,
                                                 PagedTableBindingCache* bindings = nullptr,
                                                 std::unique_lock<std::shared_mutex>* read_gate = nullptr);

} // namespace glifistore::detail
