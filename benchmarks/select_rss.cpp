#include "core/state.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"

#include <algorithm>
#include <array>
#include <chrono>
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
constexpr std::size_t kPageRows = 64;
constexpr std::size_t kLabelBytes = 32;
constexpr std::size_t kBodyBytes = 256;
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

std::int64_t identifier(std::size_t index) {
    // Both fixtures enumerate indices within 0..32,784.
    return static_cast<std::int64_t>(index);
}

std::int64_t amount(std::size_t index) {
    return static_cast<std::int64_t>(index % 1000) - 500;
}

char letter(std::size_t index) {
    return static_cast<char>('a' + index % 26);
}

std::array<Value, kColumns> select_values(std::size_t index) {
    return {identifier(index),
            index % 5 == 0 ? Value{} : Value(amount(index)),
            index % 3 != 0,
            index % 7 == 0 ? Value{} : Value(std::string(kLabelBytes, letter(index))),
            std::string(kBodyBytes, letter(index)),
            identifier(index % 4),
            static_cast<double>(index % 128) / 2.0,
            index % 2 == 0};
}

CatalogState select_fixture() {
    Table table;
    table.storage = StorageMode::hybrid;
    table.columns = {{"id", SqlType::bigint, true, false},
                     {"amount", SqlType::bigint},
                     {"enabled", SqlType::boolean, false, false},
                     {"label", SqlType::text, false, true, kLabelBytes},
                     {"body", SqlType::text, false, false, kBodyBytes},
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
        auto values = select_values(index);
        for (std::size_t column = 0; column < values.size(); ++column) {
            segment->columns[column].push_back(std::move(values[column]));
        }
    }
    table.base = std::move(segment);
    table.delta.reserve(kDeltaRows);
    for (std::size_t index = kBaseRows; index < kBaseRows + kDeltaRows; ++index) {
        auto values = select_values(index);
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

bool repeated_text(const Value& value, std::size_t length, char character) {
    const auto* text = std::get_if<std::string>(&value);
    return text && text->size() == length &&
           std::ranges::all_of(*text, [character](char actual) { return actual == character; });
}

bool matches_shape(const QueryResult& result, std::span<const std::string_view> columns, std::size_t rows) {
    return result.rows.size() == rows && result.affected_rows == 0 &&
           std::ranges::equal(result.columns, columns);
}

bool matches_count(const QueryResult& result) {
    constexpr std::array<std::string_view, 1> columns{"n"};
    if (!matches_shape(result, columns, 1)) {
        return false;
    }
    const auto& values = result.rows.front().values;
    return values.size() == 1 && values.front() == Value(identifier(kBaseRows + kDeltaRows));
}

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

bool matches_page(const QueryResult& result) {
    constexpr std::array<std::string_view, 2> columns{"id", "label"};
    if (!matches_shape(result, columns, kPageRows)) {
        return false;
    }
    for (std::size_t index = 0; index < kPageRows; ++index) {
        const auto id = kFilterStart + kPageOffset + index;
        const auto& values = result.rows[index].values;
        if (values.size() != 2 || values[0] != Value(identifier(id))) {
            return false;
        }
        const bool label_matches = id % 7 == 0 ? std::holds_alternative<std::monostate>(values[1])
                                               : repeated_text(values[1], kLabelBytes, letter(id));
        if (!label_matches) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] Result<Sample> measure_select(std::string_view workload) {
    const auto catalog = select_fixture();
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

    const std::array<Value, 1> parameters{identifier(kFilterStart)};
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

} // namespace

int main(int argc, char** argv) {
    try {
        const std::string_view workload = argc == 2 ? argv[1] : "";
        constexpr std::array<std::string_view, 5> workloads{"count", "aggregate", "page", "fixture",
                                                            "memory_update"};
        if (std::ranges::find(workloads, workload) == workloads.end()) {
            std::cerr << "expected count, aggregate, page, fixture or memory_update\n";
            return 2;
        }
        const auto sample = workload == "memory_update" ? measure_update() : measure_select(workload);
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
