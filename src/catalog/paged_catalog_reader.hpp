// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/column_segment.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/schema.hpp"
#include "storage/paged/table_descriptor.hpp"

#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace glifistore {
class Database;
}

namespace glifistore::storage::paged {
class File;
class RootEpoch;
} // namespace glifistore::storage::paged

namespace glifistore::detail {

struct CatalogState;
class TableColumns;
class PagedCatalogCommitPlan;

struct PagedCatalogReadLimits {
    std::uint64_t max_page_reads = std::numeric_limits<std::uint64_t>::max();
    std::size_t max_tables = 128;
    std::size_t schema_bytes = 64 * 1024 * 1024;
    std::size_t row_bytes = 64 * 1024 * 1024;
    bool verify_primary_keys = true;
    bool verify_ordered_composite_keys = false;
    bool defer_composite_keys = false;
};

struct PagedCatalogTableSummary {
    std::uint64_t live_rows{};
    std::uint64_t tombstones{};
    std::uint64_t primary_keys{};
    bool ordered_composite_keys = false;
    bool counted_directory = false;
};

struct PagedCatalogSummary {
    std::uint64_t tables{};
    std::uint64_t live_rows{};
    std::uint64_t tombstones{};
    std::uint64_t primary_keys{};
    std::uint64_t page_reads{};
    std::uint64_t table_id_high_water{};
};

struct PagedCatalogTableReference {
    std::string name;
    std::uint64_t table_id;
    storage::paged::PageRef descriptor;
    std::optional<storage::paged::CatalogNameOverflow> overflow;
    storage::paged::TableDescriptor table;
    bool compound_key = false;
};

struct PagedCatalogMetadata {
    std::uint64_t table_id_high_water{};
    std::vector<PagedCatalogTableReference> tables;
};

struct PagedCatalogTableExtent {
    std::uint64_t table_id;
    std::size_t rows;
    std::size_t cumulative_cells;
    std::size_t cumulative_bytes;
    bool ordered_composite_keys = false;
    storage::paged::PageRef ranked_directory{};
};

struct PagedCatalogExtent {
    storage::paged::Anchor anchor;
    std::size_t bytes;
    std::size_t cells;
    std::vector<PagedCatalogTableExtent> tables;
};

/// A complete canonical dense table built from one immutable private source.
/// This logical witness is published only after the actual file acknowledges the plan.
struct PagedDenseTableConstruction {
    storage::paged::TableDescriptor table;
    std::size_t rows;
    std::size_t width;
    std::size_t primary;
    std::uint64_t first_row_id;
    std::int64_t first_key;
    std::int64_t last_key;
};

using PagedDenseTableConstructions = std::array<std::optional<PagedDenseTableConstruction>, 4>;

/// The exact pair relation from a complete checked construction or a checked path refinement.
struct PagedPairTableConstruction {
    storage::paged::TableDescriptor table;
    std::size_t rows;
    std::size_t width;
    bool inline_bigints;
};

using PagedPairTableConstructions = std::array<std::optional<PagedPairTableConstruction>, 4>;

/// The current-owner admission cap includes all omitted checked logical reads.
inline constexpr std::uint64_t kCurrentCatalogPageLimit = std::uint64_t{1} << 24;

/// Count the canonical logical catalog under the exact serialized file owner.
/// An unsupported proof requests ordinary catalog recovery.
[[nodiscard]] Result<PagedCatalogExtent>
measure_paged_catalog(const storage::paged::File& file,
                      std::uint64_t page_read_limit = std::numeric_limits<std::uint64_t>::max());

/// Count a retained catalog. The caller separately admits compound keys lacking a strict order proof.
[[nodiscard]] Result<PagedCatalogExtent>
measure_paged_catalog(const storage::paged::File& file, const storage::paged::RootEpoch& snapshot,
                      std::uint64_t page_read_limit = std::numeric_limits<std::uint64_t>::max(),
                      std::uint64_t* measured_pages = nullptr);

/// Each callback borrows the current values for its invocation and may observe a prefix on failure.
/// An omitted callback emits nothing. Counts cover only the requested proofs.
struct PagedCatalogVisitor {
    std::function<Result<void>(const storage::paged::TableDescriptor&,
                               const storage::paged::SchemaDefinition&)>
        table;
    std::function<Result<void>(const storage::paged::TableDescriptor&, std::uint64_t, std::uint64_t,
                               const Row&)>
        row;
    std::function<Result<void>(const storage::paged::TableDescriptor&, const PagedCatalogTableSummary&)>
        finish_table;
};

using PagedCatalogPageReader =
    std::function<Result<void>(storage::paged::PageRef, storage::paged::PageKind, std::span<std::byte>)>;

struct PagedTableReadLimits {
    std::uint64_t max_page_reads = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t max_row_visits = std::numeric_limits<std::uint64_t>::max();
    std::size_t schema_bytes = std::numeric_limits<std::size_t>::max();
    std::size_t row_bytes = std::numeric_limits<std::size_t>::max();
};

/// One completed native directory check under its exact epoch and allowances.
class PagedTextPrimaryGap {
  public:
    PagedTextPrimaryGap(PagedTextPrimaryGap&&) noexcept = default;
    PagedTextPrimaryGap& operator=(PagedTextPrimaryGap&&) noexcept = default;

