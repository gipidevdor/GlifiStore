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
#include <memory>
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

enum class Layout { packed, dense, mixed };

struct Shape {
    std::string_view name;
    std::size_t rows;
    std::size_t columns;
    Layout layout = Layout::packed;

    [[nodiscard]] std::size_t primary() const noexcept {
        return columns == 1 ? 0 : 1;
    }

    [[nodiscard]] bool nullable(std::size_t column) const noexcept {
        return layout == Layout::mixed && column % 7 == 5;
    }
};

constexpr std::array kShapes{
    Shape{"short", 2'051, 30},
    Shape{"narrow", 131'075, 2},
    Shape{"boundary", 16'385, 8},
    Shape{"medium", 32'771, 16},
    Shape{"wide", 65'539, 30},
    Shape{"large", 131'075, 48},
    Shape{"base-tall-short", 65'537, 1, Layout::dense},
    Shape{"base-tall-min", 131'075, 1, Layout::dense},
    Shape{"base-tall", 524'291, 1, Layout::dense},
    Shape{"base-short", 2'051, 30, Layout::dense},
    Shape{"base-wide", 32'771, 30, Layout::dense},
    Shape{"base-mixed", 32'771, 30, Layout::mixed},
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
        columns.push_back({column == shape.primary() ? "id" : "c" + std::to_string(column), SqlType::bigint,
                           column == shape.primary(), shape.nullable(column)});
    }
    table.columns = std::move(columns);
    if (shape.layout != Layout::packed) {
        auto base = std::make_shared<glifistore::detail::ColumnSegment>();
        base->row_count = shape.rows;
        base->prepare_columns(table.columns);
        for (std::size_t column = 0; column < shape.columns; ++column) {
            if (shape.nullable(column)) {
                auto& cells = base->columns[column];
                cells.reserve(shape.rows);
                for (std::size_t row = 0; row < shape.rows; ++row) {
                    cells.push_back(row % 2 == 0 ? Value{expected(row, column)} : Value{});
                }
            } else {
                auto& cells = base->dense_bigints[column];
                cells.reserve(shape.rows);
                for (std::size_t row = 0; row < shape.rows; ++row) {
                    cells.push_back(expected(row, column));
                }
            }
        }
        table.base = std::move(base);
        return catalog;
    }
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
    if (shape.layout != Layout::packed) {
        require(table.base && table.base->row_count == shape.rows && table.delta.empty() &&
                    table.columns.size() == shape.columns &&
                    table.base->ordered_bigint_primary == shape.primary(),
                "decoded base layout and key witness");
        for (std::size_t column = 0; column < shape.columns; ++column) {
            if (shape.nullable(column)) {
                const auto& cells = table.base->columns[column];
                require(cells.size() == shape.rows, "decoded boxed base column extent");
                for (std::size_t row = 0; row < shape.rows; ++row) {
                    require(cells[row] == (row % 2 == 0 ? Value{expected(row, column)} : Value{}),
                            "decoded boxed base cell");
                }
            } else {
                const auto cells = table.base->bigint_cells(column);
                require(cells.size() == shape.rows, "decoded dense base column extent");
                for (std::size_t row = 0; row < shape.rows; ++row) {
                    require(cells[row] == expected(row, column), "decoded dense base cell");
                }
            }
        }
        return;
    }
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

/// Check the reopened engine's cardinality and both ends of a primary-key
/// search.
void verify(const Database& database, const Shape& shape) {
    const auto count = take(database.query("SELECT COUNT(*) FROM packed"));
    require(count.rows.size() == 1 &&
                count.rows.front().values == std::vector<Value>{static_cast<std::int64_t>(shape.rows)},
            "reopened public row count");
    for (const auto row : {std::size_t{0}, shape.rows / 2, shape.rows - 1}) {
        const std::array<Value, 1> key{expected(row, shape.primary())};
        const auto selected =
            take(database.query(shape.columns == 1 ? "SELECT id FROM packed WHERE id = ?"
                                                   : "SELECT id, c0 FROM packed WHERE id = ?",
                                key));
        const auto expected_values = shape.columns == 1
                                         ? std::vector<Value>{expected(row, 0)}
                                         : std::vector<Value>{expected(row, 1), expected(row, 0)};
        require(selected.rows.size() == 1 && selected.rows.front().values == expected_values,
                "reopened public point probe");
    }
}

/// Verify the checked storage owner separately from the catalog decoder.
void verify(const std::unique_ptr<glifistore::storage::SnapshotFile>& owner, const Shape& shape) {
    const auto snapshot = take(owner->layout());
    const auto cells = shape.rows * shape.columns;
    const auto nulls = shape.layout == Layout::mixed ? shape.rows / 2 * (shape.columns / 7) : 0;
    require(snapshot.generation == kGeneration && snapshot.payload_bytes >= cells * 9 - nulls * 8,
            "storage open verifies the expected canonical root and payload");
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

template <class Options> Options options(std::size_t participants, bool codec, bool checksum) {
    Options config{.max_workers = participants};
    if constexpr (requires { config.enable_parallel_catalog_codec = codec; }) {
        config.enable_parallel_catalog_codec = codec;
    }
    config.enable_parallel_snapshot_checksum = checksum;
    return config;
}

/// Capture first-call and warmed costs separately without including
/// verification in either clock.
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
                       "fixture|codec-serial|codec-parallel|file-serial|file-"
                       "parallel|file-codec-only|file-"
                       "checksum-only|storage-serial|storage-parallel PATH");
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
        state.max_workers = operation == "codec-parallel" ? 4 : 1;
        measure(*shape, bytes.size(), [&] { return decode(bytes, state, operation == "codec-parallel"); });
    } else if (operation == "storage-serial" || operation == "storage-parallel") {
        const auto path = database_path(argv[3]);
        const auto extent = static_cast<std::size_t>(std::filesystem::file_size(argv[3]));
        measure(*shape, extent, [&] { return glifistore::storage::SnapshotFile::open(path); });
    } else {
        const bool serial = operation == "file-serial";
        const bool codec = operation == "file-parallel" || operation == "file-codec-only";
        const bool checksum = operation == "file-parallel" || operation == "file-checksum-only";
        require(serial || codec || checksum, "unknown packed codec operation");
        const auto config = options<DatabaseOptions>(serial ? 1U : 4U, codec, checksum);
        const auto path = database_path(argv[3]);
        const auto extent = static_cast<std::size_t>(std::filesystem::file_size(argv[3]));
        measure(*shape, extent, [&] { return Database::open(path, config); });
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
