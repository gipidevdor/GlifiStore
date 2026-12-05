// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#define main stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include <map>
#include <set>
#include <stdexcept>
#include <sys/resource.h>
#include <thread>

namespace {

constexpr std::int64_t kWindow = 16;
constexpr std::size_t kPointIterations = 2'048;
constexpr std::size_t kRangeIterations = 256;
constexpr std::size_t kCountIterations = 32;
constexpr std::size_t kTopIterations = 16;
constexpr std::size_t kAnalyticIterations = 4;
constexpr std::string_view kCreateScan = "CREATE TABLE scan (id BIGINT NOT NULL, value BIGINT NOT NULL)";

constexpr std::string_view kCreateDetail = "CREATE TABLE detail (id BIGINT NOT NULL, cohort BIGINT, amount "
                                           "BIGINT, label TEXT, posted TEXT NOT NULL)";
static_assert(9 * kMaximumRows <= glifistore::detail::kMaxCells);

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

struct DetailSeed {
    std::optional<std::int64_t> cohort;
    std::optional<std::int64_t> amount;
    std::optional<std::string_view> label;
    std::string posted;
};

/// Derive one fixture row without consulting either engine.
DetailSeed detail_for(std::int64_t id) {
    constexpr std::array<std::optional<std::string_view>, 8> labels{
        "prefix-needle-finish", "Prefix-other", "prefix-empty", "école", "αéβ", std::nullopt, "needle", "a_x",
    };
    auto posted = std::string{"2024-01-0"} + static_cast<char>('1' + id % 7);
    return {id % 11 == 0 ? std::nullopt : std::optional{id % 8},
            id % 6 == 0 ? std::nullopt : std::optional{id % 39 - 17},
            labels[static_cast<std::size_t>(id % 8)], std::move(posted)};
}

template <typename Scalar> Value optional_value(const std::optional<Scalar>& source) {
    return source ? Value{*source} : Value{};
}

Value optional_text(std::optional<std::string_view> text) {
    return text ? Value{std::string{*text}} : Value{};
}

/// Supply independent expectations for typed aggregate, grouped, distinct and owning-result workloads.
void append_analytic_cases(std::vector<ReadCase>& cases, std::int64_t rows) {
    constexpr auto aggregate =
        "SELECT COUNT(*) AS n, SUM(value) AS total, MIN(value) AS lo, MAX(value) AS hi FROM scan";
    constexpr auto group = "SELECT cohort AS bucket, COUNT(amount) AS known, SUM(amount) AS total "
                           "FROM detail GROUP BY cohort HAVING COUNT(*) >= ? ORDER BY bucket NULLS FIRST";
    constexpr auto distinct =
        "SELECT DISTINCT cohort AS bucket, label AS tag FROM detail WHERE amount IS NOT NULL "
        "ORDER BY bucket NULLS FIRST, tag NULLS FIRST";
    constexpr auto text_count = "SELECT COUNT(*) AS n FROM detail WHERE label = ?";
    constexpr auto like = "SELECT COUNT(*) AS n FROM detail WHERE label LIKE ?";
    constexpr auto date =
        "SELECT COUNT(*) AS n, SUM(amount) AS total FROM detail WHERE posted >= ? AND posted < ?";
    constexpr auto conditional = "SELECT id AS id, label AS label, "
                                 "CASE WHEN amount IS NULL THEN 'missing' "
                                 "WHEN cohort IN (1, 3, 5) THEN 'picked' ELSE 'other' END AS band "
                                 "FROM detail WHERE id >= ? AND id < ? ORDER BY id";
    constexpr auto retained = "SELECT id AS id, label AS label FROM detail WHERE id <= ? ORDER BY id";

    std::int64_t total = 0;
    auto lo = value_for(1);
    auto hi = lo;

    struct Aggregate {
        std::int64_t rows = 0;
        std::int64_t known = 0;
        std::int64_t total = 0;
    };

    std::map<std::optional<std::int64_t>, Aggregate> by_cohort;
    std::set<std::pair<std::optional<std::int64_t>, std::optional<std::string_view>>> unique_values;
    Aggregate date_range;
    std::int64_t ascii_matches = 0;
    std::int64_t unicode_matches = 0;
    std::int64_t equal_matches = 0;
    const auto cutoff = std::min(rows, std::int64_t{2'048});
    const auto conditional_start = rows / 2;
    QueryInput conditional_input{{Value{conditional_start}, Value{conditional_start + kWindow}}, {}};
    QueryInput retained_input{{Value{cutoff}}, {}};
    retained_input.rows.reserve(static_cast<std::size_t>(cutoff));
    for (std::int64_t id = 1; id <= rows; ++id) {
        const auto value = value_for(id);
        total += value;
        lo = std::min(lo, value);
        hi = std::max(hi, value);
        const auto detail = detail_for(id);
        auto& current = by_cohort[detail.cohort];
        ++current.rows;
        if (detail.amount) {
            ++current.known;
            current.total += *detail.amount;
            unique_values.emplace(detail.cohort, detail.label);
        }
        const auto day = id % 7 + 1;
        if (day >= 2 && day < 5) {
            ++date_range.rows;
            if (detail.amount) {
                ++date_range.known;
                date_range.total += *detail.amount;
            }
        }
        const auto label_index = id % 8;
        ascii_matches += label_index == 0 || label_index == 2;
        unicode_matches += label_index == 4;
        equal_matches += label_index == 0;
        if (id >= conditional_start && id < conditional_start + kWindow) {
            const bool picked = detail.cohort == 1 || detail.cohort == 3 || detail.cohort == 5;
            const auto band = !detail.amount ? "missing" : picked ? "picked" : "other";
            conditional_input.rows.push_back(
                {{Value{id}, optional_text(detail.label), Value{std::string{band}}}});
        }
        if (id <= cutoff) {
            retained_input.rows.push_back({{Value{id}, optional_text(detail.label)}});
        }
    }

    QueryInput group_input{{Value{rows / 10}}, {}};
    for (const auto& [cohort, sums] : by_cohort) {
        if (sums.rows >= rows / 10) {
            group_input.rows.push_back(
                {{optional_value(cohort), Value{sums.known}, sums.known != 0 ? Value{sums.total} : Value{}}});
        }
    }
    QueryInput distinct_input;
    for (const auto& [cohort, label] : unique_values) {
        distinct_input.rows.push_back({{optional_value(cohort), optional_text(label)}});
    }
    const auto add = [&](std::string_view name, std::string_view sql, std::vector<std::string> labels,
                         QueryInput input) {
        cases.push_back(ReadCase{name, sql, sql, std::move(labels), kAnalyticIterations, {std::move(input)}});
    };
    add("count_sum_min_max", aggregate, {"n", "total", "lo", "hi"},
        {{}, {{{Value{rows}, Value{total}, Value{lo}, Value{hi}}}}});
    add("group_having", group, {"bucket", "known", "total"}, std::move(group_input));
    add("distinct", distinct, {"bucket", "tag"}, std::move(distinct_input));
    add("text_equality_count", text_count, {"n"},
        {{Value{std::string{"prefix-needle-finish"}}}, {{{Value{equal_matches}}}}});
    add("ascii_like", like, {"n"}, {{Value{std::string{"prefix-%"}}}, {{{Value{ascii_matches}}}}});
    add("unicode_like", like, {"n"}, {{Value{std::string{"_é%"}}}, {{{Value{unicode_matches}}}}});
    add("calendar_text_range", date, {"n", "total"},
        {{Value{std::string{"2024-01-02"}}, Value{std::string{"2024-01-05"}}},
         {{{Value{date_range.rows}, date_range.known != 0 ? Value{date_range.total} : Value{}}}}});
    add("conditional_rows_16", conditional, {"id", "label", "band"}, std::move(conditional_input));
    add("owning_text_rows", retained, {"id", "label"}, std::move(retained_input));
}

template <typename Insert>
    requires std::invocable<Insert&, const Batch&>
void detail_batches(std::size_t rows, Insert insert) {
    for (std::size_t first = 0; first < rows; first += kBatchRows) {
        const auto count = std::min(kBatchRows, rows - first);
        Batch batch{"INSERT INTO detail VALUES", {}, count};
        batch.parameters.reserve(5 * count);
        for (std::size_t offset = 0; offset < count; ++offset) {
            const auto id = static_cast<std::int64_t>(first + offset + 1);
            const auto detail = detail_for(id);
            batch.sql.append(offset == 0 ? " (?, ?, ?, ?, ?)" : ", (?, ?, ?, ?, ?)");
            batch.parameters.emplace_back(id);
            batch.parameters.push_back(optional_value(detail.cohort));
            batch.parameters.push_back(optional_value(detail.amount));
            batch.parameters.push_back(optional_text(detail.label));
            batch.parameters.emplace_back(detail.posted);
        }
        insert(batch);
    }
}

std::vector<ReadCase> cases(std::int64_t rows) {
    constexpr std::string_view point = "SELECT value AS v FROM samples WHERE id = ?";
    constexpr std::string_view count = "SELECT COUNT(value) AS n FROM scan WHERE value < ?";
    std::vector<ReadCase> result{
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
    append_analytic_cases(result, rows);
    return result;
}

void bind_reference(sqlite3* database, sqlite3_stmt* statement, std::span<const Value> parameters) {
    require(std::cmp_equal(sqlite3_bind_parameter_count(statement), parameters.size()),
            "reference parameter count mismatch");
    for (std::size_t index = 0; index < parameters.size(); ++index) {
        const int slot = static_cast<int>(index + 1);
        const auto& value = parameters[index];
        int status = SQLITE_MISMATCH;
        if (const auto* integer = std::get_if<std::int64_t>(&value)) {
            status = sqlite3_bind_int64(statement, slot, *integer);
        } else if (const auto* text = std::get_if<std::string>(&value)) {
            status = sqlite3_bind_text64(statement, slot, text->data(), text->size(), SQLITE_TRANSIENT,
                                         SQLITE_UTF8);
        } else if (std::holds_alternative<std::monostate>(value)) {
            status = sqlite3_bind_null(statement, slot);
        }
        if (status != SQLITE_OK) {
            throw std::runtime_error(sqlite_error(database, "reference bind").message);
        }
    }
}

QueryResult read_reference(sqlite3* database, sqlite3_stmt* statement, std::span<const Value> parameters) {
    bind_reference(database, statement, parameters);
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
            switch (sqlite3_column_type(statement, column)) {
            case SQLITE_INTEGER:
                row.values.emplace_back(static_cast<std::int64_t>(sqlite3_column_int64(statement, column)));
                break;
            case SQLITE_TEXT: {
                const auto* text = sqlite3_column_text(statement, column);
                const auto length = sqlite3_column_bytes(statement, column);
                require(text != nullptr && length >= 0, "reference could not retrieve admitted text");
                row.values.emplace_back(
                    std::string(reinterpret_cast<const char*>(text), static_cast<std::size_t>(length)));
                break;
            }
            case SQLITE_NULL:
                row.values.emplace_back();
                break;
            default:
                throw std::runtime_error("reference read returned an unsupported value type");
            }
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
            const auto fold = [&](std::uint64_t item) { state = (state ^ item) * 1'099'511'628'211ULL; };
            fold(cell.index());
            if (const auto* integer = std::get_if<std::int64_t>(&cell)) {
                fold(static_cast<std::uint64_t>(*integer));
            } else if (const auto* text = std::get_if<std::string>(&cell)) {
                fold(text->size());
                for (const char byte : *text) {
                    fold(static_cast<unsigned char>(byte));
                }
            }
        }
    }
    return state;
}

template <typename Query>
    requires std::invocable<Query&, const QueryInput&>
void measure(const ReadCase& test, std::string_view backend, std::size_t participants, bool smoke,
             const Query& query, sqlite3_stmt* prepared = nullptr) {
    for (const auto& input : test.inputs) {
        static_cast<void>(check_read(query(input), test, input, 0));
    }
    const int warm_reprepare = prepared ? sqlite3_stmt_status(prepared, SQLITE_STMTSTATUS_REPREPARE, 1) : 0;
    std::int64_t total = 0;
    std::uint64_t state = 0xcbf2'9ce4'8422'2325ULL;
    const auto iterations = smoke ? std::size_t{1} : test.iterations;
    for (std::size_t index = 0; index < iterations; ++index) {
        const auto& input = test.inputs[index % test.inputs.size()];
        const auto start = Clock::now();
        auto result = query(input);
        total += elapsed(start);
        state = check_read(result, test, input, state);
    }
    const int timed_reprepare = prepared ? sqlite3_stmt_status(prepared, SQLITE_STMTSTATUS_REPREPARE, 0) : 0;
    std::cout << "{\"record\":\"sample\",\"backend\":" << json_string(backend)
              << ",\"participants\":" << participants << ",\"case\":" << json_string(test.name)
              << ",\"iterations\":" << iterations << ",\"elapsed_ns\":" << total
              << ",\"exact_digest\":" << state << ",\"warm_reprepare\":" << warm_reprepare
              << ",\"timed_reprepare\":" << timed_reprepare << ",\"verified\":true}\n";
}

void use_scan_batches(std::span<Batch> inputs) {
    for (auto& batch : inputs) {
        batch.sql.replace(sizeof("INSERT INTO ") - 1, sizeof("samples") - 1, "scan");
    }
}

void seed_detail(const Database& database, std::size_t rows) {
    static_cast<void>(checked(database.execute(std::string{kCreateDetail} + " STORAGE ROW")));
    auto transaction = checked(database.begin_transaction());
    detail_batches(rows, [&](const Batch& batch) {
        const auto inserted =
            checked(transaction.execute(batch.sql, std::span<const Value>{batch.parameters}));
        require(inserted.affected_rows == batch.rows, "native analytic insert count mismatch");
    });
    checked(transaction.commit());
}

void seed_detail(sqlite3* database, std::size_t rows, Mode mode) {
    checked(execute(database, kCreateDetail));
    checked(execute(database, "BEGIN"));
    detail_batches(rows, [&](const Batch& batch) {
        auto statement = checked(prepare(database, batch.sql));
        bind_reference(database, statement.get(), batch.parameters);
        require(sqlite3_step(statement.get()) == SQLITE_DONE &&
                    std::cmp_equal(sqlite3_changes(database), batch.rows),
                "reference analytic insert count mismatch");
        checked(finish(database, statement));
    });
    checked(execute(database, "COMMIT"));
    if (mode == Mode::file) {
        checked(checkpoint(database));
    }
}

void write_setting(const Settings& settings) {
    std::cout << ",\"journal\":" << json_string(settings.journal_mode) << ",\"pragmas\":{";
    for (std::size_t index = 0; index < settings.pragmas.size(); ++index) {
        const auto& [key, value] = settings.pragmas[index];
        std::cout << (index == 0 ? "" : ",") << json_string(key) << ':' << value;
    }
    std::cout << '}';
}

void emit_configuration(std::string_view backend, Mode mode, std::size_t rows, std::size_t participants,
                        const Settings* settings = nullptr) {
    std::cout << "{\"record\":\"configuration\",\"backend\":" << json_string(backend)
              << ",\"configure_revision\":" << json_string(GLIFISTORE_SQLCMP_REVISION)
              << ",\"configure_dirty_state\":" << json_string(GLIFISTORE_SQLCMP_DIRTY)
              << ",\"build_configuration\":" << json_string(GLIFISTORE_SQLCMP_CONFIG)
              << ",\"compiler\":" << json_string(GLIFISTORE_SQLCMP_COMPILER)
              << ",\"architecture\":" << json_string(GLIFISTORE_SQLCMP_PROCESSOR)
              << ",\"participants\":" << participants
              << ",\"mode\":" << json_string(mode == Mode::memory ? "memory" : "file")
              << ",\"rows_per_table\":" << rows;
    if (settings) {
        std::cout << ",\"sqlite_version\":" << json_string(sqlite3_libversion())
                  << ",\"sqlite_source_id\":" << json_string(sqlite3_sourceid())
                  << ",\"sqlite_header_version\":" << json_string(SQLITE_VERSION)
                  << ",\"sqlite_auxiliary_workers\":0";
        write_setting(*settings);
    }
    std::cout << "}\n";
}

void run_native_reads(const std::filesystem::path& path, std::size_t rows, Mode mode, bool automatic,
                      bool smoke) {
    auto db = checked(Database::open(path, glifistore::DatabaseOptions{automatic ? 0U : 1U}));
    {
        auto inputs = batches(rows);
        static_cast<void>(checked(db.execute(kCreatePoint)));
        checked(insert_glifistore(db, inputs));
        use_scan_batches(inputs);
        static_cast<void>(checked(db.execute(kCreateScan)));
        checked(insert_glifistore(db, inputs));
    }
    seed_detail(db, rows);
    if (mode == Mode::file) {
        require(checked(wal_size(path, false)) == 0, "native seed WAL was not retired");
    }
    const auto participants =
        automatic ? std::clamp<std::size_t>(std::thread::hardware_concurrency(), 1, 8) : 1;
    const auto backend = automatic ? "glifistore_auto" : "glifistore";
    emit_configuration(backend, mode, rows, participants);
    for (const auto& test : cases(static_cast<std::int64_t>(rows))) {
        measure(test, backend, participants, smoke, [&](const QueryInput& input) {
            return checked(db.query(test.glifi_query, std::span<const Value>{input.parameters}));
        });
    }
}

void emit_value(const Value& value) {
    if (const auto* integer = std::get_if<std::int64_t>(&value)) {
        std::cout << *integer;
    } else if (const auto* text = std::get_if<std::string>(&value)) {
        std::cout << json_string(*text);
    } else {
        require(std::holds_alternative<std::monostate>(value), "unsupported plan parameter");
        std::cout << "null";
    }
}

void emit_plan(sqlite3* database, const ReadCase& test) {
    const auto& input = test.inputs.front();
    auto statement =
        checked(prepare(database, std::string{"EXPLAIN QUERY PLAN "} + std::string{test.reference_query}));
    const auto result = read_reference(database, statement.get(), input.parameters);
    checked(finish(database, statement));
    require(!result.rows.empty() && result.columns.size() == 4, "reference query plan has wrong shape");
    std::cout << "{\"record\":\"plan\",\"case\":" << json_string(test.name)
              << ",\"sql\":" << json_string(test.reference_query) << ",\"parameters\":[";
    for (std::size_t index = 0; index < input.parameters.size(); ++index) {
        if (index != 0) {
            std::cout << ',';
        }
        emit_value(input.parameters[index]);
    }
    std::cout << "],\"plan\":[";
    for (std::size_t index = 0; index < result.rows.size(); ++index) {
        const auto& cells = result.rows[index].values;
        require(cells.size() == 4 && std::holds_alternative<std::int64_t>(cells[0]) &&
                    std::holds_alternative<std::int64_t>(cells[1]) &&
                    std::holds_alternative<std::int64_t>(cells[2]) &&
                    std::holds_alternative<std::string>(cells[3]),
                "reference plan row did not expose typed ids and detail");
        std::cout << (index == 0 ? "[" : ",[");
        for (std::size_t cell = 0; cell < cells.size(); ++cell) {
            if (cell != 0) {
                std::cout << ',';
            }
            emit_value(cells[cell]);
        }
        std::cout << ']';
    }
    std::cout << "]}\n";
}

void run_reference_reads(const std::filesystem::path& path, std::size_t rows, Mode mode, bool reuse_first,
                         bool plans_only, bool smoke) {
    auto db = checked(open_sqlite(path));
    const auto settings = checked(configure_sqlite(db.get(), mode));
    require(std::string_view(sqlite3_libversion()) == SQLITE_VERSION,
            "reference header/runtime version mismatch");
    require(checked(pragma(db.get(), "PRAGMA threads=0")) == Value{std::int64_t{0}},
            "reference did not disable auxiliary query workers");
    checked(execute(db.get(), "PRAGMA case_sensitive_like=ON"));
    require(checked(pragma(db.get(), "SELECT 'A' LIKE 'a'")) == Value{std::int64_t{0}} &&
                checked(pragma(db.get(), "SELECT 'é' LIKE '_'")) == Value{std::int64_t{1}},
            "reference did not admit case-sensitive scalar LIKE");
    {
        auto inputs = batches(rows);
        checked(execute(db.get(), kCreatePoint));
        checked(insert_sqlite(db.get(), inputs, mode));
        use_scan_batches(inputs);
        checked(execute(db.get(), kCreateScan));
        checked(insert_sqlite(db.get(), inputs, mode));
    }
    seed_detail(db.get(), rows, mode);
    if (mode == Mode::file) {
        require(checked(wal_size(path, true)) == 0, "reference seed WAL was not retired");
    }
    emit_configuration(plans_only ? "sqlite_plan" : "sqlite", mode, rows, 1, &settings);
    for (const auto& test : cases(static_cast<std::int64_t>(rows))) {
        if (plans_only) {
            emit_plan(db.get(), test);
            continue;
        }
        const auto ordinary = [&] {
            measure(test, "sqlite", 1, smoke, [&](const QueryInput& input) {
                auto statement = checked(prepare(db.get(), test.reference_query));
                auto result = read_reference(db.get(), statement.get(), input.parameters);
                checked(finish(db.get(), statement));
                return result;
            });
        };
        const auto reuse = [&] {
            auto statement = checked(prepare(db.get(), test.reference_query));
            measure(
                test, "sqlite_reused", 1, smoke,
                [&](const QueryInput& input) {
                    auto result = read_reference(db.get(), statement.get(), input.parameters);
                    require(sqlite3_reset(statement.get()) == SQLITE_OK, "reference reset failed");
                    return result;
                },
                statement.get());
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
    const bool smoke = argc > 1 && std::string_view(argv[argc - 1]) == "--smoke";
    argc -= smoke ? 1 : 0;
    require(argc >= 4 && argc <= 5, "usage: warm-reads BACKEND memory|file ROWS [DATA_PARENT] [--smoke]");
    const std::string_view backend(argv[1]);
    const bool plans_only = backend == "sqlite_plan";
    const bool reference = backend == "sqlite" || backend == "sqlite_reuse_first" || plans_only;
    const bool automatic = backend == "glifistore_auto";
    require(reference || automatic || backend == "glifistore", "unknown read benchmark backend");
    const std::string_view location(argv[2]);
    const auto mode = location == "file" ? Mode::file : Mode::memory;
    const auto rows = checked(number(argv[3]));
    require(rows == 1'000 || rows == 50'000 || rows == 100'000,
            "read benchmark row count outside admitted sizes");
    require((location == "memory" && argc == 4) || (location == "file" && argc == 5 && !automatic),
            "invalid read benchmark storage");
    require(!smoke || !plans_only, "plans have no timed samples");
    std::unique_ptr<Scratch> scratch;
    std::filesystem::path path = ":memory:";
    if (mode == Mode::file) {
        scratch = checked(Scratch::create(argv[4]));
        path = scratch->directory() / (reference ? "reads.sqlite" : "reads.gsdb");
    }
    if (reference) {
        run_reference_reads(path, rows, mode, backend == "sqlite_reuse_first", plans_only, smoke);
    } else {
        run_native_reads(path, rows, mode, automatic, smoke);
    }
    if (scratch) {
        checked(scratch->cleanup());
    }
    if (!plans_only) {
        rusage usage{};
        require(getrusage(RUSAGE_SELF, &usage) == 0 && usage.ru_maxrss > 0, "Darwin peak RSS unavailable");
        std::cout << "{\"record\":\"peak\",\"peak_rss_bytes\":" << usage.ru_maxrss << "}\n";
    }
    return std::cout ? 0 : 1;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
