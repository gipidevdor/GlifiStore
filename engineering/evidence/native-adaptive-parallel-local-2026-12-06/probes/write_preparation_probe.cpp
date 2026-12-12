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
#include <system_error>
#include <utility>
#include <vector>

namespace {
using namespace glifistore;

enum class Operation { update, erase };

struct Fixture {
    Operation operation;
    std::size_t rows;
    std::size_t workers;
    bool mixed;
    bool warm;
};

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

/// Parse a bounded workload dimension from the command line.
std::size_t number(std::string_view text, std::size_t maximum) {
    std::size_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && value != 0 &&
                value <= maximum,
            "invalid workload dimension");
    return value;
}

/// Generate the independent expected cell for one encounter ordinal.
Value marker(const Fixture& fixture, std::size_t row) {
    if (fixture.mixed && row % 11 == 0) {
        return {};
    }
    return std::int64_t{static_cast<std::int64_t>(row % 17) - 8};
}

/// Insert each bounded slice before measurements so fixture work stays outside the timed stage.
void load(Database& db, const Fixture& fixture, std::size_t begin, std::size_t end) {
    constexpr std::size_t batch = 96;
    auto writer = take(db.begin_transaction());
    std::vector<Value> values;
    values.reserve(batch * 2);
    for (auto first = begin; first < end; first += batch) {
        const auto count = std::min(batch, end - first);
        std::string sql = "INSERT INTO write_probe VALUES (?, ?)";
        for (std::size_t index = 1; index < count; ++index) {
            sql += ", (?, ?)";
        }
        values.clear();
        for (auto row = first; row < first + count; ++row) {
            values.emplace_back(static_cast<std::int64_t>(row));
            values.emplace_back(marker(fixture, row));
        }
        require(take(writer.execute(sql, std::span<const Value>{values})).affected_rows == count,
                "load affected rows differ");
    }
    auto committed = writer.commit();
    if (!committed) {
        throw std::runtime_error(committed.error().message);
    }
}

/// Check exact row identity and values in each bounded SQL result window.
template <class Connection> void verify(Connection& connection, const Fixture& fixture, bool staged) {
    constexpr std::size_t window = 16384;
    for (std::size_t first = 0; first < fixture.rows; first += window) {
        const auto end = std::min(fixture.rows, first + window);
        const std::array<Value, 2> bounds{static_cast<std::int64_t>(first), static_cast<std::int64_t>(end)};
        const auto actual = take(connection.query(
            "SELECT id, marker FROM write_probe WHERE id >= ? AND id < ? ORDER BY id", bounds));
        std::size_t seen = 0;
        for (std::size_t row = first; row < end; ++row) {
            auto expected = marker(fixture, row);
            if (staged && expected == Value{std::int64_t{0}}) {
                if (fixture.operation == Operation::erase) {
                    continue;
                }
                expected = std::int64_t{123};
            }
            require(seen < actual.rows.size(), "an expected row is missing");
            const auto& values = actual.rows[seen++].values;
            require(values.size() == 2 && values[0] == Value{static_cast<std::int64_t>(row)} &&
                        values[1] == expected,
                    "row ordinal or marker differs");
        }
        require(seen == actual.rows.size(), "an unexpected row remains");
    }
}

void sample(const Fixture& fixture) {
    DatabaseOptions options{.max_workers = fixture.workers};
    options.parallel_thresholds.select_scan_min_rows = 1;
    auto db = take(Database::open(":memory:", options));
    if (fixture.mixed) {
        take(db.execute("CREATE TABLE write_probe (id BIGINT PRIMARY KEY, marker BIGINT) STORAGE HYBRID"));
        const auto base = fixture.rows - std::min(std::size_t{73}, fixture.rows / 2);
        load(db, fixture, 0, base);
        require(db.consolidate().has_value(), "fixture consolidation rejected");
        load(db, fixture, base, fixture.rows);
    } else {
        take(db.execute(
            "CREATE TABLE write_probe (id BIGINT PRIMARY KEY, marker BIGINT NOT NULL) STORAGE ROW"));
        load(db, fixture, 0, fixture.rows);
    }

    std::size_t expected = 0;
    for (std::size_t row = 0; row < fixture.rows; ++row) {
        expected += marker(fixture, row) == Value{std::int64_t{0}};
    }
    if (fixture.warm) {
        const auto warm = take(db.query("SELECT COUNT(*) FROM write_probe WHERE marker = 0"));
        require(warm.rows.size() == 1 &&
                    warm.rows.front().values == std::vector<Value>{static_cast<std::int64_t>(expected)},
                "warmup count differs");
    }
    auto pinned = take(db.begin_transaction());
    auto writer = take(db.begin_transaction());
    const auto sql = fixture.operation == Operation::update
                         ? "UPDATE write_probe SET marker = marker + 123 WHERE marker = 0"
                         : "DELETE FROM write_probe WHERE marker = 0";
    const auto before = take(platform::benchmark_resident_memory());
    const auto start = std::chrono::steady_clock::now();
    const auto result = writer.execute(sql);
    const auto end = std::chrono::steady_clock::now();
    const auto after = take(platform::benchmark_resident_memory());
    require(result && result->affected_rows == expected, "stage affected row count differs");
    verify(writer, fixture, true);
    verify(pinned, fixture, false);
    writer.rollback();
    verify(db, fixture, false);

    const auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    std::cout << "{\"rows\":" << fixture.rows << ",\"workers\":" << fixture.workers
              << ",\"mixed\":" << (fixture.mixed ? "true" : "false")
              << ",\"warm\":" << (fixture.warm ? "true" : "false") << ",\"affected\":" << expected
              << ",\"stage_ns\":" << duration << ",\"rss_before\":" << before.current_bytes
              << ",\"rss_after\":" << after.current_bytes << ",\"peak_before\":" << before.peak_bytes
              << ",\"peak_after\":" << after.peak_bytes << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 6) {
        return 2;
    }
    const std::string_view operation = argv[1];
    const std::string_view layout = argv[4];
    const std::string_view temperature = argv[5];
    require(operation == "update" || operation == "delete", "invalid operation");
    require(layout == "packed" || layout == "mixed", "invalid layout");
    require(temperature == "warm" || temperature == "cold", "invalid temperature");
    sample(Fixture{operation == "update" ? Operation::update : Operation::erase, number(argv[2], 1'000'000),
                   number(argv[3], 16), layout == "mixed", temperature == "warm"});
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
