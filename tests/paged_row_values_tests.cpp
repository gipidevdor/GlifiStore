// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/core/codec.hpp"
#include "storage/paged/row_values.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace paged = glifistore::storage::paged;
using glifistore::Column;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::SqlType;
using glifistore::Value;

constexpr paged::PageRef kRowPage{4, 3};
constexpr std::uint64_t kTable = 2;
constexpr std::uint64_t kRow = 70;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    require(result.has_value(), result ? "" : result.error().message);
    return std::move(*result);
}

/// Requires the checked error code so a different failure does not satisfy the witness.
template <typename T> void rejects(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Compare compact signed carriers, native group boundaries and ordinary logical budgets.
void compact_bigint_lanes() {
    constexpr auto smallest = std::numeric_limits<std::int32_t>::min();
    constexpr auto largest = std::numeric_limits<std::int32_t>::max();
    constexpr auto poison = std::byte{0xff};
    constexpr std::array<std::size_t, 9> widths{3, 4, 5, 7, 8, 9, 17, 30, paged::kMaxInlineBigintRowColumns};
    for (const auto width : widths) {
        std::vector<std::int64_t> integers(width, -1);
        integers.front() = smallest;
        integers[1] = largest;
        integers.back() = 0;
        const std::vector<Column> columns(width, Column{"integer", SqlType::bigint, false, false});
        const std::vector<Value> values(integers.begin(), integers.end());
        const auto tagged = take(paged::encode_inline_bigint_row(integers));
        const auto extent = paged::compact_bigint_row_extent(width);
        const auto logical = width * paged::kInlineBigintCellBytes;
        std::vector<std::byte> bytes(extent + 2, poison);
        const auto record = std::span{bytes}.subspan(1, extent);
        require(paged::try_encode_compact_bigint_row(integers, record) && record[4] == std::byte{2} &&
                    bytes.front() == poison && bytes.back() == poison && extent == 8 + width * 4,
                "signed lanes fill only the admitted unaligned compact wire extent");
        for (std::size_t column = 0; column < width; ++column) {
            const auto bits =
                glifistore::core::read_le<std::uint32_t>(record.subspan(8 + 4 * column).first<4>());
            require(std::bit_cast<std::int32_t>(bits) == integers[column], "canonical signed lane bytes");
        }
        const auto checked = paged::CheckedInlineBigintStream::bind_record(tagged, width, logical);
        std::vector<std::byte> copied(extent);
        require(checked && paged::try_encode_compact_bigint_row(*checked, copied) &&
                    std::ranges::equal(record, copied),
                "borrowed tagged and native span encoders agree on exact compact bytes");
        std::vector<std::int64_t> output(width);
        require(paged::decode_inline_bigint_row(record, output, logical) && output == integers,
                "native widening preserves signed endpoints, unaligned wire and scalar tails");
        const std::array<std::size_t, 3> ordinals{width - 1, 0, 1};
        std::array<std::int64_t, 3> projection{};
        require(paged::decode_inline_bigint_projection(record, width, ordinals, projection, logical) &&
                    projection == std::array<std::int64_t, 3>{0, smallest, largest},
                "compact projection preserves arbitrary admitted ordinal order and signed endpoints");
        require(!paged::CheckedInlineBigintStream::bind_record(record, width, logical),
                "compact physical bytes cannot be borrowed as a tagged stream");
        require(take(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, logical, {})).values ==
                    values,
                "ordinary owning decode sees the exact logical BIGINT row");
        rejects(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, logical - 1, {}),
                ErrorCode::limit, "physical compression preserves the original logical byte budget");
        require(!paged::decode_inline_bigint_row(record, output, logical - 1) &&
                    !paged::decode_inline_bigint_projection(record, width, ordinals, projection, logical - 1),
                "dense and projection paths preserve the same logical allowance");
        auto nullable = columns;
        nullable.back().nullable = true;
        rejects(paged::decode_row_values(record, nullable, kRowPage, kTable, kRow, logical, {}),
                ErrorCode::corruption, "compact row rejects an ineligible nullable schema");
        auto malformed = copied;
        malformed[5] = std::byte{1};
        rejects(paged::decode_row_values(malformed, columns, kRowPage, kTable, kRow, logical, {}),
                ErrorCode::corruption, "compact carrier reserves every unassigned prefix byte");
        rejects(paged::decode_row_values(record.first(record.size() - 1), columns, kRowPage, kTable, kRow,
                                         logical, {}),
                ErrorCode::corruption, "a truncated compact row rejects before reading a lane");
        require(paged::matches_expected_row_record(record, tagged, columns) &&
                    !paged::matches_expected_row_record(record, tagged, nullable),
                "a checked compact record qualifies the same canonical mutation witness");
        integers.back() = static_cast<std::int64_t>(largest) + 1;
        const auto different = take(paged::encode_inline_bigint_row(integers));
        require(!paged::matches_expected_row_record(record, different, columns) &&
                    !paged::try_encode_compact_bigint_row(integers, copied),
                "a changed full-range lane cannot match or enter compact storage");
        const auto full = paged::CheckedInlineBigintStream::bind_record(different, width, logical);
        require(full && !paged::try_encode_compact_bigint_row(*full, copied),
                "a full-range tagged stream declines the compact path");
        integers.front() = static_cast<std::int64_t>(smallest) - 1;
        integers.back() = 1;
        require(!paged::try_encode_compact_bigint_row(integers, copied),
                "negative overflow of the first native pair declines compact storage");
    }
}

/// Compare a noninitial packed key run against the independent single-record decoder.
void compact_bigint_run() {
    constexpr paged::Identity identity{11, 12};
    constexpr std::size_t width = 3;
    constexpr auto budget = width * paged::kInlineBigintCellBytes;
    constexpr auto packing = paged::RowPagePacking::relative_birth;
    constexpr paged::RowRecordRun run{{kRowPage, 2}, kRow + 1, kRowPage.birth, 4};
    constexpr std::array<std::size_t, 2> keys{2, 0};
    constexpr std::array<std::size_t, 1> unary{2};
    constexpr auto lowest = std::numeric_limits<std::int32_t>::min();
    constexpr auto highest = std::numeric_limits<std::int32_t>::max();
    constexpr std::array<std::int64_t, 5> last{31, lowest, -1, 0, highest};
    std::array<std::array<std::byte, paged::compact_bigint_row_extent(width)>, last.size()> bytes{};
    std::vector<paged::RowRecordImage> records;
    for (std::size_t i = 0; i < last.size(); ++i) {
        const std::array cells{static_cast<std::int64_t>(i), std::int64_t{-29}, last[i]};
        require(paged::try_encode_compact_bigint_row(cells, bytes[i]), "the run admits signed compact cells");
        records.push_back({kRow + i, kRowPage.birth, bytes[i]});
    }
    const auto encode = [&] {
        return take(paged::encode_row_page(kRowPage, identity, kTable, 1, records, packing));
    };
    const auto check = [&](const paged::RowPageView& view, std::span<const std::size_t> ordinals) {
        std::array<std::int64_t, 8> output{};
        const auto size = run.count * ordinals.size();
        const auto selected = std::span{output}.first(size);
        require(paged::project_bigint_run(view, run, width, ordinals, selected, budget),
                "a noninitial run admits its exact logical row budget");
        for (std::size_t lane = 0; lane < run.count; ++lane) {
            const auto image = view.record(static_cast<std::uint16_t>(run.first.slot + lane));
            std::array<std::int64_t, 2> expected{};
            const auto values = std::span{expected}.first(ordinals.size());
            require(
                image &&
                    paged::decode_inline_bigint_projection(image->bytes, width, ordinals, values, budget) &&
                    std::ranges::equal(values, selected.subspan(lane * ordinals.size(), ordinals.size())) &&
                    values.front() == last[lane + 1],
                "each signed key follows scalar projection in declaration order");
        }
        require(!paged::project_bigint_run(view, run, width, ordinals, selected.first(size - 1), budget) &&
                    !paged::project_bigint_run(view, run, width, ordinals, selected, budget - 1),
                "short output and insufficient logical bytes independently decline the run");
    };
    const auto page = encode();
    const auto view = take(paged::RowPageView::open(page, kRowPage, identity, kTable, 1));
    check(view, keys);
    check(view, unary);

    bytes.back()[5] = std::byte{1};
    const auto invalid = encode();
    const auto damaged = take(paged::RowPageView::open(invalid, kRowPage, identity, kTable, 1));
    std::array<std::int64_t, 8> output{};
    require(!paged::project_bigint_run(damaged, run, width, keys, output, budget) &&
                !paged::project_bigint_run(damaged, run, width, unary, output, budget),
            "the last reserved byte prevents both compact projections from succeeding");
    bytes.back()[5] = std::byte{0};

    constexpr std::array<std::int64_t, width> middle{2, -29, -1};
    const auto ordinary = take(paged::encode_inline_bigint_row(middle));
    records[2].bytes = ordinary;
    const auto mixed = encode();
    const auto fallback = take(paged::RowPageView::open(mixed, kRowPage, identity, kTable, 1));
    check(fallback, keys);
    check(fallback, unary);
}

