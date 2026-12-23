// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/rows.hpp"
#include "storage/paged/table_descriptor.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>

namespace glifistore::concurrency {
class ParallelExecutor;
}

namespace glifistore::storage::paged {

inline constexpr std::size_t kMaxIncrementalColumnGroups = 8;

struct ColumnSegmentBinding {
    std::uint64_t table;
    std::uint64_t schema_version;
    std::uint64_t segment;

    bool operator==(const ColumnSegmentBinding&) const = default;
};

struct SegmentRowWitness {
    std::uint64_t row_id;
    std::uint64_t version;

    bool operator==(const SegmentRowWitness&) const = default;
};

struct DenseBigintRange {
    std::size_t column;
    std::int64_t lower;
    std::int64_t upper;

    [[nodiscard]] bool contains(std::int64_t value) const noexcept {
        return lower <= value && value <= upper;
    }
};

using SegmentPageReader = std::function<Result<void>(PageRef, PageKind, std::span<std::byte>)>;
using SegmentPageEncoder = std::function<Result<PageImage>(PageRef)>;
using SegmentPageAppender = std::function<Result<PageRef>(const SegmentPageEncoder&)>;
using SegmentWitnessReader = std::function<Result<SegmentRowWitness>(std::uint64_t)>;
using ColumnSegmentBlockSource = std::function<Result<void>(
    std::uint64_t, std::uint32_t, std::span<std::int64_t>, std::span<std::uint64_t>)>;
using BigintSegmentGroupSource = std::function<Result<void>(std::uint64_t, std::span<std::int64_t>)>;

/// Read a checked, nonnullable group into column-major lanes before dispatch.
struct BigintSegmentWorkers {
    concurrency::ParallelExecutor& executor;
    const BigintSegmentGroupSource& read;
};

/// Admit the original BIGINT domain or a bounded mixed exact-coordinate schema.
[[nodiscard]] bool supports_column_segment_schema(std::span<const Column> columns) noexcept;

/// The ordinal width over which a source serves witnesses followed by column tiles.
[[nodiscard]] std::size_t column_segment_group_rows() noexcept;

/// Bound the manifest, witness and single-lane block requests for an increasing replay.
[[nodiscard]] std::uint64_t column_segment_unary_replay_page_bound(std::uint64_t rows) noexcept;

/// Bound the opt-in prepared group and amortize worker admission.
[[nodiscard]] bool supports_parallel_bigint_segment(std::uint64_t row_count, std::size_t columns) noexcept;

/// Bound the full private tail before source traversal. Prepared column carriers may reduce actual pages.
[[nodiscard]] Result<std::uint64_t> column_segment_page_count(std::uint64_t row_count, std::size_t columns);

/// Encode one nonempty segment. The appender invokes each encoder once with a distinct admitted
/// private page reference and retains no callback. A failed operation leaves staged images private.
/// The sources supply identities and exact typed coordinates for each column tile. Nullable tiles start with zeroed bitmap
/// words and mark each non-NULL lane. Nonnullable tiles receive no bitmap.
[[nodiscard]] Result<PageRef> write_column_segment(Identity identity, const ColumnSegmentBinding& owner,
                                                   std::uint64_t row_count, std::span<const Column> columns,
                                                   const SegmentWitnessReader& witness,
                                                   const ColumnSegmentBlockSource& source,
                                                   const SegmentPageAppender& append,
                                                   const BigintSegmentWorkers* workers = nullptr);

/// One checked column segment under a retained externally serialized file owner.
class ColumnSegmentReader {
    struct Impl;

  public:
    /// The schema and page reader remain valid for the reader's lifetime. Open accesses
    /// only the manifest. The table descriptor must be from the admitted anchor.
    [[nodiscard]] static Result<ColumnSegmentReader> open(const Anchor& anchor, const TableDescriptor& table,
                                                          std::span<const Column> columns,
                                                          const SegmentPageReader& reader);

    /// Resolve one owning row in schema order with a fresh reader and bounded group scratch.
    [[nodiscard]] static Result<Row> read_point(const Anchor& anchor, const TableDescriptor& table,
                                                std::span<const Column> columns,
                                                const SegmentPageReader& reader,
                                                const RowDirectoryEntry& entry);

