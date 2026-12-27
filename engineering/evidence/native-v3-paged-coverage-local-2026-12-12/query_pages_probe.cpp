// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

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

template <typename T> T take(Result<T> value) {
    if (!value) {
        throw std::runtime_error(value.error().message);
    }
    return std::move(*value);
}

void success(Result<void> value) {
    if (!value) {
        throw std::runtime_error(value.error().message);
    }
}

constexpr std::int64_t kRows = 48'000;
constexpr std::int64_t kBatchRows = 400;
constexpr std::size_t kPayloadBytes = 1'024;

void seed(Database& database) {
    auto writer = take(database.begin_transaction());
    take(writer.execute("CREATE TABLE payload (id BIGINT, body TEXT)"));
    std::string statement = "INSERT INTO payload VALUES ";
    for (std::int64_t row = 0; row < kBatchRows; ++row) {
        statement += row == 0 ? "(?, ?)" : ", (?, ?)";
    }
    std::vector<Value> parameters;
    parameters.reserve(2 * kBatchRows);
    std::string body(kPayloadBytes, 'x');
    for (std::int64_t start = 0; start < kRows; start += kBatchRows) {
        parameters.clear();
        for (std::int64_t row = start; row < start + kBatchRows; ++row) {
            parameters.emplace_back(row);
            body.front() = static_cast<char>('a' + row % 26);
            body.back() = static_cast<char>('z' - row % 26);
            parameters.emplace_back(body);
        }
        const auto inserted = take(writer.execute(statement, parameters));
        if (inserted.affected_rows != kBatchRows) {
            throw std::runtime_error("incorrect batch");
        }
    }
    success(writer.commit());
}

struct Oracle {
    std::int64_t count = 0;
    std::uint64_t digest = 14695981039346656037ULL;

    void consume(std::span<const Row> rows) {
        for (const auto& row : rows) {
            const auto id = std::get<std::int64_t>(row.values[0]);
            const auto& text = std::get<std::string>(row.values[1]);
            if (id != count || text.size() != kPayloadBytes ||
                text.front() != static_cast<char>('a' + id % 26) ||
                text.back() != static_cast<char>('z' - id % 26)) {
                throw std::runtime_error("invalid row");
            }
            for (const char byte : text) {
                digest = (digest ^ static_cast<unsigned char>(byte)) * 1099511628211ULL;
            }
            ++count;
        }
    }
};
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) {
        throw std::runtime_error("expected mode and database path");
    }
    const std::string_view mode = argv[1];
    auto database = take(Database::open(argv[2]));
    if (mode == "seed") {
        seed(database);
        return 0;
    }
    constexpr std::string_view statement = "SELECT id, body FROM payload";
    Oracle oracle;
    if (mode == "owned") {
        oracle.consume(take(database.query(statement)).rows);
    } else if (mode == "paged") {
        auto result = take(database.query_pages(statement));
        while (const auto page = take(result.next())) {
            oracle.consume(*page);
        }
    } else {
        throw std::runtime_error("unknown mode");
    }
    if (oracle.count != kRows) {
        throw std::runtime_error("invalid row count");
    }
    std::cout << oracle.count << ' ' << oracle.digest << '\n';
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
