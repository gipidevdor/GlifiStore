// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <sqlite3.h>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

#ifndef GLIFISTORE_SQLCMP_CONFIG_FLAGS_HEX
#define GLIFISTORE_SQLCMP_CONFIG_FLAGS_HEX "756e6b6e6f776e"
#endif

namespace {

using glifistore::Database;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Value;
using Clock = std::chrono::steady_clock;
static_assert(Clock::is_steady);

constexpr std::size_t kMaximumRows = 100000;
constexpr std::size_t kMaximumSamples = 9;
constexpr std::size_t kBatchRows = 128;
#if defined(__OPTIMIZE__) && __OPTIMIZE__ > 0
constexpr bool kCompilerOptimizationEnabled = true;
#else
constexpr bool kCompilerOptimizationEnabled = false;
#endif
constexpr std::string_view kCreate = "CREATE TABLE samples (id BIGINT NOT NULL, value BIGINT NOT NULL)";
constexpr std::string_view kCreatePoint =
    "CREATE TABLE samples (id INTEGER PRIMARY KEY NOT NULL, value BIGINT NOT NULL)";
constexpr std::string_view kPointUpdate = "UPDATE samples SET value = ? WHERE id = ?";
constexpr std::string_view kPointVerify = "SELECT id, value FROM samples";
constexpr std::int64_t kPointKey = 1;
constexpr std::int64_t kPointValue = -496;
constexpr std::string_view kAggregate =
    "SELECT COUNT(*) AS n, SUM(value) AS total, SUM(id) AS ids FROM samples";
static_assert(kMaximumRows <= glifistore::detail::kMaxRows);
static_assert(2 * kMaximumRows <= glifistore::detail::kMaxCells);
static_assert(18 * kMaximumRows + 1024 <= glifistore::detail::kMaxCatalogBytes);

enum class Mode { memory, file };
enum class Workload { bulk_aggregate, point_update };

struct Options {
    std::size_t rows = 1000;
    std::size_t samples = 3;
    Mode mode = Mode::memory;
    Workload workload = Workload::bulk_aggregate;
    std::filesystem::path directory;
    bool help = false;
};

struct Expected {
    std::int64_t rows;
    std::int64_t total;
    std::int64_t ids;
};

struct Batch {
    std::string sql;
    std::vector<Value> parameters;
    std::size_t rows;
};

struct Settings {
    std::string journal_mode;
    std::vector<std::pair<std::string, std::int64_t>> pragmas;
    bool operator==(const Settings&) const = default;
};

struct PointTimings {
    std::int64_t prepare_ns = 0;
    std::int64_t commit_ns = 0;
    std::int64_t commit_and_checkpoint_ns = 0;
    std::optional<std::int64_t> checkpoint_ns;
    std::optional<std::uintmax_t> wal_bytes_after_commit;
};

struct Sample {
    std::int64_t insert_ns = 0;
    std::int64_t aggregate_ns = 0;
    std::uintmax_t main_bytes = 0;
    std::uintmax_t wal_bytes = 0;
    std::optional<Settings> sqlite_settings;
    std::optional<PointTimings> point;
};

/// Parses a complete unsigned decimal option.
[[nodiscard]] Result<std::size_t> number(std::string_view text) {
    std::size_t value = 0;
    const auto conversion = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || conversion.ec != std::errc{} || conversion.ptr != text.data() + text.size()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "expected an unsigned decimal integer"});
    }
    return value;
}

/// Validates the comparison mode, workload, row count and sample count.
[[nodiscard]] Result<Options> parse_arguments(std::span<const std::string_view> arguments) {
    Options options;
    if (arguments.size() == 1 && arguments[0] == "--help") {
        options.help = true;
        return options;
    }
    constexpr std::array<std::string_view, 5> names{"--rows", "--samples", "--mode", "--directory",
                                                    "--workload"};
    std::array<bool, names.size()> seen{};
    for (std::size_t index = 0; index < arguments.size(); index += 2) {
        const auto name = arguments[index];
        if (index + 1 == arguments.size()) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "missing benchmark option value"});
        }
        const auto value = arguments[index + 1];
        const auto option = std::ranges::find(names, name);
        if (option == names.end()) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "unknown benchmark option"});
        }
        const auto slot = static_cast<std::size_t>(option - names.begin());
        if (seen[slot]) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "duplicate benchmark option"});
        }
        seen[slot] = true;
        if (slot < 2) {
            const auto parsed = number(value);
            if (!parsed) {
                return std::unexpected(parsed.error());
            }
            if (slot == 0) {
                if (*parsed == 0 || *parsed > kMaximumRows) {
                    return std::unexpected(
                        Error{ErrorCode::invalid_argument, "rows must be between 1 and 100000"});
                }
                options.rows = *parsed;
            } else {
                if (*parsed == 0 || *parsed > kMaximumSamples || *parsed % 2 == 0) {
                    return std::unexpected(
                        Error{ErrorCode::invalid_argument, "samples must be odd and between 1 and 9"});
                }
                options.samples = *parsed;
            }
        } else if (slot == 2) {
            if (value != "memory" && value != "file") {
                return std::unexpected(Error{ErrorCode::invalid_argument, "mode must be memory or file"});
            }
            options.mode = value == "memory" ? Mode::memory : Mode::file;
        } else if (slot == 3) {
            options.directory = value;
        } else if (value == "point-update") {
            options.workload = Workload::point_update;
        } else {
            return std::unexpected(Error{ErrorCode::invalid_argument, "workload must be point-update"});
        }
    }
    if ((options.mode == Mode::file && options.directory.empty()) ||
        (options.mode == Mode::memory && seen[3])) {
        return std::unexpected(Error{ErrorCode::invalid_argument,
                                     "file mode requires --directory; memory mode does not accept it"});
    }
    return options;
}

/// Derives exact aggregate results from complete fixture cycles and their remainder.
Expected expected(std::size_t rows) {
    // rows <= 100000; these products fit in signed 64 bits. Each full 997-value cycle sums to zero.
    const auto count = static_cast<std::int64_t>(rows);
    const auto remainder = count % 997;
    return {count, remainder * (remainder + 1) / 2 - 498 * remainder, count * (count + 1) / 2};
}

