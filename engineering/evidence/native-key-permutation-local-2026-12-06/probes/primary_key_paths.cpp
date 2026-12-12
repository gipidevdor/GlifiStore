// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <array>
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
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::SqlType;
using glifistore::Value;
using Clock = std::chrono::steady_clock;

struct KeyType {
    std::string_view name;
    std::string_view declaration;
    SqlType type;
};

constexpr std::array kTypes{
    KeyType{"bigint", "BIGINT", SqlType::bigint},
    KeyType{"real", "DOUBLE PRECISION", SqlType::real},
    KeyType{"text", "TEXT", SqlType::text},
    KeyType{"boolean", "BOOLEAN", SqlType::boolean},
    KeyType{"date", "DATE", SqlType::date},
    KeyType{"timestamp", "TIMESTAMP", SqlType::timestamp},
    KeyType{"decimal", "DECIMAL(12,2)", SqlType::decimal},
    KeyType{"time", "TIME", SqlType::time},
    KeyType{"time_with_zone", "TIME WITH TIME ZONE", SqlType::time_with_zone},
    KeyType{"timestamp_with_zone", "TIMESTAMP WITH TIME ZONE", SqlType::timestamp_with_zone},
    KeyType{"year_month_interval", "INTERVAL YEAR TO MONTH", SqlType::year_month_interval},
    KeyType{"day_time_interval", "INTERVAL DAY TO SECOND", SqlType::day_time_interval},
};

constexpr std::size_t kPrefill = 8'192;
constexpr std::size_t kPrefillBatch = 1'024;
constexpr std::size_t kBatch = 96;
constexpr std::size_t kAppendSamples = 5;
constexpr std::size_t kPointSamples = 17;
constexpr std::size_t kWideRows = kPrefill + (kAppendSamples + 1) * kBatch;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

struct Shape {
    KeyType key;
    bool composite;
    bool unordered;

    [[nodiscard]] bool small() const noexcept {
        return !composite && key.type == SqlType::boolean;
    }

    /// Keep a typed, strictly increasing unary key or repeat a leading component within a tuple.
    [[nodiscard]] Value value(std::size_t ordinal) const {
        using namespace glifistore;
        const auto logical = static_cast<std::int64_t>(composite ? ordinal / 16 : ordinal);
        switch (key.type) {
        case SqlType::bigint:
            return logical - 32;
        case SqlType::real:
            return static_cast<double>(logical - 32) / 8;
        case SqlType::text:
            return "shared-prefix-" + std::to_string(10'000 + logical);
        case SqlType::boolean:
            return composite ? ordinal >= kWideRows / 2 : ordinal != 0;
        case SqlType::date:
            return take(Date::from_days(static_cast<std::int32_t>(logical - 32)));
        case SqlType::timestamp:
            return take(Timestamp::from_microseconds((logical - 32) * 1'000'000));
        case SqlType::decimal:
            return take(Decimal::from_parts(logical - 32, 2));
        case SqlType::time:
            return take(Time::from_coordinate(logical * 1'000'000));
        case SqlType::time_with_zone:
            return take(TimeWithZone::from_coordinate(logical * 1'000'000));
        case SqlType::timestamp_with_zone:
            return take(TimestampWithZone::from_coordinate((logical - 32) * 1'000'000));
        case SqlType::year_month_interval:
            return take(YearMonthInterval::from_coordinate(logical - 32));
        case SqlType::day_time_interval:
            return take(DayTimeInterval::from_coordinate((logical - 32) * 1'000'000));
        }
        throw std::runtime_error("invalid primary-key type");
    }

    /// Match physical table widths and vary the declared key arity.
    [[nodiscard]] std::string schema() const {
        auto sql = "CREATE TABLE entries (k " + std::string(key.declaration);
        sql += composite ? " NOT NULL" : " PRIMARY KEY";
        sql += ", ord BIGINT NOT NULL, payload BIGINT NOT NULL";
        sql += composite ? ", PRIMARY KEY (k, ord))" : ")";
        return sql;
    }

    [[nodiscard]] std::string_view predicate() const noexcept {
        return composite ? "(k, ord) = (?, ?)" : "k = ?";
    }

    [[nodiscard]] std::array<Value, 2> binding(std::size_t row) const {
        return {value(row), static_cast<std::int64_t>(row)};
    }

    [[nodiscard]] std::size_t key_width() const noexcept {
        return composite ? 2 : 1;
    }
};

/// Reuse exact positional SQL that fits the app's warm statement cache for timed batches.
[[nodiscard]] std::string insert_sql(std::size_t count) {
    std::string statement = "INSERT INTO entries VALUES ";
    for (std::size_t row = 0; row < count; ++row) {
        statement += row != 0 ? ",(?,?,?)" : "(?,?,?)";
    }
    return statement;
}

[[nodiscard]] std::int64_t payload_for(std::size_t row) {
    return static_cast<std::int64_t>(row) * 17 - 900;
}

/// Bind owning values before timing and retain the same three declared types in each row.
[[nodiscard]] std::vector<Value> arguments(const Shape& shape, std::size_t first, std::size_t count) {
    std::vector<Value> values;
    values.reserve(3 * count);
    for (std::size_t row = first; row < first + count; ++row) {
        values.push_back(shape.value(row));
        values.emplace_back(static_cast<std::int64_t>(row));
        values.emplace_back(payload_for(row));
    }
    return values;
}

/// Time the public call through its implicit commit and verify its result outside the interval.
template <class Run> QueryResult observe(std::vector<std::int64_t>& samples, Run&& run) {
    const auto started = Clock::now();
    auto result = run();
    const auto ended = Clock::now();
    samples.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(ended - started).count());
    return take(std::move(result));
}

