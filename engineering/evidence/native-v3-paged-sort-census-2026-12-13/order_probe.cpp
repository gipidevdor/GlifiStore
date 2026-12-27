// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "execution/ordered_sort_work.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

using namespace glifistore;
using Clock = std::chrono::steady_clock;

constexpr DatabaseOptions kOptions{.max_workers = 1};
constexpr auto kBatch = std::size_t{256};
constexpr auto kOffset = std::size_t{13};
constexpr auto kFetch = std::size_t{16};
constexpr std::string_view kSchema =
    "CREATE TABLE sample (id BIGINT NOT NULL, score BIGINT NOT NULL, payload BIGINT NOT NULL, "
    "gate BIGINT NOT NULL, optional_key BIGINT) STORAGE ROW";
constexpr std::string_view kAliasFrom = " FROM sample AS s(ident, sortkey, amount, filtergate, maybe)";
constexpr std::string_view kOrder = " ORDER BY rankkey DESC, x ASC";
constexpr std::string_view kWindow = " OFFSET 13 ROWS FETCH NEXT 16 ROWS ONLY";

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

std::size_t parse_rows(std::string_view argument) {
    std::size_t rows{};
    const auto parsed = std::from_chars(argument.data(), argument.data() + argument.size(), rows);
    require(parsed.ec == std::errc{} && parsed.ptr == argument.data() + argument.size() && rows >= 256 &&
                rows <= 100'000,
            "fixture size must be in [256, 100000]");
    return rows;
}

std::int64_t score(std::size_t index) noexcept {
    if (index % 997 == 0) {
        return std::numeric_limits<std::int64_t>::min();
    }
    if (index % 997 == 1) {
        return std::numeric_limits<std::int64_t>::max();
    }
    return static_cast<std::int64_t>((index * 73 + 19) % 521) - 260;
}

std::int64_t payload(std::size_t index) noexcept {
    return static_cast<std::int64_t>((index * 17 + 3) % 1'000'003) - 500'001;
}

std::int64_t gate(std::size_t index) noexcept {
    return static_cast<std::int64_t>((index * 53 + 7) % 101);
}

Value nullable_key(std::size_t index) noexcept {
    return index % 7 == 0 ? Value{} : Value{static_cast<std::int64_t>(index % 43)};
}

std::string insert_sql(std::size_t count) {
    std::string sql = "INSERT INTO sample VALUES (?,?,?,?,?)";
    for (std::size_t row = 1; row < count; ++row) {
        sql += ",(?,?,?,?,?)";
    }
    return sql;
}

void seed(const std::filesystem::path& path, std::size_t rows) {
    require(!std::filesystem::exists(path), "fixture path must be fresh");
    const auto database = take(Database::open(path, kOptions));
    auto transaction = take(database.begin_transaction());
    static_cast<void>(take(transaction.execute(kSchema)));
    const auto full = insert_sql(kBatch);
    std::vector<Value> values;
    values.reserve(kBatch * 5);
    for (std::size_t first = 0; first < rows;) {
        const auto count = std::min(kBatch, rows - first);
        values.clear();
        for (auto index = first; index < first + count; ++index) {
            values.emplace_back(static_cast<std::int64_t>(index));
            values.emplace_back(score(index));
            values.emplace_back(payload(index));
            values.emplace_back(gate(index));
            values.push_back(nullable_key(index));
        }
        const auto tail = count == kBatch ? std::string{} : insert_sql(count);
        const auto result = take(transaction.execute(
            tail.empty() ? std::string_view(full) : std::string_view(tail), std::span<const Value>(values)));
        require(result.affected_rows == count && result.rows.empty(), "incorrect fixture mutation");
        first += count;
    }
    success(transaction.commit());
}

enum class Filter { none, half, sparse, cutoff, exhausted };
enum class Order { primary, nullable, single };

struct Case {
    std::string sql;
    std::vector<Value> bindings;
    std::vector<std::string> labels;
    Filter filter = Filter::none;
    Order order = Order::primary;
    std::size_t cutoff = 0;
    bool pages = true;
    bool generic = true;
};

