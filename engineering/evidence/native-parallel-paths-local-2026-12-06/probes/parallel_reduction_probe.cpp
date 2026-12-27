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
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace glifistore;

enum class Shape { packed, dense, mixed, extreme };
enum class Operation { sum, filtered, minimum, maximum };

struct Fixture {
    std::string_view name;
    std::size_t rows;
    std::size_t workers;
    Shape shape;
    Operation operation;
};

constexpr std::array kFixtures{
    Fixture{"small-filter", 64, 4, Shape::packed, Operation::filtered},
    Fixture{"boundary-filter", 32'768, 4, Shape::packed, Operation::filtered},
    Fixture{"packed-filter", 131'072, 4, Shape::packed, Operation::filtered},
    Fixture{"packed-filter-serial", 131'072, 1, Shape::packed, Operation::filtered},
    Fixture{"packed-sum", 131'072, 4, Shape::packed, Operation::sum},
    Fixture{"dense-filter", 131'072, 4, Shape::dense, Operation::filtered},
    Fixture{"mixed-sum", 131'072, 4, Shape::mixed, Operation::sum},
    Fixture{"mixed-min", 131'072, 4, Shape::mixed, Operation::minimum},
    Fixture{"packed-max", 131'072, 4, Shape::packed, Operation::maximum},
    Fixture{"prefix-replay", 131'072, 4, Shape::extreme, Operation::filtered},
};
constexpr std::size_t kSamples = 11;

void require(bool condition, std::string_view diagnostic) {
    if (!condition) {
        throw std::runtime_error(std::string(diagnostic));
    }
}

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void succeed(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

std::int64_t key(std::size_t row) {
    return static_cast<std::int64_t>(row % 257) - 128;
}

std::int64_t operand(std::size_t row, Shape shape) {
    constexpr auto edge = std::numeric_limits<std::int64_t>::max() / 2;
    if (shape == Shape::extreme && row < 2) {
        return row == 0 ? edge : -edge;
    }
    return static_cast<std::int64_t>(row % 31) - 11;
}

/// Populate the matched layout outside the timed queries.
void load(Database& db, const Fixture& fixture, std::size_t begin, std::size_t end) {
    const auto batch = std::min(end - begin, std::size_t{1'024});
    require(batch != 0 && (end - begin) % batch == 0, "invalid fixture extent");
    std::string insert = "INSERT INTO reductions VALUES (?, ?)";
    for (std::size_t row = 1; row < batch; ++row) {
        insert += ", (?, ?)";
    }
    auto writer = take(db.begin_transaction());
    std::vector<Value> values(batch * 2);
    for (auto first = begin; first < end; first += batch) {
        std::size_t out = 0;
        for (auto row = first; row < first + batch; ++row) {
            values[out++] = key(row);
            values[out++] =
                fixture.shape == Shape::mixed && row % 5 == 0 ? Value{} : Value{operand(row, fixture.shape)};
        }
        require(take(writer.execute(insert, std::span<const Value>{values})).affected_rows == batch,
                "incomplete fixture insert");
    }
    succeed(writer.commit());
}

std::string_view sql(Operation operation) {
    switch (operation) {
    case Operation::sum:
        return "SELECT SUM(n) AS v FROM reductions";
    case Operation::filtered:
        return "SELECT SUM(n) AS v FROM reductions WHERE k < 64";
    case Operation::minimum:
        return "SELECT MIN(n) AS v FROM reductions";
    case Operation::maximum:
        return "SELECT MAX(n) AS v FROM reductions";
    }
    std::unreachable();
}

/// Check the exact aggregate after each timing observation.
void check(const QueryResult& result, std::int64_t expected) {
    require(result.columns == std::vector<std::string>{"v"} && result.rows.size() == 1 &&
                result.rows.front().values == std::vector<Value>{expected},
            "exact direct aggregate differs");
}

void run(const Fixture& fixture) {
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = fixture.workers}));
    take(db.execute(fixture.shape == Shape::mixed ? "CREATE TABLE reductions (k BIGINT NOT NULL, n BIGINT) "
                                                    "STORAGE HYBRID"
                                                  : "CREATE TABLE reductions (k BIGINT NOT NULL, n BIGINT "
                                                    "NOT NULL) STORAGE HYBRID"));
    if (fixture.shape == Shape::mixed) {
        load(db, fixture, 0, fixture.rows / 2);
        succeed(db.consolidate());
        load(db, fixture, fixture.rows / 2, fixture.rows);
    } else {
        load(db, fixture, 0, fixture.rows);
        if (fixture.shape == Shape::dense) {
            succeed(db.consolidate());
        }
    }
    std::int64_t expected = 0;
    if (fixture.operation == Operation::minimum) {
        expected = 19;
    } else if (fixture.operation == Operation::maximum) {
        expected = -11;
    }
    for (std::size_t row = 0; row < fixture.rows; ++row) {
        if ((fixture.operation == Operation::filtered && key(row) >= 64) ||
            (fixture.shape == Shape::mixed && row % 5 == 0)) {
            continue;
        }
        const auto value = operand(row, fixture.shape);
        if (fixture.operation == Operation::minimum) {
            expected = std::min(expected, value);
        } else if (fixture.operation == Operation::maximum) {
            expected = std::max(expected, value);
        } else {
            expected += value;
        }
    }
    const auto query = sql(fixture.operation);
    const auto before = take(platform::benchmark_resident_memory());
    const auto measure = [&] {
        const auto start = std::chrono::steady_clock::now();
        const auto result = take(db.query(query));
        const auto time =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start)
                .count();
        check(result, expected);
        return time;
    };
    const auto first = measure();
    const auto first_memory = take(platform::benchmark_resident_memory());
    std::array<std::int64_t, kSamples> timing{};
    std::ranges::generate(timing, measure);
    const auto after = take(platform::benchmark_resident_memory());
    std::cout << "{\"rows\":" << fixture.rows << ",\"columns\":2,\"workers\":" << fixture.workers
              << ",\"result\":" << expected << ",\"first_ns\":" << first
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
    const auto fixture = std::ranges::find(kFixtures, std::string_view{argv[1]}, &Fixture::name);
    require(fixture != kFixtures.end(), "unknown fixture");
    run(*fixture);
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
