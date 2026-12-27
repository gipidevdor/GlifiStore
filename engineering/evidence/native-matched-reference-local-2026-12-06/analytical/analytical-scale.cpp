// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"
#include "reference_scale_sql.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <duckdb.h>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {
using glifistore::Database;
using glifistore::DatabaseOptions;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Row;
using glifistore::Value;
using glifistore::bench::Reference;
using Clock = std::chrono::steady_clock;

constexpr std::int64_t kBatchRows = 128;
constexpr std::int64_t kColumns = 3;
constexpr std::int64_t kMaxRows = 1'000'000;
constexpr std::size_t kGroups = 8;
constexpr std::size_t kWarmRuns = 7;

static_assert(Clock::is_steady);
static_assert(kMaxRows == glifistore::detail::kMaxRows);
static_assert(10 * kMaxRows * kColumns == glifistore::detail::kMaxCells);

enum class Workload { count, filtered_count, filtered_sum, grouped_count };

struct Query {
    Workload workload;
    std::string_view name;
    std::string_view projection;
    std::string_view tail;
};

constexpr std::array kQueries{
    Query{Workload::count, "count", "COUNT(*) AS n", ""},
    Query{Workload::filtered_count, "filtered_count", "COUNT(*) AS n", " WHERE value >= 17"},
    Query{Workload::filtered_sum, "filtered_sum", "SUM(value) AS total", " WHERE value >= 17"},
    Query{Workload::grouped_count, "grouped_count", "grp, COUNT(*) AS n", " GROUP BY grp ORDER BY grp"},
};

struct Shape {
    std::string_view engine;
    std::int64_t tables;
    std::int64_t rows_per_table;
};

struct Table {
    std::string name;
    std::int64_t first;
    std::int64_t count;
};

void require(bool condition, std::string_view diagnostic) {
    if (!condition) {
        throw std::runtime_error(std::string(diagnostic));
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

std::int64_t number(std::string_view text) {
    std::int64_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size(), "invalid dimension");
    return value;
}

Shape parse(int argc, char** argv) {
    require(argc == 4, "usage: analytical-scale ENGINE TABLES ROWS_PER_TABLE");
    const Shape shape{argv[1], number(argv[2]), number(argv[3])};
    require(shape.engine == "delta" || shape.engine == "consolidated" || shape.engine == "reference" ||
                shape.engine == "columnar",
            "unknown analytical engine");
    require(shape.rows_per_table >= 1'000 && shape.rows_per_table <= kMaxRows,
            "rows per table outside probe bounds");
    require(shape.tables == 1 || shape.tables == 10 ||
                (shape.tables == 20 && shape.rows_per_table == 500'000),
            "unsupported table layout");
    return shape;
}

std::int64_t elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

std::int64_t value_of(std::int64_t id) {
    return id % 997 - 498;
}

std::int64_t group_of(std::int64_t id) {
    return id % static_cast<std::int64_t>(kGroups);
}

std::string insert_sql(const Table& table, std::int64_t rows) {
    std::string sql = "INSERT INTO " + table.name + " VALUES ";
    for (std::int64_t i = 0; i < rows; ++i) {
        if (i != 0) {
            sql += ',';
        }
        sql += "(?,?,?)";
    }
    return sql;
}

/// Generate and bind the same SQL batches for the native and row reference loaders.
template <typename Execute> void load_sql(const Table& table, const Execute& exec) {
    const auto full_sql = insert_sql(table, kBatchRows);
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(kBatchRows * kColumns));
    for (std::int64_t offset = 0; offset < table.count;) {
        const auto count = std::min(kBatchRows, table.count - offset);
        values.clear();
        for (auto id = table.first + offset; id < table.first + offset + count; ++id) {
            values.emplace_back(id);
            values.emplace_back(value_of(id));
            values.emplace_back(group_of(id));
        }
        if (count == kBatchRows) {
            exec(full_sql, values);
        } else {
            exec(insert_sql(table, count), values);
        }
        offset += count;
    }
}

class Native {
  public:
    Native() : database_(take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}))) {}

    void create(std::string_view ddl) {
        take(database_.execute(ddl));
    }

    void load(const Table& table) {
        auto transaction = take(database_.begin_transaction());
        load_sql(table, [&](std::string_view sql, std::span<const Value> args) {
            take(transaction.execute(sql, args));
        });
        take(transaction.commit());
    }

    void consolidate() {
        take(database_.consolidate());
    }

    QueryResult query(std::string_view sql) {
        return take(database_.query(sql));
    }

  private:
    Database database_;
};

