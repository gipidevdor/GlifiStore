// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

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
#include <sys/resource.h>
#include <utility>
#include <vector>

using Clock = std::chrono::steady_clock;
using glifistore::Database;
using glifistore::Result;
using glifistore::Value;

/// Require success at an oracle boundary.
template <typename T> T checked(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Reject an invalid benchmark input or output.
void require(bool accepted) {
    if (!accepted) {
        throw std::runtime_error("DISTINCT fixture or result mismatch");
    }
}

/// Generate a heap-backed TEXT value with a binary prefix.
std::string text_for(std::int64_t key) {
    std::string text(128, 'v');
    text[32] = '\0';
    text += std::to_string(key);
    return text;
}

/// Insert in bounded positional batches while preserving the admitted row count.
void seed(const Database& database, std::size_t rows, std::size_t buckets, bool packed) {
    auto transaction = checked(database.begin_transaction());
    for (std::size_t row = 0; row < rows;) {
        const auto count = std::min<std::size_t>(128, rows - row);
        std::string sql = "INSERT INTO items VALUES ";
        std::vector<Value> values;
        values.reserve(count * (packed ? 1 : 2));
        for (std::size_t index = 0; index < count; ++index) {
            if (index != 0) {
                sql += ", ";
            }
            const auto key = static_cast<std::int64_t>((row + index) % buckets);
            values.emplace_back(key);
            sql += packed ? "(?)" : "(?, ?)";
            if (!packed) {
                values.emplace_back(text_for(key));
            }
        }
        const auto inserted = checked(transaction.execute(sql, std::span<const Value>(values)));
        require(inserted.affected_rows == count);
        row += count;
    }
    require(transaction.commit().has_value());
}

/// Read the process high-water mark in native macOS bytes.
long peak_rss() {
    rusage usage{};
    require(getrusage(RUSAGE_SELF, &usage) == 0);
    return usage.ru_maxrss;
}

int main(int argc, char** argv) {
    if (argc != 3) {
        return 2;
    }
    std::string_view input = argv[1];
    std::size_t rows = 0;
    const auto parsed = std::from_chars(input.data(), input.data() + input.size(), rows);
    require(parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() && rows > 0 &&
            rows <= 100000);
    const std::string_view mode = argv[2];
    const bool packed = mode == "packed";
    require(packed || mode == "repeated" || mode == "unique");
    const auto buckets = mode == "unique" ? rows : std::min<std::size_t>(rows, 32);
    const auto database = checked(Database::open(":memory:", {.max_workers = 1}));
    static_cast<void>(
        checked(database.execute(packed ? "CREATE TABLE items (id BIGINT NOT NULL)"
                                        : "CREATE TABLE items (id BIGINT NOT NULL, label TEXT)")));
    seed(database, rows, buckets, packed);
    const auto seeded = peak_rss();
    const auto sql = packed ? "SELECT DISTINCT id, id AS label FROM items ORDER BY id"
                            : "SELECT DISTINCT id, label FROM items ORDER BY id";
    const auto verify = [&](const glifistore::QueryResult& result) {
        require(result.rows.size() == buckets && result.columns == std::vector<std::string>{"id", "label"});
        for (std::size_t index = 0; index < buckets; ++index) {
            const auto key = static_cast<std::int64_t>(index);
            const auto& cells = result.rows[index].values;
            require(cells.size() == 2 && cells[0] == Value{key} &&
                    cells[1] == (packed ? Value{key} : Value{text_for(key)}));
        }
    };
    verify(checked(database.query(sql)));
    verify(checked(database.query(sql)));
    constexpr auto observations = 7;
    std::cout << "{\"rows\":" << rows << ",\"mode\":\"" << mode << "\",\"seed_peak_bytes\":" << seeded
              << ",\"samples_ns\":[";
    for (int repeat = 0; repeat < observations; ++repeat) {
        const auto start = Clock::now();
        const auto exact = checked(database.query(sql));
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
        verify(exact);
        std::cout << (repeat == 0 ? "" : ",") << elapsed;
    }
    std::cout << "],\"peak_bytes\":" << peak_rss() << "}\n";
}