Case describe(std::string_view name) {
    Case selected;
    if (name == "nullable") {
        selected.order = Order::nullable;
        selected.sql = "SELECT ident AS x, maybe AS rankkey, amount AS val";
        selected.labels = {"x", "rankkey", "val"};
    } else if (name == "one-key") {
        selected.order = Order::single;
        selected.sql = "SELECT sortkey AS rankkey";
        selected.labels = {"rankkey"};
    } else if (name == "direct") {
        selected.generic = false;
        selected.sql =
            "SELECT id AS x, score AS rankkey, payload AS val, optional_key AS retained FROM sample";
        selected.labels = {"x", "rankkey", "val", "retained"};
    } else {
        require(name == "unfiltered" || name == "owning" || name == "filtered" || name == "sparse" ||
                    name == "exhausted" || name == "cutoff-16383" || name == "cutoff-16384" ||
                    name == "cutoff-16385",
                "unknown fixture operation");
        selected.pages = name != "owning";
        selected.sql = "SELECT ident AS x, sortkey AS rankkey, amount AS val, maybe AS retained";
        selected.labels = {"x", "rankkey", "val", "retained"};
    }
    if (selected.generic) {
        selected.sql += kAliasFrom;
    }
    if (name == "filtered" || name == "exhausted") {
        selected.filter = name == "filtered" ? Filter::half : Filter::exhausted;
        selected.sql += " WHERE filtergate <= ?";
        selected.bindings.emplace_back(std::int64_t{49});
    } else if (name == "sparse") {
        selected.filter = Filter::sparse;
        selected.sql += " WHERE filtergate = ?";
        selected.bindings.emplace_back(std::int64_t{17});
    }
    if (name.starts_with("cutoff-")) {
        selected.filter = Filter::cutoff;
        selected.cutoff = name == "cutoff-16383" ? 16'383 : name == "cutoff-16384" ? 16'384 : 16'385;
        selected.sql += " WHERE ident < ?";
        selected.bindings.emplace_back(static_cast<std::int64_t>(selected.cutoff));
    }
    if (selected.order == Order::nullable) {
        selected.sql += " ORDER BY rankkey ASC NULLS FIRST, x DESC";
    } else if (selected.order == Order::single) {
        selected.sql += " ORDER BY rankkey DESC";
    } else {
        selected.sql += kOrder;
    }
    if (selected.filter == Filter::exhausted) {
        selected.sql += " OFFSET 9223372036854775807 ROWS FETCH NEXT 16 ROWS ONLY";
    } else {
        selected.sql += kWindow;
    }
    return selected;
}

void check_execution_route(const Case& selected) {
    const auto parsed = take(sql::parse(selected.sql));
    const auto* select = std::get_if<sql::Select>(&parsed);
    require(select && detail::supports_paged_select(*select) != selected.generic,
            "operation selected the wrong durable executor");
    if (selected.generic) {
        require(select->from && select->from->kind == sql::TableReference::Kind::named &&
                    select->from->column_aliases.size() == 5,
                "general query lost its named base source or its aliases");
    }
}

bool matches(const Case& selected, std::size_t index) noexcept {
    return selected.filter == Filter::none ||
           ((selected.filter == Filter::half || selected.filter == Filter::exhausted) && gate(index) <= 49) ||
           (selected.filter == Filter::sparse && gate(index) == 17) ||
           (selected.filter == Filter::cutoff && index < selected.cutoff);
}

std::size_t matched_rows(const Case& selected, std::size_t rows) noexcept {
    std::size_t count = 0;
    for (std::size_t index = 0; index < rows; ++index) {
        count += static_cast<std::size_t>(matches(selected, index));
    }
    return count;
}

