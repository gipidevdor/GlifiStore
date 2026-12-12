#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <limits>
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
        throw std::runtime_error("native count differs from the independent expected result");
    }
}

std::int64_t sample(std::int64_t row) {
    if (row % 64 == 63) {
        return std::numeric_limits<std::int64_t>::min();
    }
    if (row % 64 == 0) {
        return std::numeric_limits<std::int64_t>::max();
    }
    return (row * 97) % 29 - 14;
}

Database populate(std::int64_t rows, std::size_t width, std::size_t participants, bool nullable = false) {
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = participants}));
    auto transaction = take(database.begin_transaction());
    std::string ddl = "CREATE TABLE readings (n BIGINT";
    if (!nullable) {
        ddl += " NOT NULL";
    }
    if (width >= 2) {
        ddl += ", m BIGINT NOT NULL";
    }
    if (width >= 3) {
        ddl += ", spare BIGINT NOT NULL";
    }
    take(transaction.execute(ddl + ") STORAGE ROW"));
    const std::string row_clause = width == 3 ? "(?, ?, ?)" : width == 2 ? "(?, ?)" : "(?)";
    std::vector<Value> values;
    constexpr std::int64_t batch = 250;
    values.reserve(static_cast<std::size_t>(batch) * width);
    std::string sql;
    for (std::int64_t start = 0; start < rows; start += batch) {
        sql = "INSERT INTO readings VALUES ";
        values.clear();
        const auto end = std::min(start + batch, rows);
        for (auto row = start; row < end; ++row) {
            if (row != start) {
                sql += ", ";
            }
            sql += row_clause;
            if (nullable && row % 3 == 0) {
                values.emplace_back(std::monostate{});
            } else {
                values.emplace_back(sample(row));
            }
            if (width >= 2) {
                values.emplace_back(sample(row + 10));
            }
            if (width >= 3) {
                values.emplace_back(row);
            }
        }
        const auto result = take(transaction.execute(sql, std::span<const Value>(values)));
        require(result.affected_rows == static_cast<std::uint64_t>(end - start));
    }
    check(transaction.commit());
    return database;
}

void measure(Database& database, std::string_view name, std::string_view sql, std::int64_t rows,
             std::span<const Value> parameters, std::int64_t expected, std::size_t iterations) {
    const std::vector<std::string> names{"value"};
    const std::vector<Value> values{expected};
    const auto visit = [&] {
        const auto result = take(database.query(sql, parameters));
        require(result.columns == names && result.rows.size() == 1 && result.rows.front().values == values);
        return std::get<std::int64_t>(result.rows.front().values[0]);
    };
    static_cast<void>(visit());
    std::uint64_t digest = 0;
    const auto before = Clock::now();
    for (std::size_t index = 0; index < iterations; ++index) {
        digest += static_cast<std::uint64_t>(visit());
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - before);
    require(digest == static_cast<std::uint64_t>(expected) * iterations);
    std::cout << name << ',' << rows << ',' << iterations << ',' << elapsed.count() << ',' << digest << '\n';
}

template <typename Match>
std::int64_t count(std::int64_t rows, Match match, std::int64_t shift = 0, bool nullable = false) {
    std::int64_t result = 0;
    for (std::int64_t row = 0; row < rows; ++row) {
        result += (!nullable || row % 3 != 0) && match(sample(row + shift), std::int64_t{0});
    }
    return result;
}

} // namespace

int main() try {
    constexpr std::int64_t rows = 99'997;
    constexpr std::string_view less = "SELECT COUNT(*) AS value FROM readings WHERE n < ?";
    const std::array<Value, 1> zero{std::int64_t{0}};
    {
        auto database = populate(rows, 1, 1);
        measure(database, "single-less", less, rows, zero, count(rows, std::less<>{}), 110);
        measure(database, "single-present", "SELECT COUNT(n) AS value FROM readings WHERE n IS NOT NULL",
                rows, {}, rows, 110);
    }
    {
        auto database = populate(rows, 2, 1);
        measure(database, "paired-greater", "SELECT COUNT(n) AS value FROM readings WHERE m > ?", rows, zero,
                count(rows, std::greater<>{}, 10), 110);
        measure(database, "paired-equal", "SELECT COUNT(*) AS value FROM readings WHERE m = ?", rows, zero,
                count(rows, std::equal_to<>{}, 10), 110);
    }
    {
        auto database = populate(rows, 2, 4);
        measure(database, "parallel-greater", "SELECT COUNT(n) AS value FROM readings WHERE ? < m", rows,
                zero, count(rows, std::greater<>{}, 10), 110);
    }
    {
        auto database = populate(rows, 3, 1);
        measure(database, "width-fallback", less, rows, zero, count(rows, std::less<>{}), 110);
    }
    {
        auto database = populate(rows, 1, 1, true);
        measure(database, "nullable-fallback", less, rows, zero, count(rows, std::less<>{}, 0, true), 110);
    }
    {
        auto database = populate(63, 1, 1);
        measure(database, "short-fallback", less, 63, zero, count(63, std::less<>{}), 30'000);
    }
    {
        auto database = populate(64, 1, 1);
        measure(database, "first-admitted", less, 64, zero, count(64, std::less<>{}), 30'000);
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
