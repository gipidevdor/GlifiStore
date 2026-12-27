// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/schema.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

namespace paged = glifistore::storage::paged;
using glifistore::Column;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::SqlType;

constexpr paged::PageRef kRoot{90, 8};
constexpr paged::Identity kDatabase{67, 83};
constexpr paged::SchemaOwner kOwner{0x0102030405060708ULL, 2};

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Requires the checked error code so a different failure does not satisfy the witness.
template <typename T> void rejects(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Writes a fixed-width field into the independent wire fixture.
template <typename T> void put(std::span<std::byte> bytes, std::size_t offset, T value) {
    static_assert(std::is_unsigned_v<T>);
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        bytes[offset + index] = static_cast<std::byte>(value % 256U);
        value = static_cast<T>(value / 256U);
    }
}

/// Writes schema chunk metadata and payload at the expected wire offsets.
std::vector<std::byte> independent_body(std::uint64_t total, std::uint64_t offset, paged::PageRef next,
                                        std::span<const std::byte> stream) {
    std::vector<std::byte> body(56 + stream.size());
    const std::string_view magic = "GVS3";
    std::ranges::copy(std::as_bytes(std::span(magic)), body.begin());
    put(body, 4, std::uint16_t{1});
    put(body, 8, kOwner.table_id);
    put(body, 16, kOwner.schema_version);
    put(body, 24, total);
    put(body, 32, offset);
    put(body, 40, next.id);
    put(body, 48, next.birth);
    std::ranges::copy(stream, std::span(body).subspan(56).begin());
    return body;
}

struct Fixture {
    std::vector<paged::PageImage> pages;
    std::size_t reads = 0;
    std::size_t fail_on_read = 0;

    /// Counts schema reads, injects a requested failure and otherwise copies the addressed page.
    [[nodiscard]] Result<void> operator()(paged::PageRef ref, paged::PageKind kind,
                                          std::span<std::byte> output) {
        ++reads;
        if (reads == fail_on_read) {
            return std::unexpected(Error{ErrorCode::io, "injected schema page read failure"});
        }
        if (ref.id < kRoot.id || ref.id - kRoot.id >= pages.size() || ref.birth != kRoot.birth ||
            kind != paged::PageKind::catalog || output.size() != paged::kPageBytes) {
            return std::unexpected(Error{ErrorCode::corruption, "fixture reference escapes snapshot"});
        }
        std::ranges::copy(pages[static_cast<std::size_t>(ref.id - kRoot.id)], output.begin());
        return {};
    }
};

/// Encodes a schema stream into successive checked chunks for the reader fixture.
Fixture stage(std::span<const std::byte> definition) {
    Fixture fixture;
    fixture.pages.reserve((definition.size() - 1) / paged::kSchemaChunkBytes + 1);
    for (std::size_t offset = 0; offset < definition.size();) {
        const auto count = std::min(paged::kSchemaChunkBytes, definition.size() - offset);
        const paged::PageRef ref{kRoot.id + fixture.pages.size(), kRoot.birth};
        const auto next =
            offset + count == definition.size() ? paged::PageRef{} : paged::PageRef{ref.id + 1, ref.birth};
        fixture.pages.push_back(take(paged::encode_schema_chunk(
            ref, kDatabase, kOwner, definition.size(), offset, next, definition.subspan(offset, count))));
        offset += count;
    }
    return fixture;
}

/// Checks that the owning column preserves exact name bytes, type, attributes, constraints and order.
void same_columns(std::span<const Column> actual, std::span<const Column> expected) {
    require(actual.size() == expected.size(), "column count follows the stream");
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const auto& left = actual[index];
        const auto& right = expected[index];
        require(left.name == right.name && left.type == right.type && left.primary_key == right.primary_key &&
                    left.nullable == right.nullable && left.max_length == right.max_length &&
                    left.decimal_precision == right.decimal_precision &&
                    left.decimal_scale == right.decimal_scale &&
                    left.fractional_seconds_precision == right.fractional_seconds_precision &&
                    left.interval_qualifier == right.interval_qualifier,
                "the owning column preserves exact name bytes, type, attributes, constraints and order");
    }
}

