// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "catalog/native_bigint_block.hpp"
#include "catalog/paged_catalog.hpp"
#include "catalog/paged_rows.hpp"
#include "catalog/row_record_codec.hpp"
#include "core/bounded_borrowed_keys.hpp"
#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"
#include "storage/index/leaf_page.hpp"
#include "storage/record/row_record_page.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <latch>
#include <limits>
#include <memory>
#include <semaphore>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace {
/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Builds a mixed-layout catalog for exact codec round trips.
glifistore::detail::CatalogState sample() {
    using namespace glifistore;
    detail::CatalogState state;
    state.generation = 42;
    detail::Table table;
    table.columns = {{"id", SqlType::bigint, true, false, 0},
                     {"name", SqlType::text, false, true, 100},
                     {"value", SqlType::real, false, true, 0},
                     {"enabled", SqlType::boolean, false, true, 0}};
    table.storage = StorageMode::hybrid;
    auto base = std::make_shared<detail::ColumnSegment>();
    base->row_count = 2;
    base->columns = {{std::int64_t{1}, std::int64_t{2}},
                     {std::string{"one"}, std::monostate{}},
                     {1.25, -2.5},
                     {true, false}};
    table.base = std::move(base);
    table.delta.push_back(Row{{std::numeric_limits<std::int64_t>::min(), std::string{"three"}, 3.5, true}});
    state.tables.emplace("sample", std::move(table));
    return state;
}

/// Checks that typed row records survive encoding and decoding with their exact bytes.
void round_trip() {
    using namespace glifistore::detail;
    const auto original = sample();
    auto encoded = encode_catalog(original);
    require(encoded.has_value(), "encode mixed base/delta catalog");
    const auto decoded = decode_catalog(*encoded);
    require(decoded && decoded->generation == original.generation, "catalog generation round trip");
    const auto& table = decoded->tables.at("sample");
    require(table.base && table.base->row_count == 2 && table.delta.size() == 1,
            "physical base/delta layout preserved");
    const auto rows = materialize(table);
    const auto expected = materialize(original.tables.at("sample"));
    require(rows.size() == expected.size(), "no record duplicated or omitted by codec");
    for (std::size_t index = 0; index < rows.size(); ++index) {
        require(rows[index].values == expected[index].values, "typed record bytes round trip");
    }
    for (std::size_t bytes = 0; bytes < encoded->size(); ++bytes) {
        require(!decode_catalog(std::span<const std::byte>(*encoded).first(bytes)),
                "truncated payload accepted");
    }
    auto trailing = *encoded;
    trailing.push_back(std::byte{0});
    require(!decode_catalog(trailing), "trailing payload bytes accepted");
    auto invalid_boolean = *encoded;
    invalid_boolean.back() = std::byte{2};
    require(!decode_catalog(invalid_boolean), "noncanonical BOOLEAN accepted");
    auto excessive_tables = *encoded;
    excessive_tables[16] = std::byte{0xff};
    require(!decode_catalog(excessive_tables), "oversized table count accepted");
    auto bad_magic = *encoded;
    bad_magic[0] = std::byte{0};
    require(!decode_catalog(bad_magic), "unknown catalog format accepted");
}

/// Confirms bounded codec cuts return a resource error and leave witnesses private.
void codec_allocation_failure() {
    using namespace glifistore;
    using namespace glifistore::detail;

    auto state = sample();
    auto& first = state.tables["ordered"];
    first.columns = {{"id", SqlType::bigint, true, false}};
    first.delta.push_back(Row{{std::int64_t{1}}});
    const auto canonical = encode_catalog(state);
    require(canonical.has_value(), "encode the allocation fixture");

    const auto check_cuts = [](const auto& operation, const auto& verify) {
        constexpr std::size_t max_cuts = 128;
        for (std::size_t cut = 0; cut != max_cuts; ++cut) {
            const auto checked = [&] {
                const test::AllocationFailure exhausted{cut};
                return operation();
            }();
            verify(checked);
            if (checked) {
                require(cut > 0, "the allocation fixture must exercise at least one cut");
                return;
            }
            require(checked.error().code == ErrorCode::limit && checked.error().message.empty(),
                    "the codec reports allocation failure without allocating a diagnostic");
        }
        require(false, "the small fixture must succeed after its bounded allocation prefix");
    };

    check_cuts([&] { return encode_catalog(state); },
               [&](const auto& encoded) {
                   require(!encoded || *encoded == *canonical, "encoding retry preserves canonical bytes");
               });
    check_cuts([&] { return decode_catalog(*canonical); },
               [&](const auto& decoded) {
                   if (decoded) {
                       const auto reencoded = encode_catalog(*decoded);
                       require(reencoded && *reencoded == *canonical,
                               "decode retry restores the same catalog");
                   }
               });
    check_cuts([&] { return validate_catalog(state); },
               [&](const auto& size) {
                   require(!size || *size == canonical->size(), "counting retry matches canonical bytes");
               });

    // The oversized tentative extent traverses the catalog before retrying with a growing writer.
    constexpr std::size_t stale_extent = 64 * 1024;
    check_cuts([&] { return encode_indexed_catalog(state, stale_extent); },
               [&](const auto& indexed) {
                   if (indexed) {
                       require(*indexed == *canonical && first.fixed_point_layout && first.memory_primary_key,
                               "successful retry installs the ordered witnesses and exact payload");
                   } else {
                       require(!first.fixed_point_layout && !first.memory_primary_key,
                               "allocation rejection must not install a witness from an earlier table");
                   }
               });

    const auto bad_row = [&] {
        const test::AllocationFailure exhausted;
        return encode_row_record({}, first.columns, 0);
    }();
    require(!bad_row && bad_row.error().code == ErrorCode::limit && bad_row.error().message.empty(),
            "allocation failure while reporting invalid arguments uses the same checked boundary");
}

/// Checks derived statistics do not change canonical legacy bytes.
void column_bounds_are_derived() {
    using namespace glifistore;
    using namespace glifistore::detail;
    CatalogState original;
    auto& table = original.tables["bounds"];
    table.columns = {{"n", SqlType::bigint}, {"absent", SqlType::bigint}, {"label", SqlType::text}};
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = 256;
    base->columns.resize(table.columns.size(), std::vector<Value>(base->row_count));
    base->columns[0].front() = std::numeric_limits<std::int64_t>::min();
    base->columns[0].back() = std::numeric_limits<std::int64_t>::max();
    base->columns[2].front() = std::string{"retained"};
    table.base = std::move(base);

    const auto payload = encode_catalog(original);
    require(payload.has_value(), "encode raw base without statistics");
    const auto decoded = decode_catalog(*payload);
    require(decoded.has_value(), "decode typed base and derive statistics");
    const auto& bounds = decoded->tables.at("bounds").base->bigint_bounds;
    require(bounds.size() == table.columns.size() && bounds[0].has_value && bounds[0].has_null &&
                bounds[0].minimum == std::numeric_limits<std::int64_t>::min() &&
                bounds[0].maximum == std::numeric_limits<std::int64_t>::max() && bounds[1].has_null &&
                !bounds[1].has_value && !bounds[2].has_value && !bounds[2].has_null,
            "decoder distinguishes BIGINT endpoints, all NULLs and ineligible columns");
    const auto reencoded = encode_catalog(*decoded);
    require(reencoded.has_value() && *reencoded == *payload,
            "derived statistics do not change canonical legacy bytes");
}

/// Checks that golden catalog preserves counted text and exact scalar values.
void golden_catalog_bytes_and_segment_bounds() {
    using namespace glifistore;
    using namespace glifistore::detail;

    const std::uint8_t fixture[] = {
        'G', 'S', 'C', 'A', 'T', '0', '0', '1',              // Catalog format.
        8,   7,   6,   5,   4,   3,   2,   1,                // Generation.
        1,   0,   0,   0,                                    // One table.
        1,   0,   0,   0,   't',                             // Table name.
        2,   5,   0,   0,   0,                               // HYBRID with five columns.
        1,   0,   0,   0,   'n', 0,   2,   0,    0,    0, 0, // Nullable BIGINT.
        1,   0,   0,   0,   'v', 2,   0,   0,    0,    0, 0, // Non-nullable TEXT.
        1,   0,   0,   0,   'b', 3,   0,   0,    0,    0, 0, // Non-nullable BOOLEAN.
        1,   0,   0,   0,   'i', 0,   0,   0,    0,    0, 0, // Non-nullable BIGINT.
        1,   0,   0,   0,   'r', 1,   0,   0,    0,    0, 0, // Non-nullable DOUBLE.
        1,   0,   0,   0,   0,   0,   0,   0,                // One base row.
        0,                                                   // NULL.
        3,   3,   0,   0,   0,   'A', 0,   0xff,             // Three text bytes, including NUL.
        4,   1,                                              // TRUE.
        1,   7,   0,   0,   0,   0,   0,   0,    0,          // BIGINT 7.
        2,   0,   0,   0,   0,   0,   0,   0xf4, 0x3f,       // DOUBLE 1.25.
        1,   0,   0,   0,   0,   0,   0,   0,                // One delta row.
        0,                                                   // NULL.
        3,   0,   0,   0,   0,                               // Empty text.
        4,   0,                                              // FALSE.
        1,   0,   0,   0,   0,   0,   0,   0,    0,          // BIGINT 0.
        2,   0,   0,   0,   0,   0,   0,   0,    0,          // DOUBLE 0.
    };
    const auto bytes = std::as_bytes(std::span(fixture));
    const auto decoded = decode_catalog(bytes);
    require(decoded && decoded->generation == 0x0102030405060708ULL && decoded->tables.size() == 1,
            "decode golden catalog header");
    const auto& table = decoded->tables.at("t");
    require(table.base && table.base->row_count == 1 && table.delta.size() == 1,
            "golden catalog base/delta layout");
    const auto rows = materialize(table);
    require(rows.size() == 2 &&
                rows[0].values == std::vector<Value>{std::monostate{}, std::string("A\0\xff", 3), true,
                                                     std::int64_t{7}, 1.25} &&
                rows[1].values ==
                    std::vector<Value>{std::monostate{}, std::string{}, false, std::int64_t{0}, 0.0},
            "golden catalog preserves counted text and exact scalar values");
    const auto extent = validate_catalog(*decoded);
    require(extent && *extent == bytes.size(), "count-only extent matches the golden payload");
    const auto encoded = encode_catalog(*decoded, *extent);
    require(encoded && std::ranges::equal(*encoded, bytes), "reserved encoding matches golden bytes");

    constexpr std::size_t delta_count_bytes = 8;
    constexpr std::size_t delta_cell_bytes = 1 + 5 + 2 + 9 + 9;
    constexpr std::size_t fixed_base_tail = 2 * kCatalogBigintCellBytes;
    const auto bigint_offset = bytes.size() - delta_cell_bytes - delta_count_bytes - fixed_base_tail;
    auto invalid_bigint = *encoded;
    invalid_bigint[bigint_offset] = std::byte{2}; // Complete DOUBLE in a nonnullable BIGINT column.
    const auto wrong_type = decode_catalog(invalid_bigint);
    require(!wrong_type && wrong_type.error().code == ErrorCode::corruption &&
                wrong_type.error().message == "persisted value type does not match schema",
            "typed column decode preserves the ordinary type diagnostic");

    const auto no_delta_count =
        decode_catalog(bytes.first(bytes.size() - delta_count_bytes - delta_cell_bytes));
    require(!no_delta_count && no_delta_count.error().code == ErrorCode::corruption &&
                no_delta_count.error().message == "truncated base column segment",
            "base admission requires space for the delta count");
    const auto short_delta = decode_catalog(bytes.first(bytes.size() - 1));
    require(!short_delta && short_delta.error().code == ErrorCode::corruption &&
                short_delta.error().message == "truncated delta records",
            "delta admission requires the full schema minimum width");
}

/// Checks that native BIGINT count and emission match canonical V2 bytes.
void golden_native_bigint_delta() {
    using namespace glifistore;
    using namespace glifistore::detail;
    const std::uint8_t fixture[] = {
        'G', 'S',  'C',  'A',  'T',  '0',  '0',  '1',              // Catalog format.
        1,   0,    0,    0,    0,    0,    0,    0,                // Generation.
        1,   0,    0,    0,                                        // One table.
        1,   0,    0,    0,    't',                                // Table name.
        2,   2,    0,    0,    0,                                  // HYBRID with two columns.
        1,   0,    0,    0,    'a',  0,    0,    0,    0,    0, 0, // Non-nullable BIGINT.
        1,   0,    0,    0,    'b',  0,    0,    0,    0,    0, 0, // Non-nullable BIGINT.
        0,   0,    0,    0,    0,    0,    0,    0,                // No base rows.
        1,   0,    0,    0,    0,    0,    0,    0,                // One delta row.
        1,   0,    0,    0,    0,    0,    0,    0,    0x80,       // BIGINT minimum.
        1,   0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f,       // BIGINT maximum.
    };
    const auto bytes = std::as_bytes(std::span(fixture));
    const auto decoded = decode_catalog(bytes);
    require(decoded.has_value(), "decode nonnullable BIGINT payload");
    const auto& delta = decoded->tables.at("t").delta;
    require(delta.stores_bigints() && delta.size() == 1, "admitted schema selects a native BIGINT delta");
    const std::array expected{std::numeric_limits<std::int64_t>::min(),
                              std::numeric_limits<std::int64_t>::max()};
    require(std::ranges::equal(delta.bigints_at(0), expected), "native delta retains signed extrema");
    const auto extent = validate_catalog(*decoded);
    const auto encoded = encode_catalog(*decoded);
    require(extent && *extent == bytes.size() && encoded && std::ranges::equal(*encoded, bytes),
            "native BIGINT count and emission match canonical V2 bytes");

    const auto first_tag = bytes.size() - 2 * kCatalogBigintCellBytes;
    const auto second_tag = first_tag + kCatalogBigintCellBytes;
    auto malformed = std::vector<std::byte>(bytes.begin(), bytes.end());
    malformed[second_tag] = std::byte{4};
    malformed[second_tag + 1] = std::byte{2};
    const auto bad_boolean = decode_catalog(malformed);
    require(!bad_boolean && bad_boolean.error().message == "invalid persisted BOOLEAN",
            "reader validates the malformed cell before its schema type");
    malformed[first_tag] = std::byte{0};
    const auto bad_null = decode_catalog(malformed);
    require(!bad_null && bad_null.error().message == "persisted NULL violates schema",
            "the earlier NULL precedes the later malformed cell");

    auto invalid = *decoded;
    invalid.tables.at("t").columns = {{"a", SqlType::bigint}, {"b", SqlType::bigint}};
    require(!validate_catalog(invalid) && !encode_catalog(invalid),
            "native delta rejects incompatible schema");

    invalid.tables.at("t").columns = {{"a", SqlType::bigint, false, false}};
    const auto wrong_extent = validate_catalog(invalid);
    const auto wrong_emission = encode_catalog(invalid);
    require(!wrong_extent && !wrong_emission &&
                wrong_extent.error().message == "invalid delta record dimensions" &&
                wrong_emission.error().message == wrong_extent.error().message,
            "native routes reject a directory width inconsistent with the schema");

    auto multiblock = *decoded;
    auto& appended = multiblock.tables.at("t").delta;
    constexpr std::size_t row_count = 2 * DeltaRows::kRowsPerBlock + 3;
    for (std::size_t ordinal = 1; ordinal < row_count; ++ordinal) {
        const auto row = appended.append_bigints_row(2);
        row[0] = static_cast<std::int64_t>(ordinal);
        row[1] = -row[0];
    }
    const auto multiblock_bytes = encode_catalog(multiblock);
    require(multiblock_bytes.has_value(), "encode native multi-block fixture");
    const auto reopened = decode_catalog(*multiblock_bytes);
    require(reopened.has_value(), "reopen native multi-block fixture");
    const auto& restored = reopened->tables.at("t").delta;
    const auto multiblock_extent = validate_catalog(multiblock);
    const auto reencoded = encode_catalog(*reopened);
    require(multiblock_extent && *multiblock_extent == multiblock_bytes->size() &&
                restored.size() == row_count && reencoded && *reencoded == *multiblock_bytes,
            "native count, logical block emission and decode agree on all bytes");
    for (std::size_t ordinal = 0; ordinal < row_count; ++ordinal) {
        require(std::ranges::equal(restored.bigints_at(ordinal), appended.bigints_at(ordinal)),
                "decoded native block retains every row, including its partially occupied tail");
    }
    auto invalid_block = *multiblock_bytes;
    const auto block_tag = first_tag + (DeltaRows::kRowsPerBlock * 2 + 1) * kCatalogBigintCellBytes;
    invalid_block[block_tag] = std::byte{4};
    invalid_block[block_tag + 1] = std::byte{2};
    invalid_block[block_tag + kCatalogBigintCellBytes] = std::byte{0};
    const auto bad_block_cell = decode_catalog(invalid_block);
    require(!bad_block_cell && bad_block_cell.error().code == ErrorCode::corruption &&
                bad_block_cell.error().message == "invalid persisted BOOLEAN",
            "block reopen resumes precisely at the first malformed cell after its valid prefix");
}

