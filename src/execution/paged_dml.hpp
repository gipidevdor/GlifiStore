// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "execution/paged_table.hpp"
#include "glifistore/sql/ast.hpp"
#include "storage/paged/schema.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace glifistore::detail {

struct PagedDmlTable {
    const storage::paged::SchemaDefinition& schema;
    StorageMode storage;
    std::size_t rows;
    std::size_t base_rows;
    std::uint64_t row_id_high_water;
    /// True only when the current source has a checked physical column segment.
    bool physical_segment = false;
};

struct PagedDmlPoint {
    Value key;
    std::uint64_t row_id;
    std::size_t ordinal;
    std::optional<std::array<std::int64_t, 2>> pair_key{};
    std::optional<std::array<std::int64_t, 2>> pair_successor{};
};

struct PagedDmlResult {
    std::size_t rows;
    std::size_t base_rows;
    std::size_t old_row_bytes;
    std::size_t row_bytes;
    std::uint64_t row_id_high_water;
    std::uint64_t affected_rows;
    std::optional<PagedDmlPoint> point{};
};

using PagedDmlNextRow = std::function<Result<std::optional<PagedWriteRow>>()>;
using PagedDmlEmitRow = std::function<Result<void>(std::uint64_t, const Row&)>;
using PagedDmlEmitBigints = std::function<Result<void>(std::uint64_t, std::span<const std::int64_t>)>;
using PagedDmlValidate = std::function<Result<void>(const PagedDmlResult&)>;

/// Prepare the entire successor in encounter order and settle its constraints before accepting it.
/// The immutable source yields exactly table.rows rows. The sink is discardable on any failure.
/// If the RowId domain is exhausted, the doomed candidate uses private dense identities while
/// earlier constraint and parameter diagnostics settle. It can never become a valid successor.
[[nodiscard]] Result<PagedDmlResult>
transform_paged_dml(const PagedDmlTable& table, const sql::Statement& statement,
                    std::span<const Value> parameters, const PagedDmlNextRow& next,
                    const PagedDmlEmitRow& emit, const PagedDmlValidate& validate = {},
                    const QueryResult* selected = nullptr);

struct PagedPointUpdate {
    std::optional<PagedWriteRow> row;
    /// Largest cardinality fitting the actual successful assignment and total predicate work.
    std::size_t rebase_rows = 0;
};

struct PagedDmlProbeRow {
    PagedWriteRow row;
    /// An exact live encounter rank permits the ordinary prefix charge, even for variable work.
    std::optional<std::size_t> ordinal;
};

using PagedDmlPrimaryProbe = std::function<Result<std::optional<PagedDmlProbeRow>>(const Value&)>;

/// Return the only nonnullable TEXT payload ordinal of a row-backed BIGINT primary table.
[[nodiscard]] std::optional<std::size_t> paged_inline_text_payload(const PagedDmlTable& source) noexcept;

/// Evaluate an exact unary point UPDATE on an already verified source.
/// The synchronous probe must prove the key and stable identity against that same source.
[[nodiscard]] Result<std::optional<PagedPointUpdate>>
prepare_paged_point_update(const PagedDmlTable& table, const sql::Update& statement,
                           std::span<const Value> parameters, const PagedDmlPrimaryProbe& probe,
                           bool exact_encounter_rank);

struct PagedRangeUpdate {
    std::vector<PagedWriteRow> rows;
    /// Largest cardinality fitting all successful replacements and total range predicate work.
    std::size_t rebase_rows = 0;
};

/// Prepare the exact matching original rows of a bounded primary range.
/// A checked encounter rank preserves replacement work order on gapped RowIds.
/// A declined speculative lookup leaves the ordinary source available.
[[nodiscard]] Result<std::optional<PagedRangeUpdate>>
prepare_paged_range_update(const PagedDmlTable& table, const sql::Update& statement,
                           std::span<const Value> parameters, const PagedDmlPrimaryProbe& probe,
                           std::size_t max_keys, bool exact_encounter_rank = false);

struct PagedPointDelete {
    std::optional<PagedWriteRow> row;
};

/// Bind and charge an exact fixed-width primary equality over a verified row source.
[[nodiscard]] Result<std::optional<PagedPointDelete>>
prepare_paged_point_delete(const PagedDmlTable& table, const sql::Delete& statement,
                           std::span<const Value> parameters, const PagedDmlPrimaryProbe& probe);

