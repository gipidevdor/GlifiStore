// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

using glifistore::Database;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Row;
using glifistore::SqlType;
using glifistore::StorageMode;
using glifistore::Value;
using glifistore::detail::CatalogState;
using glifistore::detail::ColumnSegment;
using glifistore::detail::Table;
using Clock = std::chrono::steady_clock;
using Nanoseconds = std::chrono::nanoseconds;
static_assert(Clock::is_steady);

constexpr std::size_t kBaseRows = 32768;
constexpr std::size_t kDeltaRows = 17;
constexpr std::size_t kColumns = 8;
constexpr std::size_t kFilterStart = 16384;
constexpr std::size_t kPageOffset = 31;
constexpr std::size_t kMixedPageOffset = 7000;
constexpr std::size_t kNullPageOffset = 2000;
constexpr std::size_t kPageRows = 64;
constexpr std::size_t kLabelBytes = 32;
constexpr std::size_t kBodyBytes = 256;
constexpr std::size_t kBodyNullStride = 11;
constexpr char kBodyProbeLetter = 'm';
constexpr std::size_t kUpdateRows = 16;
constexpr std::size_t kUpdateBatchRows = 4;
constexpr std::size_t kUpdateColumns = 3;
constexpr std::size_t kUpdateTextBytes = 256 * 1024;

struct Sample {
    std::size_t base_rows;
    std::size_t delta_rows;
    std::size_t columns;
    std::size_t result_count;
    Nanoseconds elapsed;
};

/// Maps a fixture index to its exact signed key.
std::int64_t identifier(std::size_t index) {
    // Both fixtures enumerate indices within 0..32,784.
    return static_cast<std::int64_t>(index);
}

/// Generates an amount from the bounded signed fixture cycle.
std::int64_t amount(std::size_t index) {
    return static_cast<std::int64_t>(index % 1000) - 500;
}

/// Selects a repeated fixture text character from the alphabet cycle.
char letter(std::size_t index) {
    return static_cast<char>('a' + index % 26);
}

/// Identifies the rows whose large text bodies are present.
bool body_present(std::size_t index) {
    return index % kBodyNullStride != 0;
}

/// Mixes the row index into reproducible signed and NULL fixture bits.
std::uint64_t mixed_amount_bits(std::size_t index) noexcept {
    // Deterministic modulo-2^64 mixing gives both signs and irregular NULL tags.
    auto bits = (static_cast<std::uint64_t>(index) + 1) * 0x9e3779b97f4a7c15ULL;
    bits = (bits ^ (bits >> 30)) * 0xbf58476d1ce4e5b9ULL;
    bits = (bits ^ (bits >> 27)) * 0x94d049bb133111ebULL;
    return bits ^ (bits >> 31);
}

/// Recognizes a present nonnegative amount in the mixed fixture.
bool nonnegative_mixed_amount(std::size_t index) noexcept {
    const auto bits = mixed_amount_bits(index);
    return bits % 8 != 0 && bits >> 63 == 0;
}

/// Recognizes the mixed fixture's NULL marker.
bool null_mixed_amount(std::size_t index) noexcept {
    return mixed_amount_bits(index) % 8 == 0;
}

/// Constructs one typed row with deterministic scalar, text and NULL patterns.
std::array<Value, kColumns> select_values(std::size_t index, bool nullable_body, bool mix_amount) {
    const auto bits = mix_amount ? mixed_amount_bits(index) : 0;
    const auto cell = mix_amount ? (bits % 8 == 0 ? Value{} : Value(std::bit_cast<std::int64_t>(bits)))
                                 : (index % 5 == 0 ? Value{} : Value(amount(index)));
    return {identifier(index),
            cell,
            index % 3 != 0,
            index % 7 == 0 ? Value{} : Value(std::string(kLabelBytes, letter(index))),
            nullable_body && !body_present(index) ? Value{} : Value(std::string(kBodyBytes, letter(index))),
            identifier(index % 4),
            static_cast<double>(index % 128) / 2.0,
            index % 2 == 0};
}

