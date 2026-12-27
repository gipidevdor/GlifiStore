// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <array>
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
        return {8, 2};
    }
    if (name == "stale_extent") {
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

CatalogState fixture(Shape shape) {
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
    return source;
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
    auto state = fixture(shape);
    const auto encoded = take(glifistore::detail::validate_catalog(state));
    const auto hint = shape.broken ? encoded - 13 : encoded;
    std::array<std::int64_t, 13> elapsed{};
    for (auto& sample : elapsed) {
        const auto start = std::chrono::steady_clock::now();
        const auto bytes = take(glifistore::detail::encode_indexed_catalog(state, hint));
        const auto stop = std::chrono::steady_clock::now();
        if (bytes.size() != encoded) {
            throw std::runtime_error("Encoded extent differs");
        }
        const auto layout = state.tables.at("t").fixed_point_layout;
        if (!layout || layout->stride != shape.width * 9 || layout->primary != 0 ||
            layout->row_begin != encoded - shape.rows * shape.width * 9) {
            throw std::runtime_error("Encoded row extent differs");
        }
        const auto rows = std::span<const std::byte>(bytes).subspan(layout->row_begin);
        for (std::size_t row = 0; row < shape.rows; ++row) {
            for (std::size_t column = 0; column < shape.width; ++column) {
                const auto cell = rows.subspan((row * shape.width + column) * 9).first<9>();
                if (cell.front() != std::byte{1} ||
                    glifistore::core::read_le<std::uint64_t>(cell.subspan<1>()) !=
                        std::bit_cast<std::uint64_t>(value(row, column))) {
                    throw std::runtime_error("Encoded word differs");
                }
            }
        }
        verify(glifistore::detail::decode_catalog(bytes), {shape.rows, shape.width});
        sample = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
    }
    struct rusage usage{};
    if (::getrusage(RUSAGE_SELF, &usage) != 0) {
        throw std::runtime_error("getrusage failed");
    }
    std::cout << encoded << ',' << usage.ru_maxrss;
    for (auto time : elapsed) {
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
