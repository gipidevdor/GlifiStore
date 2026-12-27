// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <glifistore/database.hpp>
#include <iostream>
#include <memory>
#include <span>
#include <sqlite3.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <vector>

namespace {

using glifistore::Value;

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

void sqlite_status(sqlite3* database, int actual, int expected, std::string_view operation) {
    if (actual != expected) {
        const char* message = database ? sqlite3_errmsg(database) : sqlite3_errstr(actual);
        throw std::runtime_error(std::string(operation) + ": " + message);
    }
}

using DatabaseOwner = std::unique_ptr<sqlite3, decltype(&sqlite3_close_v2)>;
using StatementOwner = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

StatementOwner prepare(sqlite3* database, std::string_view sql) {
    require(std::in_range<int>(sql.size()), "reference query outside the length range");
    sqlite3_stmt* raw = nullptr;
    const int status = sqlite3_prepare_v2(database, sql.data(), static_cast<int>(sql.size()), &raw, nullptr);
    StatementOwner statement(raw, sqlite3_finalize);
    sqlite_status(database, status, SQLITE_OK, "reference prepare");
    require(statement != nullptr, "reference prepared no statement");
    return statement;
}

void finish(sqlite3* database, StatementOwner statement) {
    sqlite_status(database, sqlite3_finalize(statement.release()), SQLITE_OK, "reference finalize");
}

void bind_text(sqlite3* database, sqlite3_stmt* statement, int index, std::string_view value) {
    // The fixture or workload owns the bytes until the statement is finalized.
    sqlite_status(database,
                  sqlite3_bind_text64(statement, index, value.data(), value.size(), nullptr, SQLITE_UTF8),
                  SQLITE_OK, "reference text bind");
}

void execute(sqlite3* database, std::string_view sql, std::span<const Value> arguments = {}) {
    auto statement = prepare(database, sql);
    require(std::cmp_equal(sqlite3_bind_parameter_count(statement.get()), arguments.size()),
            "reference parameter count mismatch");
    int index = 1;
    for (const auto& value : arguments) {
        if (const auto* integer = std::get_if<std::int64_t>(&value)) {
            sqlite_status(database, sqlite3_bind_int64(statement.get(), index, *integer), SQLITE_OK,
                          "reference integer bind");
        } else {
            bind_text(database, statement.get(), index, std::get<std::string>(value));
        }
        ++index;
    }
    sqlite_status(database, sqlite3_step(statement.get()), SQLITE_DONE, "reference execute");
    finish(database, std::move(statement));
}

std::int64_t read_scalar(sqlite3* database, sqlite3_stmt* statement) {
    sqlite_status(database, sqlite3_step(statement), SQLITE_ROW, "reference expected one row");
    require(sqlite3_column_count(statement) == 1 && sqlite3_column_type(statement, 0) == SQLITE_INTEGER,
            "reference result differs from the INTEGER scalar shape");
    const std::int64_t count = sqlite3_column_int64(statement, 0);
    sqlite_status(database, sqlite3_step(statement), SQLITE_DONE, "reference expected no additional row");
    return count;
}

std::int64_t read_scalar(sqlite3* database, std::string_view sql) {
    auto statement = prepare(database, sql);
    const auto value = read_scalar(database, statement.get());
    finish(database, std::move(statement));
    return value;
}

constexpr std::string_view kSchema = "CREATE TABLE fixture (id BIGINT NOT NULL, body TEXT NOT NULL, utf TEXT "
                                     "NOT NULL, tag TEXT NOT NULL, wide TEXT NOT NULL)";

struct Workload {
    std::string_view name;
    std::string_view sql;
    std::string_view argument;
    std::array<bool, 4> matches;
};

constexpr std::array kCases{
    Workload{"ascii-empty", "SELECT COUNT(*) + 0 FROM fixture WHERE body LIKE ?", "", {0, 0, 0, 1}},
    Workload{"ascii-prefix", "SELECT COUNT(*) + 0 FROM fixture WHERE body LIKE ?", "prefix-%", {1, 1, 0, 0}},
    Workload{"ascii-island", "SELECT COUNT(*) + 0 FROM fixture WHERE body LIKE ?", "%needle%", {1, 0, 1, 0}},
    Workload{"unicode-prefix", "SELECT COUNT(*) + 0 FROM fixture WHERE utf LIKE ?", "é%", {1, 0, 1, 0}},
    Workload{"unicode-scalar", "SELECT COUNT(*) + 0 FROM fixture WHERE utf LIKE ?", "_é%", {1, 0, 1, 0}},
    Workload{"wide-cjk", "SELECT COUNT(*) + 0 FROM fixture WHERE wide LIKE ?", "漢%", {1, 0, 0, 0}},
    Workload{"wide-emoji", "SELECT COUNT(*) + 0 FROM fixture WHERE wide LIKE ?", "%😀", {0, 1, 0, 0}},
    Workload{"wide-mixed", "SELECT COUNT(*) + 0 FROM fixture WHERE wide LIKE ?", "é_%終", {0, 0, 1, 0}},
    Workload{"wide-tail", "SELECT COUNT(*) + 0 FROM fixture WHERE wide LIKE ?", "z%漢_", {0, 0, 0, 1}},
    Workload{"mixed-island", "SELECT COUNT(*) + 0 FROM fixture WHERE body LIKE ?", "%n_edle%", {1, 0, 1, 0}},
    Workload{"long-island",
             "SELECT COUNT(*) + 0 FROM fixture WHERE body LIKE ?",
             "%aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa%",
             {0, 1, 0, 0}},
    Workload{"explicit-escape",
             "SELECT COUNT(*) + 0 FROM fixture WHERE body LIKE ? ESCAPE '!'",
             "%needle%",
             {1, 0, 1, 0}},
    Workload{"count-star", "SELECT COUNT(*) FROM fixture WHERE tag = ?", "match", {1, 1, 1, 0}},
    Workload{"count-column", "SELECT COUNT(id) FROM fixture WHERE tag = ?", "match", {1, 1, 1, 0}},
    Workload{"count-empty", "SELECT COUNT(*) FROM fixture WHERE tag = ?", "absent", {0, 0, 0, 0}},
    Workload{"count-generic", "SELECT COUNT(id) + 0 FROM fixture WHERE tag = ?", "match", {1, 1, 1, 0}},
};

template <typename Insert> void insert_batches(std::size_t rows, const Insert& insert_batch) {
    constexpr std::string_view ascii = "prefix-needle-finish";
    constexpr std::string_view utf8 = "éééééééééééééééééééééééé";
    const std::array texts{std::string(ascii), "prefix-" + std::string(48, 'a'),
                           std::string(40, 'b') + "needle", std::string{}};
    const std::array utf_texts{std::string(utf8), "other-" + std::string(utf8), std::string(utf8) + "-tail",
                               std::string{}};
    const std::array wide_texts{std::string{"漢漢漢漢漢漢漢漢漢漢漢漢漢漢漢漢漢漢漢漢漢漢漢漢"},
                                std::string{"😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀"},
                                std::string{"éaøcxyéaøcxyéaøcxyéaøcxyéaøcxyéaøcxyéaøcxyéaøcxy終"},
                                std::string(48, 'z') + "漢é"};
    constexpr std::size_t batch = 128;
    for (std::size_t first = 0; first < rows; first += batch) {
        const auto count = std::min(rows - first, batch);
        std::string insert = "INSERT INTO fixture VALUES";
        std::vector<Value> arguments;
        arguments.reserve(5 * count);
        for (std::size_t i = 0; i < count; ++i) {
            insert += i == 0 ? " (?, ?, ?, ?, ?)" : ", (?, ?, ?, ?, ?)";
            const auto kind = (first + i) % texts.size();
            arguments.emplace_back(static_cast<std::int64_t>(first + i));
            arguments.emplace_back(texts[kind]);
            arguments.emplace_back(utf_texts[kind]);
            arguments.emplace_back(std::string(kind == 3 ? "other" : "match"));
            arguments.emplace_back(wide_texts[kind]);
        }
        insert_batch(insert, arguments);
    }
}

std::int64_t expected_count(const Workload& workload, std::size_t rows) {
    std::int64_t expected = 0;
    for (std::size_t row = 0; row < rows; ++row) {
        expected += workload.matches[row % workload.matches.size()];
    }
    return expected;
}

template <typename Query>
void time_case(const Workload& workload, std::size_t rows, std::size_t iterations, const Query& query) {
    const std::int64_t expected = expected_count(workload, rows);
    require(query() == expected, "warm-up count differs from the independent expectation");
    std::vector<std::int64_t> counts(iterations);
    const auto start = std::chrono::steady_clock::now();
    for (auto& count : counts) {
        count = query();
    }
    const std::chrono::duration<double, std::nano> elapsed = std::chrono::steady_clock::now() - start;
    require(elapsed.count() > 0, "native clock did not advance");
    require(std::ranges::all_of(counts, [expected](auto count) { return count == expected; }),
            "timed count differs from the independent expectation");
    std::cout << workload.name << ',' << rows << ',' << iterations << ',' << expected << ','
              << elapsed.count() / static_cast<double>(iterations) << '\n';
}

void glifistore_scan(std::size_t rows, std::size_t iterations) {
    auto database = take(glifistore::Database::open(":memory:", {.max_workers = 1}));
    take(database.execute(std::string(kSchema) + " STORAGE ROW"));
    {
        auto tx = take(database.begin_transaction());
        insert_batches(rows, [&](std::string_view sql, std::span<const Value> arguments) {
            take(tx.execute(sql, arguments));
        });
        require(tx.commit().has_value(), "native fixture commit failed");
    }
    for (const auto& workload : kCases) {
        const std::array arguments{Value{std::string(workload.argument)}};
        time_case(workload, rows, iterations, [&] {
            const auto result = take(database.query(workload.sql, arguments));
            require(result.rows.size() == 1 && result.rows.front().values.size() == 1 &&
                        result.columns.size() == 1,
                    "native result differs from the scalar shape");
            return take(result.rows.front().get<std::int64_t>(0)).get();
        });
    }
}

void reference_scan(std::size_t rows, std::size_t iterations, bool reuse) {
    sqlite3* raw = nullptr;
    const int status = sqlite3_open_v2(
        ":memory:", &raw, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr);
    DatabaseOwner database(raw, sqlite3_close_v2);
    sqlite_status(raw, status, SQLITE_OK, "reference connection open");
    require(database != nullptr, "reference returned no connection");
    execute(raw, "PRAGMA case_sensitive_like = ON");
    require(read_scalar(raw, "PRAGMA threads = 0") == 0, "reference requested serial mode unavailable");
    require(read_scalar(raw, "SELECT 'A' LIKE 'a'") == 0 && read_scalar(raw, "SELECT 'a' LIKE 'a'") == 1 &&
                read_scalar(raw, "SELECT 'é' LIKE '_'") == 1 && read_scalar(raw, "SELECT 'é' LIKE '__'") == 0,
            "reference LIKE case or single-character semantics differ from the "
            "fixture");
    execute(raw, kSchema);
    execute(raw, "BEGIN");
    insert_batches(rows, [raw](std::string_view sql, std::span<const Value> arguments) {
        execute(raw, sql, arguments);
    });
    execute(raw, "COMMIT");
    for (const auto& workload : kCases) {
        if (reuse) {
            auto statement = prepare(raw, workload.sql);
            require(sqlite3_bind_parameter_count(statement.get()) == 1, "reference parameter count mismatch");
            bind_text(raw, statement.get(), 1, workload.argument);
            time_case(workload, rows, iterations, [&] {
                sqlite_status(raw, sqlite3_reset(statement.get()), SQLITE_OK, "reference statement reset");
                return read_scalar(raw, statement.get());
            });
            std::cout << "reprepare," << workload.name << ','
                      << sqlite3_stmt_status(statement.get(), SQLITE_STMTSTATUS_REPREPARE, 0) << '\n';
            finish(raw, std::move(statement));
        } else {
            time_case(workload, rows, iterations, [&] {
                auto statement = prepare(raw, workload.sql);
                require(sqlite3_bind_parameter_count(statement.get()) == 1,
                        "reference parameter count mismatch");
                bind_text(raw, statement.get(), 1, workload.argument);
                const auto count = read_scalar(raw, statement.get());
                finish(raw, std::move(statement));
                return count;
            });
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 3 || argc == 4, "usage: predicate-compare native|prepare|reuse 1|32768 [--smoke]");
        const std::string_view mode = argv[1];
        const std::string_view size = argv[2];
        require(mode == "native" || mode == "prepare" || mode == "reuse", "unknown comparison mode");
        require(size == "1" || size == "32768", "row count must be 1 or 32768");
        require(argc == 3 || std::string_view(argv[3]) == "--smoke", "unknown comparison argument");
        const std::size_t rows = size == "1" ? 1 : 32'768;
        const std::size_t iterations = argc == 4 ? 1 : rows == 1 ? 16'384 : 8;
        if (mode == "native") {
            glifistore_scan(rows, iterations);
        } else {
            std::cout << "reference_version," << sqlite3_libversion() << '\n';
            reference_scan(rows, iterations, mode == "reuse");
        }
        rusage usage{};
        require(getrusage(RUSAGE_SELF, &usage) == 0, "getrusage failed");
        std::cout << "peak," << rows << ',' << usage.ru_maxrss << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
