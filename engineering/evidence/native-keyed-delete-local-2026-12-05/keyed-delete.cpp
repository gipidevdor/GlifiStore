// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Measure one keyed deletion using the stock fixture and durability settings.
#define main glifistore_stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include <stdexcept>
#include <sys/resource.h>
#include <type_traits>

namespace {

constexpr std::string_view kDelete = "DELETE FROM samples WHERE id = ?";
constexpr std::string_view kReverseKeys = "UPDATE samples SET id = ? - id";
constexpr std::string_view kSurvivors = "SELECT id, value FROM samples ORDER BY id";
constexpr std::size_t kWarmRows = 100'000;
constexpr std::size_t kWarmupExecutions = 3;
static_assert(kWarmRows <= kMaximumRows);

/// Unwrap a checked operation, preserving its diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

/// Report a mismatched fixture or observation.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

struct Fixture {
    Mode mode;
    std::size_t rows;
    std::string_view position;
    bool indirect;
    bool warm;

    /// Convert a physical hit position to its key in the selected native layout.
    std::int64_t key() const {
        const auto count = static_cast<std::int64_t>(rows);
        const auto ordinal = position == "first" ? 1 : position == "middle" ? (count + 1) / 2 : count;
        return position == "miss" ? count + 1 : seed_key(ordinal);
    }

    /// The stock row at the original ordinal retains its value after key reversal.
    std::int64_t seed_key(std::int64_t key_value) const {
        return indirect ? static_cast<std::int64_t>(rows) + 1 - key_value : key_value;
    }

    /// A miss preserves all of the original rows.
    std::size_t affected() const {
        return position == "miss" ? 0 : 1;
    }

