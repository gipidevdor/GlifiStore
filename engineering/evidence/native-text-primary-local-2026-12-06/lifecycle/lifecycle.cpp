// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Reuse the stock comparison's checked reference connection and WAL controls.
#define main stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include "../common/text_keys.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

namespace fixture = glifistore::bench::text_keys;

enum class Action { seed, verify, probe };

struct ReopenCase {
    Action action;
    bool reference;
    bool composite;
    std::size_t rows;
    std::filesystem::path file;
};

constexpr glifistore::DatabaseOptions kOptions{.max_workers = 1};
constexpr std::int64_t kPageBytes = 16'384;
constexpr std::int64_t kCacheSetting = -2'000;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <class T> T checked(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

/// Admit one benchmark action and the two reproducible fixture sizes.
ReopenCase parse_reopen_case(std::span<char* const> arguments) {
    require(arguments.size() == 5, "expected ACTION BACKEND KEY ROWS FILE");
    const std::string_view action = arguments[0];
    const std::string_view backend = arguments[1];
    const std::string_view key = arguments[2];
    const std::string_view size = arguments[3];
    require(action == "seed" || action == "verify" || action == "probe", "unknown reopen action");
    require(backend == "native" || backend == "reference", "unknown reopen backend");
    require(key == "single" || key == "composite", "unknown primary key degree");
    std::size_t rows = 0;
    const auto [end, error] = std::from_chars(size.data(), size.data() + size.size(), rows);
    require(error == std::errc{} && end == size.data() + size.size() && (rows == 1'000 || rows == 100'000),
            "unsupported reopen row count");
    return {action == "seed"     ? Action::seed
            : action == "verify" ? Action::verify
                                 : Action::probe,
            backend == "reference", key == "composite", rows, arguments[4]};
}

/// Use the complete ordered tuple for the composite point path.
std::string_view reopen_point_sql(bool composite) {
    return composite ? "SELECT payload FROM entries WHERE (tenant,code)=(?,?)"
                     : "SELECT payload FROM entries WHERE code=?";
}

std::string_view reopen_verify_sql(bool composite) {
    return composite ? "SELECT tenant,code,payload FROM entries ORDER BY tenant,code"
                     : "SELECT code,payload FROM entries ORDER BY code";
}

std::vector<Value> reopen_key(std::size_t ordinal, bool composite) {
    if (composite) {
        return {Value{fixture::tenant(ordinal)}, Value{fixture::code(ordinal, true)}};
    }
    return {Value{fixture::code(ordinal, false)}};
}

/// Fill the repeated SQL shape and independent parameter array for each
/// admitted batch.
template <class Insert> void insert_fixture(const ReopenCase& scenario, Insert insert) {
    std::vector<Value> values;
    values.reserve(3 * kBatchRows);
    std::string sql;
    for (std::size_t offset = 0; offset < scenario.rows;) {
        const auto count = std::min(kBatchRows, scenario.rows - offset);
        if (offset == 0 || count != kBatchRows) {
            sql = "INSERT INTO entries VALUES ";
            for (std::size_t index = 0; index < count; ++index) {
                if (index != 0) {
                    sql += ',';
                }
                sql += scenario.composite ? "(?,?,?)" : "(?,?)";
            }
        }
        values.clear();
        for (auto index = offset; index < offset + count; ++index) {
            if (scenario.composite) {
                values.emplace_back(fixture::tenant(index));
            }
            values.emplace_back(fixture::code(index, scenario.composite));
            values.emplace_back(fixture::payload(index));
        }
        insert(sql, std::span<const Value>{values}, count);
        offset += count;
    }
}

/// The bound values stay alive until the statement is finalized.
void bind_reopen_values(sqlite3_stmt* statement, std::span<const Value> values) {
    require(std::cmp_equal(sqlite3_bind_parameter_count(statement), values.size()),
            "reference parameter count");
    for (std::size_t index = 0; index < values.size(); ++index) {
        const auto position = static_cast<int>(index + 1);
        const auto* key = std::get_if<std::string>(&values[index]);
        const int status =
            key ? sqlite3_bind_text64(statement, position, key->data(),
                                      static_cast<sqlite3_uint64>(key->size()), SQLITE_STATIC, SQLITE_UTF8)
                : sqlite3_bind_int64(statement, position, std::get<std::int64_t>(values[index]));
        require(status == SQLITE_OK, "reference fixture bind");
    }
}