/// Checks validated catalog reproduces independent temporal and decimal bytes.
void golden_temporal_decimal_catalog() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr std::uint8_t fixture[]{
        'G', 'S',  'C',  'A',  'T',  '0',  '0',  '1',  1,    0, 0, 0, 0, 0, 0, 0, // Generation.
        1,   0,    0,    0,                                                       // One table.
        1,   0,    0,    0,    't',                                               // Table name.
        0,   3,    0,    0,    0,                                                 // ROW with three columns.
        1,   0,    0,    0,    'd',  4,    0,    0,    0,    0, 0,                // DATE.
        1,   0,    0,    0,    's',  5,    0,    0,    0,    0, 0,                // TIMESTAMP.
        1,   0,    0,    0,    'n',  6,    0,    3,    4,    0, 0,                // DECIMAL(4,3).
        0,   0,    0,    0,    0,    0,    0,    0,                               // No base rows.
        1,   0,    0,    0,    0,    0,    0,    0,                               // One delta row.
        5,   0xfe, 0xff, 0xff, 0xff,                                              // Two days before epoch.
        6,   0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,    // One microsecond before epoch.
        7,   0x50, 0xfb, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 3, // Coefficient -1200, scale 3.
    };
    const auto bytes = std::as_bytes(std::span(fixture));
    const auto decoded = decode_catalog(bytes);
    require(decoded.has_value(), "admit the independent temporal and decimal catalog");
    const auto& table = decoded->tables.at("t");
    const auto cells = table.delta[0];
    require(std::get<Date>(cells[0]).days_since_epoch() == -2 &&
                std::get<Timestamp>(cells[1]).microseconds_since_epoch() == -1 &&
                std::get<Decimal>(cells[2]).coefficient() == -1200 &&
                std::get<Decimal>(cells[2]).scale() == 3 && table.columns[2].decimal_precision == 4 &&
                table.columns[2].decimal_scale == 3,
            "catalog decodes signed temporal fields and the declared DECIMAL scale");
    const auto extent = validate_catalog(*decoded);
    const auto encoded = encode_catalog(*decoded);
    require(extent && *extent == bytes.size() && encoded && std::ranges::equal(*encoded, bytes),
            "validated catalog reproduces independent temporal and decimal bytes");
    const auto row = bytes.last(24);
    const auto row_encoded = encode_row_record(cells, table.columns, row.size());
    const auto row_decoded = decode_row_record(row, table.columns);
    require(row_encoded && std::ranges::equal(*row_encoded, row) && row_decoded &&
                std::get<Decimal>(row_decoded->values[2]).scale() == 3,
            "paged v2 row record preserves the catalog cell representation");
    constexpr std::array corruptions{std::pair{60U, std::byte{1}}, std::pair{61U, std::byte{1}},
                                     std::pair{83U, std::byte{0x80}}, std::pair{92U, std::byte{0x80}},
                                     std::pair{102U, std::byte{1}}};
    for (const auto [offset, byte] : corruptions) {
        std::vector<std::byte> malformed(bytes.begin(), bytes.end());
        malformed[offset] = byte;
        const auto rejected = decode_catalog(malformed);
        require(!rejected && rejected.error().code == ErrorCode::corruption,
                "reject malformed temporal range or decimal attribute/cell scale");
    }
    require(!decode_catalog(bytes.first(bytes.size() - 1)), "reject truncated decimal scale");
}

/// Checks catalog reproduces independent time and interval bytes.
void golden_time_interval_catalog() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr std::uint8_t fixture[]{
        'G', 'S',  'C',  'A',  'T',  '0',  '0',  '1',  1,    0, 0, 0, 0, 0, 0, 0, // Generation.
        1,   0,    0,    0,                                                       // One table.
        1,   0,    0,    0,    't',                                               // Table name.
        0,   5,    0,    0,    0,                                                 // ROW with five columns.
        1,   0,    0,    0,    'a',  7,    0,    0,    0,    0, 0,                // TIME.
        1,   0,    0,    0,    'b',  8,    0,    0,    0,    0, 0,                // Zoned TIME.
        1,   0,    0,    0,    'c',  9,    0,    0,    0,    0, 0,                // Zoned TIMESTAMP.
        1,   0,    0,    0,    'd',  10,   0,    0,    0,    0, 0,                // Year-month interval.
        1,   0,    0,    0,    'e',  11,   0,    0,    0,    0, 0,                // Day-time interval.
        0,   0,    0,    0,    0,    0,    0,    0,                               // No base rows.
        1,   0,    0,    0,    0,    0,    0,    0,                               // One delta row.
        8,   1,    0,    0,    0,    0,    0,    0,    0,    // One microsecond after midnight.
        9,   0,    1,    0,    0,    0,    0,    0,    0,    // 256 microseconds after UTC midnight.
        10,  0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, // One microsecond before UTC epoch.
        11,  0xf2, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, // Negative fourteen months.
        12,  0,    0,    1,    0,    0,    0,    0,    0,    // Positive 65536 microseconds.
    };
    const auto bytes = std::as_bytes(std::span(fixture));
    const auto decoded = decode_catalog(bytes);
    require(decoded.has_value(), "admit independent time and interval catalog");
    const auto& table = decoded->tables.at("t");
    const auto cells = table.delta[0];
    require(std::get<Time>(cells[0]).coordinate() == 1 &&
                std::get<TimeWithZone>(cells[1]).coordinate() == 256 &&
                std::get<TimestampWithZone>(cells[2]).coordinate() == -1 &&
                std::get<YearMonthInterval>(cells[3]).coordinate() == -14 &&
                std::get<DayTimeInterval>(cells[4]).coordinate() == 65536,
            "admitted catalog returns all five canonical coordinates");
    const auto extent = validate_catalog(*decoded);
    const auto encoded = encode_catalog(*decoded);
    require(extent && *extent == bytes.size() && encoded && std::ranges::equal(*encoded, bytes),
            "catalog reproduces independent time and interval bytes");
    const auto row = bytes.last(45);
    const auto row_encoded = encode_row_record(cells, table.columns, row.size());
    const auto row_decoded = decode_row_record(row, table.columns);
    require(row_encoded && std::ranges::equal(*row_encoded, row) && row_decoded &&
                std::ranges::equal(row_decoded->values, cells),
            "paged v2 record preserves all five clock and interval types");
    for (std::size_t column = 0; column < table.columns.size(); ++column) {
        auto corrupted = *encoded;
        const auto coordinate = std::span(corrupted).last(row.size()).subspan(column * 9 + 1, 8);
        std::ranges::fill(coordinate, std::byte{});
        coordinate.back() = std::byte{0x80};
        const auto bad_value = decode_catalog(corrupted);
        require(!bad_value && bad_value.error().code == ErrorCode::corruption,
                "minimum signed coordinate is outside the persisted domain");
        corrupted = *encoded;
        corrupted[37 + column * 11] = std::byte{7};
        const auto bad_attribute = decode_catalog(corrupted);
        require(!bad_attribute && bad_attribute.error().code == ErrorCode::corruption,
                "invalid clock precision or interval qualifier code rejects");
    }
    require(!decode_row_record(row.first(row.size() - 1), table.columns), "reject a truncated coordinate");
}

/// Checks that catalog preserves checked temporal modifiers and signed coordinates.
void golden_temporal_modifiers() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr std::uint8_t fixture[]{
        'G', 'S',  'C',  'A',  'T',  '0',  '0',  '1',  1,    0, 0, 0, 0, 0, 0, 0, // Generation.
        1,   0,    0,    0,                                                       // One table.
        1,   0,    0,    0,    't',                                               // Table name.
        0,   2,    0,    0,    0,                                                 // ROW with two columns.
        1,   0,    0,    0,    'a',  7,    0,    4,    0,    0, 0,                // TIME(3).
        1,   0,    0,    0,    'b',  11,   0,    0x45, 2,    0, 0,                // HOUR(2) TO MINUTE.
        0,   0,    0,    0,    0,    0,    0,    0,                               // No base rows.
        1,   0,    0,    0,    0,    0,    0,    0,                               // One delta row.
        8,   0xe8, 3,    0,    0,    0,    0,    0,    0,                         // 1 ms after midnight.
        12,  0,    0xc9, 0x80, 0xed, 0xf5, 0xff, 0xff, 0xff,                      // -12 hours, one minute.
    };
    const auto bytes = std::as_bytes(std::span(fixture));
    const auto decoded = decode_catalog(bytes);
    require(decoded.has_value(), "admit the independent temporal modifier catalog");
    const auto& table = decoded->tables.at("t");
    const auto values = table.delta[0];
    require(table.columns[0].fractional_seconds_precision == 3 &&
                table.columns[1].interval_qualifier ==
                    IntervalQualifier{IntervalField::hour, IntervalField::minute, 2} &&
                std::get<Time>(values[0]).coordinate() == 1'000 &&
                std::get<DayTimeInterval>(values[1]).coordinate() == -43'260'000'000,
            "catalog preserves checked temporal modifiers and signed coordinates");
    const auto encoded = encode_catalog(*decoded);
    require(encoded && std::ranges::equal(*encoded, bytes), "catalog reproduces modifier attributes");
    constexpr std::array corruptions{
        std::pair{38U, std::byte{1}},    // Reserved clock attribute byte.
        std::pair{48U, std::byte{0x36}}, // Noncanonical code for full qualifier.
        std::pair{49U, std::byte{20}},   // Invalid leading precision.
        std::pair{50U, std::byte{1}},    // Fraction requires end field SECOND.
        std::pair{51U, std::byte{1}},    // Reserved interval attribute byte.
        std::pair{37U, std::byte{3}},    // TIME(2) cannot store the 1 ms value.
        std::pair{49U, std::byte{1}},    // Interval leading field must fit one digit.
        std::pair{78U, std::byte{1}},    // Coordinate violates end field MINUTE.
    };
    for (const auto [offset, byte] : corruptions) {
        std::vector<std::byte> malformed(bytes.begin(), bytes.end());
        malformed[offset] = byte;
        const auto rejected = decode_catalog(malformed);
        require(!rejected && rejected.error().code == ErrorCode::corruption,
                "reject malformed or inexact temporal modifier metadata");
    }

    std::vector<Column> columns(table.columns.begin(), table.columns.end());
    columns[1].interval_qualifier.leading_precision = 1;
    require(!encode_row_record(values, columns, 18) && !decode_row_record(bytes.last(18), columns),
            "paged v2 row record checks interval precision in both directions");
}

/// Checks reopened schema reproduces the exact bytes.
void shared_table_columns() {
    using namespace glifistore;
    using namespace glifistore::detail;
    const auto pinned = sample();
    auto candidate = pinned;
    const auto& original = pinned.tables.at("sample").columns;
    auto& edited = candidate.tables.at("sample").columns;
    require(&edited[1] == &original[1], "catalog copies retain one column owner");
    const auto baseline = encode_catalog(pinned);

    std::vector<Column> replacement(edited.begin(), edited.end());
    replacement[1].name = std::string(80, 'n');
    const auto name = replacement[1].name;
    edited = std::move(replacement);
    require(&edited[1] != &original[1] && edited[1].name == name && original[1].name == "name",
            "replacing private metadata preserves the pinned schema");

    const auto unchanged = encode_catalog(pinned);
    const auto updated = encode_catalog(candidate);
    require(baseline && unchanged && updated && *unchanged == *baseline && *updated != *baseline,
            "private schema replacement leaves the original wire bytes unchanged");
    const auto decoded = decode_catalog(*updated);
    require(decoded && decoded->tables.at("sample").columns[1].name == name,
            "reopened catalog owns the same column metadata");
    const auto reencoded = encode_catalog(*decoded);
    require(reencoded && *reencoded == *updated, "reopened schema reproduces the exact bytes");
}

/// Checks rejection of malformed catalog state, including duplicate or NULL primary keys.
void malformed_state() {
    using namespace glifistore;
    auto state = sample();
    state.tables.at("sample").delta.mutable_at(0)[0] = std::int64_t{1};
    require(!detail::encode_catalog(state), "duplicate PRIMARY KEY encoded");
    state = sample();
    state.tables.at("sample").delta.mutable_at(0)[0] = std::monostate{};
    require(!detail::encode_catalog(state), "NULL PRIMARY KEY encoded");
    state = sample();
    state.tables.at("sample").delta.mutable_at(0)[2] = std::numeric_limits<double>::infinity();
    require(!detail::encode_catalog(state), "infinite DOUBLE encoded");
    state = sample();
    state.tables.at("sample").delta.mutable_at(0)[1] = std::string(101, 'a');
    require(!detail::encode_catalog(state), "VARCHAR constraint ignored by codec");
    state = sample();
    auto& columns = state.tables.at("sample").columns;
    auto duplicate = std::vector<Column>(columns.begin(), columns.end());
    duplicate[1].name = duplicate[0].name;
    columns = std::move(duplicate);
    require(!detail::encode_catalog(state), "duplicate column name encoded");
    state = sample();
    auto ragged = std::make_shared<detail::ColumnSegment>(*state.tables.at("sample").base);
    ragged->columns[0].pop_back();
    state.tables.at("sample").base = std::move(ragged);
    require(!detail::encode_catalog(state), "ragged column segment encoded");
}

/// Checks that count-only validation and reserved encoding preserve the first checked encoding error.
void count_only_validation() {
    using namespace glifistore;
    using namespace glifistore::detail;

    const auto require_rejection_parity = [](const CatalogState& state, std::string_view diagnostic) {
        const auto encoded = encode_catalog(state);
        const auto validated = validate_catalog(state);
        const auto reserved = encode_catalog(state, std::size_t{4096});
        require(!encoded && !validated && !reserved && encoded.error().message == diagnostic &&
                    validated.error().code == encoded.error().code &&
                    validated.error().message == encoded.error().message &&
                    validated.error().offset == encoded.error().offset &&
                    reserved.error().code == encoded.error().code &&
                    reserved.error().message == encoded.error().message &&
                    reserved.error().offset == encoded.error().offset,
                "count-only validation and reserved encoding preserve the first checked encoding error");
    };
    auto mixed = sample();
    const auto extent = validate_catalog(mixed);
    const auto ordinary = encode_catalog(mixed);
    require(extent && ordinary && *extent == ordinary->size(), "count matches mixed base/delta encoding");
    for (const auto hint : {*extent, std::size_t{1}, std::numeric_limits<std::size_t>::max()}) {
        const auto reserved = encode_catalog(mixed, hint);
        require(reserved && *reserved == *ordinary,
                "exact, undersized and oversized hints preserve canonical bytes");
    }
    mixed.tables.at("sample").delta.mutable_at(0)[2] = std::numeric_limits<double>::infinity();
    require_rejection_parity(mixed, "non-finite persisted DOUBLE");
    mixed.tables.at("sample").delta.mutable_at(0)[0] = std::int64_t{1};
    require_rejection_parity(mixed, "duplicate persisted PRIMARY KEY");

    CatalogState keys;
    Table table;
    table.columns = {{"v", SqlType::text, true, false, 0}};
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = 1;
    base->columns = {{std::string(256, 'a')}};
    table.base = std::move(base);
    table.delta.push_back(Row{{std::string(256, 'b')}});
    keys.tables.emplace("keys", std::move(table));
    require(validate_catalog(keys).has_value() && encode_catalog(keys).has_value(),
            "key membership admits distinct borrowed TEXT values");
    keys.tables.at("keys").delta.mutable_at(0)[0] = std::string(256, 'a');
    require_rejection_parity(keys, "duplicate persisted PRIMARY KEY");

    // Account for 64 tables with four-byte names, one one-byte column name and five TEXT rows each.
    constexpr std::size_t header_bytes = 8 + 8 + 4;
    constexpr std::size_t table_metadata = (4 + 4) + (1 + 4) + (4 + 1 + 1 + 1 + 4) + 8 + 8;
    constexpr std::size_t table_count = 64;
    constexpr std::size_t text_rows = 5;
    constexpr std::size_t table_bytes = table_metadata + text_rows * (1 + 4);
    constexpr std::size_t last_text_bytes = kMaxSnapshotBytes - header_bytes - table_count * table_bytes -
                                            (table_count * text_rows - 1) * kMaxTextBytes;
    static_assert(last_text_bytes > 0 && last_text_bytes < kMaxTextBytes);
    auto full = std::make_shared<ColumnSegment>();
    full->row_count = text_rows;
    full->columns.emplace_back(text_rows, std::string(kMaxTextBytes, 'x'));
    auto last = std::make_shared<ColumnSegment>(*full);
    auto& last_text = std::get<std::string>(last->columns.front().back());
    last_text.resize(last_text_bytes);
    CatalogState bounded;
    for (std::size_t index = 0; index < table_count; ++index) {
        Table entry;
        entry.columns = {{"v", SqlType::text, false, true, 0}};
        entry.base = index + 1 == table_count ? last : full;
        bounded.tables.emplace("t" + std::to_string(100 + index), std::move(entry));
    }
    const auto full_extent = validate_catalog(bounded);
    require(full_extent && *full_extent == kMaxSnapshotBytes, "count-only accepts the exact 320 MiB cap");
    last_text.push_back('x');
    const auto oversized = validate_catalog(bounded);
    require(!oversized && oversized.error().code == ErrorCode::limit &&
                oversized.error().message == "catalog snapshot exceeds 320 MiB limit",
            "count-only rejects one byte beyond the cap using shared input storage");

    constexpr std::size_t native_rows = 64;
    constexpr auto native_extent = table_metadata + native_rows * kCatalogBigintCellBytes;
    static_assert(last_text_bytes > native_extent);
    last_text.resize(last_text_bytes - native_extent + 1);
    Table native;
    native.columns = {{"v", SqlType::bigint, false, false}};
    native.delta = DeltaRows(DeltaRows::Format::bigints);
    for (std::size_t ordinal = 0; ordinal < native_rows; ++ordinal) {
        native.delta.append_bigints_row(1)[0] = static_cast<std::int64_t>(ordinal);
    }
    bounded.tables.emplace("t200", std::move(native));
    const auto rejected_span = encode_catalog(bounded, kMaxSnapshotBytes);
    require(!rejected_span && rejected_span.error().code == ErrorCode::limit &&
                rejected_span.error().message == "catalog snapshot exceeds 320 MiB limit",
            "native BIGINT emission retains the canonical rejection one byte over the cap");
}

