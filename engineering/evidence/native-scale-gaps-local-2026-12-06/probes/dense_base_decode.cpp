// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string_view>
#include <vector>

namespace {
using namespace glifistore;
using namespace glifistore::detail;
using Clock = std::chrono::steady_clock;

struct Shape {
    std::size_t rows;
    std::size_t width;
    bool malformed = false;
};

/// Select the wide, narrow, below-threshold, and first-rejection controls.
Shape select(std::string_view name) {
    if (name == "wide") {
        return {32'769, 30};
    }
    if (name == "narrow") {
        return {65'537, 2};
    }
    if (name == "small") {
        return {63, 2};
    }
    if (name == "late_malformed") {
        return {32'769, 30, true};
    }
    return {};
}

/// Preserve a signed ordered key and exercise all payload bits in other columns.
std::int64_t value(std::size_t row, std::size_t column) noexcept {
    return column == 0 ? static_cast<std::int64_t>(row) - 65'536
                       : std::bit_cast<std::int64_t>(0x97e28ad56c40f13bULL * ((row + 1) * (column + 3)));
}

/// Derive legal canonical base bytes without measuring fixture construction.
Result<std::vector<std::byte>> fixture(Shape shape) {
    CatalogState source;
    source.generation = 42;
    auto& table = source.tables["t"];
    table.storage = StorageMode::hybrid;
    std::vector<Column> columns;
    for (std::size_t ordinal = 0; ordinal < shape.width; ++ordinal) {
        columns.push_back({"c" + std::to_string(ordinal), SqlType::bigint, ordinal == 0, false});
    }
    table.columns = std::move(columns);
    auto segment = std::make_shared<ColumnSegment>();
    segment->row_count = shape.rows;
    segment->prepare_columns(table.columns);
    for (std::size_t ordinal = 0; ordinal < shape.width; ++ordinal) {
        auto& cells = segment->dense_bigints[ordinal];
        cells.reserve(shape.rows);
        for (std::size_t row = 0; row < shape.rows; ++row) {
            cells.push_back(value(row, ordinal));
        }
    }
    table.base = std::move(segment);
    return encode_catalog(source);
}

/// Check every ordered cell, signed extrema and modular sum after timing.
bool matches(const CatalogState& decoded, Shape shape) {
    if (decoded.generation != 42 || decoded.tables.size() != 1 || !decoded.tables.contains("t")) {
        return false;
    }
    const auto& table = decoded.tables.at("t");
    if (!table.base || !table.delta.empty() || table.fixed_point_layout ||
        table.base->row_count != shape.rows || table.columns.size() != shape.width ||
        table.base->ordered_bigint_primary != 0) {
        return false;
    }
    for (std::size_t ordinal = 0; ordinal < shape.width; ++ordinal) {
        const auto cells = table.base->bigint_cells(ordinal);
        if (cells.size() != shape.rows || !table.base->columns[ordinal].empty()) {
            return false;
        }
        auto minimum = std::numeric_limits<std::int64_t>::max();
        auto maximum = std::numeric_limits<std::int64_t>::min();
        std::uint64_t sum = 0;
        for (std::size_t row = 0; row < shape.rows; ++row) {
            const auto expected = value(row, ordinal);
            if (cells[row] != expected) {
                return false;
            }
            minimum = std::min(minimum, expected);
            maximum = std::max(maximum, expected);
            sum += static_cast<std::uint64_t>(expected);
        }
        if (!table.base->bigint_bounds.empty()) {
            const auto& bounds = table.base->bigint_bounds[ordinal];
            if (!bounds.has_value || bounds.has_null || bounds.minimum != minimum ||
                bounds.maximum != maximum || bounds.modular_sum != sum) {
                return false;
            }
        }
    }
    return shape.rows < 256 ? table.base->bigint_bounds.empty()
                            : table.base->bigint_bounds.size() == shape.width;
}

/// Record the time to decode, with exact fixture and rejection oracles outside the timer.
bool run(Shape shape) {
    auto bytes = fixture(shape);
    if (!bytes) {
        return false;
    }
    {
        const auto decoded = decode_catalog(*bytes);
        if (!decoded || !matches(*decoded, shape)) {
            return false;
        }
        const auto reencoded = encode_catalog(*decoded);
        if (!reencoded || *reencoded != *bytes) {
            return false;
        }
    }
    if (shape.malformed) {
        bytes->at(bytes->size() - 8 - kCatalogBigintCellBytes) = std::byte{0};
    }
    std::array<std::int64_t, 13> elapsed{};
    for (auto& sample : elapsed) {
        const auto start = Clock::now();
        const auto decoded = decode_catalog(*bytes);
        sample = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
        if (shape.malformed ? decoded || decoded.error().code != ErrorCode::corruption ||
                                  decoded.error().message != "persisted NULL violates schema"
                            : !decoded || !matches(*decoded, shape)) {
            return false;
        }
    }
    const auto memory = platform::benchmark_resident_memory();
    if (!memory) {
        return false;
    }
    std::cout << bytes->size() << ',' << memory->peak_bytes;
    for (const auto sample : elapsed) {
        std::cout << ',' << sample;
    }
    std::cout << '\n';
    return true;
}
} // namespace

/// Select one deterministic fixture per process for the paired driver.
int main(int argc, const char* const* argv) {
    if (argc != 2) {
        return 2;
    }
    const auto shape = select(argv[1]);
    return shape.rows != 0 && run(shape) ? 0 : 1;
}