  private:
    friend class PagedTableCursor;
    static constexpr std::size_t kMaxKeyBytes = 64;

    struct Bound {
        std::array<char, kMaxKeyBytes> bytes{};
        std::size_t size{};

        [[nodiscard]] std::string_view view() const noexcept {
            return {bytes.data(), size};
        }
    };

    PagedTextPrimaryGap() = default;
    [[nodiscard]] bool tighten(std::string_view key, int order) noexcept;
    [[nodiscard]] bool contains(std::string_view key) const noexcept;

    std::weak_ptr<const storage::paged::RootEpoch> epoch_;
    std::uint64_t table_{};
    std::uint64_t directory_reads_{};
    std::uint64_t row_visits_{};
    std::size_t row_bytes_{};
    std::optional<Bound> lower_;
    std::optional<Bound> upper_;
};

/// Retained native SELECT intervals, serialized by the owning file's SQL mutex.
struct PagedTextPrimaryGaps {
    std::array<std::optional<PagedTextPrimaryGap>, 4> gaps{};
    std::size_t next{};
};

/// Bounded binding witnesses owned by one admitted SELECT lane.
class PagedTableBindingCache {
    friend class ::glifistore::Database;
    friend class PagedTableCursor;
    friend class PagedCatalogCommitPlan;
    friend struct PagedTableBindingCacheTestAccess;
    friend Result<void> publish_paged_catalog(storage::paged::File&, const PagedCatalogCommitPlan&,
                                              PagedTableBindingCache*, std::unique_lock<std::shared_mutex>*);
    struct Entry;
    struct PointPages;
    struct PairCensus;

    std::array<std::shared_ptr<const Entry>, 4> entries_{};
    std::shared_ptr<PointPages> point_pages_;
    std::shared_ptr<PairCensus> pair_census_;
    std::size_t next_{};
    std::weak_ptr<const storage::paged::RootEpoch> construction_epoch_;
    PagedDenseTableConstructions constructions_{};
    PagedPairTableConstructions pair_constructions_{};

    /// Called only by the public owner between acknowledged physical reclamation and publication.
    void transfer_reclaimed_census(const std::shared_ptr<const storage::paged::RootEpoch>& before,
                                   const std::shared_ptr<const storage::paged::RootEpoch>& after) noexcept;

    /// Called only by the single-table finisher under exclusive file access after acknowledgement.
    void retain_unmodified_gaps(const std::shared_ptr<const storage::paged::RootEpoch>& before,
                                const std::shared_ptr<const storage::paged::RootEpoch>& after,
                                std::uint64_t modified_table) noexcept;

    /// Only canonical plan publication installs a construction for its acknowledged successor.
    void publish_constructions(const std::shared_ptr<const storage::paged::RootEpoch>& epoch,
                               const PagedDenseTableConstructions& constructions,
                               const PagedPairTableConstructions& pair_constructions) noexcept {
        construction_epoch_ = epoch;
        constructions_ = constructions;
        pair_constructions_ = pair_constructions;
    }

  public:
    PagedTableBindingCache() = default;
    PagedTableBindingCache(const PagedTableBindingCache&) = delete;
    PagedTableBindingCache& operator=(const PagedTableBindingCache&) = delete;
    PagedTableBindingCache(PagedTableBindingCache&&) = delete;
    PagedTableBindingCache& operator=(PagedTableBindingCache&&) = delete;
    ~PagedTableBindingCache() = default;

    /// One writer's private reconstruction. Borrow no lane during the walk.
    class CurrentAudit {
        friend class PagedTableBindingCache;
        friend struct PairCensus;

