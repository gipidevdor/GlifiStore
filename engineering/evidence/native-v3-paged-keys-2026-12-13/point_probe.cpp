// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace glifistore;
using Clock = std::chrono::steady_clock;
namespace paged = glifistore::storage::paged;

constexpr auto kWideColumns = std::size_t{30};
constexpr auto kBatch = std::size_t{128};
constexpr DatabaseOptions kOptions{.max_workers = 1};
constexpr auto kTextRead =
    "SELECT k AS fixture_key, payload AS fixture_value, label AS fixture_label FROM sample WHERE k = ?";
constexpr auto kTextDelete = "DELETE FROM sample WHERE k = ?";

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

void require(bool accepted, std::string_view message) {
    if (!accepted) {
        throw std::runtime_error(std::string(message));
    }
}

enum class Shape { text, ordered, inverted };

Shape shape(std::string_view name) {
    if (name == "text") {
        return Shape::text;
    }
    if (name == "ordered") {
        return Shape::ordered;
    }
    require(name == "inverted", "shape must be text, ordered or inverted");
    return Shape::inverted;
}

std::size_t parse_rows(std::string_view arg) {
    std::size_t result{};
    const auto parsed = std::from_chars(arg.data(), arg.data() + arg.size(), result);
    require(parsed.ec == std::errc{} && parsed.ptr == arg.data() + arg.size() && result >= 256 &&
                result <= 30'000,
            "fixture size must be in [256, 30000]");
    return result;
}

std::string key(std::size_t index) {
    auto suffix = std::to_string(index);
    return "key-" + std::string(6 - suffix.size(), '0') + suffix;
}

std::size_t stored_row(Shape fixture, std::size_t rows, std::size_t index) noexcept {
    const auto middle = rows / 2;
    if (fixture == Shape::inverted && index == middle) {
        return index + 1;
    }
    if (fixture == Shape::inverted && index == middle + 1) {
        return index - 1;
    }
    return index;
}

Value cell(Shape fixture, std::size_t row, std::size_t column) {
    if (fixture == Shape::text) {
        if (column == 0) {
            return key(row);
        }
        if (column == 1) {
            return -static_cast<std::int64_t>(row);
        }
        return "payload-" + std::to_string(row % 251);
    }
    if (column == 0) {
        return key(row / 4);
    }
    if (column == 1) {
        return static_cast<std::int64_t>(row % 4);
    }
    if (column >= kWideColumns - 2) {
        return std::string(64, static_cast<char>('a' + (row + column) % 26));
    }
    return static_cast<std::int64_t>((row * (column * 17 + 3) + column * 127) % 1'000'003) - 500'001;
}

std::size_t width(Shape fixture) noexcept {
    return fixture == Shape::text ? 3 : kWideColumns;
}

std::string schema(Shape fixture) {
    if (fixture == Shape::text) {
        return "CREATE TABLE sample (k TEXT NOT NULL PRIMARY KEY, payload BIGINT NOT NULL, "
               "label TEXT NOT NULL) STORAGE ROW";
    }
    std::string sql = "CREATE TABLE sample (a TEXT NOT NULL, b BIGINT NOT NULL";
    for (std::size_t column = 2; column < kWideColumns; ++column) {
        sql += ", c" + std::to_string(column);
        sql += column >= kWideColumns - 2 ? " TEXT NOT NULL" : " BIGINT NOT NULL";
    }
    return sql + ", PRIMARY KEY (a, b)) STORAGE ROW";
}

std::string insert(std::size_t columns, std::size_t rows) {
    std::string group = "(?";
    for (std::size_t column = 1; column < columns; ++column) {
        group += ",?";
    }
    group += ')';
    std::string statement = "INSERT INTO sample VALUES " + group;
    for (std::size_t row = 1; row < rows; ++row) {
        statement += ',';
        statement += group;
    }
    return statement;
}

void mutation(const QueryResult& result, std::size_t rows) {
    require(result.affected_rows == rows && result.rows.empty(), "incorrect mutation result");
}

void seed(const std::filesystem::path& path, Shape fixture, std::size_t rows) {
    require(!std::filesystem::exists(path), "fixture path must be fresh");
    const auto database = take(Database::open(path, kOptions));
    auto writer = take(database.begin_transaction());
    mutation(take(writer.execute(schema(fixture))), 0);
    mutation(take(writer.execute("CREATE TABLE signal (id BIGINT, value BIGINT) STORAGE ROW")), 0);
    mutation(take(writer.execute("INSERT INTO signal VALUES (7, 42)")), 1);
    const auto columns = width(fixture);
    const auto full = insert(columns, kBatch);
    std::vector<Value> values;
    values.reserve(kBatch * columns);
    for (std::size_t first = 0; first < rows;) {
        const auto count = std::min(kBatch, rows - first);
        values.clear();
        for (auto index = first; index < first + count; ++index) {
            const auto row = stored_row(fixture, rows, index);
            for (std::size_t column = 0; column < columns; ++column) {
                values.push_back(cell(fixture, row, column));
            }
        }
        const auto statement = count == kBatch ? std::string{} : insert(columns, count);
        mutation(take(writer.execute(statement.empty() ? std::string_view(full) : std::string_view(statement),
                                     std::span<const Value>(values))),
                 count);
        first += count;
    }
    success(writer.commit());
}

void exact_row(const Row& values, Shape fixture, std::size_t row) {
    require(values.values.size() == width(fixture), "unexpected row width");
    for (std::size_t column = 0; column < values.values.size(); ++column) {
        require(values.values[column] == cell(fixture, row, column), "unexpected typed fixture cell");
    }
}

