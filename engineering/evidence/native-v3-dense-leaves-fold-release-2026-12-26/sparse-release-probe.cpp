// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "reference_measurement.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace {
using namespace glifistore;
constexpr std::int64_t kColumns = 30;
constexpr std::int64_t kInsertBatch = 256;
constexpr std::int64_t kVerifyBatch = 32'000;
constexpr std::int64_t kMaxRows = 1'000'000;

// Keep this single-writer maintenance comparison independent of automatic
// client grouping.
template <typename Options> Options options() noexcept {
    Options result;
    result.max_workers = 1;
    result.enable_group_commit = false;
    if constexpr (requires { result.enable_automatic_group_commit; }) {
        result.enable_automatic_group_commit = false;
    }
    return result;
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

std::int64_t integer(std::string_view text, std::int64_t maximum) {
    std::int64_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && value > 0 &&
                value <= maximum,
            "invalid bounded probe argument");
    return value;
}

std::int64_t cell(std::int64_t row, std::int64_t column) noexcept {
    return column == 0 ? row : ((column % 2 == 0 ? 1 : -1) * (row * 1000 + column));
}

std::string insert_sql(std::int64_t count) {
    std::string sql = "INSERT INTO live_data VALUES ";
    for (std::int64_t row = 0; row < count; ++row) {
        sql += row == 0 ? "(" : ",(";
        for (std::int64_t column = 0; column < kColumns; ++column) {
            sql += column == 0 ? "?" : ",?";
        }
        sql += ')';
    }
    return sql;
}

void setup(const std::filesystem::path& path, std::int64_t rows) {
    require(!std::filesystem::exists(path), "setup requires a fresh disposable database path");
    auto database = take(Database::open(path, options<DatabaseOptions>()));
    std::string schema = "CREATE TABLE live_data (id BIGINT PRIMARY KEY";
    for (std::int64_t column = 1; column < kColumns; ++column) {
        schema += ", c" + std::to_string(column) + " BIGINT NOT NULL";
    }
    schema += ") STORAGE HYBRID";
    take(database.execute(schema));
    auto transaction = take(database.begin_transaction());
    const auto full_sql = insert_sql(kInsertBatch);
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(kInsertBatch * kColumns));
    for (std::int64_t first = 1; first <= rows; first += kInsertBatch) {
        const auto count = std::min(kInsertBatch, rows + 1 - first);
        values.clear();
        for (std::int64_t row = first; row < first + count; ++row) {
            for (std::int64_t column = 0; column < kColumns; ++column) {
                values.emplace_back(cell(row, column));
            }
        }
        const auto sql = count == kInsertBatch ? full_sql : insert_sql(count);
        require(take(transaction.execute(sql, std::span<const Value>(values))).affected_rows ==
                    static_cast<std::uint64_t>(count),
                "setup inserts every exact live row");
    }
    success(transaction.commit());

    success(database.checkpoint());
    const auto row_extent = std::filesystem::file_size(path);
    success(database.consolidate());
    success(database.checkpoint());
    const auto consolidated_extent = std::filesystem::file_size(path);
    require(consolidated_extent > row_extent, "the fixture retained a consolidated COW successor");
    // Two acknowledged generations move the predecessor horizon past the obsolete
    // row graph.
    take(database.execute("CREATE TABLE boundary (id BIGINT PRIMARY KEY, version "
                          "BIGINT NOT NULL)"));
    take(database.execute("INSERT INTO boundary VALUES (1, 1)"));
    success(database.checkpoint());
    std::cout << "{\"rows\":" << rows << ",\"columns\":" << kColumns << ",\"row_extent\":" << row_extent
              << ",\"consolidated_extent\":" << consolidated_extent
              << ",\"main_bytes\":" << std::filesystem::file_size(path) << "}\n";
}

