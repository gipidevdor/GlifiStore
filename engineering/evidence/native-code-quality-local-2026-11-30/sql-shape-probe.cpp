#include "glifistore/database.hpp"
#include <chrono>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

using namespace glifistore;

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

int main(int argc, char** argv) {
    if (argc != 2) {
        return 2;
    }
    const bool star = std::string_view{argv[1]} == "star";
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    std::string schema = "CREATE TABLE shape (c0 BIGINT PRIMARY KEY";
    for (std::size_t column = 1; column < 10000; ++column) {
        schema += ", c" + std::to_string(column) + " BIGINT";
    }
    take(db.execute(schema + ")"));
    take(db.execute("INSERT INTO shape (c0, c9999) VALUES (7, 9), (42, 99)"));
    std::string query = "SELECT *";
    if (!star) {
        for (std::size_t column = 1; column < 32; ++column) {
            query += ", *";
        }
    }
    query += " FROM shape";
    const int iterations = star ? 16 : 1;
    std::chrono::nanoseconds elapsed{};
    for (int iteration = 0; iteration < iterations; ++iteration) {
        const auto start = std::chrono::steady_clock::now();
        const auto result = db.query(query);
        elapsed += std::chrono::steady_clock::now() - start;
        if (!star) {
            if (result || result.error().code != ErrorCode::limit ||
                result.error().message != "projection count exceeds limit") {
                return 1;
            }
            continue;
        }
        if (!result || result->columns.size() != 10000 || result->rows.size() != 2) {
            return 1;
        }
        for (std::size_t column = 0; column < result->columns.size(); ++column) {
            if (result->columns[column] != "c" + std::to_string(column)) {
                return 1;
            }
            for (std::size_t row = 0; row < result->rows.size(); ++row) {
                const auto& values = result->rows[row].values;
                if (values.size() != 10000) {
                    return 1;
                }
                if (column == 0 || column == 9999) {
                    const std::int64_t expected = column == 0 ? (row == 0 ? 7 : 42) : (row == 0 ? 9 : 99);
                    if (values[column] != Value{expected}) {
                        return 1;
                    }
                } else if (!std::holds_alternative<std::monostate>(values[column])) {
                    return 1;
                }
            }
        }
    }
    std::cout << "case=" << argv[1] << " iterations=" << iterations
              << " ns_per_query=" << elapsed.count() / iterations << " exact_oracle=pass\n";
}
