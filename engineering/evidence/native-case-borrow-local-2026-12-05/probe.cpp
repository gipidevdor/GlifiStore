// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause
#include "glifistore/database.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace glifistore;

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(std::string(result.error().message));
    }
    return std::move(*result);
}

/// Construct the stable row input outside the timed queries.
Database prepare(std::size_t rows) {
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    static_cast<void>(take(database.execute("CREATE TABLE fixture (id BIGINT, label TEXT)")));
    const std::string label(256, 'z');
    for (std::size_t start = 0; start < rows; start += 128) {
        std::string sql = "INSERT INTO fixture VALUES ";
        std::vector<Value> values;
        for (auto position = start; position < rows && position < start + 128; ++position) {
            sql += position == start ? "(?, ?)" : ", (?, ?)";
            values.emplace_back(static_cast<std::int64_t>(position));
            values.emplace_back(label);
        }
        static_cast<void>(take(database.execute(sql, std::span<const Value>(values))));
    }
    return database;
}

/// Time an admitted query and verify its single returned cell outside the clock.
std::int64_t observe(Database& database, std::string_view sql, std::span<const Value> parameters,
                     const Value& expected) {
    const auto start = std::chrono::steady_clock::now();
    const auto result = database.query(sql, parameters);
    const auto end = std::chrono::steady_clock::now();
    if (!result || result->rows.size() != 1 || result->rows.front().values.size() != 1 ||
        result->rows.front().values.front() != expected) {
        throw std::runtime_error(result ? "unexpected result cell" : std::string(result.error().message));
    }
    return std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
}
} // namespace

int main() {
    using namespace glifistore;
    const std::array<Value, 2> parameter{std::string(64 * 1024, 'x'), std::string(64 * 1024, 'y')};
    const auto first = std::span<const Value>(parameter).first(1);
    auto small = prepare(8);
    auto large = prepare(20'000);

    struct Workload {
        std::string_view name;
        std::string_view sql;
        std::span<const Value> parameters;
        bool small;
        Value expected;
        std::size_t repeats;
    };

    constexpr std::string_view parameter_case =
        "SELECT COUNT(*) FROM fixture WHERE (CASE WHEN TRUE THEN ? END) IS NOT NULL";
    const std::array workloads{
        Workload{"case_parameter_8", parameter_case, first, true, std::int64_t{8}, 256},
        Workload{"case_parameter_20000", parameter_case, first, false, std::int64_t{20'000}, 8},
        Workload{"nested_case_parameter_20000",
                 "SELECT COUNT(*) FROM fixture WHERE "
                 "(CASE WHEN TRUE THEN CASE id WHEN 1 THEN ? ELSE ? END END) IS NOT NULL",
                 parameter, false, std::int64_t{20'000}, 8},
        Workload{"case_column_20000",
                 "SELECT COUNT(CASE WHEN TRUE THEN label END) FROM fixture",
                 {},
                 false,
                 std::int64_t{20'000},
                 8},
        Workload{"computed_case_20000",
                 "SELECT COUNT(*) FROM fixture WHERE (CASE WHEN TRUE THEN id + 1 ELSE 1 / 0 END) > id",
                 {},
                 false,
                 std::int64_t{20'000},
                 8},
        Workload{"plain_expression_20000",
                 "SELECT COUNT(*) FROM fixture WHERE id + 1 > id",
                 {},
                 false,
                 std::int64_t{20'000},
                 8},
        Workload{"owning_case_1", "SELECT CASE WHEN TRUE THEN ? END FROM fixture FETCH FIRST ROW ONLY", first,
                 false, parameter[0], 256},
    };
    for (const auto& workload : workloads) {
        auto& database = workload.small ? small : large;
        for (std::size_t warmup = 0; warmup < 2; ++warmup) {
            static_cast<void>(observe(database, workload.sql, workload.parameters, workload.expected));
        }
        std::cout << workload.name;
        for (std::size_t sample = 0; sample < workload.repeats; ++sample) {
            std::cout << '\t' << observe(database, workload.sql, workload.parameters, workload.expected);
        }
        std::cout << '\n';
    }
}
