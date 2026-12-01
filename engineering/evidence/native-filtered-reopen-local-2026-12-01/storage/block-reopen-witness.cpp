#include "core/state.hpp"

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
#include <vector>

void require(bool accepted, std::string_view message) {
    if (!accepted) {
        throw std::runtime_error(std::string(message));
    }
}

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

int main() {
    golden_native_bigint_delta();
    std::cout << "native BIGINT signed extrema, cross-block tail, exact round trip and first malformed tag "
                 "passed\n";
}