std::vector<std::size_t> expected_window(const Case& selected, std::size_t rows) {
    if (selected.filter == Filter::exhausted) {
        return {};
    }
    std::vector<std::size_t> ordinals;
    for (std::size_t index = 0; index < rows; ++index) {
        if (matches(selected, index)) {
            ordinals.push_back(index);
        }
    }
    std::ranges::sort(ordinals, [&](std::size_t left, std::size_t right) {
        if (selected.order == Order::nullable) {
            const bool left_null = left % 7 == 0;
            const bool right_null = right % 7 == 0;
            if (left_null != right_null) {
                return left_null;
            }
            if (!left_null && left % 43 != right % 43) {
                return left % 43 < right % 43;
            }
            return left > right;
        }
        if (score(left) != score(right)) {
            return score(left) > score(right);
        }
        // The single-key projection yields the same value for each tied row.
        return left < right;
    });
    const auto offset = std::min(kOffset, ordinals.size());
    const auto count = std::min(kFetch, ordinals.size() - offset);
    const auto first = ordinals.begin() + static_cast<std::ptrdiff_t>(offset);
    return {first, first + static_cast<std::ptrdiff_t>(count)};
}

std::vector<Value> expected_row(Order order, std::size_t index) {
    if (order == Order::single) {
        return {Value{score(index)}};
    }
    if (order == Order::nullable) {
        return {Value{static_cast<std::int64_t>(index)}, nullable_key(index), Value{payload(index)}};
    }
    return {Value{static_cast<std::int64_t>(index)}, Value{score(index)}, Value{payload(index)},
            nullable_key(index)};
}

std::uint64_t verify(const QueryResult& result, const Case& selected, std::size_t rows) {
    const auto expected = expected_window(selected, rows);
    require(result.columns == selected.labels && result.affected_rows == 0 &&
                result.rows.size() == expected.size(),
            "ordered labels, mutation result or result count differs");
    auto digest = std::uint64_t{14'695'981'039'346'656'037ULL};
    for (std::size_t ordinal = 0; ordinal < expected.size(); ++ordinal) {
        const auto& row = result.rows[ordinal];
        require(row.values == expected_row(selected.order, expected[ordinal]),
                "ordered typed row differs from the exact window");
        for (const auto& cell : row.values) {
            const auto* integer = std::get_if<std::int64_t>(&cell);
            const auto bits = integer ? static_cast<std::uint64_t>(*integer) : std::uint64_t{0};
            const std::uint64_t tag = integer ? 1U : 0U;
            // Modular hashing summarizes checked values for cross-arm observation.
            digest = ((digest ^ tag) * 1'099'511'628'211ULL ^ bits) * 1'099'511'628'211ULL;
        }
    }
    return digest;
}

std::int64_t elapsed(Clock::time_point from, Clock::time_point to) noexcept {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(to - from).count();
}

void measure(const std::filesystem::path& path, std::size_t rows, std::string_view action) {
    const auto selected = describe(action);
    check_execution_route(selected);
    const auto opening = Clock::now();
    const auto database = take(Database::open(path, kOptions));
    const auto opened = Clock::now();
    const auto opening_rss = take(platform::benchmark_resident_memory());
    auto executed = opened;
    auto completed = opened;
    const auto start = Clock::now();
    const auto ordered = [&]() {
        if (!selected.pages) {
            auto result = take(database.query(selected.sql, std::span<const Value>{selected.bindings}));
            executed = Clock::now();
            completed = executed;
            return result;
        }
        auto pages = take(database.query_pages(selected.sql, std::span<const Value>{selected.bindings}));
        executed = Clock::now();
        QueryResult result;
        result.columns.assign(pages.columns().begin(), pages.columns().end());
        while (auto page = take(pages.next())) {
            result.rows.insert(result.rows.end(), std::make_move_iterator(page->begin()),
                               std::make_move_iterator(page->end()));
        }
        completed = Clock::now();
        return result;
    }();
    const auto rss = take(platform::benchmark_resident_memory());
    const auto digest = verify(ordered, selected, rows);
    std::cout << "{\"open_ns\":" << elapsed(opening, opened) << ",\"execute_ns\":" << elapsed(start, executed)
              << ",\"drain_ns\":" << elapsed(executed, completed)
              << ",\"query_ns\":" << elapsed(start, completed)
              << ",\"open_rss_bytes\":" << opening_rss.current_bytes
              << ",\"end_rss_bytes\":" << rss.current_bytes << ",\"peak_rss_bytes\":" << rss.peak_bytes
              << ",\"qualified\":" << (platform::has_qualified_comparison_work() ? "true" : "false")
              << ",\"matching_rows\":" << matched_rows(selected, rows)
              << ",\"result_rows\":" << ordered.rows.size() << ",\"exact_digest\":\"" << std::hex << digest
              << "\"}\n";
}

