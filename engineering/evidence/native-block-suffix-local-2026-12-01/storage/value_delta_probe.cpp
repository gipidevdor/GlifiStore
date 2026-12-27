#include "core/state.hpp"
#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace glifistore;
using namespace glifistore::detail;
using Clock = std::chrono::steady_clock;

namespace {

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool accepted, std::string_view message) {
    if (!accepted) {
        throw std::runtime_error(std::string(message));
    }
}

enum class Kind { native, nullable, keyed, unordered, mixed };

struct Shape {
    std::string_view name;
    std::size_t rows;
    std::size_t width;
    Kind kind;
};

constexpr std::array kShapes{
    Shape{"tiny", 16, 2, Kind::keyed},
    Shape{"nullable", 60001, 2, Kind::nullable},
    Shape{"keyed2", 60001, 2, Kind::keyed},
    Shape{"keyed8", 60001, 8, Kind::keyed},
    Shape{"unordered", 60001, 2, Kind::unordered},
    Shape{"mixed", 60001, 2, Kind::mixed},
    Shape{"native", 60001, 2, Kind::native},
};

bool has_key(const Shape& shape) {
    return shape.kind == Kind::keyed || shape.kind == Kind::unordered;
}

std::int64_t integer(std::size_t row, std::size_t column) {
    const auto value = static_cast<std::int64_t>(row * 67 + column);
    return row % 2 == 0 ? value : -value;
}

Value cell(const Shape& shape, std::size_t row, std::size_t column) {
    if (has_key(shape) && column == 0) {
        const auto key = static_cast<std::int64_t>(row) - 30000;
        return shape.kind == Kind::unordered ? -key : key;
    }
    if (column + 1 == shape.width) {
        if (shape.kind == Kind::nullable && row % 3 == 0) {
            return std::monostate{};
        }
        if (shape.kind == Kind::mixed) {
            return std::string("data_") + std::to_string(row % 3);
        }
    }
    return integer(row, column);
}

CatalogState make_catalog(const Shape& shape) {
    CatalogState source;
    auto& table = source.tables["samples"];
    std::vector<Column> columns;
    for (std::size_t column = 0; column < shape.width; ++column) {
        const bool last_column = column + 1 == shape.width;
        const auto type = shape.kind == Kind::mixed && last_column ? SqlType::text : SqlType::bigint;
        columns.push_back({"v" + std::to_string(column), type, has_key(shape) && column == 0,
                           shape.kind == Kind::nullable && last_column});
    }
    table.columns = std::move(columns);
    table.delta = DeltaRows(DeltaRows::format_for_schema(table.columns));
    table.delta.reserve(shape.rows, shape.width);
    for (std::size_t row = 0; row < shape.rows; ++row) {
        if (shape.kind == Kind::native) {
            const auto values = table.delta.append_bigints_row(shape.width);
            for (std::size_t column = 0; column < shape.width; ++column) {
                values[column] = integer(row, column);
            }
        } else {
            const auto values = table.delta.append_empty_row(shape.width);
            for (std::size_t column = 0; column < shape.width; ++column) {
                values[column] = cell(shape, row, column);
            }
        }
    }
    return source;
}

void check_catalog(const CatalogState& value, const Shape& shape) {
    const auto& table = value.tables.at("samples");
    require(table.delta.size() == shape.rows && table.delta.stores_bigints() == (shape.kind == Kind::native),
            "reopened extent or storage differs");
    Value scratch;
    for (std::size_t row = 0; row < shape.rows; ++row) {
        for (std::size_t column = 0; column < shape.width; ++column) {
            require(table.delta.read_cell(row, column, scratch) == cell(shape, row, column),
                    "reopened cell differs");
        }
    }
}

template <typename Fn>
    requires std::invocable<Fn&>
void measure(const Shape& shape, std::string_view route, std::size_t bytes, std::uint32_t crc,
             std::size_t repetitions, Fn run) {
    std::array<double, 9> samples{};
    for (auto& sample : samples) {
        const auto start = Clock::now();
        for (std::size_t pass = 0; pass < repetitions; ++pass) {
            run();
        }
        sample = std::chrono::duration<double, std::nano>(Clock::now() - start).count() /
                 static_cast<double>(repetitions);
    }
    std::ranges::sort(samples);
    std::cout << shape.name << ',' << route << ',' << samples[samples.size() / 2] << ',' << bytes << ','
              << crc << '\n';
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 1 || argc == 2, "expected optional payload output prefix");
    for (const auto& shape : kShapes) {
        const auto catalog = make_catalog(shape);
        const auto bytes = take(encode_catalog(catalog));
        const auto crc = core::crc32c(bytes);
        require(take(validate_catalog(catalog)) == bytes.size(), "catalog extent differs");
        const auto reopened = take(decode_catalog(bytes));
        check_catalog(reopened, shape);
        require(take(encode_catalog(reopened)) == bytes, "re-encoded bytes differ");
        if (argc == 2) {
            auto path = std::string(argv[1]) + '-' + std::string(shape.name);
            std::ofstream file(path, std::ios::binary);
            file.exceptions(std::ios::failbit | std::ios::badbit);
            file.write(reinterpret_cast<const char*>(bytes.data()),
                       static_cast<std::streamsize>(bytes.size()));
            file.close();
            continue;
        }
        const auto repetitions = shape.rows == 16 ? 800U : 5U;
        measure(shape, "decode", bytes.size(), crc, repetitions, [&] {
            const auto decoded = take(decode_catalog(bytes));
            require(decoded.tables.at("samples").delta.size() == shape.rows, "measured row count differs");
        });
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