        struct CheckedRelation {
            storage::paged::TableDescriptor descriptor;
            std::size_t rows;
            std::size_t width;
        };

        explicit CurrentAudit(const std::shared_ptr<PairCensus>& census) noexcept : census_(census) {}

        std::shared_ptr<PairCensus> census_;
        std::vector<CheckedRelation> relations_;
        std::optional<PagedCatalogExtent> extent_;
        std::shared_ptr<const storage::paged::RootEpoch> checked_;

      public:
        CurrentAudit(const CurrentAudit&) = delete;
        CurrentAudit& operator=(const CurrentAudit&) = delete;
        CurrentAudit(CurrentAudit&&) = delete;
        CurrentAudit& operator=(CurrentAudit&&) = delete;
        ~CurrentAudit() = default;

        /// Requires continuous writer ownership. Only a complete recovery can authorize publication.
        [[nodiscard]] Result<void> inspect(const storage::paged::File& file);
        /// Requires exclusive file access again and the same healthy writer.
        [[nodiscard]] Result<std::optional<PagedCatalogExtent>> publish(const storage::paged::File& file) &&;
    };

    /// Capture the optional proof destination under the exclusive file gate.
    [[nodiscard]] CurrentAudit begin_audit() const noexcept {
        return CurrentAudit{pair_census_};
    }

    /// Link a secondary lane to its durable owner's optional absence ring before admitting readers.
    void link_pair_census(PagedTableBindingCache& first_cache) noexcept;

    /// Borrow only writer-published values under shared file access; never share mutable bindings.
    void inherit_constructions(const PagedTableBindingCache& writer_cache) noexcept {
        if (construction_epoch_.owner_before(writer_cache.construction_epoch_) ||
            writer_cache.construction_epoch_.owner_before(construction_epoch_)) {
            construction_epoch_ = writer_cache.construction_epoch_;
            constructions_ = writer_cache.constructions_;
            pair_constructions_ = writer_cache.pair_constructions_;
        }
    }
};

/// Read one bound row-backed table under an immutable append-only epoch.
/// The caller retains all private dependencies and the registered root until destruction.
/// File authority covers every cursor operation and borrow of mutable file state. A quiescent
/// cursor may suspend between settled rows and must recheck health before resuming.
class PagedTableCursor {
    struct Impl;

  public:
    enum class BigintProjection { segment_only, include_row_records };

    enum class DenseBigintStep { end, outside, selected };

    using DenseBigintRange = storage::paged::DenseBigintRange;

    struct ConstructedRange {
        std::size_t live;
        std::size_t begin;
        std::size_t end;

        [[nodiscard]] bool operator==(const ConstructedRange&) const = default;
    };

    struct DenseRangeRows {
        std::size_t width;
        std::vector<std::int64_t> cells;

        [[nodiscard]] std::size_t size() const noexcept {
            assert(width != 0 && cells.size() % width == 0);
            return cells.size() / width;
        }

        [[nodiscard]] std::span<const std::int64_t> row(std::size_t ordinal) const& noexcept {
            assert(ordinal < size());
            return std::span{cells}.subspan(ordinal * width, width);
        }

        std::span<const std::int64_t> row(std::size_t) const&& = delete;
    };

    static constexpr std::size_t kMaxDenseRangeColumns = 32;

    struct CountAdmission {
        std::shared_ptr<const storage::paged::RootEpoch> owner;
        std::uint64_t page_reads;
        std::uint64_t row_visits;
    };

    struct SmallDenseSource {
        std::span<const std::int64_t> cells;
        std::span<const std::uint64_t> row_ids;
    };

    struct TextSelection {
        std::optional<Row> row;
        std::size_t text_bytes;
    };

    struct TextRange {
        std::string_view lower;
        std::string_view upper;
        bool lower_inclusive;
        bool upper_inclusive;
    };

    struct CheckedTextRange {
        std::size_t live;
        std::vector<Row> rows;
    };

    struct MutationPoint {
        std::uint64_t row_id;
        Row values;
    };

    using TextMatcher = std::function<Result<bool>(std::string_view)>;

    /// Resolve catalog and schema only. Directory and record pages remain unread.
    [[nodiscard]] static Result<PagedTableCursor> open(std::shared_ptr<const storage::paged::RootEpoch> epoch,
                                                       std::string_view table, PagedCatalogPageReader reader,
                                                       PagedTableReadLimits limits = {});

