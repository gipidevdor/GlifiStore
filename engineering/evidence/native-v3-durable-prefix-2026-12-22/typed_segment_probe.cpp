// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "glifistore/database.hpp"
#include "reference_measurement.hpp"
#include "storage/paged/file.hpp"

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
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace {
using namespace glifistore;
using Clock = std::chrono::steady_clock;
constexpr std::int64_t kWidth = 10;
constexpr std::int64_t kBatch = 64;
constexpr std::size_t kSamples = 5;

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void take(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void require(bool condition, std::string_view diagnostic) {
    if (!condition) {
        throw std::runtime_error(std::string(diagnostic));
    }
}

std::int64_t elapsed(Clock::time_point started) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started).count();
}

std::array<Value, static_cast<std::size_t>(kWidth)> expected(std::int64_t id) {
    const auto signed_day = static_cast<std::int32_t>(id % 3650 - 1825);
    const auto signed_micros = (id % 100'000 - 50'000) * 1'000'000;
    const auto clock = (id * 1'234'567) % 86'400'000'000;
    std::array<Value, static_cast<std::size_t>(kWidth)> values{
        Value{id},
        Value{id % 2 == 0},
        Value{take(Date::from_days(signed_day))},
        Value{take(Timestamp::from_microseconds(signed_micros))},
        Value{take(Decimal::from_parts(id % 1000 - 500, 2))},
        Value{take(Time::from_coordinate(clock))},
        Value{take(TimeWithZone::from_coordinate(clock))},
        Value{take(TimestampWithZone::from_coordinate(signed_micros))},
        Value{take(YearMonthInterval::from_coordinate(id % 240 - 120))},
        Value{take(DayTimeInterval::from_coordinate(signed_micros))},
    };
    for (std::size_t column = 1; column < values.size(); ++column) {
        if ((id + static_cast<std::int64_t>(column)) % 7 == 0) {
            values[column] = Value{};
        }
    }
    return values;
}

void verify(const Row& row, std::int64_t id) {
    const auto wanted = expected(id);
    require(row.values.size() == wanted.size() && std::ranges::equal(row.values, wanted),
            "typed row differs from independent exact coordinates");
    if (const auto* decimal = std::get_if<Decimal>(&row.values[4])) {
        require(decimal->scale() == 2, "typed DECIMAL lost its declared scale");
    }
}

std::string insert_sql(std::int64_t rows) {
    std::string sql = "INSERT INTO sample VALUES ";
    for (std::int64_t row = 0; row < rows; ++row) {
        if (row != 0) {
            sql += ',';
        }
        sql += "(?,?,?,?,?,?,?,?,?,?)";
    }
    return sql;
}

void seed(Transaction& transaction, std::int64_t rows) {
    const auto full_sql = insert_sql(kBatch);
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(kBatch * kWidth));
    for (std::int64_t offset = 0; offset < rows;) {
        const auto count = std::min(kBatch, rows - offset);
        values.clear();
        for (auto id = offset + 1; id <= offset + count; ++id) {
            for (auto& cell : expected(id)) {
                values.push_back(std::move(cell));
            }
        }
        const auto sql = count == kBatch ? full_sql : insert_sql(count);
        require(std::cmp_equal(take(transaction.execute(sql, values)).affected_rows, count),
                "typed fixture insert cardinality differs");
        offset += count;
    }
}

void emit_samples(std::span<const std::int64_t> samples) {
    std::cout << '[';
    bool first = true;
    for (const auto sample : samples) {
        if (!first) {
            std::cout << ',';
        }
        first = false;
        std::cout << sample;
    }
    std::cout << ']';
}

