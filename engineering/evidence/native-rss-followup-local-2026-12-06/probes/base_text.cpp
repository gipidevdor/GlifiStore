// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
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
using glifistore::Value;
using glifistore::platform::benchmark_resident_memory;

struct Shape {
    std::size_t text_columns;
    std::size_t payload_bytes;
    bool replace_text;
};

Shape workload(std::string_view name) {
    constexpr std::size_t large_text = 768 * 1024;
    if (name == "wide") {
        return {64, large_text, true};
    }
    if (name == "retained-control") {
        return {64, large_text, false};
    }
    if (name == "small") {
        return {8, 12, true};
    }
    throw std::runtime_error("unknown base replacement workload");
}

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(result).value();
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

char letter(std::size_t column) {
    return static_cast<char>('a' + static_cast<int>(column % 26));
}

/// Write and consolidate the common deterministic fixture before measuring UPDATE.
void prepare(const std::filesystem::path& path, Shape shape) {
    auto database = take(Database::open(path, DatabaseOptions{.max_workers = 1}));
    std::string schema = "CREATE TABLE items (id BIGINT PRIMARY KEY, flag BIGINT NOT NULL";
    std::string first = "INSERT INTO items VALUES (1, 10";
    std::string adjacent = "INSERT INTO items VALUES (2, 20";
    std::vector<Value> values;
    values.reserve(shape.text_columns);
    for (std::size_t column = 0; column < shape.text_columns; ++column) {
        schema += ", c" + std::to_string(column) + " TEXT NOT NULL";
        first += ", ?";
        adjacent += ", 'neighbor'";
        values.emplace_back(std::string(shape.payload_bytes, letter(column)));
    }
    take(database.execute(schema + ')'));
    auto writer = take(database.begin_transaction());
    require(take(writer.execute(first + ')', std::span<const Value>(values))).affected_rows == 1,
            "fixture first row insert differs");
    require(take(writer.execute(adjacent + ')')).affected_rows == 1, "fixture neighbor insert differs");
    require(writer.commit().has_value(), "fixture commit rejected");
    require(database.consolidate().has_value(), "fixture consolidation rejected");
}

/// Check exact values independently without retaining the queried row beyond the test.
template <class Session> void verify(Session& session, Shape shape, bool changed) {
    const auto row = take(session.query("SELECT * FROM items WHERE id = 1"));
    require(row.rows.size() == 1 && row.rows[0].values.size() == shape.text_columns + 2,
            "fixture row shape changed");
    const auto& values = row.rows[0].values;
    require(std::get<std::int64_t>(values[0]) == 1 &&
                std::get<std::int64_t>(values[1]) == (changed ? 11 : 10),
            "fixture key or flag changed unexpectedly");
    for (std::size_t column = 0; column < shape.text_columns; ++column) {
        const auto& text = std::get<std::string>(values[column + 2]);
        if (changed && shape.replace_text) {
            require(text == "replacement", "stage installed the wrong replacement");
        } else {
            require(text.size() == shape.payload_bytes &&
                        std::ranges::all_of(
                            text, [expected = letter(column)](char value) { return expected == value; }),
                    "retained payload bytes changed");
        }
    }
}

void sample(const std::filesystem::path& path, Shape shape) {
    // Keep the opened checkpoint resident so the timed stage can move the peak.
    auto database =
        take(Database::open(path, DatabaseOptions{.max_workers = 1, .enable_paged_bigint_rows = true}));
    auto pinned = take(database.begin_transaction());
    auto writer = take(database.begin_transaction());
    std::string sql = "UPDATE items SET flag = flag + 1";
    if (shape.replace_text) {
        for (auto column = shape.text_columns; column != 0; --column) {
            sql += ", c" + std::to_string(column - 1) + " = 'replacement'";
        }
    }
    sql += " WHERE id = 1";

    const auto before = take(benchmark_resident_memory());
    const auto start = std::chrono::steady_clock::now();
    const auto result = writer.execute(sql);
    const auto finish = std::chrono::steady_clock::now();
    const auto after = take(benchmark_resident_memory());
    require(result && result->affected_rows == 1, "base-backed UPDATE did not stage one row");

    verify(writer, shape, true);
    verify(pinned, shape, false);
    const auto adjacent = take(writer.query("SELECT flag, c0 FROM items WHERE id = 2"));
    require(adjacent.rows.size() == 1 && adjacent.rows[0].values.size() == 2 &&
                std::get<std::int64_t>(adjacent.rows[0].values[0]) == 20 &&
                std::get<std::string>(adjacent.rows[0].values[1]) == "neighbor",
            "other row in the same block changed");
    writer.rollback();
    verify(database, shape, false);

    const auto time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start).count();
    std::cout << "{\"columns\":" << shape.text_columns << ",\"payload_bytes\":" << shape.payload_bytes
              << ",\"stage_ns\":" << time_ns << ",\"rss_before\":" << before.current_bytes
              << ",\"rss_after\":" << after.current_bytes << ",\"peak_before\":" << before.peak_bytes
              << ",\"peak_after\":" << after.peak_bytes << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 4) {
        return 2;
    }
    const std::string_view operation = argv[1];
    const auto shape = workload(argv[2]);
    if (operation == "prepare") {
        prepare(argv[3], shape);
    } else if (operation == "stage") {
        sample(argv[3], shape);
    } else {
        return 2;
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