/// Checks single-page schema view borrows its complete exact bytes.
void independent_bytes() {
    const std::string_view table("T\0\xff", 3);
    const std::array<Column, 4> columns{
        Column{"i", SqlType::bigint, true, false}, Column{"d", SqlType::real},
        Column{std::string("s\0x", 3), SqlType::text, false, false, 0xFFFFFFFFU},
        Column{std::string("\x80", 1), SqlType::boolean}};
    std::array<std::byte, 65> expected{};
    put(expected, 0, std::uint32_t{3});
    put(expected, 4, std::uint32_t{4});
    expected[8] = std::byte{0x54};
    expected[10] = std::byte{0xFF};
    put(expected, 11, std::uint32_t{1});
    expected[19] = std::byte{1};
    expected[20] = std::byte{2};
    expected[23] = std::byte{0x69};
    put(expected, 24, std::uint32_t{1});
    expected[32] = std::byte{2};
    expected[33] = std::byte{1};
    expected[36] = std::byte{0x64};
    put(expected, 37, std::uint32_t{3});
    put(expected, 41, std::uint32_t{0xFFFFFFFFU});
    expected[45] = std::byte{3};
    expected[49] = std::byte{0x73};
    expected[51] = std::byte{0x78};
    put(expected, 52, std::uint32_t{1});
    expected[60] = std::byte{4};
    expected[61] = std::byte{1};
    expected[64] = std::byte{0x80};

    const auto encoded = take(paged::encode_schema_definition(table, columns, expected.size()));
    require(std::ranges::equal(encoded, expected), "typed stream matches independent byte offsets and tags");
    rejects(paged::encode_schema_definition(table, columns, expected.size() - 1), ErrorCode::limit,
            "exact write byte budget applies to the whole definition");
    const auto body = independent_body(expected.size(), 0, {}, expected);
    const auto page = take(paged::encode_page(paged::PageKind::catalog, kRoot, kDatabase, body));
    require(page ==
                take(paged::encode_schema_chunk(kRoot, kDatabase, kOwner, expected.size(), 0, {}, encoded)),
            "canonical schema chunk matches the independently assembled envelope and body");
    const auto view = take(paged::decode_schema_chunk(page, kRoot, kDatabase, kOwner));
    require(view.offset == 0 && view.total == expected.size() && view.next.is_null() &&
                std::ranges::equal(view.bytes, expected),
            "single-page schema view borrows its complete exact bytes");

    const auto decoded = [&] {
        Fixture fixture{{page}};
        auto result = take(paged::read_schema(kRoot, kDatabase, kOwner, expected.size(), fixture));
        require(fixture.reads == 1, "single page is read exactly once");
        return result;
    }();
    require(decoded.table_name == table, "table name survives the reader scratch and fixture lifetimes");
    same_columns(decoded.columns, columns);
    require(decoded.primary_key_columns.empty(), "unary key still belongs to the scalar column");
}