/// Count identical physical cells once for each table that encodes them.
void catalog_cell_limit_across_tables() {
    using namespace glifistore;
    using namespace glifistore::detail;

    constexpr auto table_count = kMaxCells / kMaxRows;
    static_assert(table_count > 1 && table_count < kMaxTables && kMaxCells % kMaxRows == 0);
    Table table;
    table.columns = {{"v", SqlType::bigint, false, false}};
    auto shared = std::make_shared<ColumnSegment>();
    shared->row_count = kMaxRows;
    shared->prepare_columns(table.columns);
    shared->dense_bigints.front().resize(kMaxRows, 7);
    table.base = std::move(shared);

    CatalogState catalog;
    for (std::size_t index = 0; index < table_count; ++index) {
        catalog.tables.emplace("t" + std::to_string(index), table);
    }
    auto& excess = catalog.tables["z"];
    excess.columns = table.columns;
    const auto exact = validate_catalog(catalog);
    require(exact && *exact < kMaxSnapshotBytes,
            "the exact global cell allowance fits below the independent snapshot byte cap");

    excess.delta.push_back(Row{{std::int64_t{1}}});
    const auto rejected = validate_catalog(catalog);
    require(!rejected && rejected.error().code == ErrorCode::limit,
            "one additional cell in a separate table exhausts the global cell allowance");
}

/// Parses and applies one statement directly to the fixture catalog.
glifistore::Result<glifistore::QueryResult> execute(glifistore::detail::CatalogState& state,
                                                    std::string_view input,
                                                    std::span<const glifistore::Value> parameters = {}) {
    const auto statement = glifistore::sql::parse(input);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    return glifistore::detail::run_statement(state, *statement, parameters);
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Checks generic INSERT detects an embedded-zero key from the delta.
void generic_dml_primary_key_validation() {
    using namespace glifistore;
    using namespace glifistore::detail;

    CatalogState legacy_real;
    take(execute(legacy_real, "CREATE TABLE sample (id DOUBLE PRIMARY KEY, payload BIGINT NOT NULL)"));
    auto& rows = legacy_real.tables.at("sample").delta;
    rows.push_back(Row{{8.0, std::int64_t{1}}});
    rows.push_back(Row{{std::int64_t{4}, std::int64_t{2}}});
    rows.push_back(Row{{4.0, std::int64_t{3}}});
    require(take(execute(legacy_real, "UPDATE sample SET payload = payload + 1")).affected_rows == 3 &&
                std::holds_alternative<std::int64_t>(rows[1][0]) &&
                std::holds_alternative<double>(rows[2][0]),
            "disordered REAL keys keep distinct numeric variant identities");
    const auto duplicate = [](const Result<QueryResult>& result) {
        return !result && result.error().code == ErrorCode::constraint &&
               result.error().message == "duplicate PRIMARY KEY";
    };
    auto malformed = legacy_real;
    malformed.tables.at("sample").delta.push_back(Row{{std::int64_t{4}, std::monostate{}}});
    const auto earlier = execute(malformed, "UPDATE sample SET payload = payload WHERE FALSE");
    require(!earlier && earlier.error().message == "NULL violates constraint on payload",
            "a failing cell takes precedence over a duplicate key from the same row");
    rows.push_back(Row{{std::int64_t{4}, std::int64_t{4}}});
    rows.push_back(Row{{std::int64_t{6}, std::monostate{}}});
    require(duplicate(execute(legacy_real, "UPDATE sample SET payload = payload WHERE FALSE")),
            "an exact variant duplicate takes precedence over a failing later row");

    auto database = take(Database::open(":memory:"));
    take(
        database.execute("CREATE TABLE keyed (id TEXT PRIMARY KEY, payload BIGINT NOT NULL) STORAGE HYBRID"));
    const std::string first{"b\0base", 6};
    const std::string tail{"b\0tail", 6};
    take(database.execute("INSERT INTO keyed VALUES (?, 1), ('a', 2)", first));
    require(database.consolidate().has_value(), "consolidate TEXT key base");
    take(database.execute("INSERT INTO keyed VALUES (?, 3)", tail));
    auto writer = take(database.begin_transaction());
    require(duplicate(writer.execute("UPDATE keyed SET id = ? WHERE payload = 3", first)),
            "materialized UPDATE detects an embedded-zero key from the base");
    require(duplicate(writer.execute("INSERT INTO keyed VALUES (?, 4)", tail)),
            "generic INSERT detects an embedded-zero key from the delta");
    const auto bad_value = writer.execute("INSERT INTO keyed VALUES (?, 4), ('fresh', NULL)", first);
    require(!bad_value && bad_value.error().message == "NULL violates constraint on payload",
            "INSERT still evaluates and coerces rows before membership validation");
    require(take(writer.query("SELECT id FROM keyed WHERE payload = 3")).rows.front().values ==
                std::vector<Value>{tail},
            "failed DML leaves the candidate transaction unchanged");
    take(writer.execute("UPDATE keyed SET payload = 4 WHERE payload = 3"));
    require(writer.commit().has_value(), "successful mutation after checked DML failures commits");
    require(take(database.query("SELECT id FROM keyed WHERE payload = 4")).rows.front().values ==
                std::vector<Value>{tail},
            "the original TEXT key bytes remain unchanged");
}

/// Checks paged catalog bytes round-trip canonically.
void durable_paged_catalog_codec() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr auto page_bytes = storage::kSnapshotPageBytes;

    CatalogState original;
    original.generation = 42;
    auto& table = original.tables["records"];
    table.storage = StorageMode::row;
    table.columns = {{"label", SqlType::text},
                     {"id", SqlType::bigint, true, false},
                     {"score", SqlType::real},
                     {"enabled", SqlType::boolean}};
    const Row first{{std::string("A\0B", 3), std::int64_t{-1}, -0.0, true}};
    const Row second{{std::monostate{}, std::int64_t{7}, 1.5, std::monostate{}}};
    table.delta.push_back(first);
    table.delta.push_back(second);
    const auto encoded = take(encode_paged_catalog(original));
    require(encoded && is_paged_catalog(encoded->payload) && encoded->root == 3 &&
                encoded->payload.size() == 3 * page_bytes,
            "one ROW catalog uses exactly three full pages");
    const auto input = std::span<const std::byte>{encoded->payload};
    constexpr std::array magic{std::byte{'G'}, std::byte{'S'}, std::byte{'C'}, std::byte{'A'},
                               std::byte{'T'}, std::byte{'0'}, std::byte{'0'}, std::byte{'2'}};
    const auto schema_size = core::read_le<std::uint32_t>(input.subspan<16, 4>());
    require(std::ranges::equal(input.first<8>(), magic) &&
                core::read_le<std::uint64_t>(input.subspan<8, 8>()) == 42 &&
                core::read_le<std::uint32_t>(input.subspan<20, 4>()) == 2 &&
                core::read_le<std::uint64_t>(input.subspan<24, 8>()) == 3 &&
                core::read_le<std::uint32_t>(input.subspan<32, 4>()) == 1 &&
                core::read_le<std::uint32_t>(input.subspan<36, 4>()) == 0 && schema_size <= page_bytes - 40,
            "paged header has the explicit wire fields");
    const auto schema = take(decode_catalog(input.subspan(40, schema_size)));
    require(schema.generation == 42 && schema.tables.size() == 1 && schema.tables.at("records").delta.empty(),
            "embedded ordinary schema contains no row copy");

    const auto decoded = take(decode_paged_catalog(input));
    const auto& decoded_table = decoded.tables.at("records");
    require(decoded.generation == 42 && decoded.paged_root == 3 && !decoded_table.fixed_point_layout &&
                decoded_table.delta.size() == 2 && std::ranges::equal(decoded_table.delta[0], first.values) &&
                std::ranges::equal(decoded_table.delta[1], second.values) &&
                std::bit_cast<std::uint64_t>(std::get<double>(decoded_table.delta[0][2])) ==
                    (std::uint64_t{1} << 63),
            "decode restores the owning rows in slot order and the durable root");
    const auto rebuilt = take(encode_paged_catalog(decoded));
    require(rebuilt && rebuilt->root == encoded->root && rebuilt->payload == encoded->payload,
            "paged catalog bytes round-trip canonically");
    require(!is_paged_catalog(take(encode_catalog(original))) && is_paged_catalog(input.first<8>()),
            "dispatch distinguishes ordinary and damaged paged payloads");

    const auto corrupt = [](std::span<const std::byte> bytes) {
        const auto result = decode_paged_catalog(bytes);
        require(!result && result.error().code == ErrorCode::corruption, "malformed paged catalog admitted");
    };
    corrupt(input.first(input.size() - 1));
    auto malformed = encoded->payload;
    malformed.push_back(std::byte{});
    corrupt(malformed);
    const std::array offsets{std::size_t{8},  std::size_t{16}, std::size_t{20},
                             std::size_t{24}, std::size_t{32}, std::size_t{36},
                             page_bytes - 1,  page_bytes,      2 * page_bytes};
    for (const auto offset : offsets) {
        malformed = encoded->payload;
        malformed[offset] ^= std::byte{1};
        corrupt(malformed);
    }

    malformed = encoded->payload;
    auto records = std::span{malformed}.subspan(page_bytes, page_bytes);
    require(take(storage::detail::erase_row_record(records, 1)), "prepare a canonical page with a dead slot");
    corrupt(malformed);
    malformed = encoded->payload;
    auto leaf = std::span{malformed}.last(page_bytes);
    const auto first_key = paged_bigint_key(-1);
    const auto second_key = paged_bigint_key(7);
    require(storage::detail::initialize_index_leaf(leaf).has_value() &&
                storage::detail::insert_index_leaf(leaf, {first_key, take(pack_paged_row_locator(2, 2))})
                    .has_value() &&
                storage::detail::insert_index_leaf(leaf, {second_key, take(pack_paged_row_locator(2, 1))})
                    .has_value(),
            "prepare a canonical leaf with mismatched bindings");
    corrupt(malformed);

    auto multiple_tables = original;
    multiple_tables.tables.emplace("other", table);
    require(!take(encode_paged_catalog(multiple_tables)), "multiple tables choose the ordinary format");
    auto bulky = original;
    bulky.tables.at("records").delta.mutable_at(0)[0] = std::string(page_bytes, 'x');
    require(!take(encode_paged_catalog(bulky)) && encode_catalog(bulky),
            "an oversized inline record stays representable in the ordinary format");
    auto wide_metadata = original;
    auto& metadata_columns = wide_metadata.tables.at("records").columns;
    auto widened = std::vector<Column>(metadata_columns.begin(), metadata_columns.end());
    widened[0].name = std::string(page_bytes, 'a');
    metadata_columns = std::move(widened);
    require(!take(encode_paged_catalog(wide_metadata)) && encode_catalog(wide_metadata),
            "oversized metadata stays representable in the ordinary format");

    auto duplicate = original;
    duplicate.tables.at("records").delta.push_back(first);
    const auto invalid = encode_paged_catalog(duplicate);
    require(!invalid && invalid.error().code == ErrorCode::corruption,
            "duplicate key retains catalog diagnostics");

    auto advanced = encoded->payload;
    const auto header = std::span{advanced}.first<page_bytes>();
    require(advance_paged_catalog_generation(header, 42, 43, encoded->root).has_value(),
            "advance the metadata in a single-page catalog");
    original.generation = 43;
    const auto next = take(encode_paged_catalog(original));
    require(next && next->payload == advanced, "advancing both legacy generation fields matches a rebuild");
}

