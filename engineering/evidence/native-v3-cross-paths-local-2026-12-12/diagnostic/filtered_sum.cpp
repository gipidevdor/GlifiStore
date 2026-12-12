// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::Database;
using glifistore::DatabaseOptions;
using glifistore::Result;
using glifistore::Value;

constexpr std::int64_t kWidth = 30;
constexpr std::int64_t kBatch = 32;
constexpr std::size_t kWarmSamples = 40;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(result).value();
}

std::int64_t number(std::string_view text) {
    std::int64_t result = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size(), "invalid dimension");
    return result;
}

std::int64_t value(std::int64_t row, std::int64_t column) noexcept {
    if (column == 0) {
        return row;
    }
    if (column == 2) {
        return row % 8;
    }
    return (row * (column + 3) + column * 17) % 8191 - 4095;
}

void seed(Database& db, std::int64_t rows) {
    auto tx = take(db.begin_transaction());
    std::string schema = "CREATE TABLE sample (id BIGINT PRIMARY KEY NOT NULL";
    for (std::int64_t column = 1; column < kWidth; ++column) {
        schema += ",v" + std::to_string(column) + " BIGINT NOT NULL";
    }
    take(tx.execute(schema + ")"));
    std::string row = "(?";
    for (std::int64_t column = 1; column < kWidth; ++column) {
        row += ",?";
    }
    row += ')';
    std::string insert = "INSERT INTO sample VALUES " + row;
    for (std::int64_t index = 1; index < kBatch; ++index) {
        insert += ',' + row;
    }
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(kBatch * kWidth));
    for (std::int64_t first = 1; first <= rows; first += kBatch) {
        values.clear();
        for (auto id = first; id < first + kBatch; ++id) {
            for (std::int64_t column = 0; column < kWidth; ++column) {
                values.emplace_back(value(id, column));
            }
        }
        take(tx.execute(insert, std::span<const Value>{values}));
    }
    if (const auto status = tx.commit(); !status) {
        throw std::runtime_error(status.error().message);
    }
}

void sample(Database& db, std::string_view layout, std::int64_t rows, std::size_t workers) {
    std::int64_t expected = 0;
    for (std::int64_t id = 1; id <= rows; ++id) {
        expected += std::max<std::int64_t>(0, value(id, 1));
    }
    const auto query = [&] {
        constexpr std::string_view sql = "SELECT SUM(v1) FROM sample WHERE v1 >= ?";
        const std::array<Value, 1> parameters{std::int64_t{0}};
        const auto started = Clock::now();
        const auto actual = take(db.query(sql, parameters));
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
        require(actual.rows.size() == 1 && actual.rows.front().values.size() == 1 &&
                    actual.rows.front().values.front() == Value{expected},
                "filtered SUM differs from its independent oracle");
        return elapsed.count();
    };
    const auto first = query();
    for (std::size_t index = 0; index < 5; ++index) {
        static_cast<void>(query());
    }
    std::array<std::int64_t, kWarmSamples> warm;
    for (auto& time : warm) {
        time = query();
    }
    const auto peak = take(glifistore::platform::benchmark_resident_memory()).peak_bytes;
    std::cout << layout << ',' << rows << ',' << workers << ',' << first << ',' << peak;
    for (const auto time : warm) {
        std::cout << ',' << time;
    }
    std::cout << '\n';
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 3, "row count and worker cap required");
    const auto rows = number(argv[1]);
    const auto worker_limit = number(argv[2]);
    require((rows == 100000 || rows == 1000000) && (worker_limit == 0 || worker_limit == 1),
            "unknown fixture dimension");
    const auto workers = static_cast<std::size_t>(worker_limit);
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = workers}));
    seed(db, rows);
    sample(db, "delta", rows, workers);
    if (const auto status = db.consolidate(); !status) {
        throw std::runtime_error(status.error().message);
    }
    sample(db, "consolidated", rows, workers);
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
