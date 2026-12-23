// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "reference_measurement.hpp"
#include "reference_native.hpp"
#include "reference_scale_sql.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Value;
using glifistore::bench::Native;
using glifistore::bench::Reference;
using Clock = std::chrono::steady_clock;
static_assert(Clock::is_steady);

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <class T> T take(Result<T> result) {
    require(result.has_value(), result ? std::string_view{} : result.error().message);
    return std::move(*result);
}

void take(Result<void> result) {
    require(result.has_value(), result ? std::string_view{} : result.error().message);
}

std::int64_t number(std::string_view text, std::int64_t minimum, std::int64_t maximum) {
    std::int64_t result = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && result >= minimum &&
                result <= maximum,
            "probe dimension outside admitted extent");
    return result;
}

std::int64_t elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

constexpr std::int64_t kBatch = 64;
constexpr auto kNarrow = 32;
constexpr auto kMedium = 512;
constexpr auto kWide = 4096;

// Setup is executed in a separate process. The query arms open exact copies of its committed files.
template <class Engine> void seed(Engine& owner, std::int64_t rows, bool consolidated) {
    take(owner.execute("CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL,"
                       "score BIGINT NOT NULL,bucket BIGINT NOT NULL)"));
    take(owner.execute("CREATE TABLE dimension (id INTEGER PRIMARY KEY NOT NULL,"
                       "factor BIGINT NOT NULL)"));
    take(owner.execute("CREATE TABLE tier (id INTEGER PRIMARY KEY NOT NULL,"
                       "factor BIGINT NOT NULL)"));
    take(glifistore::bench::begin(owner));
    std::string sql = "INSERT INTO sample VALUES ";
    for (std::int64_t row = 0; row < kBatch; ++row) {
        if (row != 0) {
            sql += ',';
        }
        sql += "(?,?,?)";
    }
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(3 * kBatch));
    for (std::int64_t first = 1; first <= rows; first += kBatch) {
        const auto count = std::min(kBatch, rows + 1 - first);
        values.clear();
        for (auto id = first; id < first + count; ++id) {
            values.emplace_back(id);
            values.emplace_back(id * 3);
            values.emplace_back(id % 8);
        }
        const auto length = sql.size() - static_cast<std::size_t>(kBatch - count) * 8;
        take(owner.execute(std::string_view(sql).substr(0, length), values));
    }
    for (std::int64_t id = 0; id < 8; ++id) {
        const std::array<Value, 2> cells{id, id % 4};
        take(owner.execute("INSERT INTO dimension VALUES (?,?)", cells));
    }
    for (std::int64_t id = 0; id < 4; ++id) {
        const std::array<Value, 2> cells{id, id * 7};
        take(owner.execute("INSERT INTO tier VALUES (?,?)", cells));
    }
    take(glifistore::bench::commit(owner));
    if constexpr (std::is_same_v<Engine, Native>) {
        if (consolidated) {
            take(owner.consolidate());
        }
    } else {
        take(owner.checkpoint());
    }
    const auto count = take(owner.query("SELECT COUNT(*) FROM sample"));
    require(count.rows.size() == 1 && count.rows.front().values == std::vector<Value>{rows},
            "committed seed census differs from its independent extent");
    std::cout << "{\"seed_rows\":" << rows << "}\n";
}

void verify(const QueryResult& output, std::int64_t first, std::int64_t count) {
    const std::array<std::string_view, 3> labels{"sid", "dfactor", "tfactor"};
    require(std::ranges::equal(output.columns, labels) && std::cmp_equal(output.rows.size(), count),
            "three-way result schema or extent differs from its independent oracle");
    for (std::int64_t index = 0; index < count; ++index) {
        const auto id = first + index;
        const auto group = id % 4;
        const std::array<Value, 3> cells{id, group, group * 7};
        require(std::ranges::equal(output.rows[static_cast<std::size_t>(index)].values, cells),
                "three-way result cells differ from the independent arithmetic oracle");
    }
}