    /// The result count follows from the one-key predicate and the unique seed.
    std::size_t survivors() const {
        return rows - affected();
    }
};

struct Observation {
    Sample sample;
    std::uint64_t live_digest = 0;
    std::optional<std::uint64_t> reopen_digest;
    std::uintmax_t peak_before_verification = 0;
};

/// Read the peak since process start, including fixture construction.
std::uintmax_t peak_rss_bytes() {
    struct rusage usage{};
    require(getrusage(RUSAGE_SELF, &usage) == 0 && usage.ru_maxrss > 0, "cannot read Darwin peak RSS");
    return static_cast<std::uintmax_t>(usage.ru_maxrss);
}

/// Check the next sorted survivor and fold its exact integer values into the result digest.
std::uint64_t verify_survivor(const Fixture& fixture, std::size_t ordinal, std::int64_t key,
                              std::int64_t value, std::uint64_t digest) {
    auto expected = static_cast<std::int64_t>(ordinal + 1);
    expected += expected >= fixture.key() ? 1 : 0;
    require(key == expected && value == fixture.seed_key(expected) % 997 - 498,
            "incorrect surviving row after DELETE");
    constexpr std::uint64_t prime = 1'099'511'628'211ULL;
    digest = (digest ^ static_cast<std::uint64_t>(key)) * prime;
    return (digest ^ static_cast<std::uint64_t>(value)) * prime;
}

/// Verify labels and exact sorted survivor sequence in the owning result.
std::uint64_t verify_survivors(const Database& database, const Fixture& fixture) {
    const auto result = take(database.query(kSurvivors));
    require(result.columns == std::vector<std::string>{"id", "value"} &&
                result.rows.size() == fixture.survivors(),
            "GlifiStore survivor shape after DELETE");
    std::uint64_t digest = 0xcbf2'9ce4'8422'2325ULL;
    for (std::size_t ordinal = 0; ordinal < result.rows.size(); ++ordinal) {
        const auto& cells = result.rows[ordinal].values;
        require(cells.size() == 2, "GlifiStore survivor width after DELETE");
        digest = verify_survivor(fixture, ordinal, std::get<std::int64_t>(cells[0]),
                                 std::get<std::int64_t>(cells[1]), digest);
    }
    return digest;
}

/// Stream the exact survivor sequence and verify completion after the last row.
std::uint64_t verify_survivors(sqlite3* database, const Fixture& fixture) {
    auto statement = take(prepare(database, kSurvivors));
    auto* handle = statement.get();
    const auto* id_name = sqlite3_column_name(handle, 0);
    const auto* value_name = sqlite3_column_name(handle, 1);
    require(sqlite3_column_count(handle) == 2 && id_name && value_name && std::string_view(id_name) == "id" &&
                std::string_view(value_name) == "value",
            "reference survivor labels after DELETE");
    std::uint64_t digest = 0xcbf2'9ce4'8422'2325ULL;
    for (std::size_t ordinal = 0; ordinal < fixture.survivors(); ++ordinal) {
        require(sqlite3_step(handle) == SQLITE_ROW && sqlite3_column_type(handle, 0) == SQLITE_INTEGER &&
                    sqlite3_column_type(handle, 1) == SQLITE_INTEGER,
                "reference survivor row after DELETE");
        digest = verify_survivor(fixture, ordinal, sqlite3_column_int64(handle, 0),
                                 sqlite3_column_int64(handle, 1), digest);
    }
    require(sqlite3_step(handle) == SQLITE_DONE, "reference survivor result has an unexpected tail");
    take(finish(database, statement));
    return digest;
}

/// Time preparation and commit, then check live and reopened states.
Observation measure_glifistore(const std::filesystem::path& path, const Fixture& fixture,
                               std::span<const Batch> inputs) {
    Observation observation;
    auto& point = observation.sample.point.emplace();
    const bool file = fixture.mode == Mode::file;
    {
        auto database = take(Database::open(path, glifistore::DatabaseOptions{1}));
        take(database.execute(kCreatePoint));
        take(insert_glifistore(database, inputs));
        if (fixture.indirect) {
            require(take(database.execute(kReverseKeys, static_cast<std::int64_t>(fixture.rows) + 1))
                            .affected_rows == fixture.rows,
                    "GlifiStore key reversal did not affect every seed row");
        }
        if (file) {
            require(take(wal_size(path, false)) == 0, "GlifiStore seed left WAL bytes");
        }
        if (fixture.warm) {
            const std::array<Value, 1> miss{static_cast<std::int64_t>(fixture.rows) + 1};
            auto warmup = take(database.begin_transaction());
            for (std::size_t index = 0; index < kWarmupExecutions; ++index) {
                require(take(warmup.execute(kDelete, miss)).affected_rows == 0,
                        "GlifiStore warmup DELETE hit");
            }
            warmup.rollback();
        }

        const std::array<Value, 1> parameters{fixture.key()};
        const auto prepare_start = Clock::now();
        auto transaction = take(database.begin_transaction());
        const auto deleted = transaction.execute(kDelete, parameters);
        point.prepare_ns = elapsed(prepare_start);
        require(take(deleted).affected_rows == fixture.affected(), "GlifiStore DELETE count mismatch");
        const auto commit_start = Clock::now();
        const auto committed = transaction.commit();
        point.commit_ns = elapsed(commit_start);
        take(committed);
        point.commit_and_checkpoint_ns = point.commit_ns;
        if (file) {
            point.wal_bytes_after_commit = take(wal_size(path, false));
            require(*point.wal_bytes_after_commit == 0, "GlifiStore commit left WAL bytes");
        }
        observation.peak_before_verification = peak_rss_bytes();
        observation.live_digest = verify_survivors(database, fixture);
    }
    if (file) {
        const auto reopened = take(Database::open(path, glifistore::DatabaseOptions{1}));
        observation.reopen_digest = verify_survivors(reopened, fixture);
    }
    return observation;
}

/// Time the reference statement, commit and WAL retirement as separate intervals.
Observation measure_reference(const std::filesystem::path& path, const Fixture& fixture,
                              std::span<const Batch> inputs) {
    Observation observation;
    auto& sample = observation.sample;
    auto& point = sample.point.emplace();
    const bool file = fixture.mode == Mode::file;
    auto database = take(open_sqlite(path));
    sample.sqlite_settings = take(configure_sqlite(database.get(), fixture.mode));
    require(take(pragma(database.get(), "PRAGMA threads=0")) == Value{std::int64_t{0}} &&
                take(pragma(database.get(), "PRAGMA threads")) == Value{std::int64_t{0}},
            "reference auxiliary workers were not disabled");
    take(execute(database.get(), kCreatePoint));
    if (file) {
        take(checkpoint(database.get()));
    }
    take(insert_sqlite(database.get(), inputs, fixture.mode));
    if (file) {
        require(take(wal_size(path, true)) == 0, "reference seed left WAL bytes");
    }
    if (fixture.warm) {
        const std::array<Value, 1> miss{static_cast<std::int64_t>(fixture.rows) + 1};
        take(execute(database.get(), "BEGIN"));
        for (std::size_t index = 0; index < kWarmupExecutions; ++index) {
            take(mutate_sqlite(database.get(), kDelete, miss, 0, "reference warmup DELETE"));
        }
        take(execute(database.get(), "ROLLBACK"));
    }

    const std::array<Value, 1> parameters{fixture.key()};
    const auto prepare_start = Clock::now();
    take(execute(database.get(), "BEGIN"));
    const auto deleted =
        mutate_sqlite(database.get(), kDelete, parameters, fixture.affected(), "reference DELETE");
    point.prepare_ns = elapsed(prepare_start);
    take(deleted);
    const auto commit_start = Clock::now();
    const auto committed = execute(database.get(), "COMMIT");
    point.commit_ns = elapsed(commit_start);
    take(committed);
    point.commit_and_checkpoint_ns = point.commit_ns;
    if (file) {
        point.wal_bytes_after_commit = take(wal_size(path, true));
        require(fixture.affected() == 0 || *point.wal_bytes_after_commit > 0,
                "reference DELETE hit produced no WAL frames");
        const auto checkpoint_start = Clock::now();
        const auto retired = checkpoint(database.get());
        point.checkpoint_ns = elapsed(checkpoint_start);
        take(retired);
        require(*point.checkpoint_ns <= std::numeric_limits<std::int64_t>::max() - point.commit_ns,
                "reference retirement timing overflow");
        point.commit_and_checkpoint_ns += *point.checkpoint_ns;
        require(take(wal_size(path, true)) == 0, "reference checkpoint left WAL bytes");
    }
    observation.peak_before_verification = peak_rss_bytes();
    observation.live_digest = verify_survivors(database.get(), fixture);
    take(close_sqlite(database));
    if (file) {
        auto reopened = take(open_sqlite(path));
        observation.reopen_digest = verify_survivors(reopened.get(), fixture);
        take(close_sqlite(reopened));
    }
    return observation;
}

/// Reuse the stock seed and emit the same reversed key-to-value mapping for the reference.
std::vector<Batch> fixture_inputs(const Fixture& fixture, bool reference) {
    auto inputs = batches(fixture.rows);
    if (reference && fixture.indirect) {
        for (auto& batch : inputs) {
            for (std::size_t index = 0; index < batch.parameters.size(); index += 2) {
                const auto key = std::get<std::int64_t>(batch.parameters[index]);
                batch.parameters[index + 1] = fixture.seed_key(key) % 997 - 498;
            }
        }
    }
    return inputs;
}

/// Record the same configured identity on both native builds and retain reference settings.
void emit_configuration(const Observation& observation) {
    std::cout << "{\"record\":\"configuration\",\"configure_revision\":"
              << json_string(GLIFISTORE_SQLCMP_REVISION)
              << ",\"configure_dirty_state\":" << json_string(GLIFISTORE_SQLCMP_DIRTY)
              << ",\"build_configuration\":" << json_string(GLIFISTORE_SQLCMP_CONFIG)
              << ",\"compiler\":" << json_string(GLIFISTORE_SQLCMP_COMPILER)
              << ",\"architecture\":" << json_string(GLIFISTORE_SQLCMP_PROCESSOR)
              << ",\"native_workers\":1,\"native_paged_rows\":false";
    if (const auto& settings = observation.sample.sqlite_settings) {
        std::cout << ",\"reference_version\":" << json_string(sqlite3_libversion())
                  << ",\"reference_header_version\":" << json_string(SQLITE_VERSION)
                  << ",\"reference_source_id\":" << json_string(sqlite3_sourceid())
                  << ",\"reference_auxiliary_workers\":0,\"journal\":" << json_string(settings->journal_mode)
                  << ",\"pragmas\":{";
        for (std::size_t index = 0; index < settings->pragmas.size(); ++index) {
            const auto& [name, value] = settings->pragmas[index];
            std::cout << (index == 0 ? "" : ",") << json_string(name) << ':' << value;
        }
        std::cout << '}';
    }
    std::cout << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 7 || (argc == 8 && std::string_view(argv[7]) == "--warm"),
            "usage: keyed-delete BACKEND MODE ROWS POSITION LAYOUT SCRATCH [--warm]");
    const std::string_view backend = argv[1];
    const bool reference = backend == "sqlite";
    require(reference || backend == "glifistore", "unknown benchmark backend");
    const std::string_view mode = argv[2];
    require(mode == "memory" || mode == "file", "unknown storage mode");
    const auto rows = take(number(argv[3]));
    require(rows > 1 && rows <= kMaximumRows, "row count outside fixture bounds");
    const std::string_view position = argv[4];
    require(position == "first" || position == "middle" || position == "last" || position == "miss",
            "unknown delete position");
    const std::string_view layout = argv[5];
    require(layout == "ordered" || (layout == "indirect" && mode == "memory"), "unknown delete layout");
    const bool warm = argc == 8;
    require(!warm || (mode == "memory" && layout == "ordered" && rows == kWarmRows), "unknown warm fixture");
    require(kCompilerOptimizationEnabled && std::string_view(GLIFISTORE_SQLCMP_CONFIG) == "Release" &&
                !(GLIFISTORE_SQLCMP_ASAN || GLIFISTORE_SQLCMP_TSAN || GLIFISTORE_SQLCMP_COVERAGE ||
                  GLIFISTORE_SQLCMP_FUZZING),
            "benchmark requires an optimized native Release build");
    const Fixture fixture{mode == "file" ? Mode::file : Mode::memory, rows, position, layout == "indirect",
                          warm};
    const auto inputs = fixture_inputs(fixture, reference);
    std::unique_ptr<Scratch> scratch;
    std::filesystem::path path{":memory:"};
    if (fixture.mode == Mode::file) {
        scratch = take(Scratch::create(argv[6]));
        path = scratch->directory() / (reference ? "delete.sqlite" : "delete.gsdb");
    }
    auto observation =
        reference ? measure_reference(path, fixture, inputs) : measure_glifistore(path, fixture, inputs);
    if (scratch) {
        require(observation.reopen_digest == observation.live_digest, "reopened result digest differs");
        take(inspect_and_remove(path, reference, observation.sample));
        take(scratch->cleanup());
        require(observation.sample.wal_bytes == 0 && observation.sample.main_bytes > 0,
                "unexpected final file extents");
    }
    emit_configuration(observation);
    std::cout << "{\"record\":\"fixture\",\"mode\":" << json_string(mode) << ",\"rows\":" << rows
              << ",\"workload\":\"keyed_delete\",\"position\":" << json_string(position)
              << ",\"layout\":" << json_string(layout)
              << ",\"sql_temperature\":" << json_string(warm ? "warm" : "cold")
              << ",\"warmup_executions\":" << (warm ? kWarmupExecutions : 0)
              << ",\"point_key\":" << fixture.key() << ",\"affected_rows\":" << fixture.affected()
              << ",\"surviving_rows\":" << fixture.survivors()
              << ",\"live_digest\":" << observation.live_digest << ",\"reopen_digest\":";
    print_optional_number(observation.reopen_digest);
    std::cout << ",\"peak_before_verification_bytes\":" << observation.peak_before_verification
              << ",\"peak_rss_bytes\":" << peak_rss_bytes() << "}\n";
    print_sample(backend, 0, observation.sample);
    std::cout.flush();
    return std::cout ? 0 : 1;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