class RowReference {
  public:
    RowReference() : database_(take(Reference::open(":memory:", false))) {}

    void create(std::string_view ddl) {
        take(database_.execute(ddl));
    }

    void load(const Table& table) {
        take(database_.execute("BEGIN"));
        load_sql(table, [&](std::string_view sql, std::span<const Value> args) {
            take(database_.execute(sql, args));
        });
        take(database_.execute("COMMIT"));
    }

    QueryResult query(std::string_view sql) {
        return take(database_.query(sql));
    }

  private:
    Reference database_;
};

void duck_check(duckdb_state state, std::string_view context, const char* message = nullptr) {
    if (state != DuckDBSuccess) {
        if (message != nullptr) {
            throw std::runtime_error(std::string(context) + ": " + message);
        }
        throw std::runtime_error(std::string(context));
    }
}

class ColumnarReference {
    struct Config {
        duckdb_config value{};

        ~Config() {
            duckdb_destroy_config(&value);
        }
    };

    struct QueryOutput {
        duckdb_result value{};

        ~QueryOutput() {
            duckdb_destroy_result(&value);
        }
    };

    struct Chunk {
        duckdb_data_chunk value{};

        ~Chunk() {
            duckdb_destroy_data_chunk(&value);
        }
    };

    struct Appender {
        duckdb_appender value{};

        ~Appender() {
            if (value) {
                duckdb_appender_destroy(&value);
            }
        }

        void check(duckdb_state state) const {
            if (state != DuckDBSuccess) {
                duck_check(state, "columnar append", duckdb_appender_error(value));
            }
        }
    };

    struct Free {
        void operator()(char* data) const {
            duckdb_free(data);
        }
    };

  public:
    ColumnarReference() = default;
    ColumnarReference(const ColumnarReference&) = delete;
    ColumnarReference& operator=(const ColumnarReference&) = delete;

    ~ColumnarReference() {
        if (connection_) {
            duckdb_disconnect(&connection_);
        }
        if (database_) {
            duckdb_close(&database_);
        }
    }

    void open() {
        Config config;
        duck_check(duckdb_create_config(&config.value), "columnar config");
        duck_check(duckdb_set_config(config.value, "threads", "1"), "columnar threads");
        char* message = nullptr;
        const auto opened = duckdb_open_ext(nullptr, &database_, config.value, &message);
        const std::unique_ptr<char, Free> diagnostic(message);
        duck_check(opened, "columnar open", diagnostic.get());
        duck_check(duckdb_connect(database_, &connection_), "columnar connect");
    }

    void create(std::string_view ddl) {
        execute(std::string(ddl));
    }

    void load(const Table& table) {
        execute("BEGIN");
        {
            Appender appender;
            duck_check(duckdb_appender_create(connection_, nullptr, table.name.c_str(), &appender.value),
                       "columnar appender");
            for (auto id = table.first; id < table.first + table.count; ++id) {
                appender.check(duckdb_append_int64(appender.value, id));
                appender.check(duckdb_append_int64(appender.value, value_of(id)));
                appender.check(duckdb_append_int64(appender.value, group_of(id)));
                appender.check(duckdb_appender_end_row(appender.value));
            }
            appender.check(duckdb_appender_flush(appender.value));
        }
        execute("COMMIT");
    }

    QueryResult query(const std::string& sql) {
        QueryOutput output;
        const auto status = duckdb_query(connection_, sql.c_str(), &output.value);
        if (status != DuckDBSuccess) {
            duck_check(status, "columnar query", duckdb_result_error(&output.value));
        }
        QueryResult result;
        const auto width = duckdb_column_count(&output.value);
        require(width == 1 || width == 2, "unexpected columnar result width");
        std::array<duckdb_type, 2> types{};
        for (idx_t column = 0; column < width; ++column) {
            const auto* name = duckdb_column_name(&output.value, column);
            require(name != nullptr, "missing columnar result label");
            result.columns.emplace_back(name);
            types[column] = duckdb_column_type(&output.value, column);
            require(types[column] == DUCKDB_TYPE_BIGINT || types[column] == DUCKDB_TYPE_HUGEINT,
                    "unexpected columnar result type");
        }
        for (;;) {
            Chunk chunk{duckdb_fetch_chunk(output.value)};
            if (!chunk.value) {
                break;
            }
            const auto count = duckdb_data_chunk_get_size(chunk.value);
            require(count <= kGroups && result.rows.size() + count <= kGroups,
                    "too many columnar result rows");
            std::array<duckdb_vector, 2> vectors{};
            for (idx_t column = 0; column < width; ++column) {
                vectors[column] = duckdb_data_chunk_get_vector(chunk.value, column);
            }
            for (idx_t index = 0; index < count; ++index) {
                Row row;
                row.values.reserve(width);
                for (idx_t column = 0; column < width; ++column) {
                    const auto vector = vectors[column];
                    auto* mask = duckdb_vector_get_validity(vector);
                    require(mask == nullptr || duckdb_validity_row_is_valid(mask, index),
                            "unexpected columnar NULL");
                    const auto* values = duckdb_vector_get_data(vector);
                    if (types[column] == DUCKDB_TYPE_HUGEINT) {
                        const auto value = static_cast<const duckdb_hugeint*>(values)[index];
                        require(value.upper == 0 && std::in_range<std::int64_t>(value.lower),
                                "columnar sum exceeds the admitted result");
                        row.values.emplace_back(static_cast<std::int64_t>(value.lower));
                    } else {
                        row.values.emplace_back(static_cast<const std::int64_t*>(values)[index]);
                    }
                }
                result.rows.push_back(std::move(row));
            }
        }
        return result;
    }

