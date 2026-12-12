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
#include <vector>

namespace {
using namespace glifistore;

enum class Join { inner, cross, left, condition };

struct Fixture {
    std::string_view name;
    std::int64_t left_rows;
    std::int64_t right_rows;
    Join join = Join::inner;
    bool nullable = false;
    bool consolidated = false;
    bool expression = false;
};

constexpr std::array fixtures{
    Fixture{"wide", 99'840, 99'840},
    Fixture{"cross", 288, 320, Join::cross},
    Fixture{"base", 32'768, 32'768, Join::inner, false, true},
    Fixture{"small", 32, 32},
    Fixture{"nullable", 99'840, 99'840, Join::inner, true},
    Fixture{"outer", 99'840, 99'712, Join::left},
    Fixture{"empty", 99'840, 0, Join::cross},
    Fixture{"condition", 288, 288, Join::condition},
    Fixture{"expression", 32'768, 32'768, Join::inner, false, false, true},
};
constexpr std::int64_t batch_size = 32;
constexpr std::size_t width = 5;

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

[[nodiscard]] std::int64_t metric(std::int64_t row, bool right) noexcept {
    return (row * 17 + (right ? 7 : 0)) % 197 - 98;
}

/// Construct each deterministic operand outside the measured query.
void load(Database& db, std::int64_t rows, bool right, bool nullable) {
    const std::string table{right ? "rhs" : "lhs"};
    take(db.execute("CREATE TABLE " + table +
                    " (id BIGINT PRIMARY KEY, metric BIGINT NOT NULL, x BIGINT NOT NULL, "
                    "y BIGINT NOT NULL, z BIGINT" +
                    (nullable ? ")" : " NOT NULL)")));
    std::string insert = "INSERT INTO " + table + " VALUES (?, ?, ?, ?, ?)";
    for (std::int64_t position = 1; position < batch_size; ++position) {
        insert += ", (?, ?, ?, ?, ?)";
    }
    auto writer = take(db.begin_transaction());
    std::vector<Value> values(static_cast<std::size_t>(batch_size) * width);
    require(rows % batch_size == 0, "fixture omits a partial insert batch");
    for (std::int64_t begin = 0; begin < rows; begin += batch_size) {
        std::size_t position = 0;
        for (auto row = begin; row < begin + batch_size; ++row) {
            values[position++] = row;
            values[position++] = metric(row, right);
            values[position++] = row + 7;
            values[position++] = row - 5;
            values[position++] = nullable && row % 7 == 0 ? Value{} : Value{-row};
        }
        require(take(writer.execute(insert, std::span<const Value>{values})).affected_rows == batch_size,
                "fixture insertion returned an incomplete batch");
    }
    if (auto committed = writer.commit(); !committed) {
        throw std::runtime_error(committed.error().message);
    }
}

/// Derive cardinality independently from the unique aligned IDs and deterministic metric.
[[nodiscard]] std::int64_t oracle(const Fixture& fixture) {
    if (fixture.join == Join::cross) {
        return fixture.left_rows * fixture.right_rows;
    }
    if (fixture.join == Join::left) {
        return fixture.left_rows;
    }
    const auto matches = std::min(fixture.left_rows, fixture.right_rows);
    if (fixture.join == Join::condition) {
        std::int64_t result = 0;
        for (std::int64_t row = 0; row < matches; ++row) {
            result += metric(row, true) >= -9;
        }
        return result;
    }
    return matches;
}

void run(const Fixture& fixture) {
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    load(db, fixture.left_rows, false, false);
    load(db, fixture.right_rows, true, fixture.nullable);
    if (fixture.consolidated) {
        if (auto result = db.consolidate(); !result) {
            throw std::runtime_error(result.error().message);
        }
    }

    const auto suffix = fixture.join == Join::cross       ? " CROSS JOIN rhs b"
                        : fixture.join == Join::left      ? " LEFT JOIN rhs b ON a.id=b.id"
                        : fixture.join == Join::condition ? " JOIN rhs b ON a.id=b.id AND b.metric >= -9"
                                                          : " JOIN rhs b ON a.id=b.id";
    const auto projection =
        fixture.expression ? "SELECT COUNT(*) + 0 FROM lhs a" : "SELECT COUNT(*) FROM lhs a";
    const auto sql = std::string{projection} + suffix;
    const auto expected = oracle(fixture);
    const std::vector<Value> values{expected};
    const auto verify = [&](const QueryResult& result) {
        require(result.rows.size() == 1 && result.rows.front().values == values,
                "JOIN result differs from the independent aggregate oracle");
    };
    const auto before = take(platform::benchmark_resident_memory());
    verify(take(db.query(sql)));
    verify(take(db.query(sql)));
    std::array<std::int64_t, 9> timings{};
    for (auto& sample : timings) {
        const auto started = std::chrono::steady_clock::now();
        auto result = take(db.query(sql));
        sample =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - started)
                .count();
        verify(result);
    }
    const auto after = take(platform::benchmark_resident_memory());
    std::cout << "{\"left_rows\":" << fixture.left_rows << ",\"right_rows\":" << fixture.right_rows
              << ",\"joined_rows\":" << expected << ",\"slots\":" << 2 * width
              << ",\"rss_before\":" << before.current_bytes << ",\"rss_after\":" << after.current_bytes
              << ",\"peak_before\":" << before.peak_bytes << ",\"peak_after\":" << after.peak_bytes
              << ",\"samples_ns\":[";
    const char* delimiter = "";
    for (const auto sample : timings) {
        std::cout << delimiter << sample;
        delimiter = ",";
    }
    std::cout << "]}\n";
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) {
        return 2;
    }
    const auto fixture = std::ranges::find(fixtures, std::string_view{argv[1]}, &Fixture::name);
    if (fixture == fixtures.end()) {
        return 2;
    }
    run(*fixture);
    return 0;
} catch (const std::exception& exception) {

    std::cerr << exception.what() << '\n';
    return 1;
}
