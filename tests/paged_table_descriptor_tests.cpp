// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/table_descriptor.hpp"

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

namespace {

namespace paged = glifistore::storage::paged;
using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::StorageMode;

constexpr paged::PageRef kPage{190, 25};
constexpr paged::Identity kDatabase{67, 83};
constexpr paged::TableDescriptor kTable{0x0102030405060708ULL,
                                        2,
                                        20,
                                        0x0102030405ULL,
                                        StorageMode::hybrid,
                                        {133, 14},
                                        {134, 20},
                                        {135, 20},
                                        {136, 25}};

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

/// Builds the exact descriptor body from independent little-endian fields.
std::array<std::byte, 104> oracle(std::byte tag) {
    std::array<std::byte, 104> bytes{};
    const std::string_view magic = "GVT3";
    std::ranges::copy(std::as_bytes(std::span(magic)), bytes.begin());
    put(bytes, 4, std::uint16_t{1});
    bytes[6] = tag;
    put(bytes, 8, kTable.table_id);
    put(bytes, 16, kTable.schema_version);
    put(bytes, 24, kTable.revision);
    put(bytes, 32, kTable.row_id_high_water);
    put(bytes, 40, kTable.schema.id);
    put(bytes, 48, kTable.schema.birth);
    put(bytes, 56, kTable.row_directory.id);
    put(bytes, 64, kTable.row_directory.birth);
    put(bytes, 72, kTable.primary_index.id);
    put(bytes, 80, kTable.primary_index.birth);
    put(bytes, 88, kTable.segment_manifest.id);
    put(bytes, 96, kTable.segment_manifest.birth);
    return bytes;
}

/// Checks every requested storage intent round trips.
void table_round_trip() {
    const std::array layouts{std::pair{StorageMode::row, std::byte{1}},
                             std::pair{StorageMode::column, std::byte{2}},
                             std::pair{StorageMode::hybrid, std::byte{3}}};
    for (const auto& [layout, tag] : layouts) {
        auto table = kTable;
        table.requested_layout = layout;
        const auto page = take(paged::encode_table_descriptor(kPage, kDatabase, table));
        require(page == take(paged::encode_page(paged::PageKind::catalog, kPage, kDatabase, oracle(tag))),
                "catalog body and independent layout byte agree");
        require(take(paged::decode_table_descriptor(page, kPage, kDatabase, table.table_id)) == table,
                "every requested storage intent round trips");
    }
    const std::array children{
        paged::TableChildRef{kTable.schema, paged::PageKind::catalog},
        paged::TableChildRef{kTable.row_directory, paged::PageKind::row_directory},
        paged::TableChildRef{kTable.primary_index, paged::PageKind::index},
        paged::TableChildRef{kTable.segment_manifest, paged::PageKind::segment_manifest}};
    require(kTable.children() == children, "child positions expose checked kinds for their lookup");

    auto empty = kTable;
    empty.row_id_high_water = 0;
    empty.row_directory = {};
    empty.primary_index = {};
    empty.segment_manifest = {};
    const auto empty_page = take(paged::encode_table_descriptor(kPage, kDatabase, empty));
    require(take(paged::decode_table_descriptor(empty_page, kPage, kDatabase, empty.table_id)) == empty &&
                std::ranges::all_of(std::span(empty_page).subspan(120, 48),
                                    [](std::byte byte) { return byte == std::byte{}; }),
            "all optional links have canonical null bytes on creation");
    empty.row_id_high_water = std::numeric_limits<std::uint64_t>::max();
    const auto reclaimed_page = take(paged::encode_table_descriptor(kPage, kDatabase, empty));
    require(take(paged::decode_table_descriptor(reclaimed_page, kPage, kDatabase, empty.table_id)) == empty,
            "reclaiming all rows preserves the full high-water value");
}

/// Checks that a valid page for another table cannot satisfy a binding.
void rejected_fields() {
    auto table = kTable;
    table.schema = {};
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "schema root is required");
    table = kTable;
    table.schema = {kPage.id, kPage.birth - 1};
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "schema cannot use another incarnation of its containing address");
    table = kTable;
    table.segment_manifest = {kTable.primary_index.id, kTable.primary_index.birth - 1};
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "physical child addresses must be distinct across roles");
    table = kTable;
    table.row_directory = {kTable.row_directory.id, 0};
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "a partially null reference has no encoding");
    table = kTable;
    table.row_directory = {};
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "index and manifest need the authoritative row directory");
    table = kTable;
    table.row_id_high_water = 0;
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "no row authorities are possible before issuance");
    table = kTable;
    table.requested_layout = StorageMode::automatic;
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "deferred placement has no admitted layout tag");

    const auto page = take(paged::encode_table_descriptor(kPage, kDatabase, kTable));
    rejects(paged::decode_table_descriptor(page, kPage, kDatabase, kTable.table_id + 1),
            ErrorCode::corruption, "a valid page for another table cannot satisfy a binding");
    rejects(paged::decode_table_descriptor(page, {kPage.id, kPage.birth - 1}, kDatabase, kTable.table_id),
            ErrorCode::corruption, "correct ID with the wrong incarnation rejects");
    auto wrong_identity = kDatabase;
    ++wrong_identity.high;
    rejects(paged::decode_table_descriptor(page, kPage, wrong_identity, kTable.table_id),
            ErrorCode::corruption, "the database identity must match");
    const auto wrong_kind =
        take(paged::encode_page(paged::PageKind::row_directory, kPage, kDatabase, oracle(std::byte{3})));
    rejects(paged::decode_table_descriptor(wrong_kind, kPage, kDatabase, kTable.table_id),
            ErrorCode::corruption, "table bodies must use the catalog role");

    constexpr std::array bad_bytes{
        std::pair{std::size_t{4}, std::byte{2}}, std::pair{std::size_t{6}, std::byte{4}},
        std::pair{std::size_t{7}, std::byte{1}}, std::pair{std::size_t{24}, std::byte{26}},
        std::pair{std::size_t{64}, std::byte{26}}};
    for (const auto& [offset, byte] : bad_bytes) {
        auto body = oracle(std::byte{3});
        body[offset] = byte;
        const auto changed = take(paged::encode_page(paged::PageKind::catalog, kPage, kDatabase, body));
        rejects(paged::decode_table_descriptor(changed, kPage, kDatabase, kTable.table_id),
                ErrorCode::corruption,
                "checksummed incorrect version, layout, reserved byte, revision or child birth rejects");
    }
    const auto body = oracle(std::byte{3});
    const auto short_body =
        take(paged::encode_page(paged::PageKind::catalog, kPage, kDatabase, std::span(body).first(103)));
    rejects(paged::decode_table_descriptor(short_body, kPage, kDatabase, kTable.table_id),
            ErrorCode::corruption, "body extent is exact");
}

