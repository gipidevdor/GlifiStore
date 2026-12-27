// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
using glifistore::detail::ColumnSegment;
using Memory = glifistore::platform::BenchmarkResidentMemory;
using Snapshot = std::shared_ptr<const ColumnSegment>;

struct Shape {
    std::size_t files;
    std::size_t rows;
    std::size_t width;
    bool keep_reader;
};

/// Pin one full-width predecessor in the control while preserving the same new
/// catalog shape.
Shape shape_for(std::string_view name) {
    if (name == "wide") {
        return {24, 32'768, 30, false};
    }
    if (name == "pinned") {
        return {8, 32'768, 30, true};
    }
    if (name == "narrow") {
        return {24, 32'768, 2, false};
    }
    if (name == "small") {
        return {8, 512, 30, false};
    }
    throw std::runtime_error("unknown dense reclamation fixture");
}

/// Produce a signed value independently from the backing size and allocation
/// mode.
std::int64_t expected(std::size_t row, std::size_t column) noexcept {
    return static_cast<std::int64_t>(row) * 131 - static_cast<std::int64_t>(column) * 53 - 700;
}

/// Construct the native column representation one contiguous vector at a time.
template <bool Reopening> Snapshot build(const Shape& shape) {
    std::unique_ptr<std::byte[]> wire;
    if constexpr (Reopening) {
        // A fresh durable owner reads a checked tagged payload while constructing
        // one catalog.
        const auto wire_bytes = shape.rows * shape.width * 9;
        wire = std::make_unique_for_overwrite<std::byte[]>(wire_bytes);
        std::fill_n(wire.get(), wire_bytes, std::byte{1});
    }
    auto result = std::make_shared<ColumnSegment>();
    result->row_count = shape.rows;
    result->dense_bigints.resize(shape.width);
    for (std::size_t column = 0; column < shape.width; ++column) {
        auto& target = result->dense_bigints[column];
        target.reserve(shape.rows);
        for (std::size_t row = 0; row < shape.rows; ++row) {
            auto value = expected(row, column);
            if constexpr (Reopening) {
                const volatile auto* observed = wire.get();
                value += std::to_integer<std::int64_t>(observed[(row * shape.width + column) * 9]) - 1;
            }
            target.push_back(value);
        }
    }
    return result;
}

/// Check the exact first, intervening and last words in every column outside
/// timing.
void verify(const Shape& shape, const Snapshot& owner) {
    for (std::size_t column = 0; column < shape.width; ++column) {
        const auto values = owner->bigint_cells(column);
        if (values.size() != shape.rows) {
            throw std::runtime_error("dense column changed shape");
        }
        for (std::size_t row = 0; row < shape.rows; ++row) {
            if (values[row] != expected(row, column)) {
                throw std::runtime_error("dense column changed a signed cell");
            }
        }
    }
}

/// Fail the fixture explicitly if one host indicator is unavailable.
Memory sample() {
    const auto current = glifistore::platform::benchmark_resident_memory();
    if (!current) {
        throw std::runtime_error(current.error().message);
    }
    return *current;
}

/// Measure previous and replacement ownership in one process with exact value
/// oracles.
void observe(const Shape& shape) {
    std::vector<Snapshot> owners;
    owners.reserve(shape.files);
    for (std::size_t file = 0; file < shape.files; ++file) {
        owners.push_back(build<false>(shape));
    }
    const auto loaded = sample();
    for (const auto& owner : owners) {
        verify(shape, owner);
    }
    const auto pinned = shape.keep_reader ? owners.front() : Snapshot{};
    owners.clear();
    const auto closed = sample();
    const auto started = Clock::now();
    for (std::size_t file = 0; file < shape.files; ++file) {
        owners.push_back(build<true>(shape));
    }
    const auto rebuild = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
    const auto reopened = sample();
    for (const auto& owner : owners) {
        verify(shape, owner);
    }
    if (pinned) {
        verify(shape, pinned);
    }
    std::cout << shape.files << ',' << shape.rows << ',' << shape.width << ',' << rebuild.count() << ','
              << loaded.current_bytes << ',' << closed.current_bytes << ',' << reopened.current_bytes << ','
              << reopened.peak_bytes << '\n';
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