template <typename T> void rejects(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code && result.error().message == message,
            "unexpected checked diagnostic");
}

std::string shared_sort_work(std::size_t leaves) {
    std::string sql = "SELECT s.id AS x, s.score AS rankkey FROM sample AS s "
                      "CROSS JOIN (SELECT COUNT(*) AS hits FROM sample WHERE gate >= 0";
    for (std::size_t leaf = 1; leaf < leaves; ++leaf) {
        sql += " AND gate >= 0";
    }
    sql += ") AS cost ORDER BY rankkey DESC, x";
    return sql;
}

void exact_work_boundary(const Database& database, std::size_t rows) {
    const auto allowed = take(database.query(shared_sort_work(14) + " FETCH FIRST 16 ROWS ONLY"));
    require(allowed.columns == std::vector<std::string>{"x", "rankkey"} && allowed.rows.size() == kFetch,
            "small comparison charge rejected an admitted ordered window");
    std::vector<std::size_t> sorted(rows);
    for (std::size_t index = 0; index < rows; ++index) {
        sorted[index] = index;
    }
    std::ranges::sort(sorted, [](std::size_t left, std::size_t right) {
        return score(left) == score(right) ? left < right : score(left) > score(right);
    });
    for (std::size_t index = 0; index < allowed.rows.size(); ++index) {
        const auto ordinal = sorted[index];
        require(allowed.rows[index].values ==
                    std::vector<Value>{Value{static_cast<std::int64_t>(ordinal)}, Value{score(ordinal)}},
                "admitted comparison boundary emitted an unexpected row");
    }
    const auto constrained = shared_sort_work(17);
    rejects(database.query_pages(constrained + " FETCH FIRST 16 ROWS ONLY"), ErrorCode::limit,
            "statement exceeds 10 million execution steps");
    const auto skipped = take(database.query(constrained + " OFFSET 100000 ROWS FETCH NEXT 16 ROWS ONLY"));
    require(skipped.columns == allowed.columns && skipped.rows.empty(),
            "exhausted sort did not skip its comparison charge");
}

void controls(const std::filesystem::path& path, std::size_t rows) {
    const auto database = take(Database::open(path, kOptions));
    const std::string prefix = "SELECT ident AS x" + std::string(kAliasFrom);
    rejects(database.query_pages(prefix + " ORDER BY hidden FETCH FIRST 0 ROWS ONLY"),
            ErrorCode::invalid_argument, "ORDER BY key is not a projected column name or alias: hidden");
    const std::array<Value, 1> parameters{static_cast<std::int64_t>(rows - 1)};
    const std::string projected = "SELECT ident AS x, 1 / (ident - ?) AS invalid";
    rejects(
        database.query(projected + std::string(kAliasFrom) + " ORDER BY x FETCH FIRST ROW ONLY", parameters),
        ErrorCode::invalid_argument, "invalid BIGINT division");
    auto exhausted = describe("exhausted");
    const auto result = take(database.query(exhausted.sql, std::span<const Value>{exhausted.bindings}));
    static_cast<void>(verify(result, exhausted, rows));
    if (rows == 100'000) {
        exact_work_boundary(database, rows);
    }
    std::cout
        << "{\"bind_error\":true,\"late_projection_error\":true,\"exhausted_offset\":true,\"work_limit\":"
        << (rows == 100'000 ? "true" : "false") << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc >= 4, "usage: order_probe seed|controls|measure FILE ROWS [ACTION]");
    const std::string_view mode = argv[1];
    const std::filesystem::path path = argv[2];
    const auto rows = parse_rows(argv[3]);
    if (mode == "seed") {
        require(argc == 4, "seed accepts file and rows");
        seed(path, rows);
    } else {
        require(std::filesystem::is_regular_file(path), "expected an existing fixture");
        if (mode == "controls") {
            require(argc == 4, "controls accepts file and rows");
            controls(path, rows);
        } else {
            require(mode == "measure" && argc == 5, "unexpected probe operation");
            measure(path, rows, argv[4]);
        }
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