/// Builds the row-delta and consolidated-column segments for the SELECT fixture.
CatalogState select_fixture(bool nullable_body = false, bool mix_amount = false) {
    Table table;
    table.storage = StorageMode::hybrid;
    table.columns = {{"id", SqlType::bigint, true, false},
                     {"amount", SqlType::bigint},
                     {"enabled", SqlType::boolean, false, false},
                     {"label", SqlType::text, false, true, kLabelBytes},
                     {"body", SqlType::text, false, nullable_body, kBodyBytes},
                     {"region", SqlType::bigint, false, false},
                     {"score", SqlType::real, false, false},
                     {"seen", SqlType::boolean, false, false}};
    auto segment = std::make_shared<ColumnSegment>();
    segment->row_count = kBaseRows;
    segment->columns.resize(kColumns);
    for (auto& column : segment->columns) {
        column.reserve(kBaseRows);
    }
    for (std::size_t index = 0; index < kBaseRows; ++index) {
        auto values = select_values(index, nullable_body, mix_amount);
        for (std::size_t column = 0; column < values.size(); ++column) {
            segment->columns[column].push_back(std::move(values[column]));
        }
    }
    table.base = std::move(segment);
    table.delta.reserve(kDeltaRows, kColumns);
    for (std::size_t index = kBaseRows; index < kBaseRows + kDeltaRows; ++index) {
        auto values = select_values(index, nullable_body, mix_amount);
        Row row;
        row.values.reserve(values.size());
        for (auto& value : values) {
            row.values.push_back(std::move(value));
        }
        table.delta.push_back(std::move(row));
    }
    CatalogState catalog;
    catalog.tables.emplace("samples", std::move(table));
    return catalog;
}

/// Checks that a result cell is text with the exact fixture length and fill byte.
bool repeated_text(const Value& value, std::size_t length, char character) {
    const auto* text = std::get_if<std::string>(&value);
    return text && text->size() == length &&
           std::ranges::all_of(*text, [character](char actual) { return actual == character; });
}

/// Checks result labels, cardinality and zero affected rows.
bool matches_shape(const QueryResult& result, std::span<const std::string_view> columns, std::size_t rows) {
    return result.rows.size() == rows && result.affected_rows == 0 &&
           std::ranges::equal(result.columns, columns);
}

/// Checks a one-row BIGINT count and its result label.
bool matches_count_value(const QueryResult& result, std::size_t count) {
    constexpr std::array<std::string_view, 1> columns{"n"};
    if (!matches_shape(result, columns, 1)) {
        return false;
    }
    const auto& values = result.rows.front().values;
    return values.size() == 1 && values.front() == Value(identifier(count));
}

/// Checks COUNT against the complete base and delta row extent.
bool matches_count(const QueryResult& result) {
    return matches_count_value(result, kBaseRows + kDeltaRows);
}

/// Recounts exact matching text bodies from fixture indices.
bool matches_text_filter(const QueryResult& result) {
    std::size_t count = 0;
    for (std::size_t id = 0; id < kBaseRows + kDeltaRows; ++id) {
        if (body_present(id) && letter(id) == kBodyProbeLetter) {
            ++count;
        }
    }
    return matches_count_value(result, count);
}

/// Computes the expected count of non-null text bodies arithmetically.
bool matches_count_text(const QueryResult& result) {
    constexpr auto rows = kBaseRows + kDeltaRows;
    constexpr auto nulls = 1 + (rows - 1) / kBodyNullStride;
    return matches_count_value(result, rows - nulls);
}

/// Checks the count of present nonnegative amounts against a scalar fixture scan.
bool matches_count_bigint_mixed(const QueryResult& result) {
    std::size_t count = 0;
    for (std::size_t row = 0; row < kBaseRows + kDeltaRows; ++row) {
        count += nonnegative_mixed_amount(row);
    }
    return matches_count_value(result, count);
}

/// Checks the count of NULL amounts against the fixture's marker bits.
bool matches_count_bigint_null(const QueryResult& result) {
    std::size_t count = 0;
    for (std::size_t row = 0; row < kBaseRows + kDeltaRows; ++row) {
        count += null_mixed_amount(row);
    }
    return matches_count_value(result, count);
}

