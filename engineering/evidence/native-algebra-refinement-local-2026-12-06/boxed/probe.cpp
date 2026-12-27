// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/delta_rows.hpp"
#include "text_keys.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <string_view>
#include <vector>

int main() {
    using namespace glifistore;
    namespace keys = glifistore::bench::text_keys;
    using Clock = std::chrono::steady_clock;
    constexpr std::size_t rows = 100'000;
    constexpr std::size_t target = rows / 3;
    constexpr std::size_t warmup = 128;
    constexpr std::size_t iterations = 2048;
    detail::DeltaRows prepared;
    prepared.reserve(rows, 3);
    for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
        const auto cells = prepared.append_empty_row(3);
        cells[0] = keys::tenant(ordinal);
        cells[1] = keys::code(ordinal, true);
        cells[2] = keys::payload(ordinal);
    }
    const auto pinned = prepared;
    std::vector<std::int64_t> durations;
    durations.reserve(iterations);
    for (std::size_t iteration = 0; iteration < warmup + iterations; ++iteration) {
        auto edited = pinned;
        const auto start = Clock::now();
        const bool erased = edited.erase_one(target);
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
        if (!erased || edited.size() != rows - 1 || pinned.size() != rows ||
            std::get<std::int64_t>(pinned[target][2]) != keys::payload(target) ||
            std::get<std::int64_t>(edited[target - 1][2]) != keys::payload(target - 1) ||
            std::get<std::int64_t>(edited[target][2]) != keys::payload(target + 1) ||
            std::get<std::string>(edited[target][0]) != std::get<std::string>(pinned[target + 1][0]) ||
            std::get<std::string>(edited[target][1]) != std::get<std::string>(pinned[target + 1][1])) {
            return 1;
        }
        if (iteration >= warmup) {
            durations.push_back(elapsed);
        }
    }
    std::ranges::sort(durations);
    std::cout << durations[iterations / 2] << '\n';
}