/// Check ordered tuple metadata, exact trailer bytes and the independent byte budget.
void composite_key_bytes() {
    constexpr std::string_view table = "t";
    const std::array columns{Column{"a", SqlType::bigint, false, false}, Column{"b", SqlType::text},
                             Column{"c", SqlType::date, false, false}};
    const std::array<std::size_t, 2> key{2, 0};
    constexpr std::array<std::byte, 6> trailer{std::byte{2}, std::byte{}, std::byte{2},
                                               std::byte{},  std::byte{}, std::byte{}};
    auto expected = take(paged::encode_schema_definition(table, columns, 128));
    const auto trailer_offset = expected.size();
    put(expected, 4, std::uint32_t{0x80000003});
    expected.insert(expected.end(), trailer.begin(), trailer.end());
    const auto encoded = take(paged::encode_schema_definition(table, columns, expected.size(), key));
    require(encoded == expected, "tuple adds the independent count bit and ordered u16 fields");
    rejects(paged::encode_schema_definition(table, columns, expected.size() - 1, key), ErrorCode::limit,
            "tuple trailer charges the exact write byte budget");
    const auto decoded = take(paged::read_schema(kRoot, kDatabase, kOwner, encoded.size(), stage(encoded)));
    require(decoded.table_name == table && std::ranges::equal(decoded.primary_key_columns, key),
            "tuple members survive in declared key order");
    same_columns(decoded.columns, columns);

    const auto corrupt = [&](std::size_t offset, std::byte value) {
        auto bytes = encoded;
        bytes[offset] = value;
        rejects(paged::read_schema(kRoot, kDatabase, kOwner, bytes.size(), stage(bytes)),
                ErrorCode::corruption, "malformed tuple metadata rejects");
    };
    corrupt(7, std::byte{});                   // Trailer without the count bit.
    corrupt(18, std::byte{2});                 // Unary flag and tuple coexist.
    corrupt(trailer_offset, std::byte{1});     // Too few declared members.
    corrupt(trailer_offset + 1, std::byte{1}); // Excess little-endian count.
    corrupt(trailer_offset + 2, std::byte{3}); // Out-of-range member.
    corrupt(trailer_offset + 4, std::byte{1}); // Nullable member.
    corrupt(trailer_offset + 4, std::byte{2}); // Repeated member.

    const auto truncated = std::span(encoded).first(encoded.size() - 1);
    rejects(paged::read_schema(kRoot, kDatabase, kOwner, truncated.size(), stage(truncated)),
            ErrorCode::corruption, "tuple descriptor cannot exceed the declared stream");
    auto surplus = encoded;
    surplus.push_back(std::byte{});
    rejects(paged::read_schema(kRoot, kDatabase, kOwner, surplus.size(), stage(surplus)),
            ErrorCode::corruption, "tuple descriptor cannot leave trailing bytes");

    constexpr std::array<std::array<std::size_t, 2>, 3> invalid_keys{{{2, 2}, {2, 3}, {2, 1}}};
    for (const auto& invalid : invalid_keys) {
        rejects(paged::encode_schema_definition(table, columns, 128, invalid), ErrorCode::invalid_argument,
                "writer checks each tuple ordinal before emitting any bytes");
    }
    rejects(paged::encode_schema_definition(table, columns, 128, std::span(key).first(1)),
            ErrorCode::invalid_argument, "single member must use the scalar primary-key flag");
    auto unary = columns;
    unary[0].primary_key = true;
    rejects(paged::encode_schema_definition(table, unary, 128, key), ErrorCode::invalid_argument,
            "writer rejects simultaneous scalar and tuple keys");
}

/// Exercise a trailer field split and stop before reading after a malformed earlier member.
void composite_key_chunk_crossing() {
    constexpr std::size_t fixed_schema_bytes = 8 + 2 * (12 + 1);
    const std::array columns{Column{"a", SqlType::bigint, false, false},
                             Column{"b", SqlType::date, false, false}};
    const std::array<std::size_t, 2> key{1, 0};
    const std::string split(paged::kSchemaChunkBytes - fixed_schema_bytes - 1, 't');
    const auto encoded =
        take(paged::encode_schema_definition(split, columns, 2 * paged::kSchemaChunkBytes, key));
    auto fixture = stage(encoded);
    const auto decoded = take(paged::read_schema(kRoot, kDatabase, kOwner, encoded.size(), fixture));
    require(fixture.reads == 2 && std::ranges::equal(decoded.primary_key_columns, key),
            "a member count split between pages decodes little-endian bytes");
    fixture.reads = 0;
    fixture.fail_on_read = 2;
    rejects(paged::read_schema(kRoot, kDatabase, kOwner, encoded.size() - 1, fixture), ErrorCode::limit,
            "tuple stream budget rejects before reading its continuation");
    require(fixture.reads == 1, "budget check precedes the second page read");
    fixture.reads = 0;
    rejects(paged::read_schema(kRoot, kDatabase, kOwner, encoded.size(), fixture), ErrorCode::io,
            "reader reports the original interrupted tuple field");

    const std::string earlier(paged::kSchemaChunkBytes - fixed_schema_bytes - 4, 't');
    auto malformed =
        take(paged::encode_schema_definition(earlier, columns, 2 * paged::kSchemaChunkBytes, key));
    malformed[paged::kSchemaChunkBytes - 2] = std::byte{2};
    fixture = stage(malformed);
    fixture.fail_on_read = 2;
    rejects(paged::read_schema(kRoot, kDatabase, kOwner, malformed.size(), fixture), ErrorCode::corruption,
            "first malformed tuple member takes precedence over a later I/O failure");
    require(fixture.reads == 1, "malformed member stops before the next page");
}