/// Checks the catalog descriptor binds an exact extent and root.
void multipage_paged_catalog_codec() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr auto page_bytes = storage::kSnapshotPageBytes;

    CatalogState state;
    state.generation = 17;
    auto& table = state.tables["records"];
    table.storage = StorageMode::row;
    table.columns = {{"id", SqlType::bigint, true, false}, {"text", SqlType::text}};
    const std::array<std::int64_t, 3> keys{256, -1, 7};
    for (const auto key : keys) {
        table.delta.push_back(Row{{key, std::string(page_bytes / 2, key == -1 ? 'x' : 'y')}});
    }

    const auto encoded = take(encode_paged_catalog(state));
    require(encoded && encoded->payload[7] == std::byte{'3'} && encoded->root == 5 &&
                encoded->payload.size() == 5 * page_bytes && is_paged_catalog(encoded->payload),
            "three large records place the root after all record pages");
    const auto payload = std::span<const std::byte>{encoded->payload};
    require(core::read_le<std::uint64_t>(payload.subspan<24, 8>()) == 5 &&
                core::read_le<std::uint32_t>(payload.subspan<36, 4>()) == 3,
            "the catalog descriptor binds an exact extent and root");
    const auto leaf = take(storage::detail::IndexLeafView::open(payload.last<page_bytes>()));
    const auto decoded = take(decode_paged_catalog(payload));
    require(decoded.paged_root == 5 && decoded.tables.at("records").delta.size() == keys.size(),
            "restore the relocated root and all decoded rows");
    for (std::size_t index = 0; index < keys.size(); ++index) {
        require(leaf.find(paged_bigint_key(keys[index])) == take(pack_paged_row_locator(index + 2, 1)) &&
                    std::ranges::equal(decoded.tables.at("records").delta[index], table.delta[index]),
                "preserve insertion order and the exact page-local locator");
    }
    const auto rebuilt = take(encode_paged_catalog(decoded));
    require(rebuilt && rebuilt->payload == encoded->payload, "multipage bytes round-trip canonically");

    const auto corrupt = [](std::span<const std::byte> bytes) {
        const auto result = decode_paged_catalog(bytes);
        require(!result && result.error().code == ErrorCode::corruption,
                "malformed multipage catalog admitted");
    };
    corrupt(payload.first(payload.size() - page_bytes));
    auto damaged = encoded->payload;
    core::write_le<std::uint64_t>(std::span{damaged}.subspan<24, 8>(), 4);
    corrupt(damaged);
    damaged = encoded->payload;
    core::write_le<std::uint32_t>(std::span{damaged}.subspan<36, 4>(), 9);
    corrupt(damaged);
    damaged = encoded->payload;
    require(
        storage::detail::initialize_row_record_page(std::span{damaged}.subspan(2 * page_bytes, page_bytes))
            .has_value(),
        "prepare a valid but empty intermediate record page");
    corrupt(damaged);
    damaged = encoded->payload;
    const Row short_row{{keys[1], std::string{"short"}}};
    const auto shortened = take(encode_row_record(short_row.values, table.columns, page_bytes));
    require(take(storage::detail::replace_row_record(std::span{damaged}.subspan(2 * page_bytes, page_bytes),
                                                     1, shortened)),
            "prepare a valid record that belongs on the preceding page");
    corrupt(damaged);

    auto advanced = encoded->payload;
    const auto header = std::span{advanced}.first<page_bytes>();
    require(!advance_paged_catalog_generation(header, 16, 17, encoded->root) &&
                !advance_paged_catalog_generation(header, 17, 19, encoded->root) &&
                !advance_paged_catalog_generation(header, 17, 18, encoded->root - 1) &&
                advanced == encoded->payload,
            "stale generation, skipped generation and wrong root leave private metadata intact");
    advanced[48] ^= std::byte{1};
    const auto malformed_header = advanced;
    require(!advance_paged_catalog_generation(header, 17, 18, encoded->root) && advanced == malformed_header,
            "a malformed nested generation leaves private metadata intact");
    std::ranges::copy(encoded->payload, advanced.begin());
    require(advance_paged_catalog_generation(header, 17, 18, encoded->root).has_value(),
            "advance both generations without changing the payload layout");
    state.generation = 18;
    const auto next = take(encode_paged_catalog(state));
    require(next && next->payload == advanced, "multipage generation patch matches a rebuild byte for byte");

    for (std::size_t index = keys.size(); index < kMaxPagedCatalogRecordPages; ++index) {
        table.delta.push_back(
            Row{{100 + static_cast<std::int64_t>(index), std::string(page_bytes / 2, 'z')}});
    }
    const auto maximum_pages = take(encode_paged_catalog(state));
    require(maximum_pages && maximum_pages->root == kMaxPagedCatalogRecordPages + 2 &&
                take(decode_paged_catalog(maximum_pages->payload)).tables.at("records").delta.size() ==
                    kMaxPagedCatalogRecordPages,
            "the maximum record page count remains readable");
    table.delta.push_back(Row{{std::int64_t{1000}, std::string(page_bytes / 2, 'z')}});
    require(!take(encode_paged_catalog(state)) && encode_catalog(state),
            "record page overflow falls back to ordinary encoding");

    table.delta.clear();
    for (std::int64_t key = 0; key < 512; ++key) {
        table.delta.push_back(Row{{key, std::monostate{}}});
    }
    const auto maximum_rows = take(encode_paged_catalog(state));
    require(maximum_rows && maximum_rows->root == 3 && maximum_rows->payload[7] == std::byte{'3'} &&
                take(decode_paged_catalog(maximum_rows->payload)).tables.at("records").delta.size() == 512,
            "the new version also admits its extended row count in a single record page");
    table.delta.push_back(Row{{std::int64_t{512}, std::monostate{}}});
    require(!take(encode_paged_catalog(state)) && encode_catalog(state),
            "row count overflow falls back to ordinary encoding");
}

template <typename T>
concept ReadableRowValue = requires(const glifistore::Row& row) { row.get<T>(0); };

static_assert(ReadableRowValue<std::monostate>);
static_assert(ReadableRowValue<std::int64_t>);
static_assert(ReadableRowValue<double>);
static_assert(ReadableRowValue<std::string>);
static_assert(ReadableRowValue<bool>);
static_assert(!ReadableRowValue<std::uint64_t>);
static_assert(!ReadableRowValue<std::string_view>);
static_assert(!ReadableRowValue<const std::string>);
static_assert(std::same_as<decltype(std::declval<const glifistore::Row&>().get<std::string>(0)),
                           glifistore::Result<std::reference_wrapper<const std::string>>>);

/// Checks that typed access and expected errors leave the row unchanged.
void typed_row_access() {
    using namespace glifistore;
    const Row row{{std::monostate{}, std::int64_t{42}, 1.25, std::string(65536, 'x'), true}};
    const auto before = row.values;
    take(row.get<std::monostate>(0));
    require(take(row.get<std::int64_t>(1)).get() == 42 && take(row.get<double>(2)).get() == 1.25 &&
                take(row.get<bool>(4)).get(),
            "typed row values are borrowed successfully");
    const auto text = take(row.get<std::string>(3));
    require(std::addressof(text.get()) == std::get_if<std::string>(&row.values[3]) &&
                text.get().size() == 65536,
            "typed text access borrows the stored string without copying");
    const auto missing = row.get<std::int64_t>(row.values.size());
    const auto excessive = row.get<bool>(std::numeric_limits<std::size_t>::max());
    const auto empty = Row{}.get<bool>(0);
    require(!missing && missing.error().code == ErrorCode::invalid_argument && !excessive &&
                excessive.error().code == ErrorCode::invalid_argument && !empty &&
                empty.error().code == ErrorCode::invalid_argument,
            "invalid row indices return expected errors");
    const auto wrong = row.get<double>(1);
    const auto null_as_text = row.get<std::string>(0);
    const auto text_as_null = row.get<std::monostate>(3);
    require(!wrong && wrong.error().code == ErrorCode::invalid_argument && !null_as_text &&
                null_as_text.error().code == ErrorCode::invalid_argument && !text_as_null &&
                text_as_null.error().code == ErrorCode::invalid_argument,
            "type mismatch and SQL NULL require exact typed access");
    require(row.values == before, "typed access and expected errors leave the row unchanged");
}

/// Checks that typed row encoding matches its independent golden bytes.
void typed_inline_row_record() {
    using namespace glifistore;
    using namespace glifistore::detail;
    const std::array columns{
        Column{"minimum", SqlType::bigint, true, false},
        Column{"maximum", SqlType::bigint},
        Column{"signed_zero", SqlType::real},
        Column{"bytes", SqlType::text, false, true, 3},
        Column{"empty", SqlType::text},
        Column{"enabled", SqlType::boolean},
        Column{"disabled", SqlType::boolean},
        Column{"missing", SqlType::bigint},
    };
    const std::vector<Value> values{std::numeric_limits<std::int64_t>::min(),
                                    std::numeric_limits<std::int64_t>::max(),
                                    -0.0,
                                    std::string("A\0\xff", 3),
                                    std::string{},
                                    true,
                                    false,
                                    std::monostate{}};
    constexpr std::uint8_t fixture[]{
        1, 0,    0,    0,    0,    0,    0,    0,    0x80, // Minimum BIGINT.
        1, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f, // Maximum BIGINT.
        2, 0,    0,    0,    0,    0,    0,    0,    0x80, // Negative DOUBLE zero.
        3, 3,    0,    0,    0,    'A',  0,    0xff,       // TEXT with zero and high bytes.
        3, 0,    0,    0,    0,                            // Empty TEXT.
        4, 1,                                              // TRUE.
        4, 0,                                              // FALSE.
        0,                                                 // NULL.
    };
    const auto bytes = std::as_bytes(std::span{fixture});
    auto encoded = take(encode_row_record(values, columns, bytes.size()));
    require(std::ranges::equal(encoded, bytes), "typed row encoding matches its independent golden bytes");
    const auto decoded = take(decode_row_record(encoded, columns));
    require(decoded.values == values &&
                std::bit_cast<std::uint64_t>(take(decoded.get<double>(2)).get()) == (std::uint64_t{1} << 63),
            "typed row round trip preserves values and DOUBLE sign bits");

    CatalogState catalog;
    auto& table = catalog.tables["records"];
    table.storage = StorageMode::row;
    table.columns = std::vector<Column>(columns.begin(), columns.end());
    table.delta.push_back(Row{values});
    const auto payload = take(encode_catalog(catalog));
    require(std::ranges::equal(std::span{payload}.last(bytes.size()), encoded),
            "the row bytes match the actual GSCAT001 delta suffix");

    const auto require_error = [](const auto& result, ErrorCode code, std::string_view message) {
        require(!result && result.error().code == code, message);
    };
    for (std::size_t size = 0; size < bytes.size(); ++size) {
        require_error(decode_row_record(bytes.first(size), columns), ErrorCode::corruption,
                      "every strict prefix of an inline row is rejected");
    }
    auto malformed = encoded;
    malformed.push_back(std::byte{});
    require_error(decode_row_record(malformed, columns), ErrorCode::corruption, "trailing bytes rejected");
    malformed = encoded;
    malformed.front() = std::byte{0x7f};
    require_error(decode_row_record(malformed, columns), ErrorCode::corruption, "unknown cell tag rejected");
    malformed = encoded;
    malformed[malformed.size() - 2] = std::byte{2};
    const auto bad_boolean = decode_row_record(malformed, columns);
    require(!bad_boolean && bad_boolean.error().code == ErrorCode::corruption &&
                bad_boolean.error().message == "invalid persisted BOOLEAN",
            "inline BOOLEAN must be canonical");
    auto invalid_columns = columns;
    invalid_columns[3].max_length = 2;
    const auto first_error = decode_row_record(malformed, invalid_columns);
    require(!first_error && first_error.error().code == ErrorCode::corruption &&
                first_error.error().message == "persisted text violates size limit",
            "an earlier inline schema failure precedes a later malformed wire field");
    malformed = encoded;
    // The third cell begins after two nine-byte BIGINT cells.
    malformed[25] = std::byte{0xf0};
    malformed[26] = std::byte{0x7f};
    require_error(decode_row_record(malformed, columns), ErrorCode::corruption,
                  "inline DOUBLE must be finite");

    auto invalid_values = values;
    invalid_values.front() = std::monostate{};
    require_error(encode_row_record(invalid_values, columns, bytes.size()), ErrorCode::corruption,
                  "the typed encoder rejects a NULL key");
    invalid_values.front() = false;
    require_error(encode_row_record(invalid_values, columns, bytes.size()), ErrorCode::corruption,
                  "the typed encoder rejects a mismatched value alternative");
    require_error(encode_row_record(values, invalid_columns, bytes.size()), ErrorCode::corruption,
                  "the typed encoder checks the declared TEXT size");
    require_error(decode_row_record(bytes, invalid_columns), ErrorCode::corruption,
                  "the typed decoder checks the declared TEXT size");
    invalid_columns[3].type = static_cast<SqlType>(255);
    require_error(decode_row_record(bytes, invalid_columns), ErrorCode::invalid_argument,
                  "invalid schema types reject before minimum-width indexing");
    require_error(encode_row_record(std::span{values}.first(1), columns, bytes.size()),
                  ErrorCode::invalid_argument, "invalid positional row width is rejected");
    require_error(encode_row_record(values, columns, bytes.size() - 1), ErrorCode::limit,
                  "an exact inline allowance is enforced before emission");
    require_error(encode_row_record(values, columns, kMaxEncodedRowRecordBytes + 1),
                  ErrorCode::invalid_argument, "the requested allowance must fit the codec ceiling");

    constexpr std::size_t text_overhead = 5;
    const std::array large_columns{Column{"body", SqlType::text}};
    const std::array<Value, 1> large_values{std::string(kMaxEncodedRowRecordBytes - text_overhead, 'z')};
    auto large = take(encode_row_record(large_values, large_columns, kMaxEncodedRowRecordBytes));
    require(large.size() == kMaxEncodedRowRecordBytes &&
                take(decode_row_record(large, large_columns)).values.front() == large_values.front(),
            "codec ceiling admits an exact extent");
    large.push_back(std::byte{});
    require_error(decode_row_record(large, large_columns), ErrorCode::corruption,
                  "decode rejects an extent above the hard ceiling");

    std::ranges::fill(encoded, std::byte{});
    require(take(decoded.get<std::string>(3)).get() == std::string("A\0\xff", 3),
            "a decoded row owns its TEXT independently of the source bytes");
}

/// Checks exact mixed numeric comparison above DOUBLE integer precision, NULL logic and simultaneous assignments.
void execution_semantics() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (id BIGINT PRIMARY KEY, n BIGINT, flag BOOLEAN, description TEXT)"));
    take(execute(state, "INSERT INTO a VALUES (1, 9007199254740993, NULL, 'x'), (2, NULL, TRUE, 'y')"));
    const auto nulls =
        take(execute(state, "SELECT flag AND FALSE, flag OR TRUE, NOT flag, n = NULL FROM a WHERE id = 1"));
    require(!take(nulls.rows[0].get<bool>(0)).get() && take(nulls.rows[0].get<bool>(1)).get(),
            "SQL three-valued logic annihilators failed");
    require(std::holds_alternative<std::monostate>(nulls.rows[0].values[2]) &&
                std::holds_alternative<std::monostate>(nulls.rows[0].values[3]),
            "SQL NULL propagation failed");
    const auto exact =
        take(execute(state, "SELECT n > 9007199254740992.0, n = 9007199254740992.0 FROM a WHERE id=1"));
    require(take(exact.rows[0].get<bool>(0)).get() && !take(exact.rows[0].get<bool>(1)).get(),
            "mixed numeric comparison rounded BIGINT");
    const auto grouped = take(execute(state, "SELECT flag, COUNT(n), COUNT(*), SUM(n) FROM a GROUP BY flag"));
    require(grouped.rows.size() == 2, "NULL grouping failed");
    require(!execute(state, "SELECT SUM(description) FROM a WHERE FALSE"),
            "binder accepted invalid aggregate hidden by filter");
    require(!execute(state, "SELECT id, SUM(n) FROM a"), "ungrouped projection accepted");
    require(!execute(state, "SELECT COUNT(SUM(n)) FROM a"), "nested aggregate accepted");
    require(!execute(state, "SELECT n FROM a WHERE n"), "non-BOOLEAN predicate accepted");
    require(!execute(state, "SELECT id + 9223372036854775807 FROM a"), "BIGINT addition overflow accepted");
    require(!execute(state, "SELECT -9223372036854775808 / -1 FROM a"), "BIGINT division overflow accepted");
    require(!execute(state, "SELECT -9223372036854775808 * -1 FROM a"),
            "BIGINT multiplication overflow accepted");
    require(!execute(state, "SELECT 9223372036854775807 - -1 FROM a"),
            "BIGINT subtraction overflow accepted");
    require(!execute(state, "SELECT 1 / 0 FROM a"), "division by zero accepted");
    take(execute(state, "UPDATE a SET n = id, id = n WHERE id=1"));
    const auto simultaneous = take(execute(state, "SELECT id, n FROM a WHERE n=1"));
    require(take(simultaneous.rows[0].get<std::int64_t>(0)).get() == 9007199254740993 &&
                take(simultaneous.rows[0].get<std::int64_t>(1)).get() == 1,
            "UPDATE assignments were sequential");
}

/// Checks 100 COUNT evaluations use exactly the ten-million-unit budget.
void bounded_aggregation() {
    using namespace glifistore;
    constexpr std::size_t row_count = 99999;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (n BIGINT) STORAGE HYBRID"));
    auto base = std::make_shared<detail::ColumnSegment>();
    base->row_count = row_count;
    base->columns.emplace_back(row_count, Value{std::int64_t{1}});
    state.tables.at("a").base = std::move(base);
    std::string input = "SELECT COUNT(*)";
    for (int index = 1; index < 100; ++index) {
        input += ", COUNT(*)";
    }
    const auto exact = take(execute(state, input + " FROM a"));
    require(
        exact.rows.size() == 1 && exact.rows[0].values.size() == 100 &&
            std::ranges::all_of(exact.rows[0].values,
                                [](const Value& count) { return count == Value{std::int64_t{row_count}}; }),
        "100 COUNT evaluations use exactly the ten-million-unit budget");
    const auto excessive = execute(state, input + ", COUNT(*) FROM a");
    require(!excessive && excessive.error().code == ErrorCode::limit,
            "aggregate execution budget was not enforced across bulk counts");
    const auto later_error = execute(state, input + ", 1 / 0 FROM a");
    require(!later_error && later_error.error().code == ErrorCode::limit,
            "exhausted budget must precede a later expression error");
}

/// Binds positional parameters for an INSERT and a checked SELECT on the same catalog.
void parameter_binding() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (id BIGINT PRIMARY KEY, name TEXT)"));
    const std::array<Value, 2> values = {std::int64_t{42}, std::string{"Mario"}};
    take(execute(state, "INSERT INTO a VALUES (?, ?)", values));
    const auto selected =
        take(execute(state, "SELECT name FROM a WHERE id = ?", std::span<const Value>(values).first(1)));
    require(selected.rows.size() == 1 && take(selected.rows[0].get<std::string>(0)).get() == "Mario",
            "parameterized INSERT and SELECT binding failed");
    require(!execute(state, "SELECT name FROM a WHERE id = ?"), "missing parameter accepted");
    require(!execute(state, "SELECT name FROM a", values), "extra parameters accepted");
}

