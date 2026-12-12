// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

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
#include <variant>
#include <vector>

namespace {
using namespace glifistore;
using Clock = std::chrono::steady_clock;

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

using Duration = std::chrono::nanoseconds;

void verify_rows(const Database& database, std::string_view sql, std::int64_t rows, std::int64_t offset) {
    const auto result = take(database.query(sql));
    if (result.rows.size() != static_cast<std::size_t>(rows)) {
        throw std::runtime_error("row count differs from the fixture");
    }
    for (std::size_t ordinal = 0; ordinal < result.rows.size(); ++ordinal) {
        const auto key = static_cast<std::int64_t>(ordinal);
        const auto& cells = result.rows[ordinal].values;
        if (cells.size() != 2 || std::get<std::int64_t>(cells[0]) != key ||
            std::get<std::int64_t>(cells[1]) != key + offset) {
            throw std::runtime_error("row differs from the fixture");
        }
    }
}

/// Times consecutive small appends after one prepared write to the same candidate.
Duration append(std::size_t tables) {
    constexpr std::int64_t rows = 32'768;
    const auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    auto setup = take(database.begin_transaction());
    take(setup.execute("CREATE TABLE sample (id BIGINT NOT NULL, payload BIGINT NOT NULL)"));
    for (std::size_t table = 1; table < tables; ++table) {
        take(setup.execute("CREATE TABLE spare_" + std::to_string(table) + " (id BIGINT NOT NULL)"));
    }
    success(setup.commit());

    auto writer = take(database.begin_transaction());
    constexpr std::string_view insert = "INSERT INTO sample VALUES (?, ?)";
    std::array<Value, 2> args{std::int64_t{0}, std::int64_t{3}};
    take(writer.execute(insert, std::span<const Value>{args}));
    const auto begin = Clock::now();
    for (std::int64_t index = 1; index < rows; ++index) {
        args[0] = index;
        args[1] = index + 3;
        if (take(writer.execute(insert, std::span<const Value>{args})).affected_rows != 1) {
            throw std::runtime_error("append did not insert one row");
        }
    }
    const auto elapsed = std::chrono::duration_cast<Duration>(Clock::now() - begin);
    success(writer.commit());
    verify_rows(database, "SELECT id, payload FROM sample", rows, 3);
    return elapsed;
}

/// Times consolidation after deterministic, untimed setup and checks every output ordinal.
Duration consolidate(std::int64_t rows, bool nullable) {
    constexpr std::int64_t width = 24;
    constexpr std::int64_t batch = 32;
    const auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    std::string schema{"CREATE TABLE sample ("};
    std::string placeholders{"("};
    for (std::int64_t column = 0; column < width; ++column) {
        if (column != 0) {
            schema += ", ";
            placeholders += ", ";
        }
        schema += "v" + std::to_string(column) + (nullable ? " BIGINT" : " BIGINT NOT NULL");
        placeholders += "?";
    }
    take(database.execute(schema + ") STORAGE HYBRID"));
    placeholders += ")";
    std::string insert = "INSERT INTO sample VALUES " + placeholders;
    for (std::int64_t item = 1; item < batch; ++item) {
        insert += ", " + placeholders;
    }

    auto writer = take(database.begin_transaction());
    std::array<Value, static_cast<std::size_t>(width * batch)> values;
    for (std::int64_t first = 0; first < rows; first += batch) {
        std::size_t next = 0;
        for (auto row = first; row < first + batch; ++row) {
            for (std::int64_t column = 0; column < width; ++column) {
                values[next++] = row + column;
            }
        }
        take(writer.execute(insert, std::span<const Value>{values}));
    }
    success(writer.commit());
    auto pinned = take(database.begin_transaction());
    const auto begin = Clock::now();
    success(database.consolidate());
    const auto elapsed = std::chrono::duration_cast<Duration>(Clock::now() - begin);
    const auto visible = take(pinned.query("SELECT COUNT(*) FROM sample"));
    if (std::get<std::int64_t>(visible.rows.front().values.front()) != rows) {
        throw std::runtime_error("pinned snapshot differs from the fixture");
    }
    verify_rows(database, "SELECT v0, v23 FROM sample", rows, width - 1);
    return elapsed;
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) {
        return 2;
    }
    const std::string_view workload = argv[1];
    Duration elapsed{};
    if (workload == "append_128_tables") {
        elapsed = append(128);
    } else if (workload == "append_one_table") {
        elapsed = append(1);
    } else if (workload == "consolidate_large") {
        elapsed = consolidate(32'768, false);
    } else if (workload == "consolidate_nullable") {
        elapsed = consolidate(32'768, true);
    } else if (workload == "consolidate_small") {
        elapsed = consolidate(64, false);
    } else {
        return 2;
    }
    const auto memory = take(glifistore::platform::benchmark_resident_memory());
    std::cout << elapsed.count() << ',' << memory.peak_bytes << '\n';
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