/// Checks that reads consume every exact chunk once and preserve the long table name.
void split_and_wide() {
    const std::string table(paged::kSchemaChunkBytes - 9, 't');
    std::vector<Column> columns;
    columns.reserve(paged::kMaxSchemaColumns);
    columns.push_back({std::string(paged::kMaxSchemaNameBytes, 'x'), SqlType::text, false, true, 181});
    for (std::size_t index = 1; index < paged::kMaxSchemaColumns; ++index) {
        columns.push_back({std::to_string(index), SqlType::bigint});
    }
    const auto stream = take(paged::encode_schema_definition(table, columns, 2 * paged::kMaxSchemaNameBytes));
    auto fixture = stage(stream);
    require(fixture.pages.size() > 2, "fixture has a scalar field split and a name spanning many pages");
    const auto decoded = take(paged::read_schema(kRoot, kDatabase, kOwner, stream.size(), fixture));
    require(fixture.reads == fixture.pages.size() && decoded.table_name == table,
            "reads consume every exact chunk once and preserve the long table name");
    same_columns(decoded.columns, columns);

    fixture.reads = 0;
    rejects(paged::read_schema(kRoot, kDatabase, kOwner, stream.size() - 1, fixture), ErrorCode::limit,
            "read budget rejects a valid large extent after its head");
    require(fixture.reads == 1, "read budget bounds further I/O");
    fixture.reads = 0;
    fixture.fail_on_read = 2;
    rejects(paged::read_schema(kRoot, kDatabase, kOwner, stream.size(), fixture), ErrorCode::io,
            "incomplete read during a split field returns its error without metadata");
}

/// Checks that new paged schema tags and decimal attribute match independent bytes.
void temporal_decimal_attributes() {
    const std::array columns{Column{"d", SqlType::date}, Column{"t", SqlType::timestamp},
                             Column{"n", SqlType::decimal, true, false, 0, 14, 3}};
    const auto stream = take(paged::encode_schema_definition("a", columns, 128));
    constexpr std::uint8_t expected[]{
        1, 0, 0, 0, 3, 0,  0, 0, 'a',               // Table name and column count.
        1, 0, 0, 0, 0, 0,  0, 0, 5,   1, 0, 0, 'd', // Nullable DATE.
        1, 0, 0, 0, 0, 0,  0, 0, 6,   1, 0, 0, 't', // Nullable TIMESTAMP.
        1, 0, 0, 0, 3, 14, 0, 0, 7,   2, 0, 0, 'n', // DECIMAL(14,3) key.
    };
    require(std::ranges::equal(stream, std::as_bytes(std::span(expected))),
            "new paged schema tags and decimal attribute match independent bytes");
    same_columns(take(paged::read_schema(kRoot, kDatabase, kOwner, stream.size(), stage(stream))).columns,
                 columns);
    for (const auto offset : {13U, 40U, 41U}) {
        auto corrupted = stream;
        corrupted[offset] = std::byte{1};
        rejects(paged::read_schema(kRoot, kDatabase, kOwner, stream.size(), stage(corrupted)),
                ErrorCode::corruption,
                "reject temporal attributes and invalid decimal precision or reserved bits");
    }
}

