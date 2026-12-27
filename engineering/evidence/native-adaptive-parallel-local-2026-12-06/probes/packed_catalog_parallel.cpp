// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using glifistore::Database;
using glifistore::DatabaseOptions;
using glifistore::Result;
using glifistore::SqlType;
using glifistore::Value;
using glifistore::detail::CatalogState;
using glifistore::detail::DatabaseState;
using glifistore::detail::DeltaRows;
using Clock = std::chrono::steady_clock;

struct Shape {
    std::string_view name;
    std::size_t rows;
    std::size_t columns;
};

constexpr std::array kShapes{
    Shape{"short", 2'051, 30},   Shape{"narrow", 131'075, 2}, Shape{"boundary", 16'385, 8},
    Shape{"medium", 32'771, 16}, Shape{"wide", 65'539, 30},   Shape{"large", 131'075, 48},
};
constexpr std::size_t kSamples = 6;
constexpr std::size_t kGeneration = 1;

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

std::int64_t expected(std::size_t row, std::size_t column) noexcept {
    const auto signed_row = static_cast<std::int64_t>(row);
    return column == 1 ? signed_row - 10'000 : signed_row * 37 - static_cast<std::int64_t>(column) * 11;
}

/// Construct an exact fixed-width row fixture outside every observed process.
CatalogState fixture(const Shape& shape) {
    CatalogState catalog;
    catalog.generation = kGeneration;
    auto& table = catalog.tables["packed"];
    std::vector<glifistore::Column> columns;
    columns.reserve(shape.columns);
    for (std::size_t column = 0; column < shape.columns; ++column) {
        columns.push_back(
            {column == 1 ? "id" : "c" + std::to_string(column), SqlType::bigint, column == 1, false});
    }
    table.columns = std::move(columns);
    table.delta = DeltaRows(DeltaRows::format_for_schema(table.columns));
    table.delta.reserve(shape.rows, shape.columns);
    constexpr std::size_t kChunk = 64;
    std::vector<std::int64_t> cells(kChunk * shape.columns);
    for (std::size_t first = 0; first < shape.rows; first += kChunk) {
        const auto count = std::min(kChunk, shape.rows - first);
        for (std::size_t row = 0; row < count; ++row) {
            for (std::size_t column = 0; column < shape.columns; ++column) {
                cells[row * shape.columns + column] = expected(first + row, column);
            }
        }
        table.delta.append_bigints(std::span(cells).first(count * shape.columns), shape.columns);
    }
    return catalog;
}

/// Check all cells in encounter order, separately from the native codec clock.
void verify(const CatalogState& catalog, const Shape& shape) {
    require(catalog.generation == kGeneration && catalog.tables.size() == 1, "decoded catalog identity");
    const auto& table = catalog.tables.at("packed");
    require(table.delta.stores_bigints() && table.delta.size() == shape.rows &&
                table.columns.size() == shape.columns && table.fixed_point_layout &&
                table.fixed_point_layout->primary == 1,
            "decoded packed shape and fixed primary witness");
    for (std::size_t row = 0; row < shape.rows; ++row) {
        const auto cells = table.delta.bigints_at(row);
        require(cells.size() == shape.columns, "decoded row width");
        for (std::size_t column = 0; column < shape.columns; ++column) {
            require(cells[column] == expected(row, column), "decoded native cell");
        }
    }
}

/// Check the reopened engine's cardinality and both ends of a primary-key search.
void verify(const Database& database, const Shape& shape) {
    const auto count = take(database.query("SELECT COUNT(*) FROM packed"));
    require(count.rows.size() == 1 &&
                count.rows.front().values == std::vector<Value>{static_cast<std::int64_t>(shape.rows)},
            "reopened public row count");
    for (const auto row : {std::size_t{0}, shape.rows / 2, shape.rows - 1}) {
        const std::array<Value, 1> key{expected(row, 1)};
        const auto selected = take(database.query("SELECT id, c0 FROM packed WHERE id = ?", key));
        require(selected.rows.size() == 1 &&
                    selected.rows.front().values == std::vector<Value>{expected(row, 1), expected(row, 0)},
                "reopened public point probe");
    }
}

std::vector<std::byte> read_fixture(const char* path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    require(input.good(), "open canonical fixture");
    const auto length = static_cast<std::streamoff>(input.tellg());
    require(length > 0 && length <= 80 * 1024 * 1024, "bounded canonical fixture");
    std::vector<std::byte> bytes(static_cast<std::size_t>(length));
    input.seekg(0);
    require(static_cast<bool>(input.read(reinterpret_cast<char*>(bytes.data()), length)),
            "read complete canonical fixture");
    return bytes;
}

std::filesystem::path database_path(const char* path) {
    std::filesystem::path name(path);
    name += ".gsdb";
    return name;
}

/// Keep the same source compilable against the pre-parallel exact tree.
template <class State>
Result<CatalogState> decode(std::span<const std::byte> bytes, State& state, bool parallel) {
    if constexpr (requires { state.enable_parallel_catalog_codec = parallel; }) {
        state.enable_parallel_catalog_codec = parallel;
        return decode_catalog(bytes, &state);
    } else {
        return glifistore::detail::decode_catalog(bytes);
    }
}

template <class Options> Options options(bool parallel) {
    Options config{.max_workers = 4};
    if constexpr (requires { config.enable_parallel_catalog_codec = parallel; }) {
        config.enable_parallel_catalog_codec = parallel;
    }
    return config;
}

/// Capture first-call and warmed costs separately without including verification in either clock.
template <class Run> void measure(const Shape& shape, std::size_t extent, Run&& run) {
    const auto initial = take(glifistore::platform::benchmark_resident_memory());
    std::array<std::int64_t, kSamples> samples{};
    std::uint64_t first_peak = 0;
    for (std::size_t sample = 0; sample < samples.size(); ++sample) {
        const auto started = Clock::now();
        auto result = run();
        const auto elapsed = Clock::now() - started;
        samples[sample] = std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
        if (sample == 0) {
            first_peak = take(glifistore::platform::benchmark_resident_memory()).peak_bytes;
        }
        verify(take(std::move(result)), shape);
    }
    const auto after = take(glifistore::platform::benchmark_resident_memory());
    std::cout << shape.rows << ',' << shape.columns << ',' << extent << ',' << initial.current_bytes << ','
              << first_peak << ',' << after.peak_bytes;
    for (const auto elapsed : samples) {
        require(elapsed > 0, "codec clock resolution");
        std::cout << ',' << elapsed;
    }
    std::cout << '\n';
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: packed_catalog_parallel SHAPE "
                       "fixture|codec-serial|codec-parallel|file-serial|file-parallel PATH");
    const auto shape = std::ranges::find(kShapes, std::string_view(argv[1]), &Shape::name);
    require(shape != kShapes.end(), "unknown packed shape");
    const std::string_view operation(argv[2]);
    if (operation == "fixture") {
        const auto bytes = take(glifistore::detail::encode_catalog(fixture(*shape)));
        verify(take(glifistore::detail::decode_catalog(bytes)), *shape);
        std::ofstream output(argv[3], std::ios::binary | std::ios::trunc);
        require(static_cast<bool>(output.write(reinterpret_cast<const char*>(bytes.data()),
                                               static_cast<std::streamsize>(bytes.size()))),
                "write canonical codec fixture");
        output.close();
        require(output.good(), "close canonical codec fixture");
        const auto owner = take(glifistore::storage::SnapshotFile::open(database_path(argv[3])));
        const auto committed = owner->commit(bytes, kGeneration);
        if (!committed) {
            throw std::runtime_error(committed.error().message);
        }
        return 0;
    }
    if (operation == "codec-serial" || operation == "codec-parallel") {
        const auto bytes = read_fixture(argv[3]);
        DatabaseState state;
        state.max_workers = 4;
        measure(*shape, bytes.size(), [&] { return decode(bytes, state, operation == "codec-parallel"); });
    } else {
        require(operation == "file-serial" || operation == "file-parallel", "unknown packed codec operation");
        const auto config = options<DatabaseOptions>(operation == "file-parallel");
        const auto path = database_path(argv[3]);
        const auto extent = static_cast<std::size_t>(std::filesystem::file_size(argv[3]));
        measure(*shape, extent, [&] { return Database::open(path, config); });
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