/// Keep explicit persistent page and connection cache settings in the recorded
/// comparison.
void check_reference_read_settings(sqlite3* database) {
    require(checked(pragma(database, "PRAGMA page_size")) == Value{kPageBytes} &&
                checked(pragma(database, "PRAGMA cache_size")) == Value{kCacheSetting} &&
                checked(pragma(database, "PRAGMA journal_mode")) == Value{std::string{"wal"}},
            "unexpected reference reopen settings");
}

SqliteOwner open_reopen_reference(const std::filesystem::path& file) {
    auto owner = checked(open_sqlite(file));
    checked(execute(owner.get(), "PRAGMA cache_size=-2000"));
    return owner;
}

/// Build a sealed fixture before any measured process starts.
void seed(const ReopenCase& scenario) {
    require(!std::filesystem::exists(scenario.file), "refusing to overwrite an existing fixture");
    const auto schema = fixture::create(scenario.composite, scenario.reference);
    if (scenario.reference) {
        auto owner = checked(open_sqlite(scenario.file));
        checked(execute(owner.get(), "PRAGMA page_size=16384"));
        checked(execute(owner.get(), "PRAGMA cache_size=-2000"));
        static_cast<void>(checked(configure_sqlite(owner.get(), Mode::file)));
        check_reference_read_settings(owner.get());
        checked(execute(owner.get(), schema));
        checked(execute(owner.get(), "BEGIN"));
        insert_fixture(scenario, [&](std::string_view sql, std::span<const Value> values, std::size_t count) {
            auto statement = checked(prepare(owner.get(), sql));
            bind_reopen_values(statement.get(), values);
            require(sqlite3_step(statement.get()) == SQLITE_DONE &&
                        std::cmp_equal(sqlite3_changes(owner.get()), count),
                    "reference fixture affected rows");
            checked(finish(owner.get(), statement));
        });
        checked(execute(owner.get(), "COMMIT"));
        checked(checkpoint(owner.get()));
        checked(close_sqlite(owner));
    } else {
        const auto database = checked(Database::open(scenario.file, kOptions));
        checked(database.execute(schema));
        auto transaction = checked(database.begin_transaction());
        insert_fixture(scenario, [&](std::string_view sql, std::span<const Value> values, std::size_t count) {
            require(checked(transaction.execute(sql, values)).affected_rows == count,
                    "native fixture affected rows");
        });
        checked(transaction.commit());
    }
    require(checked(wal_size(scenario.file, scenario.reference)) == 0, "fixture WAL must be empty");
}

/// Borrow one exact length-delimited reference TEXT cell until the next step.
std::string_view reference_text(sqlite3_stmt* statement, int column) {
    require(sqlite3_column_type(statement, column) == SQLITE_TEXT, "wrong reference TEXT cell type");
    const auto* bytes = sqlite3_column_text(statement, column);
    const auto length = sqlite3_column_bytes(statement, column);
    require(bytes != nullptr && length >= 0, "missing reference TEXT cell");
    return {reinterpret_cast<const char*>(bytes), static_cast<std::size_t>(length)};
}

/// Verify every key component and payload in a process outside the measured
/// population.
void verify_fixture(const ReopenCase& scenario) {
    const auto sql = reopen_verify_sql(scenario.composite);
    if (scenario.reference) {
        auto owner = open_reopen_reference(scenario.file);
        check_reference_read_settings(owner.get());
        auto statement = checked(prepare(owner.get(), sql));
        const int code_column = scenario.composite ? 1 : 0;
        const int payload_column = code_column + 1;
        require(sqlite3_column_count(statement.get()) == payload_column + 1, "wrong reference fixture width");
        for (std::size_t index = 0; index < scenario.rows; ++index) {
            require(sqlite3_step(statement.get()) == SQLITE_ROW, "missing reference fixture row");
            require((!scenario.composite || reference_text(statement.get(), 0) == fixture::tenant(index)) &&
                        reference_text(statement.get(), code_column) ==
                            fixture::code(index, scenario.composite) &&
                        sqlite3_column_type(statement.get(), payload_column) == SQLITE_INTEGER &&
                        sqlite3_column_int64(statement.get(), payload_column) == fixture::payload(index),
                    "wrong reference fixture tuple");
        }
        require(sqlite3_step(statement.get()) == SQLITE_DONE, "unexpected reference fixture rows");
        checked(finish(owner.get(), statement));
        checked(close_sqlite(owner));
    } else {
        const auto database = checked(Database::open(scenario.file, kOptions));
        const auto result = checked(database.query(sql));
        require(result.rows.size() == scenario.rows, "wrong native fixture row count");
        for (std::size_t index = 0; index < scenario.rows; ++index) {
            auto expected = reopen_key(index, scenario.composite);
            expected.emplace_back(fixture::payload(index));
            require(result.rows[index].values == expected, "wrong native fixture tuple");
        }
    }
}

