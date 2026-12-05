// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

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
#include <sys/resource.h>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace {

using glifistore::Database;
using glifistore::Result;
using glifistore::Value;

template <typename T> auto take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(result).value();
    }
}

struct Fixture {
    std::string_view mode;
    std::string_view pattern;
    std::string_view prefix;
};

constexpr std::array fixtures{
    Fixture{"wide", "(a|b|c|d|e|f|g|h|i|j|k|l|m|n|o|p|q|r|s|t|u|v|w|x|y|z)+!", "abcdef"},
    Fixture{"chain", "(ab)+!", "ababab"},
    Fixture{"unicode", "(é|λ)+!", "éλéλéλ"},
    Fixture{"ranges", "([a-c]|[x-z])+!", "abcxyz"},
};

constexpr std::size_t kBatchRows = 128;
constexpr std::size_t kSamples = 7;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

std::size_t row_count(std::string_view text) {
    std::size_t rows = 0;
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, rows);
    require(result.ec == std::errc{} && result.ptr == end && (rows == 64 || rows == 4096),
            "expected 64 or 4096 rows");
    return rows;
}

std::string insert_sql(std::size_t width) {
    std::string sql = "INSERT INTO labels VALUES (?)";
    for (std::size_t index = 1; index < width; ++index) {
        sql += ", (?)";
    }
    return sql;
}

std::size_t seed(const Database& database, std::size_t rows, const Fixture& fixture) {
    static_cast<void>(take(database.execute("CREATE TABLE labels (label TEXT)")));
    auto transaction = take(database.begin_transaction());
    const auto full_batch = insert_sql(kBatchRows);
    std::vector<Value> values;
    values.reserve(kBatchRows);
    std::size_t expected = 0;
    std::string prefix;
    for (std::size_t repeat = 0; repeat < 5; ++repeat) {
        prefix += fixture.prefix;
    }
    for (std::size_t first = 0; first < rows; first += kBatchRows) {
        const auto count = std::min(kBatchRows, rows - first);
        values.clear();
        for (std::size_t offset = 0; offset < count; ++offset) {
            const auto variation = (first + offset) % 8;
            if (variation == 0) {
                values.emplace_back(std::monostate{});
            } else {
                const bool matches = variation >= 3;
                expected += matches;
                values.emplace_back(prefix + (matches ? '!' : '?'));
            }
        }
        const auto inserted = take(transaction.execute(count == kBatchRows ? full_batch : insert_sql(count),
                                                       std::span<const Value>(values)));
        require(inserted.affected_rows == count, "setup inserted a different number of rows");
    }
    take(transaction.commit());
    return expected;
}

void verify(const glifistore::QueryResult& result, std::size_t expected) {
    require(result.columns == std::vector<std::string>{"matched"} && result.rows.size() == 1 &&
                result.rows.front().values == std::vector<Value>{static_cast<std::int64_t>(expected)},
            "unexpected SIMILAR TO count");
}

} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 3, "usage: similar-probe ROWS wide|chain|unicode|ranges");
        const auto rows = row_count(argv[1]);
        const auto selected = std::ranges::find(fixtures, std::string_view(argv[2]), &Fixture::mode);
        require(selected != fixtures.end(), "unknown fixture");
        auto database = take(Database::open(":memory:", {.max_workers = 1}));
        const auto expected = seed(database, rows, *selected);
        constexpr auto sql = "SELECT COUNT(*) AS matched FROM labels WHERE label SIMILAR TO ?";
        const std::array<Value, 1> pattern{std::string(selected->pattern)};
        for (std::size_t index = 0; index < 3; ++index) {
            verify(take(database.query(sql, pattern)), expected);
        }
        std::array<std::int64_t, kSamples> samples;
        for (auto& sample : samples) {
            const auto start = std::chrono::steady_clock::now();
            auto result = database.query(sql, pattern);
            const auto stop = std::chrono::steady_clock::now();
            verify(take(std::move(result)), expected);
            sample = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
        }
        rusage usage{};
        require(getrusage(RUSAGE_SELF, &usage) == 0, "could not measure process high-water mark");
        std::cout << "{\"rows\":" << rows << ",\"mode\":\"" << selected->mode << "\",\"count\":" << expected
                  << ",\"peak_bytes\":" << usage.ru_maxrss << ",\"samples_ns\":[";
        for (std::size_t index = 0; index < samples.size(); ++index) {
            std::cout << (index == 0 ? "" : ",") << samples[index];
        }
        std::cout << "]}\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
