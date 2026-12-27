// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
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
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::Column;
using glifistore::Database;
using glifistore::SqlType;
using glifistore::detail::CatalogState;
using glifistore::detail::DeltaRows;
using glifistore::storage::Snapshot;
using glifistore::storage::SnapshotFile;

struct Shape {
    std::size_t files;
    std::size_t rows;
    std::size_t width;
};

Shape workload(std::string_view name) {
    if (name == "wide") {
        return {8, 20'001, 30};
    }
    if (name == "small") {
        return {1, 1'025, 3};
    }
    if (name == "single") {
        return {1, 25'001, 30};
    }
    throw std::runtime_error("unknown reopen workload");
}

template <class T> T take(glifistore::Result<T> result) {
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

std::filesystem::path file(const std::filesystem::path& directory, std::size_t index) {
    return directory / ("fixture-" + std::to_string(index) + ".gsdb");
}

std::int64_t datum(std::size_t row, std::size_t column) {
    return static_cast<std::int64_t>(row + 1) - static_cast<std::int64_t>(column * 17);
}

CatalogState catalog(Shape shape) {
    CatalogState state;
    state.generation = 1;
    auto& table = state.tables["samples"];
    std::vector<Column> columns{{"id", SqlType::bigint, true, false},
                                {"amount", SqlType::bigint, false, false}};
    for (std::size_t column = columns.size(); column < shape.width; ++column) {
        columns.push_back({"v" + std::to_string(column), SqlType::bigint, false, false});
    }
    table.columns = std::move(columns);
    table.delta = DeltaRows(DeltaRows::Format::bigints);
    for (std::size_t row = 0; row < shape.rows; ++row) {
        auto cells = table.delta.append_bigints_row(shape.width);
        for (std::size_t column = 0; column < shape.width; ++column) {
            cells[column] = datum(row, column);
        }
    }
    return state;
}

std::string insert_text(std::size_t rows, std::size_t width) {
    std::string sql = "INSERT INTO samples VALUES ";
    for (std::size_t row = 0; row < rows; ++row) {
        sql += row == 0 ? "(" : ",(";
        for (std::size_t column = 0; column < width; ++column) {
            sql += column == 0 ? "?" : ",?";
        }
        sql += ')';
    }
    return sql;
}

void stage_rows(glifistore::Transaction& writer, std::size_t first, std::size_t last, Shape shape) {
    constexpr std::size_t batch_limit = 64;
    const auto full_sql = insert_text(batch_limit, shape.width);
    std::vector<glifistore::Value> parameters;
    parameters.reserve(batch_limit * shape.width);
    for (std::size_t offset = first; offset < last;) {
        const auto count = std::min(batch_limit, last - offset);
        parameters.clear();
        for (std::size_t row = offset; row < offset + count; ++row) {
            for (std::size_t column = 0; column < shape.width; ++column) {
                parameters.emplace_back(datum(row, column));
            }
        }
        const auto sql = count == batch_limit ? full_sql : insert_text(count, shape.width);
        auto result = take(writer.execute(sql, std::span<const glifistore::Value>(parameters)));
        require(result.affected_rows == count, "one ordered batch is staged");
        offset += count;
    }
}

std::string create_text(Shape shape) {
    std::string sql = "CREATE TABLE samples (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL";
    for (std::size_t column = 2; column < shape.width; ++column) {
        sql += ", v" + std::to_string(column) + " BIGINT NOT NULL";
    }
    sql += ')';
    return sql;
}

std::int64_t scalar(glifistore::QueryResult rows) {
    require(rows.rows.size() == 1, "expected one result row");
    return take(rows.rows.front().get<std::int64_t>(0)).get();
}

std::int64_t read_amount(const Database& owner, std::int64_t key) {
    const std::array<glifistore::Value, 1> parameters{key};
    return scalar(take(owner.query("SELECT amount FROM samples WHERE id = ?", parameters)));
}

struct Memory {
    std::uint64_t current;
    std::uint64_t peak;
    std::size_t live;
};

Memory memory() {
    malloc_statistics_t stats{};
    malloc_zone_statistics(nullptr, &stats);
    const auto rss = take(glifistore::platform::benchmark_resident_memory());
    return {rss.current_bytes, rss.peak_bytes, stats.size_in_use};
}

std::int64_t elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

/// Keep the loaded SQL owners online through whole and point writes.
void observe(const std::filesystem::path& path, Shape shape) {
    std::vector<Database> owners;
    owners.reserve(shape.files);
    const auto create = create_text(shape);
    std::int64_t load_work_ns = 0;
    std::int64_t load_commit_ns = 0;
    for (std::size_t index = 0; index < shape.files; ++index) {
        auto started = Clock::now();
        auto& owner =
            owners.emplace_back(take(Database::open(file(path, index), glifistore::DatabaseOptions{1})));
        auto writer = take(owner.begin_transaction());
        take(writer.execute(create));
        stage_rows(writer, 0, shape.rows, shape);
        load_work_ns += elapsed(started);
        started = Clock::now();
        take(writer.commit());
        load_commit_ns += elapsed(started);
    }
    const auto loaded = memory();
    const auto key = static_cast<std::int64_t>(shape.rows);
    for (const auto& owner : owners) {
        require(read_amount(owner, key) == key - 17, "decoded point differs");
        require(scalar(take(owner.query("SELECT COUNT(*) FROM samples"))) == key, "decoded count differs");
    }

    auto& changed = owners.front();
    std::uint64_t generation = 1;
    const auto timed_commit = [&](glifistore::Transaction& writer) {
        const auto started = Clock::now();
        take(writer.commit());
        const auto duration = elapsed(started);
        ++generation;
        return duration;
    };
    const auto execute = [&](std::string_view sql, const auto&... arguments) {
        auto writer = take(changed.begin_transaction());
        auto result = take(writer.execute(sql, arguments...));
        return std::pair{result.affected_rows, timed_commit(writer)};
    };

    const auto [sparse_rows, sparse_ns] = execute("UPDATE samples SET amount = ? WHERE id >= ?", -123, key);
    require(sparse_rows == 1 && read_amount(changed, key) == -123, "sparse whole write differs");
    const auto after_sparse = memory();
    const auto extra = std::min<std::size_t>(128, shape.rows);
    std::int64_t growth_ns = 0;
    {
        auto writer = take(changed.begin_transaction());
        stage_rows(writer, shape.rows, shape.rows + extra, shape);
        growth_ns = timed_commit(writer);
    }
    require(scalar(take(changed.query("SELECT COUNT(*) FROM samples"))) ==
                key + static_cast<std::int64_t>(extra),
            "whole growth count differs");
    const auto [removed, shrink_ns] = execute("DELETE FROM samples WHERE id > ?", key);
    require(removed == extra, "whole shrink count differs");
    const auto limit = key / 3;
    const auto [dense_rows, dense_ns] = execute("UPDATE samples SET amount = -321 WHERE id <= ?", limit);
    require(dense_rows == static_cast<std::uint64_t>(limit) && read_amount(changed, 1) == -321,
            "dense whole write differs");
    const auto [restored, dense_restore_ns] =
        execute("UPDATE samples SET amount = id - 17 WHERE id <= ?", limit);
    require(restored == dense_rows && read_amount(changed, 1) == -16, "dense restore differs");

    const auto [point_rows, first_point_ns] =
        execute("UPDATE samples SET amount = ? WHERE id = ?", -124, key);
    const auto [warm_rows, second_point_ns] =
        execute("UPDATE samples SET amount = ? WHERE id = ?", key - 17, key);
    require(point_rows == 1 && warm_rows == 1 && read_amount(changed, key) == key - 17,
            "fixed writes restore the selected amount");
    owners.clear();
    auto expected = catalog(shape);
    expected.generation = generation;
    auto storage = take(SnapshotFile::open(file(path, 0)));
    const auto recovered = take(storage->read());
    require(recovered.generation == expected.generation &&
                recovered.payload == take(glifistore::detail::encode_catalog(expected)),
            "reopen exposes the exact canonical payload after all writes");
    std::cout << "{\"files\":" << shape.files << ",\"rows_per_file\":" << shape.rows
              << ",\"columns\":" << shape.width << ",\"load_work_ns\":" << load_work_ns
              << ",\"load_commit_ns\":" << load_commit_ns << ",\"whole_sparse_ns\":" << sparse_ns
              << ",\"growth_ns\":" << growth_ns << ",\"shrink_ns\":" << shrink_ns
              << ",\"whole_dense_ns\":" << dense_ns << ",\"dense_restore_ns\":" << dense_restore_ns
              << ",\"first_point_ns\":" << first_point_ns << ",\"second_point_ns\":" << second_point_ns
              << ",\"load_rss\":" << loaded.current << ",\"load_peak\":" << loaded.peak
              << ",\"load_heap\":" << loaded.live << ",\"sparse_peak\":" << after_sparse.peak << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) {
        return 2;
    }
    observe(argv[2], workload(argv[1]));
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
