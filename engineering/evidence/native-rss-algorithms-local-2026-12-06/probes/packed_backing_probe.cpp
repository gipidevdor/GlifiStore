// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/delta_rows.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
using glifistore::detail::DeltaRows;
using Columns = std::vector<std::vector<std::int64_t>>;

struct Shape {
    std::size_t shards;
    std::size_t rows;
    std::size_t columns;
    bool pin;
};

/// Name independent packed allocation shapes, including a pinned generation and narrow controls.
Shape shape_for(std::string_view name) {
    if (name == "wide") {
        return {24, 32'768, 30, false};
    }
    if (name == "pinned") {
        return {4, 32'768, 30, true};
    }
    if (name == "narrow") {
        return {24, 32'768, 2, false};
    }
    if (name == "short") {
        return {4, 512, 30, false};
    }
    throw std::runtime_error("unknown packed backing fixture");
}

/// Vary signed words by their logical row and column independently of the block layout.
std::int64_t expected(std::size_t row, std::size_t column) noexcept {
    return static_cast<std::int64_t>(row) * 131 - static_cast<std::int64_t>(column) * 53 - 700;
}

/// Match the bulk SQL driver's 32-row append pattern without statement preparation.
DeltaRows load(const Shape& shape, std::vector<std::int64_t>& input) {
    constexpr std::size_t kBatch = 32;
    DeltaRows owner{DeltaRows::Format::bigints};
    owner.reserve(shape.rows, shape.columns);
    for (std::size_t first = 0; first < shape.rows; first += kBatch) {
        for (std::size_t row = 0; row < kBatch; ++row) {
            for (std::size_t column = 0; column < shape.columns; ++column) {
                input[row * shape.columns + column] = expected(first + row, column);
            }
        }
        owner.append_bigints(input, shape.columns);
    }
    return owner;
}

/// Verify every wide output cell and each pinned predecessor in its original packed order.
void verify(const Shape& shape, const Columns& columns, const DeltaRows* pinned) {
    for (std::size_t column = 0; column < shape.columns; ++column) {
        for (std::size_t row = 0; row < shape.rows; ++row) {
            const auto value = expected(row, column);
            if (columns[column][row] != value || (pinned && pinned->bigint_cell_at(row, column) != value)) {
                throw std::runtime_error("packed backing changed a signed cell");
            }
        }
    }
}

/// Isolate block storage reclamation from SQL, durability and production transpose algorithms.
void observe(const Shape& shape) {
    std::vector<DeltaRows> input;
    input.reserve(shape.shards);
    std::vector<std::int64_t> batch(32 * shape.columns);
    const auto started = Clock::now();
    for (std::size_t shard = 0; shard < shape.shards; ++shard) {
        input.push_back(load(shape, batch));
    }
    const auto appended = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
    const auto loaded = glifistore::platform::benchmark_resident_memory();
    const auto pinned = shape.pin ? input : std::vector<DeltaRows>{};
    std::vector<Columns> output;
    output.reserve(shape.shards);
    for (auto& owner : input) {
        auto& columns = output.emplace_back(shape.columns);
        for (std::size_t column = 0; column < shape.columns; ++column) {
            auto& target = columns[column];
            target.reserve(shape.rows);
            std::size_t row = 0;
            while (row < shape.rows) {
                const auto block = owner.bigint_block_at(row);
                for (std::size_t cell = column; cell < block.size(); cell += shape.columns) {
                    target.push_back(block[cell]);
                }
                row += block.size() / shape.columns;
            }
        }
        owner.clear();
    }
    const auto transformed = glifistore::platform::benchmark_resident_memory();
    for (std::size_t shard = 0; shard < shape.shards; ++shard) {
        verify(shape, output[shard], shape.pin ? &pinned[shard] : nullptr);
    }
    if (!loaded || !transformed) {
        throw std::runtime_error("native memory counters unavailable");
    }
    std::cout << shape.shards << ',' << shape.rows << ',' << shape.columns << ',' << appended.count() << ','
              << loaded->current_bytes << ',' << transformed->current_bytes << ',' << transformed->peak_bytes
              << '\n';
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) {
        return 2;
    }
    observe(shape_for(argv[1]));
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
