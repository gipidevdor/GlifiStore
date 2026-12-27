// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace glifistore;
using Clock = std::chrono::steady_clock;
constexpr std::int64_t kPrefixRows = 8;
constexpr auto kPairColumns = "SELECT id, v1 FROM sample WHERE id = ?";

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool accepted, std::string_view message) {
    if (!accepted) {
        throw std::runtime_error(std::string(message));
    }
}

std::int64_t fixture_rows(std::string_view arg) {
    std::int64_t rows{};
    const auto parsed = std::from_chars(arg.data(), arg.data() + arg.size(), rows);
    require(parsed.ec == std::errc{} && parsed.ptr == arg.data() + arg.size() && rows >= kPrefixRows &&
                rows <= 1'000'000,
            "expected one admitted row count");
    return rows;
}

void paired_cell(const Row& row, std::int64_t ordinal) {
    const auto second = ordinal % 997 - 498;
    require(row.values == std::vector<Value>{ordinal, second}, "unexpected key or typed companion value");
}

void query(const Database& database, std::string_view mode, std::int64_t rows) {
    if (mode == "count") {
        const auto result = take(database.query("SELECT COUNT(*) AS total FROM sample"));
        require(result.columns == std::vector<std::string>{"total"} && result.rows.size() == 1 &&
                    result.rows.front().values == std::vector<Value>{rows},
                "unexpected cardinality");
    } else if (mode == "miss") {
        const std::array parameters{Value{rows + 1}};
        const auto result = take(database.query(kPairColumns, parameters));
        require(result.columns == std::vector<std::string>{"id", "v1"} && result.rows.empty(),
                "unexpected lookup result for an absent key");
    } else if (mode == "snapshot" || mode == "point") {
        const auto key = rows - 3;
        const std::array parameters{Value{key}};
        const auto result = [&]() {
            if (mode == "point") {
                return take(database.query(kPairColumns, parameters));
            }
            auto transaction = take(database.begin_transaction());
            auto selected = take(transaction.query(kPairColumns, parameters));
            const auto committed = transaction.commit();
            require(committed.has_value(), "read-only snapshot commit failed");
            return selected;
        }();
        require(result.rows.size() == 1, "unexpected point cardinality");
        paired_cell(result.rows.front(), key);
    } else {
        require(mode == "prefix" || mode == "order", "unknown probe operation");
        const auto select =
            mode == "prefix" ? "SELECT id, v1 FROM sample FETCH FIRST 8 ROWS ONLY"
                             : "SELECT id, v1 FROM sample WHERE id <= 8 ORDER BY id FETCH FIRST 8 ROWS ONLY";
        const auto result = take(database.query(select));
        require(result.rows.size() == kPrefixRows, "unexpected prefix cardinality");
        std::int64_t ordinal = 1;
        for (const auto& row : result.rows) {
            paired_cell(row, ordinal++);
        }
    }
}

std::int64_t nanos(Clock::duration elapsed) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: paged_read_probe FILE ROWS OPERATION");
    const auto rows = fixture_rows(argv[2]);
    const std::string_view mode = argv[3];
    const std::filesystem::path file = argv[1];
    require(std::filesystem::is_regular_file(file), "expected an existing V3 fixture");
    const auto start = Clock::now();
    const auto database = take(Database::open(file));
    const auto opened = Clock::now();
    const auto open_rss = take(platform::benchmark_resident_memory());
    const auto query_start = Clock::now();
    query(database, mode, rows);
    const auto finished = Clock::now();
    const auto end_rss = take(platform::benchmark_resident_memory());
    std::cout << "{\"open_ns\":" << nanos(opened - start) << ",\"query_ns\":" << nanos(finished - query_start)
              << ",\"open_rss_bytes\":" << open_rss.current_bytes
              << ",\"end_rss_bytes\":" << end_rss.current_bytes
              << ",\"peak_rss_bytes\":" << end_rss.peak_bytes << "}\n";
    return EXIT_SUCCESS;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return EXIT_FAILURE;
}