/// Compare native and checked-tagged strategies at every exceptional coordinate of representative widths.
void narrow_bigint_lanes() {
    constexpr auto smallest = std::numeric_limits<std::int16_t>::min();
    constexpr auto largest = std::numeric_limits<std::int16_t>::max();
    constexpr auto poison = std::byte{0xff};
    constexpr std::array<std::size_t, 5> widths{8, 9, 11, 17, 30};
    for (const auto width : widths) {
        const auto capacity = paged::narrow_bigint_row_extent(width, true);
        const auto logical = width * paged::kInlineBigintCellBytes;
        const std::vector<Column> columns(width, Column{"integer", SqlType::bigint, false, false});
        std::vector<std::int64_t> integers(width);
        for (std::size_t ordinal = 0; ordinal <= width; ++ordinal) {
            for (std::size_t column = 0; column < width; ++column) {
                integers[column] = column % 2 == 0 ? smallest : largest;
            }
            if (ordinal != 0) {
                integers[ordinal - 1] = ordinal % 2 == 0 ? std::numeric_limits<std::int64_t>::min()
                                                         : std::numeric_limits<std::int64_t>::max();
            }
            std::vector<std::byte> bytes(capacity + 2, poison);
            const auto scratch = std::span{bytes}.subspan(1, capacity);
            const auto written = paged::try_encode_narrow_bigint_row(integers, scratch);
            require(written == 8 + 2 * width + (ordinal == 0 ? 0 : 8) && bytes.front() == poison &&
                        bytes.back() == poison,
                    "narrow encoding admits only its exact unaligned physical prefix");
            const auto record = scratch.first(written);
            require(record[4] == std::byte{3} && record[7] == std::byte{0} &&
                        glifistore::core::read_le<std::uint16_t>(record.subspan(5).first<2>()) == ordinal,
                    "one-based exceptional ordinal is exact in the new carrier");
            for (std::size_t column = 0; column < width; ++column) {
                const auto bits =
                    glifistore::core::read_le<std::uint16_t>(record.subspan(8 + 2 * column).first<2>());
                require(std::bit_cast<std::int16_t>(bits) == (column + 1 == ordinal ? 0 : integers[column]),
                        "independent signed lane bytes and exceptional placeholder agree");
            }
            const auto tagged = take(paged::encode_inline_bigint_row(integers));
            const auto checked = paged::CheckedInlineBigintStream::bind_record(tagged, width, logical);
            std::vector<std::byte> copied(capacity, poison);
            require(checked && paged::try_encode_narrow_bigint_row(*checked, copied) == written &&
                        std::ranges::equal(record, std::span{copied}.first(written)),
                    "checked tagged source and native source produce identical canonical bytes");
            std::vector<std::int64_t> output(width);
            require(paged::decode_inline_bigint_row(record, output, logical) && output == integers,
                    "native widening recovers exact signed endpoints and exceptional coordinates");
            const std::array<std::size_t, 3> ordinals{width - 1, (ordinal == 0 ? 0 : ordinal - 1), 0};
            std::array<std::int64_t, 3> projection{};
            require(paged::decode_inline_bigint_projection(record, width, ordinals, projection, logical) &&
                        projection == std::array{integers[ordinals[0]], integers[ordinals[1]], integers[0]},
                    "constant-stride projection preserves arbitrary admitted ordinal order");
            require(
                take(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, logical, {})).values ==
                        std::vector<Value>(integers.begin(), integers.end()) &&
                    paged::matches_expected_row_record(record, tagged, columns),
                "ordinary owning decoder and exact tagged witness agree");
            require(
                !paged::CheckedInlineBigintStream::bind_record(record, width, logical) &&
                    !paged::decode_inline_bigint_row(record, output, logical - 1) &&
                    !paged::decode_inline_bigint_projection(record, width, ordinals, projection, logical - 1),
                "narrow modes cannot bypass the original logical byte budget or tagged binding");
            rejects(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, logical - 1, {}),
                    ErrorCode::limit, "physical narrowing preserves logical byte accounting");
            auto nullable = columns;
            nullable.back().nullable = true;
            rejects(paged::decode_row_values(record, nullable, kRowPage, kTable, kRow, logical, {}),
                    ErrorCode::corruption, "narrow carrier requires exact nonnullable BIGINT schema");
            auto malformed = std::vector<std::byte>(record.begin(), record.end());
            malformed[7] = std::byte{1};
            rejects(paged::decode_row_values(malformed, columns, kRowPage, kTable, kRow, logical - 1, {}),
                    ErrorCode::corruption, "malformed prefix precedes a competing short budget");
            malformed.assign(record.begin(), record.end());
            malformed[5] = static_cast<std::byte>(width + 1);
            rejects(paged::decode_row_values(malformed, columns, kRowPage, kTable, kRow, logical, {}),
                    ErrorCode::corruption, "an exceptional ordinal cannot exceed the schema width");
            if (ordinal != 0) {
                malformed.assign(record.begin(), record.end());
                malformed[8 + 2 * (ordinal - 1)] = std::byte{1};
                rejects(paged::decode_row_values(malformed, columns, kRowPage, kTable, kRow, logical, {}),
                        ErrorCode::corruption,
                        "an exceptional lane must have the canonical zero placeholder");
                malformed.assign(record.begin(), record.end());
                std::ranges::fill(std::span{malformed}.last(8), std::byte{0});
                require(!paged::matches_expected_row_record(malformed, tagged, columns),
                        "a noncanonical in-range exceptional word cannot authorize a tagged witness");
                rejects(paged::decode_row_values(malformed, columns, kRowPage, kTable, kRow, logical, {}),
                        ErrorCode::corruption, "an exceptional word must exceed the signed narrow domain");
            }
            rejects(paged::decode_row_values(record.first(written - 1), columns, kRowPage, kTable, kRow,
                                             logical, {}),
                    ErrorCode::corruption, "a truncated narrow extent cannot lend any lanes");
        }
        // A second wide word inside a group must be seen even when its low 16 bits look narrow.
        for (std::size_t second = 1; second < width; ++second) {
            std::ranges::fill(integers, -1);
            integers.front() = std::int64_t{1} << 40;
            integers[second] = -(std::int64_t{1} << 40);
            const auto source = take(paged::encode_inline_bigint_row(integers));
            const auto stream = paged::CheckedInlineBigintStream::bind_record(source, width, logical);
            std::vector<std::byte> guarded(capacity + 2, poison);
            require(stream &&
                        paged::try_encode_narrow_bigint_row(*stream,
                                                            std::span{guarded}.subspan(1, capacity)) == 0 &&
                        guarded.front() == poison && guarded.back() == poison,
                    "tagged groups and tails reject a second wide lane within detached scratch");
        }
        // The second exception at the last coordinate exercises full-prefix rejection and fallback.
        integers.front() = std::numeric_limits<std::int32_t>::min();
        integers.back() = std::numeric_limits<std::int32_t>::max();
        std::vector<std::byte> scratch(capacity, poison);
        const auto tagged = take(paged::encode_inline_bigint_row(integers));
        const auto checked = paged::CheckedInlineBigintStream::bind_record(tagged, width, logical);
        require(checked && paged::try_encode_narrow_bigint_row(integers, scratch) == 0 &&
                    paged::try_encode_narrow_bigint_row(*checked, scratch) == 0,
                "the second exception declines both physical strategies after their checked prefix");
        scratch.resize(paged::compact_bigint_row_extent(width));
        require(paged::try_encode_compact_bigint_row(integers, scratch),
                "the ordinary signed 32-bit carrier admits the declined narrow row");
    }
    const std::vector<std::int64_t> maximum(paged::kMaxInlineBigintRowColumns, -1);
    std::vector<std::byte> scratch(paged::narrow_bigint_row_extent(maximum.size(), true));
    const auto written = paged::try_encode_narrow_bigint_row(maximum, scratch);
    std::vector<std::int64_t> output(maximum.size());
    require(written == paged::narrow_bigint_row_extent(maximum.size(), false) &&
                paged::decode_inline_bigint_row(std::span{scratch}.first(written), output,
                                                maximum.size() * paged::kInlineBigintCellBytes) &&
                output == maximum,
            "maximum admitted shape retains bounded scratch and exact scalar tail");
    auto wide_last = maximum;
    for (const auto value :
         {static_cast<std::int64_t>(largest) + 1, static_cast<std::int64_t>(smallest) - 1}) {
        wide_last.back() = value;
        const auto exceptional_extent = paged::try_encode_narrow_bigint_row(wide_last, scratch);
        require(exceptional_extent == scratch.size() &&
                    glifistore::core::read_le<std::uint16_t>(std::span{scratch}.subspan(5).first<2>()) ==
                        maximum.size() &&
                    paged::decode_inline_bigint_row(scratch, output,
                                                    maximum.size() * paged::kInlineBigintCellBytes) &&
                    output == wide_last,
                "the complete exceptional ordinal and adjacent signed boundary survive the maximum width");
    }
    require(paged::narrow_bigint_row_extent(7, true) == 0 &&
                paged::try_encode_narrow_bigint_row(std::span{maximum}.first(7), {}) == 0,
            "short widths retain their ordinary compact shape");
}

