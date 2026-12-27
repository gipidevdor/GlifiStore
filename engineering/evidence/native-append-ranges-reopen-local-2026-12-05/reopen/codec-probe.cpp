// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string_view>

using namespace glifistore;
using namespace glifistore::detail;

// Reuse the same committed catalog bytes for each warm codec invocation.
int main(int argc, char** argv) {
    if (argc != 4) {
        return EXIT_FAILURE;
    }
    const auto rows = static_cast<std::size_t>(std::strtoull(argv[1], nullptr, 10));
    const auto primary = static_cast<std::size_t>(std::strtoull(argv[2], nullptr, 10));
    const bool ordered = std::string_view(argv[3]) == "ordered";
    CatalogState source;
    auto& table = source.tables["samples"];
    table.columns = {{"id", SqlType::bigint, primary == 0, false},
                     {"value", SqlType::bigint, primary == 1, false}};
    for (std::size_t row = 0; row < rows; ++row) {
        const auto key = static_cast<std::int64_t>(row);
        const auto cells = table.delta.append_empty_row(2);
        cells[primary] = key - static_cast<std::int64_t>(rows / 2);
        cells[1 - primary] = -key;
    }
    if (!ordered) {
        std::swap(table.delta.mutable_at(rows - 1)[primary], table.delta.mutable_at(rows - 2)[primary]);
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
        if (decoded.fixed_point_layout.has_value() != ordered || decoded.delta.size() != rows ||
            !std::ranges::equal(decoded.delta.view(), table.delta.view(),
                                [](auto left, auto right) { return std::ranges::equal(left, right); })) {
            return EXIT_FAILURE;
        }
        if (repeat >= 3) {
            const auto nanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin);
            std::cout << nanoseconds.count() << '\n';
        }
    }
}
