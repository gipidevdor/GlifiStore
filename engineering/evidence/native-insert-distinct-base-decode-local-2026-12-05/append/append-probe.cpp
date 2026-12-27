// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <sys/resource.h>
#include <vector>

using glifistore::Database;
using glifistore::Result;
using glifistore::Value;
using Clock = std::chrono::steady_clock;

template <class T> T checked(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

void require(bool condition) {
    if (!condition) {
        throw std::runtime_error("append oracle mismatch");
    }
}

struct Batch {
    std::string sql = "INSERT INTO samples VALUES ";
    std::vector<Value> values;

    Batch(std::int64_t start, std::int64_t count) {
        for (auto index = start; index < start + count; ++index) {
            sql += index == start ? "(?, ?)" : ", (?, ?)";
            values.emplace_back(index);
            values.emplace_back(-index);
        }
    }
};

std::int64_t ns(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

// Perform the same checked writes in the timed transaction and in the untimed oracle.
glifistore::Transaction stage(const Database& db, const Batch& batch, std::int64_t rows, std::int64_t added,
                              bool mixed) {
    auto writer = checked(db.begin_transaction());
    if (mixed) {
        require(checked(writer.execute("DELETE FROM samples WHERE id = ?", rows)).affected_rows == 1);
        require(
            checked(writer.execute("UPDATE samples SET payload = ? WHERE id = ?", 987, 1)).affected_rows ==
            1);
    }
    require(checked(writer.execute(batch.sql, std::span<const Value>(batch.values))).affected_rows ==
            static_cast<std::size_t>(added));
    return writer;
}

int main(int argc, char** argv) {
    if (argc != 4) {
        return 2;
    }
    const auto rows = std::stoll(argv[1]);
    const auto added = std::stoll(argv[2]);
    const bool mixed = std::string_view(argv[3]) == "mixed";
    const auto db = checked(Database::open(":memory:", {.max_workers = 1}));
    checked(db.execute("CREATE TABLE samples (id BIGINT PRIMARY KEY, payload BIGINT NOT NULL)"));
    auto seed = checked(db.begin_transaction());
    for (std::int64_t start = 1; start <= rows; start += 256) {
        const Batch batch(start, std::min<std::int64_t>(256, rows + 1 - start));
        checked(seed.execute(batch.sql, std::span<const Value>(batch.values)));
    }
    checked(seed.commit());
    const Batch batch(rows + 1, added);
    const auto start = Clock::now();
    auto writer = stage(db, batch, rows, added, mixed);
    const auto staged = ns(start);
    rusage usage{};
    require(getrusage(RUSAGE_SELF, &usage) == 0);
    const auto undo = Clock::now();
    writer.rollback();
    const auto rolled_back = ns(undo);
    auto oracle = stage(db, batch, rows, added, mixed);
    const auto private_rows = checked(oracle.query("SELECT id, payload FROM samples ORDER BY id"));
    require(private_rows.rows.size() == static_cast<std::size_t>(rows + added - mixed));
    std::int64_t key = 0;
    for (const auto& row : private_rows.rows) {
        ++key;
        if (mixed && key == rows) {
            ++key;
        }
        require(row.values == std::vector<Value>{Value{key}, Value{mixed && key == 1 ? 987 : -key}});
    }
    oracle.rollback();
    const auto published = checked(db.query("SELECT id, payload FROM samples ORDER BY id"));
    require(published.rows.size() == static_cast<std::size_t>(rows));
    key = 0;
    for (const auto& row : published.rows) {
        ++key;
        require(row.values == std::vector<Value>{Value{key}, Value{-key}});
    }
    std::cout << "{\"rows\":" << rows << ",\"appended\":" << added
              << ",\"mixed\":" << (mixed ? "true" : "false") << ",\"staged_ns\":" << staged
              << ",\"rollback_ns\":" << rolled_back << ",\"staging_peak_bytes\":" << usage.ru_maxrss << "}\n";
}