/// Recomputes the filtered count and integer sum from the fixture values.
bool matches_aggregate(const QueryResult& result) {
    constexpr std::array<std::string_view, 2> columns{"matches", "total"};
    if (!matches_shape(result, columns, 1)) {
        return false;
    }
    std::int64_t count = 0;
    std::int64_t sum = 0;
    for (std::size_t id = kFilterStart; id < kBaseRows + kDeltaRows; ++id) {
        if (id % 3 != 0) {
            ++count;
            if (id % 5 != 0) {
                sum += amount(id);
            }
        }
    }
    const auto& values = result.rows.front().values;
    return values.size() == 2 && values[0] == Value(count) && values[1] == Value(sum);
}

/// Scans the reference membership order, skips OFFSET and checks each returned row.
bool matches_filtered_page(const QueryResult& result, std::size_t offset,
                           std::predicate<std::size_t> auto matches) {
    constexpr std::array<std::string_view, 2> columns{"id", "label"};
    if (!matches_shape(result, columns, kPageRows)) {
        return false;
    }
    std::size_t returned = 0;
    for (std::size_t id = 0; id < kBaseRows + kDeltaRows && returned < kPageRows; ++id) {
        if (!matches(id)) {
            continue;
        }
        if (offset != 0) {
            --offset;
            continue;
        }
        const auto& values = result.rows[returned++].values;
        if (values.size() != 2 || values[0] != Value(identifier(id))) {
            return false;
        }
        const bool label_matches = id % 7 == 0 ? std::holds_alternative<std::monostate>(values[1])
                                               : repeated_text(values[1], kLabelBytes, letter(id));
        if (!label_matches) {
            return false;
        }
    }
    return returned == kPageRows;
}

/// Checks the paged result after the sequential-key lower bound.
bool matches_page(const QueryResult& result) {
    return matches_filtered_page(result, kPageOffset, [](auto id) { return id >= kFilterStart; });
}

/// Checks the paged result over present nonnegative mixed amounts.
bool matches_mixed_page(const QueryResult& result) {
    return matches_filtered_page(result, kMixedPageOffset, nonnegative_mixed_amount);
}

/// Checks the paged result over NULL mixed amounts.
bool matches_null_page(const QueryResult& result) {
    return matches_filtered_page(result, kNullPageOffset, null_mixed_amount);
}

/// Times bound SELECT execution after fixture setup and parsing, then verifies its output.
[[nodiscard]] Result<Sample> measure_select(std::string_view workload) {
    const bool nullable_body = workload == "text_filter" || workload == "count_text";
    const bool mix_amount = workload == "count_bigint_mixed" || workload == "count_bigint_null" ||
                            workload == "page_bigint_mixed" || workload == "page_bigint_null";
    const auto catalog = select_fixture(nullable_body, mix_amount);
    if (workload == "fixture") {
        const auto& table = catalog.tables.at("samples");
        if (!table.base || table.columns.size() != kColumns || table.base->row_count != kBaseRows ||
            table.base->columns.size() != kColumns || table.delta.size() != kDeltaRows ||
            !std::ranges::all_of(table.base->columns,
                                 [](const auto& column) { return column.size() == kBaseRows; })) {
            return std::unexpected(Error{ErrorCode::corruption, "SELECT fixture geometry differs"});
        }
        return Sample{kBaseRows, kDeltaRows, kColumns, 0, Nanoseconds{0}};
    }

    const std::array<Value, 1> parameters{workload == "text_filter"
                                              ? Value(std::string(kBodyBytes, kBodyProbeLetter))
                                              : Value(identifier(kFilterStart))};
    std::span<const Value> bound_values(parameters);
    std::string_view query =
        "SELECT id, label FROM samples WHERE id >= ? OFFSET 31 ROWS FETCH FIRST 64 ROWS ONLY";
    auto* matches_result = &matches_page;
    if (workload == "count") {
        query = "SELECT COUNT(*) AS n FROM samples";
        matches_result = &matches_count;
        bound_values = {};
    } else if (workload == "aggregate") {
        query = "SELECT COUNT(*) AS matches, SUM(amount) AS total FROM samples WHERE enabled AND id >= ?";
        matches_result = &matches_aggregate;
    } else if (workload == "text_filter") {
        query = "SELECT COUNT(*) AS n FROM samples WHERE body = ?";
        matches_result = &matches_text_filter;
    } else if (workload == "count_text") {
        query = "SELECT COUNT(body) AS n FROM samples";
        matches_result = &matches_count_text;
        bound_values = {};
    } else if (workload == "count_bigint_mixed") {
        query = "SELECT COUNT(*) AS n FROM samples WHERE amount >= 0";
        matches_result = &matches_count_bigint_mixed;
        bound_values = {};
    } else if (workload == "count_bigint_null") {
        query = "SELECT COUNT(*) AS n FROM samples WHERE amount IS NULL";
        matches_result = &matches_count_bigint_null;
        bound_values = {};
    } else if (workload == "count_bigint_dense") {
        query = "SELECT COUNT(*) AS n FROM samples WHERE id >= 0";
        matches_result = &matches_count;
        bound_values = {};
    } else if (workload == "page_bigint_mixed") {
        query = "SELECT id, label FROM samples WHERE amount >= 0 OFFSET 7000 ROWS FETCH FIRST 64 ROWS ONLY";
        matches_result = &matches_mixed_page;
        bound_values = {};
    } else if (workload == "page_bigint_null") {
        query =
            "SELECT id, label FROM samples WHERE amount IS NULL OFFSET 2000 ROWS FETCH FIRST 64 ROWS ONLY";
        matches_result = &matches_null_page;
        bound_values = {};
    }
    const auto statement = glifistore::sql::parse(query);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    const auto* select = std::get_if<glifistore::sql::Select>(&*statement);
    if (!select) {
        return std::unexpected(Error{ErrorCode::corruption, "probe statement was not parsed as SELECT"});
    }
    const auto start = Clock::now();
    const auto result = glifistore::detail::run_select(catalog, *select, bound_values);
    const auto elapsed = std::chrono::duration_cast<Nanoseconds>(Clock::now() - start);
    if (!result) {
        return std::unexpected(result.error());
    }
    if (!matches_result(*result)) {
        return std::unexpected(Error{ErrorCode::corruption, "SELECT benchmark result differs"});
    }
    return Sample{kBaseRows, kDeltaRows, kColumns, result->rows.size(), elapsed};
}