void verify(const std::filesystem::path& path, std::int64_t rows) {
    const auto database = take(Database::open(path, options<DatabaseOptions>()));
    const auto auxiliary = take(database.query("SELECT id,version FROM boundary"));
    require(auxiliary.rows.size() == 1 &&
                auxiliary.rows.front().values == std::vector<Value>{Value{1}, Value{1}},
            "marker generation differs after reopen");
    std::int64_t expected = 1;
    while (expected <= rows) {
        const auto last = std::min(rows, expected + kVerifyBatch - 1);
        const std::array<Value, 2> bound{expected, last};
        auto pages =
            take(database.query_pages("SELECT * FROM live_data WHERE id>=? AND id<=? ORDER BY id", bound));
        while (auto page = take(pages.next())) {
            for (const auto& row : *page) {
                require(expected <= last && row.values.size() == static_cast<std::size_t>(kColumns),
                        "reopened range has the exact row and column geometry");
                for (std::int64_t column = 0; column < kColumns; ++column) {
                    const auto* actual =
                        std::get_if<std::int64_t>(&row.values[static_cast<std::size_t>(column)]);
                    const auto value = cell(expected, column);
                    require(actual && *actual == value, "reopened cell differs from exact oracle");
                }
                ++expected;
            }
        }
        require(expected == last + 1, "reopened range contains every live row exactly once");
    }
    const auto count = take(database.query("SELECT COUNT(*) FROM live_data"));
    require(count.rows.size() == 1 && count.rows.front().values == std::vector<Value>{rows},
            "reopened table has the exact total count");
}

template <typename Owner> std::size_t release_if_admitted(const Owner& database) {
    if constexpr (requires { database.release_unreachable_space(); }) {
        return take(database.release_unreachable_space());
    }
    success(database.checkpoint());
    return 0;
}

void observe(const std::filesystem::path& path, std::int64_t rows) {
    const auto db = take(Database::open(path, options<DatabaseOptions>()));
    const auto before_extent = std::filesystem::file_size(path);
    const auto before = take(bench::capture_metrics());
    const auto start = std::chrono::steady_clock::now();
    const auto requested = release_if_admitted(db);
    const auto finish = std::chrono::steady_clock::now();
    const auto after = take(bench::capture_metrics());
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start).count();
    require(std::filesystem::file_size(path) == before_extent, "physical release changed the logical extent");
    std::cout << "{\"rows\":" << rows << ",\"columns\":" << kColumns << ",\"main_bytes\":" << before_extent
              << ",\"submitted_pages\":" << requested << ",\"metrics\":";
    success(bench::write_process_metrics(std::cout, before, after, elapsed));
    std::cout << "}\n";
}

template <typename Owner> void busy(const Owner& database) {
    if constexpr (requires { database.release_unreachable_space(); }) {
        auto pinned = take(database.begin_transaction());
        const auto query = "SELECT version FROM boundary WHERE id = 1";
        require(take(pinned.query(query)).rows.at(0).values.at(0) == Value{1}, "old snapshot mismatch");
        take(database.execute("UPDATE boundary SET version = 2 WHERE id = 1"));
        const auto blocked = database.release_unreachable_space();
        require(!blocked && blocked.error().code == ErrorCode::busy &&
                    take(pinned.query(query)).rows.at(0).values.at(0) == Value{1},
                "older admitted reader must preclude deallocation");
        pinned.rollback();
        require(take(database.query(query)).rows.at(0).values.at(0) == Value{2}, "live mutation missing");
        std::cout << "{\"older_snapshot_busy\":true,\"old_value\":1,\"current_"
                     "value\":2}\n";
    } else {
        throw std::runtime_error("reader control requires the candidate");
    }
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: sparse_release_probe setup|verify|measure|busy path rows");
    const std::string_view action = argv[1];
    const std::filesystem::path path = argv[2];
    const auto rows = integer(argv[3], kMaxRows);
    if (action == "setup") {
        setup(path, rows);
    } else if (action == "verify") {
        verify(path, rows);
        std::cout << "{\"verified_cells\":" << rows * kColumns << ",\"marker\":true}\n";
    } else if (action == "measure") {
        observe(path, rows);
    } else if (action == "busy") {
        busy(take(Database::open(path, options<DatabaseOptions>())));
    } else {
        throw std::runtime_error("unrecognized sparse benchmark operation");
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
