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
#include <vector>

namespace {
using namespace glifistore;

enum class Query { count, derived, lateral };

struct Shape {
    std::string_view name;
    std::int64_t rows;
    std::size_t participants;
    Query query;
};

constexpr std::array shapes{
    Shape{"count", 65'536, 4, Query::count},       Shape{"small", 32, 4, Query::count},
    Shape{"derived-short", 16, 1, Query::derived}, Shape{"derived-blocks", 2'048, 1, Query::derived},
    Shape{"lateral", 256, 1, Query::lateral},
};

/// Surface the original diagnostic if any fixture step rejects.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(result).value();
}

/// Shape a bounded transaction outside the measured query.
void load(Database& db, const Shape& shape, bool right) {
    const std::string table{right ? "rhs" : "lhs"};
    const bool text = right && shape.query != Query::count;
    take(db.execute("CREATE TABLE " + table + " (k BIGINT PRIMARY KEY" +
                    (text ? ", label TEXT NOT NULL)" : ")")));
    const auto batch = std::min<std::int64_t>(shape.rows, 128);
    if (shape.rows % batch != 0) {
        throw std::runtime_error("unexpected partial fixture batch");
    }
    const std::string_view row_value = text ? "(?,?)" : "(?)";
    std::string insert = "INSERT INTO " + table + " VALUES ";
    for (std::int64_t slot = 0; slot < batch; ++slot) {
        insert += slot != 0 ? "," : "";
        insert += row_value;
    }
    auto writer = take(db.begin_transaction());
    std::vector<Value> values(static_cast<std::size_t>(batch) * (text ? 2U : 1U));
    for (std::int64_t row = 0; row < shape.rows;) {
        std::size_t position = 0;
        for (std::int64_t slot = 0; slot < batch; ++slot) {
            values[position++] = row;
            if (text) {
                values[position++] = std::string(96, static_cast<char>('a' + row % 26));
            }
            ++row;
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

/// Choose an exact count or return owned cells from independent and correlated operands.
std::string_view select_sql(Query query) noexcept {
    switch (query) {
    case Query::count:
        return "SELECT COUNT(*) FROM lhs a JOIN rhs b ON a.k=b.k";
    case Query::derived:
        return "SELECT a.k,b.label FROM (SELECT k FROM lhs) AS a "
               "JOIN (SELECT k,label FROM rhs) AS b ON a.k=b.k ORDER BY a.k";
    case Query::lateral:
        return "SELECT a.k,b.label FROM lhs a LEFT JOIN (seed d CROSS JOIN LATERAL "
               "(SELECT r.label FROM rhs r WHERE r.k=a.k) b) ON TRUE ORDER BY a.k";
    }
    std::unreachable();
}

/// Verify each output position and payload against the generating coordinates.
void verify(const QueryResult& result, const Shape& shape) {
    if (shape.query == Query::count) {
        if (result.rows.size() != 1 || result.rows.front().values != std::vector<Value>{shape.rows}) {
            throw std::runtime_error("incorrect joined cardinality");
        }
        return;
    }
    if (result.rows.size() != static_cast<std::size_t>(shape.rows)) {
        throw std::runtime_error("incorrect joined result extent");
    }
    for (std::int64_t row = 0; row < shape.rows; ++row) {
        const auto values = std::span(result.rows[static_cast<std::size_t>(row)].values);
        const auto expected = static_cast<char>('a' + row % 26);
        if (values.size() != 2 || std::get<std::int64_t>(values[0]) != row) {
            throw std::runtime_error("incorrect joined row ordinal");
        }
        const auto& text = std::get<std::string>(values[1]);
        if (text.size() != 96 ||
            !std::ranges::all_of(text, [expected](char value) { return value == expected; })) {
            throw std::runtime_error("incorrect retained joined payload");
        }
    }
}

/// Time admitted queries in a fresh process with peak RSS around the ownership boundary.
void run(const Shape& shape) {
    auto db = take(Database::open(":memory:", {.max_workers = shape.participants}));
    load(db, shape, false);
    load(db, shape, true);
    if (shape.query == Query::lateral) {
        take(db.execute("CREATE TABLE seed (k BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO seed VALUES (1)"));
    }
    const auto sql = select_sql(shape.query);
    const auto before = take(platform::benchmark_resident_memory());
    verify(take(db.query(sql)), shape);
    verify(take(db.query(sql)), shape);
    std::array<std::int64_t, 9> samples;
    for (auto& sample : samples) {
        const auto start = std::chrono::steady_clock::now();
        auto result = db.query(sql);
        sample =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start)
                .count();
        verify(take(std::move(result)), shape);
    }
    const auto after = take(platform::benchmark_resident_memory());
    std::cout << "{\"left\":" << shape.rows << ",\"right\":" << shape.rows << ",\"count\":" << shape.rows
              << ",\"workers\":" << shape.participants << ",\"peak_before\":" << before.peak_bytes
              << ",\"peak_after\":" << after.peak_bytes << ",\"samples_ns\":[";
    for (std::size_t i = 0; i < samples.size(); ++i) {
        std::cout << (i == 0 ? "" : ",") << samples[i];
    }
    std::cout << "]}\n";
}
} // namespace

/// Select exactly one fresh-process fixture.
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
