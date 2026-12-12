#define main stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include <stdexcept>

namespace {

template <typename T> T take_checked(Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  return std::move(*result);
}

void measure(std::string_view kind, const Database &database,
             std::span<const std::string> statements) {
  constexpr std::size_t repetitions = 4'096;
  std::uint64_t total = 0;
  std::int64_t observed = 0;
  for (std::size_t ordinal = 0; ordinal < repetitions; ++ordinal) {
    const auto key = static_cast<std::int64_t>(1 + ordinal % 16);
    const std::array<Value, 1> parameters{key};
    const auto start = Clock::now();
    const auto result =
        database.query(statements[ordinal % statements.size()], parameters);
    total += static_cast<std::uint64_t>(elapsed(start));
    if (!result || result->columns.size() != 1 ||
        result->columns.front() != "value" || result->rows.size() != 1 ||
        result->rows.front().values.size() != 1) {
      throw std::runtime_error("query shape mismatch");
    }
    const auto *actual =
        std::get_if<std::int64_t>(&result->rows.front().values.front());
    if (!actual || *actual != key * 7) {
      throw std::runtime_error("query value mismatch");
    }
    observed += *actual;
  }
  std::cout << kind << ',' << repetitions << ',' << total << ',' << observed
            << '\n';
}

} // namespace

int main() try {
  auto database =
      take_checked(Database::open(":memory:", glifistore::DatabaseOptions{1}));
  static_cast<void>(take_checked(database.execute(kCreatePoint)));
  auto transaction = take_checked(database.begin_transaction());
  for (std::int64_t key = 1; key <= 16; ++key) {
    static_cast<void>(take_checked(transaction.execute(
        "INSERT INTO samples VALUES (?, ?)", key, key * 7)));
  }
  if (const auto committed = transaction.commit(); !committed) {
    throw std::runtime_error(committed.error().message);
  }
  const std::string sql = "SELECT value FROM samples WHERE id = ?";
  const std::array repeated{sql};
  const std::array oversized{sql + " -- " + std::string(2'048, 'x')};
  std::vector<std::string> fresh;
  fresh.reserve(4'096);
  for (unsigned index = 0; index < 4'096; ++index) {
    fresh.push_back(sql + " -- " + std::to_string(index));
  }

  measure("repeated", database, repeated);
  measure("fresh", database, fresh);
  measure("oversized", database, oversized);
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
