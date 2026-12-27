// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "core/state.hpp"
#include "execution/ordered_sort_work.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"
#include "platform/benchmark_resident_memory.hpp"
#include "reference_scale_sql.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <variant>
#include <vector>

namespace {

using namespace glifistore;
using bench::Reference;
using Clock = std::chrono::steady_clock;
constexpr DatabaseOptions kOptions{.max_workers = 1};
constexpr std::size_t kColumns = 30;
constexpr std::size_t kBatch = 32;
constexpr std::size_t kFetch = 16;
constexpr std::size_t kOffset = 13;
constexpr std::size_t kQueries = 3;
constexpr std::string_view kReferenceSql = "SELECT id AS x, score AS rankkey, payload AS val FROM sample "
                                           "ORDER BY rankkey DESC, x ASC LIMIT 16 OFFSET 13";

void require(bool accepted, std::string_view message) {
    if (!accepted) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void take(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

std::size_t row_count(std::string_view input) {
    std::size_t rows{};
    const auto parsed = std::from_chars(input.data(), input.data() + input.size(), rows);
    require(parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() && rows >= 256 &&
                rows <= 100'000,
            "fixture size must be in [256, 100000]");
    return rows;
}

std::int64_t cell(std::size_t id, std::size_t column) noexcept {
    if (column == 0) {
        return static_cast<std::int64_t>(id);
    }
    if (column == 1) {
        if (id % 8'193 == 0) {
            return std::numeric_limits<std::int64_t>::min();
        }
        if (id % 8'193 == 1) {
            return std::numeric_limits<std::int64_t>::max();
        }
        return static_cast<std::int64_t>((id * 73 + 19) % 521) - 260;
    }
    return static_cast<std::int64_t>((id * (column + 3) + column * 17) % 8'191) - 4'095;
}

std::string schema(bool reference) {
    std::string sql = "CREATE TABLE sample (id BIGINT NOT NULL, score BIGINT NOT NULL, "
                      "payload BIGINT NOT NULL";
    for (std::size_t column = 3; column < kColumns; ++column) {
        sql += ",v" + std::to_string(column) + " BIGINT NOT NULL";
    }
    sql += ')';
    if (!reference) {
        sql += " STORAGE COLUMN";
    }
    return sql;
}

std::string insert_sql(std::size_t rows) {
    std::string tuple = "(?";
    for (std::size_t column = 1; column < kColumns; ++column) {
        tuple += ",?";
    }
    tuple += ')';
    std::string sql = "INSERT INTO sample VALUES " + tuple;
    for (std::size_t row = 1; row < rows; ++row) {
        sql += ',' + tuple;
    }
    return sql;
}

std::string native_sql() {
    std::string sql = "SELECT ident AS x, sortkey AS rankkey, amount AS val "
                      "FROM sample AS s(ident, sortkey, amount";
    for (std::size_t column = 3; column < kColumns; ++column) {
        sql += ",lane" + std::to_string(column);
    }
    sql += ") ORDER BY rankkey DESC, x ASC OFFSET 13 ROWS FETCH NEXT 16 ROWS ONLY";
    return sql;
}

void verify_native_route(std::string_view sql) {
    const auto statement = take(glifistore::sql::parse(sql));
    const auto* select = std::get_if<glifistore::sql::Select>(&statement);
    require(platform::has_qualified_comparison_work() && select && !detail::supports_paged_select(*select) &&
                select->from && select->from->kind == glifistore::sql::TableReference::Kind::named &&
                select->from->column_aliases.size() == kColumns,
            "the named relation did not select the qualified general durable "
            "SORT route");
}

template <typename Insert>
    requires std::invocable<const Insert&, std::string_view, std::span<const Value>, std::size_t>
void fill(std::size_t rows, const Insert& insert) {
    const auto full = insert_sql(kBatch);
    std::vector<Value> values;
    values.reserve(kBatch * kColumns);
    for (std::size_t first = 0; first < rows;) {
        const auto count = std::min(kBatch, rows - first);
        values.clear();
        for (auto id = first; id < first + count; ++id) {
            for (std::size_t column = 0; column < kColumns; ++column) {
                values.emplace_back(cell(id, column));
            }
        }
        const auto tail = count == kBatch ? std::string{} : insert_sql(count);
        insert(tail.empty() ? std::string_view(full) : std::string_view(tail), values, count);
        first += count;
    }
}

void seed(const std::filesystem::path& path, std::size_t rows, std::string_view engine) {
    require(!std::filesystem::exists(path), "fixture path must be fresh");
    if (engine == "reference") {
        const auto owner = take(Reference::open(path.native(), true));
        take(owner.execute("BEGIN"));
        take(owner.execute(schema(true)));
        fill(rows, [&](std::string_view sql, std::span<const Value> args, std::size_t changes) {
            take(owner.execute(sql, args));
            require(std::cmp_equal(owner.changes(), changes), "reference insert count differs");
        });
        take(owner.execute("COMMIT"));
        take(owner.checkpoint());
        std::cout << "{\"consolidated_rows\":null,\"reference_version\":\"" << Reference::version()
                  << "\",\"reference_source_id\":\"" << Reference::source_id() << "\"}\n";
        return;
    }
    verify_native_route(native_sql());
    {
        const auto owner = take(Database::open(path, kOptions));
        auto transaction = take(owner.begin_transaction());
        static_cast<void>(take(transaction.execute(schema(false))));
        fill(rows, [&](std::string_view sql, std::span<const Value> args, std::size_t changes) {
            const auto outcome = take(transaction.execute(sql, args));
            require(outcome.affected_rows == changes, "native insert count differs");
        });
        take(transaction.commit());
        if (engine == "consolidated") {
            take(owner.consolidate());
        }
    }
    const auto file = take(storage::paged::File::open(path));
    const auto metadata = take(detail::read_paged_catalog_metadata(*file));
    const auto consolidated = engine == "consolidated" ? rows : 0;
    require(metadata.tables.size() == 1 && metadata.tables.front().name == "sample" &&
                metadata.tables.front().table.primary_index.is_null() &&
                metadata.tables.front().table.consolidated_rows == consolidated,
            "durable fixture layout or absence of index differs");
    std::cout << "{\"consolidated_rows\":" << consolidated << "}\n";
}

using Key = std::array<std::int64_t, 3>;
using Window = std::array<Key, kOffset + kFetch>;

/// Keep the smallest exact ordered prefix without using either engine's sort.
Window expected_window(std::size_t rows) {
    Window keys{};
    std::size_t size = 0;
    for (std::size_t id = 0; id < rows; ++id) {
        const Key key{cell(id, 0), cell(id, 1), cell(id, 2)};
        const auto before = [&key](const Key& old) {
            return key[1] > old[1] || (key[1] == old[1] && key[0] < old[0]);
        };
        auto position = size;
        while (position != 0 && before(keys[position - 1])) {
            --position;
        }
        if (position == keys.size()) {
            continue;
        }
        for (auto destination = std::min(size, keys.size() - 1); destination > position; --destination) {
            keys[destination] = keys[destination - 1];
        }
        keys[position] = key;
        size = std::min(size + 1, keys.size());
    }
    require(size == keys.size(), "independent window has an unexpected length");
    return keys;
}

void verify(const QueryResult& result, const Window& expected) {
    const std::array<std::string_view, 3> labels{"x", "rankkey", "val"};
    require(std::ranges::equal(result.columns, labels) && result.rows.size() == kFetch &&
                result.affected_rows == 0,
            "owning order result has unexpected metadata or length");
    for (std::size_t row = 0; row < kFetch; ++row) {
        const auto& want = expected[row + kOffset];
        const auto& got = result.rows[row].values;
        require(got.size() == want.size(), "ordered result width differs");
        for (std::size_t column = 0; column < want.size(); ++column) {
            const auto* integer = std::get_if<std::int64_t>(&got[column]);
            require(integer && *integer == want[column], "ordered result differs from the exact prefix");
        }
    }
}

std::int64_t ns(Clock::time_point start, Clock::time_point end) noexcept {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
}

std::int64_t cpu_us() {
    rusage usage{};
    require(getrusage(RUSAGE_SELF, &usage) == 0, "cannot read native process CPU usage");
    const auto micros = [](const timeval& time) {
        return static_cast<std::int64_t>(time.tv_sec) * 1'000'000 + time.tv_usec;
    };
    return micros(usage.ru_utime) + micros(usage.ru_stime);
}

template <typename Open>
    requires std::invocable<const Open&>
void measure(std::size_t rows, std::string_view sql, const Open& open) {
    const auto open_cpu = cpu_us();
    const auto start = Clock::now();
    const auto owner = take(open());
    const auto opened = Clock::now();
    const auto open_cpu_use = cpu_us() - open_cpu;
    const auto open_memory = take(platform::benchmark_resident_memory());
    const auto expected = expected_window(rows);
    std::cout << "{\"open_ns\":" << ns(start, opened) << ",\"open_cpu_us\":" << open_cpu_use
              << ",\"open_rss_bytes\":" << open_memory.current_bytes
              << ",\"open_peak_rss_bytes\":" << open_memory.peak_bytes << ",\"observations\":[";
    for (std::size_t query = 0; query < kQueries; ++query) {
        const auto start_cpu = cpu_us();
        const auto query_start = Clock::now();
        const auto result = take(owner.query(sql));
        const auto finished = Clock::now();
        const auto cpu = cpu_us() - start_cpu;
        const auto memory = take(platform::benchmark_resident_memory());
        verify(result, expected);
        if (query != 0) {
            std::cout << ',';
        }
        std::cout << "{\"query_ns\":" << ns(query_start, finished) << ",\"query_cpu_us\":" << cpu
                  << ",\"end_rss_bytes\":" << memory.current_bytes
                  << ",\"peak_rss_bytes\":" << memory.peak_bytes << ",\"exact_rows\":" << result.rows.size()
                  << '}';
    }
    std::cout << "]}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 5, "usage: order_probe seed|measure delta|consolidated|reference PATH ROWS");
    const std::string_view action = argv[1];
    const std::string_view engine = argv[2];
    const std::filesystem::path path = argv[3];
    const auto rows = row_count(argv[4]);
    require(engine == "delta" || engine == "consolidated" || engine == "reference", "unknown engine");
    if (action == "seed") {
        seed(path, rows, engine);
        return 0;
    }
    require(action == "measure" && std::filesystem::is_regular_file(path), "expected an existing fixture");
    if (engine == "reference") {
        measure(rows, kReferenceSql, [&] { return Reference::open(path.native(), true); });
    } else {
        const auto sql = native_sql();
        measure(rows, sql, [&] { return Database::open(path, kOptions); });
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
