// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace glifistore;

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void check(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

std::size_t positive(std::string_view text) {
    std::size_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || value == 0) {
        throw std::runtime_error("expected a positive integer");
    }
    return value;
}

std::int64_t key(std::size_t row, std::string_view shape) {
    const auto lane = static_cast<std::int64_t>(row % 8);
    if (shape == "singleton") {
        return -2;
    }
    if (shape == "complete") {
        return lane - 4;
    }
    if (shape == "gapped") {
        return 2 * lane - 7;
    }
    if (shape == "wide") {
        return 16 * lane - 56;
    }
    if (shape == "budget-tail" || shape == "budget-rejection") {
        return row < 32 ? static_cast<std::int64_t>(row % 16) : shape == "budget-tail" ? 0 : 15;
    }
    throw std::runtime_error("unknown key shape");
}

std::map<std::int64_t, std::int64_t> populate(Database& database, std::size_t rows, std::string_view shape) {
    constexpr std::size_t kBatch = 256;
    take(database.execute("CREATE TABLE sample (bucket BIGINT NOT NULL) STORAGE HYBRID"));
    std::array<std::string, 2> statements{"INSERT INTO sample VALUES (?)"};
    statements[1] = statements[0];
    for (std::size_t row = 1; row < kBatch; ++row) {
        statements[1] += ", (?)";
    }
    auto writer = take(database.begin_transaction());
    std::map<std::int64_t, std::int64_t> expected;
    std::array<Value, kBatch> values;
    std::size_t next = 0;
    while (rows - next >= kBatch) {
        for (auto& value : values) {
            const auto group = key(next++, shape);
            value = group;
            ++expected[group];
        }
        take(writer.execute(statements[1], values));
    }
    for (; next < rows; ++next) {
        const auto group = key(next, shape);
        ++expected[group];
        const std::array<Value, 1> value{group};
        take(writer.execute(statements[0], value));
    }
    check(writer.commit());
    return expected;
}

void verify(const QueryResult& result, const std::map<std::int64_t, std::int64_t>& expected) {
    if (result.rows.size() != expected.size()) {
        throw std::runtime_error("wrong group count");
    }
    std::size_t row = 0;
    for (const auto& [group, count] : expected) {
        if (result.rows[row++].values != std::vector<Value>{group, count}) {
            throw std::runtime_error("wrong key, count or output order");
        }
    }
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 5) {
        throw std::runtime_error("usage: probe ROWS SHAPE LAYOUT SAMPLES");
    }
    const auto rows = positive(argv[1]);
    const std::string_view shape = argv[2];
    const std::string_view layout = argv[3];
    const auto samples = positive(argv[4]);
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    const auto expected = populate(database, rows, shape);
    if (layout == "consolidated") {
        check(database.consolidate());
    } else if (layout != "delta") {
        throw std::runtime_error("unknown layout");
    }
    constexpr std::string_view kSql = "SELECT bucket, COUNT(*) FROM sample GROUP BY bucket ORDER BY bucket";
    if (shape == "budget-rejection") {
        const auto result = database.query(kSql);
        if (result || result.error().code != ErrorCode::limit ||
            result.error().message != "statement exceeds 10 million execution steps") {
            throw std::runtime_error("wrong grouping work rejection");
        }
        std::cout << rows << ',' << shape << ',' << layout << ",limit\n";
        return 0;
    }
    for (std::size_t warmup = 0; warmup < 3; ++warmup) {
        verify(take(database.query(kSql)), expected);
    }
    std::cout << rows << ',' << shape << ',' << layout;
    for (std::size_t sample = 0; sample < samples; ++sample) {
        const auto start = std::chrono::steady_clock::now();
        const auto result = take(database.query(kSql));
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
        verify(result, expected);
        std::cout << ',' << elapsed.count();
    }
    std::cout << '\n';
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
