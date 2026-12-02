#define main stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

namespace {

enum class InsertMode { glifistore, fresh, reuse };
constexpr std::array kModes{InsertMode::glifistore, InsertMode::fresh,
                            InsertMode::reuse};
constexpr std::size_t kRounds = 2;

std::string_view mode_name(InsertMode mode) noexcept {
  switch (mode) {
  case InsertMode::glifistore:
    return "glifistore";
  case InsertMode::fresh:
    return "reference_fresh";
  case InsertMode::reuse:
    return "reference_reuse";
  }
  std::unreachable();
}

class SeedVerification {
public:
  explicit SeedVerification(std::size_t rows) : seen_(rows), remaining_(rows) {}

  [[nodiscard]] bool accept(std::int64_t id, std::int64_t value) noexcept {
    if (id <= 0 || !std::in_range<std::size_t>(id) ||
        static_cast<std::size_t>(id) > seen_.size()) {
      return false;
    }
    const auto ordinal = static_cast<std::size_t>(id - 1);
    if (seen_[ordinal] || value != id % 997 - 498) {
      return false;
    }
    seen_[ordinal] = true;
    --remaining_;
    return true;
  }

  [[nodiscard]] bool complete() const noexcept { return remaining_ == 0; }

private:
  std::vector<bool> seen_;
  std::size_t remaining_;
};

[[nodiscard]] Result<void> verify_seed(const Database &database,
                                       std::size_t rows) {
  const auto selected = database.query(kPointVerify);
  if (!selected) {
    return std::unexpected(selected.error());
  }
  if (selected->columns != std::vector<std::string>{"id", "value"}) {
    return std::unexpected(
        Error{ErrorCode::corruption, "GlifiStore result column mismatch"});
  }
  SeedVerification oracle(rows);
  for (const auto &row : selected->rows) {
    if (row.values.size() != 2) {
      return std::unexpected(
          Error{ErrorCode::corruption, "GlifiStore result width mismatch"});
    }
    const auto *id = std::get_if<std::int64_t>(&row.values[0]);
    const auto *value = std::get_if<std::int64_t>(&row.values[1]);
    if (!id || !value || !oracle.accept(*id, *value)) {
      return std::unexpected(
          Error{ErrorCode::corruption, "GlifiStore integer row mismatch"});
    }
  }
  if (!oracle.complete()) {
    return std::unexpected(
        Error{ErrorCode::corruption, "GlifiStore result is incomplete"});
  }
  return {};
}

[[nodiscard]] Result<void> verify_seed(sqlite3 *database, std::size_t rows) {
  auto statement = prepare(database, kPointVerify);
  if (!statement) {
    return std::unexpected(statement.error());
  }
  auto *handle = statement->get();
  const auto *id_name = sqlite3_column_name(handle, 0);
  const auto *value_name = sqlite3_column_name(handle, 1);
  if (sqlite3_column_count(handle) != 2 || !id_name || !value_name ||
      std::string_view{id_name} != "id" ||
      std::string_view{value_name} != "value") {
    return std::unexpected(
        Error{ErrorCode::corruption, "reference result column mismatch"});
  }
  SeedVerification oracle(rows);
  int status = sqlite3_step(handle);
  while (status == SQLITE_ROW) {
    if (sqlite3_column_type(handle, 0) != SQLITE_INTEGER ||
        sqlite3_column_type(handle, 1) != SQLITE_INTEGER ||
        !oracle.accept(
            static_cast<std::int64_t>(sqlite3_column_int64(handle, 0)),
            static_cast<std::int64_t>(sqlite3_column_int64(handle, 1)))) {
      return std::unexpected(
          Error{ErrorCode::corruption, "reference integer row mismatch"});
    }
    status = sqlite3_step(handle);
  }
  if (status != SQLITE_DONE) {
    return std::unexpected(
        sqlite_error(database, "reference result completion"));
  }
  if (!oracle.complete()) {
    return std::unexpected(
        Error{ErrorCode::corruption, "reference result is incomplete"});
  }
  return finish(database, *statement);
}

[[nodiscard]] Result<void> insert_reusing(sqlite3 *database,
                                          std::span<const Batch> batches) {
  if (auto begun = execute(database, "BEGIN"); !begun) {
    return begun;
  }
  // The stock generator emits repeated full batches and at most one short tail.
  std::array<StatementOwner, 2> statements;
  for (const auto &batch : batches) {
    auto &current = statements[batch.rows == kBatchRows ? 0U : 1U];
    if (!current) {
      auto prepared = prepare(database, batch.sql);
      if (!prepared) {
        return std::unexpected(prepared.error());
      }
      if (sqlite3_bind_parameter_count(prepared->get()) !=
          static_cast<int>(batch.parameters.size())) {
        return std::unexpected(
            Error{ErrorCode::corruption, "reference bind count mismatch"});
      }
      current = std::move(*prepared);
    }
    for (std::size_t index = 0; index < batch.parameters.size(); ++index) {
      const auto value = std::get<std::int64_t>(batch.parameters[index]);
      if (sqlite3_bind_int64(current.get(), static_cast<int>(index + 1),
                             value) != SQLITE_OK) {
        return std::unexpected(
            sqlite_error(database, "reference bind integer"));
      }
    }
    if (sqlite3_step(current.get()) != SQLITE_DONE ||
        sqlite3_changes(database) != static_cast<int>(batch.rows)) {
      return std::unexpected(sqlite_error(database, "reference reuse result"));
    }
    if (sqlite3_reset(current.get()) != SQLITE_OK) {
      return std::unexpected(sqlite_error(database, "reference reset"));
    }
  }
  for (auto &statement : statements) {
    if (statement) {
      if (auto finished = finish(database, statement); !finished) {
        return finished;
      }
    }
  }
  return execute(database, "COMMIT");
}

[[nodiscard]] Result<std::int64_t> measure(InsertMode mode, std::size_t rows,
                                           std::span<const Batch> inputs,
                                           const Expected &oracle) {
  if (mode == InsertMode::glifistore) {
    auto database = Database::open(":memory:", glifistore::DatabaseOptions{1});
    if (!database) {
      return std::unexpected(database.error());
    }
    if (auto created = database->execute(kCreate); !created) {
      return std::unexpected(created.error());
    }
    const auto start = Clock::now();
    auto inserted = insert_glifistore(*database, inputs);
    const auto duration = elapsed(start);
    if (!inserted) {
      return std::unexpected(inserted.error());
    }
    const auto aggregated = database->query(kAggregate);
    if (!aggregated) {
      return std::unexpected(aggregated.error());
    }
    if (auto verified = verify(*aggregated, oracle); !verified) {
      return std::unexpected(verified.error());
    }
    if (auto verified = verify_seed(*database, rows); !verified) {
      return std::unexpected(verified.error());
    }
    return duration;
  }
  auto connection = open_sqlite(":memory:");
  if (!connection) {
    return std::unexpected(connection.error());
  }
  auto *handle = connection->get();
  if (const auto settings = configure_sqlite(handle, Mode::memory); !settings) {
    return std::unexpected(settings.error());
  }
  if (auto created = execute(handle, kCreate); !created) {
    return std::unexpected(created.error());
  }
  const auto start = Clock::now();
  auto inserted = mode == InsertMode::reuse
                      ? insert_reusing(handle, inputs)
                      : insert_sqlite(handle, inputs, Mode::memory);
  const auto duration = elapsed(start);
  if (!inserted) {
    return std::unexpected(inserted.error());
  }
  const auto aggregated = aggregate_sqlite(handle);
  if (!aggregated) {
    return std::unexpected(aggregated.error());
  }
  if (auto verified = verify(*aggregated, oracle); !verified) {
    return std::unexpected(verified.error());
  }
  if (auto verified = verify_seed(handle, rows); !verified) {
    return std::unexpected(verified.error());
  }
  if (auto closed = close_sqlite(*connection); !closed) {
    return std::unexpected(closed.error());
  }
  return duration;
}

[[nodiscard]] Result<void> compare_prepared_insert() {
  std::cout << "{\"record\":\"configuration\",\"workload\":\"bulk_memory_"
               "prepare_control\","
               "\"sqlite_version\":"
            << json_string(sqlite3_libversion())
            << ",\"sqlite_source_id\":" << json_string(sqlite3_sourceid())
            << ",\"glifistore_workers\":1,\"batch_rows\":" << kBatchRows
            << ",\"revision\":" << json_string(GLIFISTORE_SQLCMP_REVISION)
            << ",\"build_configuration\":"
            << json_string(GLIFISTORE_SQLCMP_CONFIG) << "}\n";
  for (const std::size_t rows : {1000U, 100000U}) {
    const auto inputs = batches(rows);
    const auto oracle = expected(rows);
    std::size_t sample = 0;
    for (std::size_t round = 0; round < kRounds; ++round) {
      auto order = kModes;
      do {
        ++sample;
        for (std::size_t position = 0; position < order.size(); ++position) {
          const auto mode = order[position];
          const auto result = measure(mode, rows, inputs, oracle);
          if (!result) {
            return std::unexpected(result.error());
          }
          std::cout << "{\"record\":\"sample\",\"workload\":\"bulk_memory_"
                       "prepare_control\","
                       "\"backend\":"
                    << json_string(mode_name(mode)) << ",\"rows\":" << rows
                    << ",\"sample\":" << sample << ",\"order\":" << position + 1
                    << ",\"elapsed_ns\":" << *result
                    << ",\"count\":" << oracle.rows
                    << ",\"sum_value\":" << oracle.total
                    << ",\"sum_id\":" << oracle.ids
                    << ",\"verified_exact_rows\":true}\n";
        }
      } while (std::ranges::next_permutation(order).found);
    }
  }
  std::cout.flush();
  if (!std::cout) {
    return std::unexpected(
        Error{ErrorCode::io, "cannot write prepared insert observations"});
  }
  return {};
}

} // namespace

int main() {
  try {
    const auto result = compare_prepared_insert();
    if (!result) {
      std::cerr << result.error().message << '\n';
      return 1;
    }
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
