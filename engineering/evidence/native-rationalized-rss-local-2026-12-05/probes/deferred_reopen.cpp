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
        return {12, 25'001, 30};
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

/// Prepare all fixtures using the same stable generation and canonical bytes.
void prepare(const std::filesystem::path& path, Shape shape) {
    const auto encoded = take(glifistore::detail::encode_catalog(catalog(shape)));
    require(!std::filesystem::exists(file(path, 0)), "fixture files already exist");
    for (std::size_t index = 0; index < shape.files; ++index) {
        auto storage = take(SnapshotFile::open(file(path, index)));
        take(storage->commit(encoded, 1));
    }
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

/// Isolate open, ordinary reads and the first versus already resident writes.
void observe(const std::filesystem::path& path, Shape shape) {
    std::vector<Database> owners;
    owners.reserve(shape.files);
    auto start = Clock::now();
    for (std::size_t index = 0; index < shape.files; ++index) {
        owners.push_back(take(Database::open(file(path, index), glifistore::DatabaseOptions{1})));
    }
    const auto open_ns = elapsed(start);
    const auto after_open = memory();
    const auto key = static_cast<std::int64_t>(shape.rows);
    start = Clock::now();
    for (std::size_t sample = 0; sample < 31; ++sample) {
        for (const auto& owner : owners) {
            require(read_amount(owner, key) == key - 17, "decoded point differs");
        }
    }
    const auto read_ns = elapsed(start);
    const auto after_reads = memory();
    for (const auto& owner : owners) {
        require(scalar(take(owner.query("SELECT COUNT(*) FROM samples"))) == key, "decoded count differs");
    }

    auto& changed = owners.front();
    const auto change = [&](std::int64_t amount) {
        auto writer = take(changed.begin_transaction());
        require(
            take(writer.execute("UPDATE samples SET amount = ? WHERE id = ?", amount, key)).affected_rows ==
                1,
            "one row should be staged");
        const auto commit_start = Clock::now();
        take(writer.commit());
        return elapsed(commit_start);
    };
    const auto first_commit_ns = change(-123);
    const auto second_commit_ns = change(key - 17);
    require(read_amount(changed, key) == key - 17, "repeat write restores the selected amount");
    owners.clear();
    auto expected = catalog(shape);
    expected.generation = 3;
    auto storage = take(SnapshotFile::open(file(path, 0)));
    const auto recovered = take(storage->read());
    require(recovered.generation == expected.generation &&
                recovered.payload == take(glifistore::detail::encode_catalog(expected)),
            "reopen exposes the exact canonical successor after both commits");
    std::cout << "{\"files\":" << shape.files << ",\"rows_per_file\":" << shape.rows
              << ",\"columns\":" << shape.width << ",\"open_ns\":" << open_ns << ",\"read_ns\":" << read_ns
              << ",\"first_commit_ns\":" << first_commit_ns << ",\"second_commit_ns\":" << second_commit_ns
              << ",\"open_rss\":" << after_open.current << ",\"open_peak\":" << after_open.peak
              << ",\"open_heap\":" << after_open.live << ",\"read_rss\":" << after_reads.current
              << ",\"read_peak\":" << after_reads.peak << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 4) {
        return 2;
    }
    const auto shape = workload(argv[2]);
    const std::string_view command = argv[1];
    if (command == "prepare") {
        prepare(argv[3], shape);
    } else if (command == "observe") {
        observe(argv[3], shape);
    } else {
        return 2;
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