[[nodiscard]] std::int64_t median(std::vector<std::int64_t>& samples) {
    std::ranges::sort(samples);
    const auto middle = samples.size() / 2;
    require(samples[middle] > 0, "missing or unmeasurable fixture sample");
    if (samples.size() % 2 == 0) {
        return samples[middle - 1] + (samples[middle] - samples[middle - 1]) / 2;
    }
    return samples[middle];
}

/// Verify warmed append batches after independent checked setup.
void measure_append(const Database& db, const Shape& shape, std::vector<std::int64_t>& samples) {
    const auto prefill_batch = shape.small() ? std::size_t{1} : kPrefillBatch;
    const auto prefill = shape.small() ? std::size_t{1} : kPrefill;
    const auto setup = insert_sql(prefill_batch);
    for (std::size_t first = 0; first < prefill; first += prefill_batch) {
        const auto begin = shape.unordered ? prefill - first - prefill_batch : first;
        const auto values = arguments(shape, begin, prefill_batch);
        require(take(db.execute(setup, values)).affected_rows == prefill_batch, "prefill row count");
    }

    const auto batch = shape.small() ? std::size_t{1} : kBatch;
    const auto sql = insert_sql(batch);
    require(sql.size() <= 1'024, "timed append fits the warm parse cache");
    auto first = prefill;
    if (!shape.small()) {
        const auto warm = arguments(shape, first, batch);
        require(take(db.execute(sql, warm)).affected_rows == batch, "warm append row count");
        first += batch;
    }
    const auto repeats = shape.small() ? std::size_t{1} : kAppendSamples;
    for (std::size_t index = 0; index < repeats; ++index, first += batch) {
        const auto values = arguments(shape, first, batch);
        const auto result = observe(samples, [&] { return db.execute(sql, values); });
        require(result.affected_rows == batch && result.rows.empty(), "timed append row count");
    }
}

/// Check the exact typed key, ordinal and payload from an admitted point lookup.
void verify_hit(const QueryResult& result, const std::array<Value, 2>& binding, std::int64_t payload) {
    require(result.rows.size() == 1, "point SELECT row count");
    const auto& row = result.rows.front().values;
    require(row.size() == 3 && row[0] == binding[0] && row[1] == binding[1] && row[2] == Value{payload},
            "point SELECT returned a different typed row");
}

/// Use fixed, spaced hit ordinals and independently known absences.
void measure_points(const Database& db, const Shape& shape, std::vector<std::int64_t>& selects,
                    std::vector<std::int64_t>& updates, std::vector<std::int64_t>& deletes) {
    const auto select = "SELECT k, ord, payload FROM entries WHERE " + std::string(shape.predicate());
    const auto update = "UPDATE entries SET payload = ? WHERE " + std::string(shape.predicate());
    const auto erase = "DELETE FROM entries WHERE " + std::string(shape.predicate());
    const auto active_key = [&](std::size_t sample) {
        return shape.small() ? std::size_t{0} : ((sample + 1) * 523 + 17) % kWideRows;
    };
    const auto missing_key = [&](std::size_t sample) {
        return shape.small() ? std::size_t{1} : kWideRows + sample;
    };
    if (shape.small()) {
        const auto missing = shape.binding(1);
        require(take(db.execute(erase, std::span(missing).first(1))).affected_rows == 1,
                "prepare one live and one absent BOOLEAN key");
    }

    const auto first = shape.binding(active_key(0));
    verify_hit(take(db.query(select, std::span(first).first(shape.key_width()))), first,
               payload_for(active_key(0)));
    for (std::size_t sample = 0; sample < kPointSamples; ++sample) {
        const auto row = active_key(sample);
        const auto hit = shape.binding(row);
        const auto miss = shape.binding(missing_key(sample));
        verify_hit(
            observe(selects, [&] { return db.query(select, std::span(hit).first(shape.key_width())); }), hit,
            payload_for(row));
        require(observe(selects, [&] { return db.query(select, std::span(miss).first(shape.key_width())); })
                    .rows.empty(),
                "known absent SELECT key");
    }

    const auto warm = shape.binding(missing_key(0));
    const std::array<Value, 3> warm_set{std::int64_t{0}, warm[0], warm[1]};
    require(take(db.execute(update, std::span(warm_set).first(shape.key_width() + 1))).affected_rows == 0,
            "known absent warm UPDATE key");
    for (std::size_t sample = 0; sample < kPointSamples; ++sample) {
        const auto hit = shape.binding(active_key(sample));
        const auto miss = shape.binding(missing_key(sample));
        const auto updated = 100'000 + static_cast<std::int64_t>(sample);
        const std::array<Value, 3> hit_set{updated, hit[0], hit[1]};
        const std::array<Value, 3> miss_set{updated, miss[0], miss[1]};
        require(observe(
                    updates,
                    [&] {
                        return db.execute(update, std::span(hit_set).first(shape.key_width() + 1));
                    }).affected_rows == 1,
                "known present UPDATE key");
        require(observe(
                    updates,
                    [&] {
                        return db.execute(update, std::span(miss_set).first(shape.key_width() + 1));
                    }).affected_rows == 0,
                "known absent UPDATE key");
    }
    const auto first_verified = shape.small() ? kPointSamples - 1 : std::size_t{0};
    for (auto sample = first_verified; sample < kPointSamples; ++sample) {
        const auto expected = shape.binding(active_key(sample));
        verify_hit(take(db.query(select, std::span(expected).first(shape.key_width()))), expected,
                   100'000 + static_cast<std::int64_t>(sample));
    }

    const auto warmed_delete = std::span(warm).first(shape.key_width());
    const auto single_insert = insert_sql(1);
    for (std::size_t sample = 0; sample < kPointSamples; ++sample) {
        if (sample == 0 || shape.small()) {
            require(take(db.execute(erase, warmed_delete)).affected_rows == 0,
                    "known absent warm DELETE key");
        }
        const auto key = shape.binding(active_key(sample));
        const auto binding = std::span(key).first(shape.key_width());
        require(observe(deletes, [&] { return db.execute(erase, binding); }).affected_rows == 1,
                "known present DELETE key");
        require(observe(deletes, [&] { return db.execute(erase, binding); }).affected_rows == 0,
                "deleted key becomes absent");
        if (shape.small() && sample + 1 < kPointSamples) {
            const auto restore = arguments(shape, 0, 1);
            require(take(db.execute(single_insert, restore)).affected_rows == 1,
                    "restore the BOOLEAN control");
        }
    }

    for (std::size_t sample = 0; sample < kPointSamples; ++sample) {
        const auto deleted = shape.binding(active_key(sample));
        require(take(db.query(select, std::span(deleted).first(shape.key_width()))).rows.empty(),
                "deleted key stays absent after later mutations");
    }
    const auto rows = take(db.query("SELECT COUNT(*) FROM entries"));
    const auto count = shape.small() ? std::int64_t{0} : static_cast<std::int64_t>(kWideRows - kPointSamples);
    require(rows.rows.size() == 1 && rows.rows.front().values == std::vector<Value>{count},
            "final live row count");
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 3, "usage: primary_key_paths TYPE unary|composite|composite_unordered");
    const auto type = std::ranges::find(kTypes, std::string_view(argv[1]), &KeyType::name);
    const std::string_view arity(argv[2]);
    const bool unordered = arity == "composite_unordered";
    require(type != kTypes.end() && (arity == "unary" || arity == "composite" || unordered),
            "invalid key type or arity");
    const Shape shape{*type, arity != "unary", unordered};
    const auto database = take(Database::open(":memory:", {.max_workers = 1}));
    require(take(database.execute(shape.schema())).affected_rows == 0, "CREATE TABLE result");
    std::vector<std::int64_t> appends;
    std::vector<std::int64_t> selects;
    std::vector<std::int64_t> updates;
    std::vector<std::int64_t> deletes;
    measure_append(database, shape, appends);
    measure_points(database, shape, selects, updates, deletes);
    const auto peak = take(glifistore::platform::benchmark_resident_memory()).peak_bytes;
    std::cout << (shape.small() ? 2 : kWideRows) << ',' << median(appends) << ',' << median(selects) << ','
              << median(updates) << ',' << median(deletes) << ',' << peak << '\n';
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
