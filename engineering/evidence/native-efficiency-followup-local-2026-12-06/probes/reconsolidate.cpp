// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace {

using glifistore::Database;
using glifistore::Result;
using glifistore::Value;
using Clock = std::chrono::steady_clock;

constexpr std::int64_t kBatch = 64;

/// Unwrap a database operation or stop this observation.
template <class T> T take(Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  if constexpr (!std::is_void_v<T>) {
    return std::move(*result);
  }
}

/// Admit one bounded positive argument.
template <class T> T positive(std::string_view text, T maximum) {
  T value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size() || value <= 0 ||
      value > maximum) {
    throw std::runtime_error("invalid positive integer");
  }
  return value;
}

/// Append bounded prepared batches in increasing key order.
void append(Database &database, std::int64_t first, std::int64_t last) {
  if ((last - first) % kBatch != 0) {
    throw std::runtime_error("rows must be divisible by the batch size");
  }
  std::string sql = "INSERT INTO measures VALUES (?,?)";
  for (std::int64_t row = 1; row < kBatch; ++row) {
    sql += ",(?,?)";
  }
  auto transaction = take(database.begin_transaction());
  std::array<Value, 2 * kBatch> parameters;
  for (auto id = first; id < last; id += kBatch) {
    for (std::size_t row = 0; row < parameters.size() / 2; ++row) {
      const auto key = id + static_cast<std::int64_t>(row);
      parameters[row * 2] = key;
      parameters[row * 2 + 1] = key - 100;
    }
    if (take(transaction.execute(sql, parameters)).affected_rows != kBatch) {
      throw std::runtime_error("incomplete insertion");
    }
  }
  take(transaction.commit());
}

/// Check aggregate values against the independent arithmetic-series oracle.
void verify(const glifistore::QueryResult &result, std::int64_t rows) {
  const std::array<Value, 4> expected{rows * (rows - 201) / 2, -100, rows - 101,
                                      rows};
  if (result.rows.size() != 1 ||
      !std::ranges::equal(result.rows.front().values, expected)) {
    throw std::runtime_error("incorrect reconsolidated result");
  }
}

} // namespace

int main(int argc, char **argv) try {
  if (argc != 3) {
    throw std::runtime_error("expected row and worker counts");
  }
  const auto base = positive<std::int64_t>(argv[1], 1'000'000);
  const auto workers = positive<std::size_t>(argv[2], 16);
  auto database = take(Database::open(":memory:", {.max_workers = workers}));
  take(database.execute("CREATE TABLE measures (id BIGINT PRIMARY KEY, score "
                        "BIGINT NOT NULL) STORAGE COLUMN"));
  append(database, 0, base);
  take(database.consolidate());
  auto predecessor = take(database.begin_transaction());
  append(database, base, base + kBatch);
  const auto start = Clock::now();
  take(database.consolidate());
  const auto end = Clock::now();
  constexpr std::string_view query =
      "SELECT SUM(score), MIN(score), MAX(score), COUNT(*) FROM measures";
  verify(take(predecessor.query(query)), base);
  verify(take(database.query(query)), base + kBatch);
  std::cout << std::chrono::duration_cast<std::chrono::nanoseconds>(end - start)
                   .count()
            << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
