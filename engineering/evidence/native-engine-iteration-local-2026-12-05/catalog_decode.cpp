// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <vector>

namespace {

using glifistore::Column;
using glifistore::SqlType;
using glifistore::detail::CatalogState;
using glifistore::detail::DeltaRows;
using glifistore::detail::Table;

struct Shape {
    std::size_t rows;
    std::size_t width;
    bool broken = false;
};

Shape select(std::string_view name) {
    if (name == "wide") {
        return {32'768, 30};
    }
    if (name == "narrow") {
        return {65'536, 2};
    }
    if (name == "small") {
        return {32, 2};
    }
    if (name == "late_malformed") {
        return {32'768, 30, true};
    }
    throw std::runtime_error("unknown catalog workload");
}

template <class T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Keep the primary sequence ordered and vary every byte in the other columns.
std::int64_t value(std::size_t row, std::size_t column) {
    if (column == 0) {
        return static_cast<std::int64_t>(row) - 65'536;
    }
    return std::bit_cast<std::int64_t>(0x97e28ad56c40f13bULL * ((row + 1) * (column + 3)));
}

std::vector<std::byte> fixture(Shape shape) {
    Table table;
    std::vector<Column> columns;
    for (std::size_t column = 0; column < shape.width; ++column) {
        columns.push_back({"c" + std::to_string(column), SqlType::bigint, column == 0, false});
    }
    table.columns = std::move(columns);
    table.delta = DeltaRows(DeltaRows::Format::bigints);
    table.delta.reserve(shape.rows, shape.width);
    for (std::size_t index = 0; index < shape.rows; ++index) {
        const auto cells = table.delta.append_bigints_row(shape.width);
        for (std::size_t column = 0; column < shape.width; ++column) {
            cells[column] = value(index, column);
        }
    }
    CatalogState source;
    source.generation = 42;
    source.tables.emplace("t", std::move(table));
    return take(glifistore::detail::encode_catalog(source));
}

void verify(const glifistore::Result<CatalogState>& decoded, Shape shape) {
    if (shape.broken) {
        if (decoded || decoded.error().code != glifistore::ErrorCode::corruption ||
            decoded.error().message != "persisted NULL violates schema") {
            throw std::runtime_error("late malformed tag changed diagnostic");
        }
        return;
    }
    if (!decoded || decoded->generation != 42 || decoded->tables.size() != 1) {
        throw std::runtime_error("catalog generation or table extent differs");
    }
    const auto& delta = decoded->tables.at("t").delta;
    if (!delta.stores_bigints() || delta.size() != shape.rows) {
        throw std::runtime_error("catalog representation differs");
    }
    for (std::size_t index = 0; index < shape.rows; ++index) {
        const auto cells = delta.bigints_at(index);
        if (cells.size() != shape.width) {
            throw std::runtime_error("decoded row width differs");
        }
        for (std::size_t column = 0; column < shape.width; ++column) {
            if (cells[column] != value(index, column)) {
                throw std::runtime_error("decoded cell differs");
            }
        }
    }
}

void observe(Shape shape) {
    auto bytes = fixture(shape);
    {
        const auto decoded = glifistore::detail::decode_catalog(bytes);
        verify(decoded, {shape.rows, shape.width});
        if (!decoded || take(glifistore::detail::encode_catalog(*decoded)) != bytes) {
            throw std::runtime_error("decoded catalog is not byte canonical");
        }
    }
    if (shape.broken) {
        bytes[bytes.size() - 9] = std::byte{0};
    }
    std::vector<std::int64_t> durations;
    durations.reserve(13);
    for (unsigned sample = 0; sample < 13; ++sample) {
        const auto start = std::chrono::steady_clock::now();
        const auto decoded = glifistore::detail::decode_catalog(bytes);
        const auto stop = std::chrono::steady_clock::now();
        verify(decoded, shape);
        durations.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count());
    }
    struct rusage usage{};
    if (::getrusage(RUSAGE_SELF, &usage) != 0) {
        throw std::runtime_error("getrusage failed");
    }
    std::cout << bytes.size() << ',' << usage.ru_maxrss;
    for (auto time : durations) {
        std::cout << ',' << time;
    }
    std::cout << '\n';
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) {
        return 2;
    }
    observe(select(argv[1]));
    return 0;
} catch (const std::exception& exception) {

    std::cerr << exception.what() << '\n';
    return 1;
}