    /// Read native record pages directly into private scratch under the same retained owner.
    [[nodiscard]] static Result<PagedTableCursor> open(std::shared_ptr<const storage::paged::RootEpoch> epoch,
                                                       std::string_view table,
                                                       const storage::paged::File& file,
                                                       PagedTableReadLimits limits = {},
                                                       PagedTableBindingCache* bindings = nullptr);

    PagedTableCursor(PagedTableCursor&&) noexcept;
    PagedTableCursor& operator=(PagedTableCursor&&) noexcept;
    PagedTableCursor(const PagedTableCursor&) = delete;
    PagedTableCursor& operator=(const PagedTableCursor&) = delete;
    ~PagedTableCursor();

    /// Borrow the schema for the life of this unmoved cursor.
    [[nodiscard]] const storage::paged::SchemaDefinition& schema() const& noexcept;
    const storage::paged::SchemaDefinition& schema() const&& = delete;

    /// Share the immutable SQL column lookup when retained, or prepare it for this statement.
    [[nodiscard]] TableColumns sql_columns() const;

    /// Return the admitted number of records in the consolidated source prefix.
    [[nodiscard]] std::size_t consolidated_rows() const noexcept;
    [[nodiscard]] std::uint64_t table_id() const noexcept;
    [[nodiscard]] std::uint64_t row_id_high_water() const noexcept;

    /// Identify the actual registered native epoch owner without pinning its lifetime.
    [[nodiscard]] std::weak_ptr<const storage::paged::RootEpoch> registered_epoch() const noexcept;

    /// Reuse native metadata for an admitted dense UPDATE without advancing row traversal.
    [[nodiscard]] Result<std::optional<MutationPoint>>
    probe_mutation_point(const storage::paged::TableDescriptor& expected, const Value& key) const;

    /// Return the unary non-null primary column for an unconsolidated source.
    [[nodiscard]] std::optional<std::size_t> row_only_primary_column() const noexcept;

    /// Borrow the identity of the last successful full row read.
    [[nodiscard]] std::uint64_t last_row_id() const noexcept;

    /// Identify the original physical placement after a successful full row read.
    [[nodiscard]] bool last_row_is_segment() const noexcept;

    /// Probe the checked index after staging all rows. The caller verifies the staged hit or miss.
    [[nodiscard]] Result<std::optional<std::uint64_t>> find_staged_primary_identity(const Value& key);

    /// Decode the next complete row in increasing RowId order. The first error closes the source.
    [[nodiscard]] Result<std::optional<Row>> next();

    /// Reuse a private complete row destination. Its contents are usable only after true.
    [[nodiscard]] Result<bool> next_into(Row& result);

    /// Decode all columns of the next dense BIGINT row into checked, caller-owned scratch.
    [[nodiscard]] Result<bool> next_dense_bigints(std::span<std::int64_t> output);

    /// Return the exact checked locator for private dense consolidation. A retained clean
    /// segment row still validates every reached tile and charges its full ordinary extent.
    /// On that route no output lane is exposed. Dirty rows supply their complete native cells.
    [[nodiscard]] Result<std::optional<storage::paged::RowDirectoryEntry>>
    next_dense_consolidation(std::span<std::int64_t> output, bool materialize);

    /// Return the checked locator and, for a dirty group, the complete typed row. Clean
    /// segment rows still validate their whole reached tiles and exact canonical extent.
    [[nodiscard]] Result<std::optional<storage::paged::RowDirectoryEntry>>
    next_coordinate_consolidation(Row& result, bool materialize);

    using DenseBigintSource =
        std::variant<storage::paged::CheckedInlineBigintStream, std::span<const std::int64_t>>;
    /// Borrow the checked complete inline stream, or decode a reached dense row into scratch.
    /// The borrow expires before the next advancing or rewinding operation, cursor destruction,
    /// or reuse of the output scratch.
    [[nodiscard]] Result<std::optional<DenseBigintSource>>
    next_dense_bigint_source(std::span<std::int64_t> output);

    /// Reuse a complete small named source, or begin optional capture of the ordinary dense walk.
    /// The returned immutable view borrows the binding owner until cursor destruction.
    [[nodiscard]] std::optional<SmallDenseSource> reuse_or_observe_small_dense_source();

    /// Validate the reached row and return its checked key, even on exclusion.
    /// All other output lanes are usable only on selection.
    [[nodiscard]] Result<DenseBigintStep> next_dense_bigints(std::span<std::int64_t> output,
                                                             const DenseBigintRange& range);