/// Bind the optional prefix to the canonical V3 descriptor and its layout.
void consolidated_prefix() {
    auto table = kTable;
    table.consolidated_rows = 0x0102;
    const auto compact = oracle(std::byte{3});
    std::array<std::byte, 112> body{};
    std::ranges::copy(compact, body.begin());
    put(body, 4, std::uint16_t{2});
    put(body, 104, table.consolidated_rows);
    const auto expected = take(paged::encode_page(paged::PageKind::catalog, kPage, kDatabase, body));
    const auto page = take(paged::encode_table_descriptor(kPage, kDatabase, table));
    require(page == expected &&
                take(paged::decode_table_descriptor(page, kPage, kDatabase, table.table_id)) == table,
            "a positive prefix has the exact extended little-endian body");
    put(body, 104, std::uint64_t{0});
    const auto empty = take(paged::encode_page(paged::PageKind::catalog, kPage, kDatabase, body));
    rejects(paged::decode_table_descriptor(empty, kPage, kDatabase, table.table_id), ErrorCode::corruption,
            "zero prefix requires the compact body");
    table.requested_layout = StorageMode::row;
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "ROW layout cannot own a consolidated prefix");
    table.requested_layout = StorageMode::hybrid;
    table.consolidated_rows = table.row_id_high_water + 1;
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "the prefix cannot exceed the number of issued identities");
}

