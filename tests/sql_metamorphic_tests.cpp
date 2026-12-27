// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

using namespace glifistore;

struct ObservedRow {
    std::int64_t identity;
    std::vector<Value> values;
    bool operator==(const ObservedRow&) const = default;
};

using Bag = std::vector<ObservedRow>;
constexpr std::int64_t kRows = 521;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(Result<T> result, std::string_view context) {
    if (!result) {
        throw std::runtime_error(std::string(context) + ": " + result.error().message);
    }
    return std::move(*result);
}

void success(Result<void> result, std::string_view context) {
    if (!result) {
        throw std::runtime_error(std::string(context) + ": " + result.error().message);
    }
}

/// Deterministically use signed, duplicate, NULL and missing-dimension values.
void populate(Database& database) {
    take(database.execute("CREATE TABLE facts (id BIGINT PRIMARY KEY, a BIGINT, b BIGINT) STORAGE HYBRID"),
         "create facts");
    take(database.execute("CREATE TABLE dim (k BIGINT PRIMARY KEY, v BIGINT) STORAGE HYBRID"), "create dim");
    take(database.execute(
             "CREATE TABLE empty_rows (id BIGINT PRIMARY KEY, a BIGINT, b BIGINT) STORAGE HYBRID"),
         "create empty control");
    auto transaction = take(database.begin_transaction(), "begin fixture");
    constexpr std::string_view prefix = "INSERT INTO facts VALUES ";
    std::string statement(prefix);
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(kRows) * 3);
    for (std::int64_t id = 1; id <= kRows; ++id) {
        if (id != 1) {
            statement += ',';
        }
        statement += "(?,?,?)";
        values.emplace_back(id);
        if (id % 7 == 0) {
            values.emplace_back(std::monostate{});
        } else {
            values.emplace_back((id * 17) % 31 - 15);
        }
        if (id % 11 == 0) {
            values.emplace_back(std::monostate{});
        } else {
            values.emplace_back(id % 9 - 4);
        }
    }
    const auto loaded = take(transaction.execute(statement, std::span<const Value>{values}), "load facts");
    require(loaded.affected_rows == static_cast<std::size_t>(kRows), "fixture row count");
    take(transaction.execute("INSERT INTO dim VALUES (-3,1),(-1,NULL),(0,0),(2,-2),(4,7)"), "load dim");
    success(transaction.commit(), "commit fixture");
}

/// Compare the checked one-lane replay with expression evaluation and a full-width source.
void unary_sum_replay(Database& database) {
    take(database.execute(
             "CREATE TABLE measures (id BIGINT PRIMARY KEY NOT NULL, v BIGINT NOT NULL) STORAGE ROW"),
         "create projected aggregate source");
    std::string insert = "INSERT INTO measures VALUES ";
    for (std::int64_t id = 1; id <= kRows; ++id) {
        if (id > 1) {
            insert += ',';
        }
        insert += "(" + std::to_string(id) + "," + std::to_string(id % 19 - 9) + ")";
    }
    take(database.execute(insert), "load projected aggregate source");
    for (const auto* predicate : {"", " WHERE v < 0", " WHERE v = 99"}) {
        const auto from = std::string{" FROM measures"} + predicate;
        const auto direct = take(database.query("SELECT SUM(v), COUNT(*)" + from), "direct projected SUM");
        const auto ordinary = take(database.query("SELECT SUM(v + 0), COUNT(*)" + from), "expression SUM");
        const auto full = take(database.query("SELECT SUM(v), COUNT(*), MAX(id)" + from), "full row SUM");
        require(
            direct.rows.size() == 1 && ordinary.rows.size() == 1 && full.rows.size() == 1 &&
                direct.rows.front().values.size() == 2 && full.rows.front().values.size() == 3 &&
                direct.rows.front().values == ordinary.rows.front().values &&
                std::ranges::equal(direct.rows.front().values, std::span{full.rows.front().values}.first(2)),
            "direct and ordinary folds agree across membership words, empty groups and the final tail");
    }
    take(database.execute("DELETE FROM measures"), "reset aggregate source");
    take(database.execute("INSERT INTO measures VALUES (1,9223372036854775807),(2,1),(3,-1)"),
         "seed a cancelling overflow");
    const auto direct = database.query("SELECT SUM(v), COUNT(*) FROM measures");
    const auto ordinary = database.query("SELECT SUM(v + 0), COUNT(*) FROM measures");
    require(!direct && !ordinary && direct.error().code == ordinary.error().code &&
                direct.error().message == ordinary.error().message,
            "a later cancellation preserves the reached signed prefix error");
}

struct Source {
    std::string_view from;
    std::string_view projection;
    std::span<const std::string_view> predicates;
};

constexpr std::array<std::string_view, 8> kFactPredicates{"a < 0",
                                                          "a = b",
                                                          "a BETWEEN -3 AND 4",
                                                          "a IS NULL OR b > 0",
                                                          "a < 0 AND b = 0",
                                                          "CASE WHEN id < 100 THEN a > 0 ELSE b < 0 END",
                                                          "id IN (1,3,7,511,521)",
                                                          "FALSE"};
