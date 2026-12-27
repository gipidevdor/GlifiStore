// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#define main stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include <stdexcept>
#include <type_traits>

namespace {

struct LifecycleTimes {
    std::int64_t create_prepare_ns = 0;
    std::int64_t create_commit_ns = 0;
    std::int64_t create_checkpoint_ns = 0;
    std::int64_t mixed_prepare_ns = 0;
    std::int64_t rollback_ns = 0;
};

constexpr std::array<std::string_view, 3> kMutations{"DELETE FROM samples WHERE id = ?", kPointUpdate,
                                                     "INSERT INTO samples VALUES (?, ?)"};

/// Propagate a failed checked operation at the probe boundary.
template <typename T> T checked(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

/// Require an exact result or reject this population.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Check every ordered seed row against its key and independent fixture formula.
void verify_seed(std::size_t rows, const Database& database) {
    const auto found = checked(database.query("SELECT id, value FROM samples ORDER BY id"));
    require(found.rows.size() == rows && found.columns == std::vector<std::string>{"id", "value"},
            "native seed shape after rollback");
    std::int64_t key = 0;
    for (const auto& row : found.rows) {
        ++key;
        require(row.values.size() == 2 && row.values[0] == Value{key} &&
                    row.values[1] == Value{key % 997 - 498},
                "native rollback left a wrong seed cell");
    }
}

/// Check the same ordered seed without converting reference integers to floating point.
void verify_seed(std::size_t rows, sqlite3* database) {
    auto statement = checked(prepare(database, "SELECT id, value FROM samples ORDER BY id"));
    require(sqlite3_column_count(statement.get()) == 2, "reference seed width after rollback");
    for (std::size_t index = 0; index < rows; ++index) {
        const auto key = static_cast<std::int64_t>(index) + 1;
        require(sqlite3_step(statement.get()) == SQLITE_ROW &&
                    sqlite3_column_type(statement.get(), 0) == SQLITE_INTEGER &&
                    sqlite3_column_type(statement.get(), 1) == SQLITE_INTEGER &&
                    sqlite3_column_int64(statement.get(), 0) == key &&
                    sqlite3_column_int64(statement.get(), 1) == key % 997 - 498,
                "reference rollback left a wrong seed cell");
    }
    require(sqlite3_step(statement.get()) == SQLITE_DONE, "reference seed has trailing rows");
    checked(finish(database, statement));
}

/// Time CREATE and mixed rollback through the ordinary native transaction API.
LifecycleTimes glifistore_lifecycle(const std::filesystem::path& path, const Options& options,
                                    std::span<const Batch> input,
                                    const std::array<std::span<const Value>, 3>& parameters) {
    LifecycleTimes times;
    const glifistore::DatabaseOptions settings{.max_workers = 1};
    {
        auto database = checked(Database::open(path, settings));
        auto start = Clock::now();
        auto ddl = checked(database.begin_transaction());
        checked(ddl.execute(kCreatePoint));
        times.create_prepare_ns = elapsed(start);
        start = Clock::now();
        checked(ddl.commit());
        times.create_commit_ns = elapsed(start);
        verify_seed(0, database);
        checked(insert_glifistore(database, input));
        start = Clock::now();
        auto mixed = checked(database.begin_transaction());
        for (std::size_t index = 0; index < kMutations.size(); ++index) {
            require(checked(mixed.execute(kMutations[index], parameters[index])).affected_rows == 1,
                    "native mixed mutation affected-row count");
        }
        times.mixed_prepare_ns = elapsed(start);
        start = Clock::now();
        mixed.rollback();
        times.rollback_ns = elapsed(start);
        verify_seed(options.rows, database);
    }
    if (options.mode == Mode::file) {
        verify_seed(options.rows, checked(Database::open(path, settings)));
    }
    return times;
}

/// Time the same operations through an ordinary reference connection and WAL policy.
LifecycleTimes reference_lifecycle(const std::filesystem::path& path, const Options& options,
                                   std::span<const Batch> input,
                                   const std::array<std::span<const Value>, 3>& parameters,
                                   std::optional<Settings>& settings) {
    const bool file = options.mode == Mode::file;
    LifecycleTimes times;
    auto owner = checked(open_sqlite(path));
    auto observed_settings = checked(configure_sqlite(owner.get(), options.mode));
    require(!settings || *settings == observed_settings, "inconsistent reference settings");
    settings = std::move(observed_settings);
    auto start = Clock::now();
    checked(execute(owner.get(), "BEGIN"));
    checked(execute(owner.get(), kCreatePoint));
    times.create_prepare_ns = elapsed(start);
    start = Clock::now();
    checked(execute(owner.get(), "COMMIT"));
    times.create_commit_ns = elapsed(start);
    if (file) {
        start = Clock::now();
        checked(checkpoint(owner.get()));
        times.create_checkpoint_ns = elapsed(start);
    }
    verify_seed(0, owner.get());
    checked(insert_sqlite(owner.get(), input, options.mode));
    start = Clock::now();
    checked(execute(owner.get(), "BEGIN"));
    for (std::size_t index = 0; index < kMutations.size(); ++index) {
        checked(
            mutate_sqlite(owner.get(), kMutations[index], parameters[index], 1, "reference mixed mutation"));
    }
    times.mixed_prepare_ns = elapsed(start);
    start = Clock::now();
    checked(execute(owner.get(), "ROLLBACK"));
    times.rollback_ns = elapsed(start);
    verify_seed(options.rows, owner.get());
    checked(close_sqlite(owner));
    if (file) {
        auto reopened = checked(open_sqlite(path));
        verify_seed(options.rows, reopened.get());
        checked(close_sqlite(reopened));
    }
    return times;
}

/// Emit one exact sample with distinct protocol boundaries.
void report(std::size_t sample, bool reference, const LifecycleTimes& times) {
    std::cout << "{\"record\":\"lifecycle_sample\",\"backend\":"
              << json_string(reference ? "sqlite" : "glifistore") << ",\"sample\":" << sample
              << ",\"verified\":true,\"create_prepare_ns\":" << times.create_prepare_ns
              << ",\"create_commit_ns\":" << times.create_commit_ns
              << ",\"create_checkpoint_ns\":" << times.create_checkpoint_ns << ",\"create_total_ns\":"
              << times.create_prepare_ns + times.create_commit_ns + times.create_checkpoint_ns
              << ",\"mixed_prepare_ns\":" << times.mixed_prepare_ns
              << ",\"rollback_ns\":" << times.rollback_ns
              << ",\"mixed_rollback_total_ns\":" << times.mixed_prepare_ns + times.rollback_ns << "}\n";
}

} // namespace

/// Run independent samples with alternating backend order and fully checked cleanup.
int main(int argc, char** argv) try {
    std::vector<std::string_view> arguments;
    for (int index = 1; index < argc; ++index) {
        arguments.emplace_back(argv[index]);
    }
    const auto options = checked(parse_arguments(arguments));
    require(!options.help && options.rows >= 2 && options.workload == Workload::bulk_aggregate,
            "lifecycle requires at least two rows and the ordinary mode");
    const auto input = batches(options.rows);
    const auto last = static_cast<std::int64_t>(options.rows);
    const std::array insert{Value{last + 1}, Value{last}};
    const std::array erase{Value{last}};
    const std::array<std::span<const Value>, 3> parameters{erase, kPointParameters, insert};
    std::optional<Settings> settings;
    std::vector<std::array<LifecycleTimes, 2>> observations;
    for (std::size_t index = 0; index < options.samples; ++index) {
        std::array<LifecycleTimes, 2> times;
        for (std::size_t position = 0; position < times.size(); ++position) {
            const auto backend = (index + position) % times.size();
            auto path = std::filesystem::path{":memory:"};
            std::unique_ptr<Scratch> scratch;
            if (options.mode == Mode::file) {
                scratch = checked(Scratch::create(options.directory));
                path = scratch->directory() / (backend == 0 ? "lifecycle.gsdb" : "lifecycle.sqlite");
            }
            times[backend] = backend == 0 ? glifistore_lifecycle(path, options, input, parameters)
                                          : reference_lifecycle(path, options, input, parameters, settings);
            if (scratch) {
                require(checked(wal_size(path, backend != 0)) == 0, "lifecycle left a nonempty WAL");
                checked(scratch->cleanup());
            }
        }
        observations.push_back(times);
    }
    checked(print_configuration(options, *settings));
    for (std::size_t index = 0; index < observations.size(); ++index) {
        report(index + 1, false, observations[index][0]);
        report(index + 1, true, observations[index][1]);
    }
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