    /// Admit ordinary full-source bounds before selecting checked construction or observed coordinates.
    /// An empty requested span means the prepared projection, or all lanes when unprojected.
    [[nodiscard]] std::optional<ConstructedRange>
    constructed_range(const DenseBigintRange& range,
                      std::span<const std::size_t> requested = {}) const noexcept;

    /// Speculate with an independent checked read allowance. Failure leaves the ordinary cursor fresh.
    [[nodiscard]] std::optional<DenseRangeRows>
    read_constructed_range(const DenseBigintRange& range, ConstructedRange selected,
                           std::span<const std::size_t> requested = {}) const;

    /// Observe the admitted primary lane only during a complete ordinary projected scan.
    void observe_projected_bigint_order(std::size_t column) noexcept;

    /// Observe short ascending primary keys during a complete ordinary source scan.
    void observe_text_order(std::size_t column) noexcept;

    /// Attempt a bounded exact interval read using an already completed immutable observation.
    [[nodiscard]] std::optional<CheckedTextRange> read_observed_text_range(std::size_t column,
                                                                           const TextRange& range) const;

    /// Identify an admitted TEXT ordinal of the checked inline shape.
    [[nodiscard]] bool supports_inline_text(std::size_t column) const noexcept;

    /// Advance one checked row. The matcher borrows its already admitted TEXT only during invocation.
    [[nodiscard]] Result<std::optional<TextSelection>> next_inline_text(std::size_t column,
                                                                        const TextMatcher& matches);

    /// Admit compact reads on a durable table with only BIGINT NOT NULL columns.
    [[nodiscard]] bool
    supports_projected_bigints(BigintProjection mode = BigintProjection::segment_only) const noexcept;

    /// On a fresh cursor, own the sorted distinct source ordinals. The list survives rewind.
    [[nodiscard]] Result<void>
    prepare_projected_bigints(std::span<const std::size_t> ordinals,
                              BigintProjection mode = BigintProjection::segment_only);

    /// Return only the prepared cells in ordinal order. The first read error closes the source.
    [[nodiscard]] Result<std::optional<Row>> next_projected_bigints();

    /// Replace the private result with the next prepared row, reusing its capacity.
    /// Borrow the cells only after a true result and until the next use of the destination.
    [[nodiscard]] Result<bool> next_projected_bigints_into(Row& result);

    /// Resolve exactly one prepared nonnullable lane into native scratch.
    /// The value is usable only after a true result.
    [[nodiscard]] Result<bool> next_projected_bigint_into(std::int64_t& result);

    /// Bind signed inclusive endpoints to a fresh sequential BIGINT projection.
    [[nodiscard]] Result<void> prepare_projected_dense_range(const DenseBigintRange& range);

    /// Check the next reached projected row. Only the key is usable upon exclusion.
    [[nodiscard]] Result<DenseBigintStep> next_projected_dense_range(std::span<std::int64_t> output);

    /// Certify that a prefix replay of the completed native single-lane scan fits the remaining allowance.
    [[nodiscard]] bool completed_projected_replay_fits() const noexcept;

    /// Begin a fresh traversal of the same table and epoch with the remaining page allowance.
    [[nodiscard]] Result<void> rewind();

    /// Count checked live locators on a fresh source, without reading any row values.
    [[nodiscard]] Result<std::size_t> count();

    /// Identify the exact native owner and the allowances for a fresh terminal count.
    [[nodiscard]] std::optional<CountAdmission> terminal_count_admission() const;

    /// Borrow the acknowledged canonical cardinality for a terminal count with no cursor replay.
    [[nodiscard]] std::optional<std::size_t> terminal_constructed_count() const;

    /// Resolve the queryable unary BIGINT or TEXT index column on a fresh source.
    [[nodiscard]] std::optional<std::size_t> indexed_primary_column() const noexcept;

    /// Resolve an exact key on a fresh indexed source. The hit, miss or rejection ends the source.
    [[nodiscard]] Result<std::optional<Row>> find_primary(const Value& key);
    /// Admit an exact pair relation from acknowledged construction or independent owner recovery.
    [[nodiscard]] bool has_checked_pair_relation(const storage::paged::TableDescriptor& expected,
                                                 std::size_t rows) const noexcept;

