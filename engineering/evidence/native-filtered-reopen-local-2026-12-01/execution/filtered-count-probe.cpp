#include "glifistore/database.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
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

void require(bool condition) {
    if (!condition) {
        throw std::runtime_error("filtered count differs from the independent expected result");
    }
}

Database populate(std::int64_t rows, std::int64_t batch) {
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    auto transaction = take(database.begin_transaction());
    take(transaction.execute("CREATE TABLE readings (id BIGINT PRIMARY KEY, score BIGINT) STORAGE ROW"));
    std::string sql = "INSERT INTO readings VALUES (?, ?)";
    for (std::int64_t index = 1; index < batch; ++index) {
        sql += ", (?, ?)";
    }
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(batch) * 2);
    for (std::int64_t start = 0; start < rows; start += batch) {
        values.clear();
        for (auto index = start; index < start + batch; ++index) {
            values.emplace_back(index);
            if (index % 2 == 0) {
                values.emplace_back(2 * index + 1);
            } else {
                values.emplace_back(std::monostate{});
            }
        }
        require(take(transaction.execute(sql, std::span<const Value>(values))).affected_rows ==
                static_cast<std::uint64_t>(batch));
    }
    check(transaction.commit());
    return database;
}

void measure(Database& database, std::string_view name, std::string_view sql, std::int64_t rows,
             std::int64_t key, std::optional<std::int64_t> expected, std::size_t iterations) {
    const std::array parameters{Value{key}};
    const auto visit = [&] {
        const auto result = take(database.query(sql, parameters));
        require(result.columns == std::vector<std::string>{"value"});
        if (expected) {
            require(result.rows.size() == 1 && result.rows.front().values == std::vector<Value>{*expected});
        } else {
            require(result.rows.empty());
        }
        return expected.value_or(0);
    };
    static_cast<void>(visit());
    std::uint64_t digest = 0;
    const auto before = Clock::now();
    for (std::size_t index = 0; index < iterations; ++index) {
        digest += static_cast<std::uint64_t>(visit());
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - before);
    require(digest == static_cast<std::uint64_t>(expected.value_or(0)) * iterations);
    std::cout << name << ',' << rows << ',' << iterations << ',' << elapsed.count() << ',' << digest << '\n';
}

} // namespace

int main() try {
    constexpr std::int64_t rows = 100'000;
    auto database = populate(rows, 250);
    constexpr std::string_view required = "SELECT COUNT(id) AS value FROM readings WHERE id >= ?";
    constexpr std::string_view point = "SELECT COUNT(id) AS value FROM readings WHERE id = ?";
    measure(database, "required-range", required, rows, rows / 2, rows / 2, 80);
    measure(database, "required-hit", point, rows, rows / 2, 1, 80);
    measure(database, "required-miss", point, rows, rows, 0, 80);
    measure(database, "nullable-control", "SELECT COUNT(score) AS value FROM readings WHERE id >= ?", rows,
            rows / 2, rows / 4, 80);
    measure(database, "star-control", "SELECT COUNT(*) AS value FROM readings WHERE id >= ?", rows, rows / 2,
            rows / 2, 80);
    auto tiny = populate(4, 4);
    measure(tiny, "tiny-control", required, 4, 2, 2, 10'000);
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