/// Builds bounded parameterized batches from the deterministic integer fixture.
std::vector<Batch> batches(std::size_t rows) {
    std::vector<Batch> result;
    result.reserve((rows + kBatchRows - 1) / kBatchRows);
    for (std::size_t start = 0; start < rows;) {
        const auto count = std::min(kBatchRows, rows - start);
        Batch batch{"INSERT INTO samples VALUES ", {}, count};
        batch.parameters.reserve(count * 2);
        for (std::size_t index = 0; index < count; ++index) {
            batch.sql += index == 0 ? "(?,?)" : ",(?,?)";
            const auto id = static_cast<std::int64_t>(start + index + 1);
            batch.parameters.emplace_back(id);
            batch.parameters.emplace_back(id % 997 - 498);
        }
        result.push_back(std::move(batch));
        start += count;
    }
    return result;
}

/// Checks the aggregate column labels and exact typed results.
[[nodiscard]] Result<void> verify(const QueryResult& result, const Expected& oracle) {
    if (result.rows.size() != 1 || result.rows.front().values.size() != 3) {
        return std::unexpected(Error{ErrorCode::corruption, "aggregate result shape does not match oracle"});
    }
    const std::array expected_values{oracle.rows, oracle.total, oracle.ids};
    for (std::size_t index = 0; index < expected_values.size(); ++index) {
        const auto* actual = std::get_if<std::int64_t>(&result.rows.front().values[index]);
        if (!actual || *actual != expected_values[index]) {
            return std::unexpected(
                Error{ErrorCode::corruption, "aggregate result type or value does not match oracle"});
        }
    }
    return {};
}

class PointVerification {
  public:
    /// Allocates one presence flag per expected key for the point-update oracle.
    explicit PointVerification(std::size_t rows) : seen_(rows), remaining_(rows) {}

    /// Checks key bounds, uniqueness and the exact updated or original value.
    [[nodiscard]] bool accept(std::int64_t id, std::int64_t value) {
        if (id <= 0 || !std::in_range<std::size_t>(id) || static_cast<std::size_t>(id) > seen_.size()) {
            return false;
        }
        const auto index = static_cast<std::size_t>(id - 1);
        const auto oracle = id == kPointKey ? kPointValue : id % 997 - 498;
        if (seen_[index] || value != oracle) {
            return false;
        }
        seen_[index] = true;
        --remaining_;
        return true;
    }

    /// Checks that every expected key was seen once.
    [[nodiscard]] bool complete() const noexcept {
        return remaining_ == 0;
    }

  private:
    std::vector<bool> seen_;
    std::size_t remaining_;
};

/// Reads every projected row and checks it against the keyed update oracle.
[[nodiscard]] Result<void> verify_point_glifistore(const Database& database, std::size_t rows) {
    auto result = database.query(kPointVerify);
    if (!result) {
        return std::unexpected(result.error());
    }
    PointVerification verification(rows);
    for (const auto& row : result->rows) {
        if (row.values.size() != 2) {
            return std::unexpected(Error{ErrorCode::corruption, "GlifiStore point result row width"});
        }
        const auto* id = std::get_if<std::int64_t>(&row.values[0]);
        const auto* value = std::get_if<std::int64_t>(&row.values[1]);
        if (!id || !value || !verification.accept(*id, *value)) {
            return std::unexpected(Error{ErrorCode::corruption, "GlifiStore point result row mismatch"});
        }
    }
    if (!verification.complete()) {
        return std::unexpected(Error{ErrorCode::corruption, "GlifiStore point result missing rows"});
    }
    return {};
}

class Scratch {
    struct Token {};

  public:
    /// Records the exclusively created scratch path for ownership.
    Scratch(Token, std::filesystem::path directory) : directory_(std::move(directory)) {}

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    /// Attempts to remove only owned scratch files on a failure path.
    ~Scratch() {
        if (owns_) {
            std::error_code ignored;
            // Best-effort failure fallback, limited to the directory exclusively created by this owner.
            std::filesystem::remove_all(directory_, ignored);
        }
    }

    /// Creates a unique child within the existing benchmark scratch parent.
    [[nodiscard]] static Result<std::unique_ptr<Scratch>> create(const std::filesystem::path& parent) {
        std::error_code error;
        if (!std::filesystem::is_directory(parent, error) || error) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "scratch parent must already exist"});
        }
        const auto stamp = std::to_string(Clock::now().time_since_epoch().count());
        for (std::size_t attempt = 0; attempt < 64; ++attempt) {
            auto owner = std::make_unique<Scratch>(
                Token{}, parent / ("glifistore-reference-" + stamp + "-" + std::to_string(attempt)));
            if (std::filesystem::create_directory(owner->directory_, error)) {
                owner->owns_ = true;
                return owner;
            }
            if (error) {
                return std::unexpected(
                    Error{ErrorCode::io, "cannot create scratch child: " + error.message()});
            }
        }
        return std::unexpected(Error{ErrorCode::busy, "cannot reserve a unique scratch child"});
    }

    /// Borrows the path of the owned comparison directory.
    const std::filesystem::path& directory() const noexcept {
        return directory_;
    }

    /// Removes the scratch directory and checks for cleanup errors.
    [[nodiscard]] Result<void> cleanup() {
        std::error_code error;
        std::filesystem::remove_all(directory_, error);
        if (error) {
            return std::unexpected(Error{ErrorCode::io, "scratch cleanup failed: " + error.message()});
        }
        owns_ = false;
        return {};
    }

  private:
    std::filesystem::path directory_;
    bool owns_ = false;
};

struct SqliteCloser {
    /// Closes a native database handle on exceptional cleanup paths.
    void operator()(sqlite3* database) const noexcept {
        // Closing rolls back any open transaction after local statements are destroyed.
        static_cast<void>(sqlite3_close_v2(database));
    }
};

struct StatementCloser {
    /// Finalizes a native statement on exceptional cleanup paths.
    void operator()(sqlite3_stmt* statement) const noexcept {
        // Normal paths check finalize explicitly. Destruction is a best-effort failure fallback.
        static_cast<void>(sqlite3_finalize(statement));
    }
};

using SqliteOwner = std::unique_ptr<sqlite3, SqliteCloser>;
using StatementOwner = std::unique_ptr<sqlite3_stmt, StatementCloser>;

