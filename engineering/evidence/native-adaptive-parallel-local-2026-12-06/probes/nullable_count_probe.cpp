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
    std::size_t rows;
    std::size_t workers;
    bool mixed = false;
    bool same_column = false;
    bool expression = false;
};

constexpr std::array fixtures{
    Fixture{"serial", 131'072, 1},
    Fixture{"parallel", 131'072, 4},
    Fixture{"mixed", 131'072, 4, true},
    Fixture{"same_column", 131'072, 4, false, true},
    Fixture{"small", 64, 4},
    Fixture{"expression", 131'072, 4, false, false, true},
};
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

void succeed(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

[[nodiscard]] std::int64_t key(std::size_t row) {
    return static_cast<std::int64_t>(row % 257) - 128;
}

/// Load immutable slices without including fixture preparation in query timing.
void load(Database& db, std::size_t begin, std::size_t end) {
    const auto batch = std::min(end - begin, std::size_t{1'024});
    require((end - begin) % batch == 0, "invalid fixture batch extent");
    std::string insert = "INSERT INTO counted VALUES (?, ?)";
    for (std::size_t row = 1; row < batch; ++row) {
        insert += ", (?, ?)";
    }
    auto writer = take(db.begin_transaction());
    std::vector<Value> values(batch * 2);
    for (auto first = begin; first < end; first += batch) {
        std::size_t out = 0;
        for (auto row = first; row < first + batch; ++row) {
            values[out++] = row % 13 == 0 ? Value{} : Value{key(row)};
            values[out++] = row % 5 == 0 ? Value{} : Value{std::string{"present"}};
        }
        require(take(writer.execute(insert, std::span<const Value>{values})).affected_rows == batch,
                "insert did not fill its fixture batch");
    }
    succeed(writer.commit());
}

/// Verify each timed result's metadata and exact non-NULL cardinality.
void check(const QueryResult& result, std::int64_t expected) {
    require(result.columns == std::vector<std::string>{"hits"} && result.rows.size() == 1 &&
                result.rows.front().values == std::vector<Value>{expected},
            "filtered COUNT result differs");
}

void run(const Fixture& fixture) {
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = fixture.workers}));
    take(db.execute("CREATE TABLE counted (n BIGINT, label TEXT) STORAGE HYBRID"));
    auto start = std::size_t{0};
    if (fixture.mixed) {
        start = fixture.rows / 2;
        load(db, 0, start);
        succeed(db.consolidate());
    }
    load(db, start, fixture.rows);
    const auto expected = [&] {
        std::int64_t count = 0;
        for (std::size_t row = 0; row < fixture.rows; ++row) {
            count += row % 13 != 0 && key(row) >= -100 && (fixture.same_column || row % 5 != 0);
        }
        return count;
    }();
    const std::string_view sql = fixture.same_column ? "SELECT COUNT(n) AS hits FROM counted WHERE n >= ?"
                                 : fixture.expression
                                     ? "SELECT COUNT(label) + 0 AS hits FROM counted WHERE n >= ?"
                                     : "SELECT COUNT(label) AS hits FROM counted WHERE n >= ?";
    const std::array<Value, 1> parameters{std::int64_t{-100}};
    const auto before = take(platform::benchmark_resident_memory());
    const auto started = std::chrono::steady_clock::now();
    const auto first = take(db.query(sql, parameters));
    const auto first_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - started)
            .count();
    const auto first_memory = take(platform::benchmark_resident_memory());
    check(first, expected);
    std::array<std::int64_t, samples> timing{};
    for (auto& sample : timing) {
        const auto sample_started = std::chrono::steady_clock::now();
        auto result = take(db.query(sql, parameters));
        sample = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() -
                                                                      sample_started)
                     .count();
        check(result, expected);
    }
    const auto after = take(platform::benchmark_resident_memory());
    std::cout << "{\"rows\":" << fixture.rows << ",\"columns\":2,\"workers\":" << fixture.workers
              << ",\"count\":" << expected << ",\"first_ns\":" << first_ns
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
    require(argc == 2, "expected a workload name");
    const auto fixture = std::ranges::find(fixtures, std::string_view{argv[1]}, &Fixture::name);
    require(fixture != fixtures.end(), "unknown fixture");
    run(*fixture);
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