/// Packed native lanes have exactly the bytes of generic BIGINT cells.
void inline_bigint_lanes() {
    const Column column{"integer", SqlType::bigint, false, false};
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    constexpr std::array<std::size_t, 11> widths{
        1, 2, 3, 7, 8, 9, 15, 16, 17, 30, paged::kMaxInlineBigintRowColumns};
    for (const auto width : widths) {
        std::vector<std::int64_t> integers(width, -1);
        integers.front() = smallest;
        if (width > 1) {
            integers.back() = largest;
        }
        const std::vector<Column> columns(width, column);
        const std::vector<Value> values(integers.begin(), integers.end());
        const auto generic = take(paged::encode_row_values(values, columns, kRowPage, {}, std::nullopt,
                                                           paged::kMaxInlineRowValueStreamBytes));
        require(take(paged::encode_inline_bigint_row(integers)) == generic.record &&
                    generic.external_stream.empty(),
                "packed lanes preserve exact canonical signed BIGINT bytes at inline boundaries");
        constexpr auto poison = std::byte{0xff};
        std::vector<std::byte> destination(generic.record.size() + 2, poison);
        const auto output_record = std::span(destination).subspan(1, generic.record.size());
        rejects(paged::encode_inline_bigint_row(integers, output_record.first(output_record.size() - 1)),
                ErrorCode::invalid_argument, "short scratch fails before writing the record");
        rejects(paged::encode_inline_bigint_row(integers, std::span(destination).subspan(1)),
                ErrorCode::invalid_argument, "oversized scratch fails before writing the record");
        require(std::ranges::all_of(destination, [](auto byte) { return byte == poison; }),
                "rejected scratch views leave every byte untouched");
        require(paged::encode_inline_bigint_row(integers, output_record).has_value() &&
                    std::ranges::equal(generic.record, output_record) && destination.front() == poison &&
                    destination.back() == poison,
                "an unaligned exact scratch view gets canonical bytes within its declared range");
        std::vector<std::byte> unaligned(1);
        unaligned.insert(unaligned.end(), generic.record.begin(), generic.record.end());
        const auto record = std::span{unaligned}.subspan(1);
        std::vector<std::int64_t> output(width, 10);
        const auto stream_bytes = paged::kInlineBigintCellBytes * width;
        require(paged::decode_inline_bigint_row(record, output, stream_bytes) && output == integers,
                "packed decode preserves exact signed values from unaligned, fully bounded input");
        require(!paged::decode_inline_bigint_row(record.first(record.size() - 1), output, stream_bytes) &&
                    !paged::decode_inline_bigint_row(record, output, stream_bytes - 1),
                "packed decode rejects truncation and insufficient byte budget");
        const std::array<std::size_t, 3> ordinals{0, width / 2, width - 1};
        std::array<std::int64_t, 3> selected{};
        const auto selected_width = std::min(width, ordinals.size());
        const auto lanes = std::span{ordinals}.first(selected_width);
        const auto selected_values = std::span{selected}.first(selected_width);
        require(paged::decode_inline_bigint_projection(record, width, lanes, selected_values, stream_bytes),
                "selective decode admits unaligned complete groups and scalar tails");
        for (std::size_t lane = 0; lane < lanes.size(); ++lane) {
            require(selected_values[lane] == output[lanes[lane]], "selected signed lanes match full decode");
        }
        require(paged::decode_inline_bigint_projection(record, width, {}, {}, stream_bytes),
                "empty projection validates the full inline stream");
        require(!paged::decode_inline_bigint_projection(record, width, lanes, selected_values,
                                                        stream_bytes - 1) &&
                    !paged::decode_inline_bigint_projection(record.first(record.size() - 1), width, lanes,
                                                            selected_values, stream_bytes) &&
                    !paged::decode_inline_bigint_projection(record, width, lanes, {}, stream_bytes),
                "selective decode rejects incorrect byte budgets and extents");
        const std::array invalid_lane{width};
        require(!paged::decode_inline_bigint_projection(record, width, invalid_lane, selected_values.first(1),
                                                        stream_bytes),
                "selective decode rejects an ordinal outside the source");
        const auto stream = record.last(stream_bytes);
        constexpr std::int64_t untouched = 307;
        {
            const auto checked = paged::CheckedInlineBigintStream::bind(stream, width);
            require(checked.has_value(), "the complete canonical bytes admit a checked stream");
            constexpr std::size_t stride = 3;
            std::vector<std::int64_t> strided((width - 1) * stride + 1, untouched);
            rejects(checked->copy_strided(strided, 0), ErrorCode::invalid_argument,
                    "zero stride rejects before writing any lane");
            rejects(checked->copy_strided(std::span{strided}.first(strided.size() - 1), stride),
                    ErrorCode::invalid_argument, "short strided extent rejects before writing any lane");
            if (width > 1) {
                rejects(checked->copy_strided(strided, std::numeric_limits<std::size_t>::max()),
                        ErrorCode::invalid_argument,
                        "overflowing stride rejects before deriving a coordinate");
            }
            require(std::ranges::all_of(strided, [](const auto value) { return value == untouched; }),
                    "invalid strided transfers preserve the destination");
            require(checked->copy_strided(strided, stride).has_value(), "valid strided transfer succeeds");
            for (std::size_t index = 0; index < strided.size(); ++index) {
                require(strided[index] == (index % stride == 0 ? integers[index / stride] : untouched),
                        "checked stream writes only the signed lane at each admitted stride");
            }
        }
        for (std::size_t column_index = 0; column_index < width; ++column_index) {
            auto& tag = stream[column_index * paged::kInlineBigintCellBytes];
            const auto prior = std::exchange(tag, std::byte{0});
            std::ranges::fill(selected_values, untouched);
            require(!paged::decode_inline_bigint_projection(record, width, lanes, selected_values,
                                                            stream_bytes) &&
                        std::ranges::all_of(selected_values, [](auto value) { return value == untouched; }),
                    "any malformed selected or omitted tag rejects before exposing payloads");
            tag = prior;
        }
        record[record.size() - paged::kInlineBigintCellBytes] = std::byte{0};
        require(!paged::decode_inline_bigint_row(record, output, stream_bytes),
                "the last malformed tag requests generic first-error handling");
        rejects(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, stream_bytes, {}),
                ErrorCode::corruption, "generic decode rejects NULL in a NOT NULL slot");
        rejects(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, stream_bytes - 1, {}),
                ErrorCode::limit, "generic byte-budget failure wins over the malformed cell");
    }
    rejects(paged::encode_inline_bigint_row({}), ErrorCode::invalid_argument,
            "an empty packed row has no typed record");
    const std::vector<std::int64_t> wide(paged::kMaxInlineBigintRowColumns + 1);
    rejects(paged::encode_inline_bigint_row(wide), ErrorCode::invalid_argument,
            "a wide packed row requires the ordinary stream path");
    require(paged::inline_bigint_row_extent(0) == 0 && paged::inline_bigint_row_extent(wide.size()) == 0,
            "shape admission rejects empty and wide records before sizing scratch");
}