/// Attaches the native engine diagnostic to the failed operation.
Error sqlite_error(sqlite3* database, std::string_view operation) {
    return Error{ErrorCode::execution, std::string(operation) + ": " + sqlite3_errmsg(database)};
}

/// Opens a reference connection in no-mutex mode from the encoded path.
[[nodiscard]] Result<SqliteOwner> open_sqlite(const std::filesystem::path& path) {
    sqlite3* raw = nullptr;
    const auto encoded_name = path.u8string();
    const std::string name(reinterpret_cast<const char*>(encoded_name.data()), encoded_name.size());
    const int status = sqlite3_open_v2(
        name.c_str(), &raw, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr);
    SqliteOwner owner(raw);
    if (status != SQLITE_OK || !owner) {
        return std::unexpected(owner ? sqlite_error(owner.get(), "Reference open")
                                     : Error{ErrorCode::execution, "Reference open returned no handle"});
    }
    return owner;
}

/// Checks close and releases the handle only after the native call consumes it.
[[nodiscard]] Result<void> close_sqlite(SqliteOwner& owner) {
    if (sqlite3_close(owner.get()) != SQLITE_OK) {
        return std::unexpected(sqlite_error(owner.get(), "Reference close"));
    }
    owner.release(); // The checked close consumed the native handle.
    return {};
}

/// Admits the statement length and prepares an owning native handle.
[[nodiscard]] Result<StatementOwner> prepare(sqlite3* database, std::string_view sql) {
    if (!std::in_range<int>(sql.size())) {
        return std::unexpected(Error{ErrorCode::limit, "Reference statement exceeds API length range"});
    }
    sqlite3_stmt* raw = nullptr;
    const int status = sqlite3_prepare_v2(database, sql.data(), static_cast<int>(sql.size()), &raw, nullptr);
    StatementOwner statement(raw);
    if (status != SQLITE_OK || !statement) {
        return std::unexpected(sqlite_error(database, "Reference prepare"));
    }
    return statement;
}

/// Transfers the statement to native finalization and checks its status.
[[nodiscard]] Result<void> finish(sqlite3* database, StatementOwner& statement) {
    const int status = sqlite3_finalize(statement.release());
    if (status != SQLITE_OK) {
        return std::unexpected(sqlite_error(database, "Reference finalize"));
    }
    return {};
}

