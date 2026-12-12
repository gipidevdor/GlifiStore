// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "glifistore/sql/parser.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::Result;
using glifistore::SqlType;
using glifistore::Value;
using glifistore::detail::AppendBatch;
using glifistore::detail::DatabaseState;
using glifistore::detail::DeltaRows;
using glifistore::detail::MemoryKeyOrder;
using glifistore::detail::Table;

struct Shape {
    std::size_t rows;
    std::size_t previous;
    bool interleaved;
    bool inverted;
    bool text;
};

Shape shape_for(std::string_view name) {
    if (name == "small") {
        return {96, 96, true, true, false};
    }
    if (name == "boundary") {
        return {2048, 16'384, true, true, false};
    }
    if (name == "ordered") {
        return {4096, 65'536, false, false, false};
    }
    if (name == "interleaved") {
        return {4096, 65'536, true, false, false};
    }
    if (name == "inverted") {
        return {4096, 65'536, true, true, false};
    }
    if (name == "text") {
        return {4096, 65'536, true, true, true};
    }
    throw std::runtime_error("unknown composite append fixture");
}

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

Value key_for(const Shape& shape, std::size_t key) {
    if (shape.text) {
        return "runtime/fixture/composite/long-shared-prefix/" + std::to_string(10'000'000 + key);
    }
    return static_cast<std::int64_t>(key);
}

/// Prepare an exact ordered owner outside timing.
Table prior_table(const Shape& shape) {
    Table table;
    table.columns = {{"k", shape.text ? SqlType::text : SqlType::bigint, false, false},
                     {"tie", SqlType::bigint, false, false}};
    table.primary_key_columns = {0, 1};
    table.delta = DeltaRows(DeltaRows::format_for_schema(table.columns));
    table.delta.reserve(shape.previous, 2);
    for (std::size_t row = 0; row < shape.previous; ++row) {
        const auto key = shape.interleaved ? 2 * row : row;
        table.delta.push_back(glifistore::Row{{key_for(shape, key), std::int64_t{0}}});
    }
    table.composite_key_order = MemoryKeyOrder{.row_count = static_cast<std::uint32_t>(shape.previous)};
    return table;
}

/// Build the statement and parameters before timing its preparation.
std::vector<Value> appending(const Shape& shape) {
    std::vector<Value> parameters;
    parameters.reserve(2 * shape.rows);
    for (std::size_t row = 0; row < shape.rows; ++row) {
        const auto rank = shape.inverted ? shape.rows - row - 1 : row;
        const auto key =
            shape.interleaved ? 2 * (rank * shape.previous / shape.rows) + 1 : shape.previous + rank;
        parameters.push_back(key_for(shape, key));
        parameters.push_back(std::int64_t{0});
    }
    return parameters;
}

/// Check every retained ordinal against independent input coordinates.
void verify(const Shape& shape, const AppendBatch& append) {
    const auto& order = append.composite_key_order;
    if (!order || order->row_count != shape.previous + shape.rows ||
        static_cast<bool>(order->order) != shape.interleaved) {
        throw std::runtime_error("invalid append key order");
    }
    if (!order->order) {
        return;
    }
    std::size_t output = 0;
    std::size_t incoming = 0;
    for (std::size_t old = 0; old < shape.previous; ++old) {
        if ((*order->order)[output++] != old) {
            throw std::runtime_error("mismatched existing ordinal");
        }
        if (incoming < shape.rows && old == incoming * shape.previous / shape.rows) {
            const auto mapped = shape.inverted ? shape.rows - incoming - 1 : incoming;
            if ((*order->order)[output++] != shape.previous + mapped) {
                throw std::runtime_error("mismatched incoming ordinal");
            }
            ++incoming;
        }
    }
    if (output != shape.previous + shape.rows) {
        throw std::runtime_error("incomplete merged ordinal output");
    }
}

void observe(const Shape& shape, std::size_t workers) {
    auto table = prior_table(shape);
    std::string sql = "INSERT INTO bench VALUES (?,?)";
    for (std::size_t row = 1; row < shape.rows; ++row) {
        sql += ",(?,?)";
    }
    const auto parsed = take(glifistore::sql::parse(sql));
    const auto& statement = std::get<glifistore::sql::Insert>(parsed);
    const auto parameters = appending(shape);
    DatabaseState state;
    state.max_workers = workers;
    std::int64_t first = 0;
    std::vector<std::int64_t> warm;
    for (std::size_t repeat = 0; repeat <= 7; ++repeat) {
        const auto started = Clock::now();
#if defined(GLIFISTORE_SERIAL_APPEND_BASELINE)
        auto result = take(glifistore::detail::prepare_catalog_append(table, statement, parameters, true));
#else
        auto result =
            take(glifistore::detail::prepare_catalog_append(table, statement, parameters, true, &state));
#endif
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started).count();
        if (!result) {
            throw std::runtime_error("append fixture declined staged execution");
        }
        verify(shape, *result);
        if (repeat == 0) {
            first = ns;
        } else {
            warm.push_back(ns);
        }
    }
    std::ranges::sort(warm);
    const auto rss = take(glifistore::platform::benchmark_resident_memory());
    std::cout << shape.rows << ',' << workers << ',' << first << ',' << warm[warm.size() / 2] << ','
              << rss.peak_bytes << '\n';
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 3 || (std::string_view(argv[2]) != "1" && std::string_view(argv[2]) != "4")) {
        return 2;
    }
    observe(shape_for(argv[1]), std::string_view(argv[2]) == "4" ? 4 : 1);
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
