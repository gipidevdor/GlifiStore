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
#include <map>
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
    bool nullable = false;
    bool unique = false;
    bool fragmented = false;
    bool consolidate = false;
};

constexpr std::array fixtures{
    Fixture{"wide", 32'768, 30},
    Fixture{"wide_unique", 16'384, 30, false, true},
    Fixture{"narrow", 32'768, 2},
    Fixture{"small", 32, 2},
    Fixture{"boxed", 32'768, 30, true},
    Fixture{"gaps", 32'768, 30, false, false, true},
    Fixture{"consolidated", 32'768, 30, false, false, false, true},
};
constexpr std::array<std::int64_t, 9> holes{15, 16, 63, 64, 127, 128, 1'023, 1'024, 32'760};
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

void succeed(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

[[nodiscard]] std::int64_t group_value(const Fixture& fixture, std::int64_t ordinal) {
    if (fixture.unique) {
        return (ordinal * 8'191) % 65'537 - 32'768;
    }
    return (ordinal * 131) % 257 - 128;
}

/// Load the deterministic fixture without retaining query-only allocations across runs.
void load(Database& db, const Fixture& fixture) {
    std::string schema{"CREATE TABLE sample (id BIGINT PRIMARY KEY, bucket BIGINT"};
    if (!fixture.nullable) {
        schema += " NOT NULL";
    }
    std::string placeholders{"(?, ?"};
    for (std::size_t column = 2; column < fixture.width; ++column) {
        schema += ", v" + std::to_string(column) + " BIGINT NOT NULL";
        placeholders += ", ?";
    }
    schema += fixture.consolidate ? ") STORAGE HYBRID" : ") STORAGE ROW";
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
            values[out++] = row;
            values[out++] = group_value(fixture, row);
            for (std::size_t column = 2; column < fixture.width; ++column) {
                values[out++] = row + static_cast<std::int64_t>(column);
            }
        }
        require(take(writer.execute(insert, std::span<const Value>{values})).affected_rows == batch_rows,
                "insert did not fill the batch");
    }
    if (fixture.fragmented) {
        for (const auto row : holes) {
            const std::array<Value, 1> parameter{row};
            require(take(writer.execute("DELETE FROM sample WHERE id = ?", std::span<const Value>{parameter}))
                            .affected_rows == 1,
                    "delete did not create its expected gap");
        }
    }
    succeed(writer.commit());
    if (fixture.consolidate) {
        succeed(db.consolidate());
    }
}

/// Independently count the generated group keys and exclude the exact deleted ordinals.
[[nodiscard]] std::map<std::int64_t, std::int64_t> expected_groups(const Fixture& fixture) {
    std::map<std::int64_t, std::int64_t> expected;
    for (auto row = std::int64_t{0}; row < fixture.rows; ++row) {
        if (!fixture.fragmented || !std::ranges::binary_search(holes, row)) {
            ++expected[group_value(fixture, row)];
        }
    }
    return expected;
}

/// Compare every projected value and output order, then fingerprint the signed cell bits.
[[nodiscard]] std::uint64_t check(const QueryResult& result,
                                  const std::map<std::int64_t, std::int64_t>& expected) {
    auto digest = std::uint64_t{0xcbf29ce484222325};
    constexpr auto prime = std::uint64_t{0x100000001b3};
    require(result.columns.size() == 2 && result.rows.size() == expected.size(),
            "group result dimensions differ");
    auto row = result.rows.begin();
    for (const auto& [key, count] : expected) {
        require(row->values.size() == 2 && std::get<std::int64_t>(row->values[0]) == key &&
                    std::get<std::int64_t>(row->values[1]) == count,
                "group key, count or output order differs");
        digest = (digest ^ static_cast<std::uint64_t>(key)) * prime;
        digest = (digest ^ static_cast<std::uint64_t>(count)) * prime;
        ++row;
    }
    return digest;
}

void run(const Fixture& fixture) {
    constexpr std::string_view query = "SELECT bucket, COUNT(*) FROM sample GROUP BY bucket ORDER BY bucket";
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    load(db, fixture);
    const auto expected = expected_groups(fixture);
    const auto digest = check(take(db.query(query)), expected);
    require(digest == check(take(db.query(query)), expected), "warmup digest differs");

    const auto before = take(platform::benchmark_resident_memory());
    std::array<std::int64_t, samples> timing{};
    for (auto& sample : timing) {
        const auto started = std::chrono::steady_clock::now();
        auto result = take(db.query(query));
        sample =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - started)
                .count();
        require(digest == check(result, expected), "timed sample digest differs");
    }
    const auto after = take(platform::benchmark_resident_memory());
    std::cout << "{\"rows\":" << fixture.rows << ",\"columns\":" << fixture.width
              << ",\"groups\":" << expected.size() << ",\"digest\":" << digest
              << ",\"rss_before\":" << before.current_bytes << ",\"rss_after\":" << after.current_bytes
              << ",\"peak_before\":" << before.peak_bytes << ",\"peak_after\":" << after.peak_bytes
              << ",\"samples_ns\":[";
    const char* delimiter = "";
    for (const auto time : timing) {
        std::cout << delimiter << time;
        delimiter = ",";
    }
    std::cout << "]}\n";
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 2, "expected one workload name");
    const auto fixture = std::ranges::find(fixtures, std::string_view{argv[1]}, &Fixture::name);
    require(fixture != fixtures.end(), "unknown fixture");
    run(*fixture);
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