/// Compares const-snapshot SELECT with ordinary execution and checks source and result ownership.
void const_snapshot_execution() {
    using namespace glifistore;
    auto mutable_state = sample();
    const auto before = detail::encode_catalog(mutable_state);
    require(before.has_value(), "encode const snapshot fixture");
    const auto statement = sql::parse("SELECT id, name, value FROM sample WHERE id = ?");
    require(statement.has_value(), "parse const snapshot SELECT");
    const auto& command = std::get<sql::Select>(*statement);
    const std::array<Value, 1> parameters{std::int64_t{1}};
    const auto& snapshot = mutable_state;
    const auto borrowed = detail::run_select(snapshot, command, parameters);
    const auto existing = detail::run_statement(mutable_state, *statement, parameters);
    require(borrowed && existing && borrowed->columns == existing->columns && borrowed->rows.size() == 1 &&
                borrowed->rows.size() == existing->rows.size(),
            "const snapshot SELECT result dimensions differ");
    require(borrowed->rows[0].values == existing->rows[0].values &&
                take(borrowed->rows[0].get<std::string>(1)).get() == "one",
            "const snapshot SELECT values differ");
    const auto after_selection = detail::encode_catalog(mutable_state);
    require(after_selection && *after_selection == *before, "SELECT mutated the source catalog");
    require(!detail::run_select(snapshot, command, {}), "const snapshot accepted missing parameters");
    const std::array<Value, 2> extra{std::int64_t{1}, true};
    require(!detail::run_select(snapshot, command, extra), "const snapshot accepted extra parameters");
    const auto missing = sql::parse("SELECT * FROM missing");
    require(missing && !detail::run_select(snapshot, std::get<sql::Select>(*missing), {}),
            "const snapshot accepted missing table");

    detail::CatalogState rows;
    take(execute(rows, "CREATE TABLE a (id BIGINT PRIMARY KEY, name TEXT)"));
    const std::string long_text(65536, 'x');
    const std::array<Value, 2> values{std::int64_t{1}, long_text};
    take(execute(rows, "INSERT INTO a VALUES (?, ?)", values));
    const auto row_select = sql::parse("SELECT name FROM a WHERE id = 1");
    require(row_select.has_value(), "parse row snapshot SELECT");
    const auto result = detail::run_select(rows, std::get<sql::Select>(*row_select), {});
    require(result && result->rows.size() == 1 &&
                take(result->rows[0].get<std::string>(0)).get() == long_text,
            "borrowed delta SELECT lost string contents");
    take(execute(rows, "UPDATE a SET name = 'changed' WHERE id = 1"));
    require(take(result->rows[0].get<std::string>(0)).get() == long_text,
            "result string borrowed mutable source storage");
}

/// Exercises an eligible parallel SELECT and checks that the worker pool preserves base and delta row order.
void select_worker_admission() {
    using namespace glifistore;
    using namespace glifistore::detail;

    auto source = sample();
    const auto statement = take(sql::parse("SELECT id, name FROM sample"));
    const auto& selection = std::get<sql::Select>(statement);
    DatabaseState workers;
    workers.max_workers = 4;
    require(take(run_select(source, selection, {}, &workers)).rows.size() == 3 && !workers.executor,
            "below-threshold SELECT must leave the pool uncreated");

    auto& table = source.tables.at("sample");
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = 1025;
    base->columns.resize(table.columns.size());
    for (std::size_t row = 0; row < base->row_count; ++row) {
        base->columns[0].emplace_back(static_cast<std::int64_t>(row));
        base->columns[1].emplace_back(row % 7 == 0 ? Value{} : Value(std::string(35, 'x')));
        base->columns[2].emplace_back(1.25);
        base->columns[3].emplace_back(true);
    }
    table.base = std::move(base);
    const auto zero = take(sql::parse("SELECT id, name FROM sample FETCH FIRST 0 ROWS ONLY"));
    require(take(run_select(source, std::get<sql::Select>(zero), {}, &workers)).rows.empty() &&
                !workers.executor,
            "zero FETCH must finish before starting a pool");

    const auto reference = take(run_select(source, selection, {}));
    const auto equal_result = [&](const QueryResult& result) {
        return result.columns == reference.columns &&
               std::ranges::equal(result.rows, reference.rows, {}, &Row::values, &Row::values);
    };
    require(equal_result(take(run_select(source, selection, {}, &workers))) && workers.executor &&
                workers.executor->worker_count() == workers.max_workers,
            "eligible SELECT must create the bounded pool and preserve base and delta rows");
    workers.parallel_thresholds.select_scan_min_rows = 5;
    const auto count = take(sql::parse("SELECT COUNT(id), COUNT(name) FROM sample"));
    const auto& count_selection = std::get<sql::Select>(count);
    const auto count_reference = take(run_select(source, count_selection, {}));

    auto* const executor = workers.executor.get();
    std::latch entered{1};
    std::binary_semaphore release{0};
    bool callback_started = false;
    Result<void> occupying_result;
    std::jthread occupying([&](std::stop_token token) {
        const std::stop_callback on_stop(token, [&] { release.release(); });
        occupying_result = executor->parallel_for(1, [&](std::size_t) {
            callback_started = true;
            entered.count_down();
            release.acquire();
        });
        if (!callback_started) {
            entered.count_down();
        }
    });
    entered.wait();
    require(callback_started, "fixture must occupy the executor before the test query");
    const auto fallback = run_select(source, selection, {}, &workers);
    const auto count_fallback = run_select(source, count_selection, {}, nullptr, nullptr, &workers);
    occupying.request_stop();
    occupying.join();
    require(occupying_result && fallback && equal_result(*fallback) && workers.executor.get() == executor,
            "busy fallback must preserve the exact result and reuse the same pool");
    require(
        count_fallback && count_fallback->columns == count_reference.columns &&
            std::ranges::equal(count_fallback->rows, count_reference.rows, {}, &Row::values, &Row::values),
        "busy count scan must preserve serial results");
}

/// Updates a narrow projection while preserving untouched cells and their owners.
void narrow_updates() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (id BIGINT PRIMARY KEY, name TEXT, n BIGINT)"));
    const std::string long_text(65536, 'x');
    const std::array<Value, 3> values{std::int64_t{1}, long_text, std::int64_t{7}};
    take(execute(state, "INSERT INTO a VALUES (?, ?, ?)", values));
    take(execute(state, "UPDATE a SET n = n + 1 WHERE id = 1"));
    const auto selected = take(execute(state, "SELECT name, n FROM a"));
    require(take(selected.rows[0].get<std::string>(0)).get() == long_text &&
                take(selected.rows[0].get<std::int64_t>(1)).get() == 8,
            "narrow UPDATE altered an untouched string column");
    const auto before = detail::encode_catalog(state);
    require(before.has_value(), "encode before failing UPDATE");
    require(!execute(state, "UPDATE a SET name = 'changed', n = 1 / 0"),
            "failing prepared UPDATE was accepted");
    const auto after_failure = detail::encode_catalog(state);
    require(after_failure && *after_failure == *before, "failed prepared UPDATE published assignments");
}

/// Checks that a later-row UPDATE failure preserves every row in the prior working catalog.
void working_extent_publication() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE retained (id BIGINT PRIMARY KEY, body TEXT) STORAGE HYBRID"));
    auto writer = take(database.begin_transaction());
    take(writer.execute("INSERT INTO retained VALUES (1, 'first')"));
    const std::string body(32768, 'k');
    take(writer.execute("UPDATE retained SET body = ? WHERE id = 1", body));

    const auto rejected = writer.execute("INSERT INTO retained VALUES (2, ?), (1, 'duplicate')", body);
    require(!rejected && rejected.error().code == ErrorCode::constraint,
            "a later failed write leaves the previously validated candidate in place");
    constexpr std::string_view query = "SELECT id, body FROM retained ORDER BY id";
    const std::vector<Value> expected{std::int64_t{1}, body};
    const auto working = take(writer.query(query));
    require(working.rows.size() == 1 && working.rows.front().values == expected,
            "a read observes the last successful candidate after failed write");
    take(writer.execute("INSERT INTO retained VALUES (2, 'second')"));
    const auto failed_update = writer.execute("UPDATE retained SET body = 'changed' WHERE 1 / (2 - id) > 0");
    require(!failed_update && failed_update.error().message == "invalid BIGINT division",
            "a later UPDATE predicate error rejects the statement");
    const std::vector<Value> second{std::int64_t{2}, std::string{"second"}};
    const auto after_update = take(writer.query(query));
    require(after_update.rows.size() == 2 && after_update.rows[0].values == expected &&
                after_update.rows[1].values == second,
            "a later-row UPDATE failure preserves every row in the prior working catalog");
    require(take(database.query(query)).rows.empty(), "private candidate is unpublished before commit");
    require(writer.commit().has_value(), "memory commit accepts the previously validated candidate");
    const auto committed = take(database.query(query));
    require(committed.rows.size() == 2 && committed.rows[0].values == expected &&
                committed.rows[1].values == second,
            "publication uses the current validated candidate after a failed replacement");

    require(database.consolidate().has_value(), "build an immutable base for INSERT validation");
    auto mixed = take(database.begin_transaction());
    take(mixed.execute("INSERT INTO retained VALUES (3, 'delta')"));
    const auto duplicate_base = mixed.execute("INSERT INTO retained VALUES (4, 'candidate'), (1, 'base')");
    const auto duplicate_delta = mixed.execute("INSERT INTO retained VALUES (3, 'duplicate')");
    require(!duplicate_base && duplicate_base.error().code == ErrorCode::constraint && !duplicate_delta &&
                duplicate_delta.error().code == ErrorCode::constraint,
            "borrowed INSERT validation enforces uniqueness across base and delta");
    const auto after_inserts = take(mixed.query(query));
    require(after_inserts.rows.size() == 3 && after_inserts.rows[0].values == expected &&
                after_inserts.rows[1].values == second &&
                after_inserts.rows[2].values == std::vector<Value>{std::int64_t{3}, std::string{"delta"}},
            "failed mixed INSERTs retain the previous accepted base and delta rows");
}

/// Checks flat keyed appends across a shared tail, a deletion gap and a failed batch.
void packed_keyed_appends() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE a (id BIGINT PRIMARY KEY, payload BIGINT)"));
    std::string sql = "INSERT INTO a VALUES ";
    std::vector<Value> values;
    for (std::int64_t key = 0; key < 63; ++key) {
        sql += key == 0 ? "(?, ?)" : ", (?, ?)";
        values.emplace_back(key);
        values.emplace_back(-key);
    }
    require(take(database.execute(sql, std::span<const Value>(values))).affected_rows == 63,
            "first keyed append installs the flat positional batch");
    auto reader = take(database.begin_transaction());
    auto writer = take(database.begin_transaction());
    require(take(writer.execute("DELETE FROM a WHERE id = ?", 10)).affected_rows == 1,
            "private delete prepares a physical gap ahead of the tail");
    std::array<Value, 2> arguments{std::int64_t{63}, std::int64_t{-63}};
    require(take(writer.execute("INSERT INTO a VALUES (?, ?)", std::span<const Value>(arguments)))
                    .affected_rows == 1,
            "checked arguments fill the shared tail without allocating another block");
    arguments[1] = std::string{"reused input"};
    require(take(writer.execute("INSERT INTO a VALUES (?, ?)", 64, -64)).affected_rows == 1,
            "the next borrowed batch starts a new block while the first row keeps its own values");
    constexpr std::string_view append = "INSERT INTO a VALUES (?, ?), (?, ?)";
    const auto duplicate = writer.execute(append, 65, -65, 11, -11);
    require(!duplicate && duplicate.error().code == ErrorCode::constraint,
            "fallback reports a duplicate after a valid prefix without appending it");
    require(take(writer.execute(append, 66, -66, 65, -65)).affected_rows == 2,
            "fallback accepts unique keys in inverted order");
    require(writer.commit().has_value(), "validated appends and deletion publish together");
    const auto old_count = take(reader.query("SELECT COUNT(*) FROM a"));
    require(old_count.rows.front().values == std::vector<Value>{std::int64_t{63}},
            "pinned reader retains the original directory");
    const auto current = take(database.query("SELECT id, payload FROM a ORDER BY id"));
    require(current.rows.size() == 66, "exact successor row count");
    for (std::size_t row = 0; row < current.rows.size(); ++row) {
        const auto key = static_cast<std::int64_t>(row + (row >= 10 ? 1 : 0));
        require(current.rows[row].values == std::vector<Value>{key, -key},
                "every survivor and appended key retains its value and logical order");
    }
}

/// Checks that direct extent and ordinary fallback reject without installing witnesses.
void direct_indexed_catalog_extent() {
    using namespace glifistore;
    using namespace glifistore::detail;

    constexpr std::size_t rows = 4'097;
    CatalogState state;
    state.generation = 135;
    auto& lookup = state.tables["lookup"];
    lookup.columns = {{"id", SqlType::bigint, true, false}};
    lookup.delta.push_back(Row{{std::numeric_limits<std::int64_t>::min()}});
    auto& typed = state.tables["native"];
    typed.columns = {{"value", SqlType::bigint, false, false}};
    typed.delta = DeltaRows(DeltaRows::Format::bigints);
    std::vector<std::int64_t> integers(2 * DeltaRows::kRowsPerBlock + 1,
                                       std::numeric_limits<std::int64_t>::min());
    integers.back() = std::numeric_limits<std::int64_t>::max();
    typed.delta.append_bigints(integers, 1);
    auto& keyed = state.tables["text"];
    keyed.columns = {{"id", SqlType::bigint, true, false}, {"value", SqlType::text, false, false}};
    std::vector<Row> records;
    records.reserve(rows);
    for (std::size_t row = 0; row < rows; ++row) {
        std::string value(25 + row % 7, 'a');
        value[4] = '\0';
        records.push_back(Row{{static_cast<std::int64_t>(row) - 200, std::move(value)}});
    }
    keyed.delta.append(records);
    const auto growing = take(encode_catalog(state));
    const auto extent = take(validate_catalog(state));
    constexpr std::size_t direct_threshold = 64 * 1024;
    require(extent == growing.size() && extent > direct_threshold,
            "fixture extends past the minimum direct extent");
    for (const auto hint : {std::size_t{1}, direct_threshold, extent - 1, extent, extent + 23,
                            std::numeric_limits<std::size_t>::max()}) {
        require(take(encode_indexed_catalog(state, hint)) == growing && lookup.fixed_point_layout &&
                    keyed.memory_primary_key && !keyed.fixed_point_layout,
                "candidate extent preserves bytes and derives the same key witness");
    }
    const auto decoded = take(decode_catalog(growing));
    require(take(encode_catalog(decoded)) == growing, "canonical output reopens exactly");
    for (const auto row : {std::size_t{1}, rows - 1}) {
        auto invalid = state;
        auto& preceding = invalid.tables.at("lookup");
        preceding.fixed_point_layout.reset();
        auto& table = invalid.tables.at("text");
        table.memory_primary_key.reset();
        const auto cells = table.delta.mutable_at(row);
        cells[0] = Value{std::int64_t{-200}};
        cells[1] = Value{false};
        const auto ordinary = encode_catalog(invalid);
        require(!ordinary && ordinary.error().message == "duplicate persisted PRIMARY KEY",
                "first invalid key preempts the wrong type in the same row");
        for (const auto hint : {direct_threshold, extent, extent + 23}) {
            const auto checked = encode_indexed_catalog(invalid, hint);
            require(!checked && checked.error().code == ordinary.error().code &&
                        checked.error().message == ordinary.error().message &&
                        checked.error().offset == ordinary.error().offset && !table.memory_primary_key &&
                        !preceding.fixed_point_layout,
                    "direct extent and ordinary fallback reject without installing witnesses");
        }
    }
}