void run(const std::filesystem::path& path, bool consolidate, std::int64_t rows) {
    std::int64_t ready_count = 0;
    for (std::int64_t id = 1; id <= rows; ++id) {
        ready_count += id % 2 == 0 && (id + 1) % 7 != 0 ? 1 : 0;
    }
    constexpr auto schema =
        "CREATE TABLE sample (id BIGINT PRIMARY KEY,ready BOOLEAN,day DATE,stamp TIMESTAMP,"
        "amount DECIMAL(12,2),clock TIME,zone_clock TIME WITH TIME ZONE,"
        "zone_stamp TIMESTAMP WITH TIME ZONE,months INTERVAL YEAR TO MONTH,"
        "duration INTERVAL DAY TO SECOND) STORAGE HYBRID";
    const auto options = DatabaseOptions{.max_workers = 1};
    {
        const auto database = take(Database::open(path, options));
        take(database.execute(schema));
        const auto load_at = Clock::now();
        auto transaction = take(database.begin_transaction());
        seed(transaction, rows);
        const auto load_ns = elapsed(load_at);
        const auto commit_at = Clock::now();
        take(transaction.commit());
        const auto commit_ns = elapsed(commit_at);
        const auto before_layout = std::filesystem::file_size(path);
        const auto before = take(bench::capture_metrics());
        std::int64_t consolidate_ns = 0;
        if (consolidate) {
            const auto started = Clock::now();
            take(database.consolidate());
            consolidate_ns = elapsed(started);
        }
        const auto after = take(bench::capture_metrics());
        require(after.disk_write_bytes >= before.disk_write_bytes, "typed placement I/O counter regressed");
        std::cout << "{\"layout\":\"" << (consolidate ? "consolidated" : "delta") << "\",\"rows\":" << rows
                  << ",\"columns\":" << kWidth << ",\"load_ns\":" << load_ns << ",\"commit_ns\":" << commit_ns
                  << ",\"consolidate_ns\":" << consolidate_ns << ",\"main_before_bytes\":" << before_layout
                  << ",\"main_after_bytes\":" << std::filesystem::file_size(path)
                  << ",\"consolidate_write_bytes\":" << after.disk_write_bytes - before.disk_write_bytes;
    }
    const auto reopened_at = Clock::now();
    {
        const auto database = take(Database::open(path, options));
        const auto reopen_ns = elapsed(reopened_at);
        const auto low = rows / 2;
        const auto high = std::min(rows + 1, low + 128);
        const std::array<Value, 2> window{low, high};
        std::array<std::int64_t, kSamples> count_samples{}, range_samples{}, point_samples{};
        for (std::size_t sample = 0; sample < kSamples; ++sample) {
            auto started = Clock::now();
            auto count = take(database.query("SELECT COUNT(*) FROM sample WHERE ready=TRUE"));
            count_samples[sample] = elapsed(started);
            require(count.rows.at(0).values.at(0) == Value{ready_count}, "typed BOOLEAN filter differs");
            started = Clock::now();
            auto range =
                take(database.query("SELECT * FROM sample WHERE id>=? AND id<? ORDER BY id", window));
            range_samples[sample] = elapsed(started);
            require(std::cmp_equal(range.rows.size(), high - low), "typed range rows differ");
            for (std::size_t index = 0; index < range.rows.size(); ++index) {
                verify(range.rows[index], low + static_cast<std::int64_t>(index));
            }
            const auto key = std::array<Value, 1>{Value{low}};
            started = Clock::now();
            auto point = take(database.query("SELECT * FROM sample WHERE id=?", key));
            point_samples[sample] = elapsed(started);
            require(point.rows.size() == 1, "typed point cardinality differs");
            verify(point.rows.front(), low);
        }
        const auto metrics = take(bench::capture_metrics());
        std::cout << ",\"reopen_ns\":" << reopen_ns << ",\"peak_rss_bytes\":" << metrics.memory.peak_bytes
                  << ",\"count_samples_ns\":";
        emit_samples(count_samples);
        std::cout << ",\"range_samples_ns\":";
        emit_samples(range_samples);
        std::cout << ",\"point_samples_ns\":";
        emit_samples(point_samples);
    }
    {
        const auto file = take(storage::paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 1, "typed probe catalog differs");
        const auto& table = metadata.tables.front().table;
        require(table.consolidated_rows == (consolidate ? static_cast<std::uint64_t>(rows) : 0U),
                "typed placement coordinate differs");
        auto epoch = take(file->pin_root_epoch());
        auto cursor = take(detail::PagedTableCursor::open(std::move(epoch), "sample", *file));
        for (std::int64_t id = 1; id <= rows; ++id) {
            auto row = take(cursor.next());
            require(row.has_value(), "typed durable cursor ended early");
            verify(*row, id);
        }
        require(!take(cursor.next()), "typed durable cursor exceeded the admitted row count");
        std::cout << ",\"physical_segment\":" << (!table.segment_manifest.is_null() ? "true" : "false")
                  << ",\"oracle\":\"all-cells-verified\"}\n";
    }
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: typed_segment_probe delta|consolidated rows path");
    const std::string_view mode(argv[1]);
    require(mode == "delta" || mode == "consolidated", "invalid layout");
    const std::string_view input(argv[2]);
    std::int64_t rows = 0;
    const auto parsed = std::from_chars(input.data(), input.data() + input.size(), rows);
    require(parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() && rows >= 128 &&
                rows <= 100'000,
            "invalid typed probe row count");
    const std::filesystem::path path(argv[3]);
    require(!std::filesystem::exists(path), "probe requires unused private file");
    run(path, mode == "consolidated", rows);
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
