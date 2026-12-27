#include "glifistore/database.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::Database;
using glifistore::Value;
constexpr std::int64_t kRows = 50000;
constexpr std::int64_t kRounds = 9;

void check(bool condition, std::string_view message) {
  if (!condition) {
    throw std::runtime_error(std::string(message));
  }
}

template <typename T> T take(glifistore::Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  return std::move(*result);
}

void require_ok(glifistore::Result<void> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
}

void seed(const std::filesystem::path &path) {
  check(!std::filesystem::exists(path), "seed path must be new");
  auto database = take(Database::open(path));
  take(database.execute("CREATE TABLE samples (id BIGINT PRIMARY KEY, score "
                        "BIGINT NOT NULL) STORAGE ROW"));
  auto transaction = take(database.begin_transaction());
  for (std::int64_t first = 1; first <= kRows;) {
    std::string sql = "INSERT INTO samples VALUES (?, 0)";
    std::vector<Value> values{first++};
    while (first <= kRows && values.size() < 256) {
      sql += ", (?, 0)";
      values.emplace_back(first++);
    }
    check(take(transaction.execute(sql, values)).affected_rows == values.size(),
          "seed cardinality");
  }
  require_ok(transaction.commit());
}

std::int64_t elapsed(Clock::time_point start) {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() -
                                                              start)
      .count();
}

void run(const std::filesystem::path &path, bool batch_first) {
  constexpr std::array<std::int64_t, 8> keys{1,     8001,  16001, 24001,
                                             32001, 40001, 48001, 1};
  std::cout << "phase,rows,iterations,sample,prepare_ns,commit_ns\n";
  {
    auto file = take(Database::open(path));
    for (std::int64_t sample = 0; sample < kRounds; ++sample) {
      const bool first_batch = batch_first != (sample % 2 != 0);
      for (const bool batch : {first_batch, !first_batch}) {
        const auto statements = batch ? keys.size() : 1;
        const auto start = Clock::now();
        auto transaction = take(file.begin_transaction());
        for (std::size_t index = 0; index < statements; ++index) {
          const std::array<Value, 1> parameters{keys[index]};
          check(take(transaction.execute(
                         "UPDATE samples SET score = score + 1 WHERE id = ?",
                         parameters))
                        .affected_rows == 1,
                "each update must affect one row");
        }
        const auto prepare = elapsed(start);
        const auto committing = Clock::now();
        require_ok(transaction.commit());
        const auto commit = elapsed(committing);
        if (sample != 0) {
          std::cout << (batch ? "batch" : "single") << ',' << kRows << ','
                    << statements << ',' << sample << ',' << prepare << ','
                    << commit << '\n';
        }
      }
    }
  }
  auto reopened = take(Database::open(path));
  const auto query = take(reopened.query("SELECT id, score FROM samples"));
  check(query.rows.size() == static_cast<std::size_t>(kRows), "reopened rows");
  for (std::size_t index = 0; index < query.rows.size(); ++index) {
    const auto row = static_cast<std::int64_t>(index + 1);
    const auto expected = row == 1                            ? 3 * kRounds
                          : row % 8000 == 1 && row <= keys[6] ? kRounds
                                                              : 0;
    check(take(query.rows[index].get<std::int64_t>(0)).get() == row &&
              take(query.rows[index].get<std::int64_t>(1)).get() == expected,
          "reopened point update values");
  }
}

} // namespace

int main(int argc, char **argv) {
  try {
    check(argc == 3, "usage: point-batch seed|single-first|batch-first FILE");
    const std::string_view mode = argv[1];
    if (mode == "seed") {
      seed(argv[2]);
    } else {
      check(mode == "single-first" || mode == "batch-first", "unknown mode");
      run(argv[2], mode == "batch-first");
    }
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  return 0;
}
