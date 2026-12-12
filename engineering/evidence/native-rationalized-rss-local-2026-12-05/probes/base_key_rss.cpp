// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <malloc/malloc.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::Database;
using glifistore::Result;
using glifistore::Value;

struct Shape {
    std::size_t rows;
    std::size_t width;
    bool gapped = false;
};

constexpr std::array<std::size_t, 7> holes{61, 62, 63, 64, 127, 128, 16'384};

Shape shape_for(std::string_view name) {
    if (name == "narrow") {
        return {1'000'000, 1};
    }
    if (name == "wide") {
        return {100'000, 16};
    }
    if (name == "gaps") {
        return {32'768, 2, true};
    }
    if (name == "small") {
        return {32, 1};
    }
    throw std::runtime_error("unknown fixture");
}

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

std::int64_t key(std::size_t ordinal) noexcept {
    return static_cast<std::int64_t>(ordinal) * 3 - 10;
}

/// Build the complete ordered delta before timing a consolidation.
void stage_rows(const Database& database, Shape shape) {
    auto schema = std::string("CREATE TABLE sample (id BIGINT PRIMARY KEY");
    for (std::size_t col = 1; col < shape.width; ++col) {
        schema += ", extra" + std::to_string(col) + " BIGINT NOT NULL";
    }
    schema += ") STORAGE HYBRID";
    take(database.execute(schema));
    auto transaction = take(database.begin_transaction());
    const auto batch = std::max(std::size_t{16}, std::size_t{4096} / shape.width);
    std::vector<Value> arguments;
    arguments.reserve(batch * shape.width);
    std::string row{"(?"};
    for (std::size_t col = 1; col < shape.width; ++col) {
        row += ",?";
    }
    row += ')';
    const auto statement = [&](std::size_t count) {
        std::string result{"INSERT INTO sample VALUES "};
        for (std::size_t offset = 0; offset < count; ++offset) {
            if (offset > 0) {
                result += ',';
            }
            result += row;
        }
        return result;
    };
    const auto full = statement(batch);
    for (std::size_t first = 0; first < shape.rows; first += batch) {
        arguments.clear();
        const auto count = std::min(batch, shape.rows - first);
        for (std::size_t ordinal = first; ordinal < first + count; ++ordinal) {
            arguments.emplace_back(key(ordinal));
            for (std::size_t col = 1; col < shape.width; ++col) {
                arguments.emplace_back(key(ordinal) + static_cast<std::int64_t>(col));
            }
        }
        require(take(transaction.execute(count == batch ? full : statement(count),
                                         std::span<const Value>(arguments)))
                        .affected_rows == count,
                "fixture row count differs");
    }
    success(transaction.commit());
    if (shape.gapped) {
        for (auto hole : holes) {
            const std::array<Value, 1> parameters{key(hole)};
            require(take(database.execute("DELETE FROM sample WHERE id = ?", parameters)).affected_rows == 1,
                    "fixture gap has exactly one removed row");
        }
    }
}

/// Check exact count and sum plus a signed ordered key interval.
template <class Reader> void verify(Reader& reader, Shape shape) {
    const auto aggregate = take(reader.query("SELECT COUNT(*), SUM(id) FROM sample"));
    auto count = static_cast<std::int64_t>(shape.rows);
    auto expected_sum = count * (key(0) + key(shape.rows - 1)) / 2;
    if (shape.gapped) {
        for (auto hole : holes) {
            --count;
            expected_sum -= key(hole);
        }
    }
    require(aggregate.rows.size() == 1, "aggregate count differs");
    require(take(aggregate.rows.front().template get<std::int64_t>(0)).get() == count &&
                take(aggregate.rows.front().template get<std::int64_t>(1)).get() == expected_sum,
            "aggregate values differ");
    const auto start = shape.rows - 16;
    const std::array<Value, 1> bound{key(start)};
    const auto window =
        take(reader.query("SELECT * FROM sample WHERE id >= ? ORDER BY id FETCH FIRST 7 ROWS ONLY", bound));
    require(window.rows.size() == 7, "ordered key window width differs");
    for (std::size_t ordinal = 0; ordinal < window.rows.size(); ++ordinal) {
        require(window.rows[ordinal].values.size() == shape.width, "projected wide row differs");
        for (std::size_t column = 0; column < shape.width; ++column) {
            require(take(window.rows[ordinal].template get<std::int64_t>(column)).get() ==
                        key(start + ordinal) + static_cast<std::int64_t>(column),
                    "ordered window field differs");
        }
    }
}

struct Sample {
    std::uint64_t current;
    std::uint64_t peak;
    std::size_t live;
};

Sample memory() {
    const auto resident = take(glifistore::platform::benchmark_resident_memory());
    malloc_statistics_t stats{};
    malloc_zone_statistics(nullptr, &stats);
    return {resident.current_bytes, resident.peak_bytes, stats.size_in_use};
}

void emit(Shape shape, std::int64_t time_ns, Sample before, Sample after) {
    std::cout << "{\"rows\":" << shape.rows << ",\"columns\":" << shape.width << ",\"time_ns\":" << time_ns
              << ",\"before_rss\":" << before.current << ",\"after_rss\":" << after.current
              << ",\"before_peak\":" << before.peak << ",\"after_peak\":" << after.peak
              << ",\"before_heap\":" << before.live << ",\"after_heap\":" << after.live << "}\n";
}

void run(std::string_view mode, Shape shape, const std::filesystem::path& path) {
    glifistore::DatabaseOptions options{.max_workers = shape.gapped ? 4U : 1U};
    if (shape.gapped) {
        options.parallel_thresholds.consolidation_min_rows = 512;
        options.parallel_thresholds.consolidation_range_min_rows = 1024;
    }
    using Clock = std::chrono::steady_clock;
    if (mode == "open") {
        const auto before = memory();
        const auto start = Clock::now();
        auto database = take(Database::open(path, options));
        const auto elapsed = Clock::now() - start;
        const auto after = memory();
        verify(database, shape);
        emit(shape, std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count(), before, after);
        return;
    }
    require(mode == "prepare" || mode == "consolidate", "unknown mode");
    const auto database = take(Database::open(path, options));
    stage_rows(database, shape);
    auto pinned = take(database.begin_transaction());
    const auto before = memory();
    const auto start = Clock::now();
    success(database.consolidate());
    const auto elapsed = Clock::now() - start;
    const auto after = memory();
    verify(database, shape);
    verify(pinned, shape);
    if (mode == "consolidate") {
        emit(shape, std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count(), before, after);
    }
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 4) {
        return 2;
    }
    run(argv[1], shape_for(argv[2]), argv[3]);
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
