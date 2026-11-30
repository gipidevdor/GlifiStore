#include "glifistore/database.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::Database;
using glifistore::DatabaseOptions;
using glifistore::Result;
using glifistore::Value;

template <typename T> T take(Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  return std::move(*result);
}

void insert(Database &db, std::span<const Value> arguments) {
  std::string statement = "INSERT INTO comparison VALUES (?, ?)";
  for (std::size_t row = 1; row < arguments.size() / 2; ++row) {
    statement += ", (?, ?)";
  }
  take(db.execute(statement, arguments));
}

void measure(Database &db, std::string_view name, std::string_view expression,
             std::int64_t expected) {
  constexpr std::size_t kRepetitions = 128;
  const auto statement =
      "SELECT COUNT(*) FROM comparison WHERE " + std::string(expression);
  const auto verify = [&] {
    const auto result = take(db.query(statement));
    if (result.rows.size() != 1 ||
        take(result.rows[0].get<std::int64_t>(0)).get() != expected) {
      throw std::runtime_error(
          "count differs from the expected fixture cardinality");
    }
  };
  verify();
  const auto begin = std::chrono::steady_clock::now();
  for (std::size_t trial = 0; trial < kRepetitions; ++trial) {
    verify();
  }
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                           std::chrono::steady_clock::now() - begin)
                           .count();
  std::cout << name << ',' << kRepetitions << ',' << elapsed << '\n';
}

void text() {
  auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
  take(db.execute("CREATE TABLE comparison (a TEXT, b TEXT) STORAGE ROW"));
  constexpr std::size_t kRows = 96;
  std::string left(64 * 1024, 'i');
  std::string right = left;
  right.back() = 'h';
  {
    std::vector<Value> arguments;
    arguments.reserve(kRows * 2);
    for (std::size_t row = 0; row < kRows; ++row) {
      arguments.emplace_back(left);
      arguments.emplace_back(row % 2 == 0 ? left : right);
    }
    insert(db, arguments);
  }
  measure(db, "text_equal", "a = b", static_cast<std::int64_t>(kRows / 2));
  measure(db, "text_greater", "a > b", static_cast<std::int64_t>(kRows / 2));
}

void numeric() {
  auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
  take(db.execute("CREATE TABLE comparison (a BIGINT, b BIGINT) STORAGE ROW"));
  constexpr std::int64_t kRows = 2048;
  {
    std::vector<Value> arguments;
    arguments.reserve(static_cast<std::size_t>(kRows * 2));
    for (std::int64_t row = 0; row < kRows; ++row) {
      arguments.emplace_back(row);
      arguments.emplace_back(row + row % 2);
    }
    insert(db, arguments);
  }
  measure(db, "bigint_equal", "a = b", kRows / 2);
}

} // namespace

int main() {
  try {
    text();
    numeric();
    return 0;
  } catch (const std::exception &failure) {
    std::cerr << failure.what() << '\n';
    return 1;
  }
}