/// Verify borrowed TEXT against owning decode across both fixed spans and the exact budget.
void borrowed_inline_text() {
    constexpr std::size_t width = 18;
    constexpr auto carrier_bytes = paged::kMaxInlineRowBytes - paged::kMaxInlineRowValueStreamBytes;
    constexpr auto text_header_bytes = 1 + sizeof(std::uint32_t);
    constexpr std::array<std::size_t, 3> positions{0, 8, width - 1};
    const Column bigint{"number", SqlType::bigint, false, false};
    const Column text{"label", SqlType::text, false, false, 3};
    const std::string binary{"a\0\xff", 3};
    for (const auto ordinal : positions) {
        std::vector columns(width, bigint);
        std::vector<Value> values(width, std::numeric_limits<std::int64_t>::min());
        columns[ordinal] = text;
        values[ordinal] = binary;
        const auto shape = paged::InlineTextRowShape::bind(columns);
        require(shape && shape->supports(ordinal), "admit single nonnullable TEXT at its true ordinal");
        const auto stream_bytes =
            (width - 1) * paged::kInlineBigintCellBytes + text_header_bytes + binary.size();
        const auto budget = stream_bytes + binary.size();
        const auto encoded =
            take(paged::encode_row_values(values, columns, kRowPage, {}, std::nullopt, stream_bytes));
        std::vector<std::byte> unaligned(1);
        unaligned.insert(unaligned.end(), encoded.record.begin(), encoded.record.end());
        const auto record = std::span{unaligned}.subspan(1);
        const auto text_tag = carrier_bytes + ordinal * paged::kInlineBigintCellBytes;
        const auto borrowed = shape->read(record, ordinal, budget);
        const auto owns = take(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, budget, {}));
        require(borrowed && borrowed->stream_bytes == stream_bytes && owns.values == values &&
                    borrowed->text == std::get<std::string>(owns.values[ordinal]) &&
                    static_cast<const void*>(borrowed->text.data()) ==
                        record.data() + text_tag + text_header_bytes,
                "borrow exact binary TEXT from an unaligned carrier with no BIGINT payload copies");
        require(!shape->read(record, ordinal, budget - 1) &&
                    !shape->read(record.first(record.size() - 1), ordinal, budget),
                "decline a tight byte budget and a truncated record");
        rejects(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, budget - 1, {}),
                ErrorCode::limit, "owning decoder charges stream bytes and the complete TEXT length");
        for (std::size_t index = 0; index < width; ++index) {
            const auto offset = index <= ordinal ? carrier_bytes + index * paged::kInlineBigintCellBytes
                                                 : text_tag + text_header_bytes + binary.size() +
                                                       (index - ordinal - 1) * paged::kInlineBigintCellBytes;
            const auto prior = std::exchange(record[offset], std::byte{0});
            require(!shape->read(record, ordinal, budget), "both fixed spans and the TEXT tag are checked");
            record[offset] = prior;
        }
        record[text_tag + 1] = std::byte{4};
        require(!shape->read(record, ordinal, budget),
                "an overstated TEXT length cannot borrow trailing cells");
        record[text_tag + 1] = std::byte{3};
        columns[ordinal].max_length = 2;
        const auto shorter = paged::InlineTextRowShape::bind(columns);
        require(shorter && !shorter->read(record, ordinal, budget),
                "declared TEXT limit is enforced independently");
        columns[ordinal].nullable = true;
        require(!paged::InlineTextRowShape::bind(columns), "nullable TEXT uses owning decode");
    }

    const std::array single{text};
    const std::array<Value, 1> empty{std::string{}};
    const auto empty_record =
        take(paged::encode_row_values(empty, single, kRowPage, {}, std::nullopt, text_header_bytes));
    const auto shape = paged::InlineTextRowShape::bind(single);
    require(shape.has_value(), "TEXT-only row is a checked shape");
    const auto borrowed = shape->read(empty_record.record, 0, text_header_bytes);
    require(borrowed && borrowed->text.empty() && borrowed->stream_bytes == text_header_bytes,
            "zero-length TEXT is distinct from a declined borrow");
    auto trailing = empty_record.record;
    trailing.push_back(std::byte{0});
    require(!shape->read(trailing, 0, text_header_bytes + 1), "trailing bytes require owning diagnostics");
    trailing.pop_back();
    trailing[5] = std::byte{1};
    require(!shape->read(trailing, 0, text_header_bytes), "invalid carrier cannot lend a view");
    require(!paged::InlineTextRowShape::bind(std::array{bigint}) &&
                !paged::InlineTextRowShape::bind(std::array{text, Column{"number", SqlType::bigint}}),
            "missing TEXT and nullable BIGINT leave the ordinary decoder in charge");

    const std::array unlimited{Column{"label", SqlType::text, false, false}};
    const std::array<Value, 1> large{std::string(paged::kInlineTextBytes + 1, 'x')};
    constexpr std::array refs{paged::RowValueOverflow{0, {7, 3}}};
    const auto overflow =
        take(paged::encode_row_values(large, unlimited, kRowPage, refs, std::nullopt, 1024));
    const auto large_shape = paged::InlineTextRowShape::bind(unlimited);
    require(large_shape && !large_shape->read(overflow.record, 0, 2048),
            "overflow TEXT leaves ownership and reads to the ordinary decoder");

    std::vector wide_columns(paged::kMaxInlineBigintRowColumns + 2, bigint);
    wide_columns.front() = unlimited.front();
    require(!paged::InlineTextRowShape::bind(wide_columns), "the minimum width must have an inline carrier");
    wide_columns.resize(paged::kMaxInlineBigintRowColumns, bigint);
    std::vector<Value> wide_values(wide_columns.size(), std::int64_t{0});
    wide_values.front() = std::string(paged::kInlineTextBytes, 'x');
    const auto external = take(paged::encode_row_values(
        wide_values, wide_columns, kRowPage, {}, paged::PageRef{8, 3}, paged::kMaxRowValueStreamBytes));
    const auto wide_shape = paged::InlineTextRowShape::bind(wide_columns);
    require(wide_shape && !external.external_stream.empty() &&
                !wide_shape->read(external.record, 0, paged::kMaxRowValueStreamBytes),
            "a qualified inline shape can decline a whole-stream carrier");

    const Column payload{"payload", SqlType::text, false, false, 16};
    const std::array mixed_columns{bigint, text, bigint, payload, bigint};
    const std::array<Value, 5> mixed_values{std::int64_t{-1}, binary, std::int64_t{2}, std::string{"wanted"},
                                            std::int64_t{3}};
    const auto mixed_shape = paged::InlineTextRowShape::bind(mixed_columns);
    require(mixed_shape && mixed_shape->supports(1) && mixed_shape->supports(3) && !mixed_shape->supports(2),
            "prebind both TEXT ordinals and every surrounding fixed span");
    const auto mixed_stream = take(paged::measure_row_value_stream(mixed_values, mixed_columns, 256));
    const auto mixed_budget = mixed_stream + binary.size() + std::get<std::string>(mixed_values[3]).size();
    auto mixed = take(paged::encode_row_values(mixed_values, mixed_columns, kRowPage, {}, std::nullopt, 256));
    const auto first_text = mixed_shape->read(mixed.record, 1, mixed_budget);
    const auto second_text = mixed_shape->read(mixed.record, 3, mixed_budget);
    require(first_text && first_text->text == binary && first_text->stream_bytes == mixed_stream &&
                second_text && second_text->text == "wanted" && second_text->stream_bytes == mixed_stream &&
                !mixed_shape->read(mixed.record, 2, mixed_budget) &&
                !mixed_shape->read(mixed.record, 1, mixed_budget - 1) &&
                !mixed_shape->read(mixed.record, 3, mixed_budget - 1),
            "either predicate lane charges all decoded TEXT bytes and rejects a different type");
    const auto first_tag = carrier_bytes + paged::kInlineBigintCellBytes;
    const auto middle_tag = first_tag + text_header_bytes + binary.size();
    const auto second_tag = middle_tag + paged::kInlineBigintCellBytes;
    const auto last_tag = second_tag + text_header_bytes + std::get<std::string>(mixed_values[3]).size();
    for (const auto offset : {first_tag, middle_tag, second_tag, last_tag}) {
        const auto prior = std::exchange(mixed.record[offset], std::byte{0});
        require(!mixed_shape->read(mixed.record, 1, mixed_budget) &&
                    !mixed_shape->read(mixed.record, 3, mixed_budget),
                "malformed nonpredicate fields decline the entire borrowed shape");
        mixed.record[offset] = prior;
    }
    mixed.record[first_tag + 1] = std::byte{4};
    require(!mixed_shape->read(mixed.record, 3, mixed_budget),
            "a nonpredicate TEXT length cannot advance beyond its qualified boundary");

    std::array<Column, paged::InlineTextRowShape::kMaxTextColumns + 1> many_texts;
    many_texts.fill(payload);
    require(paged::InlineTextRowShape::bind(std::span{many_texts}.first(many_texts.size() - 1)) &&
                !paged::InlineTextRowShape::bind(many_texts),
            "the bound TEXT field count is fixed independently of row width");
}

