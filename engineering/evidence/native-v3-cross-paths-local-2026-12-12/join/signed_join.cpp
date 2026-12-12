// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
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
using glifistore::Transaction;
using glifistore::Value;

constexpr std::int64_t kBatch = 128;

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

std::int64_t rows_from(std::string_view text) {
    std::int64_t result = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() &&
                (result == 32 || result == 64 || result == 65 || result == 10000 || result == 100000),
            "unknown test size");
    return result;
}

void seed(Transaction& tx, std::string_view name, std::int64_t rows, std::int64_t stride) {
    take(tx.execute("CREATE TABLE " + std::string(name) + " (k BIGINT NOT NULL, v BIGINT NOT NULL)"));
    const auto make_insert = [&](std::int64_t count) {
        std::string insert = "INSERT INTO " + std::string(name) + " VALUES (?, ?)";
        for (std::int64_t row = 1; row < count; ++row) {
            insert += ", (?, ?)";
        }
        return insert;
    };
    const auto full = make_insert(std::min(rows, kBatch));
    const auto tail = make_insert(rows % kBatch);
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(kBatch) * 2);
    for (std::int64_t first = 0; first < rows; first += kBatch) {
        const auto count = std::min(kBatch, rows - first);
        values.clear();
        for (std::int64_t index = 0; index < count; ++index) {
            const auto key = ((first + index) * stride) % rows - rows / 2;
            values.emplace_back(key);
            values.emplace_back(key + rows);
        }
        take(tx.execute(count == std::min(rows, kBatch) ? full : tail, std::span<const Value>{values}));
    }
}

void sample(Database& db, std::string_view name, std::string_view sql, std::int64_t rows,
            std::int64_t expected) {
    const auto checked_query = [&] {
        const auto started = Clock::now();
        const auto actual = take(db.query(sql));
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
        require(actual.rows.size() == 1 && actual.rows.front().values == std::vector<Value>{expected},
                "joined value differs from the independent key oracle");
        return elapsed.count();
    };
    const auto cold = checked_query();
    std::vector<std::int64_t> warm;
    for (std::size_t sample = 0; sample < 7; ++sample) {
        warm.push_back(checked_query());
    }
    const auto rss = take(glifistore::platform::benchmark_resident_memory()).peak_bytes;
    std::cout << name << ',' << rows << ',' << cold << ',' << rss;
    for (const auto time : warm) {
        std::cout << ',' << time;
    }
    std::cout << '\n';
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 2, "one admitted row count required");
    const auto rows = rows_from(argv[1]);
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    auto tx = take(db.begin_transaction());
    seed(tx, "left_rows", rows, 1);
    seed(tx, "right_rows", rows, 37);
    if (const auto status = tx.commit(); !status) {
        throw std::runtime_error(status.error().message);
    }
    constexpr std::string_view count = "SELECT COUNT(*) FROM left_rows a JOIN right_rows b ON a.k = b.k";
    sample(db, "count", count, rows, rows);
    sample(db, "emit", "SELECT SUM(b.v) FROM left_rows a JOIN right_rows b USING (k)", rows,
           rows * rows - (rows % 2 == 0 ? rows / 2 : 0));
    if (rows == 100000) {
        const auto reject = [](const Result<glifistore::QueryResult>& result, std::string_view message) {
            require(!result && result.error().code == glifistore::ErrorCode::limit &&
                        result.error().message == message,
                    "the first reached join guard differs");
        };
        std::string competing = "SELECT ";
        for (std::size_t repeat = 0; repeat < 4; ++repeat) {
            competing += "(" + std::string(count) + ") + ";
        }
        competing += "(SELECT COUNT(*) FROM left_rows CROSS JOIN right_rows) "
                     "FROM left_rows FETCH FIRST ROW ONLY";
        reject(db.query(competing), "statement exceeds 10 million execution steps");
        take(db.execute("INSERT INTO right_rows VALUES (0, 0)"));
        reject(db.query(count), "JOIN intermediate exceeds row or cell limit");
    }
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
