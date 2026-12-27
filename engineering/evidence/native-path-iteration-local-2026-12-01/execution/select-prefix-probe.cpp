#include "glifistore/database.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using glifistore::Database;
using glifistore::DatabaseOptions;
using glifistore::Decimal;
using glifistore::Result;
using glifistore::Value;

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool valid, std::string_view message) {
    if (!valid) {
        throw std::runtime_error(std::string(message));
    }
}

constexpr std::int64_t kRows = 100000;
constexpr std::int64_t kBatch = 125;

void fill(Database& database, bool decimals) {
    take(database.execute(decimals ? "CREATE TABLE rows (id BIGINT, amount DECIMAL(18,3) NOT NULL)"
                                   : "CREATE TABLE rows (id BIGINT NOT NULL)"));
    const auto first = take(Decimal::parse("1.001"));
    const auto second = take(Decimal::parse("1.002"));
    std::string insert = "INSERT INTO rows VALUES ";
    for (std::int64_t row = 0; row < kBatch; ++row) {
        if (row != 0) {
            insert += ',';
        }
        insert += decimals ? "(?,?)" : "(?)";
    }
    auto tx = take(database.begin_transaction());
    for (std::int64_t position = 0; position < kRows; position += kBatch) {
        std::vector<Value> values;
        values.reserve(static_cast<std::size_t>(kBatch) * (decimals ? 2 : 1));
        for (std::int64_t offset = 0; offset < kBatch; ++offset) {
            const auto id = position + offset;
            values.emplace_back(id);
            if (decimals) {
                values.emplace_back(id % 2 == 0 ? first : second);
            }
        }
        require(take(tx.execute(insert, values)).affected_rows == kBatch, "fixture insertion");
    }
    require(tx.commit().has_value(), "fixture commit");
}

int main(int argc, char** argv) try {
    require(argc == 2, "expected case name");
    const std::string_view name = argv[1];
    const bool decimal = name == "decimal";
    const bool empty = decimal || name == "empty";
    const bool control = name == "offset-zero";
    require(empty || control || name == "offset", "unknown case");
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    fill(database, decimal);
    const auto threshold = take(Decimal::parse("1.00100"));
    const auto offset = control ? std::int64_t{0} : kRows - 2;
    const std::array<Value, 1> parameters{decimal ? Value{threshold} : empty ? Value{} : Value{offset}};
    const char* sql = decimal ? "SELECT id FROM rows WHERE amount < ?"
                      : empty ? "SELECT id FROM rows WHERE id = ?"
                              : "SELECT id FROM rows OFFSET ? ROWS FETCH NEXT 2 ROWS ONLY";
    const auto check_result = [&] {
        auto result = take(database.query(sql, parameters));
        require(result.columns == std::vector<std::string>{"id"}, "projection label");
        if (empty) {
            require(result.rows.empty(), "empty SQL result");
        } else {
            require(result.rows.size() == 2 && result.rows[0].values == std::vector<Value>{offset} &&
                        result.rows[1].values == std::vector<Value>{offset + 1},
                    "exact result and ordinal order");
        }
    };
    check_result();
    constexpr std::size_t samples = 50;
    const auto start = std::chrono::steady_clock::now();
    for (std::size_t sample = 0; sample < samples; ++sample) {
        check_result();
    }
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
    std::cout << name << ',' << samples << ',' << elapsed.count() << '\n';
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