/// Checks that paged time and interval type tags match independent bytes.
void time_and_interval_type_tags() {
    const std::array columns{Column{"a", SqlType::time}, Column{"b", SqlType::time_with_zone},
                             Column{"c", SqlType::timestamp_with_zone},
                             Column{"d", SqlType::year_month_interval},
                             Column{"e", SqlType::day_time_interval}};
    const auto stream = take(paged::encode_schema_definition("t", columns, 128));
    constexpr std::uint8_t expected[]{
        1, 0, 0, 0, 5, 0, 0, 0, 't',               // Table name and column count.
        1, 0, 0, 0, 0, 0, 0, 0, 8,   1, 0, 0, 'a', // TIME.
        1, 0, 0, 0, 0, 0, 0, 0, 9,   1, 0, 0, 'b', // Zoned TIME.
        1, 0, 0, 0, 0, 0, 0, 0, 10,  1, 0, 0, 'c', // Zoned TIMESTAMP.
        1, 0, 0, 0, 0, 0, 0, 0, 11,  1, 0, 0, 'd', // Year-month interval.
        1, 0, 0, 0, 0, 0, 0, 0, 12,  1, 0, 0, 'e', // Day-time interval.
    };
    require(std::ranges::equal(stream, std::as_bytes(std::span(expected))),
            "paged time and interval type tags match independent bytes");
    same_columns(take(paged::read_schema(kRoot, kDatabase, kOwner, stream.size(), stage(stream))).columns,
                 columns);
    for (std::size_t column = 0; column < columns.size(); ++column) {
        auto corrupted = stream;
        corrupted[13 + column * 13] = std::byte{7};
        rejects(paged::read_schema(kRoot, kDatabase, kOwner, stream.size(), stage(corrupted)),
                ErrorCode::corruption, "time and interval types reject unknown modifier codes");
    }
}

/// Checks that malformed clock or interval modifiers reject before schema admission.
void checked_temporal_modifiers() {
    using glifistore::IntervalField;
    const std::array columns{
        Column{.name = "a", .type = SqlType::time_with_zone, .fractional_seconds_precision = 0},
        Column{.name = "b",
               .type = SqlType::day_time_interval,
               .fractional_seconds_precision = 1,
               .interval_qualifier = {IntervalField::minute, IntervalField::second, 2}},
        Column{.name = "c",
               .type = SqlType::year_month_interval,
               .interval_qualifier = {.leading_precision = 19}},
    };
    const auto stream = take(paged::encode_schema_definition("t", columns, 128));
    constexpr std::uint8_t expected[]{
        1, 0, 0, 0, 3,    0,  0, 0, 't',               // Table name and column count.
        1, 0, 0, 0, 1,    0,  0, 0, 9,   1, 0, 0, 'a', // Zoned TIME(0).
        1, 0, 0, 0, 0x56, 2,  2, 0, 12,  1, 0, 0, 'b', // MINUTE(2) TO SECOND(1).
        1, 0, 0, 0, 0,    19, 0, 0, 11,  1, 0, 0, 'c', // YEAR(19) TO MONTH.
    };
    require(std::ranges::equal(stream, std::as_bytes(std::span(expected))),
            "canonical zoned clock and interval attribute words");
    same_columns(take(paged::read_schema(kRoot, kDatabase, kOwner, stream.size(), stage(stream))).columns,
                 columns);
    constexpr std::array corruptions{
        std::pair{13U, std::byte{7}},    // Unknown precision code.
        std::pair{14U, std::byte{1}},    // Clock reserved byte.
        std::pair{26U, std::byte{0x16}}, // Cross-family fields.
        std::pair{26U, std::byte{0x65}}, // Reversed end field.
        std::pair{26U, std::byte{0x36}}, // Noncanonical full day-time code.
        std::pair{26U, std::byte{0x55}}, // Fractional MINUTE.
        std::pair{27U, std::byte{20}},   // Leading precision outside 1..19.
        std::pair{28U, std::byte{7}},    // Unknown precision code.
        std::pair{29U, std::byte{1}},    // Reserved interval byte.
        std::pair{39U, std::byte{0x12}}, // Noncanonical full year-month code.
    };
    for (const auto [offset, byte] : corruptions) {
        auto corrupted = stream;
        corrupted[offset] = byte;
        rejects(paged::read_schema(kRoot, kDatabase, kOwner, stream.size(), stage(corrupted)),
                ErrorCode::corruption,
                "malformed clock or interval modifiers reject before schema admission");
    }
}

