// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Measure one keyed deletion using the stock fixture and durability settings.
#define main glifistore_stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include <stdexcept>
#include <type_traits>

namespace {

static_assert(kPointKey == 1);

constexpr std::string_view kDelete = "DELETE FROM samples WHERE id = ?";
constexpr std::string_view kSurvivors = "SELECT id, value FROM samples ORDER BY id";
const std::array<Value, 1> kDeleteParameters{kPointKey};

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

/// Check the next surviving stock key and its original seed value.
void verify_survivor(std::size_t ordinal, std::int64_t key, std::int64_t value) {
    const auto expected = static_cast<std::int64_t>(ordinal + 2);
    require(key == expected && value == expected % 997 - 498, "incorrect surviving row after DELETE");
}

/// Verify the projected labels and the exact sorted survivor sequence.
void verify_survivors(const Database& database, std::size_t rows) {
    const auto result = take(database.query(kSurvivors));
    require(result.columns == std::vector<std::string>{"id", "value"} && result.rows.size() == rows - 1,
            "GlifiStore survivor shape after DELETE");
    for (std::size_t ordinal = 0; ordinal < result.rows.size(); ++ordinal) {
        const auto& cells = result.rows[ordinal].values;
        require(cells.size() == 2, "GlifiStore survivor width after DELETE");
        verify_survivor(ordinal, std::get<std::int64_t>(cells[0]), std::get<std::int64_t>(cells[1]));
    }
}

/// Stream the exact survivor sequence and require completion immediately after its last row.
void verify_survivors(sqlite3* database, std::size_t rows) {
    auto statement = take(prepare(database, kSurvivors));
    auto* handle = statement.get();
    const auto* id_name = sqlite3_column_name(handle, 0);
    const auto* value_name = sqlite3_column_name(handle, 1);
    require(sqlite3_column_count(handle) == 2 && id_name && value_name && std::string_view(id_name) == "id" &&
                std::string_view(value_name) == "value",
            "reference survivor labels after DELETE");
    for (std::size_t ordinal = 0; ordinal < rows - 1; ++ordinal) {
        require(sqlite3_step(handle) == SQLITE_ROW && sqlite3_column_type(handle, 0) == SQLITE_INTEGER &&
                    sqlite3_column_type(handle, 1) == SQLITE_INTEGER,
                "reference survivor row after DELETE");
        verify_survivor(ordinal, sqlite3_column_int64(handle, 0), sqlite3_column_int64(handle, 1));
    }
    require(sqlite3_step(handle) == SQLITE_DONE, "reference survivor result has an unexpected tail");
    take(finish(database, statement));
}

/// Time statement preparation and the durable commit, then check the live and reopened states.
Sample measure_glifistore(const std::filesystem::path& path, std::size_t rows,
                          std::span<const Batch> inputs) {
    Sample sample;
    auto& point = sample.point.emplace();
    {
        auto database = take(Database::open(path, glifistore::DatabaseOptions{1}));
        take(database.execute(kCreatePoint));
        take(insert_glifistore(database, inputs));
        require(take(wal_size(path, false)) == 0, "GlifiStore seed left WAL bytes");

        const auto prepare_start = Clock::now();
        auto transaction = take(database.begin_transaction());
        const auto deleted = transaction.execute(kDelete, kDeleteParameters);
        point.prepare_ns = elapsed(prepare_start);
        require(deleted && deleted->affected_rows == 1, "GlifiStore DELETE must affect one row");
        const auto commit_start = Clock::now();
        const auto committed = transaction.commit();
        point.commit_ns = elapsed(commit_start);
        take(committed);
        point.commit_and_checkpoint_ns = point.commit_ns;
        point.wal_bytes_after_commit = take(wal_size(path, false));
        require(*point.wal_bytes_after_commit == 0, "GlifiStore commit left WAL bytes");
        verify_survivors(database, rows);
    }
    const auto reopened = take(Database::open(path, glifistore::DatabaseOptions{1}));
    verify_survivors(reopened, rows);
    return sample;
}

/// Time the reference statement, commit and WAL retirement as separate intervals.
Sample measure_reference(const std::filesystem::path& path, std::size_t rows, std::span<const Batch> inputs) {
    Sample sample;
    auto& point = sample.point.emplace();
    auto database = take(open_sqlite(path));
    sample.sqlite_settings = take(configure_sqlite(database.get(), Mode::file));
    take(execute(database.get(), kCreatePoint));
    take(checkpoint(database.get()));
    take(insert_sqlite(database.get(), inputs, Mode::file));
    require(take(wal_size(path, true)) == 0, "reference seed left WAL bytes");

    const auto prepare_start = Clock::now();
    take(execute(database.get(), "BEGIN"));
    const auto deleted = mutate_sqlite(database.get(), kDelete, kDeleteParameters, 1, "reference DELETE");
    point.prepare_ns = elapsed(prepare_start);
    take(deleted);
    const auto commit_start = Clock::now();
    const auto committed = execute(database.get(), "COMMIT");
    point.commit_ns = elapsed(commit_start);
    take(committed);
    point.wal_bytes_after_commit = take(wal_size(path, true));
    require(*point.wal_bytes_after_commit > 0, "reference DELETE commit produced no WAL frames");
    const auto checkpoint_start = Clock::now();
    const auto retired = checkpoint(database.get());
    point.checkpoint_ns = elapsed(checkpoint_start);
    take(retired);
    require(*point.checkpoint_ns <= std::numeric_limits<std::int64_t>::max() - point.commit_ns,
            "reference retirement timing overflow");
    point.commit_and_checkpoint_ns = point.commit_ns + *point.checkpoint_ns;
    require(take(wal_size(path, true)) == 0, "reference checkpoint left WAL bytes");
    verify_survivors(database.get(), rows);
    take(close_sqlite(database));

    auto reopened = take(open_sqlite(path));
    verify_survivors(reopened.get(), rows);
    take(close_sqlite(reopened));
    return sample;
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: keyed-delete BACKEND ROWS SCRATCH");
    const std::string_view backend = argv[1];
    const bool reference = backend == "sqlite";
    require(reference || backend == "glifistore", "unknown benchmark backend");
    const auto rows = take(number(argv[2]));
    require(rows > 1 && rows <= kMaximumRows, "row count outside fixture bounds");
    const auto inputs = batches(rows);
    const auto scratch = take(Scratch::create(argv[3]));
    const auto path = scratch->directory() / (reference ? "delete.sqlite" : "delete.gsdb");
    auto sample = reference ? measure_reference(path, rows, inputs) : measure_glifistore(path, rows, inputs);
    take(inspect_and_remove(path, reference, sample));
    take(scratch->cleanup());
    require(sample.wal_bytes == 0 && sample.main_bytes > 0, "unexpected final file extents");
    if (reference) {
        Options options;
        options.rows = rows;
        options.samples = 1;
        options.mode = Mode::file;
        options.workload = Workload::point_update;
        take(print_configuration(options, *sample.sqlite_settings));
    } else {
        std::cout << "{\"record\":\"configuration\",\"glifistore_workers\":1,\"configure_revision\":"
                  << json_string(GLIFISTORE_SQLCMP_REVISION)
                  << ",\"build_configuration\":" << json_string(GLIFISTORE_SQLCMP_CONFIG) << "}\n";
    }
    std::cout << "{\"record\":\"fixture\",\"mode\":\"file\",\"rows\":" << rows
              << ",\"workload\":\"keyed_delete\",\"point_key\":" << kPointKey
              << ",\"affected_rows\":1,\"surviving_rows\":" << rows - 1 << "}\n";
    print_sample(backend, 0, sample);
    std::cout.flush();
    return std::cout ? 0 : 1;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
