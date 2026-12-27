// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "glifistore/core/codec.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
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
    std::size_t rows;
    bool text;
};

Shape parse(std::string_view name) {
    if (name == "small") {
        return {1000, true};
    }
    if (name == "text") {
        return {100000, true};
    }
    if (name == "native") {
        return {100000, false};
    }
    throw std::runtime_error("unknown fixture");
}

constexpr std::string_view kExpanded = "a distinctly longer UTF-8 benchmark value!!";

CatalogState fixture(Shape shape) {
    CatalogState catalog;
    catalog.generation = 55;
    auto& table = catalog.tables["samples"];
    table.columns = {{"id", SqlType::bigint, shape.text, false},
                     {"value", shape.text ? SqlType::text : SqlType::bigint, false, false}};
    table.delta = DeltaRows(DeltaRows::format_for_schema(table.columns));
    table.delta.reserve(shape.rows, 2);
    for (std::size_t row = 0; row < shape.rows; ++row) {
        const auto id = static_cast<std::int64_t>(row) + 1;
        if (shape.text) {
            table.delta.push_back(Row{{id, row == 0 ? std::string(kExpanded) : "seed"}});
        } else {
            const auto integers = table.delta.append_bigints_row(2);
            integers[0] = id;
            integers[1] = -id;
        }
    }
    return catalog;
}

void verify(const CatalogState& decoded, Shape shape) {
    const auto& delta = decoded.tables.at("samples").delta;
    require(decoded.generation == 55 && delta.size() == shape.rows && delta.stores_bigints() != shape.text,
            "decoded fixture metadata differs");
    Value scratch;
    for (std::size_t row = 0; row < shape.rows; ++row) {
        const auto id = static_cast<std::int64_t>(row) + 1;
        const auto expected = shape.text ? Value{std::string(row == 0 ? kExpanded : "seed")} : Value{-id};
        require(delta.read_cell(row, 0, scratch) == Value{id} && delta.read_cell(row, 1, scratch) == expected,
                "decoded fixture row differs");
    }
}

void measure(Shape shape) {
    auto catalog = fixture(shape);
    const auto reference = take(encode_catalog(catalog));
    const auto extent = take(validate_catalog(catalog));
    require(reference.size() == extent, "reference extent differs");
    verify(take(decode_catalog(reference)), shape);
    const auto crc = core::crc32c(reference);
    std::cout << "iteration,encode_ns,bytes,crc\n";
    for (unsigned sample = 0; sample < 13; ++sample) {
        const auto begin = Clock::now();
        const auto bytes = take(encode_indexed_catalog(catalog, extent));
        const auto elapsed = std::chrono::duration_cast<Nanoseconds>(Clock::now() - begin).count();
        require(bytes == reference, "indexed payload differs");
        std::cout << sample + 1 << ',' << elapsed << ',' << extent << ',' << crc << '\n';
    }
    require(std::cout.good(), "cannot write observations");
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 2, "usage: encode-catalog small|text|native");
    measure(parse(argv[1]));
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
