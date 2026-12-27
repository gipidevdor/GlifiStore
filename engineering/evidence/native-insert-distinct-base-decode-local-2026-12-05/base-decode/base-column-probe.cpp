// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>

using namespace glifistore;
using namespace glifistore::detail;

// Timings isolate catalog decoding from fixture generation and verification.
int main(int argc, char** argv) {
    if (argc != 4) {
        return EXIT_FAILURE;
    }
    const auto count = static_cast<std::size_t>(std::strtoull(argv[1], nullptr, 10));
    const std::string_view mode = argv[2];
    const auto delta = static_cast<std::size_t>(std::strtoull(argv[3], nullptr, 10));
    CatalogState source;
    auto& table = source.tables["samples"];
    table.columns = {{"id", SqlType::bigint, mode == "keyed", mode == "nullable"},
                     {"value", SqlType::bigint, false, mode == "nullable"}};
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = count;
    base->columns.resize(2);
    for (std::size_t row = 0; row < count; ++row) {
        const auto key = static_cast<std::int64_t>(row) - static_cast<std::int64_t>(count / 2);
        base->columns[0].emplace_back(key);
        if (mode == "nullable" && row % 3 == 0) {
            base->columns[1].emplace_back(std::monostate{});
        } else {
            base->columns[1].emplace_back(-key);
        }
    }
    table.base = base;
    for (std::size_t row = count; row < count + delta; ++row) {
        const auto cells = table.delta.append_empty_row(2);
        const auto key = static_cast<std::int64_t>(row) - static_cast<std::int64_t>(count / 2);
        cells[0] = key;
        cells[1] = -key;
    }
    const auto encoded = encode_catalog(source);
    if (!encoded) {
        return EXIT_FAILURE;
    }
    for (int repeat = 0; repeat != 23; ++repeat) {
        const auto begin = std::chrono::steady_clock::now();
        const auto opened = decode_catalog(*encoded);
        const auto end = std::chrono::steady_clock::now();
        if (!opened) {
            return EXIT_FAILURE;
        }
        const auto& decoded = opened->tables.at("samples");
        if (!decoded.base || decoded.base->columns != base->columns ||
            decoded.base->ordered_bigint_primary.has_value() != (mode == "keyed") ||
            !std::ranges::equal(decoded.delta.view(), table.delta.view(),
                                [](auto left, auto right) { return std::ranges::equal(left, right); })) {
            return EXIT_FAILURE;
        }
        if (count >= 256) {
            const auto& bound = decoded.base->bigint_bounds.at(0);
            if (!bound.has_value || bound.has_null ||
                bound.minimum != std::get<std::int64_t>(base->columns[0].front()) ||
                bound.maximum != std::get<std::int64_t>(base->columns[0].back())) {
                return EXIT_FAILURE;
            }
        }
        if (repeat >= 3) {
            std::cout << std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count() << '\n';
        }
    }
    return EXIT_SUCCESS;
}
