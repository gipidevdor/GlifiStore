// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using glifistore::Database;
using glifistore::DatabaseOptions;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Value;

struct Shape {
    std::string_view name;
    std::size_t rows;
    std::size_t columns;
    std::int64_t stride;
    std::string_view suffix;
    std::size_t offset;
    std::size_t output;
    bool reverse = false;
};

constexpr std::array kShapes{
    Shape{"dense_order", 32'768, 30, 1, " ORDER BY id", 0, 128},
    Shape{"gapped_order", 32'768, 30, 3, " ORDER BY id", 0, 128},
    Shape{"stream_full", 32'768, 30, 1, "", 0, 128},
    Shape{"stream_fetch", 32'768, 30, 1, " OFFSET 5 ROWS FETCH NEXT 16 ROWS ONLY", 5, 16},
    Shape{"stream_exhausted", 32'768, 30, 3, " OFFSET 128 ROWS FETCH NEXT 16 ROWS ONLY", 128, 0},
    Shape{"descending", 32'768, 30, 3, " ORDER BY id DESC", 0, 128, true},
    Shape{"short_order", 32, 3, 1, " ORDER BY id", 0, 8},
};

/// Propagate an unexpected SQL or allocation outcome to the benchmark driver.
template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(result).value();
}

/// Report changed fixture inputs and result mismatches with their exact oracle boundary.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Form a dense or strictly increasing gapped signed primary key and independent payload cells.
std::int64_t cell(const Shape& shape, std::size_t ordinal, std::size_t column) noexcept {
    const auto key =
        (static_cast<std::int64_t>(ordinal) - static_cast<std::int64_t>(shape.rows / 2)) * shape.stride;
    return column == 0 ? key : key * 17 - static_cast<std::int64_t>(column) * 29;
}

/// Load deterministic native cells in complete, checked prepared batches before sampling.
Database prepare(const Shape& shape) {
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    std::string create = "CREATE TABLE ranges (id BIGINT PRIMARY KEY";
    std::string row = "(?";
    for (std::size_t column = 1; column < shape.columns; ++column) {
        create += ", v" + std::to_string(column) + " BIGINT NOT NULL";
        row += ", ?";
    }
    take(database.execute(create + ')'));
    row += ')';
    constexpr std::size_t kBatch = 32;
    require(shape.rows % kBatch == 0, "fixture requires complete batches");
    std::string insert = "INSERT INTO ranges VALUES " + row;
    for (std::size_t offset = 1; offset < kBatch; ++offset) {
        insert += ',' + row;
    }
    auto writer = take(database.begin_transaction());
    std::vector<Value> values(kBatch * shape.columns);
    for (std::size_t first = 0; first < shape.rows; first += kBatch) {
        for (std::size_t index = 0; index < kBatch; ++index) {
            for (std::size_t column = 0; column < shape.columns; ++column) {
                values[index * shape.columns + column] = cell(shape, first + index, column);
            }
        }
        require(take(writer.execute(insert, std::span<const Value>{values})).affected_rows == kBatch,
                "bulk staging rejected an expected row");
    }
    take(writer.commit());
    return database;
}

/// Check every emitted cell against its fixture ordinal independent of SQL execution.
void verify(const QueryResult& result, const Shape& shape, std::size_t first, std::size_t span) {
    require(result.columns.size() == shape.columns && result.columns.front() == "id" &&
                result.rows.size() == shape.output,
            "range changed its exact output shape");
    for (std::size_t index = 0; index < shape.output; ++index) {
        const auto ordinal = first + (shape.reverse ? span - 1 - index : shape.offset + index);
        const auto& row = result.rows[index].values;
        require(row.size() == shape.columns, "range lost a projected cell");
        for (std::size_t column = 0; column < shape.columns; ++column) {
            require(row[column] == Value{cell(shape, ordinal, column)}, "range returned a different cell");
        }
    }
}

/// Measure complete owning query latency and read process peak RSS after checking every result.
void measure(const Shape& shape) {
    using Clock = std::chrono::steady_clock;
    auto database = prepare(shape);
    const auto first = shape.rows / 2 - 3;
    const std::size_t span = shape.rows < 128 ? 8 : 128;
    const std::array<Value, 2> bounds{cell(shape, first, 0), cell(shape, first + span, 0)};
    const auto sql = "SELECT * FROM ranges WHERE id >= ? AND id < ?" + std::string(shape.suffix);
    const auto invoke = [&] { return take(database.query(sql, bounds)); };
    for (std::size_t call = 0; call < 4; ++call) {
        verify(invoke(), shape, first, span);
    }
    std::array<std::int64_t, 24> samples;
    for (auto& sample : samples) {
        const auto started = Clock::now();
        const auto result = invoke();
        sample = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started).count();
        verify(result, shape, first, span);
    }
    const auto memory = take(glifistore::platform::benchmark_resident_memory());
    std::cout << "{\"rows\":" << shape.rows << ",\"columns\":" << shape.columns
              << ",\"output\":" << shape.output << ",\"peak_bytes\":" << memory.peak_bytes
              << ",\"samples_ns\":[";
    for (std::size_t index = 0; index < samples.size(); ++index) {
        if (index != 0) {
            std::cout << ',';
        }
        std::cout << samples[index];
    }
    std::cout << "]}\n";
}
} // namespace

/// Select one bounded fixture and report checked SQL outcome failures.
int main(int argc, const char* const* argv) {
    try {
        if (argc == 2) {
            for (const auto& shape : kShapes) {
                if (shape.name == argv[1]) {
                    measure(shape);
                    return EXIT_SUCCESS;
                }
            }
        }
        std::cerr << "unknown primary range fixture\n";
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
    }
    return EXIT_FAILURE;
}