  private:
    void execute(const std::string& sql) {
        QueryOutput output;
        const auto status = duckdb_query(connection_, sql.c_str(), &output.value);
        if (status != DuckDBSuccess) {
            duck_check(status, "columnar execute", duckdb_result_error(&output.value));
        }
    }

    duckdb_database database_{};
    duckdb_connection connection_{};
};

using Totals = std::array<std::int64_t, kGroups>;

struct Selected {
    std::int64_t count;
    std::int64_t sum;
};

/// Derive selected counts and sums from complete 997-row cycles and the remaining prefix.
Selected selected_through(std::int64_t id) {
    constexpr std::int64_t period = 997;
    constexpr std::int64_t start_residue = 515;
    constexpr std::int64_t cycle_count = period - start_residue;
    constexpr std::int64_t cycle_sum = cycle_count * (17 + 498) / 2;
    const auto cycles = id / period;
    const auto remainder = id % period;
    const auto count = std::max<std::int64_t>(0, remainder + 1 - start_residue);
    const auto sum = count * (17 + remainder - 498) / 2;
    return {cycles * cycle_count + count, cycles * cycle_sum + sum};
}

Totals expected(const Table& table, Workload workload) {
    Totals result{};
    const auto left = table.first - 1;
    const auto right = left + table.count;
    switch (workload) {
    case Workload::count:
        result.front() = table.count;
        break;
    case Workload::filtered_count:
        result.front() = selected_through(right).count - selected_through(left).count;
        break;
    case Workload::filtered_sum:
        result.front() = selected_through(right).sum - selected_through(left).sum;
        break;
    case Workload::grouped_count:
        for (std::size_t group = 0; group < kGroups; ++group) {
            const auto period = static_cast<std::int64_t>(kGroups);
            const auto shift = group == 0 ? 0 : period - static_cast<std::int64_t>(group);
            result[group] = (right + shift) / period - (left + shift) / period;
        }
        break;
    }
    return result;
}

std::int64_t cell(const Row& row, std::size_t at) {
    const auto* integer = std::get_if<std::int64_t>(&row.values.at(at));
    require(integer != nullptr, "analytical result has a non-integer cell");
    return *integer;
}

Totals materialized(const QueryResult& result, Workload workload) {
    Totals totals{};
    if (workload == Workload::grouped_count) {
        require(result.rows.size() == kGroups && result.columns.size() == 2 && result.columns[0] == "grp" &&
                    result.columns[1] == "n",
                "unexpected analytical grouping result shape");
        for (std::size_t group = 0; group < kGroups; ++group) {
            const auto& row = result.rows[group];
            require(row.values.size() == 2 && cell(row, 0) == static_cast<std::int64_t>(group),
                    "unexpected analytical group key");
            totals[group] = cell(row, 1);
        }
    } else {
        const auto label = workload == Workload::filtered_sum ? "total" : "n";
        require(result.columns.size() == 1 && result.columns.front() == label && result.rows.size() == 1 &&
                    result.rows.front().values.size() == 1,
                "unexpected analytical scalar result shape");
        totals.front() = cell(result.rows.front(), 0);
    }
    return totals;
}

void add(Totals& total, const Totals& part) {
    for (std::size_t i = 0; i < total.size(); ++i) {
        // Admitted results have at most 10M rows and nonnegative sums of values no larger than 498.
        require(part[i] >= 0 && part[i] <= 498 * kMaxRows, "analytical part exceeds the fixture bound");
        total[i] += part[i];
    }
}