    /// Reuse only an acknowledged complete pair construction under this native owner.
    [[nodiscard]] bool has_checked_pair_construction(const storage::paged::TableDescriptor& expected,
                                                     std::size_t rows) const noexcept;
    [[nodiscard]] bool has_bigint_pair_index() const noexcept;
    [[nodiscard]] Result<std::optional<Row>> find_bigint_pair(std::array<std::int64_t, 2> key);
    /// A terminal SQL probe may settle a conservative complete construction bound.
    [[nodiscard]] Result<std::optional<Row>> find_bigint_pair_terminal(std::array<std::int64_t, 2> key) &&;

    /// Consume the statement cursor. Only a native first traversal can use or supply a gap.
    [[nodiscard]] Result<std::optional<Row>> find_primary(const Value& key, const PagedTextPrimaryGaps& gaps,
                                                          std::optional<PagedTextPrimaryGap>& learned) &&;

  private:
    [[nodiscard]] Result<std::optional<Row>> seek_bigint_pair(std::array<std::int64_t, 2> key, bool terminal);
    template <typename Output>
        requires(std::same_as<Output, Row> || std::same_as<Output, std::int64_t>)
    [[nodiscard]] Result<bool> read_projected(Output& result);

    [[nodiscard]] Result<std::optional<Row>> seek_primary(const Value& key, const PagedTextPrimaryGaps* gaps,
                                                          std::optional<PagedTextPrimaryGap>* learned);

    [[nodiscard]] Result<bool> read_row_into(Row& result, storage::paged::RowDirectoryEntry* entry,
                                             bool materialize);

    [[nodiscard]] Result<DenseBigintStep>
    read_dense_bigints(std::span<std::int64_t> output, const DenseBigintRange* range,
                       std::optional<storage::paged::CheckedInlineBigintStream>* borrowed = nullptr,
                       storage::paged::RowDirectoryEntry* entry = nullptr, bool validate_only = false);

    [[nodiscard]] static Result<PagedTableCursor>
    bind_source(std::shared_ptr<const storage::paged::RootEpoch> epoch, std::string_view table,
                PagedCatalogPageReader reader, PagedTableReadLimits limits,
                const storage::paged::File* native, PagedTableBindingCache* bindings);

    explicit PagedTableCursor(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> impl_;
};

/// Reads a reachable row-backed catalog from one admitted immutable checkpoint or candidate.
/// Roots already belong to this anchor. The callback fills a complete checked image or returns an error.
[[nodiscard]] Result<PagedCatalogSummary> read_paged_catalog(const storage::paged::Anchor& anchor,
                                                             const storage::paged::RootSet& roots,
                                                             PagedCatalogReadLimits limits,
                                                             const PagedCatalogPageReader& reader,
                                                             const PagedCatalogVisitor& visitor = {});

/// Borrows an admitted file. The caller serializes access and keeps the snapshot unchanged through callbacks.
[[nodiscard]] Result<PagedCatalogSummary> read_paged_catalog(const storage::paged::File& file,
                                                             PagedCatalogReadLimits limits = {},
                                                             const PagedCatalogVisitor& visitor = {});

/// Use only with a private staging visitor under the serialized, unchanged native owner.
[[nodiscard]] Result<PagedCatalogSummary> read_paged_consolidation_rows(const storage::paged::File& file,
                                                                        PagedCatalogReadLimits limits,
                                                                        const PagedCatalogVisitor& visitor);

/// Reads checked name, descriptor and schema references without visiting rows or index entries.
/// The returned names own their bytes. The caller retains the file and serializes access.
[[nodiscard]] Result<PagedCatalogMetadata> read_paged_catalog_metadata(const storage::paged::File& file,
                                                                       PagedCatalogReadLimits limits = {});

/// Read checked schema and descriptor references through the retained epoch's page authority.
[[nodiscard]] Result<PagedCatalogMetadata>
read_paged_catalog_metadata(const storage::paged::File& file, const storage::paged::RootEpoch& snapshot,
                            PagedCatalogReadLimits limits = {});

/// Assemble private SQL owners from the checked current V3 catalog. The caller retains the file.
[[nodiscard]] Result<CatalogState> recover_paged_catalog(const storage::paged::File& file);

/// Recover a transaction's retained generation using only pages authorized by that epoch.
[[nodiscard]] Result<CatalogState> recover_paged_catalog(const storage::paged::File& file,
                                                         const storage::paged::RootEpoch& snapshot);

} // namespace glifistore::detail
