#include "glifistore/database.hpp"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace {

using Clock = std::chrono::steady_clock;

std::size_t number(std::string_view word) {
  std::size_t result = 0;
  const auto conversion =
      std::from_chars(word.data(), word.data() + word.size(), result);
  if (conversion.ec != std::errc{} ||
      conversion.ptr != word.data() + word.size()) {
    throw std::runtime_error("expected positive benchmark dimension");
  }
  return result;
}

template <typename T> T take(glifistore::Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  return std::move(*result);
}

void verify(const glifistore::QueryResult &result, std::size_t width) {
  if (result.columns.size() != width || result.rows.size() != 2 ||
      result.rows[0].values.size() != width ||
      result.rows[1].values.size() != width ||
      std::get<std::int64_t>(result.rows[0].values[0]) != 42 ||
      std::get<std::int64_t>(result.rows[1].values[0]) != 7) {
    throw std::runtime_error("ordered projection shape or first key differs");
  }
  for (std::size_t column = 0; column < width; ++column) {
    if (result.columns[column] != "c" + std::to_string(column) ||
        (column != 0 && (!std::holds_alternative<std::monostate>(
                             result.rows[0].values[column]) ||
                         !std::holds_alternative<std::monostate>(
                             result.rows[1].values[column])))) {
      throw std::runtime_error(
          "ordered projection differs from exact reference");
    }
  }
}

} // namespace

int main(int argc, char *argv[]) {
  try {
    if (argc != 4) {
      return 1;
    }
    const auto width = number(argv[1]);
    const auto keys = number(argv[2]);
    const auto iterations = number(argv[3]);
    if (width == 0 || width > 10'000 || keys == 0 || keys > width ||
        iterations == 0 || iterations > 500) {
      return 1;
    }
    auto database =
        take(glifistore::Database::open(":memory:", {.max_workers = 1}));
    std::string schema = "CREATE TABLE rows (c0 BIGINT PRIMARY KEY";
    for (std::size_t column = 1; column < width; ++column) {
      schema += ", c" + std::to_string(column) + " BIGINT";
    }
    take(database.execute(schema + ")"));
    take(database.execute("INSERT INTO rows (c0) VALUES (7), (42)"));
    std::string sql = "SELECT * FROM rows ORDER BY c0 DESC";
    for (std::size_t key = 1; key < keys; ++key) {
      sql += ", c" + std::to_string(width - key);
    }
    verify(take(database.query(sql)), width);
    std::chrono::nanoseconds elapsed{};
    for (std::size_t iteration = 0; iteration < iterations; ++iteration) {
      const auto begin = Clock::now();
      auto answer = database.query(sql);
      elapsed += std::chrono::duration_cast<std::chrono::nanoseconds>(
          Clock::now() - begin);
      verify(take(std::move(answer)), width);
    }
    std::cout << width << ',' << keys << ',' << iterations << ','
              << elapsed.count() << '\n';
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
