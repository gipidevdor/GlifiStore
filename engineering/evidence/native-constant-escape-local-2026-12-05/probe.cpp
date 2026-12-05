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
#include <vector>

namespace {
using namespace glifistore;

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(std::string(result.error().message));
    }
    return std::move(*result);
}

/// Fill matched and rejected rows outside the timed queries.
Database prepare(std::size_t rows) {
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    static_cast<void>(take(database.execute("CREATE TABLE fixture (label TEXT, quote TEXT)")));
    for (std::size_t start = 0; start < rows; start += 128) {
        std::string sql = "INSERT INTO fixture VALUES ";
        std::vector<Value> values;
        for (auto position = start; position < rows && position < start + 128; ++position) {
            sql += position == start ? "(?, 'é')" : ", (?, 'é')";
            values.emplace_back(position % 2 == 0 ? "a_b" : "a|b");
        }
        static_cast<void>(take(database.execute(sql, std::span<const Value>(values))));
    }
    return database;
}

/// Time an admitted query and check its result after the clock stops.
std::int64_t observe(Database& database, std::string_view sql, std::span<const Value> parameters,
                     std::int64_t expected) {
    const auto start = std::chrono::steady_clock::now();
    const auto result = database.query(sql, parameters);
    const auto end = std::chrono::steady_clock::now();
    if (!result || result->rows.size() != 1 || result->rows.front().values != std::vector<Value>{expected}) {
        throw std::runtime_error(result ? "unexpected count" : std::string(result.error().message));
    }
    return std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
}
} // namespace

int main() {
    std::string similar = "(aé_b";
    std::string unescaped = "(a_b";
    for (std::size_t position = 0; position < 47; ++position) {
        similar += "|q";
        unescaped += "|q";
    }
    similar += ")";
    unescaped += ")";
    const std::array<Value, 2> like_args{std::string("aé_b"), std::string("é")};
    const std::array<Value, 2> similar_args{similar, std::string("é")};
    const std::array<Value, 1> unescaped_args{unescaped};
    auto small = prepare(8);
    auto large = prepare(20'000);

    struct Workload {
        std::string_view name;
        std::string_view sql;
        std::span<const Value> parameters;
        bool small;
        std::int64_t expected;
        std::size_t repeats;
    };

    constexpr std::string_view like = "SELECT COUNT(*) FROM fixture WHERE label LIKE ? ESCAPE ?";
    constexpr std::string_view similar_sql = "SELECT COUNT(*) FROM fixture WHERE label SIMILAR TO ? ESCAPE ?";
    const std::array workloads{
        Workload{"like_escape_8", like, like_args, true, 4, 512},
        Workload{"similar_escape_8", similar_sql, similar_args, true, 4, 512},
        Workload{"like_escape_20000", like, like_args, false, 10'000, 12},
        Workload{"similar_escape_20000", similar_sql, similar_args, false, 10'000, 12},
        Workload{"similar_unescaped_20000", "SELECT COUNT(*) FROM fixture WHERE label SIMILAR TO ?",
                 unescaped_args, false, 20'000, 12},
        Workload{"similar_dynamic_escape_20000",
                 "SELECT COUNT(*) FROM fixture WHERE label SIMILAR TO ? ESCAPE quote",
                 std::span<const Value>(similar_args).first(1), false, 10'000, 12},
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