void exact_signal(const QueryResult& result, std::int64_t expected) {
    require(result.columns == std::vector<std::string>{"value"} && result.rows.size() == 1 &&
                result.rows.front().values == std::vector<Value>{expected},
            "unexpected signal state");
}

void verify(const std::filesystem::path& path, Shape fixture, std::size_t rows, bool deleted) {
    require(!deleted || fixture == Shape::text, "only text fixtures admit a deletion witness");
    const auto database = take(Database::open(path, kOptions));
    exact_signal(take(database.query("SELECT value FROM signal WHERE id = 7")), 42);
    auto pages = take(database.query_pages("SELECT * FROM sample"));
    require(pages.columns().size() == width(fixture), "unexpected fixture width");
    std::size_t index = 0;
    for (auto page = take(pages.next()); page; page = take(pages.next())) {
        for (const auto& row : *page) {
            if (deleted && index == rows / 2) {
                ++index;
            }
            require(index < rows, "unexpected trailing row");
            exact_row(row, fixture, stored_row(fixture, rows, index++));
        }
    }
    require(index == rows, "unexpected missing row");
}

std::int64_t elapsed(Clock::time_point from, Clock::time_point to) noexcept {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(to - from).count();
}

void measure(const std::filesystem::path& path, Shape fixture, std::size_t rows, std::string_view action) {
    const bool acquisition = action == "acquire";
    require(acquisition
                ? fixture != Shape::text
                : fixture == Shape::text && (action == "delete" || action == "hit" || action == "miss"),
            "action is incompatible with fixture");
    const std::array<Value, 1> parameter{key(action == "miss" ? rows : rows / 2)};
    const auto open_start = Clock::now();
    const auto database = take(Database::open(path, kOptions));
    const auto opened = Clock::now();
    const auto open_rss = take(platform::benchmark_resident_memory());
    auto begin_ns = std::int64_t{0};
    auto action_ns = std::int64_t{0};
    auto rss = open_rss;
    if (acquisition) {
        const auto begin = Clock::now();
        auto writer = take(database.begin_transaction());
        const auto begun = Clock::now();
        auto updated = take(writer.execute("UPDATE signal SET value = 77 WHERE id = 7"));
        const auto done = Clock::now();
        rss = take(platform::benchmark_resident_memory());
        begin_ns = elapsed(begin, begun);
        action_ns = elapsed(begun, done);
        mutation(updated, 1);
        exact_signal(take(writer.query("SELECT value FROM signal WHERE id = 7")), 77);
        writer.rollback();
        exact_signal(take(database.query("SELECT value FROM signal WHERE id = 7")), 42);
    } else {
        const auto start = Clock::now();
        auto result = action == "delete" ? take(database.execute(kTextDelete, parameter))
                                         : take(database.query(kTextRead, parameter));
        action_ns = elapsed(start, Clock::now());
        rss = take(platform::benchmark_resident_memory());
        if (action == "delete") {
            mutation(result, 1);
        } else {
            require(result.columns ==
                        std::vector<std::string>{"fixture_key", "fixture_value", "fixture_label"},
                    "unexpected point labels");
            if (action == "miss") {
                require(result.rows.empty(), "unexpected row for absent key");
            } else {
                require(result.rows.size() == 1, "unexpected point hit cardinality");
                exact_row(result.rows.front(), fixture, rows / 2);
            }
        }
    }
    std::cout << "{\"open_ns\":" << elapsed(open_start, opened) << ",\"begin_ns\":" << begin_ns
              << ",\"action_ns\":" << action_ns << ",\"open_rss_bytes\":" << open_rss.current_bytes
              << ",\"end_rss_bytes\":" << rss.current_bytes << ",\"peak_rss_bytes\":" << rss.peak_bytes
              << "}\n";
}

void anchor(const std::filesystem::path& path) {
    const auto file = take(paged::File::open(path));
    const auto head = take(file->anchor());
    const auto main = std::filesystem::file_size(path);
    const auto wal = std::filesystem::file_size(std::filesystem::path(path.string() + ".wal"));
    require(main == paged::kDataOffset + head.high_water * paged::kPageBytes && wal == 0,
            "unexpected physical extent or unretired WAL");
    std::cout << "{\"generation\":" << head.generation << ",\"high_water\":" << head.high_water
              << ",\"main_bytes\":" << main << ",\"wal_bytes\":" << wal << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc >= 3, "usage: point_probe anchor file | seed|verify|measure file shape rows [action]");
    const std::string_view mode = argv[1];
    const std::filesystem::path path(argv[2]);
    if (mode == "anchor") {
        require(argc == 3 && std::filesystem::is_regular_file(path), "anchor requires an existing fixture");
        anchor(path);
        return 0;
    }
    require(argc == 5 || argc == 6, "shape and row count are required");
    const auto fixture = shape(argv[3]);
    const auto rows = parse_rows(argv[4]);
    const std::string_view action = argc == 6 ? argv[5] : "";
    if (mode == "seed") {
        require(action.empty(), "seed accepts no action");
        seed(path, fixture, rows);
    } else {
        require(std::filesystem::is_regular_file(path), "expected an existing fixture");
        if (mode == "verify") {
            require(action.empty() || action == "delete", "unexpected verification action");
            verify(path, fixture, rows, action == "delete");
            std::cout << "{\"exact\":true,\"rows\":" << rows - (action == "delete" ? 1U : 0U)
                      << ",\"columns\":" << width(fixture) << "}\n";
        } else {
            require(mode == "measure" && !action.empty(), "unexpected probe operation");
            measure(path, fixture, rows, action);
        }
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
