#include "glifistore/database.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {

using Clock = std::chrono::steady_clock;

template <typename T> T take(glifistore::Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  return std::move(*result);
}

constexpr std::size_t kTextLimit = 1024 * 1024;

void measure(std::string_view mode) {
  using glifistore::Database;
  using glifistore::ErrorCode;
  using glifistore::Value;
  auto database = take(Database::open(":memory:"));
  take(database.execute(
      "CREATE TABLE entries (id BIGINT PRIMARY KEY, label TEXT)"));
  take(database.execute(
      "INSERT INTO entries VALUES (1, 'expected'), (2, 'other')"));
  const std::array<Value, 1> parameters{std::int64_t{1}};
  const std::string oversized(kTextLimit + 1, 'x');
  const bool rejection = mode == "text-limit";
  const std::size_t calls = rejection ? 4096 : 16384;
  const auto operation = [&] {
    if (rejection) {
      const auto result =
          database.execute("INSERT INTO entries VALUES (?, ?)", 3, oversized);
      if (result || result.error().code != ErrorCode::limit ||
          result.error().message != "text parameter exceeds 1 MiB") {
        throw std::runtime_error("text rejection differs from oracle");
      }
      return;
    }
    const auto result = take(
        database.query("SELECT label FROM entries WHERE id = ?", parameters));
    if (result.columns.size() != 1 || result.columns.front() != "label" ||
        result.rows.size() != 1 || result.rows.front().values.size() != 1 ||
        take(result.rows.front().get<std::string>(0)).get() != "expected" ||
        result.affected_rows != 0) {
      throw std::runtime_error("query result differs from oracle");
    }
  };
  for (std::size_t index = 0; index < 64; ++index) {
    operation();
  }
  const auto started = Clock::now();
  for (std::size_t index = 0; index < calls; ++index) {
    operation();
  }
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
      Clock::now() - started);
  std::cout << mode << ',' << calls << ',' << elapsed.count() << '\n';
}

} // namespace

int main() {
  try {
    std::cout << "mode,calls,elapsed_ns\n";
    measure("one-shot-query");
    measure("text-limit");
  } catch (const std::exception &failure) {
    std::cerr << failure.what() << '\n';
    return 1;
  }
}