/// Check the exact separate logical revision body and its canonical ordinary successors.
void logical_table_revision() {
    auto table = kTable;
    table.consolidated_rows = 123;
    require(table.data_revision() == table.revision, "old descriptor has implicit revision equality");
    table.advance_layout_revision(21);
    require(table.revision == 21 && table.data_revision() == 20, "pure placement retains the data revision");
    std::array<std::byte, 120> body{};
    const auto ordinary = oracle(std::byte{3});
    std::ranges::copy(ordinary, body.begin());
    put(body, 4, std::uint16_t{3});
    put(body, 24, std::uint64_t{21});
    put(body, 104, std::uint64_t{123});
    put(body, 112, std::uint64_t{20});
    const auto page = take(paged::encode_table_descriptor(kPage, kDatabase, table));
    require(page == take(paged::encode_page(paged::PageKind::catalog, kPage, kDatabase, body)) &&
                take(paged::decode_table_descriptor(page, kPage, kDatabase, table.table_id)) == table,
            "separated revision uses the exact canonical version-three body");
    for (const auto invalid : std::array<std::uint64_t, 4>{0, 13, 21, 22}) {
        put(body, 112, invalid);
        const auto malformed = take(paged::encode_page(paged::PageKind::catalog, kPage, kDatabase, body));
        rejects(paged::decode_table_descriptor(malformed, kPage, kDatabase, table.table_id),
                ErrorCode::corruption, "separated body requires an older positive data revision");
    }
    table.advance_layout_revision(24);
    require(table.data_revision() == 20, "repeated layout changes do not revise the logical table");
    table.advance_logical_revision(25);
    const auto logical = take(paged::encode_table_descriptor(kPage, kDatabase, table));
    require(table.logical_revision == 0 && table.data_revision() == 25 &&
                take(paged::decode_page(logical)).payload_size == 112 &&
                take(paged::decode_table_descriptor(logical, kPage, kDatabase, table.table_id)) == table,
            "logical mutation returns to the canonical implicit-equality body");
    table.logical_revision = 26;
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "a data revision cannot exceed its physical revision");
    table.logical_revision = 20;
    table.consolidated_rows = 0;
    rejects(paged::encode_table_descriptor(kPage, kDatabase, table), ErrorCode::invalid_argument,
            "separated revision requires a consolidated placement");
}

/// Checks that an issuance plan requires a positive count.
void row_id_issuance() {
    const auto first = take(paged::plan_row_ids(0, 3));
    require(first == paged::RowIdRange{1, 3} &&
                take(paged::plan_row_ids(first.last, 2)) == paged::RowIdRange{4, 5},
            "successive intervals start above the prior committed high-water");
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    require(take(paged::plan_row_ids(maximum - 1, 1)) == paged::RowIdRange{maximum, maximum},
            "the last representable positive identity can be issued once");
    rejects(paged::plan_row_ids(maximum, 1), ErrorCode::limit, "exhaustion cannot wrap to an older identity");
    rejects(paged::plan_row_ids(2, maximum), ErrorCode::limit,
            "large intervals are admitted before arithmetic");
    rejects(paged::plan_row_ids(2, 0), ErrorCode::invalid_argument,
            "an issuance plan requires a positive count");
}

} // namespace

/// Runs exact descriptor encoding and link-admission cases.
int main() {
    try {
        table_round_trip();
        rejected_fields();
        consolidated_prefix();
        logical_table_revision();
        row_id_issuance();
        std::cout << "paged table descriptor and RowId issuance checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
