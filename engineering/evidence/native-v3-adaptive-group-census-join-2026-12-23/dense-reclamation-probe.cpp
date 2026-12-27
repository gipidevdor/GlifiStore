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
constexpr std::size_t kDiscardedRows = 6;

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
    schema += ") STORAGE ROW";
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

    auto discard = take(database.begin_transaction());
    take(discard.execute("CREATE TABLE discarded (payload TEXT NOT NULL) STORAGE ROW"));
    const std::string payload(1024 * 1024, 'x');
    for (std::size_t row = 0; row < kDiscardedRows; ++row) {
        require(take(discard.execute("INSERT INTO discarded VALUES (?)", payload)).affected_rows == 1,
                "setup inserts all discardable overflow addresses");
    }
    success(discard.commit());
    require(take(database.execute("DELETE FROM discarded")).affected_rows == kDiscardedRows,
            "setup leaves more than one bounded Reserve batch unreachable");
    success(database.checkpoint());
    std::cout << "{\"rows\":" << rows << ",\"columns\":" << kColumns
              << ",\"main_bytes\":" << std::filesystem::file_size(path) << "}\n";
}

void verify(const std::filesystem::path& path, std::int64_t rows) {
    const auto database = take(Database::open(path, options<DatabaseOptions>()));
    const auto auxiliary = take(database.query("SELECT payload FROM discarded"));
    require(auxiliary.rows.size() == 1 &&
                auxiliary.rows.front().values == std::vector<Value>{std::string(1024 * 1024, 'y')},
            "the exact disjoint table mutation survives reopening");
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
                    const auto value = cell(expected, column) + (expected == rows && column == 1 ? 1 : 0);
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

void measure(const std::filesystem::path& path, std::int64_t rows) {
    const auto before_extent = std::filesystem::file_size(path);
    std::ostringstream first_metrics;
    std::ostringstream same_metrics;
    std::ostringstream disjoint_metrics;
    std::size_t first_reclaimed = 0;
    std::size_t same_reclaimed = 0;
    std::size_t disjoint_reclaimed = 0;
    std::int64_t pinned_reject_ns = 0;
    std::uintmax_t same_before_bytes = 0;
    std::uintmax_t same_after_bytes = 0;
    {
        const auto database = take(Database::open(path, options<DatabaseOptions>()));
        const auto measure_reclaim = [&](std::ostream& output) {
            const auto before = take(bench::capture_metrics());
            const auto start = std::chrono::steady_clock::now();
            const auto count = take(database.reclaim_pages());
            success(database.checkpoint());
            const auto finish = std::chrono::steady_clock::now();
            const auto after = take(bench::capture_metrics());
            const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start).count();
            success(bench::write_process_metrics(output, before, after, ns));
            require(count != 0 && count <= 256, "maintenance selects a nonempty bounded address set");
            return count;
        };
        first_reclaimed = measure_reclaim(first_metrics);
        auto pinned = take(database.begin_transaction());
        const std::array<Value, 1> key{rows};
        const auto before_value = take(pinned.query("SELECT c1 FROM live_data WHERE id=?", key));
        require(before_value.rows.size() == 1 &&
                    before_value.rows.front().values == std::vector<Value>{cell(rows, 1)},
                "pinned snapshot sees initial exact value");
        require(take(database.execute("UPDATE live_data SET c1=c1+1 WHERE id=?", rows)).affected_rows == 1,
                "one exact same-table point update changes the live descriptor");
        success(database.checkpoint());
        const auto begin = std::chrono::steady_clock::now();
        const auto blocked = database.reclaim_pages();
        pinned_reject_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - begin)
                .count();
        require(!blocked && blocked.error().code == ErrorCode::busy,
                "older live snapshot prevents maintenance before physical reuse");
        const auto old_value = take(pinned.query("SELECT c1 FROM live_data WHERE id=?", key));
        require(old_value.rows.size() == 1 &&
                    old_value.rows.front().values == before_value.rows.front().values,
                "earlier snapshot retains its exact original row");
        pinned.rollback();
        const auto current = take(database.query("SELECT c1 FROM live_data WHERE id=?", key));
        require(current.rows.size() == 1 &&
                    current.rows.front().values == std::vector<Value>{cell(rows, 1) + 1},
                "the live owner sees exactly the selected changed value");
        same_before_bytes = std::filesystem::file_size(path);
        same_reclaimed = measure_reclaim(same_metrics);
        same_after_bytes = std::filesystem::file_size(path);
        require(take(database.execute("INSERT INTO discarded VALUES (?)", std::string(1024 * 1024, 'y')))
                        .affected_rows == 1,
                "the disjoint mutation consumes reusable pages");
        success(database.checkpoint());
        disjoint_reclaimed = measure_reclaim(disjoint_metrics);
    }
    verify(path, rows);
    auto sidecar = path;
    sidecar += ".wal";
    require(std::filesystem::file_size(sidecar) == 0, "acknowledged maintenance must retire its WAL");
    std::cout << "{\"rows\":" << rows << ",\"columns\":" << kColumns
              << ",\"first_reclaimed\":" << first_reclaimed << ",\"same_reclaimed\":" << same_reclaimed
              << ",\"disjoint_reclaimed\":" << disjoint_reclaimed
              << ",\"main_before_bytes\":" << before_extent << ",\"same_before_bytes\":" << same_before_bytes
              << ",\"same_after_bytes\":" << same_after_bytes
              << ",\"main_after_bytes\":" << std::filesystem::file_size(path)
              << ",\"pinned_reject_ns\":" << pinned_reject_ns << ",\"pinned_rejected\":true"
              << ",\"first_metrics\":" << first_metrics.str() << ",\"same_metrics\":" << same_metrics.str()
              << ",\"disjoint_metrics\":" << disjoint_metrics.str() << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc >= 4, "usage: dense_reclamation_probe setup|run path rows");
    const std::string_view action = argv[1];
    const std::filesystem::path path = argv[2];
    const auto rows = integer(argv[3], 1'000'000);
    if (action == "setup" && argc == 4) {
        setup(path, rows);
    } else if (action == "run" && argc == 4) {
        measure(path, rows);
    } else {
        throw std::runtime_error("invalid reclamation probe mode");
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
