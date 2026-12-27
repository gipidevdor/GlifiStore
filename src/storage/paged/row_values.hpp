// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/rows.hpp"
#include "storage/paged/wire_fields.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace glifistore::storage::paged {

inline constexpr std::size_t kInlineTextBytes = 1024;
inline constexpr std::size_t kMaxRowValueTextBytes = 1024 * 1024;
inline constexpr std::size_t kMaxRowValueColumns = 10000;
inline constexpr std::size_t kMaxRowValueStreamBytes = kMaxRowValueColumns * (5 + kInlineTextBytes);
inline constexpr std::size_t kMaxInlineRowValueStreamBytes = kMaxInlineRowBytes - 8;
inline constexpr std::size_t kInlineBigintCellBytes = 9;
inline constexpr std::uint8_t kInlineBigintCellTag = 1;
inline constexpr std::size_t kMaxInlineBigintRowColumns =
    kMaxInlineRowValueStreamBytes / kInlineBigintCellBytes;
inline constexpr auto kRowValueStreamOwnerColumn = std::uint32_t{0xFFFFFFFF};
static_assert(kMaxRowValueStreamBytes <= kMaxOverflowBytes);

/// Exact inline BIGINT record bytes, or zero when that width has no inline representation.
[[nodiscard]] constexpr std::size_t inline_bigint_row_extent(std::size_t columns) noexcept {
    constexpr auto prefix = kMaxInlineRowBytes - kMaxInlineRowValueStreamBytes;
    return columns != 0 && columns <= kMaxInlineBigintRowColumns ? prefix + kInlineBigintCellBytes * columns
                                                                 : 0;
}

/// Smallest admitted physical record for a compact signed BIGINT row.
[[nodiscard]] constexpr std::size_t compact_bigint_row_extent(std::size_t columns) noexcept {
    constexpr auto prefix = kMaxInlineRowBytes - kMaxInlineRowValueStreamBytes;
    return columns >= 3 && columns <= kMaxInlineBigintRowColumns ? prefix + sizeof(std::uint32_t) * columns
                                                                 : 0;
}

/// A checked narrow record reserves an optional complete exceptional word after its fixed lanes.
[[nodiscard]] constexpr std::size_t narrow_bigint_row_extent(std::size_t columns, bool exceptional) noexcept {
    constexpr auto prefix = kMaxInlineRowBytes - kMaxInlineRowValueStreamBytes;
    return columns >= 8 && columns <= kMaxInlineBigintRowColumns
               ? prefix + sizeof(std::uint16_t) * columns + (exceptional ? sizeof(std::uint64_t) : 0)
               : 0;
}

/// Lower bound for page admission; the actual encoded extent controls the final charge.
[[nodiscard]] constexpr std::size_t minimum_inline_bigint_row_extent(std::size_t columns) noexcept {
    if (const auto narrow = narrow_bigint_row_extent(columns, false); narrow != 0) {
        return narrow;
    }
    if (const auto compact = compact_bigint_row_extent(columns); compact != 0) {
        return compact;
    }
    return inline_bigint_row_extent(columns);
}

enum class RowOverflowLayout { indexed, contiguous };

struct RowValueOverflow {
    std::uint32_t column;
    PageRef ref;
    RowOverflowLayout layout = RowOverflowLayout::indexed;
};

struct EncodedRowValues {
    std::vector<std::byte> record;
    // Empty when the entire typed stream is inline.
    std::vector<std::byte> external_stream;
};

/// Exact encoded stream bytes, used for planning overflow addresses.
[[nodiscard]] Result<std::size_t> measure_row_value_stream(std::span<const Value> values,
                                                           std::span<const Column> schema,
                                                           std::size_t byte_budget);

/// The plan supplies one indexed or contiguous descriptor per large TEXT and an index for an external stream.
/// TEXT refs are in column order. All refs belong to the same admitted commit plan.
[[nodiscard]] Result<EncodedRowValues> encode_row_values(std::span<const Value> values,
                                                         std::span<const Column> schema, PageRef row_page,
                                                         std::span<const RowValueOverflow> overflow,
                                                         std::optional<PageRef> stream_index,
                                                         std::size_t byte_budget);