/// Prepares and executes a statement that completes without result rows.
[[nodiscard]] Result<void> execute(sqlite3* database, std::string_view sql) {
    auto statement = prepare(database, sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    if (sqlite3_step(statement->get()) != SQLITE_DONE) {
        return std::unexpected(sqlite_error(database, "Reference execute"));
    }
    return finish(database, *statement);
}

/// Reads one typed scalar setting and rejects missing or extra rows.
[[nodiscard]] Result<Value> pragma(sqlite3* database, std::string_view sql) {
    auto statement = prepare(database, sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    if (sqlite3_step(statement->get()) != SQLITE_ROW || sqlite3_column_count(statement->get()) != 1) {
        return std::unexpected(sqlite_error(database, "Reference PRAGMA returned no scalar"));
    }
    Value value;
    if (sqlite3_column_type(statement->get(), 0) == SQLITE_INTEGER) {
        value = static_cast<std::int64_t>(sqlite3_column_int64(statement->get(), 0));
    } else if (sqlite3_column_type(statement->get(), 0) == SQLITE_TEXT) {
        const auto* text = sqlite3_column_text(statement->get(), 0);
        const int bytes = sqlite3_column_bytes(statement->get(), 0);
        if (!text || bytes < 0) {
            return std::unexpected(sqlite_error(database, "Reference PRAGMA text conversion"));
        }
        value = std::string(reinterpret_cast<const char*>(text), static_cast<std::size_t>(bytes));
    } else {
        return std::unexpected(Error{ErrorCode::execution, "Reference PRAGMA returned an unexpected type"});
    }
    if (sqlite3_step(statement->get()) != SQLITE_DONE) {
        return std::unexpected(sqlite_error(database, "Reference PRAGMA returned extra rows"));
    }
    if (auto finalized = finish(database, *statement); !finalized) {
        return std::unexpected(finalized.error());
    }
    return value;
}

/// Applies the requested file settings and verifies effective durability parameters.
[[nodiscard]] Result<Settings> configure_sqlite(sqlite3* database, Mode mode) {
    if (mode == Mode::file) {
        const auto journal = pragma(database, "PRAGMA journal_mode=WAL");
        if (!journal || *journal != Value(std::string{"wal"})) {
            return std::unexpected(journal
                                       ? Error{ErrorCode::unsupported, "Reference did not accept WAL mode"}
                                       : journal.error());
        }
        constexpr std::array settings{"PRAGMA synchronous=FULL", "PRAGMA fullfsync=ON",
                                      "PRAGMA checkpoint_fullfsync=ON"};
        for (const auto* sql : settings) {
            if (auto configured = execute(database, sql); !configured) {
                return std::unexpected(configured.error());
            }
        }
        const auto automatic = pragma(database, "PRAGMA wal_autocheckpoint=0");
        if (!automatic || *automatic != Value(std::int64_t{0})) {
            return std::unexpected(
                automatic ? Error{ErrorCode::unsupported, "Reference automatic checkpoint setting"}
                          : automatic.error());
        }
    }
    Settings settings;
    const auto journal = pragma(database, "PRAGMA journal_mode");
    if (!journal || !std::holds_alternative<std::string>(*journal)) {
        return std::unexpected(journal ? Error{ErrorCode::execution, "Reference journal mode is not text"}
                                       : journal.error());
    }
    settings.journal_mode = std::get<std::string>(*journal);
    constexpr std::array names{"synchronous", "fullfsync",  "checkpoint_fullfsync", "wal_autocheckpoint",
                               "page_size",   "cache_size", "max_page_count"};
    for (const auto* name : names) {
        const auto value = pragma(database, std::string{"PRAGMA "} + name);
        if (!value || !std::holds_alternative<std::int64_t>(*value)) {
            return std::unexpected(value ? Error{ErrorCode::execution, "Reference numeric PRAGMA unavailable"}
                                         : value.error());
        }
        settings.pragmas.emplace_back(name, std::get<std::int64_t>(*value));
    }
    if (mode == Mode::file && (settings.journal_mode != "wal" || settings.pragmas[0].second != 2 ||
                               settings.pragmas[1].second != 1 || settings.pragmas[2].second != 1 ||
                               settings.pragmas[3].second != 0)) {
        return std::unexpected(
            Error{ErrorCode::unsupported, "Reference durability settings were not retained"});
    }
    return settings;
}

/// Runs a truncate checkpoint and checks that no WAL frames remain.
[[nodiscard]] Result<void> checkpoint(sqlite3* database) {
    int log_frames = -1;
    int checkpointed_frames = -1;
    if (sqlite3_wal_checkpoint_v2(database, "main", SQLITE_CHECKPOINT_TRUNCATE, &log_frames,
                                  &checkpointed_frames) != SQLITE_OK) {
        return std::unexpected(sqlite_error(database, "Reference checkpoint(TRUNCATE)"));
    }
    if (log_frames != 0 || checkpointed_frames != 0) {
        return std::unexpected(Error{ErrorCode::execution, "Reference WAL was not completely retired"});
    }
    return {};
}

/// Collects the reference aggregate result through its checked statement handle.
[[nodiscard]] Result<QueryResult> aggregate_sqlite(sqlite3* database) {
    auto statement = prepare(database, kAggregate);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    if (sqlite3_step(statement->get()) != SQLITE_ROW || sqlite3_column_count(statement->get()) != 3) {
        return std::unexpected(sqlite_error(database, "Reference aggregate row"));
    }
    QueryResult result;
    glifistore::Row row;
    for (int column = 0; column < 3; ++column) {
        const auto* name = sqlite3_column_name(statement->get(), column);
        if (!name || sqlite3_column_type(statement->get(), column) != SQLITE_INTEGER) {
            return std::unexpected(Error{ErrorCode::corruption, "Reference aggregate column type or name"});
        }
        result.columns.emplace_back(name);
        row.values.emplace_back(static_cast<std::int64_t>(sqlite3_column_int64(statement->get(), column)));
    }
    result.rows.push_back(std::move(row));
    if (sqlite3_step(statement->get()) != SQLITE_DONE) {
        return std::unexpected(sqlite_error(database, "Reference aggregate completion"));
    }
    if (auto finalized = finish(database, *statement); !finalized) {
        return std::unexpected(finalized.error());
    }
    return result;
}

/// Checks all reference keys and values against the point-update oracle.
[[nodiscard]] Result<void> verify_point_sqlite(sqlite3* database, std::size_t rows) {
    auto statement = prepare(database, kPointVerify);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    PointVerification verification(rows);
    auto* handle = statement->get();
    int status = sqlite3_step(handle);
    while (status == SQLITE_ROW) {
        if (sqlite3_column_count(handle) != 2 || sqlite3_column_type(handle, 0) != SQLITE_INTEGER ||
            sqlite3_column_type(handle, 1) != SQLITE_INTEGER ||
            !verification.accept(static_cast<std::int64_t>(sqlite3_column_int64(handle, 0)),
                                 static_cast<std::int64_t>(sqlite3_column_int64(handle, 1)))) {
            return std::unexpected(Error{ErrorCode::corruption, "Reference point result row mismatch"});
        }
        status = sqlite3_step(handle);
    }
    if (status != SQLITE_DONE) {
        return std::unexpected(sqlite_error(database, "Reference point result completion"));
    }
    if (!verification.complete()) {
        return std::unexpected(Error{ErrorCode::corruption, "Reference point result missing rows"});
    }
    return finish(database, *statement);
}

/// Binds BIGINT arguments, steps the mutation and checks the affected count.
[[nodiscard]] Result<void> mutate_sqlite(sqlite3* database, std::string_view sql,
                                         std::span<const Value> parameters, std::size_t affected_rows,
                                         std::string_view operation) {
    auto statement = prepare(database, sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    for (std::size_t index = 0; index < parameters.size(); ++index) {
        const auto value = std::get<std::int64_t>(parameters[index]);
        // A mutation has at most 256 parameters, so the reference API index conversion is exact.
        if (sqlite3_bind_int64(statement->get(), static_cast<int>(index + 1), value) != SQLITE_OK) {
            return std::unexpected(sqlite_error(database, "Reference bind integer"));
        }
    }
    if (sqlite3_step(statement->get()) != SQLITE_DONE ||
        sqlite3_changes(database) != static_cast<int>(affected_rows)) {
        return std::unexpected(sqlite_error(database, operation));
    }
    return finish(database, *statement);
}

/// Commits all reference insert batches and retires the WAL for file trials.
[[nodiscard]] Result<void> insert_sqlite(sqlite3* database, std::span<const Batch> inputs, Mode mode) {
    if (auto begun = execute(database, "BEGIN"); !begun) {
        return begun;
    }
    for (const auto& batch : inputs) {
        if (auto inserted =
                mutate_sqlite(database, batch.sql, batch.parameters, batch.rows, "Reference insert");
            !inserted) {
            return inserted;
        }
    }
    if (auto committed = execute(database, "COMMIT"); !committed) {
        return committed;
    }
    return mode == Mode::file ? checkpoint(database) : Result<void>{};
}

/// Converts elapsed monotonic time from the supplied start to nanoseconds.
std::int64_t elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

/// Reads the engine-specific WAL extent, treating an absent sidecar as empty.
[[nodiscard]] Result<std::uintmax_t> wal_size(const std::filesystem::path& path, bool sqlite) {
    std::error_code error;
    auto wal = path;
    wal += sqlite ? "-wal" : ".wal";
    const bool exists = std::filesystem::exists(wal, error);
    if (error) {
        return std::unexpected(Error{ErrorCode::io, "cannot inspect generated WAL: " + error.message()});
    }
    if (!exists) {
        return 0;
    }
    const auto bytes = std::filesystem::file_size(wal, error);
    if (error) {
        return std::unexpected(Error{ErrorCode::io, "cannot size generated WAL: " + error.message()});
    }
    return bytes;
}

/// Executes checked insert batches within one native transaction.
[[nodiscard]] Result<void> insert_glifistore(const Database& database, std::span<const Batch> inputs) {
    auto transaction = database.begin_transaction();
    if (!transaction) {
        return std::unexpected(transaction.error());
    }
    for (const auto& batch : inputs) {
        auto inserted = transaction->execute(batch.sql, std::span<const Value>(batch.parameters));
        if (!inserted) {
            return std::unexpected(inserted.error());
        }
        if (inserted->affected_rows != batch.rows) {
            return std::unexpected(Error{ErrorCode::corruption, "GlifiStore insert count mismatch"});
        }
    }
    return transaction->commit();
}

const std::array<Value, 2> kPointParameters{Value{kPointValue}, Value{kPointKey}};

/// Measures native update preparation and commit, then observes the WAL extent.
[[nodiscard]] Result<PointTimings> point_glifistore(const Database& database,
                                                    const std::filesystem::path& path, Mode mode) {
    PointTimings point;
    const auto start = Clock::now();
    auto transaction = database.begin_transaction();
    if (!transaction) {
        return std::unexpected(transaction.error());
    }
    const auto updated = transaction->execute(kPointUpdate, std::span<const Value>(kPointParameters));
    point.prepare_ns = elapsed(start);
    if (!updated) {
        return std::unexpected(updated.error());
    }
    if (updated->affected_rows != 1) {
        return std::unexpected(Error{ErrorCode::corruption, "GlifiStore point update count mismatch"});
    }
    const auto commit_start = Clock::now();
    const auto committed = transaction->commit();
    point.commit_ns = elapsed(commit_start);
    if (!committed) {
        return std::unexpected(committed.error());
    }
    point.commit_and_checkpoint_ns = point.commit_ns;
    if (mode == Mode::file) {
        const auto bytes = wal_size(path, false);
        if (!bytes) {
            return std::unexpected(bytes.error());
        }
        point.wal_bytes_after_commit = *bytes;
    }
    return point;
}

/// Measures reference update, commit and truncate checkpoint as separate phases.
[[nodiscard]] Result<PointTimings> point_sqlite(sqlite3* database, const std::filesystem::path& path,
                                                Mode mode) {
    PointTimings point;
    const auto start = Clock::now();
    if (auto begun = execute(database, "BEGIN"); !begun) {
        return std::unexpected(begun.error());
    }
    const auto updated = mutate_sqlite(database, kPointUpdate, kPointParameters, 1, "Reference point update");
    point.prepare_ns = elapsed(start);
    if (!updated) {
        return std::unexpected(updated.error());
    }
    const auto commit_start = Clock::now();
    const auto committed = execute(database, "COMMIT");
    point.commit_ns = elapsed(commit_start);
    if (!committed) {
        return std::unexpected(committed.error());
    }
    point.commit_and_checkpoint_ns = point.commit_ns;
    if (mode == Mode::file) {
        const auto bytes = wal_size(path, true);
        if (!bytes) {
            return std::unexpected(bytes.error());
        }
        point.wal_bytes_after_commit = *bytes;
        const auto checkpoint_start = Clock::now();
        const auto retired = checkpoint(database);
        const auto checkpoint_ns = elapsed(checkpoint_start);
        if (!retired) {
            return std::unexpected(retired.error());
        }
        if (checkpoint_ns > std::numeric_limits<std::int64_t>::max() - point.commit_ns) {
            return std::unexpected(Error{ErrorCode::limit, "point commit and checkpoint timing overflow"});
        }
        point.checkpoint_ns = checkpoint_ns;
        point.commit_and_checkpoint_ns += checkpoint_ns;
    }
    return point;
}

/// Times a native fixture and repeats exact verification after a file reopen.
[[nodiscard]] Result<Sample> run_glifistore(const std::filesystem::path& path, const Options& options,
                                            std::span<const Batch> inputs, const Expected& oracle) {
    Sample sample;
    const bool point_update = options.workload == Workload::point_update;
    {
        // The historical comparison's native commit boundary includes immediate redo retirement.
        auto database = Database::open(path, {.max_workers = 1, .enable_small_deferred_commit = false});
        if (!database) {
            return std::unexpected(database.error());
        }
        if (auto created = database->execute(point_update ? kCreatePoint : kCreate); !created) {
            return std::unexpected(created.error());
        }
        const auto start = Clock::now();
        if (auto inserted = insert_glifistore(*database, inputs); !inserted) {
            return std::unexpected(inserted.error());
        }
        sample.insert_ns = elapsed(start);
        if (point_update) {
            auto point = point_glifistore(*database, path, options.mode);
            if (!point) {
                return std::unexpected(point.error());
            }
            sample.point = *point;
            if (options.mode == Mode::memory) {
                if (auto verified = verify_point_glifistore(*database, options.rows); !verified) {
                    return std::unexpected(verified.error());
                }
            }
        } else {
            const auto query_start = Clock::now();
            auto result = database->query(kAggregate);
            sample.aggregate_ns = elapsed(query_start);
            if (!result) {
                return std::unexpected(result.error());
            }
            if (auto verified = verify(*result, oracle); !verified) {
                return std::unexpected(verified.error());
            }
        }
    }
    if (options.mode == Mode::file) {
        auto reopened = Database::open(path, {.max_workers = 1, .enable_small_deferred_commit = false});
        if (!reopened) {
            return std::unexpected(reopened.error());
        }
        if (point_update) {
            if (auto verified = verify_point_glifistore(*reopened, options.rows); !verified) {
                return std::unexpected(verified.error());
            }
        } else {
            const auto result = reopened->query(kAggregate);
            if (!result) {
                return std::unexpected(result.error());
            }
            if (auto verified = verify(*result, oracle); !verified) {
                return std::unexpected(verified.error());
            }
        }
    }
    return sample;
}

/// Times one reference fixture with read-back settings and verifies the result.
[[nodiscard]] Result<Sample> run_sqlite(const std::filesystem::path& path, const Options& options,
                                        std::span<const Batch> inputs, const Expected& oracle) {
    Sample sample;
    const bool point_update = options.workload == Workload::point_update;
    const auto mode = options.mode;
    auto database = open_sqlite(path);
    if (!database) {
        return std::unexpected(database.error());
    }
    auto settings = configure_sqlite(database->get(), mode);
    if (!settings) {
        return std::unexpected(settings.error());
    }
    sample.sqlite_settings = std::move(*settings);
    if (auto created = execute(database->get(), point_update ? kCreatePoint : kCreate); !created) {
        return std::unexpected(created.error());
    }
    if (mode == Mode::file) {
        if (auto retired = checkpoint(database->get()); !retired) {
            return std::unexpected(retired.error());
        }
    }
    const auto start = Clock::now();
    if (auto inserted = insert_sqlite(database->get(), inputs, mode); !inserted) {
        return std::unexpected(inserted.error());
    }
    sample.insert_ns = elapsed(start);
    if (point_update) {
        auto point = point_sqlite(database->get(), path, mode);
        if (!point) {
            return std::unexpected(point.error());
        }
        sample.point = *point;
        if (mode == Mode::memory) {
            if (auto verified = verify_point_sqlite(database->get(), options.rows); !verified) {
                return std::unexpected(verified.error());
            }
        }
    } else {
        const auto query_start = Clock::now();
        const auto result = aggregate_sqlite(database->get());
        sample.aggregate_ns = elapsed(query_start);
        if (!result) {
            return std::unexpected(result.error());
        }
        if (auto verified = verify(*result, oracle); !verified) {
            return std::unexpected(verified.error());
        }
    }
    if (auto closed = close_sqlite(*database); !closed) {
        return std::unexpected(closed.error());
    }
    if (mode == Mode::file) {
        auto reopened = open_sqlite(path);
        if (!reopened) {
            return std::unexpected(reopened.error());
        }
        if (point_update) {
            if (auto verified = verify_point_sqlite(reopened->get(), options.rows); !verified) {
                return std::unexpected(verified.error());
            }
        } else {
            const auto recovered = aggregate_sqlite(reopened->get());
            if (!recovered) {
                return std::unexpected(recovered.error());
            }
            if (auto verified = verify(*recovered, oracle); !verified) {
                return std::unexpected(verified.error());
            }
        }
        if (auto closed = close_sqlite(*reopened); !closed) {
            return std::unexpected(closed.error());
        }
    }
    return sample;
}

/// Records final main and WAL extents before removing generated sidecars.
[[nodiscard]] Result<void> inspect_and_remove(const std::filesystem::path& path, bool sqlite,
                                              Sample& sample) {
    std::error_code error;
    sample.main_bytes = std::filesystem::file_size(path, error);
    if (error) {
        return std::unexpected(
            Error{ErrorCode::io, "cannot inspect generated main file: " + error.message()});
    }
    const auto bytes = wal_size(path, sqlite);
    if (!bytes) {
        return std::unexpected(bytes.error());
    }
    sample.wal_bytes = *bytes;
    constexpr std::array suffixes{"", ".wal", ".lock", "-wal", "-shm", "-journal"};
    for (const auto* suffix : suffixes) {
        auto generated = path;
        generated += suffix;
        std::filesystem::remove(generated, error);
        if (error) {
            return std::unexpected(Error{ErrorCode::io, "cannot remove generated file: " + error.message()});
        }
    }
    return {};
}

/// Quotes a JSON string and escapes control bytes and delimiters.
std::string json_string(std::string_view text) {
    constexpr std::string_view hex = "0123456789abcdef";
    std::string result{"\""};
    for (const auto raw : text) {
        const auto byte = static_cast<unsigned char>(raw);
        if (raw == '\\' || raw == '"') {
            result += '\\';
            result += raw;
        } else if (byte < 32) {
            result += "\\u00";
            result += hex[byte >> 4];
            result += hex[byte & 15];
        } else {
            result += raw;
        }
    }
    result += '"';
    return result;
}

/// Decodes the hexadecimal build-flag text into its original bytes.
std::string decoded_flags(std::string_view hex) {
    const auto nibble = [](char value) { return value <= '9' ? value - '0' : value - 'a' + 10; };
    std::string result;
    result.reserve(hex.size() / 2);
    // CMake string(HEX) emits pairs of lowercase hexadecimal digits from the actual flag strings.
    for (std::size_t index = 0; index + 1 < hex.size(); index += 2) {
        result += static_cast<char>((nibble(hex[index]) << 4) | nibble(hex[index + 1]));
    }
    return result;
}

/// Emits source, build, engine and effective configuration for the paired samples.
[[nodiscard]] Result<void> print_configuration(const Options& options, const Settings& settings) {
    auto connection = open_sqlite(":memory:");
    if (!connection) {
        return std::unexpected(connection.error());
    }
    const auto global_flags = decoded_flags(GLIFISTORE_SQLCMP_FLAGS_HEX);
    const auto configuration_flags = decoded_flags(GLIFISTORE_SQLCMP_CONFIG_FLAGS_HEX);
    const auto custom_instrumentation = [](std::string_view flags) {
        return flags.find("sanitize") != std::string_view::npos ||
               flags.find("fprofile") != std::string_view::npos ||
               flags.find("coverage") != std::string_view::npos ||
               flags.find("-finstrument") != std::string_view::npos;
    };
    const bool instrumented = GLIFISTORE_SQLCMP_ASAN || GLIFISTORE_SQLCMP_TSAN ||
                              GLIFISTORE_SQLCMP_COVERAGE || GLIFISTORE_SQLCMP_FUZZING ||
                              custom_instrumentation(global_flags) ||
                              custom_instrumentation(configuration_flags);
    const std::string_view configuration = GLIFISTORE_SQLCMP_CONFIG;
    const bool optimized =
        kCompilerOptimizationEnabled && (configuration == "Release" || configuration == "RelWithDebInfo");
    std::cout << "{\"record\":\"configuration\",\"format_version\":1,\"mode\":"
              << json_string(options.mode == Mode::memory ? "memory" : "file") << ",\"rows\":" << options.rows
              << ",\"samples\":" << options.samples << ",\"batch_rows\":" << kBatchRows
              << ",\"data_generator\":\"id=1..rows;value=id%997-498\",\"seed\":0"
                 ",\"sqlite_version\":"
              << json_string(sqlite3_libversion())
              << ",\"sqlite_header_version\":" << json_string(SQLITE_VERSION)
              << ",\"sqlite_source_id\":" << json_string(sqlite3_sourceid())
              << ",\"sqlite_threadsafe\":" << sqlite3_threadsafe()
              << ",\"sqlite_open\":\"READWRITE|CREATE|NOMUTEX\",\"sqlite_prepare_policy\":\"fresh_per_batch\""
                 ",\"sqlite_compile_options\":[";
    bool first = true;
    for (int index = 0; index < 1024; ++index) {
        const auto* option = sqlite3_compileoption_get(index);
        if (!option) {
            break;
        }
        if (index == 1023) {
            return std::unexpected(
                Error{ErrorCode::limit, "Reference compile-option inventory exceeds bound"});
        }
        std::cout << (first ? "" : ",") << json_string(option);
        first = false;
    }
    std::cout << "],\"sqlite_effective_limits\":{";
    constexpr std::array limits{std::pair{"length", SQLITE_LIMIT_LENGTH},
                                std::pair{"sql_length", SQLITE_LIMIT_SQL_LENGTH},
                                std::pair{"column", SQLITE_LIMIT_COLUMN},
                                std::pair{"expression_depth", SQLITE_LIMIT_EXPR_DEPTH},
                                std::pair{"compound_select", SQLITE_LIMIT_COMPOUND_SELECT},
                                std::pair{"vdbe_ops", SQLITE_LIMIT_VDBE_OP},
                                std::pair{"function_args", SQLITE_LIMIT_FUNCTION_ARG},
                                std::pair{"attached", SQLITE_LIMIT_ATTACHED},
                                std::pair{"like_pattern", SQLITE_LIMIT_LIKE_PATTERN_LENGTH},
                                std::pair{"variables", SQLITE_LIMIT_VARIABLE_NUMBER},
                                std::pair{"trigger_depth", SQLITE_LIMIT_TRIGGER_DEPTH},
                                std::pair{"worker_threads", SQLITE_LIMIT_WORKER_THREADS}};
    first = true;
    for (const auto& [name, category] : limits) {
        std::cout << (first ? "" : ",") << json_string(name) << ':'
                  << sqlite3_limit(connection->get(), category, -1);
        first = false;
    }
    std::cout << "},\"sqlite_journal_mode\":" << json_string(settings.journal_mode)
              << ",\"sqlite_pragmas\":{";
    first = true;
    for (const auto& [name, value] : settings.pragmas) {
        std::cout << (first ? "" : ",") << json_string(name) << ':' << value;
        first = false;
    }
    std::cout << "},\"glifistore_workers\":1,\"glifistore_parallel_queries\":false"
                 ",\"glifistore_catalog_wide_consolidation\":false,\"glifistore_limits\":{\"tables\":"
              << glifistore::detail::kMaxTables << ",\"columns\":" << glifistore::detail::kMaxColumns
              << ",\"rows_per_table\":" << glifistore::detail::kMaxRows
              << ",\"cells_per_catalog\":" << glifistore::detail::kMaxCells
              << ",\"serialized_catalog_bytes\":" << glifistore::detail::kMaxCatalogBytes
              << "},\"compiler\":" << json_string(GLIFISTORE_SQLCMP_COMPILER)
              << ",\"cmake\":" << json_string(GLIFISTORE_SQLCMP_CMAKE)
              << ",\"configured_system\":" << json_string(GLIFISTORE_SQLCMP_SYSTEM)
              << ",\"configured_processor\":" << json_string(GLIFISTORE_SQLCMP_PROCESSOR)
              << ",\"build_configuration\":" << json_string(configuration)
              << ",\"global_cxx_flags\":" << json_string(global_flags)
              << ",\"configuration_cxx_flags\":" << json_string(configuration_flags)
              << ",\"compiler_optimization_enabled\":" << (kCompilerOptimizationEnabled ? "true" : "false")
              << ",\"instrumented\":" << (instrumented ? "true" : "false")
              << ",\"performance_configuration_eligible\":" << (optimized && !instrumented ? "true" : "false")
              << ",\"configure_revision\":" << json_string(GLIFISTORE_SQLCMP_REVISION)
              << ",\"configure_dirty_state\":" << json_string(GLIFISTORE_SQLCMP_DIRTY)
              << ",\"source_identity_scope\":\"configure_time;retain_source_hashes_and_compile_commands\""
                 ",\"file_insert_includes_sqlite_truncate_checkpoint\":"
              << (options.mode == Mode::file && options.workload == Workload::bulk_aggregate ? "true"
                                                                                             : "false")
              << ",\"glifistore_sync_policy\":\"normal_platform_protocol_from_identified_source\""
                 ",\"physical_durability_equivalence_established\":false";
    if (options.workload == Workload::point_update) {
        std::cout << ",\"workload\":\"point_update\",\"point_key\":" << kPointKey
                  << ",\"point_value\":" << kPointValue
                  << ",\"point_prepare_includes_begin\":true,\"point_setup_timed\":false"
                     ",\"file_glifistore_point_commit_includes_retirement\":"
                  << (options.mode == Mode::file ? "true" : "false")
                  << ",\"file_sqlite_point_checkpoint_timed_separately\":"
                  << (options.mode == Mode::file ? "true" : "false");
    }
    std::cout << "}\n";
    return close_sqlite(*connection);
}

/// Writes an optional measurement as a number or JSON null.
template <typename T> void print_optional_number(const std::optional<T>& value) {
    if (value) {
        std::cout << *value;
    } else {
        std::cout << "null";
    }
}

/// Emits one verified sample with phase timings and file observations.
void print_sample(std::string_view backend, std::size_t index, const Sample& sample) {
    std::cout << "{\"record\":\"sample\",\"backend\":" << json_string(backend) << ",\"sample\":" << index + 1;
    if (sample.point) {
        const auto& point = *sample.point;
        std::cout << ",\"point_prepare_ns\":" << point.prepare_ns
                  << ",\"point_commit_ns\":" << point.commit_ns
                  << ",\"point_commit_and_checkpoint_ns\":" << point.commit_and_checkpoint_ns
                  << ",\"point_checkpoint_ns\":";
        print_optional_number(point.checkpoint_ns);
        std::cout << ",\"wal_bytes_after_commit\":";
        print_optional_number(point.wal_bytes_after_commit);
    } else {
        std::cout << ",\"bulk_insert_ns\":" << sample.insert_ns
                  << ",\"aggregate_ns\":" << sample.aggregate_ns;
    }
    std::cout << ",\"main_bytes_after_close\":" << sample.main_bytes
              << ",\"wal_bytes_after_close\":" << sample.wal_bytes << ",\"verified\":true}\n";
}

/// Summarizes each time distribution and computes a ratio only for comparable phases.
template <typename Select>
void print_summary(std::span<const Sample> glifistore, std::span<const Sample> sqlite,
                   std::string_view workload, Select select, bool comparable = true) {
    std::array<std::int64_t, kMaximumSamples> left{};
    std::array<std::int64_t, kMaximumSamples> right{};
    for (std::size_t index = 0; index < glifistore.size(); ++index) {
        left[index] = select(glifistore[index]);
        right[index] = select(sqlite[index]);
    }
    const auto count = static_cast<std::ptrdiff_t>(glifistore.size());
    std::sort(left.begin(), left.begin() + count);
    std::sort(right.begin(), right.begin() + count);
    const auto middle = glifistore.size() / 2;
    std::cout << "{\"record\":\"summary\",\"workload\":" << json_string(workload)
              << ",\"samples\":" << glifistore.size() << ",\"glifistore_min_ns\":" << left[0]
              << ",\"glifistore_median_ns\":" << left[middle]
              << ",\"glifistore_max_ns\":" << left[glifistore.size() - 1] << ",\"sqlite_min_ns\":" << right[0]
              << ",\"sqlite_median_ns\":" << right[middle]
              << ",\"sqlite_max_ns\":" << right[glifistore.size() - 1]
              << ",\"sqlite_over_glifistore_median_ratio\":";
    if (comparable && left[middle] > 0 && right[middle] > 0) {
        std::cout << static_cast<double>(right[middle]) / static_cast<double>(left[middle]);
    } else {
        std::cout << "null";
    }
    std::cout << ",\"interpretation\":\"descriptive_observation_not_universal_speedup\""
                 ",\"performance_target_assessment\":\"not_evaluated\"}\n";
}

/// Alternates fresh engine trials, checks configuration consistency and emits matched results.
[[nodiscard]] Result<void> run(const Options& options) {
    const auto inputs = batches(options.rows);
    const auto oracle = expected(options.rows);
    std::unique_ptr<Scratch> scratch;
    if (options.mode == Mode::file) {
        auto created = Scratch::create(options.directory);
        if (!created) {
            return std::unexpected(created.error());
        }
        scratch = std::move(*created);
    }
    std::vector<Sample> glifistore_samples;
    std::vector<Sample> sqlite_samples;
    std::optional<Settings> recorded_settings;
    glifistore_samples.reserve(options.samples);
    sqlite_samples.reserve(options.samples);
    std::cout << std::setprecision(12);
    for (std::size_t index = 0; index < options.samples; ++index) {
        std::array<Sample, 2> pair;
        for (std::size_t turn = 0; turn < 2; ++turn) {
            const bool sqlite = (index + turn) % 2 != 0;
            const auto path =
                options.mode == Mode::memory
                    ? std::filesystem::path(":memory:")
                    : scratch->directory() / (std::to_string(index) + (sqlite ? ".reference.db" : ".gsdb"));
            auto sample = sqlite ? run_sqlite(path, options, inputs, oracle)
                                 : run_glifistore(path, options, inputs, oracle);
            if (!sample) {
                return std::unexpected(sample.error());
            }
            if (options.mode == Mode::file) {
                if (auto removed = inspect_and_remove(path, sqlite, *sample); !removed) {
                    return removed;
                }
            }
            pair[sqlite ? 1 : 0] = std::move(*sample);
        }
        if (!pair[1].sqlite_settings) {
            return std::unexpected(
                Error{ErrorCode::corruption, "Reference sample has no effective settings"});
        }
        if (!recorded_settings) {
            recorded_settings = pair[1].sqlite_settings;
            if (auto printed = print_configuration(options, *recorded_settings); !printed) {
                return printed;
            }
        } else if (*recorded_settings != *pair[1].sqlite_settings) {
            return std::unexpected(
                Error{ErrorCode::corruption, "Reference settings changed between samples"});
        }
        print_sample("glifistore", index, pair[0]);
        print_sample("sqlite", index, pair[1]);
        glifistore_samples.push_back(std::move(pair[0]));
        sqlite_samples.push_back(std::move(pair[1]));
    }
    if (options.workload == Workload::point_update) {
        print_summary(glifistore_samples, sqlite_samples, "point_prepare",
                      [](const Sample& sample) { return sample.point->prepare_ns; });
        print_summary(
            glifistore_samples, sqlite_samples, "point_commit",
            [](const Sample& sample) { return sample.point->commit_ns; }, options.mode == Mode::memory);
        if (options.mode == Mode::file) {
            print_summary(glifistore_samples, sqlite_samples, "point_commit_and_checkpoint",
                          [](const Sample& sample) { return sample.point->commit_and_checkpoint_ns; });
        }
    } else {
        print_summary(glifistore_samples, sqlite_samples, "bulk_insert",
                      [](const Sample& sample) { return sample.insert_ns; });
        print_summary(glifistore_samples, sqlite_samples, "aggregate",
                      [](const Sample& sample) { return sample.aggregate_ns; });
    }
    if (scratch) {
        if (auto cleaned = scratch->cleanup(); !cleaned) {
            return cleaned;
        }
    }
    std::cout.flush();
    if (!std::cout) {
        return std::unexpected(Error{ErrorCode::io, "cannot write comparison JSONL"});
    }
    return {};
}

} // namespace

/// Parses comparison arguments and dispatches help or a checked run.
int main(int argc, char** argv) {
    try {
        if (argc > 11) {
            std::cerr << "too many benchmark arguments\n";
            return 2;
        }
        std::array<std::string_view, 10> arguments{};
        std::size_t count = 0;
        for (int index = 1; index < argc; ++index) {
            arguments[count++] = argv[index];
        }
        const auto options = parse_arguments(std::span(arguments).first(count));
        if (!options) {
            std::cerr << options.error().message << '\n';
            return 2;
        }
        if (options->help) {
            std::cout << "comparison options: [--rows 1_TO_100000] [--samples ODD_1_TO_9] "
                         "[--mode memory|file] [--directory EXISTING_PARENT] [--workload point-update]\n";
            return std::cout ? 0 : 1;
        }
        const auto result = run(*options);
        if (!result) {
            std::cerr << "Reference comparison failed: " << result.error().message << '\n';
            return 1;
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Reference comparison exceptional failure: " << error.what() << '\n';
        return 1;
    }
}
