// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Supplement the fixed-width benchmark with a single extent-changing TEXT update.
#define main glifistore_stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include <stdexcept>
#include <type_traits>

namespace {

constexpr std::string_view kTextCreate = "CREATE TABLE samples (id BIGINT PRIMARY KEY, value TEXT NOT NULL)";
constexpr std::string_view kTextVerify = "SELECT id, value FROM samples ORDER BY id";
constexpr std::string_view kInitialText = "seed";
constexpr std::string_view kReplacementText = "a longer bound text value for the first key";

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

std::vector<Batch> text_batches(std::size_t rows) {
    auto inputs = batches(rows);
    for (auto& batch : inputs) {
        for (std::size_t index = 1; index < batch.parameters.size(); index += 2) {
            batch.parameters[index] = std::string(kInitialText);
        }
    }
    return inputs;
}

void mutate_text_sqlite(sqlite3* database, std::string_view sql, std::span<const Value> parameters,
                        std::size_t affected_rows) {
    auto statement = take(prepare(database, sql));
    require(parameters.size() <= 2 * kBatchRows && affected_rows <= kBatchRows, "mutation bounds");
    for (std::size_t index = 0; index < parameters.size(); ++index) {
        const auto slot = static_cast<int>(index + 1);
        const auto& value = parameters[index];
        const auto* string = std::get_if<std::string>(&value);
        // Borrowed parameters outlive this statement, including finalization.
        const auto status = string ? sqlite3_bind_text64(statement.get(), slot, string->data(),
                                                         string->size(), SQLITE_STATIC, SQLITE_UTF8)
                                   : sqlite3_bind_int64(statement.get(), slot, std::get<std::int64_t>(value));
        require(status == SQLITE_OK, "reference fixture bind failed");
    }
    require(sqlite3_step(statement.get()) == SQLITE_DONE &&
                sqlite3_changes(database) == static_cast<int>(affected_rows),
            "reference mutation failed or affected the wrong number of rows");
    take(finish(database, statement));
}

void verify_text(std::size_t ordinal, std::int64_t id, std::string_view value) {
    require(id == static_cast<std::int64_t>(ordinal + 1), "unexpected fixture key");
    require(value == (id == kPointKey ? kReplacementText : kInitialText), "unexpected fixture value");
}

void verify_text_rows(const Database& database, std::size_t rows) {
    const auto result = take(database.query(kTextVerify));
    require(result.columns == std::vector<std::string>{"id", "value"} && result.rows.size() == rows,
            "unexpected projected fixture shape");
    for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
        const auto& values = result.rows[ordinal].values;
        require(values.size() == 2, "unexpected projected row width");
        verify_text(ordinal, std::get<std::int64_t>(values[0]), std::get<std::string>(values[1]));
    }
}

void verify_text_rows(sqlite3* database, std::size_t rows) {
    auto statement = take(prepare(database, kTextVerify));
    const auto* id_name = sqlite3_column_name(statement.get(), 0);
    const auto* value_name = sqlite3_column_name(statement.get(), 1);
    require(sqlite3_column_count(statement.get()) == 2 && id_name && value_name &&
                std::string_view(id_name) == "id" && std::string_view(value_name) == "value",
            "unexpected reference projected columns");
    for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
        require(sqlite3_step(statement.get()) == SQLITE_ROW &&
                    sqlite3_column_type(statement.get(), 0) == SQLITE_INTEGER &&
                    sqlite3_column_type(statement.get(), 1) == SQLITE_TEXT,
                "unexpected reference row or value type");
        const auto* text = sqlite3_column_text(statement.get(), 1);
        const auto bytes = sqlite3_column_bytes(statement.get(), 1);
        require(text && bytes >= 0, "missing reference TEXT result");
        verify_text(ordinal, sqlite3_column_int64(statement.get(), 0),
                    std::string_view(reinterpret_cast<const char*>(text), static_cast<std::size_t>(bytes)));
    }
    require(sqlite3_step(statement.get()) == SQLITE_DONE, "unexpected reference fixture tail");
    take(finish(database, statement));
}

