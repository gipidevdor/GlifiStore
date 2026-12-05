// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <variant>
#include <vector>

namespace {
using glifistore::Database;
using glifistore::Date;
using glifistore::Result;
using glifistore::Value;
using Clock = std::chrono::steady_clock;

constexpr std::int32_t kWindowStart = 0;
constexpr std::int32_t kWindowEnd = 31;
constexpr std::size_t kBatchRows = 256;
constexpr std::size_t kSampleCount = 7;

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

/// Check the point or interval against the fixed half-open window.
bool expected_match(std::int32_t first, std::int32_t last, bool null_first, bool null_last) noexcept {
    if (null_first && null_last) {
        return false;
    }
    if (null_first || null_last) {
        const auto known = null_first ? last : first;
        return kWindowStart < known && known < kWindowEnd;
    }
    const auto [low, high] = std::minmax(first, last);
    if (low == high) {
        return kWindowStart <= low && low < kWindowEnd;
    }
    return low < kWindowEnd && kWindowStart < high;
}

/// Build the same deterministic table and independent expected count for each
/// process.
std::size_t seed(const Database& database, std::size_t rows, bool nullable) {
    take(database.execute(nullable ? "CREATE TABLE periods (a DATE, b DATE)"
                                   : "CREATE TABLE periods (a DATE NOT NULL, b DATE NOT NULL)"));
    std::size_t hits = 0;
    for (std::size_t begin = 0; begin < rows; begin += kBatchRows) {
        const auto count = std::min(kBatchRows, rows - begin);
        std::string sql = "INSERT INTO periods VALUES ";
        std::vector<Value> arguments;
        arguments.reserve(count * 2);
        for (std::size_t offset = 0; offset < count; ++offset) {
            sql += offset == 0 ? "(?, ?)" : ", (?, ?)";
            const auto index = begin + offset;
            auto first = static_cast<std::int32_t>(index % 241) - 120;
            auto last = first + static_cast<std::int32_t>(index % 35);
            if (index % 3 == 0) {
                std::swap(first, last);
            }
            const bool null_first = nullable && index % 17 == 0;
            const bool null_last = nullable && index % 19 == 0;
            hits += expected_match(first, last, null_first, null_last);
            arguments.push_back(null_first ? Value{} : Value{take(Date::from_days(first))});
            arguments.push_back(null_last ? Value{} : Value{take(Date::from_days(last))});
        }
        const auto inserted = take(database.execute(sql, std::span<const Value>(arguments)));
        require(inserted.affected_rows == count, "seed affected-row count differs");
    }
    return hits;
}

void verify_hit_count(const glifistore::QueryResult& result, std::size_t expected) {
    require(result.columns == std::vector<std::string>{"matched"} && result.rows.size() == 1 &&
                result.rows.front().values.size() == 1,
            "OVERLAPS projection shape differs");
    const auto* count = std::get_if<std::int64_t>(&result.rows.front().values.front());
    require(count && std::cmp_equal(*count, expected), "OVERLAPS count differs from the independent oracle");
}

std::size_t row_count(std::string_view arg) {
    std::size_t rows = 0;
    const auto* const end = arg.data() + arg.size();
    const auto parsed = std::from_chars(arg.data(), end, rows);
    require(parsed.ec == std::errc{} && parsed.ptr == end && (rows == 1'000 || rows == 100'000),
            "expected 1000 or 100000 rows");
    return rows;
}
} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 3, "usage: overlaps-probe ROWS nonnull|nullable");
        const auto rows = row_count(argv[1]);
        const std::string_view mode = argv[2];
        require(mode == "nonnull" || mode == "nullable", "invalid fixture mode");
        const auto database = take(Database::open(":memory:", {.max_workers = 1}));
        const auto expected = seed(database, rows, mode == "nullable");
        const std::array<Value, 2> window{take(Date::from_days(kWindowEnd)),
                                          take(Date::from_days(kWindowStart))};
        constexpr std::string_view query =
            "SELECT COUNT(*) AS matched FROM periods WHERE (a, b) OVERLAPS (?, ?)";
        for (std::size_t warmup = 0; warmup < 4; ++warmup) {
            verify_hit_count(take(database.query(query, std::span<const Value>(window))), expected);
        }

        std::array<std::int64_t, kSampleCount> elapsed{};
        for (auto& sample : elapsed) {
            const auto start = Clock::now();
            auto result = database.query(query, std::span<const Value>(window));
            const auto end = Clock::now();
            sample = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
            verify_hit_count(take(std::move(result)), expected);
        }
        struct rusage usage{};
        require(getrusage(RUSAGE_SELF, &usage) == 0, "could not read process peak");
        std::cout << "{\"rows\":" << rows << ",\"mode\":\"" << mode << "\",\"count\":" << expected
                  << ",\"peak_bytes\":" << usage.ru_maxrss << ",\"samples_ns\":[";
        for (std::size_t index = 0; index < elapsed.size(); ++index) {
            if (index != 0) {
                std::cout << ',';
            }
            std::cout << elapsed[index];
        }
        std::cout << "]}\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
