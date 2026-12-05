// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace glifistore;

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

int main() {
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(database.execute("CREATE TABLE cases (id BIGINT PRIMARY KEY, a BIGINT, b BIGINT)"));
    auto writer = take(database.begin_transaction());
    const std::int64_t count = 4096;
    const std::int64_t batch = 128;
    std::string insert = "INSERT INTO cases VALUES (?,?,?)";
    for (std::int64_t row = 1; row < batch; ++row) {
        insert += ",(?,?,?)";
    }
    for (std::int64_t start = 0; start < count; start += batch) {
        std::vector<Value> values;
        values.reserve(static_cast<std::size_t>(3 * batch));
        for (auto index = start; index < start + batch; ++index) {
            const auto first = index % 17;
            const auto second = (index / 17) % 17;
            values.emplace_back(index);
            values.push_back(first > 4 ? Value{} : Value{first});
            values.push_back(second > 4 ? Value{} : Value{second});
        }
        take(writer.execute(insert, std::span<const Value>{values}));
    }
    success(writer.commit());
    for (const bool consolidated : {false, true}) {
        if (consolidated) {
            success(database.consolidate());
        }
        const auto result =
            take(database.query("SELECT id, (a,b) = (2,1) AS r_eq, (a=2 AND b=1) AS s_eq, "
                                "(a,b) <= (2,1) AS r_le, (a<2 OR (a=2 AND b<=1)) AS s_le, "
                                "(a,b) IN ((2,1),(1,2)) AS r_in, ((a=2 AND b=1) OR (a=1 AND b=2)) AS s_in, "
                                "(a,b) IS NULL AS r_null, (a IS NULL AND b IS NULL) AS s_null, "
                                "(a,b) IS NOT DISTINCT FROM (2,1) AS r_nd, "
                                "(a IS NOT DISTINCT FROM 2 AND b IS NOT DISTINCT FROM 1) AS s_nd, "
                                "(a,b) BETWEEN (0,0) AND (2,1) AS r_range, "
                                "((a>0 OR (a=0 AND b>=0)) AND (a<2 OR (a=2 AND b<=1))) AS s_range "
                                "FROM cases ORDER BY id"));
        if (result.rows.size() != static_cast<std::size_t>(count)) {
            throw std::runtime_error("row oracle count mismatch");
        }
        for (std::size_t row = 0; row < result.rows.size(); ++row) {
            const auto& values = result.rows[row].values;
            if (values.front() != Value{static_cast<std::int64_t>(row)}) {
                throw std::runtime_error("row oracle encounter mismatch");
            }
            for (std::size_t field = 1; field < values.size(); field += 2) {
                if (values[field] != values[field + 1]) {
                    throw std::runtime_error("row oracle predicate mismatch");
                }
            }
        }
    }
    std::cout << "Matched 49152 tuple and scalar predicate outcomes across delta and consolidated owners\n";
}