/// Execute a fresh reference statement and materialize the same owning C++
/// result.
QueryResult first_reference_key(sqlite3* database, std::string_view sql, std::span<const Value> values) {
    auto statement = checked(prepare(database, sql));
    const auto* label = sqlite3_column_name(statement.get(), 0);
    require(label && sqlite3_column_count(statement.get()) == 1, "wrong reference point result shape");
    QueryResult result;
    result.columns.emplace_back(label);
    bind_reopen_values(statement.get(), values);
    require(sqlite3_step(statement.get()) == SQLITE_ROW &&
                sqlite3_column_type(statement.get(), 0) == SQLITE_INTEGER,
            "missing reference reopened point");
    result.rows.push_back({{Value{static_cast<std::int64_t>(sqlite3_column_int64(statement.get(), 0))}}});
    require(sqlite3_step(statement.get()) == SQLITE_DONE, "unexpected reference point rows");
    checked(finish(database, statement));
    return result;
}

std::uintmax_t auxiliary_extent(const std::filesystem::path& file, std::string_view suffix) {
    auto name = file;
    name += suffix;
    std::error_code error;
    const auto extent = std::filesystem::file_size(name, error);
    if (error == std::errc::no_such_file_or_directory) {
        return 0;
    }
    require(!error, "cannot inspect fixture auxiliary file");
    return extent;
}

/// Time the raw public open and its first point read. Memory excludes fixture
/// creation and full verification.
template <class Open, class Point, class Validate>
void probe_reopen(const ReopenCase& scenario, Open open, Point point, Validate validate) {
    const auto ordinal = scenario.rows / 2;
    const auto keys = reopen_key(ordinal, scenario.composite);
    const auto sql = reopen_point_sql(scenario.composite);
    const auto before = checked(glifistore::platform::benchmark_resident_memory());
    const auto start = Clock::now();
    auto owner = open();
    const auto opened = Clock::now();
    const auto result = point(owner, sql, std::span<const Value>{keys});
    const auto finished = Clock::now();
    const auto after = checked(glifistore::platform::benchmark_resident_memory());
    require(result.columns == std::vector<std::string>{"payload"} && result.rows.size() == 1 &&
                result.rows.front().values == std::vector<Value>{Value{fixture::payload(ordinal)}},
            "wrong exact result from first keyed read");
    const auto db_bytes = std::filesystem::file_size(scenario.file);
    const auto wal_bytes = checked(wal_size(scenario.file, scenario.reference));
    const auto shm_bytes = scenario.reference ? auxiliary_extent(scenario.file, "-shm") : 0;
    require(db_bytes > 0 && wal_bytes == 0, "reopen requires a warm checkpoint with an empty WAL");
    validate(owner);

    const auto ns = [](Clock::duration duration) {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
    };
    std::cout << "{\"backend\":\"" << (scenario.reference ? "reference" : "native")
              << "\",\"degree\":" << (scenario.composite ? 2 : 1) << ",\"rows\":" << scenario.rows
              << ",\"key_ordinal\":" << ordinal << ",\"open_ns\":" << ns(opened - start)
              << ",\"first_key_ns\":" << ns(finished - opened)
              << ",\"open_plus_first_key_ns\":" << ns(finished - start)
              << ",\"rss_before_bytes\":" << before.current_bytes
              << ",\"rss_after_bytes\":" << after.current_bytes << ",\"peak_rss_bytes\":" << after.peak_bytes
              << ",\"db_bytes\":" << db_bytes << ",\"wal_bytes\":" << wal_bytes
              << ",\"shm_bytes\":" << shm_bytes << ",\"verified\":true}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc > 0, "missing executable name");
    const auto scenario = parse_reopen_case(std::span{argv + 1, static_cast<std::size_t>(argc - 1)});
    if (scenario.action == Action::seed) {
        seed(scenario);
        return 0;
    }
    require(std::filesystem::is_regular_file(scenario.file), "reopen fixture does not exist");
    if (scenario.action == Action::verify) {
        verify_fixture(scenario);
    } else if (scenario.reference) {
        probe_reopen(
            scenario, [&] { return open_reopen_reference(scenario.file); },
            [](auto& owner, auto sql, auto keys) { return first_reference_key(owner.get(), sql, keys); },
            [](auto& owner) {
                check_reference_read_settings(owner.get());
                checked(close_sqlite(owner));
            });
    } else {
        probe_reopen(
            scenario, [&] { return checked(Database::open(scenario.file, kOptions)); },
            [](const auto& owner, auto sql, auto keys) { return checked(owner.query(sql, keys)); },
            [](const auto&) {});
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