    ColumnSegmentReader(ColumnSegmentReader&&) noexcept;
    ColumnSegmentReader& operator=(ColumnSegmentReader&&) noexcept;
    ColumnSegmentReader(const ColumnSegmentReader&) = delete;
    ColumnSegmentReader& operator=(const ColumnSegmentReader&) = delete;
    ~ColumnSegmentReader();

    [[nodiscard]] std::uint64_t segment_id() const noexcept;
    [[nodiscard]] std::uint64_t row_count() const noexcept;

    /// Admit stable segment ownership with exactly the same group geometry.
    [[nodiscard]] bool supports_group_rewrite(std::uint64_t rows) const noexcept;

    /// Bound only changed terminals, their directory path union and the new manifest.
    /// Dirty group starts are strictly increasing, including every appended/extended group.
    [[nodiscard]] Result<std::uint64_t> group_rewrite_page_count(std::uint64_t rows,
                                                                 std::span<const std::uint64_t> dirty) const;

    /// Retain the checked immutable coordinates of unaffected groups. The consolidator
    /// owns the exact logical proof and dirty rows, including their original versions.
    [[nodiscard]] Result<PageRef> rewrite_groups(std::uint64_t rows, std::span<const std::uint64_t> dirty,
                                                 const SegmentWitnessReader& witness,
                                                 const ColumnSegmentBlockSource& source,
                                                 const SegmentPageAppender& append,
                                                 const BigintSegmentWorkers* workers = nullptr);

    /// Validate every directory and terminal page, including storage hidden by row overrides.
    [[nodiscard]] Result<void> verify_storage();
    [[nodiscard]] Result<void> verify_locator(const RowDirectoryEntry& entry);

    /// Validate the complete reached dense BIGINT tile and witness without reconstructing the row.
    [[nodiscard]] Result<void> verify_dense_row_storage(const RowDirectoryEntry& entry);

    /// Validate every reached coordinate tile and the row witness, returning the exact tagged
    /// catalog cell extent without constructing an owning row.
    [[nodiscard]] Result<std::size_t> verify_coordinate_row_storage(const RowDirectoryEntry& entry);

    /// Require the exact segment, ordinal, RowId and row version before reading a value.
    [[nodiscard]] Result<std::optional<std::int64_t>> value(const RowDirectoryEntry& entry,
                                                            std::size_t column);

    /// Resolve every typed cell in schema order and return an owning SQL row.
    [[nodiscard]] Result<Row> row(const RowDirectoryEntry& entry);

    /// Reuse a complete owning row destination and return its exact canonical catalog cell bytes.
    /// The caller discards the destination's contents on error.
    [[nodiscard]] Result<std::size_t> row_into(const RowDirectoryEntry& entry, Row& result);

    /// Resolve every nonnullable BIGINT lane in schema order, or exclude a checked row by range.
    /// On successful exclusion only the verified range key lane is usable.
    [[nodiscard]] Result<bool> copy_dense_row(const RowDirectoryEntry& entry, std::span<std::int64_t> output,
                                              const DenseBigintRange* range = nullptr);

    /// Bind one bounded sorted projection and its original key before the selective scan.
    [[nodiscard]] Result<void> prepare_dense_range_projection(std::span<const std::size_t> ordinals,
                                                              std::size_t key);

    /// Check demanded blocks in schema order. Exclusion exposes only the checked projected key.
    [[nodiscard]] Result<bool> copy_projected_dense_range_row(const RowDirectoryEntry& entry,
                                                              std::span<std::int64_t> output,
                                                              const DenseBigintRange& range);

    /// Replace the private result with named lanes after checking the exact row witness.
    /// The caller discards the destination's contents on error.
    [[nodiscard]] Result<void> project_row_into(const RowDirectoryEntry& entry,
                                                std::span<const std::size_t> ordinals, Row& result);

    /// Resolve one nonnullable lane through the same checked witness and tile owner.
    [[nodiscard]] Result<std::int64_t> project_bigint(const RowDirectoryEntry& entry, std::size_t column);

  private:
    explicit ColumnSegmentReader(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage::paged
