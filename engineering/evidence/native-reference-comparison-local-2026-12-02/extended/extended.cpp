// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Alternate invocations of each backend for paired fresh-process measurements.
// For file workloads, use a scratch parent owned by the benchmark operator.
#define main glifistore_stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include <stdexcept>
#include <type_traits>

namespace {

constexpr std::size_t kUpdates = 8;
constexpr std::string_view kFirstSelect = "SELECT value FROM samples WHERE id = ?";

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

struct Write {
    std::int64_t key;
    std::int64_t value;
};

using Writes = std::array<Write, kUpdates>;

Writes make_writes(std::size_t rows) {
    Writes writes;
    // Seven keys cover the full ordered range. The eighth statement overwrites
    // the first.
    for (std::size_t index = 0; index + 1 < writes.size(); ++index) {
        writes[index] = {
            static_cast<std::int64_t>(1 + index * (rows - 1) / (writes.size() - 2)),
            100000 + static_cast<std::int64_t>(index),
        };
    }
    writes.back() = {writes.front().key, 100000 + static_cast<std::int64_t>(writes.size() - 1)};
    return writes;
}

std::int64_t value_at(std::int64_t key, const Writes& writes) {
    auto value = key % 997 - 498;
    for (const auto& write : writes) {
        if (write.key == key) {
            value = write.value;
        }
    }
    return value;
}

class RowsOracle {
  public:
    RowsOracle(std::size_t rows, const Writes& writes) : seen_(rows), remaining_(rows), writes_(writes) {}

    void accept(std::int64_t key, std::int64_t value) {
        require(key > 0 && std::in_range<std::size_t>(key) && static_cast<std::size_t>(key) <= seen_.size(),
                "invalid benchmark key");
        const auto index = static_cast<std::size_t>(key - 1);
        require(!seen_[index] && value == value_at(key, writes_), "duplicate key or unexpected value");
        seen_[index] = true;
        --remaining_;
    }

    void complete() const {
        require(remaining_ == 0, "missing benchmark rows");
    }