/// Computes the canonical payload extent from independent fixture field widths.
std::size_t fixture_payload_extent(std::string_view table_name, const Table& table) {
    // Header, table name, storage mode, column count and both row counts.
    std::size_t extent = 8 + 8 + 4 + (4 + table_name.size()) + 1 + 4 + 8 + 8;
    for (const auto& column : table.columns) {
        // Each schema entry has a counted name, type, flags and length limit.
        extent += 4 + column.name.size() + 1 + 1 + 4;
    }
    constexpr auto rows = kBaseRows + kDeltaRows;
    // Three fixed-width numbers, two Booleans, the body, and two nullable-cell tags.
    constexpr auto fixed_width = 3 * (1 + 8) + 2 * (1 + 1) + (1 + 4 + kBodyBytes) + 2;
    constexpr auto amount_count = rows - (1 + (rows - 1) / 5);
    constexpr auto label_count = rows - (1 + (rows - 1) / 7);
    return extent + rows * fixed_width + amount_count * 8 + label_count * (4 + kLabelBytes);
}

class PayloadOracle {
  public:
    /// Borrows the encoded payload for sequential verification.
    explicit PayloadOracle(std::span<const std::byte> payload) : remaining_(payload) {}

    /// Checks the next raw byte sequence and advances past it.
    bool bytes(std::string_view expected) {
        const auto bytes = std::as_bytes(std::span(expected));
        if (bytes.size() > remaining_.size() || !std::ranges::equal(bytes, remaining_.first(bytes.size()))) {
            return false;
        }
        remaining_ = remaining_.subspan(bytes.size());
        return true;
    }

    /// Checks a fixed-width little-endian field against the expected integer.
    bool number(std::uint64_t expected, std::size_t width) {
        if (width > remaining_.size()) {
            return false;
        }
        for (const auto byte : remaining_.first(width)) {
            if (std::to_integer<std::uint64_t>(byte) != expected % 256) {
                return false;
            }
            expected /= 256;
        }
        remaining_ = remaining_.subspan(width);
        return expected == 0;
    }

    /// Checks the encoded text length before comparing its contents.
    bool text(std::string_view expected) {
        return number(expected.size(), 4) && bytes(expected);
    }

