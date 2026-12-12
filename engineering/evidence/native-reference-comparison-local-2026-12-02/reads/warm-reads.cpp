// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#define main stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include <stdexcept>
#include <thread>

namespace {

constexpr std::int64_t kWindow = 16;
constexpr std::size_t kPointIterations = 2'048;
constexpr std::size_t kRangeIterations = 256;
constexpr std::size_t kCountIterations = 32;
constexpr std::size_t kTopIterations = 16;
constexpr std::string_view kCreateScan = "CREATE TABLE scan (id BIGINT NOT NULL, value BIGINT NOT NULL)";

struct QueryInput {
    std::vector<Value> parameters;
    std::vector<glifistore::Row> rows;
};

struct ReadCase {
    std::string_view name;
    std::string_view glifi_query;
    std::string_view reference_query;
    std::vector<std::string> labels;
    std::size_t iterations;
    std::vector<QueryInput> inputs;
};

template <typename T> T checked(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void checked(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

std::int64_t value_for(std::int64_t key) noexcept {
    return key % 997 - 498;
}

std::array<ReadCase, 5> cases(std::int64_t rows) {
    constexpr std::string_view point = "SELECT value AS v FROM samples WHERE id = ?";
    constexpr std::string_view count = "SELECT COUNT(value) AS n FROM scan WHERE value < ?";
    std::array<ReadCase, 5> result{
        ReadCase{"point_hit", point, point, {"v"}, kPointIterations, {}},
        ReadCase{"point_miss", point, point, {"v"}, kPointIterations, {}},
        ReadCase{"ordered_range_16",
                 "SELECT id AS id, value AS v FROM samples WHERE id >= ? ORDER "
                 "BY id FETCH FIRST 16 ROWS ONLY",
                 "SELECT id AS id, value AS v FROM samples WHERE id >= ? ORDER "
                 "BY id LIMIT 16",
                 {"id", "v"},
                 kRangeIterations,
                 {}},
        ReadCase{"filtered_count", count, count, {"n"}, kCountIterations, {}},
        ReadCase{"unordered_top_16",
                 "SELECT id AS id, value AS v FROM scan ORDER BY v DESC, id "
                 "FETCH FIRST 16 ROWS ONLY",
                 "SELECT id AS id, value AS v FROM scan ORDER BY v DESC, id "
                 "LIMIT 16",
                 {"id", "v"},
                 kTopIterations,
                 {}},
    };
    for (std::int64_t index = 0; index < 16; ++index) {
        const auto key = 1 + (index * 9'973 + 101) % rows;
        result[0].inputs.push_back(QueryInput{{Value{key}}, {glifistore::Row{{Value{value_for(key)}}}}});
        result[1].inputs.push_back(QueryInput{{Value{rows + key}}, {}});
        const auto range_start = 1 + (index * 7'777 + 89) % (rows - kWindow + 1);
        auto& range = result[2].inputs.emplace_back(QueryInput{{Value{range_start}}, {}});
        for (auto id = range_start; id < range_start + kWindow; ++id) {
            range.rows.push_back(glifistore::Row{{Value{id}, Value{value_for(id)}}});
        }
        const auto bound = -350 + index * 43;
        std::int64_t found = 0;
        for (std::int64_t id = 1; id <= rows; ++id) {
            found += value_for(id) < bound ? 1 : 0;
        }
        result[3].inputs.push_back(QueryInput{{Value{bound}}, {glifistore::Row{{Value{found}}}}});
    }
    auto& top = result[4].inputs.emplace_back();
    for (std::int64_t value = 498; value >= -498 && top.rows.size() < static_cast<std::size_t>(kWindow);
         --value) {
        const auto first_key = value == -498 ? 997 : value + 498;
        for (auto id = first_key; id <= rows && top.rows.size() < static_cast<std::size_t>(kWindow);
             id += 997) {
            top.rows.push_back(glifistore::Row{{Value{id}, Value{value}}});
        }
    }
    return result;
}

QueryResult read_reference(sqlite3* database, sqlite3_stmt* statement, std::span<const Value> parameters) {
    require(std::cmp_equal(sqlite3_bind_parameter_count(statement), parameters.size()),
            "reference parameter count mismatch");
    for (std::size_t index = 0; index < parameters.size(); ++index) {
        require(sqlite3_bind_int64(statement, static_cast<int>(index + 1),
                                   std::get<std::int64_t>(parameters[index])) == SQLITE_OK,
                "reference parameter bind failed");
    }
    QueryResult result;
    const auto columns = sqlite3_column_count(statement);
    for (int column = 0; column < columns; ++column) {
        const auto* label = sqlite3_column_name(statement, column);
        require(label != nullptr, "reference result missing a label");
        result.columns.emplace_back(label);
    }
    auto status = sqlite3_step(statement);
    while (status == SQLITE_ROW) {
        auto& row = result.rows.emplace_back();
        row.values.reserve(static_cast<std::size_t>(columns));
        for (int column = 0; column < columns; ++column) {
            require(sqlite3_column_type(statement, column) == SQLITE_INTEGER,
                    "reference read returned noninteger value");
            row.values.emplace_back(static_cast<std::int64_t>(sqlite3_column_int64(statement, column)));
        }
        status = sqlite3_step(statement);
    }
    if (status != SQLITE_DONE) {
        throw std::runtime_error(sqlite_error(database, "reference read").message);
    }
    return result;
}

std::uint64_t check_read(const QueryResult& result, const ReadCase& test, const QueryInput& input,
                         std::uint64_t state) {
    require(result.columns == test.labels && result.rows.size() == input.rows.size() &&
                result.affected_rows == 0,
            test.name);
    state = (state ^ result.rows.size()) * 1'099'511'628'211ULL;
    for (std::size_t index = 0; index < result.rows.size(); ++index) {
        const auto& cells = result.rows[index].values;
        require(cells == input.rows[index].values, test.name);
        for (const auto& cell : cells) {
            state = (state ^ static_cast<std::uint64_t>(std::get<std::int64_t>(cell))) * 1'099'511'628'211ULL;
        }
    }
    return state;
}

template <typename Query>
    requires std::invocable<Query&, const QueryInput&>
void measure(const ReadCase& test, std::string_view backend, std::size_t participants, const Query& query) {
    for (const auto& input : test.inputs) {
        static_cast<void>(check_read(query(input), test, input, 0));
    }
    std::int64_t total = 0;
    std::uint64_t state = 0xcbf2'9ce4'8422'2325ULL;
    for (std::size_t index = 0; index < test.iterations; ++index) {
        const auto& input = test.inputs[index % test.inputs.size()];
        const auto start = Clock::now();
        auto result = query(input);
        total += elapsed(start);
        state = check_read(result, test, input, state);
    }
    std::cout << backend << ',' << participants << ',' << test.name << ',' << test.iterations << ',' << total
              << ',' << state << '\n';
}

void use_scan_batches(std::span<Batch> inputs) {
    for (auto& batch : inputs) {
        batch.sql.replace(sizeof("INSERT INTO ") - 1, sizeof("samples") - 1, "scan");
    }
}

void run_native_reads(const std::filesystem::path& path, std::size_t rows, bool automatic) {
    auto db = checked(Database::open(path, glifistore::DatabaseOptions{automatic ? 0U : 1U}));
    auto inputs = batches(rows);
    static_cast<void>(checked(db.execute(kCreatePoint)));
    checked(insert_glifistore(db, inputs));
    use_scan_batches(inputs);
    static_cast<void>(checked(db.execute(kCreateScan)));
    checked(insert_glifistore(db, inputs));
    const auto participants =
        automatic ? std::clamp<std::size_t>(std::thread::hardware_concurrency(), 1, 8) : 1;
    for (const auto& test : cases(static_cast<std::int64_t>(rows))) {
        measure(test, automatic ? "glifistore_auto" : "glifistore", participants,
                [&](const QueryInput& input) {
                    return checked(db.query(test.glifi_query, std::span<const Value>{input.parameters}));
                });
    }
}

void run_reference_reads(const std::filesystem::path& path, std::size_t rows, Mode mode, bool reuse_first) {
    auto db = checked(open_sqlite(path));
    static_cast<void>(checked(configure_sqlite(db.get(), mode)));
    require(checked(pragma(db.get(), "PRAGMA threads=0")) == Value{std::int64_t{0}},
            "reference did not disable auxiliary query workers");
    auto inputs = batches(rows);
    checked(execute(db.get(), kCreatePoint));
    checked(insert_sqlite(db.get(), inputs, mode));
    use_scan_batches(inputs);
    checked(execute(db.get(), kCreateScan));
    checked(insert_sqlite(db.get(), inputs, mode));
    for (const auto& test : cases(static_cast<std::int64_t>(rows))) {
        const auto ordinary = [&] {
            measure(test, "sqlite", 1, [&](const QueryInput& input) {
                auto statement = checked(prepare(db.get(), test.reference_query));
                auto result = read_reference(db.get(), statement.get(), input.parameters);
                checked(finish(db.get(), statement));
                return result;
            });
        };
        const auto reuse = [&] {
            auto statement = checked(prepare(db.get(), test.reference_query));
            measure(test, "sqlite_reused", 1, [&](const QueryInput& input) {
                auto result = read_reference(db.get(), statement.get(), input.parameters);
                require(sqlite3_reset(statement.get()) == SQLITE_OK, "reference reset failed");
                return result;
            });
            checked(finish(db.get(), statement));
        };
        if (reuse_first) {
            reuse();
            ordinary();
        } else {
            ordinary();
            reuse();
        }
    }
    checked(close_sqlite(db));
}

} // namespace

int main(int argc, char** argv) try {
    require(argc >= 4 && argc <= 5, "usage: warm-reads BACKEND memory|file ROWS [DATA_PARENT]");
    const std::string_view backend(argv[1]);
    const bool reference = backend == "sqlite" || backend == "sqlite_reuse_first";
    const bool automatic = backend == "glifistore_auto";
    require(reference || automatic || backend == "glifistore", "unknown read benchmark backend");
    const std::string_view location(argv[2]);
    const auto rows = checked(number(argv[3]));
    require(rows == 1'000 || rows == 50'000 || rows == 100'000,
            "read benchmark row count outside admitted sizes");
    require((location == "memory" && argc == 4) || (location == "file" && argc == 5 && !automatic),
            "invalid read benchmark storage");
    std::unique_ptr<Scratch> scratch;
    std::filesystem::path path = ":memory:";
    if (location == "file") {
        scratch = checked(Scratch::create(argv[4]));
        path = scratch->directory() / (reference ? "reads.sqlite" : "reads.gsdb");
    }
    if (reference) {
        run_reference_reads(path, rows, location == "file" ? Mode::file : Mode::memory,
                            backend == "sqlite_reuse_first");
    } else {
        run_native_reads(path, rows, automatic);
    }
    if (scratch) {
        checked(scratch->cleanup());
    }
    return std::cout ? 0 : 1;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