struct PagedPairPointMutation {
    std::uint64_t row_id = 0;
    std::array<std::int64_t, 2> original_key{};
    std::optional<PagedWriteRow> replacement;
};

using PagedDmlPairProbe = std::function<Result<std::optional<PagedWriteRow>>(std::array<std::int64_t, 2>)>;

/// Share the exact dense pair predicate admission with the direct DELETE planner.
[[nodiscard]] bool admits_paged_pair_point(const storage::paged::SchemaDefinition& schema,
                                           const sql::Expr& predicate, std::span<const Value> parameters);

/// Condense one exact pair mutation over a verified immutable source into its selected row.
/// The synchronous probe must prove both hits and absences against that complete source.
[[nodiscard]] Result<std::optional<PagedPairPointMutation>>
prepare_paged_pair_point_mutation(const PagedDmlTable& table, const sql::Statement& statement,
                                  std::span<const Value> parameters, const PagedDmlPairProbe& probe);

/// Own the original matches of an admitted bounded, fixed-work primary DELETE range.
[[nodiscard]] Result<std::optional<std::vector<PagedWriteRow>>>
prepare_paged_range_delete(const PagedDmlTable& table, const sql::Delete& statement,
                           std::span<const Value> parameters, const PagedDmlPrimaryProbe& probe,
                           std::size_t max_keys);

/// Append only incoming rows to a private table with an already checked prefix and fitting RowIds.
[[nodiscard]] Result<PagedDmlResult>
extend_paged_insert(const PagedDmlTable& table, const sql::Insert& statement, std::size_t old_row_bytes,
                    std::span<const Value> parameters, const PagedDmlEmitRow& emit,
                    const PagedDmlValidate& validate = {}, const PagedDmlEmitBigints& emit_bigints = {},
                    const QueryResult* selected = nullptr);

using PagedKeyRead = std::function<Result<PagedWriteRow>(std::size_t)>;
/// A checked unary BIGINT source that still admits the whole reached row frame.
using PagedKeyCellRead = std::function<Result<Value>(std::size_t)>;

/// An exact private key-order witness. Strict encounter order needs no scratch file.
class PagedKeyOrder {
  public:
    PagedKeyOrder(PagedKeyOrder&&) noexcept;
    PagedKeyOrder& operator=(PagedKeyOrder&&) noexcept;
    PagedKeyOrder(const PagedKeyOrder&) = delete;
    PagedKeyOrder& operator=(const PagedKeyOrder&) = delete;
    ~PagedKeyOrder();

    [[nodiscard]] std::size_t size() const noexcept {
        return rows_;
    }

    [[nodiscard]] bool encounter_order() const noexcept {
        return !tape_;
    }

    [[nodiscard]] Result<std::size_t> at(std::size_t sorted_ordinal) const;

  private:
    struct Tape;
    PagedKeyOrder(std::size_t rows, std::unique_ptr<Tape> tape) noexcept;

    friend Result<PagedKeyOrder> prepare_paged_key_order(std::span<const Column>,
                                                         std::span<const std::size_t>, std::size_t,
                                                         const PagedKeyRead&, ErrorCode,
                                                         const PagedKeyCellRead*);

    std::size_t rows_;
    std::unique_ptr<Tape> tape_;
};

/// Read a checked immutable source, prove declared key uniqueness, and retain sorted source ordinals.
[[nodiscard]] Result<PagedKeyOrder> prepare_paged_key_order(std::span<const Column> columns,
                                                            std::span<const std::size_t> composite,
                                                            std::size_t count, const PagedKeyRead& read,
                                                            ErrorCode duplicate_code = ErrorCode::constraint,
                                                            const PagedKeyCellRead* cell = nullptr);

/// Extend the same owner's existing strict encounter-order proof by checking its tail and the new rows.
/// A false outcome requests the complete uniqueness proof and supplies no retained order.
[[nodiscard]] Result<bool> proves_paged_key_extension(std::span<const Column> columns,
                                                      std::span<const std::size_t> composite,
                                                      std::size_t prior, std::size_t total,
                                                      const PagedKeyRead& read,
                                                      const PagedKeyCellRead* cell = nullptr);

} // namespace glifistore::detail