Sample text_glifistore(const std::filesystem::path& path, std::size_t rows,
                       std::span<const Value> parameters) {
    Sample sample;
    auto& point = sample.point.emplace();
    {
        auto database = take(Database::open(path, glifistore::DatabaseOptions{1}));
        take(database.execute(kTextCreate));
        take(insert_glifistore(database, text_batches(rows)));
        require(take(wal_size(path, false)) == 0, "GlifiStore seed left WAL bytes");

        const auto prepare_start = Clock::now();
        auto transaction = take(database.begin_transaction());
        const auto updated = transaction.execute(kPointUpdate, parameters);
        point.prepare_ns = elapsed(prepare_start);
        require(updated && updated->affected_rows == 1, "GlifiStore extent-changing update failed");
        const auto commit_start = Clock::now();
        const auto committed = transaction.commit();
        point.commit_ns = elapsed(commit_start);
        take(committed);
        point.commit_and_checkpoint_ns = point.commit_ns;
        point.wal_bytes_after_commit = take(wal_size(path, false));
        require(*point.wal_bytes_after_commit == 0, "GlifiStore commit left WAL bytes");
        verify_text_rows(database, rows);
    }
    const auto reopened = take(Database::open(path, glifistore::DatabaseOptions{1}));
    verify_text_rows(reopened, rows);
    return sample;
}

Sample text_sqlite(const std::filesystem::path& path, std::size_t rows, std::span<const Value> parameters) {
    Sample sample;
    auto& point = sample.point.emplace();
    auto database = take(open_sqlite(path));
    sample.sqlite_settings = take(configure_sqlite(database.get(), Mode::file));
    take(execute(database.get(), kTextCreate));
    take(checkpoint(database.get()));
    take(execute(database.get(), "BEGIN"));
    for (const auto& batch : text_batches(rows)) {
        mutate_text_sqlite(database.get(), batch.sql, batch.parameters, batch.rows);
    }
    take(execute(database.get(), "COMMIT"));
    take(checkpoint(database.get()));
    require(take(wal_size(path, true)) == 0, "reference seed left WAL bytes");

    const auto prepare_start = Clock::now();
    take(execute(database.get(), "BEGIN"));
    mutate_text_sqlite(database.get(), kPointUpdate, parameters, 1);
    point.prepare_ns = elapsed(prepare_start);
    const auto commit_start = Clock::now();
    const auto committed = execute(database.get(), "COMMIT");
    point.commit_ns = elapsed(commit_start);
    take(committed);
    point.wal_bytes_after_commit = take(wal_size(path, true));
    require(*point.wal_bytes_after_commit > 0, "reference update produced no WAL frames");
    const auto checkpoint_start = Clock::now();
    const auto retired = checkpoint(database.get());
    point.checkpoint_ns = elapsed(checkpoint_start);
    take(retired);
    require(*point.checkpoint_ns <= std::numeric_limits<std::int64_t>::max() - point.commit_ns,
            "reference retirement timing overflow");
    point.commit_and_checkpoint_ns = point.commit_ns + *point.checkpoint_ns;
    require(take(wal_size(path, true)) == 0, "reference checkpoint left WAL bytes");
    verify_text_rows(database.get(), rows);
    take(close_sqlite(database));

    auto reopened = take(open_sqlite(path));
    verify_text_rows(reopened.get(), rows);
    take(close_sqlite(reopened));
    return sample;
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: variable-width BACKEND ROWS SCRATCH");
    const std::string_view backend = argv[1];
    const bool reference = backend == "sqlite";
    require(reference || backend == "glifistore", "unknown benchmark backend");
    const auto rows = take(number(argv[2]));
    require(rows > 0 && rows <= kMaximumRows, "row count outside fixture bounds");
    const auto scratch = take(Scratch::create(argv[3]));
    const auto path = scratch->directory() / (reference ? "text.sqlite" : "text.gsdb");
    const std::array<Value, 2> parameters{std::string(kReplacementText), kPointKey};
    auto sample = reference ? text_sqlite(path, rows, parameters) : text_glifistore(path, rows, parameters);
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
    // The runner substitutes these fixture values for the stock configuration's
    // integer workload fields, while retaining the stock engine settings.
    std::cout << "{\"record\":\"fixture\",\"mode\":\"file\",\"rows\":" << rows
              << ",\"workload\":\"variable_width_point_update\",\"point_key\":" << kPointKey
              << ",\"initial_value\":" << json_string(kInitialText)
              << ",\"point_value\":" << json_string(kReplacementText) << "}\n";
    print_sample(backend, 0, sample);
    std::cout.flush();
    return std::cout ? 0 : 1;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