    /// Checks the variant tag and its exact canonical scalar payload.
    bool cell(const Value& expected) {
        if (!number(expected.index(), 1)) {
            return false;
        }
        if (const auto* integer = std::get_if<std::int64_t>(&expected)) {
            return number(std::bit_cast<std::uint64_t>(*integer), 8);
        }
        if (const auto* real = std::get_if<double>(&expected)) {
            return number(std::bit_cast<std::uint64_t>(*real), 8);
        }
        if (const auto* string = std::get_if<std::string>(&expected)) {
            return text(*string);
        }
        if (const auto* boolean = std::get_if<bool>(&expected)) {
            return number(*boolean ? 1U : 0U, 1);
        }
        return std::holds_alternative<std::monostate>(expected);
    }

    /// Checks whether every byte in the original payload was consumed.
    [[nodiscard]] bool complete() const noexcept {
        return remaining_.empty();
    }

  private:
    std::span<const std::byte> remaining_;
};

/// Checks the complete encoded fixture against schema, row and scalar expectations.
bool matches_payload(const CatalogState& catalog, std::span<const std::byte> payload) {
    const auto& [name, table] = *catalog.tables.begin();
    PayloadOracle wire(payload);
    if (!wire.bytes("GSCAT001") || !wire.number(catalog.generation, 8) || !wire.number(1, 4) ||
        !wire.text(name) || !wire.number(static_cast<std::uint8_t>(table.storage), 1) ||
        !wire.number(table.columns.size(), 4)) {
        return false;
    }
    for (const auto& column : table.columns) {
        const auto flags = (column.primary_key ? 1U : 0U) + (column.nullable ? 2U : 0U);
        if (!wire.text(column.name) || !wire.number(static_cast<std::uint8_t>(column.type), 1) ||
            !wire.number(flags, 1) || !wire.number(column.max_length, 4)) {
            return false;
        }
    }
    const auto matches_cells = [&wire](std::span<const Value> values) {
        return std::ranges::all_of(values, [&wire](const Value& value) { return wire.cell(value); });
    };
    if (!wire.number(kBaseRows, 8) || !std::ranges::all_of(table.base->columns, matches_cells) ||
        !wire.number(kDeltaRows, 8)) {
        return false;
    }
    for (const auto row : table.delta.view()) {
        if (!matches_cells(row)) {
            return false;
        }
    }
    return wire.complete();
}

/// Uses the fixture extent with encoders that accept a capacity hint.
template <std::same_as<CatalogState> State>
[[nodiscard]] Result<std::vector<std::byte>> encode_with_extent(const State& state, std::size_t extent) {
    if constexpr (requires { encode_catalog(state, extent); }) {
        return encode_catalog(state, extent);
    } else {
        return encode_catalog(state);
    }
}

/// Times snapshot encoding and verifies the full payload against the byte oracle.
[[nodiscard]] Result<Sample> measure_encode() {
    const auto catalog = select_fixture();
    const auto& [name, table] = *catalog.tables.begin();
    const auto extent = fixture_payload_extent(name, table);
    const auto start = Clock::now();
    const auto payload = encode_with_extent(catalog, extent);
    const auto elapsed = std::chrono::duration_cast<Nanoseconds>(Clock::now() - start);
    if (!payload) {
        return std::unexpected(payload.error());
    }
    if (payload->size() != extent || !matches_payload(catalog, *payload)) {
        return std::unexpected(Error{ErrorCode::corruption, "encoded fixture payload differs"});
    }
    return Sample{kBaseRows, kDeltaRows, kColumns, payload->size(), elapsed};
}

/// Seeds keyed rows with large stable text payloads and zero version counters.
[[nodiscard]] Result<void> seed_update(Database& database) {
    auto transaction = database.begin_transaction();
    if (!transaction) {
        return std::unexpected(transaction.error());
    }
    const auto created = transaction->execute(
        "CREATE TABLE items (id BIGINT PRIMARY KEY, payload TEXT, version BIGINT) STORAGE ROW");
    if (!created) {
        return std::unexpected(created.error());
    }
    for (std::size_t first = 0; first < kUpdateRows; first += kUpdateBatchRows) {
        std::string insert = "INSERT INTO items VALUES ";
        std::array<Value, kUpdateBatchRows> parameters;
        for (std::size_t offset = 0; offset < kUpdateBatchRows; ++offset) {
            if (offset != 0) {
                insert += ',';
            }
            const auto id = first + offset;
            insert += '(' + std::to_string(id) + ", ?, 0)";
            parameters[offset] = std::string(kUpdateTextBytes, letter(id));
        }
        const auto seeded = transaction->execute(insert, std::span<const Value>(parameters));
        if (!seeded) {
            return std::unexpected(seeded.error());
        }
        if (seeded->affected_rows != kUpdateBatchRows) {
            return std::unexpected(Error{ErrorCode::corruption, "in-memory seed row count differs"});
        }
    }
    return transaction->commit();
}