/// Checks that derived coordinates leave canonical bytes unchanged.
void fixed_point_catalog_coordinates() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE preceding (description TEXT)"));
    take(execute(state, "INSERT INTO preceding VALUES ('changes the table offset')"));
    take(execute(state,
                 "CREATE TABLE point_values (id BIGINT PRIMARY KEY, value BIGINT NOT NULL) STORAGE ROW"));
    take(execute(state, "INSERT INTO point_values VALUES (-9, 17), (3, -42), (100, 43)"));

    const auto baseline = take(detail::encode_catalog(state));
    const auto indexed = take(detail::encode_indexed_catalog(state));
    require(baseline == indexed, "derived coordinates leave canonical bytes unchanged");
    auto reopened = take(detail::decode_catalog(indexed));
    const auto statement = take(sql::parse("UPDATE point_values SET value = ? WHERE id = ?"));
    const auto& update = std::get<sql::Update>(statement);
    const std::array<Value, 2> parameters{std::int64_t{867}, std::int64_t{3}};
    const auto planned =
        take(detail::prepare_fixed_point(state.tables.at("point_values"), update, parameters));
    const auto restored =
        take(detail::prepare_fixed_point(reopened.tables.at("point_values"), update, parameters));
    require(planned && restored && planned->offset == restored->offset && planned->row == 1 &&
                planned->column == 1 && planned->before == -42 && planned->after == 867,
            "encode and decode locate a signed key and the same value range");
    require(std::bit_cast<std::int64_t>(take(core::read_le<std::uint64_t>(indexed, planned->offset))) == -42,
            "retained offset reads the original BIGINT bits");
    auto patched = indexed;
    require(
        core::write_le<std::uint64_t>(patched, planned->offset, std::bit_cast<std::uint64_t>(planned->after))
            .has_value(),
        "patch the selected BIGINT bytes");
    require(take(detail::run_statement(reopened, statement, parameters)).affected_rows == 1 &&
                take(detail::encode_catalog(reopened)) == patched,
            "one fixed-width patch equals full SQL execution and encoding");

    const std::array<Value, 2> absent{std::int64_t{1}, std::int64_t{99}};
    require(!take(detail::prepare_fixed_point(state.tables.at("point_values"), update, absent)),
            "a missed key uses ordinary statement evaluation");
    const std::array<Value, 3> extra{parameters[0], parameters[1], std::int64_t{0}};
    const auto rejected = detail::prepare_fixed_point(state.tables.at("point_values"), update, extra);
    const auto ordinary_rejected = detail::run_statement(reopened, statement, extra);
    require(!rejected && !ordinary_rejected && rejected.error().code == ordinary_rejected.error().code &&
                rejected.error().message == ordinary_rejected.error().message,
            "localized evaluation retains existing unmatched-parameter diagnostics");

    take(execute(state, "INSERT INTO point_values VALUES (2, 10)"));
    const auto unsorted = take(detail::encode_indexed_catalog(state));
    require(!state.tables.at("point_values").fixed_point_layout &&
                !take(detail::decode_catalog(unsorted)).tables.at("point_values").fixed_point_layout,
            "ordinary encode and decode reject an unsorted layout only for point preparation");
}

/// Checks that decoded TEXT keys retain their owning bytes across multiple delta blocks.
void borrowed_text_catalog_keys() {
    using namespace glifistore;
    using namespace glifistore::detail;

    constexpr std::size_t base_rows = 3;
    constexpr auto delta_rows = 2 * DeltaRows::kRowsPerBlock + 3;
    const auto key = [](std::size_t ordinal) {
        std::string text(257, 'x');
        text[1] = '\0';
        text[2] = static_cast<char>(ordinal);
        return text;
    };

    CatalogState original;
    auto& table = original.tables["keyed_text"];
    table.storage = StorageMode::hybrid;
    table.columns = {{"key", SqlType::text, true, false, 0}, {"flag", SqlType::boolean, false, false, 0}};
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = base_rows;
    base->columns = {{std::string{}, key(1), key(2)}, {false, false, false}};
    table.base = std::move(base);
    for (std::size_t ordinal = base_rows; ordinal < base_rows + delta_rows; ++ordinal) {
        table.delta.push_back(Row{{key(ordinal), true}});
    }

    const auto encoded = take(encode_catalog(original));
    const auto decoded = take(decode_catalog(encoded));
    require(take(encode_catalog(decoded)) == encoded &&
                std::ranges::equal(materialize(table), materialize(decoded.tables.at("keyed_text")), {},
                                   &Row::values, &Row::values),
            "decoded TEXT keys retain their owning bytes across multiple delta blocks");

    auto malformed = encoded;
    malformed.back() = std::byte{2};
    const auto malformed_flag = decode_catalog(malformed);
    require(!malformed_flag && malformed_flag.error().message == "invalid persisted BOOLEAN",
            "the final malformed flag rejects a catalog with distinct keys");

    const auto duplicate = [&](std::size_t previous, std::size_t repeated) {
        auto bytes = malformed;
        const auto repeated_text = key(repeated);
        const auto replaced = std::ranges::search(bytes, std::as_bytes(std::span(repeated_text)));
        require(!replaced.empty(), "fixture includes the exact repeated key envelope");
        const auto previous_text = key(previous);
        std::ranges::copy(std::as_bytes(std::span(previous_text)), replaced.begin());
        const auto rejected = decode_catalog(bytes);
        require(!rejected && rejected.error().code == ErrorCode::corruption &&
                    rejected.error().message == "duplicate persisted PRIMARY KEY",
                "TEXT duplicate detection precedes a later malformed cell");
    };
    const auto last = base_rows + delta_rows - 1;
    duplicate(1, 2);
    duplicate(1, last);
    duplicate(base_rows, last);

    auto disordered = original;
    auto& changed = disordered.tables.at("keyed_text");
    changed.delta.mutable_at(0)[0] = key(base_rows + 1);
    changed.delta.mutable_at(1)[0] = key(base_rows);
    const auto disordered_bytes = take(encode_catalog(disordered));
    require(take(encode_catalog(take(decode_catalog(disordered_bytes)))) == disordered_bytes &&
                take(validate_catalog(disordered)) == disordered_bytes.size(),
            "TEXT fallback preserves bytes after an actual inversion");
    changed.delta.mutable_at(delta_rows - 1)[0] = key(base_rows);
    const auto rejected = validate_catalog(disordered);
    require(!rejected && rejected.error().message == "duplicate persisted PRIMARY KEY",
            "TEXT fallback rejects a borrowed key containing an embedded zero");
}

/// Checks that ordered DOUBLE keys preserve signed-zero bytes and ordinary layout.
void ordered_double_catalog_keys() {
    using namespace glifistore;
    using namespace glifistore::detail;

    CatalogState state;
    auto& table = state.tables["keyed_double"];
    table.columns = {{"key", SqlType::real, true, false}, {"flag", SqlType::boolean, false, false}};
    for (const auto key : {-1.0, -0.0, 0.5, 1.0}) {
        table.delta.push_back(Row{{key, true}});
    }

    const auto encoded = take(encode_indexed_catalog(state));
    const auto reopened = take(decode_catalog(encoded));
    const auto& decoded = reopened.tables.at("keyed_double");
    require(std::signbit(std::get<double>(decoded.delta[1][0])) && !decoded.fixed_point_layout &&
                take(encode_catalog(reopened)) == encoded && take(validate_catalog(state)) == encoded.size(),
            "ordered DOUBLE keys preserve signed-zero bytes and ordinary layout");

    const auto duplicate = [&](std::size_t ordinal) {
        auto candidate = state;
        auto& changed = candidate.tables.at("keyed_double");
        changed.delta.mutable_at(ordinal)[0] = 0.0;
        changed.delta.mutable_at(changed.delta.size() - 1)[1] = std::monostate{};
        auto malformed = encoded;
        constexpr std::size_t kRowBytes = 9 + 2;
        const auto row = malformed.size() - (table.delta.size() - ordinal) * kRowBytes;
        require(core::write_le<std::uint64_t>(malformed, row + 1, 0).has_value(),
                "write positive zero in the DOUBLE key slot");
        malformed.back() = std::byte{2};
        const auto has_duplicate = [](const auto& result) {
            return !result && result.error().code == ErrorCode::corruption &&
                   result.error().message == "duplicate persisted PRIMARY KEY";
        };
        require(has_duplicate(encode_catalog(candidate)) && has_duplicate(validate_catalog(candidate)) &&
                    has_duplicate(decode_catalog(malformed)),
                "signed zero is a duplicate before a later malformed flag");
    };
    duplicate(2);
    duplicate(3);
}

struct ConstantPrimaryKeyHash {
    inline static std::size_t calls = 0;

    /// Counts comparator calls so the fixture can distinguish the executed path.
    std::size_t operator()(const glifistore::Value&) const {
        ++calls;
        return 0;
    }
};

/// Checks growth reuses hashes and promotion caps the probe work.
void bounded_catalog_key_probe() {
    using namespace glifistore;
    using namespace glifistore::detail;

    std::array<Value, 40> keys;
    BoundedBorrowedKeys<ConstantPrimaryKeyHash> membership;
    membership.start(1);
    ConstantPrimaryKeyHash::calls = 0;
    for (std::size_t ordinal = 0; ordinal < keys.size(); ++ordinal) {
        keys[ordinal] = static_cast<std::int64_t>(ordinal);
        require(membership.insert(keys[ordinal]), "admit a unique colliding key through promotion");
    }
    require(ConstantPrimaryKeyHash::calls == 33, "growth reuses hashes and promotion caps the probe work");
    for (const auto& key : keys) {
        require(!membership.insert(key), "promotion retains every previously admitted key");
    }
    require(ConstantPrimaryKeyHash::calls == 33, "balanced membership never returns to probing");
}

/// Checks that disordered scalar keys retain canonical encode and decode bytes.
void disordered_decimal_and_temporal_catalog_keys() {
    using namespace glifistore;
    using namespace glifistore::detail;

    const auto duplicate_after_disorder = [](Column primary, const std::array<Value, 4>& keys,
                                             Value equivalent, std::size_t key_bytes) {
        CatalogState state;
        auto& table = state.tables["disordered"];
        table.columns = {primary, {"flag", SqlType::boolean, false, false}};
        for (const auto& key : keys) {
            table.delta.push_back(Row{{key, true}});
        }
        const auto bytes = take(encode_catalog(state));
        require(take(validate_catalog(state)) == bytes.size() &&
                    take(encode_catalog(take(decode_catalog(bytes)))) == bytes,
                "disordered scalar keys retain canonical encode and decode bytes");

        constexpr std::size_t kFlagBytes = 2;
        const auto row_bytes = key_bytes + kFlagBytes;
        auto malformed = bytes;
        auto rows = std::span(malformed).last(keys.size() * row_bytes);
        std::ranges::copy(rows.first(key_bytes), rows.last(row_bytes).begin());
        rows.back() = std::byte{2};
        table.delta.mutable_at(keys.size() - 1)[0] = std::move(equivalent);
        table.delta.mutable_at(keys.size() - 1)[1] = std::monostate{};
        const auto duplicates = [](const auto& result) {
            return !result && result.error().code == ErrorCode::corruption &&
                   result.error().message == "duplicate persisted PRIMARY KEY";
        };
        require(duplicates(encode_catalog(state)) && duplicates(validate_catalog(state)) &&
                    duplicates(decode_catalog(malformed)),
                "membership rejects an equivalent key before a later malformed flag");

        if (primary.type == SqlType::decimal) {
            constexpr std::size_t kTagBytes = 1;
            const auto offset = malformed.size() - row_bytes;
            require(core::write_le<std::uint64_t>(malformed, offset + kTagBytes, 10).has_value(),
                    "write the equivalent DECIMAL coefficient at a different scale");
            malformed[offset + key_bytes - 1] = std::byte{1};
            table.delta.mutable_at(keys.size() - 1)[0] = take(Decimal::parse("1.0"));
            const auto wrong_scale = [](const auto& result) {
                return !result && result.error().code == ErrorCode::corruption &&
                       result.error().message == "persisted DECIMAL violates column precision or scale";
            };
            require(wrong_scale(encode_catalog(state)) && wrong_scale(validate_catalog(state)) &&
                        wrong_scale(decode_catalog(malformed)),
                    "schema rejects an equivalent key at a different scale before membership");
        }
    };

    const auto decimal = take(Decimal::parse("1.00"));
    duplicate_after_disorder(
        {"key", SqlType::decimal, true, false, 0, 4, 2},
        {decimal, take(Decimal::parse("3.00")), take(Decimal::parse("0.00")), take(Decimal::parse("2.00"))},
        decimal, 10);
    duplicate_after_disorder(
        {"key", SqlType::timestamp_with_zone, true, false},
        {take(TimestampWithZone::from_coordinate(0)), take(TimestampWithZone::from_coordinate(3)),
         take(TimestampWithZone::from_coordinate(-1)), take(TimestampWithZone::from_coordinate(2))},
        take(TimestampWithZone::parse("1969-12-31 10:00:00-14:00")), 9);
}

/// Checks that decoder keeps the ordinary path for an out-of-order consolidated key column.
void consolidated_primary_key_order_is_derived() {
    using namespace glifistore;
    using namespace glifistore::detail;

    auto catalog = sample();
    auto& table = catalog.tables.at("sample");
    table.delta.clear();
    auto base = std::make_shared<ColumnSegment>(*table.base);
    base->columns[0] = {std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::max()};
    table.base = base;

    const auto ordered = take(encode_catalog(catalog));
    const auto reopened = take(decode_catalog(ordered));
    const auto& reopened_table = reopened.tables.at("sample");
    require(reopened_table.base && reopened_table.base->ordered_bigint_primary == 0 &&
                !reopened_table.fixed_point_layout && take(encode_catalog(reopened)) == ordered,
            "decoded column key witness is derived from checked keys and leaves the wire bytes unchanged");

    std::ranges::reverse(base->columns[0]);
    const auto disordered = take(encode_catalog(catalog));
    const auto reopened_disordered = take(decode_catalog(disordered));
    const auto& disordered_table = reopened_disordered.tables.at("sample");
    require(disordered_table.base && !disordered_table.base->ordered_bigint_primary &&
                take(encode_catalog(reopened_disordered)) == disordered,
            "decoder keeps the ordinary path for an out-of-order consolidated key column");
}

/// Checks compact base ownership, wire equivalence and ordered diagnostics.
void dense_bigint_catalog_base() {
    using namespace glifistore;
    using namespace glifistore::detail;

    constexpr std::size_t rows = 4'096;
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    CatalogState source;
    auto& table = source.tables["mixed"];
    table.columns = {{"value", SqlType::bigint, false, false},
                     {"key", SqlType::bigint, true, false},
                     {"nullable", SqlType::bigint, false, true}};
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = rows;
    base->columns.resize(table.columns.size());
    std::vector<std::int64_t> expected;
    std::uint64_t sum = 0;
    for (std::size_t row = 0; row < rows; ++row) {
        const auto value = row == 0 ? minimum : row + 1 == rows ? maximum : -static_cast<std::int64_t>(row);
        expected.push_back(value);
        sum += static_cast<std::uint64_t>(value);
        base->columns[0].emplace_back(value);
        base->columns[1].emplace_back(static_cast<std::int64_t>(row < 2 ? 1 - row : row));
        base->columns[2].emplace_back(std::monostate{});
    }
    table.base = std::move(base);
    table.delta.push_back(Row{{std::int64_t{17}, static_cast<std::int64_t>(rows), std::monostate{}}});

    const auto payload = take(encode_catalog(source));
    auto decoded = take(decode_catalog(payload));
    const auto& segment = *decoded.tables.at("mixed").base;
    const auto& bounds = segment.bigint_bounds[0];
    const auto keys = segment.bigint_cells(1);
    require(segment.columns[0].empty() && std::ranges::equal(segment.bigint_cells(0), expected) &&
                segment.columns[1].empty() && keys.size() == rows && keys.front() == 1 && keys[1] == 0 &&
                keys.back() == static_cast<std::int64_t>(rows - 1) && segment.bigint_cells(2).empty() &&
                segment.columns[2].size() == rows && !segment.ordered_bigint_primary,
            "both non-nullable columns, including the disordered key, use signed-word storage");
    require(bounds.has_value && !bounds.has_null && bounds.minimum == minimum && bounds.maximum == maximum &&
                bounds.modular_sum == sum && segment.bigint_bounds[2].has_null &&
                !segment.bigint_bounds[2].has_value,
            "dense and nullable columns retain their reference statistics");
    require(take(validate_catalog(decoded)) == payload.size() && take(encode_catalog(decoded)) == payload &&
                take(encode_indexed_catalog(decoded, payload.size())) == payload,
            "both encoders and count-only validation preserve the canonical catalog");

    const auto reject_shape = [&](const auto& corrupt, std::string_view message) {
        auto candidate = decoded;
        auto invalid = std::make_shared<ColumnSegment>(segment);
        corrupt(*invalid);
        candidate.tables.at("mixed").base = std::move(invalid);
        const auto rejected = encode_catalog(candidate);
        require(!rejected && rejected.error().code == ErrorCode::corruption &&
                    rejected.error().message == message,
                "encoding rejects mismatched compact dimensions and ownership");
    };
    reject_shape([](auto& invalid) { invalid.dense_bigints.pop_back(); },
                 "invalid column segment dimensions");
    reject_shape([](auto& invalid) { invalid.dense_bigints[0].pop_back(); },
                 "invalid dense BIGINT column segment");
    reject_shape([](auto& invalid) { invalid.dense_bigints[1].push_back(0); },
                 "invalid dense BIGINT column segment");
    reject_shape([](auto& invalid) { invalid.columns[0].push_back(std::int64_t{0}); },
                 "invalid dense BIGINT column segment");
    reject_shape([](auto& invalid) { invalid.columns[1].push_back(std::int64_t{0}); },
                 "invalid dense BIGINT column segment");

    constexpr std::size_t row_bytes = 2 * kCatalogBigintCellBytes + 1;
    constexpr std::size_t delta_suffix = 8 + row_bytes;
    const auto base_begin = payload.size() - delta_suffix - rows * row_bytes;
    const auto key_begin = base_begin + rows * kCatalogBigintCellBytes;
    auto damaged = payload;
    auto damaged_keys = std::span{damaged}.subspan(key_begin);
    std::ranges::copy(damaged_keys.first(kCatalogBigintCellBytes),
                      damaged_keys.begin() + kCatalogBigintCellBytes);
    damaged[key_begin + rows * kCatalogBigintCellBytes] = std::byte{0xff};
    const auto duplicate = decode_catalog(damaged);
    require(!duplicate && duplicate.error().code == ErrorCode::corruption &&
                duplicate.error().message == "duplicate persisted PRIMARY KEY",
            "duplicate base keys precede a later malformed column");
    damaged[base_begin] = std::byte{0};
    const auto bad_tag = decode_catalog(damaged);
    require(!bad_tag && bad_tag.error().code == ErrorCode::corruption &&
                bad_tag.error().message == "persisted NULL violates schema",
            "malformed dense cells precede a later duplicate key");
}