struct Sample {
    std::array<std::int64_t, kWarmRuns + 1> ns{};
    Totals totals{};
    std::uint64_t digest = 0;
};

template <typename Engine> Sample measure(Engine& owner, std::span<const Table> tables, const Query& query) {
    std::vector<std::string> statements;
    std::vector<Totals> oracle;
    Totals expected_total{};
    for (const auto& table : tables) {
        statements.emplace_back("SELECT " + std::string(query.projection) + " FROM " + table.name +
                                std::string(query.tail));
        oracle.push_back(expected(table, query.workload));
        add(expected_total, oracle.back());
    }
    Sample sample;
    for (auto& ns : sample.ns) {
        std::vector<Totals> parts;
        Totals merged{};
        const auto start = Clock::now();
        parts.reserve(tables.size());
        for (const auto& sql : statements) {
            const auto part = materialized(owner.query(sql), query.workload);
            add(merged, part);
            parts.push_back(part);
        }
        ns = elapsed(start);
        require(parts == oracle && merged == expected_total, "analytical exact result check failed");
        sample.totals = merged;
    }
    sample.digest = 14695981039346656037ULL;
    for (const auto& part : oracle) {
        for (const auto value : part) {
            sample.digest = (sample.digest ^ static_cast<std::uint64_t>(value)) * 1099511628211ULL;
        }
    }
    return sample;
}

template <typename Engine> void benchmark(Engine& owner, const Shape& shape, std::string_view version) {
    std::vector<Table> tables;
    for (std::int64_t index = 0; index < shape.tables; ++index) {
        tables.push_back(
            {"bench_" + std::to_string(index), index * shape.rows_per_table + 1, shape.rows_per_table});
    }
    const auto started = Clock::now();
    for (const auto& table : tables) {
        owner.create("CREATE TABLE " + table.name +
                     "(id BIGINT NOT NULL, value BIGINT NOT NULL, grp BIGINT NOT NULL)");
        owner.load(table);
    }
    const auto load_ns = elapsed(started);
    std::int64_t consolidation_ns = 0;
    if constexpr (requires { owner.consolidate(); }) {
        if (shape.engine == "consolidated") {
            const auto consolidation = Clock::now();
            owner.consolidate();
            consolidation_ns = elapsed(consolidation);
        }
    }

    std::array<Sample, kQueries.size()> measured{};
    for (std::size_t index = 0; index < kQueries.size(); ++index) {
        measured[index] = measure(owner, tables, kQueries[index]);
    }
    const auto memory = take(glifistore::platform::benchmark_resident_memory());
    std::cout << "{\"engine\":\"" << shape.engine << "\",\"version\":\"" << version
              << "\",\"tables\":" << shape.tables << ",\"rows_per_table\":" << shape.rows_per_table
              << ",\"rows\":" << shape.rows_per_table * shape.tables
              << ",\"workers\":1,\"load_ns\":" << load_ns << ",\"consolidation_ns\":" << consolidation_ns
              << ",\"peak_rss_bytes\":" << memory.peak_bytes << ",\"queries\":{";
    for (std::size_t index = 0; index < kQueries.size(); ++index) {
        if (index != 0) {
            std::cout << ',';
        }
        const auto& sample = measured[index];
        std::cout << '"' << kQueries[index].name << "\":{\"first_ns\":" << sample.ns.front()
                  << ",\"digest\":\"" << std::hex << sample.digest << std::dec << "\",\"warm_samples_ns\":[";
        for (std::size_t run = 1; run < sample.ns.size(); ++run) {
            if (run != 1) {
                std::cout << ',';
            }
            std::cout << sample.ns[run];
        }
        std::cout << "],\"values\":[";
        const auto width = kQueries[index].workload == Workload::grouped_count ? kGroups : 1;
        for (std::size_t i = 0; i < width; ++i) {
            if (i != 0) {
                std::cout << ',';
            }
            std::cout << sample.totals[i];
        }
        std::cout << "]}";
    }
    std::cout << "}}\n";
}
} // namespace

int main(int argc, char** argv) try {
    const auto shape = parse(argc, argv);
    if (shape.engine == "reference") {
        RowReference owner;
        benchmark(owner, shape, Reference::version());
    } else if (shape.engine == "columnar") {
        ColumnarReference owner;
        owner.open();
        benchmark(owner, shape, duckdb_library_version());
    } else {
        Native owner;
        benchmark(owner, shape, GLIFISTORE_SQLCMP_REVISION);
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << "analytical-scale: " << failure.what() << '\n';
    return 1;
}
