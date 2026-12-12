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

enum class Mask { null_test, numeric, short_text, long_text, bigint };

struct Fixture {
    Mask mask;
    std::size_t rows;
    std::size_t workers;
    bool erase;
    bool mixed;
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

std::size_t number(std::string_view text, std::size_t maximum) {
    std::size_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && value != 0 &&
                value <= maximum,
            "invalid workload dimension");
    return value;
}

Mask shape(std::string_view name) {
    if (name == "null") {
        return Mask::null_test;
    }
    if (name == "numeric") {
        return Mask::numeric;
    }
    if (name == "short") {
        return Mask::short_text;
    }
    if (name == "long") {
        return Mask::long_text;
    }
    require(name == "bigint", "invalid predicate shape");
    return Mask::bigint;
}

/// The exact oracles derive marker values and matches from encounter ordinals.
Value marker(Mask mask, std::size_t row) {
    const bool match = row % 17 == 0;
    switch (mask) {
    case Mask::null_test:
        return match ? Value{} : Value{std::string{"present"}};
    case Mask::numeric:
        return match ? 9007199254740994.0 : 9007199254740992.0;
    case Mask::short_text:
        return match ? std::string{"needle"} : std::string{"other"};
    case Mask::long_text:
        return std::string(192, 't') + (match ? 'a' : 'b');
    case Mask::bigint:
        return std::int64_t{match ? 0 : 1};
    }
    std::unreachable();
}

/// Insert bounded batches before measuring private write preparation.
void load(Database& db, const Fixture& fixture, std::size_t from, std::size_t to) {
    constexpr std::size_t batch = 96;
    auto writer = take(db.begin_transaction());
    std::vector<Value> values;
    values.reserve(batch * 3);
    for (auto first = from; first < to; first += batch) {
        const auto count = std::min(batch, to - first);
        std::string sql = "INSERT INTO typed_probe VALUES (?, ?, ?)";
        for (std::size_t row = 1; row < count; ++row) {
            sql += ", (?, ?, ?)";
        }
        values.clear();
        for (auto row = first; row < first + count; ++row) {
            values.emplace_back(static_cast<std::int64_t>(row));
            values.emplace_back(marker(fixture.mask, row));
            values.emplace_back(static_cast<std::int64_t>(row));
        }
        require(take(writer.execute(sql, std::span<const Value>{values})).affected_rows == count,
                "load affected rows differ");
    }
    auto committed = writer.commit();
    if (!committed) {
        throw std::runtime_error(committed.error().message);
    }
}

/// Verify each output cell in bounded query results without counting verification in timing or RSS.
template <class Connection> void verify(Connection& connection, const Fixture& fixture, bool staged) {
    constexpr std::size_t window = 8192;
    for (std::size_t first = 0; first < fixture.rows; first += window) {
        const auto limit = std::min(fixture.rows, first + window);
        const std::array<Value, 2> bounds{static_cast<std::int64_t>(first), static_cast<std::int64_t>(limit)};
        const auto actual = take(connection.query(
            "SELECT id, marker, score FROM typed_probe WHERE id >= ? AND id < ? ORDER BY id", bounds));
        std::size_t seen = 0;
        for (auto row = first; row < limit; ++row) {
            const bool match = staged && row % 17 == 0;
            if (fixture.erase && match) {
                continue;
            }
            require(seen < actual.rows.size(), "an expected row is missing");
            const auto& values = actual.rows[seen++].values;
            require(values.size() == 3 && values[0] == Value{static_cast<std::int64_t>(row)} &&
                        values[1] == marker(fixture.mask, row) &&
                        values[2] == Value{static_cast<std::int64_t>(row + (match ? 123 : 0))},
                    "row ordinal, marker or score differs");
        }
        require(seen == actual.rows.size(), "an unexpected row remains");
    }
}

void sample(const Fixture& fixture) {
    DatabaseOptions options{.max_workers = fixture.workers};
    options.parallel_thresholds.select_scan_min_rows = 1;
    auto db = take(Database::open(":memory:", options));
    const auto datatype = fixture.mask == Mask::bigint    ? "BIGINT NOT NULL"
                          : fixture.mask == Mask::numeric ? "DOUBLE NOT NULL"
                                                          : "TEXT";
    take(db.execute(std::string("CREATE TABLE typed_probe (id BIGINT PRIMARY KEY, marker ") + datatype +
                    ", score BIGINT NOT NULL) STORAGE " + (fixture.mixed ? "HYBRID" : "ROW")));
    if (fixture.mixed) {
        const auto base = fixture.rows - std::min(std::size_t{73}, fixture.rows / 2);
        load(db, fixture, 0, base);
        require(db.consolidate().has_value(), "fixture consolidation rejected");
        load(db, fixture, base, fixture.rows);
    } else {
        load(db, fixture, 0, fixture.rows);
    }

    const auto middle = static_cast<std::int64_t>(fixture.rows / 2);
    const std::array<Value, 1> warmup{middle};
    const auto warmed = take(db.query("SELECT COUNT(*) FROM typed_probe WHERE score < ?", warmup));
    require(warmed.rows.size() == 1 && warmed.rows.front().values == std::vector<Value>{middle},
            "warmup count differs");

    auto pinned = take(db.begin_transaction());
    auto writer = take(db.begin_transaction());
    std::string sql = fixture.erase ? "DELETE FROM typed_probe WHERE marker "
                                    : "UPDATE typed_probe SET score = score + 123 WHERE marker ";
    std::array<Value, 1> argument;
    switch (fixture.mask) {
    case Mask::null_test:
        sql += "IS NULL";
        break;
    case Mask::numeric:
        sql += "> ?";
        argument[0] = std::int64_t{9007199254740993};
        break;
    case Mask::short_text:
    case Mask::long_text:
    case Mask::bigint:
        sql += "= ?";
        argument[0] = marker(fixture.mask, 0);
        break;
    }
    const auto parameters =
        fixture.mask == Mask::null_test ? std::span<const Value>{} : std::span<const Value>{argument};
    const auto before = take(platform::benchmark_resident_memory());
    const auto start = std::chrono::steady_clock::now();
    const auto result = writer.execute(sql, parameters);
    const auto end = std::chrono::steady_clock::now();
    const auto after = take(platform::benchmark_resident_memory());
    const auto expected = 1 + (fixture.rows - 1) / 17;
    require(result && result->affected_rows == expected, "stage affected row count differs");
    verify(writer, fixture, true);
    verify(pinned, fixture, false);
    writer.rollback();
    verify(db, fixture, false);

    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    std::cout << "{\"rows\":" << fixture.rows << ",\"workers\":" << fixture.workers
              << ",\"mixed\":" << (fixture.mixed ? "true" : "false") << ",\"affected\":" << expected
              << ",\"stage_ns\":" << elapsed << ",\"rss_before\":" << before.current_bytes
              << ",\"rss_after\":" << after.current_bytes << ",\"peak_before\":" << before.peak_bytes
              << ",\"peak_after\":" << after.peak_bytes << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 6) {
        return 2;
    }
    const std::string_view operation = argv[1];
    const std::string_view layout = argv[5];
    require(operation == "update" || operation == "delete", "invalid operation");
    require(layout == "row" || layout == "mixed", "invalid layout");
    sample(Fixture{shape(argv[2]), number(argv[3], 1'000'000), number(argv[4], 16), operation == "delete",
                   layout == "mixed"});
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