/// Compares the bulk native reader with the canonical byte codec at every tile boundary.
void native_bigint_prefix_tiles() {
    constexpr auto tag = std::byte{1};
    constexpr std::size_t cell_bytes = 9;
    constexpr std::int64_t untouched = 53;
    std::array<std::int64_t, 35> expected;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        expected[i] = std::bit_cast<std::int64_t>(0x0123456789abcdefULL * i);
    }
    expected[0] = std::numeric_limits<std::int64_t>::min();
    expected[1] = std::numeric_limits<std::int64_t>::max();
    for (std::size_t offset = 0; offset < 16; ++offset) {
        for (std::size_t count = 0; count <= expected.size(); ++count) {
            std::vector<std::byte> input(offset + count * cell_bytes);
            const auto payload = std::span(input).subspan(offset);
            std::vector<std::int64_t> output(count, untouched);
            for (std::size_t i = 0; i < count; ++i) {
                const auto cell = payload.subspan(i * cell_bytes).first<cell_bytes>();
                cell.front() = tag;
                glifistore::core::write_le<std::uint64_t>(cell.subspan<1>(),
                                                          std::bit_cast<std::uint64_t>(expected[i]));
            }
            require(glifistore::platform::decode_tagged_bigint_prefix(payload, output, tag) == count &&
                        std::ranges::equal(output, std::span(expected).first(count)),
                    "complete native BIGINT tiles preserve the exact portable values");
            for (std::size_t rejected = 0; rejected < count; ++rejected) {
                std::ranges::fill(output, untouched);
                auto& bad_tag = payload[rejected * cell_bytes];
                bad_tag = std::byte{0};
                require(glifistore::platform::decode_tagged_bigint_prefix(payload, output, tag) == rejected &&
                            std::ranges::equal(std::span(output).first(rejected),
                                               std::span(expected).first(rejected)) &&
                            std::ranges::all_of(std::span(output).subspan(rejected),
                                                [](auto cell) { return cell == untouched; }),
                        "native BIGINT tile rejection preserves the valid prefix and leaves the suffix "
                        "untouched");
                bad_tag = tag;
            }
        }
    }
}

/// Verifies ordered key membership and checked fallback in the enclosing codec.
void ordered_bigint_catalog_keys() {
    using namespace glifistore;
    using namespace glifistore::detail;

    constexpr std::size_t base_rows = 3;
    constexpr std::size_t key_bytes = 9;
    constexpr std::size_t row_bytes = key_bytes + 2;
    constexpr std::size_t delta_count_bytes = 8;
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    const std::array<std::int64_t, 6> increasing{minimum, -3, 0, 2, 5, maximum};
    const std::array<std::int64_t, 6> base_disorder{minimum, 0, -3, 2, 5, maximum};
    const std::array<std::int64_t, 6> delta_disorder{minimum, -3, 2, 0, 5, maximum};
    const std::array<std::int64_t, 6> late_disorder{minimum, -3, 0, 5, 2, maximum};

    const auto catalog = [](const auto& keys) {
        CatalogState state;
        Table table;
        table.columns = {{"id", SqlType::bigint, true, false, 0},
                         {"flag", SqlType::boolean, false, false, 0}};
        table.storage = StorageMode::hybrid;
        auto base = std::make_shared<ColumnSegment>();
        base->row_count = base_rows;
        base->columns.resize(table.columns.size());
        for (const auto key : std::span(keys).first(base_rows)) {
            base->columns[0].emplace_back(key);
            base->columns[1].emplace_back(false);
        }
        table.base = std::move(base);
        for (const auto key : std::span(keys).subspan(base_rows)) {
            table.delta.push_back(Row{{key, true}});
        }
        state.tables.emplace("keyed", std::move(table));
        return state;
    };

    for (const auto& keys : {increasing, base_disorder, delta_disorder, late_disorder}) {
        auto state = catalog(keys);
        const auto encoded = take(encode_indexed_catalog(state));
        require(take(validate_catalog(state)) == encoded.size(), "BIGINT count-only and encode share extent");
        const auto decoded = take(decode_catalog(encoded));
        const auto rows = materialize(decoded.tables.at("keyed"));
        require(rows.size() == keys.size() && take(encode_catalog(decoded)) == encoded,
                "all key orders retain canonical bytes");
        for (std::size_t index = 0; index < keys.size(); ++index) {
            require(std::get<std::int64_t>(rows[index].values[0]) == keys[index],
                    "catalog replay retains primary encounter order");
        }
    }

    const auto duplicate = [&](const auto& keys, std::size_t position, std::int64_t value) {
        auto state = catalog(keys);
        auto encoded = take(encode_catalog(state));
        auto& table = state.tables.at("keyed");
        const auto delta_begin = encoded.size() - (keys.size() - base_rows) * row_bytes;
        const auto key_begin = position < base_rows ? delta_begin - delta_count_bytes -
                                                          base_rows * row_bytes + position * key_bytes
                                                    : delta_begin + (position - base_rows) * row_bytes;
        require(core::write_le<std::uint64_t>(encoded, key_begin + 1, std::bit_cast<std::uint64_t>(value))
                    .has_value(),
                "write one corrupt primary field at its canonical offset");
        // A later malformed cell must not preempt the duplicate at its original key visit.
        encoded.back() = std::byte{2};
        table.delta.mutable_at(table.delta.size() - 1)[1] = std::monostate{};
        if (position < base_rows) {
            auto changed = std::make_shared<ColumnSegment>(*table.base);
            changed->columns[0][position] = value;
            table.base = std::move(changed);
        } else {
            table.delta.mutable_at(position - base_rows)[0] = value;
        }
        const auto rejected = [](const auto& result) {
            return !result && result.error().code == ErrorCode::corruption &&
                   result.error().message == "duplicate persisted PRIMARY KEY";
        };
        require(rejected(validate_catalog(state)) && rejected(encode_catalog(state)) &&
                    rejected(decode_catalog(encoded)),
                "a checked duplicate retains precedence over a later malformed cell");
        encoded[key_begin] = std::byte{0xff};
        const auto bad_tag = decode_catalog(encoded);
        require(!bad_tag && bad_tag.error().code == ErrorCode::corruption &&
                    bad_tag.error().message == "invalid persisted value tag",
                "key lookup must not preempt the current cell's wire admission");
    };
    duplicate(increasing, 2, -3);
    duplicate(increasing, 5, 5);
    duplicate(increasing, 3, minimum);
    duplicate(increasing, 5, 2);
    duplicate(base_disorder, 5, minimum);
    duplicate(delta_disorder, 5, 0);
    duplicate(late_disorder, 5, 5);
}

/// Checks native keyed geometry, the key-order witness and canonical bytes across blocks.
void blocked_keyed_catalog_reopen() {
    using namespace glifistore;
    using namespace glifistore::detail;

    constexpr std::size_t row_count = 2 * DeltaRows::kRowsPerBlock + 1;
    constexpr std::size_t duplicate_row = DeltaRows::kRowsPerBlock + 2;
    constexpr std::size_t width = 2;
    const auto key = [](std::size_t row, bool inverted) -> std::int64_t {
        if (row == 0) {
            return std::numeric_limits<std::int64_t>::min();
        }
        if (row + 1 == row_count) {
            return std::numeric_limits<std::int64_t>::max();
        }
        if (inverted && row == DeltaRows::kRowsPerBlock) {
            return static_cast<std::int64_t>(row + 1);
        }
        if (inverted && row == DeltaRows::kRowsPerBlock + 1) {
            return static_cast<std::int64_t>(row - 1);
        }
        return static_cast<std::int64_t>(row);
    };

    for (std::size_t primary = 0; primary < width; ++primary) {
        for (const bool inverted : {false, true}) {
            CatalogState state;
            auto& table = state.tables["keyed"];
            table.columns = {{"a", SqlType::bigint, primary == 0, false},
                             {"b", SqlType::bigint, primary == 1, false}};
            for (std::size_t row = 0; row < row_count; ++row) {
                const auto cells = table.delta.append_empty_row(width);
                cells[primary] = key(row, inverted);
                cells[1 - primary] = -static_cast<std::int64_t>(row);
            }
            const auto bytes = take(encode_catalog(state));
            const auto reopened = take(decode_catalog(bytes));
            const auto& opened_table = reopened.tables.at("keyed");
            const auto& delta = opened_table.delta;
            require(delta.stores_bigints() && delta.size() == row_count &&
                        opened_table.fixed_point_layout.has_value() == !inverted &&
                        take(encode_catalog(reopened)) == bytes,
                    "reopen retains native geometry, key-order witness and canonical bytes");
            for (std::size_t row = 0; row < row_count; ++row) {
                require(delta.bigint_cell_at(row, primary) == key(row, inverted) &&
                            delta.bigint_cell_at(row, 1 - primary) == -static_cast<std::int64_t>(row),
                        "reopen preserves pairs through a partial final block");
            }
            const auto row_begin =
                bytes.size() - (row_count - duplicate_row) * width * kCatalogBigintCellBytes;
            const auto key_tag = row_begin + primary * kCatalogBigintCellBytes;
            const auto value_tag = row_begin + (1 - primary) * kCatalogBigintCellBytes;
            auto malformed = bytes;
            require(core::write_le<std::uint64_t>(malformed, key_tag + kCatalogValueTagBytes,
                                                  std::bit_cast<std::uint64_t>(key(0, inverted)))
                        .has_value(),
                    "write a duplicate of the first key in a later block");
            malformed[value_tag] = std::byte{4};
            malformed[value_tag + kCatalogValueTagBytes] = std::byte{2};
            const auto rejected = decode_catalog(malformed);
            require(!rejected && rejected.error().code == ErrorCode::corruption &&
                        rejected.error().message ==
                            (primary == 0 ? "duplicate persisted PRIMARY KEY" : "invalid persisted BOOLEAN"),
                    "same-row competing failures follow cell order across a block boundary");
        }
    }
}

/// Credits an earlier base key while checking native delta keys after inversion.
void packed_catalog_base_delta_keys() {
    using namespace glifistore;
    using namespace glifistore::detail;
    CatalogState source;
    auto& table = source.tables["keyed"];
    table.columns = {{"key", SqlType::bigint, true, false}, {"payload", SqlType::bigint, false, false}};
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = 2;
    base->columns = {{std::int64_t{-20}, std::int64_t{10}}, {std::int64_t{1}, std::int64_t{2}}};
    table.base = std::move(base);
    table.delta.push_back(Row{{std::int64_t{0}, std::int64_t{3}}});
    table.delta.push_back(Row{{std::int64_t{20}, std::int64_t{4}}});
    auto payload = take(encode_catalog(source));
    const auto decoded = take(decode_catalog(payload));
    const auto& opened = decoded.tables.at("keyed");
    require(opened.delta.stores_bigints() && opened.delta.bigint_cell_at(0, 0) == 0 &&
                opened.delta.bigint_cell_at(1, 0) == 20 &&
                take(validate_catalog(decoded)) == payload.size() && take(encode_catalog(decoded)) == payload,
            "inversion between generic base keys and native delta keys preserves bytes");

    constexpr auto row_bytes = 2 * kCatalogBigintCellBytes;
    const auto first_key = payload.size() - 2 * row_bytes;
    require(core::write_le<std::uint64_t>(payload, first_key + kCatalogValueTagBytes, 10).has_value(),
            "stage a duplicate of the final base key");
    payload[first_key + kCatalogBigintCellBytes] = std::byte{0xff};
    const auto rejected = decode_catalog(payload);
    require(!rejected && rejected.error().code == ErrorCode::corruption &&
                rejected.error().message == "duplicate persisted PRIMARY KEY",
            "the earlier duplicate wins over a later malformed packed cell");
}

/// Checks that a malformed first cell in a new directory section has the usual diagnostic.
void decoded_delta_directory_boundary() {
    using namespace glifistore;
    using namespace glifistore::detail;

    constexpr auto section_edge = 8 * 32 * DeltaRows::kRowsPerBlock;
    constexpr auto rows = section_edge + 1;
    constexpr auto row_bytes = 2 * kCatalogBigintCellBytes;
    for (const bool keyed : {false, true}) {
        CatalogState state;
        auto& table = state.tables["samples"];
        table.columns = {{"id", SqlType::bigint, keyed, false}, {"value", SqlType::bigint, false, false}};
        table.delta = DeltaRows(DeltaRows::format_for_schema(table.columns));
        std::vector<Row> records;
        records.reserve(rows);
        for (std::size_t row = 0; row < rows; ++row) {
            const auto key = static_cast<std::int64_t>(row);
            records.push_back(Row{{key, -key}});
        }
        table.delta.append(records);
        const auto bytes = take(encode_catalog(state));
        auto opened = take(decode_catalog(bytes));
        auto& decoded = opened.tables.at("samples").delta;
        require(decoded.size() == rows && decoded.stores_bigints() && take(encode_catalog(opened)) == bytes,
                "reopen across a directory section preserves the representation and wire bytes");
        Value scratch;
        for (std::size_t row = 0; row < rows; ++row) {
            const auto key = static_cast<std::int64_t>(row);
            require(decoded.read_cell(row, 0, scratch) == Value{key} &&
                        decoded.read_cell(row, 1, scratch) == Value{-key},
                    "every reopened cell retains its ordinal across the section boundary");
        }
        const auto private_key = static_cast<std::int64_t>(rows);
        decoded.push_back(Row{{private_key, -private_key}});
        const auto retained = decoded;
        const auto next_key = private_key + 1;
        decoded.push_back(Row{{next_key, -next_key}});
        require(decoded.size() == rows + 2 && retained.size() == rows + 1 &&
                    retained.read_cell(section_edge, 1, scratch) ==
                        Value{-static_cast<std::int64_t>(section_edge)} &&
                    retained.read_cell(rows, 1, scratch) == Value{-private_key} &&
                    decoded.read_cell(rows + 1, 1, scratch) == Value{-next_key},
                "the ordinary append can fill the reopened private and shared tails");

        auto malformed = bytes;
        malformed[malformed.size() - row_bytes] = std::byte{0xff};
        const auto rejected = decode_catalog(malformed);
        require(!rejected && rejected.error().code == ErrorCode::corruption &&
                    rejected.error().message == "invalid persisted value tag",
                "a malformed first cell in a new directory section has the usual diagnostic");
    }
}