/// Checks that final chunk has an exact null next reference.
void rejected_chunk_binding() {
    constexpr auto capacity = paged::kSchemaChunkBytes;
    const std::array columns{Column{"x", SqlType::bigint}};
    const std::string table(capacity, 's');
    const auto stream = take(paged::encode_schema_definition(table, columns, 2 * capacity));
    auto fixture = stage(stream);
    const paged::PageRef second{kRoot.id + 1, kRoot.birth};
    const auto first_part = std::span(stream).first(capacity);
    const auto last_part = std::span(stream).subspan(capacity);

    rejects(paged::decode_schema_chunk(fixture.pages[0], kRoot, kDatabase,
                                       {kOwner.table_id + 1, kOwner.schema_version}),
            ErrorCode::corruption, "valid envelope for another table rejects");
    rejects(paged::decode_schema_chunk(fixture.pages[0], kRoot, kDatabase,
                                       {kOwner.table_id, kOwner.schema_version + 1}),
            ErrorCode::corruption, "valid envelope for another schema version rejects");
    rejects(paged::decode_schema_chunk(fixture.pages[0], kRoot, {kDatabase.low, kDatabase.high + 1}, kOwner),
            ErrorCode::corruption, "valid envelope for another database rejects");
    rejects(paged::decode_schema_chunk(fixture.pages[0], {kRoot.id, kRoot.birth - 1}, kDatabase, kOwner),
            ErrorCode::corruption, "correct address with the wrong incarnation rejects");
    rejects(paged::decode_schema_chunk(
                take(paged::encode_page(paged::PageKind::row, kRoot, kDatabase,
                                        independent_body(stream.size(), 0, second, first_part))),
                kRoot, kDatabase, kOwner),
            ErrorCode::corruption, "a redeclared envelope from another role rejects");

    const std::array invalid{paged::PageRef{},
                             paged::PageRef{second.id, 0},
                             paged::PageRef{0, kRoot.birth},
                             paged::PageRef{kRoot.id, kRoot.birth - 1},
                             paged::PageRef{second.id, kRoot.birth + 1},
                             paged::PageRef{paged::kMaxPageId + 1, kRoot.birth}};
    for (const auto next : invalid) {
        rejects(paged::encode_schema_chunk(kRoot, kDatabase, kOwner, stream.size(), 0, next, first_part),
                ErrorCode::invalid_argument, "nonfinal writer requires a representable nonfuture successor");
        const auto body = independent_body(stream.size(), 0, next, first_part);
        const auto image = take(paged::encode_page(paged::PageKind::catalog, kRoot, kDatabase, body));
        rejects(paged::decode_schema_chunk(image, kRoot, kDatabase, kOwner), ErrorCode::corruption,
                "reader rejects an invalid successor even with a valid envelope CRC");
    }
    rejects(paged::encode_schema_chunk(second, kDatabase, kOwner, stream.size(), capacity, kRoot, last_part),
            ErrorCode::invalid_argument, "final chunk has an exact null next reference");
    rejects(paged::encode_schema_chunk(second, kDatabase, kOwner, stream.size(), capacity + 1, {}, last_part),
            ErrorCode::invalid_argument, "a chunk offset must begin on a capacity boundary");
    rejects(paged::encode_schema_chunk(second, kDatabase, kOwner, stream.size(), capacity, {},
                                       last_part.first(1)),
            ErrorCode::invalid_argument, "final chunk must contain the entire remaining extent");

    auto body = independent_body(stream.size(), 0, second, first_part);
    body[6] = std::byte{1};
    const auto invalid_reserved = take(paged::encode_page(paged::PageKind::catalog, kRoot, kDatabase, body));
    rejects(paged::decode_schema_chunk(invalid_reserved, kRoot, kDatabase, kOwner), ErrorCode::corruption,
            "the body version's reserved bits must be zero");

    fixture.pages[1] = take(paged::encode_schema_chunk(second, kDatabase, kOwner, stream.size() - 1, capacity,
                                                       {}, last_part.first(last_part.size() - 1)));
    rejects(paged::read_schema(kRoot, kDatabase, kOwner, stream.size(), fixture), ErrorCode::corruption,
            "a valid successor with a different extent cannot satisfy its head");
    const paged::PageRef third{second.id + 1, second.birth};
    fixture.pages[1] =
        take(paged::encode_schema_chunk(second, kDatabase, kOwner, stream.size(), 0, third, first_part));
    rejects(paged::read_schema(kRoot, kDatabase, kOwner, stream.size(), fixture), ErrorCode::corruption,
            "a valid head image cannot stand in for its expected continuation");
    rejects(paged::read_schema(second, kDatabase, kOwner, stream.size(), stage(stream)),
            ErrorCode::corruption, "a valid continuation cannot serve as a schema head");
}