/// Checks that exact typed values preserve signed zero and embedded bytes.
void inline_cells() {
    const std::array<Column, 5> columns{{{"id", SqlType::bigint, true, false},
                                         {"real", SqlType::real},
                                         {"text", SqlType::text, false, true, 3},
                                         {"boolean", SqlType::boolean},
                                         {"missing", SqlType::text}}};
    std::array<Value, 5> values{{std::int64_t{-2}, -0.0, std::string("a\0\xff", 3), true, std::monostate{}}};
    const auto encoded = take(paged::encode_row_values(values, columns, kRowPage, {}, std::nullopt, 29));
    require(encoded.external_stream.empty(), "the full stream fits the row page");
    const auto& record = encoded.record;
    const std::array<unsigned char, 37> oracle{
        'G', 'R', 'C', '3', 0, 0, 0,   0, 1, 0xfe, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 2, 0,
        0,   0,   0,   0,   0, 0, 128, 3, 3, 0,    0,    0,    'a',  0,    0xff, 4,    1,    0};
    require(std::ranges::equal(record, std::as_bytes(std::span(oracle))), "canonical typed row bytes");
    const auto row = take(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, 32, {}));
    require(std::ranges::equal(row.values, values) &&
                std::bit_cast<std::uint64_t>(std::get<double>(row.values[1])) == (std::uint64_t{1} << 63),
            "exact typed values preserve signed zero and embedded bytes");
    rejects(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, 31, {}), ErrorCode::limit,
            "budget includes owned inline text");
    rejects(paged::encode_row_values(values, columns, kRowPage, {}, std::nullopt, 28), ErrorCode::limit,
            "encode budget checked before allocating");
    values[0] = std::monostate{};
    rejects(paged::encode_row_values(values, columns, kRowPage, {}, std::nullopt, 29),
            ErrorCode::invalid_argument, "primary column cannot contain NULL");
    values[0] = std::int64_t{-2};
    values[1] = std::numeric_limits<double>::infinity();
    rejects(paged::encode_row_values(values, columns, kRowPage, {}, std::nullopt, 29),
            ErrorCode::invalid_argument, "non-finite REAL rejected");
    auto mutated = record;
    for (const auto offset : {5U, 8U, 34U, 35U, 36U}) {
        mutated[offset] = std::byte{0xff};
        rejects(paged::decode_row_values(mutated, columns, kRowPage, kTable, kRow, 32, {}),
                ErrorCode::corruption, "malformed records always rejected");
        mutated[offset] = record[offset];
    }
    mutated.push_back(std::byte{});
    rejects(paged::decode_row_values(mutated, columns, kRowPage, kTable, kRow, 40, {}), ErrorCode::corruption,
            "reject trailing bytes");
}