/// Checks that indexed write detaches the affected block and keeps the other blocks shared.
void shared_delta_row_blocks() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr auto block = DeltaRows::kRowsPerBlock;
    constexpr auto count = 3 * block - 1;
    const std::string body(80, 'a');
    CatalogState original;
    auto& table = original.tables["samples"];
    table.columns = {{"id", SqlType::bigint, true, false, 0}, {"body", SqlType::text, false, false, 0}};
    for (std::size_t index = 0; index < count; ++index) {
        table.delta.push_back(Row{{static_cast<std::int64_t>(index), body}});
    }
    const auto baseline = take(encode_catalog(original));
    auto candidate = original;
    const auto& before = table.delta;
    auto& edited = candidate.tables.at("samples").delta;
    require(edited[0].data() == before[0].data() && edited[block].data() == before[block].data() &&
                edited[count - 1].data() == before[count - 1].data(),
            "candidate initially shares rows across all blocks");

    edited.mutable_at(block)[1] = std::string{"changed"};
    require(edited[0].data() == before[0].data() && edited[block].data() != before[block].data() &&
                edited[count - 1].data() == before[count - 1].data(),
            "indexed write detaches the affected block and keeps the other blocks shared");
    require(std::get<std::string>(edited[block + 1][1]).data() !=
                std::get<std::string>(before[block + 1][1]).data(),
            "the detached block owns its TEXT values");

    std::array<Row, 2> tail{Row{{static_cast<std::int64_t>(count), std::string{"tail"}}},
                            Row{{static_cast<std::int64_t>(count + 1), std::string{"next block"}}}};
    edited.append(tail);
    require(edited.size() == count + 2 && before.size() == count &&
                edited[count - 1].data() != before[count - 1].data() &&
                edited[0].data() == before[0].data() &&
                std::get<std::int64_t>(edited[count][0]) == static_cast<std::int64_t>(count) &&
                std::get<std::int64_t>(edited[count + 1][0]) == static_cast<std::int64_t>(count + 1),
            "append copies the shared partial tail and crosses a block boundary in order");
    const auto encoded = take(encode_catalog(candidate));
    const auto reopened = take(decode_catalog(encoded));
    require(take(encode_catalog(reopened)) == encoded && take(encode_catalog(original)) == baseline,
            "detaching and extending preserve canonical encoding and the original catalog");
    edited.clear();
    require(edited.empty() && before.size() == count && std::get<std::string>(before[block][1]) == body,
            "clearing the private candidate leaves all original rows alive");

    DeltaRows formerly_shared;
    formerly_shared.push_back(Row{{std::int64_t{1}}});
    const auto prior_address = reinterpret_cast<std::uintptr_t>(formerly_shared[0].data());
    {
        const auto other = formerly_shared;
        require(other[0].data() == formerly_shared[0].data(), "the temporary owner shares its block");
    }
    formerly_shared.mutable_at(0)[0] = std::int64_t{2};
    require(reinterpret_cast<std::uintptr_t>(formerly_shared[0].data()) != prior_address &&
                std::get<std::int64_t>(formerly_shared[0][0]) == 2,
            "dropping the last alias does not thaw previously shared rows");
}

/// Checks that first-group edit keeps adjacent untouched blocks and the second group shared.
void shared_delta_directory_groups() {
    using namespace glifistore;
    using glifistore::detail::DeltaRows;
    constexpr auto block = DeltaRows::kRowsPerBlock;
    constexpr auto second_group = 32 * block;
    constexpr auto second_section = 8 * second_group;
    constexpr auto count = second_section - 1;
    constexpr auto first_edit = block;
    constexpr auto second_edit = second_section - second_group + block;
    std::vector<Row> rows;
    rows.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        rows.push_back(Row{{static_cast<std::int64_t>(index)}});
    }
    const auto shares = [](const DeltaRows& left, const DeltaRows& right, std::size_t index) {
        return left[index].data() == right[index].data();
    };
    const DeltaRows original(std::move(rows));
    auto first = original;
    first.mutable_at(first_edit)[0] = std::int64_t{-1};
    require(!shares(first, original, first_edit) && shares(first, original, 0) &&
                shares(first, original, second_group - 1) && shares(first, original, second_group) &&
                shares(first, original, second_edit),
            "first-group edit keeps adjacent untouched blocks and the second group shared");

    auto second = first;
    second.mutable_at(second_edit)[0] = std::int64_t{-2};
    require(shares(second, first, first_edit) && shares(second, first, second_group) &&
                !shares(second, first, second_edit) && std::get<std::int64_t>(second[first_edit][0]) == -1 &&
                std::get<std::int64_t>(second[second_edit][0]) == -2 &&
                std::get<std::int64_t>(first[second_edit][0]) == static_cast<std::int64_t>(second_edit),
            "distant group edit keeps the first edit and untouched rows shared with prior owners");

    const auto frozen = second;
    std::array<Row, 2> extra{Row{{static_cast<std::int64_t>(count)}},
                             Row{{static_cast<std::int64_t>(count + 1)}}};
    second.append(extra);
    require(second.size() == count + 2 && frozen.size() == count && original.size() == count &&
                shares(second, frozen, first_edit) && shares(second, frozen, second_edit) &&
                !shares(second, frozen, count - 1) && shares(frozen, original, count - 1) &&
                std::get<std::int64_t>(second[count - 1][0]) == static_cast<std::int64_t>(count - 1) &&
                std::get<std::int64_t>(second[count][0]) == static_cast<std::int64_t>(count) &&
                std::get<std::int64_t>(second[count + 1][0]) == static_cast<std::int64_t>(count + 1),
            "frozen partial tail detaches on append across a directory section boundary");

    auto latest = second;
    latest.mutable_at(second_section)[0] = std::int64_t{-3};
    latest.mutable_at(first_edit)[0] = std::int64_t{-4};
    require(!shares(latest, second, second_section) && !shares(latest, second, first_edit) &&
                shares(latest, second, second_section - 1) && shares(latest, second, second_edit) &&
                std::get<std::int64_t>(latest[second_section][0]) == -3 &&
                std::get<std::int64_t>(latest[first_edit][0]) == -4 &&
                std::get<std::int64_t>(second[second_section][0]) ==
                    static_cast<std::int64_t>(second_section) &&
                std::get<std::int64_t>(second[first_edit][0]) == -1,
            "two section edits preserve inherited blocks and earlier values in both sections");
}

/// Compare copy-on-write deletions and tail appends against an independent dense sequence.
void shared_delta_deletion_gaps() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr auto block = DeltaRows::kRowsPerBlock;
    constexpr auto count = 3 * block - 1;
    CatalogState original;
    auto& table = original.tables["samples"];
    table.columns = {{"id", SqlType::bigint, true, false, 0}, {"body", SqlType::text, false, false, 0}};
    std::vector<Row> oracle;
    for (std::size_t index = 0; index < count; ++index) {
        oracle.push_back(Row{{static_cast<std::int64_t>(index), std::string(80, 'a')}});
    }
    table.delta = DeltaRows(oracle);
    const auto original_bytes = take(encode_catalog(original));
    auto candidate = original;
    auto& edited = candidate.tables.at("samples").delta;
    const auto verify = [&] {
        require(edited.size() == oracle.size(), "delete map preserves the logical row count");
        for (std::size_t index = 0; index < oracle.size(); ++index) {
            require(std::ranges::equal(edited[index], oracle[index].values),
                    "delete map preserves the exact survivor sequence");
        }
    };
    const auto erase = [&](std::size_t index) {
        require(edited.can_erase_one() && edited.erase_one(index), "admit a deletion below the gap cap");
        oracle.erase(oracle.begin() + static_cast<std::ptrdiff_t>(index));
        verify();
    };
    erase(block);
    require(edited[0].data() == table.delta[0].data() &&
                edited[block].data() != table.delta[block + 1].data() &&
                edited[2 * block - 1].data() == table.delta[2 * block].data(),
            "deletion detaches its block and shares untouched blocks on both sides");
    const auto first = edited;
    erase(block);
    erase(0);
    erase(edited.size() - 1);
    require(first.size() == count - 1 && first[block][0] == Value{static_cast<std::int64_t>(block + 1)},
            "later deletions leave the earlier gap map and rows unchanged");
    edited.mutable_at(block - 1)[1] = std::string{"replacement"};
    oracle[block - 1].values[1] = std::string{"replacement"};
    verify();

    const auto before_append = edited;
    std::array<Row, 2> tail{Row{{static_cast<std::int64_t>(count), std::string{"tail"}}},
                            Row{{static_cast<std::int64_t>(count + 1), std::string{"next block"}}}};
    oracle.insert(oracle.end(), tail.begin(), tail.end());
    edited.append(tail);
    verify();
    require(before_append.size() + 2 == edited.size() && before_append[1].data() == edited[1].data() &&
                before_append[before_append.size() - 1].data() != edited[before_append.size() - 1].data(),
            "append detaches the physical partial tail and shares an untouched block");

    for (std::size_t removed = 4; removed < 64; ++removed) {
        erase(removed % 2 == 0 ? 1 : edited.size() - 2);
    }
    require(!edited.can_erase_one() && !edited.erase_one(0) && !edited.erase_one(edited.size()),
            "the gap cap and out-of-range rejection leave the candidate unchanged");
    verify();
    auto compact = original;
    compact.tables.at("samples").delta = DeltaRows(std::move(oracle));
    const auto bytes = take(encode_catalog(candidate));
    require(bytes == take(encode_catalog(compact)) &&
                take(encode_catalog(take(decode_catalog(bytes)))) == bytes &&
                take(encode_catalog(original)) == original_bytes,
            "canonical bytes match the dense oracle and preserve older snapshots");

    DeltaRows single;
    single.push_back(Row{{std::string(80, 'b')}});
    const auto retained = single;
    require(single.erase_one(0) && single.empty() && !single.can_erase_one() && retained.size() == 1,
            "the last deletion releases the successor's row owner");
    single.push_back(Row{{std::int64_t{42}}});
    require(single.size() == 1 && single[0][0] == Value{std::int64_t{42}},
            "append after empty uses a fresh map");

    DeltaRows packed(DeltaRows::Format::bigints);
    constexpr std::array<std::int64_t, 6> values{10, 20, 30, 40, 50, 60};
    packed.append_bigints(values, 1);
    const auto packed_snapshot = packed;
    require(packed.erase_one(2) && packed.erase_one(2) && packed.size() == 4,
            "packed deletion supports consecutive physical rows at one logical gap boundary");
    constexpr std::array<std::int64_t, 2> packed_tail{50, 60};
    require(packed.bigint_block_at(0).data() == packed_snapshot.bigint_block_at(0).data() &&
                std::ranges::equal(packed.bigint_block_at(0), std::span{values}.first(2)) &&
                std::ranges::equal(packed.bigint_block_at(2), packed_tail),
            "each native run is truncated at a gap and shares untouched storage");
    packed.mutable_bigints_at(2).front() = 510;
    require(packed.bigint_cell_at(2, 0) == 510 && packed_snapshot.bigint_cell_at(4, 0) == 50,
            "packed point mutation detaches only the physically translated block");
}

/// Check that scalar deletions share blocks until a later write needs private cells.
void shared_scalar_delta_deletions() {
    using namespace glifistore;
    using glifistore::detail::DeltaRows;
    constexpr auto block = DeltaRows::kRowsPerBlock;
    constexpr auto count = 2 * block - 1;
    constexpr auto deleted = block / 2;
    std::vector<Row> rows;
    for (std::size_t index = 0; index < count; ++index) {
        rows.push_back(Row{{static_cast<std::int64_t>(index), std::monostate{}}});
    }
    const DeltaRows original(std::move(rows));
    auto edited = original;
    require(edited.erase_one(deleted) && edited[deleted - 1].data() == original[deleted - 1].data() &&
                edited[deleted].data() == original[deleted + 1].data(),
            "an inline scalar gap shares its block on both sides of the removed row");
    const auto one_gap = edited;
    require(edited.erase_one(deleted) && edited[deleted - 1].data() == original[deleted - 1].data() &&
                edited[deleted].data() == original[deleted + 2].data() &&
                one_gap[deleted].data() == original[deleted + 1].data(),
            "the second gap preserves both earlier ownership and shared survivor addresses");

    edited.mutable_at(deleted)[1] = std::int64_t{42};
    require(edited[deleted].data() != original[deleted + 2].data() &&
                edited[deleted][0] == Value{static_cast<std::int64_t>(deleted + 2)} &&
                edited[deleted][1] == Value{std::int64_t{42}} &&
                std::holds_alternative<std::monostate>(original[deleted + 2][1]),
            "a later write detaches the block and edits only the mapped survivor");
    const auto before_append = edited;
    std::array<Row, 2> added{Row{{static_cast<std::int64_t>(count), std::monostate{}}},
                             Row{{static_cast<std::int64_t>(count + 1), std::monostate{}}}};
    edited.append(added);
    require(edited.size() == count && before_append.size() == count - 2 &&
                edited[deleted].data() == before_append[deleted].data() &&
                edited[count - 3].data() != before_append[before_append.size() - 1].data() &&
                edited[count - 3][0] == Value{static_cast<std::int64_t>(count - 1)} &&
                edited[count - 2][0] == Value{static_cast<std::int64_t>(count)} &&
                edited[count - 1][0] == Value{static_cast<std::int64_t>(count + 1)},
            "append crosses the physical tail and preserves the mapped scalar edits");
}

/// Bound the dead cells of a wide table to one block and release the final row owner.
void wide_delta_deletion_gap_bound() {
    using namespace glifistore;
    using glifistore::detail::DeltaRows;
    constexpr std::size_t width = 513;
    DeltaRows two;
    two.append_empty_row(width).front() = std::int64_t{1};
    two.append_empty_row(width).front() = std::int64_t{2};
    auto three = two;
    three.append_empty_row(width).front() = std::int64_t{3};
    require(three.erase_one(0) && three.size() == 2 && !three.can_erase_one() && !three.erase_one(0) &&
                three[0][0] == Value{std::int64_t{2}} && three[1][0] == Value{std::int64_t{3}},
            "a one-row block layout admits only one gap while multiple rows survive");
    require(two.erase_one(0) && two.size() == 1 && two.can_erase_one() && two.erase_one(0) && two.empty(),
            "removing the final row can release a directory at its gap cap");
}

/// Checks a wide-row edit detaches only its two-slot or one-slot block.
void wide_delta_row_blocks() {
    using namespace glifistore;
    using namespace glifistore::detail;
    for (const auto width : {std::size_t{129}, std::size_t{513}}) {
        DeltaRows rows;
        rows.reserve(3, width);
        for (std::size_t index = 0; index < 3; ++index) {
            const auto cells = rows.append_empty_row(width);
            require(cells.size() == width && std::holds_alternative<std::monostate>(cells.back()),
                    "decode receives a fully initialized row of the admitted width");
            cells.front() = static_cast<std::int64_t>(index);
        }
        auto candidate = rows;
        candidate.mutable_at(1).back() = std::int64_t{42};
        const bool shared_first = candidate[0].data() == rows[0].data();
        require(shared_first == (width == 513) && candidate[1].data() != rows[1].data() &&
                    candidate[2].data() == rows[2].data(),
                "a wide-row edit detaches only its two-slot or one-slot block");
        require(std::holds_alternative<std::monostate>(rows[1].back()) &&
                    std::get<std::int64_t>(candidate[1].front()) == 1 &&
                    std::get<std::int64_t>(candidate[1].back()) == 42 &&
                    std::get<std::int64_t>(candidate[2].front()) == 2,
                "wide-row slices retain values at the block edge");
    }
}
} // namespace

/// Runs canonical catalog codec, validation and typed-value witnesses.
int main() {
    try {
        generic_dml_primary_key_validation();
        round_trip();
        codec_allocation_failure();
        column_bounds_are_derived();
        golden_catalog_bytes_and_segment_bounds();
        golden_native_bigint_delta();
        golden_temporal_decimal_catalog();
        golden_time_interval_catalog();
        golden_temporal_modifiers();
        shared_table_columns();
        malformed_state();
        count_only_validation();
        catalog_cell_limit_across_tables();
        typed_row_access();
        typed_inline_row_record();
        durable_paged_catalog_codec();
        multipage_paged_catalog_codec();
        execution_semantics();
        bounded_aggregation();
        parameter_binding();
        const_snapshot_execution();
        select_worker_admission();
        narrow_updates();
        working_extent_publication();
        packed_keyed_appends();
        direct_indexed_catalog_extent();
        fixed_point_catalog_coordinates();
        borrowed_text_catalog_keys();
        ordered_double_catalog_keys();
        native_bigint_prefix_tiles();
        bounded_catalog_key_probe();
        disordered_decimal_and_temporal_catalog_keys();
        consolidated_primary_key_order_is_derived();
        dense_bigint_catalog_base();
        ordered_bigint_catalog_keys();
        blocked_keyed_catalog_reopen();
        packed_catalog_base_delta_keys();
        decoded_delta_directory_boundary();
        shared_delta_row_blocks();
        shared_delta_directory_groups();
        shared_delta_deletion_gaps();
        shared_scalar_delta_deletions();
        wide_delta_deletion_gap_bound();
        wide_delta_row_blocks();
        std::cout << "catalog codec layout, truncation and constraint tests passed\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
