// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {
using namespace glifistore;

enum class KeySchedule { aligned, sparse, skewed };

struct Shape {
    std::string_view name;
    std::int64_t left;
    std::int64_t right;
    std::int64_t expected;
    std::size_t participants;
    KeySchedule schedule = KeySchedule::aligned;
};

constexpr std::array shapes{
    Shape{"balanced", 65'536, 65'536, 65'536, 4},
    Shape{"left-heavy", 262'144, 2'048, 2'048, 4, KeySchedule::sparse},
    Shape{"skewed", 65'536, 32'768, 65'536, 4, KeySchedule::skewed},
    Shape{"serial", 65'536, 65'536, 65'536, 1},
    Shape{"small", 32, 32, 32, 4},
};
constexpr std::string_view sql = "SELECT COUNT(*) FROM lhs a INNER JOIN rhs b ON a.k=b.k";

/// Surface a checked fixture failure before reporting any timing.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(result).value();
}

/// Generate aligned, sparse or duplicate-run keys independently of the query.
std::int64_t fixture_key(const Shape& shape, bool right, std::int64_t row) noexcept {
    if (shape.schedule == KeySchedule::skewed) {
        if (right) {
            return row < 4'096 ? -1 : -2 - row;
        }
        return row < 16 ? -1 : row;
    }
    return shape.schedule == KeySchedule::sparse && right ? row * 128 : row;
}

/// Bound INSERT parameters and commit the fixture before timed operations.
void load(Database& db, const Shape& shape, bool right) {
    const std::string table{right ? "rhs" : "lhs"};
    take(db.execute("CREATE TABLE " + table + " (k BIGINT NOT NULL)"));
    const auto rows = right ? shape.right : shape.left;
    const auto batch = std::min<std::int64_t>(rows, 128);
    if (rows % batch != 0) {
        throw std::runtime_error("unexpected partial fixture batch");
    }
    std::string insert = "INSERT INTO " + table + " VALUES (?)";
    for (std::int64_t slot = 1; slot < batch; ++slot) {
        insert += ",(?)";
    }
    auto writer = take(db.begin_transaction());
    std::vector<Value> values(static_cast<std::size_t>(batch));
    for (std::int64_t row = 0; row < rows;) {
        for (auto& value : values) {
            value = fixture_key(shape, right, row++);
        }
        if (take(writer.execute(insert, std::span<const Value>{values})).affected_rows !=
            static_cast<std::uint64_t>(batch)) {
            throw std::runtime_error("fixture lost rows");
        }
    }
    if (auto committed = writer.commit(); !committed) {
        throw std::runtime_error(committed.error().message);
    }
}

/// Check exact output for every sample and capture the process high-water mark.
void run(const Shape& shape) {
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = shape.participants}));
    load(db, shape, false);
    load(db, shape, true);
    const auto memory_before = take(platform::benchmark_resident_memory());
    const auto verify = [&](const QueryResult& result) {
        if (result.rows.size() != 1 || result.rows.front().values.size() != 1 ||
            !std::holds_alternative<std::int64_t>(result.rows.front().values.front()) ||
            std::get<std::int64_t>(result.rows.front().values.front()) != shape.expected) {
            throw std::runtime_error("join cardinality differs from the independent expected count");
        }
    };
    verify(take(db.query(sql)));
    verify(take(db.query(sql)));
    std::array<std::int64_t, 9> samples;
    for (auto& sample : samples) {
        const auto start = std::chrono::steady_clock::now();
        auto result = db.query(sql);
        sample =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start)
                .count();
        verify(take(std::move(result)));
    }
    const auto memory_after = take(platform::benchmark_resident_memory());
    std::cout << "{\"left\":" << shape.left << ",\"right\":" << shape.right << ",\"count\":" << shape.expected
              << ",\"workers\":" << shape.participants << ",\"peak_before\":" << memory_before.peak_bytes
              << ",\"peak_after\":" << memory_after.peak_bytes << ",\"samples_ns\":[";
    for (std::size_t i = 0; i < samples.size(); ++i) {
        std::cout << (i == 0 ? "" : ",") << samples[i];
    }
    std::cout << "]}\n";
}
} // namespace

/// Run exactly one fresh-process fixture.
int main(int argc, char** argv) try {
    if (argc != 2) {
        return 2;
    }
    const auto shape = std::ranges::find(shapes, std::string_view{argv[1]}, &Shape::name);
    if (shape == shapes.end()) {
        return 2;
    }
    run(*shape);
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