/// Checks that paged row round trip retains temporal values, fixed scale and overflow TEXT.
void temporal_decimal_and_overflow_tags() {
    using glifistore::Date;
    using glifistore::Decimal;
    using glifistore::Timestamp;
    constexpr paged::PageRef text_index{7, 3};
    constexpr auto text_length = paged::kInlineTextBytes + 1;
    const std::array columns{Column{"date", SqlType::date}, Column{"timestamp", SqlType::timestamp},
                             Column{"decimal", SqlType::decimal, false, true, 0, 4, 3},
                             Column{"text", SqlType::text}};
    const std::array<Value, 4> values{take(Date::from_days(-2)), take(Timestamp::from_microseconds(-1)),
                                      take(Decimal::from_parts(-1200, 3)), std::string(text_length, 'x')};
    constexpr std::array references{paged::RowValueOverflow{3, text_index}};
    constexpr std::size_t stream_size = 5 + 9 + 10 + 25;
    const auto encoded =
        take(paged::encode_row_values(values, columns, kRowPage, references, std::nullopt, stream_size));
    constexpr std::uint8_t expected[]{
        'G', 'R',  'C',  '3',  0,    0,    0,    0,             // Inline row stream.
        6,   0xfe, 0xff, 0xff, 0xff,                            // DATE.
        7,   0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,    // TIMESTAMP.
        8,   0x50, 0xfb, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 3, // DECIMAL.
        5,                                                      // Overflow TEXT retains its old tag.
    };
    const auto& record = encoded.record;
    require(encoded.external_stream.empty() && record.size() == 8 + stream_size &&
                std::ranges::equal(std::span(record).first(std::size(expected)),
                                   std::as_bytes(std::span(expected))),
            "paged scalar bytes distinguish DATE from overflow TEXT");
    std::size_t reads = 0;
    const auto reader = [&](paged::PageRef index, paged::OverflowOwner owner,
                            std::span<std::byte> output) -> Result<void> {
        ++reads;
        require(index == text_index && owner == paged::OverflowOwner{kTable, kRow, 3, text_length} &&
                    output.size() == text_length,
                "only overflow TEXT issues the expected checked read");
        std::ranges::fill(output, std::byte{'x'});
        return {};
    };
    const auto budget = stream_size + text_length;
    const auto row = take(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, budget, reader));
    require(std::ranges::equal(row.values, values) && std::get<Decimal>(row.values[2]).scale() == 3 &&
                reads == 1,
            "paged row round trip retains temporal values, fixed scale and overflow TEXT");
    constexpr std::array corruptions{std::pair{8U, std::byte{5}}, std::pair{12U, std::byte{0x80}},
                                     std::pair{21U, std::byte{0x80}}, std::pair{31U, std::byte{1}}};
    for (const auto [offset, byte] : corruptions) {
        auto corrupted = record;
        corrupted[offset] = byte;
        rejects(paged::decode_row_values(corrupted, columns, kRowPage, kTable, kRow, budget, reader),
                ErrorCode::corruption, "reject a mismatched tag, temporal range or decimal scale");
    }
    require(reads == 1, "invalid scalar prevents reading an unrelated overflow value");
}

/// Checks that paged time and interval cells match independent bytes.
void time_and_interval_cells() {
    using namespace glifistore;
    const std::array columns{Column{"time", SqlType::time}, Column{"zone", SqlType::time_with_zone},
                             Column{"instant", SqlType::timestamp_with_zone},
                             Column{"months", SqlType::year_month_interval},
                             Column{"duration", SqlType::day_time_interval}};
    const std::array<Value, 5> values{
        take(Time::from_coordinate(1)), take(TimeWithZone::from_coordinate(256)),
        take(TimestampWithZone::from_coordinate(-1)), take(YearMonthInterval::from_coordinate(-14)),
        take(DayTimeInterval::from_coordinate(65536))};
    constexpr std::size_t stream_size = 45;
    const auto encoded =
        take(paged::encode_row_values(values, columns, kRowPage, {}, std::nullopt, stream_size));
    constexpr std::uint8_t expected[]{
        'G', 'R',  'C',  '3',  0,    0,    0,    0,          // Inline row stream.
        9,   1,    0,    0,    0,    0,    0,    0,    0,    // TIME.
        10,  0,    1,    0,    0,    0,    0,    0,    0,    // Zoned TIME.
        11,  0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, // Zoned TIMESTAMP.
        12,  0xf2, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, // Year-month interval.
        13,  0,    0,    1,    0,    0,    0,    0,    0,    // Day-time interval.
    };
    const auto record = std::as_bytes(std::span(expected));
    require(encoded.external_stream.empty() && std::ranges::equal(encoded.record, record),
            "paged time and interval cells match independent bytes");
    const auto row = take(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, stream_size, {}));
    require(std::ranges::equal(row.values, values), "independent row preserves all five scalar families");
    for (std::size_t column = 0; column < columns.size(); ++column) {
        auto corrupted = encoded.record;
        const auto coordinate = std::span(corrupted).subspan(8 + column * 9 + 1, 8);
        std::ranges::fill(coordinate, std::byte{});
        coordinate.back() = std::byte{0x80};
        rejects(paged::decode_row_values(corrupted, columns, kRowPage, kTable, kRow, stream_size, {}),
                ErrorCode::corruption, "out-of-range row coordinate rejects in every new family");
    }
    auto mismatched = encoded.record;
    mismatched[8] = std::byte{10};
    rejects(paged::decode_row_values(mismatched, columns, kRowPage, kTable, kRow, stream_size, {}),
            ErrorCode::corruption, "zoned TIME cannot replace civil TIME on wire");
}