  private:
    std::vector<bool> seen_;
    std::size_t remaining_;
    const Writes& writes_;
};

void verify_rows(const Database& database, std::size_t rows, const Writes& writes) {
    const auto result = take(database.query(kPointVerify));
    RowsOracle oracle(rows, writes);
    for (const auto& row : result.rows) {
        require(row.values.size() == 2, "invalid projected width");
        oracle.accept(std::get<std::int64_t>(row.values[0]), std::get<std::int64_t>(row.values[1]));
    }
    oracle.complete();
}

void verify_rows(sqlite3* database, std::size_t rows, const Writes& writes) {
    auto statement = take(prepare(database, kPointVerify));
    RowsOracle oracle(rows, writes);
    int status;
    while ((status = sqlite3_step(statement.get())) == SQLITE_ROW) {
        require(sqlite3_column_count(statement.get()) == 2 &&
                    sqlite3_column_type(statement.get(), 0) == SQLITE_INTEGER &&
                    sqlite3_column_type(statement.get(), 1) == SQLITE_INTEGER,
                "invalid reference row shape or type");
        oracle.accept(sqlite3_column_int64(statement.get(), 0), sqlite3_column_int64(statement.get(), 1));
    }
    require(status == SQLITE_DONE, "reference full query failed");
    take(finish(database, statement));
    oracle.complete();
}

QueryResult first_sqlite(sqlite3* database, std::int64_t key) {
    auto statement = take(prepare(database, kFirstSelect));
    require(sqlite3_bind_int64(statement.get(), 1, key) == SQLITE_OK, "reference lookup bind failed");
    require(sqlite3_step(statement.get()) == SQLITE_ROW && sqlite3_column_count(statement.get()) == 1 &&
                sqlite3_column_type(statement.get(), 0) == SQLITE_INTEGER,
            "reference lookup shape or type");
    QueryResult result;
    const auto* name = sqlite3_column_name(statement.get(), 0);
    require(name != nullptr, "reference lookup column name unavailable");
    result.columns.emplace_back(name);
    result.rows.emplace_back().values.emplace_back(
        static_cast<std::int64_t>(sqlite3_column_int64(statement.get(), 0)));
    require(sqlite3_step(statement.get()) == SQLITE_DONE, "reference lookup returned extra rows");
    take(finish(database, statement));
    return result;
}

void verify_first(const QueryResult& result, std::int64_t key, const Writes& writes) {
    require(result.columns.size() == 1 && result.columns.front() == "value" && result.rows.size() == 1 &&
                result.rows.front().values.size() == 1 &&
                std::get<std::int64_t>(result.rows.front().values.front()) == value_at(key, writes),
            "first equality lookup did not match the independent oracle");
}

struct ExtendedSample {
    PointTimings batch;
    std::optional<Settings> sqlite_settings;
    std::optional<std::int64_t> reopen_ns;
    std::optional<std::int64_t> first_select_ns;
    std::optional<std::int64_t> open_and_first_select_ns;
    Sample extents;
};

ExtendedSample batch_glifistore(const std::filesystem::path& path, const Options& options,
                                std::span<const Batch> inputs, const Writes& writes) {
    ExtendedSample sample;
    {
        auto database = take(Database::open(path, glifistore::DatabaseOptions{1}));
        take(database.execute(kCreatePoint));
        take(insert_glifistore(database, inputs));
        const auto start = Clock::now();
        auto transaction = take(database.begin_transaction());
        for (const auto& write : writes) {
            const std::array<Value, 2> params{write.value, write.key};
            require(take(transaction.execute(kPointUpdate, params)).affected_rows == 1,
                    "GlifiStore update affected row count");
        }
        sample.batch.prepare_ns = elapsed(start);
        const auto commit_start = Clock::now();
        take(transaction.commit());
        sample.batch.commit_ns = elapsed(commit_start);
        sample.batch.commit_and_checkpoint_ns = sample.batch.commit_ns;
        if (options.mode == Mode::file) {
            sample.batch.wal_bytes_after_commit = take(wal_size(path, false));
            require(*sample.batch.wal_bytes_after_commit == 0, "GlifiStore commit left WAL bytes");
        }
        verify_rows(database, options.rows, writes);
    }
    if (options.mode == Mode::file) {
        const auto key = writes[3].key;
        const std::array<Value, 1> params{key};
        const auto open_start = Clock::now();
        auto reopened = take(Database::open(path, glifistore::DatabaseOptions{1}));
        const auto select_start = Clock::now();
        const auto result = reopened.query(kFirstSelect, params);
        const auto finished = Clock::now();
        sample.reopen_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(select_start - open_start).count();
        sample.first_select_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(finished - select_start).count();
        sample.open_and_first_select_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(finished - open_start).count();
        require(result.has_value(), "GlifiStore first equality lookup failed");
        verify_first(*result, key, writes);
        verify_rows(reopened, options.rows, writes);
    }
    return sample;
}

ExtendedSample batch_sqlite(const std::filesystem::path& path, const Options& options,
                            std::span<const Batch> inputs, const Writes& writes) {
    ExtendedSample sample;
    auto database = take(open_sqlite(path));
    sample.sqlite_settings = take(configure_sqlite(database.get(), options.mode));
    take(execute(database.get(), kCreatePoint));
    if (options.mode == Mode::file) {
        take(checkpoint(database.get()));
    }
    take(insert_sqlite(database.get(), inputs, options.mode));
    const auto start = Clock::now();
    take(execute(database.get(), "BEGIN"));
    for (const auto& write : writes) {
        const std::array<Value, 2> params{write.value, write.key};
        take(mutate_sqlite(database.get(), kPointUpdate, params, 1, "SQLite batch update"));
    }
    sample.batch.prepare_ns = elapsed(start);
    const auto commit_start = Clock::now();
    take(execute(database.get(), "COMMIT"));
    sample.batch.commit_ns = elapsed(commit_start);
    sample.batch.commit_and_checkpoint_ns = sample.batch.commit_ns;
    if (options.mode == Mode::file) {
        sample.batch.wal_bytes_after_commit = take(wal_size(path, true));
        const auto checkpoint_start = Clock::now();
        take(checkpoint(database.get()));
        const auto checkpoint_ns = elapsed(checkpoint_start);
        require(checkpoint_ns <= std::numeric_limits<std::int64_t>::max() - sample.batch.commit_ns,
                "batch commit duration overflow");
        sample.batch.checkpoint_ns = checkpoint_ns;
        sample.batch.commit_and_checkpoint_ns += checkpoint_ns;
        require(take(wal_size(path, true)) == 0, "reference checkpoint left WAL bytes");
    }
    verify_rows(database.get(), options.rows, writes);
    take(close_sqlite(database));
    if (options.mode == Mode::file) {
        const auto key = writes[3].key;
        const auto open_start = Clock::now();
        auto reopened = take(open_sqlite(path));
        const auto select_start = Clock::now();
        const auto result = first_sqlite(reopened.get(), key);
        const auto finished = Clock::now();
        sample.reopen_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(select_start - open_start).count();
        sample.first_select_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(finished - select_start).count();
        sample.open_and_first_select_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(finished - open_start).count();
        verify_first(result, key, writes);
        verify_rows(reopened.get(), options.rows, writes);
        take(close_sqlite(reopened));
    }
    return sample;
}

void print_extended_sample(const ExtendedSample& sample, const Options& options, std::string_view backend,
                           std::size_t index) {
    std::cout << "{\"record\":\"sample\",\"workload\":\"batch8_warm_reopen\","
                 "\"backend\":"
              << json_string(backend) << ",\"mode\":\"" << (options.mode == Mode::file ? "file" : "memory")
              << "\",\"rows\":" << options.rows << ",\"updates\":" << kUpdates << ",\"sample\":" << index + 1
              << ",\"batch_prepare_ns\":" << sample.batch.prepare_ns
              << ",\"batch_commit_ns\":" << sample.batch.commit_ns
              << ",\"batch_commit_and_checkpoint_ns\":" << sample.batch.commit_and_checkpoint_ns
              << ",\"batch_checkpoint_ns\":";
    print_optional_number(sample.batch.checkpoint_ns);
    std::cout << ",\"wal_bytes_after_commit\":";
    print_optional_number(sample.batch.wal_bytes_after_commit);
    std::cout << ",\"reopen_ns\":";
    print_optional_number(sample.reopen_ns);
    std::cout << ",\"first_select_ns\":";
    print_optional_number(sample.first_select_ns);
    std::cout << ",\"open_and_first_select_ns\":";
    print_optional_number(sample.open_and_first_select_ns);
    std::cout << ",\"main_bytes_after_close\":" << sample.extents.main_bytes
              << ",\"wal_bytes_after_close\":" << sample.extents.wal_bytes << ",\"verified\":true}\n";
}

void print_extended_configuration(const Options& options, std::string_view backend,
                                  const std::optional<Settings>& settings) {
    std::cout << "{\"record\":\"configuration\",\"workload\":\"batch8_warm_"
                 "reopen\",\"backend\":"
              << json_string(backend) << ",\"mode\":\"" << (options.mode == Mode::file ? "file" : "memory")
              << "\",\"rows\":" << options.rows << ",\"samples\":" << options.samples
              << ",\"updates\":" << kUpdates
              << ",\"configure_revision\":" << json_string(GLIFISTORE_SQLCMP_REVISION)
              << ",\"build_configuration\":" << json_string(GLIFISTORE_SQLCMP_CONFIG)
              << ",\"physical_durability_equivalence_established\":false";
    if (settings) {
        std::cout << ",\"sqlite_version\":" << json_string(sqlite3_libversion())
                  << ",\"sqlite_journal_mode\":" << json_string(settings->journal_mode)
                  << ",\"sqlite_pragmas\":{";
        bool first = true;
        for (const auto& [name, value] : settings->pragmas) {
            std::cout << (first ? "" : ",") << json_string(name) << ':' << value;
            first = false;
        }
        std::cout << '}';
    } else {
        std::cout << ",\"glifistore_workers\":1,\"glifistore_paged_rows\":false";
    }
    std::cout << "}\n";
}

void run_extended(Options options, std::string_view backend) {
    const auto inputs = batches(options.rows);
    const auto writes = make_writes(options.rows);
    std::unique_ptr<Scratch> scratch;
    if (options.mode == Mode::file) {
        scratch = take(Scratch::create(options.directory));
    }
    const bool reference = backend == "sqlite";
    std::optional<Settings> settings;
    for (std::size_t index = 0; index < options.samples; ++index) {
        const auto path = scratch ? scratch->directory() / (reference ? "fixture.sqlite" : "fixture.gsdb")
                                  : std::filesystem::path(":memory:");
        auto sample = reference ? batch_sqlite(path, options, inputs, writes)
                                : batch_glifistore(path, options, inputs, writes);
        if (scratch) {
            take(inspect_and_remove(path, reference, sample.extents));
            require(sample.extents.wal_bytes == 0, "file sample left WAL bytes after close");
        }
        if (reference) {
            require(sample.sqlite_settings.has_value(), "reference sample has no effective settings");
            if (!settings) {
                settings = sample.sqlite_settings;
            } else {
                require(*settings == *sample.sqlite_settings, "reference settings changed between samples");
            }
        }
        if (index == 0) {
            print_extended_configuration(options, backend, settings);
        }
        print_extended_sample(sample, options, backend, index);
    }
    if (scratch) {
        take(scratch->cleanup());
    }
    std::cout.flush();
    require(std::cout.good(), "benchmark output failed");
}

} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 5 || argc == 6,
                "usage: extended glifistore|sqlite memory|file ROWS SAMPLES [PARENT]");
        const std::string_view backend = argv[1];
        const std::string_view mode = argv[2];
        require(backend == "glifistore" || backend == "sqlite", "invalid backend");
        require((mode == "memory" && argc == 5) || (mode == "file" && argc == 6), "invalid mode or parent");
        Options options;
        options.mode = mode == "file" ? Mode::file : Mode::memory;
        options.rows = take(number(argv[3]));
        options.samples = take(number(argv[4]));
        require(options.rows >= kUpdates - 1 && options.rows <= kMaximumRows && options.samples >= 1 &&
                    options.samples <= kMaximumSamples,
                "row or sample count outside the admitted range");
        if (options.mode == Mode::file) {
            options.directory = argv[5];
        }
        run_extended(options, backend);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "extended comparison failed: " << error.what() << '\n';
        return 1;
    }
}
