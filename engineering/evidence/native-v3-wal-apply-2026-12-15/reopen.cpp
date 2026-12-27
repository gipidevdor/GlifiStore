// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {

using Clock = std::chrono::steady_clock;
static_assert(Clock::is_steady);

constexpr glifistore::DatabaseOptions kOptions{.max_workers = 0, .enable_paged_consolidation = true};
constexpr std::int64_t kRows = 100'000;
constexpr std::int64_t kPoint = kRows / 2 + 1;
constexpr std::size_t kColumns = 30;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

std::int64_t cell(std::int64_t id, std::int64_t column) {
    if (column == 0) {
        return id;
    }
    if (column == 1) {
        return id % 997 - 498;
    }
    if (column == 2) {
        return id % 8;
    }
    return (id * (column + 3) + column * 17) % 8191 - 4095;
}

void verify(const std::filesystem::path& path) {
    auto database = take(glifistore::Database::open(path, kOptions));
    auto count = take(database.query("SELECT COUNT(*) AS n FROM sample"));
    require(count.columns.size() == 1 && count.columns.front() == "n" && count.rows.size() == 1 &&
                count.rows.front().values.size() == 1 &&
                count.rows.front().values.front() == glifistore::Value{kRows},
            "reopened count differs from the seeded fixture");

    const std::array<glifistore::Value, 1> args{kPoint};
    auto point = take(database.query("SELECT * FROM sample WHERE id = ?", args));
    require(point.columns.size() == kColumns && point.rows.size() == 1 &&
                point.rows.front().values.size() == kColumns,
            "reopened point shape differs from the seeded fixture");
    for (std::size_t column = 0; column < kColumns; ++column) {
        const auto label = column == 0 ? std::string{"id"} : "v" + std::to_string(column);
        require(point.columns[column] == label &&
                    point.rows.front().values[column] ==
                        glifistore::Value{cell(kPoint, static_cast<std::int64_t>(column))},
                "reopened point cell or label differs from the seeded fixture");
    }
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 2, "usage: reopen-control FILE");
    const std::filesystem::path path = argv[1];
    require(std::filesystem::is_regular_file(path), "reopen control requires its seeded file");

    std::array<std::int64_t, 16> samples{};
    for (auto& sample : samples) {
        const auto started = Clock::now();
        auto opened = glifistore::Database::open(path, kOptions);
        const auto stopped = Clock::now();
        if (!opened) {
            throw std::runtime_error(opened.error().message);
        }
        sample = std::chrono::duration_cast<std::chrono::nanoseconds>(stopped - started).count();
        require(sample > 0, "unadmitted open interval");
        // The acquired owner closes at the end of the iteration, outside this sample.
    }
    const auto peak = take(glifistore::platform::benchmark_resident_memory()).peak_bytes;
    verify(path);

    std::cout << "{\"open_peak_rss_bytes\":" << peak << ",\"open_samples_ns\":[";
    bool first = true;
    for (const auto sample : samples) {
        std::cout << (first ? "" : ",") << sample;
        first = false;
    }
    std::cout << "],\"oracle\":\"count_and_point_exact\"}\n";
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
