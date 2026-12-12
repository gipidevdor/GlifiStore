// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#define main stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include "execution/ordered_sort_work.hpp"

#include <stdexcept>

namespace {

using glifistore::Row;

template <typename T> T checked(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void checked(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

constexpr std::size_t kWindow = 16;

std::vector<Row> expected_order(std::int64_t rows, std::int64_t first_id, std::int64_t maximum_value) {
    // Enumerate the highest scores and solve the arithmetic progression for
    // IDs with each score, independently of any comparison sort.
    std::vector<Row> result;
    result.reserve(kWindow);
    for (auto value = maximum_value; value >= -498 && result.size() < kWindow; --value) {
        const auto first_key = value == -498 ? 997 : value + 498;
        for (auto id = first_key; id <= rows && result.size() < kWindow; id += 997) {
            if (id >= first_id) {
                result.push_back({{Value{id}, Value{value}}});
            }
        }
    }
    return result;
}

std::uint64_t check_order(const QueryResult& result, std::span<const Row> expected, std::uint64_t digest) {
    require(result.columns.size() == 2 && result.columns[0] == "id" && result.columns[1] == "v" &&
                result.affected_rows == 0 && result.rows.size() == expected.size(),
            "top-16 shape or labels differ from oracle");
    for (std::size_t index = 0; index < result.rows.size(); ++index) {
        require(result.rows[index].values == expected[index].values, "top-16 row differs from oracle");
        for (const auto& cell : result.rows[index].values) {
            digest =
                (digest ^ static_cast<std::uint64_t>(std::get<std::int64_t>(cell))) * 1'099'511'628'211ULL;
        }
    }
    return digest;
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 3, "usage: filtered-order ROWS direct|literal|half|sparse|fallback");
    const auto rows = checked(number(argv[1]));
    require(rows == 32 || rows == 1'000 || rows == 100'000, "unsupported fixture size");
    const std::string_view mode = argv[2];
    std::string sql = "SELECT id AS id, value AS v FROM scan";
    std::vector<Value> parameters;
    std::int64_t first_id = 1;
    std::int64_t maximum_value = 498;
    if (mode == "literal") {
        sql += " WHERE TRUE";
    } else if (mode == "half") {
        maximum_value = 0;
        sql += " WHERE value <= ?";
        parameters.emplace_back(maximum_value);
    } else if (mode == "sparse") {
        first_id = static_cast<std::int64_t>(rows) - 31;
        sql += " WHERE id >= ?";
        parameters.emplace_back(first_id);
    } else if (mode == "fallback") {
        sql += " WHERE TRUE AND TRUE";
    } else {
        require(mode == "direct", "invalid control mode");
    }
    sql += " ORDER BY v DESC, id FETCH FIRST 16 ROWS ONLY";
    const auto query = [&](const Database& database) {
        return checked(database.query(sql, std::span<const Value>{parameters}));
    };
    auto db = checked(Database::open(":memory:", glifistore::DatabaseOptions{1}));
    static_cast<void>(checked(db.execute("CREATE TABLE scan (id BIGINT NOT NULL, value BIGINT NOT NULL)")));
    {
        auto inputs = batches(rows);
        for (auto& batch : inputs) {
            batch.sql.replace(sizeof("INSERT INTO ") - 1, sizeof("samples") - 1, "scan");
        }
        checked(insert_glifistore(db, inputs));
    }
    const auto expected = expected_order(static_cast<std::int64_t>(rows), first_id, maximum_value);
    require(expected.size() == kWindow, "incomplete top-16 oracle");
    static_cast<void>(check_order(query(db), expected, 0));
    const auto iterations = rows == 32 ? 2'048 : rows == 1'000 ? 256 : 16;
    std::int64_t duration = 0;
    std::uint64_t digest = 0xcbf2'9ce4'8422'2325ULL;
    for (int iteration = 0; iteration < iterations; ++iteration) {
        const auto start = Clock::now();
        auto result = query(db);
        duration += elapsed(start);
        digest = check_order(result, expected, digest);
    }
    std::cout << rows << ',' << mode << ',' << iterations << ',' << duration << ',' << digest << ','
              << (glifistore::platform::ascending_row_sort_work(0).has_value() ? "qualified" : "ordinary")
              << '\n';
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