/// Emit the generic inline record directly from a previously bound all-BIGINT row.
[[nodiscard]] Result<std::vector<std::byte>> encode_inline_bigint_row(std::span<const std::int64_t> values);

/// Fully initialize an exact-size private output span disjoint from the borrowed values.
/// A rejected span is left untouched.
[[nodiscard]] Result<void> encode_inline_bigint_row(std::span<const std::int64_t> values,
                                                    std::span<std::byte> record) noexcept;

/// Emit only canonical tagged BIGINT cells to an exact private stream extent.
[[nodiscard]] Result<void> encode_inline_bigint_cells(std::span<const std::int64_t> values,
                                                      std::span<std::byte> cells) noexcept;

/// A checked, borrowed stream of canonical BIGINT cells. The owner must retain
/// these exact immutable bytes throughout the borrow.
class CheckedInlineBigintStream {
  public:
    [[nodiscard]] static std::optional<CheckedInlineBigintStream> bind(std::span<const std::byte> cells,
                                                                       std::size_t columns) noexcept;

    /// Validate the enclosing inline record and every cell before lending its stream.
    [[nodiscard]] static std::optional<CheckedInlineBigintStream>
    bind_record(std::span<const std::byte> record, std::size_t columns, std::size_t byte_budget) noexcept;

    [[nodiscard]] std::size_t size() const noexcept {
        return cells_.size() / kInlineBigintCellBytes;
    }

    [[nodiscard]] std::span<const std::byte> cells() const noexcept {
        return cells_;
    }

    [[nodiscard]] Result<std::int64_t> at(std::size_t column) const noexcept;

    /// Decode into an exact strided destination disjoint from the borrowed stream.
    /// Reject an invalid extent before changing the destination.
    [[nodiscard]] Result<void> copy_strided(std::span<std::int64_t> output,
                                            std::size_t stride) const noexcept;

  private:
    explicit CheckedInlineBigintStream(std::span<const std::byte> cells) noexcept : cells_(cells) {}

    std::span<const std::byte> cells_;
};

/// Copy the already checked stream into the same ordinary inline record framing.
[[nodiscard]] Result<void> encode_inline_bigint_row(CheckedInlineBigintStream stream,
                                                    std::span<std::byte> record) noexcept;

/// Prepare the optional compact carrier in private exact-size scratch.
/// Decline leaves no reusable record, and may write part of the scratch.
[[nodiscard]] bool try_encode_compact_bigint_row(std::span<const std::int64_t> values,
                                                 std::span<std::byte> record) noexcept;
[[nodiscard]] bool try_encode_compact_bigint_row(CheckedInlineBigintStream values,
                                                 std::span<std::byte> record) noexcept;

/// Prepare the optional narrow carrier in scratch of its maximum extent.
/// Return the exact initialized prefix length or zero on decline.
[[nodiscard]] std::size_t try_encode_narrow_bigint_row(std::span<const std::int64_t> values,
                                                       std::span<std::byte> scratch) noexcept;
[[nodiscard]] std::size_t try_encode_narrow_bigint_row(CheckedInlineBigintStream values,
                                                       std::span<std::byte> scratch) noexcept;

/// Match a canonical tagged expected row against either its exact bytes or a checked compact carrier.
[[nodiscard]] bool matches_expected_row_record(std::span<const std::byte> record,
                                               std::span<const std::byte> expected,
                                               std::span<const Column> schema) noexcept;

/// Decode the exact inline bytes of a row already bound to this many NOT NULL BIGINT columns.
/// A false outcome can have written a private prefix. Use the ordinary decoder on that outcome
/// to preserve its overflow handling and first error. No output escapes until a true result.
[[nodiscard]] bool decode_inline_bigint_row(std::span<const std::byte> record, std::span<std::int64_t> values,
                                            std::size_t byte_budget) noexcept;

/// Validate every tag in an inline NOT NULL BIGINT record and decode only the requested source ordinals.
/// A false outcome can have written a private prefix. Use the complete decoder for the first error.
[[nodiscard]] bool decode_inline_bigint_projection(std::span<const std::byte> record, std::size_t columns,
                                                   std::span<const std::size_t> ordinals,
                                                   std::span<std::int64_t> values,
                                                   std::size_t byte_budget) noexcept;

