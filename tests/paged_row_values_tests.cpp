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
        require(shape && shape->column() == ordinal, "admit single nonnullable TEXT at its true ordinal");
        const auto stream_bytes =
            (width - 1) * paged::kInlineBigintCellBytes + text_header_bytes + binary.size();
        const auto budget = stream_bytes + binary.size();
        const auto encoded =
            take(paged::encode_row_values(values, columns, kRowPage, {}, std::nullopt, stream_bytes));
        std::vector<std::byte> unaligned(1);
        unaligned.insert(unaligned.end(), encoded.record.begin(), encoded.record.end());
        const auto record = std::span{unaligned}.subspan(1);
        const auto text_tag = carrier_bytes + ordinal * paged::kInlineBigintCellBytes;
        const auto borrowed = shape->read(record, budget);
        const auto owns = take(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, budget, {}));
        require(borrowed && borrowed->stream_bytes == stream_bytes && owns.values == values &&
                    borrowed->text == std::get<std::string>(owns.values[ordinal]) &&
                    static_cast<const void*>(borrowed->text.data()) ==
                        record.data() + text_tag + text_header_bytes,
                "borrow exact binary TEXT from an unaligned carrier with no BIGINT payload copies");
        require(!shape->read(record, budget - 1) && !shape->read(record.first(record.size() - 1), budget),
                "decline a tight byte budget and a truncated record");
        rejects(paged::decode_row_values(record, columns, kRowPage, kTable, kRow, budget - 1, {}),
                ErrorCode::limit, "owning decoder charges stream bytes and the complete TEXT length");
        for (std::size_t index = 0; index < width; ++index) {
            const auto offset = index <= ordinal ? carrier_bytes + index * paged::kInlineBigintCellBytes
                                                 : text_tag + text_header_bytes + binary.size() +
                                                       (index - ordinal - 1) * paged::kInlineBigintCellBytes;
            const auto prior = std::exchange(record[offset], std::byte{0});
            require(!shape->read(record, budget), "both fixed spans and the TEXT tag are checked");
            record[offset] = prior;
        }
        record[text_tag + 1] = std::byte{4};
        require(!shape->read(record, budget), "an overstated TEXT length cannot borrow trailing cells");
        record[text_tag + 1] = std::byte{3};
        columns[ordinal].max_length = 2;
        const auto shorter = paged::InlineTextRowShape::bind(columns);
        require(shorter && !shorter->read(record, budget), "declared TEXT limit is enforced independently");
        columns[ordinal].nullable = true;
        require(!paged::InlineTextRowShape::bind(columns), "nullable TEXT uses owning decode");
    }

    const std::array single{text};
    const std::array<Value, 1> empty{std::string{}};
    const auto empty_record =
        take(paged::encode_row_values(empty, single, kRowPage, {}, std::nullopt, text_header_bytes));
    const auto shape = paged::InlineTextRowShape::bind(single);
    require(shape.has_value(), "TEXT-only row is a checked shape");
    const auto borrowed = shape->read(empty_record.record, text_header_bytes);
    require(borrowed && borrowed->text.empty() && borrowed->stream_bytes == text_header_bytes,
            "zero-length TEXT is distinct from a declined borrow");
    auto trailing = empty_record.record;
    trailing.push_back(std::byte{0});
    require(!shape->read(trailing, text_header_bytes + 1), "trailing bytes require owning diagnostics");
    trailing.pop_back();
    trailing[5] = std::byte{1};
    require(!shape->read(trailing, text_header_bytes), "invalid carrier cannot lend a view");
    require(!paged::InlineTextRowShape::bind(std::array{bigint}) &&
                !paged::InlineTextRowShape::bind(std::array{text, text}) &&
                !paged::InlineTextRowShape::bind(std::array{text, Column{"number", SqlType::bigint}}),
            "missing or repeated TEXT and nullable BIGINT leave the ordinary decoder in charge");

    const std::array unlimited{Column{"label", SqlType::text, false, false}};
    const std::array<Value, 1> large{std::string(paged::kInlineTextBytes + 1, 'x')};
    constexpr std::array refs{paged::RowValueOverflow{0, {7, 3}}};
    const auto overflow =
        take(paged::encode_row_values(large, unlimited, kRowPage, refs, std::nullopt, 1024));
    const auto large_shape = paged::InlineTextRowShape::bind(unlimited);
    require(large_shape && !large_shape->read(overflow.record, 2048),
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
                !wide_shape->read(external.record, paged::kMaxRowValueStreamBytes),
            "a qualified inline shape can decline a whole-stream carrier");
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
    older[0].index.birth = 1;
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
        borrowed_inline_text();
        temporal_decimal_and_overflow_tags();
        time_and_interval_cells();
        checked_temporal_row_modifiers();
        overflow_cells_and_stream();
        external_stream_schema_bound();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
