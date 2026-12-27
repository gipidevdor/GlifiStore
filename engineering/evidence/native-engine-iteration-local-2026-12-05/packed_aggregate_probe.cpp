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

enum class Filter { signed_half, prefix, all_present, empty };

struct Fixture {
    std::string_view name;
    std::int64_t rows;
    std::size_t width;
    Filter filter = Filter::signed_half;
    bool nullable = false;
    bool fragmented = false;
};

constexpr std::array fixtures{
    Fixture{"wide", 32'768, 30},
    Fixture{"prefix", 32'768, 30, Filter::prefix},
    Fixture{"all", 32'768, 30, Filter::all_present},
    Fixture{"empty", 32'768, 30, Filter::empty},
    Fixture{"small", 32, 3},
    Fixture{"boxed", 32'768, 30, Filter::signed_half, true},
    Fixture{"gaps", 32'768, 30, Filter::signed_half, false, true},
};
constexpr std::array<std::int64_t, 9> holes{15, 16, 63, 64, 127, 128, 1'023, 1'024, 32'760};
constexpr std::int64_t batch_size = 32;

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

[[nodiscard]] std::int64_t flag(std::int64_t row) noexcept {
    return (row * 5) % 13 - 6;
}

[[nodiscard]] std::int64_t amount(std::int64_t row) noexcept {
    return (row * 7) % 101 - 50;
}

/// Build the same deterministic table before measuring any query.
void load(Database& db, const Fixture& fixture) {
    std::string schema{"CREATE TABLE sample (id BIGINT PRIMARY KEY, flag BIGINT "
                       "NOT NULL, amount BIGINT"};
    if (!fixture.nullable) {
        schema += " NOT NULL";
    }
    std::string placeholder{"(?, ?, ?"};
    for (std::size_t column = 3; column < fixture.width; ++column) {
        schema += ", v" + std::to_string(column) + " BIGINT NOT NULL";
        placeholder += ", ?";
    }
    schema += ") STORAGE ROW";
    placeholder += ")";
    take(db.execute(schema));
    std::string insert = "INSERT INTO sample VALUES " + placeholder;
    for (auto position = std::int64_t{1}; position < batch_size; ++position) {
        insert += ", " + placeholder;
    }
    auto writer = take(db.begin_transaction());
    std::vector<Value> values(static_cast<std::size_t>(batch_size) * fixture.width);
    for (auto begin = std::int64_t{0}; begin < fixture.rows; begin += batch_size) {
        std::size_t destination = 0;
        for (auto row = begin; row < begin + batch_size; ++row) {
            values[destination++] = row;
            values[destination++] = flag(row);
            values[destination++] = amount(row);
            for (std::size_t column = 3; column < fixture.width; ++column) {
                values[destination++] = row + static_cast<std::int64_t>(column);
            }
        }
        const auto batch = take(writer.execute(insert, std::span<const Value>{values}));
        require(batch.affected_rows == batch_size, "fixture insertion returned an incomplete batch");
    }
    if (fixture.fragmented) {
        for (const auto row : holes) {
            require(take(writer.execute("DELETE FROM sample WHERE id = ?", row)).affected_rows == 1,
                    "fixture deletion missed its key");
        }
    }
    if (auto committed = writer.commit(); !committed) {
        throw std::runtime_error(committed.error().message);
    }
}

/// Compute the expected exact group from the generator and explicit deletion
/// list.
[[nodiscard]] std::vector<Value> expected_group(const Fixture& fixture) {
    std::int64_t sum = 0;
    std::int64_t count = 0;
    for (std::int64_t row = 0; row < fixture.rows; ++row) {
        if (fixture.fragmented && std::ranges::binary_search(holes, row)) {
            continue;
        }
        const bool kept = fixture.filter == Filter::all_present ||
                          (fixture.filter == Filter::prefix && row < fixture.rows * 3 / 4) ||
                          (fixture.filter == Filter::signed_half && flag(row) >= 0);
        if (kept) {
            sum += amount(row);
            ++count;
        }
    }
    return {count == 0 ? Value{} : Value{sum}, count};
}

void run(const Fixture& fixture) {
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    load(db, fixture);
    const auto expected = expected_group(fixture);
    constexpr std::string_view projection = "SELECT SUM(amount), COUNT(*) FROM sample WHERE ";
    const auto predicate = fixture.filter == Filter::signed_half ? "flag >= ?"
                           : fixture.filter == Filter::prefix    ? "id < ?"
                           : fixture.filter == Filter::empty     ? "flag > ?"
                                                                 : "flag IS NOT NULL";
    const auto bound = fixture.filter == Filter::prefix  ? fixture.rows * 3 / 4
                       : fixture.filter == Filter::empty ? std::numeric_limits<std::int64_t>::max()
                                                         : std::int64_t{0};
    const std::string sql = std::string(projection) + predicate;
    const std::array<Value, 1> parameter{bound};
    const auto values =
        fixture.filter == Filter::all_present ? std::span<const Value>{} : std::span<const Value>{parameter};
    const auto verify = [&](const QueryResult& result) {
        require(result.rows.size() == 1 && result.rows.front().values == expected,
                "filtered aggregate differs from its ordered independent result");
    };
    verify(take(db.query(sql, values)));
    verify(take(db.query(sql, values)));

    const auto before = take(platform::benchmark_resident_memory());
    std::array<std::int64_t, 11> nanoseconds{};
    for (auto& sample : nanoseconds) {
        const auto start = std::chrono::steady_clock::now();
        const auto result = take(db.query(sql, values));
        const auto stop = std::chrono::steady_clock::now();
        sample = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
        verify(result);
    }
    const auto after = take(platform::benchmark_resident_memory());
    std::cout << "{\"rows\":" << fixture.rows << ",\"columns\":" << fixture.width
              << ",\"filtered_count\":" << std::get<std::int64_t>(expected[1]) << ",\"sum\":";
    if (const auto* sum = std::get_if<std::int64_t>(&expected[0])) {
        std::cout << *sum;
    } else {
        std::cout << "null";
    }
    std::cout << ",\"rss_before\":" << before.current_bytes << ",\"rss_after\":" << after.current_bytes
              << ",\"peak_before\":" << before.peak_bytes << ",\"peak_after\":" << after.peak_bytes
              << ",\"samples_ns\":[";
    const char* delimiter = "";
    for (const auto sample : nanoseconds) {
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