/// A checked row-major projection, borrowed until either the source page or private scratch changes.
class CheckedBigintRun {
  public:
    [[nodiscard]] static std::optional<CheckedBigintRun> bind(const RowPageView& page,
                                                              const RowRecordRun& run, std::size_t columns,
                                                              std::span<const std::size_t> ordinals,
                                                              std::span<std::int64_t> scratch,
                                                              std::size_t byte_budget) noexcept;

    /// The synchronous consumer visits only rows below count and coordinates below the admitted key width.
    template <typename Visitor>
        requires std::invocable<const Visitor&, std::int64_t (*)(std::size_t, std::size_t), std::size_t>
    [[nodiscard]] std::size_t visit(const Visitor& visitor) const {
        if (!records_.empty()) {
            const auto read = [&](std::size_t lane, std::size_t key) {
                assert(lane < count_ && key < keys_);
                const auto offset = lane * stride_ + offsets_[key];
                return static_cast<std::int64_t>(
                    std::bit_cast<std::int32_t>(wire_fields::get<std::uint32_t>(records_, offset)));
            };
            return visitor(read, count_);
        }
        const auto read = [&](std::size_t lane, std::size_t key) {
            assert(lane < count_ && key < keys_);
            return scratch_[lane * keys_ + key];
        };
        return visitor(read, count_);
    }

    /// The materialized route already placed the selected coordinates in the supplied scratch.
    [[nodiscard]] bool borrowed_records() const noexcept {
        return !records_.empty();
    }

  private:
    CheckedBigintRun(std::size_t count, std::size_t keys) noexcept : count_(count), keys_(keys) {}

    std::size_t count_;
    std::size_t keys_;
    std::span<const std::byte> records_;
    std::span<const std::int64_t> scratch_;
    std::array<std::size_t, 2> offsets_{};
    std::size_t stride_{};
};

/// Decode a checked relative-birth slot interval to private row-major keys.
/// A decline can have written a prefix. Replay the entire interval with the ordinary reader.
[[nodiscard]] bool project_bigint_run(const RowPageView& page, const RowRecordRun& run, std::size_t columns,
                                      std::span<const std::size_t> ordinals, std::span<std::int64_t> output,
                                      std::size_t byte_budget) noexcept;

struct BorrowedInlineText {
    std::string_view text;
    std::size_t stream_bytes;
};

/// Bind bounded NOT NULL TEXT columns and otherwise NOT NULL BIGINT columns.
class InlineTextRowShape {
  public:
    static constexpr std::size_t kMaxTextColumns = 8;
    [[nodiscard]] static std::optional<InlineTextRowShape> bind(std::span<const Column> schema) noexcept;

    [[nodiscard]] bool supports(std::size_t column) const noexcept;

    /// Validate the complete inline stream and lend a selected TEXT for the record bytes' lifetime.
    /// On a decline the owning decoder supplies the ordinary outcome for this checked row witness.
    [[nodiscard]] std::optional<BorrowedInlineText>
    read(std::span<const std::byte> record, std::size_t column, std::size_t byte_budget) const noexcept;

  private:
    struct TextField {
        std::uint16_t column;
        std::uint16_t prefix_bytes;
        std::uint16_t max_text_bytes;
    };

    std::array<TextField, kMaxTextColumns> fields_{};
    std::size_t count_ = 0;
    std::uint16_t suffix_bytes_ = 0;
};

/// Fills the exact output from the same checked snapshot. The buffer is private on any failure.
using RowValueOverflowReader = std::function<Result<void>(PageRef, OverflowOwner, std::span<std::byte>)>;

/// The caller binds the containing row witness before invoking this decoder.
/// The byte budget charges encoded stream bytes and all decoded TEXT bytes.
[[nodiscard]] Result<Row> decode_row_values(std::span<const std::byte> record, std::span<const Column> schema,
                                            PageRef row_page, std::uint64_t table, std::uint64_t row,
                                            std::size_t byte_budget, const RowValueOverflowReader& reader,
                                            const RowValueOverflowReader& contiguous_reader = {});

} // namespace glifistore::storage::paged