/// Checks that precision modifiers preserve exact coordinates.
void checked_temporal_row_modifiers() {
    using namespace glifistore;
    constexpr std::size_t stream_size = 27;
    const std::array columns{
        Column{.name = "clock", .type = SqlType::time, .fractional_seconds_precision = 3},
        Column{.name = "instant", .type = SqlType::timestamp_with_zone, .fractional_seconds_precision = 5},
        Column{.name = "duration",
               .type = SqlType::day_time_interval,
               .fractional_seconds_precision = 1,
               .interval_qualifier = {IntervalField::minute, IntervalField::second, 2}},
    };
    const std::array<Value, 3> values{take(Time::from_coordinate(1'000)),
                                      take(TimestampWithZone::from_coordinate(-10)),
                                      take(DayTimeInterval::from_coordinate(-61'200'000))};
    const auto encoded =
        take(paged::encode_row_values(values, columns, kRowPage, {}, std::nullopt, stream_size));
    const auto decoded =
        take(paged::decode_row_values(encoded.record, columns, kRowPage, kTable, kRow, stream_size, {}));
    require(std::ranges::equal(decoded.values, values), "precision modifiers preserve exact coordinates");
    const std::array defaults{Column{"clock", SqlType::time}, Column{"instant", SqlType::timestamp_with_zone},
                              Column{"duration", SqlType::day_time_interval}};
    const auto unmodified =
        take(paged::encode_row_values(values, defaults, kRowPage, {}, std::nullopt, stream_size));
    require(encoded.record == unmodified.record, "column modifiers preserve scalar bytes");
    for (std::size_t index = 0; index < columns.size(); ++index) {
        auto narrowed = columns;
        narrowed[index].fractional_seconds_precision = 0;
        rejects(paged::encode_row_values(values, narrowed, kRowPage, {}, std::nullopt, stream_size),
                ErrorCode::invalid_argument, "row writer rejects a value that loses fractional precision");
        rejects(paged::decode_row_values(encoded.record, narrowed, kRowPage, kTable, kRow, stream_size, {}),
                ErrorCode::corruption, "row reader rejects a value that loses fractional precision");
    }
}

/// Compare indexed and contiguous descriptors over the same independently encoded checked chunks.
void contiguous_overflow_cells() {
    constexpr paged::Identity identity{8, 2};
    constexpr paged::PageRef row_page{50, 7};
    constexpr paged::PageRef first{3, 7};
    constexpr paged::PageRef index_ref{40, 7};
    constexpr std::size_t length = 2 * paged::kOverflowChunkBytes + 17;
    constexpr std::size_t stream_size = 9 + 25;
    constexpr paged::OverflowOwner owner{kTable, kRow, 1, length};
    const std::array columns{Column{"key", SqlType::bigint, true, false}, Column{"body", SqlType::text}};
    std::string payload(length, 'x');
    payload[32] = '\0';
    payload.back() = 'z';
    const std::array<Value, 2> values{std::int64_t{17}, payload};
    const std::array references{paged::RowValueOverflow{1, first, paged::RowOverflowLayout::contiguous}};
    const std::array indexed_references{paged::RowValueOverflow{1, index_ref}};
    const auto contiguous =
        take(paged::encode_row_values(values, columns, row_page, references, std::nullopt, stream_size));
    const auto indexed = take(
        paged::encode_row_values(values, columns, row_page, indexed_references, std::nullopt, stream_size));
    const auto descriptor = std::span(contiguous.record).subspan(17);
    require(contiguous.record.size() == indexed.record.size() && descriptor.front() == std::byte{14} &&
                indexed.record[17] == std::byte{5} &&
                glifistore::core::read_le<std::uint64_t>(descriptor.subspan(1).first<8>()) == length &&
                glifistore::core::read_le<std::uint64_t>(descriptor.subspan(9).first<8>()) == first.id &&
                glifistore::core::read_le<std::uint64_t>(descriptor.subspan(17).first<8>()) == first.birth,
            "the exact new tag names a checked run using the ordinary descriptor width");
    const auto bytes = std::as_bytes(std::span(payload));
    constexpr std::array<paged::PageRef, 3> chunks{{first, {4, 7}, {5, 7}}};
    std::array<paged::PageImage, chunks.size()> pages;
    for (std::size_t ordinal = 0; ordinal < chunks.size(); ++ordinal) {
        const auto offset = ordinal * paged::kOverflowChunkBytes;
        pages[ordinal] = take(paged::encode_overflow_chunk(
            chunks[ordinal], identity, owner, static_cast<std::uint32_t>(ordinal),
            bytes.subspan(offset, std::min(paged::kOverflowChunkBytes, length - offset))));
    }
    const auto index_page = take(paged::encode_overflow_index(index_ref, identity, owner, chunks));
    const auto run = take(paged::OverflowIndexView::contiguous(first, identity, owner));
    require(run.size() == chunks.size() && run.chunk(0) == first && run.chunk(2) == chunks.back() &&
                !run.chunk(3),
            "run lookup admits exactly the consecutive ordinal domain");
    rejects(paged::OverflowIndexView::contiguous({paged::kMaxPageId, first.birth}, identity, owner),
            ErrorCode::invalid_argument, "a run cannot exceed the maximum physical address");

    std::vector<paged::PageRef> reached;
    const auto read = [&](paged::PageRef ref, paged::PageKind kind,
                          std::span<std::byte> destination) -> Result<void> {
        require(kind == paged::PageKind::overflow_chunk && ref.id >= first.id && ref.id <= chunks.back().id,
                "the checked operator reaches only addressed chunk pages");
        reached.push_back(ref);
        std::ranges::copy(pages[ref.id - first.id], destination.begin());
        return {};
    };
    const paged::RowValueOverflowReader read_run = [&](paged::PageRef ref, paged::OverflowOwner observed,
                                                       std::span<std::byte> destination) {
        require(ref == first && observed == owner, "contiguous owner reaches the exact row/column tuple");
        return paged::read_contiguous_overflow_into(ref, identity, observed, destination, read);
    };
    const paged::RowValueOverflowReader read_index = [&](paged::PageRef ref, paged::OverflowOwner observed,
                                                         std::span<std::byte> destination) {
        require(ref == index_ref && observed == owner, "indexed owner retains the original index witness");
        reached.push_back(ref);
        return paged::read_overflow_into(
            take(paged::OverflowIndexView::open(index_page, ref, identity, observed)), 0, destination, read);
    };
    constexpr auto budget = stream_size + length;
    const auto decode = [&](std::span<const std::byte> record, std::size_t limit) {
        return paged::decode_row_values(record, columns, row_page, kTable, kRow, limit, read_index, read_run);
    };
    require(std::ranges::equal(take(decode(indexed.record, budget)).values, values) && reached.size() == 4 &&
                reached.front() == index_ref,
            "the old codec still reaches a physical index followed by the exact chunks");
    reached.clear();
    require(std::ranges::equal(take(decode(contiguous.record, budget)).values, values) &&
                std::ranges::equal(reached, chunks),
            "the run returns the same owning binary value without an index read");
    reached.clear();
    rejects(decode(contiguous.record, budget - 1), ErrorCode::limit,
            "the ordinary logical budget dominates I/O");
    auto invalid = contiguous.record;
    invalid[34] = std::byte{6};
    rejects(decode(invalid, budget), ErrorCode::corruption,
            "an earlier birth cannot designate a contiguous run");
    invalid = contiguous.record;
    invalid[26] = std::byte{49};
    rejects(decode(invalid, budget), ErrorCode::corruption, "the run cannot cross its containing row page");
    auto wrong_schema = columns;
    wrong_schema[0].primary_key = false;
    wrong_schema[1].primary_key = true;
    wrong_schema[1].nullable = false;
    rejects(paged::decode_row_values(contiguous.record, wrong_schema, row_page, kTable, kRow, budget,
                                     read_index, read_run),
            ErrorCode::corruption, "an indexed primary TEXT key cannot use the run tag");
    require(reached.empty(), "every malformed descriptor rejects before any chunk I/O");
    auto invalid_refs = references;
    invalid_refs[0].ref.birth = first.birth - 1;
    rejects(paged::encode_row_values(values, columns, row_page, invalid_refs, std::nullopt, stream_size),
            ErrorCode::invalid_argument, "the encoder rejects an older chunk incarnation too");

    auto wrong_owner = owner;
    ++wrong_owner.row;
    pages[1] = take(
        paged::encode_overflow_chunk(chunks[1], identity, wrong_owner, 1,
                                     bytes.subspan(paged::kOverflowChunkBytes, paged::kOverflowChunkBytes)));
    const auto failed_run = decode(contiguous.record, budget);
    require(!failed_run && failed_run.error().code == ErrorCode::corruption && reached.size() == 2,
            "a wrong later owner rejects at its reached ordinal");
    reached.clear();
    const auto failed_index = decode(indexed.record, budget);
    require(!failed_index && failed_index.error().code == failed_run.error().code &&
                failed_index.error().message == failed_run.error().message && reached.size() == 3,
            "indexed and run reads report the same first chunk failure and stop");
}

/// Checks caller supplies exact row and column overflow witnesses.
void overflow_cells_and_stream() {
    constexpr paged::Identity identity{8, 2};
    constexpr paged::PageRef text_index{7, 3};
    constexpr paged::PageRef stream_index{9, 3};
    constexpr std::size_t column_count = 17;
    constexpr std::size_t text_length = paged::kOverflowChunkBytes + 1;
    std::vector<Column> columns(column_count, {"s", SqlType::text});
    std::vector<Value> values(column_count, std::string(paged::kInlineTextBytes, 'i'));
    values.back() = std::string(text_length, 'x');
    const std::array<paged::RowValueOverflow, 1> references{
        {{static_cast<std::uint32_t>(column_count - 1), text_index}}};
    const auto encoded = take(paged::encode_row_values(values, columns, kRowPage, references, stream_index,
                                                       paged::kMaxRowValueStreamBytes));
    const auto& stream = encoded.external_stream;
    const auto& record = encoded.record;
    require(stream.size() > paged::kMaxInlineRowValueStreamBytes, "wide row stream requires overflow");
    rejects(paged::encode_row_values(values, columns, kRowPage, references, std::nullopt, stream.size()),
            ErrorCode::invalid_argument, "wide row does not fit inline");
    rejects(paged::encode_row_values(values, columns, kRowPage, {}, stream_index, stream.size()),
            ErrorCode::invalid_argument, "wide text needs an index");
    rejects(paged::encode_row_values(values, columns, kRowPage, references,
                                     paged::PageRef{stream_index.id, 2}, stream.size()),
            ErrorCode::invalid_argument, "a text index cannot be newer than its containing stream");
    rejects(paged::encode_row_values(values, columns, kRowPage, references, text_index, stream.size()),
            ErrorCode::invalid_argument, "the stream and text indexes cannot alias");
    auto older = references;
    older[0].ref.birth = 1;
    require(paged::encode_row_values(values, columns, kRowPage, older, paged::PageRef{stream_index.id, 2},
                                     stream.size())
                .has_value(),
            "a row may retain an earlier stream and a still earlier text index");

    const paged::OverflowOwner text_owner{kTable, kRow, references[0].column, text_length};
    const paged::OverflowOwner stream_owner{kTable, kRow, paged::kRowValueStreamOwnerColumn, stream.size()};
    const std::array<paged::PageRef, 2> text_refs{{{5, 3}, {6, 3}}};
    const std::array<paged::PageRef, 2> stream_refs{{{8, 3}, {10, 3}}};
    const auto text_bytes = std::as_bytes(std::span(std::get<std::string>(values.back())));
    const auto chunks = [&](const auto& refs, paged::PageRef index, paged::OverflowOwner owner,
                            std::span<const std::byte> bytes) {
        return std::array{take(paged::encode_overflow_index(index, identity, owner, refs)),
                          take(paged::encode_overflow_chunk(refs[0], identity, owner, 0,
                                                            bytes.first(paged::kOverflowChunkBytes))),
                          take(paged::encode_overflow_chunk(refs[1], identity, owner, 1,
                                                            bytes.subspan(paged::kOverflowChunkBytes)))};
    };
    const auto text_pages = chunks(text_refs, text_index, text_owner, text_bytes);
    const auto stream_pages = chunks(stream_refs, stream_index, stream_owner, stream);
    std::size_t reads = 0;
    bool fail_text = false;
    const auto reader = [&](paged::PageRef index, paged::OverflowOwner owner,
                            std::span<std::byte> result) -> Result<void> {
        ++reads;
        const auto text = index == text_index;
        if (text && fail_text) {
            return std::unexpected(Error{ErrorCode::io, "injected text read failure"});
        }
        require((text && owner == text_owner) || (index == stream_index && owner == stream_owner),
                "caller supplies exact row and column overflow witnesses");
        const auto& pages = text ? text_pages : stream_pages;
        const auto& refs = text ? text_refs : stream_refs;
        auto view = take(paged::OverflowIndexView::open(pages[0], index, identity, owner));
        require(result.size() == owner.logical_bytes, "direct transfer to exact private buffer");
        return paged::read_overflow_into(
            view, 0, result,
            [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> output) -> Result<void> {
                require(kind == paged::PageKind::overflow_chunk && (ref == refs[0] || ref == refs[1]),
                        "reader follows checked chunk references");
                std::ranges::copy(pages[ref == refs[0] ? 1 : 2], output.begin());
                return {};
            });
    };
    const auto budget = stream.size() + 16 * paged::kInlineTextBytes + text_length;
    const auto decoded =
        take(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, budget, reader));
    require(decoded.values == values && reads == 2, "wide row returns all ordered values");
    reads = 0;
    rejects(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, budget - 1, reader),
            ErrorCode::limit, "overflow value is checked against budget before reading it");
    require(reads == 1, "only the stream was read");
    fail_text = true;
    rejects(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, budget, reader), ErrorCode::io,
            "overflow failure propagated even after earlier cells decoded");
    rejects(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, budget, {}),
            ErrorCode::invalid_argument, "wide record requires an admitted reader");
}

