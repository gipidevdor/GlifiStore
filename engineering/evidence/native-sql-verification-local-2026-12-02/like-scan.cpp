// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <glifistore/database.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <vector>

namespace {

template <typename T> T take(glifistore::Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  return std::move(*result);
}

void require(bool condition, std::string_view message) {
  if (!condition) {
    throw std::runtime_error(std::string(message));
  }
}

struct Workload {
  std::string_view name;
  std::string pattern;
  std::array<bool, 4> matches;
};

void scan(std::size_t rows) {
  const std::string long_literal(33, 'z');
  const std::array subjects{std::string{"prefix-needle-finish"},
                            std::string{"prefix-other-finish"},
                            "outside-" + long_literal + "-tail", std::string{}};
  const std::array cases{
      Workload{"empty", "", {false, false, false, true}},
      Workload{"anchored", "prefix-%", {true, true, false, false}},
      Workload{"literal-island", "%needle%", {true, false, false, false}},
      Workload{"mixed-island", "%ne_dle%", {true, false, false, false}},
      Workload{
          "long-island", "%" + long_literal + "%", {false, false, true, false}},
  };
  auto database =
      take(glifistore::Database::open(":memory:", {.max_workers = 1}));
  take(database.execute("CREATE TABLE fixture (v TEXT NOT NULL) STORAGE ROW"));
  {
    auto tx = take(database.begin_transaction());
    constexpr std::size_t batch = 256;
    for (std::size_t first = 0; first < rows; first += batch) {
      const auto count = std::min(rows - first, batch);
      std::string insert = "INSERT INTO fixture VALUES";
      std::vector<glifistore::Value> arguments;
      arguments.reserve(count);
      for (std::size_t i = 0; i < count; ++i) {
        insert += i == 0 ? " (?)" : ", (?)";
        arguments.emplace_back(subjects[(first + i) % subjects.size()]);
      }
      take(tx.execute(insert, arguments));
    }
    require(tx.commit().has_value(), "fixture commit failed");
  }
  const std::size_t repetitions = rows == 1 ? 16'384 : 16;
  for (const auto &test : cases) {
    std::int64_t expected = 0;
    for (std::size_t row = 0; row < rows; ++row) {
      expected += test.matches[row % test.matches.size()];
    }
    const std::array arguments{glifistore::Value{test.pattern}};
    const auto execute = [&] {
      const auto result = take(database.query(
          "SELECT COUNT(*) FROM fixture WHERE v LIKE ?", arguments));
      require(
          result.rows.size() == 1 && result.rows.front().values.size() == 1 &&
              take(result.rows.front().get<std::int64_t>(0)).get() == expected,
          "LIKE scan count differs from the fixture oracle");
    };
    execute();
    const auto start = std::chrono::steady_clock::now();
    for (std::size_t iteration = 0; iteration < repetitions; ++iteration) {
      execute();
    }
    const std::chrono::duration<double, std::nano> elapsed =
        std::chrono::steady_clock::now() - start;
    std::cout << test.name << ',' << rows << ',' << repetitions << ','
              << expected << ','
              << elapsed.count() / static_cast<double>(repetitions) << '\n';
  }
  rusage usage{};
  require(getrusage(RUSAGE_SELF, &usage) == 0, "getrusage failed");
  std::cout << "peak," << rows << ',' << usage.ru_maxrss << '\n';
}

} // namespace

int main(int argc, char **argv) {
  try {
    require(argc == 2, "usage: like-scan 1|8192");
    const std::string_view rows = argv[1];
    require(rows == "1" || rows == "8192", "row count must be 1 or 8192");
    scan(rows == "1" ? 1 : 8192);
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