constexpr std::array<std::string_view, 4> kJoinPredicates{"f.a < d.v", "d.k IS NULL",
                                                          "d.v = f.b OR f.a IS NULL", "f.a > 0 AND d.v < 0"};
constexpr std::array kSources{Source{"facts", "id,a,b", kFactPredicates},
                              Source{"empty_rows", "id,a,b", kFactPredicates},
                              Source{"facts f LEFT JOIN dim d ON f.b=d.k", "f.id,f.a,d.v", kJoinPredicates}};

/// Order by the projected fact identity; duplicates remain visible in the bag comparison.
void order_by_identity(Bag& rows) {
    std::ranges::sort(rows, {}, &ObservedRow::identity);
}

Bag read_bag(const Database& database, const Source& source, std::string_view where = {}) {
    std::string query = "SELECT " + std::string(source.projection) + " FROM " + std::string(source.from);
    if (!where.empty()) {
        query += " WHERE ";
        query += where;
    }
    auto result = take(database.query(query), query);
    Bag rows;
    rows.reserve(result.rows.size());
    for (auto& row : result.rows) {
        require(!row.values.empty() && std::holds_alternative<std::int64_t>(row.values.front()), query);
        const auto identity = std::get<std::int64_t>(row.values.front());
        rows.push_back({identity, std::move(row.values)});
    }
    order_by_identity(rows);
    return rows;
}

/// Compare an optimized filtered count with a complete unfiltered truth projection.
void verify_truth_count(const Database& database, const Source& source, const std::string& predicate,
                        std::size_t expected_rows) {
    const auto from = " FROM " + std::string(source.from);
    const auto count_sql = "SELECT COUNT(*)" + from + " WHERE " + predicate;
    const auto count = take(database.query(count_sql), count_sql);
    require(count.rows.size() == 1 && count.rows.front().values.size() == 1, count_sql);
    const auto true_count = take(count.rows.front().get<std::int64_t>(0), count_sql).get();
    const auto case_sql = "SELECT CASE WHEN " + predicate + " THEN 1 ELSE 0 END" + from;
    const auto truth = take(database.query(case_sql), case_sql);
    require(truth.rows.size() == expected_rows, case_sql);
    std::int64_t total = 0;
    for (const auto& row : truth.rows) {
        require(row.values.size() == 1, case_sql);
        const auto value = take(row.get<std::int64_t>(0), case_sql).get();
        require(value == 0 || value == 1, case_sql);
        // The entire fact domain, and the unique dimension join, contain at most kRows rows.
        total += value;
    }
    require(total == true_count, "truth count differs: " + count_sql);
}

/// Check the true/false/unknown partitions and preserve full projected values.
std::array<Bag, kSources.size()> verify(const Database& database) {
    std::array<Bag, kSources.size()> baselines;
    for (std::size_t index = 0; index < kSources.size(); ++index) {
        const auto& source = kSources[index];
        auto& baseline = baselines[index];
        baseline = read_bag(database, source);
        const auto expected = index == 1 ? std::size_t{0} : static_cast<std::size_t>(kRows);
        require(baseline.size() == expected, source.from);
        for (const auto expression : source.predicates) {
            const auto predicate = '(' + std::string(expression) + ')';
            auto partition = read_bag(database, source, predicate);
            for (const auto& other : {"NOT " + predicate, predicate + " IS NULL"}) {
                auto rows = read_bag(database, source, other);
                partition.insert(partition.end(), std::make_move_iterator(rows.begin()),
                                 std::make_move_iterator(rows.end()));
            }
            order_by_identity(partition);
            require(partition == baseline,
                    "predicate partition differs: " + std::string(source.from) + " WHERE " + predicate);
            verify_truth_count(database, source, predicate, expected);
        }
    }
    return baselines;
}

} // namespace

int main() {
    try {
        const glifistore::test::ScratchDirectory scratch;
        const auto path = scratch.path() / "metamorphic.gsdb";
        const DatabaseOptions serial{.max_workers = 1};
        const DatabaseOptions parallel{.max_workers = 4};
        auto memory = take(Database::open(":memory:", serial), "open memory");
        populate(memory);
        const auto original = verify(memory);
        success(memory.consolidate(), "memory consolidation");
        require(verify(memory) == original, "memory consolidated bag differs");
        {
            auto durable = take(Database::open(path, parallel), "open V3");
            populate(durable);
            unary_sum_replay(durable);
            require(verify(durable) == original, "V3 delta bag differs");
            success(durable.consolidate(), "V3 consolidation");
            require(verify(durable) == original, "V3 consolidated bag differs");
        }
        const auto reopened = take(Database::open(path, serial), "reopen V3");
        require(verify(reopened) == original, "reopened V3 bag differs");
        std::cout << "SQL metamorphic checks passed across five storage and execution phases\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "SQL metamorphic checks: " << error.what() << '\n';
        return 1;
    }
}