/// Reject impossible external lengths before allocating or requesting the stream.
void external_stream_schema_bound() {
    constexpr std::size_t wide_columns = 16;
    constexpr std::size_t text_bytes = wide_columns * paged::kInlineTextBytes + 3;
    constexpr std::size_t stream_bytes = text_bytes + (wide_columns + 1) * 5 + 2;
    constexpr std::size_t budget = stream_bytes + text_bytes;
    constexpr paged::PageRef stream_index{8, 3};
    std::vector<Column> columns;
    std::vector<Value> values;
    for (std::size_t ordinal = 0; ordinal < wide_columns; ++ordinal) {
        columns.push_back({"text" + std::to_string(ordinal), SqlType::text});
        values.emplace_back(std::string(paged::kInlineTextBytes, 'x'));
    }
    columns.push_back({"enabled", SqlType::boolean});
    values.emplace_back(true);
    columns.push_back({"label", SqlType::text, false, false, 3});
    values.emplace_back(std::string{"end"});
    const auto encoded =
        take(paged::encode_row_values(values, columns, kRowPage, {}, stream_index, stream_bytes));
    require(encoded.external_stream.size() == stream_bytes, "independent exact stream width");

    std::size_t reads = 0;
    const auto reader = [&](paged::PageRef index, paged::OverflowOwner owner,
                            std::span<std::byte> destination) -> Result<void> {
        ++reads;
        if (index != stream_index || owner.logical_bytes != stream_bytes ||
            destination.size() != stream_bytes) {
            return std::unexpected(Error{ErrorCode::io, "unexpected external stream request"});
        }
        std::ranges::copy(encoded.external_stream, destination.begin());
        return {};
    };
    const auto exact =
        take(paged::decode_row_values(encoded.record, columns, kRowPage, kTable, kRow, budget, reader));
    require(exact.values == values && reads == 1, "an exact schema-width stream reaches the reader");

    auto excessive = encoded.record;
    glifistore::core::write_le<std::uint64_t>(std::span(excessive).subspan(8).first<8>(), stream_bytes + 1);
    rejects(paged::decode_row_values(excessive, columns, kRowPage, kTable, kRow, stream_bytes, reader),
            ErrorCode::limit, "caller budget is checked before the schema-width bound");
    rejects(paged::decode_row_values(excessive, columns, kRowPage, kTable, kRow, budget, reader),
            ErrorCode::corruption, "one byte beyond the schema-width bound is rejected");
    columns.back().max_length = 2;
    rejects(paged::decode_row_values(encoded.record, columns, kRowPage, kTable, kRow, budget, reader),
            ErrorCode::corruption, "the bound includes the declared TEXT limit");
    const std::array narrow{Column{"key", SqlType::bigint}};
    rejects(paged::decode_row_values(encoded.record, narrow, kRowPage, kTable, kRow, budget, reader),
            ErrorCode::corruption, "a narrow schema cannot have an external stream");
    require(reads == 1, "invalid extents must leave the overflow reader uncalled");
}

} // namespace

/// Runs checked typed row encodings, including overflow and malformed values.
int main() {
    try {
        inline_cells();
        inline_bigint_lanes();
        compact_bigint_lanes();
        compact_bigint_run();
        narrow_bigint_lanes();
        borrowed_inline_text();
        temporal_decimal_and_overflow_tags();
        time_and_interval_cells();
        checked_temporal_row_modifiers();
        contiguous_overflow_cells();
        overflow_cells_and_stream();
        external_stream_schema_bound();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