template <class Engine>
void measure(Engine& owner, std::string_view layout, std::int64_t rows, std::string_view profile,
             std::int64_t iterations, std::int64_t open_ns) {
    const auto requested = profile == "wide" ? kWide : profile == "medium" ? kMedium : kNarrow;
    require(profile == "wide" || profile == "medium" || profile == "narrow" || profile == "nullable",
            "unknown probe profile");
    const auto count = std::min(rows, static_cast<std::int64_t>(requested));
    const auto first = (rows - count) / 2 + 1;
    const std::array<Value, 2> bounds{first, first + count};
    const auto sql = profile == "nullable"
                         ? "SELECT s.id AS sid,d.factor AS dfactor,t.factor AS tfactor FROM "
                           "(SELECT id,CASE WHEN id<0 THEN NULL ELSE bucket END AS bucket FROM sample "
                           "WHERE id >= ? AND id < ?) AS s JOIN dimension d ON s.bucket=d.id "
                           "JOIN tier t ON d.factor=t.id ORDER BY s.id"
                         : "SELECT s.id AS sid,d.factor AS dfactor,t.factor AS tfactor FROM "
                           "(SELECT id,bucket FROM sample WHERE id >= ? AND id < ?) AS s "
                           "JOIN dimension d ON s.bucket=d.id JOIN tier t ON d.factor=t.id ORDER BY s.id";
    const auto before = take(glifistore::bench::capture_metrics());
    const auto start = Clock::now();
    auto cold = take(owner.query(sql, bounds));
    const auto cold_ns = elapsed(start);
    verify(cold, first, count);
    cold = {};
    constexpr std::int64_t warmups = 2;
    for (std::int64_t repeat = 0; repeat < warmups; ++repeat) {
        verify(take(owner.query(sql, bounds)), first, count);
    }
    std::vector<std::int64_t> warm_ns;
    warm_ns.reserve(static_cast<std::size_t>(iterations));
    for (std::int64_t repeat = 0; repeat < iterations; ++repeat) {
        const auto begin = Clock::now();
        const auto result = take(owner.query(sql, bounds));
        warm_ns.push_back(elapsed(begin));
        verify(result, first, count);
    }
    const auto wall = elapsed(start);
    const auto after = take(glifistore::bench::capture_metrics());
    std::cout << "{\"layout\":\"" << layout << "\",\"profile\":\"" << profile << "\",\"rows\":" << rows
              << ",\"first\":" << first << ",\"matches\":" << count << ",\"iterations\":" << iterations
              << ",\"warmups\":" << warmups << ",\"checked_rows\":" << (iterations + warmups + 1) * count
              << ",\"open_ns\":" << open_ns << ",\"cold_ns\":" << cold_ns
              << ",\"rss_before_bytes\":" << before.memory.current_bytes
              << ",\"peak_before_bytes\":" << before.memory.peak_bytes << ",\"warm_ns\":[";
    for (std::size_t index = 0; index < warm_ns.size(); ++index) {
        if (index != 0) {
            std::cout << ',';
        }
        std::cout << warm_ns[index];
    }
    std::cout << "],\"process\":";
    take(glifistore::bench::write_process_metrics(std::cout, before, after, wall));
    std::cout << "}\n";
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 7, "expected seed/query layout rows profile iterations path");
    const std::string_view mode = argv[1];
    const std::string_view layout = argv[2];
    const auto rows = number(argv[3], 128, 100000);
    const std::string_view profile = argv[4];
    const auto iterations = number(argv[5], 1, 101);
    const std::filesystem::path path = argv[6];
    require(mode == "seed" || mode == "query", "unknown probe mode");
    require(layout == "delta" || layout == "consolidated" || layout == "reference", "unknown probe layout");
    require(std::filesystem::is_directory(path.parent_path()) &&
                (std::filesystem::exists(path) == (mode == "query")),
            "probe path must be a fresh seed or a copied existing fixture");
    const auto started = Clock::now();
    if (layout == "reference") {
        auto owner = take(Reference::open(path.string(), true));
        const auto opened = elapsed(started);
        if (mode == "seed") {
            seed(owner, rows, false);
        } else {
            measure(owner, layout, rows, profile, iterations, opened);
        }
    } else {
        auto owner = take(Native::open(path.string(), true, true));
        const auto opened = elapsed(started);
        if (mode == "seed") {
            seed(owner, rows, layout == "consolidated");
        } else {
            measure(owner, layout, rows, profile, iterations, opened);
        }
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