/// Times one keyed UPDATE and checks every row's payload and version afterward.
[[nodiscard]] Result<Sample> measure_update() {
    auto database = Database::open(":memory:", glifistore::DatabaseOptions{.max_workers = 1});
    if (!database) {
        return std::unexpected(database.error());
    }
    if (const auto prepared = seed_update(*database); !prepared) {
        return std::unexpected(prepared.error());
    }
    const auto start = Clock::now();
    const auto updated = database->execute("UPDATE items SET version = version + 1 WHERE id = 0");
    const auto elapsed = std::chrono::duration_cast<Nanoseconds>(Clock::now() - start);
    if (!updated) {
        return std::unexpected(updated.error());
    }
    if (updated->affected_rows != 1 || !updated->columns.empty() || !updated->rows.empty()) {
        return std::unexpected(Error{ErrorCode::corruption, "in-memory UPDATE result differs"});
    }
    constexpr std::array<std::string_view, 3> columns{"id", "payload", "version"};
    for (std::size_t id = 0; id < kUpdateRows; ++id) {
        const std::array<Value, 1> parameters{identifier(id)};
        const auto row = database->query("SELECT id, payload, version FROM items WHERE id = ?", parameters);
        if (!row) {
            return std::unexpected(row.error());
        }
        if (!matches_shape(*row, columns, 1)) {
            return std::unexpected(Error{ErrorCode::corruption, "in-memory UPDATE verification row differs"});
        }
        const auto& values = row->rows.front().values;
        const std::int64_t version = id == 0 ? 1 : 0;
        if (values.size() != columns.size() || values[0] != Value(identifier(id)) ||
            !repeated_text(values[1], kUpdateTextBytes, letter(id)) || values[2] != Value(version)) {
            return std::unexpected(Error{ErrorCode::corruption, "in-memory UPDATE stored values differ"});
        }
    }
    return Sample{0, kUpdateRows, kUpdateColumns, 1, elapsed};
}

/// Dispatches the update, encoding or SELECT measurement mode.
[[nodiscard]] Result<Sample> measure(std::string_view workload) {
    if (workload == "memory_update") {
        return measure_update();
    }
    if (workload == "encode") {
        return measure_encode();
    }
    return measure_select(workload);
}

} // namespace

/// Validates the requested workload and emits its verified sample.
int main(int argc, char** argv) {
    try {
        const std::string_view workload = argc == 2 ? argv[1] : "";
        constexpr std::array<std::string_view, 13> workloads{"count",
                                                             "aggregate",
                                                             "page",
                                                             "fixture",
                                                             "memory_update",
                                                             "text_filter",
                                                             "count_text",
                                                             "encode",
                                                             "count_bigint_mixed",
                                                             "count_bigint_null",
                                                             "count_bigint_dense",
                                                             "page_bigint_mixed",
                                                             "page_bigint_null"};
        if (std::ranges::find(workloads, workload) == workloads.end()) {
            std::cerr << "expected count, aggregate, page, fixture, memory_update, text_filter, count_text, "
                         "encode, count_bigint_mixed, count_bigint_null, count_bigint_dense, "
                         "page_bigint_mixed or page_bigint_null\n";
            return 2;
        }
        const auto sample = measure(workload);
        if (!sample) {
            std::cerr << sample.error().message << '\n';
            return 1;
        }
        std::cout << workload << ',' << sample->base_rows << ',' << sample->delta_rows << ','
                  << sample->columns << ',' << sample->result_count << ',' << sample->elapsed.count() << '\n';
        if (!std::cout.flush()) {
            std::cerr << "could not write benchmark sample\n";
            return 1;
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
