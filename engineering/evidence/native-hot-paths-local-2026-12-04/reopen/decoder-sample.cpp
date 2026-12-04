// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "glifistore/database.hpp"
#include "glifistore/storage/snapshot_file.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace glifistore;
using namespace glifistore::detail;

namespace {

using Clock = std::chrono::steady_clock;
using Nanoseconds = std::chrono::nanoseconds;

struct Shape {
    std::size_t rows;
    bool keyed;
};

template <typename T> T take(Result<T> result) {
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

void require(bool accepted, std::string_view message) {
    if (!accepted) {
        throw std::runtime_error(std::string(message));
    }
}

Shape parse_shape(std::string_view name) {
    if (name == "small") {
        return {24, true};
    }
    if (name == "native") {
        return {100000, false};
    }
    if (name == "keyed") {
        return {100000, true};
    }
    throw std::invalid_argument("unknown fixture");
}

std::int64_t key(std::size_t row) {
    return static_cast<std::int64_t>(row) - 50000;
}

std::int64_t value(std::size_t row) {
    return static_cast<std::int64_t>(row % 997) - 498;
}

void seed(const std::filesystem::path& path, Shape shape) {
    auto wal = path;
    wal += ".wal";
    require(!std::filesystem::exists(path) && !std::filesystem::exists(wal), "fixture already exists");
    CatalogState source;
    source.generation = 1;
    auto& table = source.tables["samples"];
    table.columns = {{"id", SqlType::bigint, shape.keyed, false}, {"value", SqlType::bigint, false, false}};
    table.delta = DeltaRows(DeltaRows::format_for_schema(table.columns));
    table.delta.reserve(shape.rows, 2);
    for (std::size_t row = 0; row < shape.rows; ++row) {
        if (shape.keyed) {
            table.delta.push_back(Row{{key(row), value(row)}});
        } else {
            const auto cells = table.delta.append_bigints_row(2);
            cells[0] = key(row);
            cells[1] = value(row);
        }
    }
    const auto file = take(storage::SnapshotFile::open(path));
    take(file->commit_owned(storage::Snapshot{1, take(encode_catalog(source))}));
}

void verify(const CatalogState& catalog, const storage::Snapshot& snapshot, Shape shape) {
    const auto& delta = catalog.tables.at("samples").delta;
    require(catalog.generation == snapshot.generation && delta.size() == shape.rows &&
                delta.stores_bigints() != shape.keyed,
            "fixture metadata differs");
    Value scratch;
    for (std::size_t row = 0; row < shape.rows; ++row) {
        require(delta.read_cell(row, 0, scratch) == Value{key(row)} &&
                    delta.read_cell(row, 1, scratch) == Value{value(row)},
                "reopened row differs");
    }
    require(take(encode_catalog(catalog)) == snapshot.payload, "re-encoded bytes differ");
}

void verify(const std::filesystem::path& path, Shape shape) {
    auto db = take(Database::open(path, {.max_workers = 1}));
    const auto output = take(db.query("SELECT id, value FROM samples"));
    require(output.columns == std::vector<std::string>{"id", "value"} && output.rows.size() == shape.rows,
            "SQL result metadata differs");
    for (std::size_t row = 0; row < shape.rows; ++row) {
        require(output.rows[row].values == std::vector<Value>{key(row), value(row)}, "SQL value differs");
    }
}

void measure(const std::filesystem::path& path, Shape shape, std::string_view mode) {
    std::cout << "iteration,reopen_ns\n";
    if (mode == "codec") {
        const auto snapshot = take(take(storage::SnapshotFile::open(path))->read());
        verify(take(decode_catalog(snapshot.payload)), snapshot, shape);
        const auto iterations = shape.rows == 24 ? 81U : 21U;
        for (auto sample = 0U; sample < iterations; ++sample) {
            const auto begin = Clock::now();
            const auto decoded = take(decode_catalog(snapshot.payload));
            const auto elapsed = std::chrono::duration_cast<Nanoseconds>(Clock::now() - begin).count();
            require(decoded.generation == 1 && decoded.tables.at("samples").delta.size() == shape.rows,
                    "measured codec metadata differs");
            std::cout << sample + 1 << ',' << elapsed << '\n';
        }
    } else {
        require(mode == "file", "unknown measurement mode");
        {
            const auto warm = take(Database::open(path, {.max_workers = 1}));
        }
        for (auto sample = 0U; sample < 21U; ++sample) {
            const auto begin = Clock::now();
            const auto reopened = take(Database::open(path, {.max_workers = 1}));
            const auto elapsed = std::chrono::duration_cast<Nanoseconds>(Clock::now() - begin).count();
            std::cout << sample + 1 << ',' << elapsed << '\n';
        }
    }
    require(std::cout.good(), "cannot write measurement");
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: decoder-sample seed|verify|codec|file DATABASE small|native|keyed");
    const std::string_view mode(argv[1]);
    const std::filesystem::path path(argv[2]);
    const auto shape = parse_shape(argv[3]);
    if (mode == "seed") {
        seed(path, shape);
    } else if (mode == "verify") {
        verify(path, shape);
    } else {
        measure(path, shape, mode);
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