/// Checks that independent logical corruption must reject after successful page validation.
void malformed_logical_definition() {
    const std::array columns{Column{"a", SqlType::bigint, true, false}, Column{"b", SqlType::boolean}};
    const auto stream = take(paged::encode_schema_definition("t", columns, 128));
    const auto corrupt = [&](std::size_t offset, std::byte value) {
        auto bytes = stream;
        bytes[offset] = value;
        rejects(paged::read_schema(kRoot, kDatabase, kOwner, bytes.size(), stage(bytes)),
                ErrorCode::corruption,
                "independent logical corruption must reject after successful page validation");
    };
    corrupt(0, std::byte{0});
    corrupt(4, std::byte{0});
    corrupt(4, std::byte{8});
    corrupt(9, std::byte{0});
    corrupt(9, std::byte{255});
    corrupt(13, std::byte{1});
    corrupt(17, std::byte{0});
    corrupt(18, std::byte{3});
    corrupt(18, std::byte{4});
    corrupt(19, std::byte{1});
    corrupt(31, std::byte{2});
    corrupt(34, std::byte{0x61});
    auto trailing = stream;
    trailing.push_back(std::byte{});
    rejects(paged::read_schema(kRoot, kDatabase, kOwner, trailing.size(), stage(trailing)),
            ErrorCode::corruption, "trailing logical bytes reject");

    auto bad = columns;
    bad[1].name = bad[0].name;
    rejects(paged::encode_schema_definition("t", bad, 128), ErrorCode::invalid_argument,
            "writer rejects duplicate byte-exact column names");
    bad = columns;
    bad[0].nullable = true;
    rejects(paged::encode_schema_definition("t", bad, 128), ErrorCode::invalid_argument,
            "writer rejects nullable primary key");
    bad = columns;
    bad[1].primary_key = true;
    bad[1].nullable = false;
    rejects(paged::encode_schema_definition("t", bad, 128), ErrorCode::invalid_argument,
            "writer rejects multiple primary keys");
    bad = columns;
    bad[0].type = static_cast<SqlType>(255);
    rejects(paged::encode_schema_definition("t", bad, 128), ErrorCode::invalid_argument,
            "writer rejects unsupported SQL type");
    bad = columns;
    bad[0].max_length = 1;
    rejects(paged::encode_schema_definition("t", bad, 128), ErrorCode::invalid_argument,
            "width is only supported for text");
    const std::string oversize(paged::kMaxSchemaNameBytes + 1, 't');
    rejects(paged::encode_schema_definition(oversize, columns, std::numeric_limits<std::size_t>::max()),
            ErrorCode::limit, "table name bound follows the legacy schema extent");
    Fixture untouched;
    rejects(paged::read_schema({kRoot.id, 0}, kDatabase, kOwner, 0, untouched), ErrorCode::invalid_argument,
            "a partially null root rejects even before read admission");
    require(untouched.reads == 0, "invalid root issues no reads");
}

} // namespace

/// Runs checked schema streaming and exact-column reconstruction cases.
int main() try {
    independent_bytes();
    composite_key_bytes();
    composite_key_chunk_crossing();
    temporal_decimal_attributes();
    time_and_interval_type_tags();
    checked_temporal_modifiers();
    split_and_wide();
    rejected_chunk_binding();
    malformed_logical_definition();
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
