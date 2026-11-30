#include "glifistore/database.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::Database;
using glifistore::DatabaseOptions;
using glifistore::Result;

struct Shape {
  std::string_view name;
  std::size_t repetitions;
  std::size_t columns;
  bool build_column_base;
  bool catalog_wide;
};

template <typename T> T take(Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  return std::move(*result);
}

void require_success(Result<void> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
}

void expect_count(const Database &database, std::string_view query,
                  std::int64_t expected) {
  const auto selected = take(database.query(query));
  if (selected.rows.size() != 1 || selected.rows.front().values.size() != 1 ||
      std::get<std::int64_t>(selected.rows.front().values.front()) !=
          expected) {
    throw std::runtime_error("unexpected row count");
  }
}

void measure(Shape shape) {
  auto database = take(Database::open(
      ":memory:", DatabaseOptions{
                      .max_workers = 4,
                      .enable_catalog_wide_consolidation = shape.catalog_wide,
                  }));
  if (shape.columns != 0) {
    std::string setup = "CREATE TABLE row_values (";
    for (std::size_t index = 0; index < shape.columns; ++index) {
      if (index != 0) {
        setup += ", ";
      }
      setup += "column_name_for_allocation_witness_" + std::to_string(index) +
               " BIGINT";
    }
    setup += ") STORAGE ROW";
    take(database.execute(setup));
  }
  if (shape.columns == 2) {
    take(database.execute(
        "INSERT INTO row_values VALUES (1, 7), (2, 8), (3, 9)"));
  }
  if (shape.build_column_base) {
    take(database.execute(
        "CREATE TABLE column_values (v BIGINT) STORAGE COLUMN"));
    take(database.execute("INSERT INTO column_values VALUES (42), (73)"));
    require_success(database.consolidate());
  }
  for (std::size_t warmup = 0; warmup < 32; ++warmup) {
    require_success(database.consolidate());
  }
  const auto start = Clock::now();
  for (std::size_t index = 0; index < shape.repetitions; ++index) {
    require_success(database.consolidate());
  }
  const auto elapsed =
      std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start)
          .count();
  if (shape.columns != 0) {
    expect_count(database, "SELECT COUNT(*) FROM row_values",
                 shape.columns == 2 ? 3 : 0);
  }
  if (shape.build_column_base) {
    expect_count(database, "SELECT COUNT(*) FROM column_values", 2);
  }
  std::cout << shape.name << ',' << shape.repetitions << ',' << elapsed << '\n';
}

} // namespace

int main(int argc, char **argv) {
  try {
    if (argc != 2) {
      throw std::runtime_error("a fixture is required");
    }
    const std::string_view name(argv[1]);
    for (const auto shape : {Shape{"empty", 160000, 0, false, false},
                             Shape{"row_and_base", 32000, 2, true, true},
                             Shape{"wide_schema", 256, 10000, false, false}}) {
      if (name == shape.name) {
        measure(shape);
        return 0;
      }
    }
    throw std::runtime_error("unknown fixture");
  } catch (const std::exception &failure) {
    std::cerr << failure.what() << '\n';
    return 1;
  }
}
