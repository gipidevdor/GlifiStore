// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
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
#include <variant>
#include <vector>

namespace {
using namespace glifistore;

struct Fixture {
    std::string_view name;
    std::int64_t rows;
    std::size_t width;
    std::int64_t lower = 0;
    bool file = true;
    bool expression = false;
    bool dense = false;
};

constexpr std::array fixtures{
    Fixture{"wide_file", 32'992, 30},
    Fixture{"wide_sparse", 32'992, 30, 450},
    Fixture{"dense_file", 32'992, 30, 0, true, false, true},
    Fixture{"dense_full", 32'992, 30, -500, true, false, true},
    Fixture{"wide_memory", 32'992, 30, 0, false},
    Fixture{"small", 32, 2, -490, false},
    Fixture{"expression", 32'992, 30, 0, false, true},
};
constexpr std::int64_t batch_rows = 32;
constexpr std::size_t samples = 11;

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

[[nodiscard]] std::int64_t cell(std::int64_t row, std::size_t column) {
    switch (column) {
    case 0:
        return row;
    case 1:
        return row % 997 - 498;
    case 2:
        return row % 8;
    default:
        const auto ordinal = static_cast<std::int64_t>(column);
        return (row * (ordinal + 3) + ordinal * 17) % 8191 - 4095;
    }
}

/// Load the packed fixture in fixed batches before the first timed query.
void load(Database& db, const Fixture& fixture) {
    std::string schema{"CREATE TABLE sample (id BIGINT PRIMARY KEY"};
    std::string placeholders{"(?"};
    for (std::size_t column = 1; column < fixture.width; ++column) {
        schema += ", v" + std::to_string(column) + " BIGINT NOT NULL";
        placeholders += ", ?";
    }
    schema += fixture.dense ? ") STORAGE HYBRID" : ") STORAGE ROW";
    placeholders += ")";
    take(db.execute(schema));
    std::string insert = "INSERT INTO sample VALUES " + placeholders;
    for (auto position = std::int64_t{1}; position < batch_rows; ++position) {
        insert += ", " + placeholders;
    }
    auto writer = take(db.begin_transaction());
    std::vector<Value> values(static_cast<std::size_t>(batch_rows) * fixture.width);
    for (auto begin = std::int64_t{0}; begin < fixture.rows; begin += batch_rows) {
        std::size_t out = 0;
        for (auto row = begin; row < begin + batch_rows; ++row) {
            for (std::size_t column = 0; column < fixture.width; ++column) {
                values[out++] = cell(row, column);
            }
        }
        require(take(writer.execute(insert, std::span<const Value>{values})).affected_rows == batch_rows,
                "insert did not fill the batch");
    }
    if (const auto commit = writer.commit(); !commit) {
        throw std::runtime_error(commit.error().message);
    }
}

/// Check the actual result shape, label, and exact signed total.
[[nodiscard]] std::int64_t check(const QueryResult& result) {
    require(result.columns == std::vector<std::string>{"total"} && result.rows.size() == 1 &&
                result.rows.front().values.size() == 1,
            "filtered sum result dimensions differ");
    const auto* sum = std::get_if<std::int64_t>(&result.rows.front().values.front());
    require(sum != nullptr, "expected a nonempty BIGINT sum");
    return *sum;
}

void run(const Fixture& fixture, std::string_view path) {
    const std::string_view sql = fixture.expression ? "SELECT SUM(v1) + 0 AS total FROM sample WHERE v1 >= ?"
                                                    : "SELECT SUM(v1) AS total FROM sample WHERE v1 >= ?";
    auto db = take(Database::open(fixture.file ? path : ":memory:", DatabaseOptions{.max_workers = 1}));
    load(db, fixture);
    if (fixture.dense) {
        if (const auto consolidated = db.consolidate(); !consolidated) {
            throw std::runtime_error(consolidated.error().message);
        }
    }
    const std::array<Value, 1> parameters{fixture.lower};
    const auto verify = [&]() {
        std::int64_t total = 0;
        for (auto row = std::int64_t{0}; row < fixture.rows; ++row) {
            const auto value = cell(row, 1);
            if (value >= fixture.lower) {
                total += value;
            }
        }
        return total;
    };
    const auto expected = verify();
    const auto before = take(platform::benchmark_resident_memory());
    const auto started = std::chrono::steady_clock::now();
    const auto first = take(db.query(sql, parameters));
    const auto first_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - started)
            .count();
    const auto first_memory = take(platform::benchmark_resident_memory());
    require(check(first) == expected, "first filtered sum differs");
    std::array<std::int64_t, samples> timing{};
    for (auto& sample : timing) {
        const auto sample_started = std::chrono::steady_clock::now();
        auto result = take(db.query(sql, parameters));
        sample = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() -
                                                                      sample_started)
                     .count();
        require(check(result) == expected, "repeated filtered sum differs");
    }
    const auto after = take(platform::benchmark_resident_memory());
    std::cout << "{\"rows\":" << fixture.rows << ",\"columns\":" << fixture.width
              << ",\"lower\":" << fixture.lower << ",\"sum\":" << expected << ",\"first_ns\":" << first_ns
              << ",\"rss_first\":" << first_memory.current_bytes
              << ",\"peak_first\":" << first_memory.peak_bytes << ",\"rss_before\":" << before.current_bytes
              << ",\"rss_after\":" << after.current_bytes << ",\"peak_before\":" << before.peak_bytes
              << ",\"peak_after\":" << after.peak_bytes << ",\"samples_ns\":[";
    const char* delimiter = "";
    for (const auto time : timing) {
        std::cout << delimiter << time;
        delimiter = ",";
    }
    std::cout << "]}\n";
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 3, "expected a workload name and scratch path");
    const auto fixture = std::ranges::find(fixtures, std::string_view{argv[1]}, &Fixture::name);
    require(fixture != fixtures.end(), "unknown fixture");
    run(*fixture, argv[2]);
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
