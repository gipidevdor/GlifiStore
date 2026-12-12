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
    bool unique = false;
    bool fallback = false;
    bool file = false;
    bool dense = false;
    bool fragmented = false;
    std::int64_t modulus = 257;
    std::int64_t separation = 1;
};

constexpr std::array fixtures{
    Fixture{"low_file", 32'992, 30, false, false, true, false, false, 8},
    Fixture{"low_dense", 32'992, 30, false, false, true, true, false, 8},
    Fixture{"collisions", 32'768, 30, false, false, false, false, false, 8, 16},
    Fixture{"gaps", 32'768, 30, false, false, false, false, true, 8},
    Fixture{"wide", 32'768, 30},
    Fixture{"unique_page", 100'000, 2, true},
    Fixture{"small", 32, 2},
    Fixture{"fallback", 32'768, 30, false, true, false, false, false, 8},
};
constexpr std::array<std::int64_t, 9> holes{15, 16, 63, 64, 127, 128, 1'023, 1'024, 32'760};
constexpr std::size_t page_size = 64;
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
        return (ordinal * 8'191) % 131'071 - 65'535;
    }
    return ((ordinal * 131) % fixture.modulus - fixture.modulus / 2) * fixture.separation;
}

/// Load the deterministic fixture without retaining query-only allocations
/// across runs.
void load(Database& db, const Fixture& fixture) {
    std::string schema{"CREATE TABLE sample (id BIGINT PRIMARY KEY, bucket BIGINT NOT NULL"};
    std::string placeholders{"(?, ?"};
    for (std::size_t column = 2; column < fixture.width; ++column) {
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
            require(take(writer.execute("DELETE FROM sample WHERE id = ?", parameter)).affected_rows == 1,
                    "delete did not create its expected gap");
        }
    }
    succeed(writer.commit());
    if (fixture.dense) {
        succeed(db.consolidate());
    }
}

// Unique keys map to the first 64 present signed values. The shared-key fixture
// has a small dense domain so the oracle needs no per-row allocation.
using Expected = std::vector<std::pair<std::int64_t, std::int64_t>>;

[[nodiscard]] Expected expected_groups(const Fixture& fixture) {
    if (fixture.unique) {
        std::array<bool, 131'071> present{};
        for (auto row = std::int64_t{0}; row < fixture.rows; ++row) {
            present[static_cast<std::size_t>(group_value(fixture, row) + 65'535)] = true;
        }
        Expected expected;
        for (std::size_t slot = 0; slot < present.size() && expected.size() < page_size; ++slot) {
            if (present[slot]) {
                expected.emplace_back(static_cast<std::int64_t>(slot) - 65'535, 1);
            }
        }
        return expected;
    }
    std::array<std::int64_t, 257> counts{};
    for (auto row = std::int64_t{0}; row < fixture.rows; ++row) {
        if (!fixture.fragmented || !std::ranges::binary_search(holes, row)) {
            const auto group = group_value(fixture, row) / fixture.separation + fixture.modulus / 2;
            ++counts[static_cast<std::size_t>(group)];
        }
    }
    Expected expected;
    for (std::size_t slot = 0; slot < counts.size(); ++slot) {
        if (counts[slot] != 0) {
            expected.emplace_back(
                (static_cast<std::int64_t>(slot) - fixture.modulus / 2) * fixture.separation, counts[slot]);
        }
    }
    return expected;
}

/// Compare every projected value and output order, then fingerprint the signed
/// cell bits.
[[nodiscard]] std::uint64_t check(const QueryResult& result, const Expected& expected) {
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

void run(const Fixture& fixture, std::string_view path) {
    const std::string_view query = fixture.unique     ? "SELECT bucket, COUNT(*) FROM sample GROUP BY bucket "
                                                        "FETCH FIRST 64 ROWS ONLY"
                                   : fixture.fallback ? "SELECT bucket, COUNT(*) + 0 FROM sample GROUP BY "
                                                        "bucket ORDER BY bucket"
                                                      : "SELECT bucket, COUNT(*) FROM sample GROUP BY "
                                                        "bucket ORDER BY bucket";
    auto db = take(Database::open(fixture.file ? path : ":memory:", DatabaseOptions{.max_workers = 1}));
    load(db, fixture);
    const auto expected = expected_groups(fixture);
    const auto before = take(platform::benchmark_resident_memory());
    const auto started = std::chrono::steady_clock::now();
    const auto first = take(db.query(query));
    const auto first_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - started)
            .count();
    const auto first_memory = take(platform::benchmark_resident_memory());
    const auto digest = check(first, expected);
    std::array<std::int64_t, samples> timing{};
    for (auto& sample : timing) {
        const auto sample_started = std::chrono::steady_clock::now();
        auto result = take(db.query(query));
        sample = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() -
                                                                      sample_started)
                     .count();
        require(digest == check(result, expected), "timed sample digest differs");
    }
    const auto after = take(platform::benchmark_resident_memory());
    std::cout << "{\"rows\":" << fixture.rows << ",\"columns\":" << fixture.width
              << ",\"output_rows\":" << expected.size() << ",\"digest\":" << digest
              << ",\"first_ns\":" << first_ns << ",\"rss_first\":" << first_memory.current_bytes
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
    require(argc == 3, "expected one workload name and scratch path");
    const auto fixture = std::ranges::find(fixtures, std::string_view{argv[1]}, &Fixture::name);
    require(fixture != fixtures.end(), "unknown fixture");
    run(*fixture, argv[2]);
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
