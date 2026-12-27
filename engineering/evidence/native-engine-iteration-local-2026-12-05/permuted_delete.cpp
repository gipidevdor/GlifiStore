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
#include <utility>
#include <vector>

namespace {

using glifistore::Database;
using glifistore::DatabaseOptions;
using glifistore::Result;
using glifistore::Transaction;
using glifistore::Value;
using glifistore::platform::benchmark_resident_memory;

constexpr std::size_t kDeletes = 16;
constexpr std::size_t kSamples = 61;
constexpr std::string_view kDelete = "DELETE FROM sample WHERE id = ?";
constexpr std::string_view kScore = "SELECT score FROM sample WHERE id = ?";
constexpr std::string_view kCount = "SELECT COUNT(*) FROM sample";

/// Admit only successful matching observations.
void require(bool condition, std::string_view error) {
    if (!condition) {
        throw std::runtime_error(std::string(error));
    }
}

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void check(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

std::string insert_sql(std::int64_t rows) {
    std::string insert = "INSERT INTO sample VALUES ";
    for (std::int64_t row = 0; row < rows; ++row) {
        if (row != 0) {
            insert += ',';
        }
        insert += "(?, ?)";
    }
    return insert;
}

/// Batch a witnessed ordered prefix. Insert one lower key last to select the
/// permuted route.
void load(Database& db, std::int64_t rows, bool permuted) {
    take(db.execute("CREATE TABLE sample (id BIGINT PRIMARY KEY, score BIGINT NOT NULL)"));
    auto writer = take(db.begin_transaction());
    constexpr std::int64_t batch_size = 512;
    const auto full_insert = insert_sql(batch_size);
    std::vector<Value> values;
    values.reserve(2 * batch_size);
    for (std::int64_t first = permuted ? 1 : 0; first < rows; first += batch_size) {
        values.clear();
        const auto count = std::min(rows - first, batch_size);
        for (auto key = first; key < first + count; ++key) {
            values.emplace_back(key);
            values.emplace_back(key + 100);
        }
        const auto args = std::span<const Value>{values};
        const auto appended = count == batch_size ? take(writer.execute(full_insert, args))
                                                  : take(writer.execute(insert_sql(count), args));
        require(appended.affected_rows == static_cast<std::uint64_t>(count), "fixture append count differs");
    }
    if (permuted) {
        require(take(writer.execute("INSERT INTO sample VALUES (0, 100)")).affected_rows == 1,
                "fixture permutation has a final inverted key");
    }
    check(writer.commit());
}

template <class Owner> std::int64_t count(Owner& owner) {
    const auto result = take(owner.query(kCount));
    require(result.rows.size() == 1, "expected one count result");
    return take(result.rows.front().template get<std::int64_t>(0)).get();
}

template <class Owner> void check_score(Owner& owner, std::int64_t key, bool present) {
    const std::array<Value, 1> arguments{key};
    const auto result = take(owner.query(kScore, arguments));
    require(result.rows.size() == static_cast<std::size_t>(present), "point lookup presence differs");
    if (present) {
        require(take(result.rows.front().template get<std::int64_t>(0)).get() == key + 100,
                "point lookup value differs");
    }
}

void observe(std::int64_t rows, bool permuted) {
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    load(db, rows, permuted);
    auto pinned = take(db.begin_transaction());
    std::array<std::int64_t, kDeletes> keys{};
    for (std::size_t index = 0; index < keys.size(); ++index) {
        keys[index] = static_cast<std::int64_t>((index * 7) % keys.size()) * (rows / 16);
    }

    /// Time SQL staging only. Verify each pending removal, then the restored
    /// owner after rollback.
    const auto sample = [&] {
        auto writer = take(db.begin_transaction());
        const auto begin = std::chrono::steady_clock::now();
        for (const auto key : keys) {
            require(take(writer.execute(kDelete, key)).affected_rows == 1, "point deletion missed its key");
        }
        const auto end = std::chrono::steady_clock::now();
        require(count(writer) == rows - static_cast<std::int64_t>(keys.size()), "private count differs");
        for (const auto key : keys) {
            check_score(writer, key, false);
        }
        check_score(writer, rows - 1, true);
        writer.rollback();
        require(count(db) == rows, "rollback count differs");
        check_score(db, keys.front(), true);
        return std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count();
    };
    for (int warm = 0; warm < 4; ++warm) {
        static_cast<void>(sample());
    }
    std::array<std::int64_t, kSamples> timing{};
    for (auto& elapsed : timing) {
        elapsed = sample();
    }

    // Pin each successive predecessor so peak and live RSS include every retained
    // lookup owner.
    std::vector<Transaction> predecessors;
    predecessors.reserve(keys.size());
    const auto before = take(benchmark_resident_memory());
    for (const auto key : keys) {
        predecessors.push_back(take(db.begin_transaction()));
        require(take(db.execute(kDelete, key)).affected_rows == 1, "published deletion missed its key");
    }
    const auto after = take(benchmark_resident_memory());
    require(count(db) == rows - static_cast<std::int64_t>(keys.size()) && count(pinned) == rows,
            "published and pinned counts differ");
    for (std::size_t index = 0; index < keys.size(); ++index) {
        require(count(predecessors[index]) == rows - static_cast<std::int64_t>(index),
                "each pinned predecessor retains its own deletions");
        check_score(predecessors[index], keys[index], true);
        check_score(db, keys[index], false);
    }

    // Alternate checked misses with a live hit after the bounded mask has grown.
    std::array<std::int64_t, kSamples> point_timing{};
    for (auto& elapsed : point_timing) {
        const auto start = std::chrono::steady_clock::now();
        for (const auto key : keys) {
            check_score(db, key, false);
            check_score(db, rows - 1, true);
        }
        elapsed =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start)
                .count();
    }

    std::cout << "{\"rows\":" << rows << ",\"deletes\":" << kDeletes
              << ",\"permuted\":" << (permuted ? "true" : "false")
              << ",\"rss_before\":" << before.current_bytes << ",\"rss_after\":" << after.current_bytes
              << ",\"peak_before\":" << before.peak_bytes << ",\"peak_after\":" << after.peak_bytes
              << ",\"samples_ns\":[";
    const char* delimiter = "";
    for (const auto elapsed : timing) {
        std::cout << delimiter << elapsed;
        delimiter = ",";
    }
    std::cout << "],\"point_ns\":[";
    delimiter = "";
    for (const auto elapsed : point_timing) {
        std::cout << delimiter << elapsed;
        delimiter = ",";
    }
    std::cout << "]}\n";
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) {
        return 2;
    }
    const std::string_view order = argv[1];
    const std::string_view size = argv[2];
    std::int64_t rows = 0;
    const auto parsed = std::from_chars(size.begin(), size.end(), rows);
    if ((order != "permuted" && order != "ordered") || parsed.ec != std::errc{} || parsed.ptr != size.end() ||
        rows < 64 || rows > 90'000) {
        return 2;
    }
    observe(rows, order == "permuted");
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
