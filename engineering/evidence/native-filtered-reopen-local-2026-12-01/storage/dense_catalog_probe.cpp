#include "core/state.hpp"
#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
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

struct Shape {
    std::string_view name;
    std::size_t rows;
    std::size_t width;
    bool native;
};

constexpr std::array kShapes{Shape{"tiny", 1, 2, true}, Shape{"native2", 60001, 2, true},
                             Shape{"native8", 60001, 8, true}, Shape{"nullable2", 60001, 2, false}};

std::int64_t integer(std::size_t row, std::size_t column) {
    const auto value = static_cast<std::int64_t>(row * 67 + column);
    return row % 2 == 0 ? value : -value;
}

Value cell(const Shape& shape, std::size_t row, std::size_t column) {
    if (!shape.native && row % 3 == 0 && column + 1 == shape.width) {
        return std::monostate{};
    }
    return integer(row, column);
}

CatalogState make_catalog(const Shape& shape) {
    CatalogState source;
    auto& table = source.tables["samples"];
    std::vector<Column> columns;
    for (std::size_t column = 0; column < shape.width; ++column) {
        columns.push_back({"v" + std::to_string(column), SqlType::bigint, false,
                           !shape.native && column + 1 == shape.width});
    }
    table.columns = std::move(columns);
    table.delta = DeltaRows(DeltaRows::format_for_schema(table.columns));
    table.delta.reserve(shape.rows, shape.width);
    for (std::size_t row = 0; row < shape.rows; ++row) {
        if (shape.native) {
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
    require(table.delta.size() == shape.rows && table.delta.stores_bigints() == shape.native,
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
        auto repetitions = shape.rows == 1 ? 3000U : 3U;
        measure(shape, "count", bytes.size(), crc, repetitions,
                [&] { require(take(validate_catalog(catalog)) == bytes.size(), "measured extent differs"); });
        measure(shape, "encode", bytes.size(), crc, repetitions, [&] {
            const auto encoded = take(encode_catalog(catalog, bytes.size()));
            require(encoded.size() == bytes.size() && encoded.back() == bytes.back(),
                    "measured payload extent or final byte differs");
        });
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
