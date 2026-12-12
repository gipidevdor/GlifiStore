#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::Database;
using glifistore::Result;
using glifistore::Value;
using Clock = std::chrono::steady_clock;

struct Scenario {
  std::string_view name;
  std::size_t rows;
  bool file;
  bool sparse = false;
  bool reversed = false;
  bool nullable = false;
};

template <typename T> T checked(Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  return std::move(*result);
}

void checked(Result<void> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
}

void require(bool condition, std::string_view message) {
  if (!condition) {
    throw std::runtime_error(std::string(message));
  }
}

std::int64_t key_at(const Scenario &shape, std::size_t ordinal) noexcept {
  return static_cast<std::int64_t>(ordinal) * (shape.sparse ? 3 : 1) - 100'000;
}

std::int64_t cell_at(std::size_t ordinal) noexcept {
  return static_cast<std::int64_t>(ordinal % 997) - 498;
}

void seed(const Database &db, const Scenario &shape) {
  const auto schema = shape.nullable
                          ? "CREATE TABLE items (id BIGINT PRIMARY KEY NOT "
                            "NULL, v BIGINT) STORAGE ROW"
                          : "CREATE TABLE items (id BIGINT PRIMARY KEY NOT "
                            "NULL, v BIGINT NOT NULL) STORAGE ROW";
  static_cast<void>(checked(db.execute(schema)));
  auto writer = checked(db.begin_transaction());
  for (std::size_t start = 0; start < shape.rows;) {
    const auto count = std::min<std::size_t>(128, shape.rows - start);
    std::string sql = "INSERT INTO items VALUES ";
    std::vector<Value> values;
    values.reserve(count * 2);
    for (std::size_t index = start; index < start + count; ++index) {
      sql += index == start ? "(?, ?)" : ", (?, ?)";
      const auto ordinal = shape.reversed ? shape.rows - index - 1 : index;
      values.emplace_back(key_at(shape, ordinal));
      values.emplace_back(cell_at(ordinal));
    }
    const auto inserted =
        checked(writer.execute(sql, std::span<const Value>{values}));
    require(inserted.affected_rows == count, "short insert");
    start += count;
  }
  checked(writer.commit());
}

std::int64_t elapsed(Clock::time_point start) noexcept {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() -
                                                              start)
      .count();
}

enum class Query { hit, miss, count };

void measure(const Database &db, const Scenario &shape, std::string_view phase,
             Query query, std::size_t iterations, bool warm = true) {
  const auto sql = query == Query::count
                       ? "SELECT COUNT(*) AS result FROM items WHERE id = ?"
                       : "SELECT v AS result FROM items WHERE id = ?";
  const auto name = query == Query::hit    ? "hit"
                    : query == Query::miss ? "miss"
                                           : "count";
  std::int64_t time = 0;
  std::uint64_t digest = 4'420'991'283'923'839'127ULL;
  for (std::size_t index = 0;
       index < iterations + static_cast<std::size_t>(warm); ++index) {
    const auto ordinal = (index * 7'777 + 13) % shape.rows;
    auto key = key_at(shape, ordinal);
    if (query == Query::miss) {
      key =
          shape.sparse ? key + 1 : key + static_cast<std::int64_t>(shape.rows);
    }
    const std::array<Value, 1> parameters{Value{key}};
    const auto started = Clock::now();
    auto result = checked(db.query(sql, std::span<const Value>{parameters}));
    const auto duration = elapsed(started);
    require(result.columns == std::vector<std::string>{"result"} &&
                result.rows.size() == (query == Query::miss ? 0U : 1U),
            "point result shape mismatch");
    if (!result.rows.empty()) {
      require(result.rows.front().values ==
                  std::vector<Value>{
                      Value{query == Query::count ? 1 : cell_at(ordinal)}},
              "point result value mismatch");
    }
    if (index != 0 || !warm) {
      require(duration >= 0 &&
                  duration <= std::numeric_limits<std::int64_t>::max() - time,
              "invalid timing");
      time += duration;
      digest =
          (digest ^ static_cast<std::uint64_t>(key)) * 1'099'511'628'211ULL;
      if (!result.rows.empty()) {
        digest = (digest ^ static_cast<std::uint64_t>(std::get<std::int64_t>(
                               result.rows.front().values.front()))) *
                 1'099'511'628'211ULL;
      }
    }
  }
  std::cout << shape.name << ',' << phase << ',' << name << ',' << shape.rows
            << ',' << iterations << ',' << time << ',' << digest << '\n';
}

void run(const std::filesystem::path &directory, const Scenario &shape) {
  const auto file =
      shape.file ? directory / (std::string(shape.name) + ".gsdb") : ":memory:";
  std::optional<Database> db{
      checked(Database::open(file, glifistore::DatabaseOptions{1}))};
  seed(*db, shape);
  if (!shape.reversed && !shape.nullable) {
    const auto phase = shape.file ? "opened" : "memory";
    measure(*db, shape, phase, Query::hit, 64);
    measure(*db, shape, phase, Query::miss, 64);
    measure(*db, shape, phase, Query::count, 32);
  }
  if (!shape.file) {
    return;
  }
  db.reset();
  const auto started = Clock::now();
  db.emplace(checked(Database::open(file, glifistore::DatabaseOptions{1})));
  const auto reopening = elapsed(started);
  std::cout << shape.name << ",reopened,open," << shape.rows << ",1,"
            << reopening << ",0\n";
  measure(*db, shape, "first_after_reopen", Query::hit, 1, false);
  measure(*db, shape, "reopened", Query::hit, 64);
  measure(*db, shape, "reopened", Query::miss, 64);
  measure(*db, shape, "reopened", Query::count, 32);
}

} // namespace

int main(int argc, char **argv) try {
  require(argc == 2, "usage: point-read EXISTING_EMPTY_PARENT");
  const std::filesystem::path directory(argv[1]);
  require(std::filesystem::is_directory(directory) &&
              std::filesystem::is_empty(directory),
          "benchmark parent must be an empty owned directory");
  constexpr std::array scenarios{
      Scenario{"file_dense", 100'000, true},
      Scenario{"file_sparse", 50'000, true, true},
      Scenario{"file_small", 16, true},
      Scenario{"file_unordered", 10'000, true, false, true},
      Scenario{"file_nullable", 10'000, true, false, false, true},
      Scenario{"memory_dense", 100'000, false},
  };
  for (const auto &shape : scenarios) {
    run(directory, shape);
  }
  return std::cout ? 0 : 1;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
