// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#define main stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include "../common/text_keys.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <numeric>
#include <stdexcept>
#include <sys/resource.h>

namespace {

namespace fixture = glifistore::bench::text_keys;

struct Input {
    std::vector<Value> parameters;
    std::vector<glifistore::Row> rows;
};

struct ReadCase {
    std::string_view name;
    std::string_view sql;
    std::vector<std::string> columns;
    std::vector<Input> inputs;
    std::size_t repetitions;
};

void require_read(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take_read(Result<T> result) {
    require_read(result.has_value(), result ? "" : result.error().message);
    return std::move(*result);
}

void take_read(Result<void> result) {
    require_read(result.has_value(), result ? "" : result.error().message);
}

/// Build both key components in declared primary-key order.
std::vector<Value> key_parameters(std::size_t ordinal, bool composite) {
    auto code = fixture::code(ordinal, composite);
    if (composite) {
        return {Value{fixture::tenant(ordinal)}, Value{std::move(code)}};
    }
    return {Value{std::move(code)}};
}

/// Bind the existing SQL API's owning arguments for one complete invocation.
void bind_read(sqlite3* database, sqlite3_stmt* statement, std::span<const Value> args) {
    require_read(std::cmp_equal(sqlite3_bind_parameter_count(statement), args.size()),
                 "reference bind count mismatch");
    for (std::size_t index = 0; index < args.size(); ++index) {
        const auto slot = static_cast<int>(index + 1);
        const auto* key = std::get_if<std::string>(&args[index]);
        const int status =
            key ? sqlite3_bind_text64(statement, slot, key->data(), key->size(), SQLITE_STATIC, SQLITE_UTF8)
                : sqlite3_bind_int64(statement, slot, std::get<std::int64_t>(args[index]));
        require_read(status == SQLITE_OK, status == SQLITE_OK ? "" : sqlite3_errmsg(database));
    }
}

/// Materialize the same named, owning integer and text columns for both
/// engines.
QueryResult read_reference_result(sqlite3* database, sqlite3_stmt* statement, const Input& input) {
    bind_read(database, statement, input.parameters);
    QueryResult result;
    const auto width = sqlite3_column_count(statement);
    result.columns.reserve(static_cast<std::size_t>(width));
    for (int column = 0; column < width; ++column) {
        const auto* label = sqlite3_column_name(statement, column);
        require_read(label != nullptr, "reference result missing a column name");
        result.columns.emplace_back(label);
    }
    int status = sqlite3_step(statement);
    while (status == SQLITE_ROW) {
        auto& row = result.rows.emplace_back();
        row.values.reserve(static_cast<std::size_t>(width));
        for (int column = 0; column < width; ++column) {
            const auto type = sqlite3_column_type(statement, column);
            if (type == SQLITE_INTEGER) {
                row.values.emplace_back(static_cast<std::int64_t>(sqlite3_column_int64(statement, column)));
            } else {
                require_read(type == SQLITE_TEXT, "reference result had an unexpected cell type");
                const auto* text = sqlite3_column_text(statement, column);
                const auto extent = sqlite3_column_bytes(statement, column);
                require_read(text != nullptr && extent >= 0, "cannot borrow reference text result");
                row.values.emplace_back(
                    std::string(reinterpret_cast<const char*>(text), static_cast<std::size_t>(extent)));
            }
        }
        status = sqlite3_step(statement);
    }
    require_read(status == SQLITE_DONE, status == SQLITE_DONE ? "" : sqlite3_errmsg(database));
    return result;
}

/// Check every label and ordered row against the deterministic fixture.
void check_result(const QueryResult& observed, const ReadCase& test, const Input& expected) {
    require_read(observed.columns == test.columns && observed.affected_rows == 0 &&
                     std::ranges::equal(observed.rows, expected.rows, {}, &glifistore::Row::values,
                                        &glifistore::Row::values),
                 test.name);
}

/// Build seeded hit, bound-range and miss cases before starting either clock.
std::vector<ReadCase> cases_for(std::size_t rows, bool composite) {
    constexpr std::size_t window = 16;
    constexpr std::size_t anchors = 64;
    constexpr std::string_view single_point = "SELECT payload FROM entries WHERE code = ?";
    constexpr std::string_view composite_point = "SELECT payload FROM entries WHERE (tenant,code) = (?,?)";
    constexpr std::string_view single_range =
        "SELECT code,payload FROM entries WHERE code >= ? AND code <= ? ORDER BY "
        "code";
    constexpr std::string_view composite_range =
        "SELECT tenant,code,payload FROM entries WHERE tenant = ? AND code >= ? "
        "AND code <= ? ORDER BY code";
    const auto point = composite ? composite_point : single_point;
    std::vector<ReadCase> result{
        {"point_hit", point, {"payload"}, {}, 1'024},
        {"point_miss", point, {"payload"}, {}, 1'024},
        {"range_16",
         composite ? composite_range : single_range,
         composite ? std::vector<std::string>{"tenant", "code", "payload"}
                   : std::vector<std::string>{"code", "payload"},
         {},
         64},
    };

    for (std::size_t sample = 0; sample < anchors; ++sample) {
        const auto present = (sample * 7'919 + 47) % rows;
        result[0].inputs.push_back(
            {key_parameters(present, composite), {{{Value{fixture::payload(present)}}}}});
        auto missing = key_parameters(rows + sample, composite);
        if (composite) {
            // Both components are in the table, but their pair is absent in the final
            // partial tenant.
            const auto used = rows % fixture::kCodesPerTenant;
            require_read(used != 0 && rows > fixture::kCodesPerTenant, "fixture lacks a partial tenant");
            missing = {Value{fixture::tenant(rows - 1)},
                       Value{fixture::code(used + sample % (fixture::kCodesPerTenant - used), true)}};
        }
        result[1].inputs.push_back({std::move(missing), {}});

        const auto first =
            composite ? ((sample * 17 + 3) % (rows / fixture::kCodesPerTenant)) * fixture::kCodesPerTenant +
                            ((sample * 47 + 13) % (fixture::kCodesPerTenant - window + 1))
                      : (sample * 7'777 + 89) % (rows - window + 1);
        auto bounds = key_parameters(first, composite);
        bounds.emplace_back(fixture::code(first + window - 1, composite));
        auto& input = result[2].inputs.emplace_back(Input{std::move(bounds), {}});
        input.rows.reserve(window);
        for (auto index = first; index < first + window; ++index) {
            auto values = key_parameters(index, composite);
            values.emplace_back(fixture::payload(index));
            input.rows.push_back({std::move(values)});
        }
    }

    if (composite) {
        // Keep the equivalent conjunction as its own workload because it can choose
        // a different plan.
        result.push_back({"point_hit_and",
                          "SELECT payload FROM entries WHERE tenant = ? AND code = ?",
                          {"payload"},
                          result[0].inputs,
                          64});
    }
    return result;
}

/// Emit owning query timings, with fixture generation and correctness
/// verification outside the clock.
template <typename Read>
    requires std::invocable<Read&, const Input&>
void observe_reads(const ReadCase& test, const Read& read, bool smoke, sqlite3_stmt* statement = nullptr) {
    for (const auto& input : test.inputs) {
        check_result(read(input), test, input);
    }
    if (statement) {
        static_cast<void>(sqlite3_stmt_status(statement, SQLITE_STMTSTATUS_REPREPARE, 1));
    }
    const auto repetitions = smoke ? std::size_t{1} : test.repetitions;
    std::vector<std::int64_t> durations;
    durations.reserve(repetitions);
    std::int64_t total = 0;
    for (std::size_t index = 0; index < repetitions; ++index) {
        const auto& input = test.inputs[index % test.inputs.size()];
        const auto started = Clock::now();
        auto result = read(input);
        const auto duration = elapsed(started);
        total += duration;
        durations.push_back(duration);
        check_result(result, test, input);
    }
    std::ranges::sort(durations);
    const auto median = std::midpoint(durations[(repetitions - 1) / 2], durations[repetitions / 2]);
    const auto p95 = durations[(repetitions * 95 - 1) / 100];
    const auto reprepares = statement ? sqlite3_stmt_status(statement, SQLITE_STMTSTATUS_REPREPARE, 0) : 0;
    require_read(reprepares == 0, "warm reused query unexpectedly required recompilation");
    std::cout << "{\"record\":\"sample\",\"case\":" << json_string(test.name)
              << ",\"iterations\":" << repetitions << ",\"total_ns\":" << total << ",\"median_ns\":" << median
              << ",\"p95_ns\":" << p95 << ",\"reprepare\":" << reprepares
              << ",\"oracle\":\"all_cells_exact\"}\n";
}

/// Group fixture INSERTs into shared, bounded statement shapes.
template <typename Add>
    requires std::invocable<Add&, std::string_view, std::span<const Value>, std::size_t>
void seed_inputs(std::size_t rows, bool composite, const Add& add) {
    constexpr std::size_t rows_per_batch = 128;
    const auto group = composite ? "(?,?,?)" : "(?,?)";
    std::vector<Value> values;
    values.reserve(rows_per_batch * (composite ? 3U : 2U));
    for (std::size_t first = 0; first < rows; first += rows_per_batch) {
        const auto count = std::min(rows_per_batch, rows - first);
        std::string sql = "INSERT INTO entries VALUES ";
        values.clear();
        for (std::size_t offset = 0; offset < count; ++offset) {
            if (offset != 0) {
                sql.push_back(',');
            }
            sql.append(group);
            const auto ordinal = first + offset;
            if (composite) {
                values.emplace_back(fixture::tenant(ordinal));
            }
            values.emplace_back(fixture::code(ordinal, composite));
            values.emplace_back(fixture::payload(ordinal));
        }
        std::invoke(add, sql, std::span<const Value>{values}, count);
    }
}

void native_reads(const std::filesystem::path& path, Mode mode, std::size_t rows, bool composite,
                  bool smoke) {
    auto database = take_read(Database::open(path, glifistore::DatabaseOptions{1}));
    static_cast<void>(take_read(database.execute(fixture::create(composite, false))));
    auto transaction = take_read(database.begin_transaction());
    seed_inputs(rows, composite, [&](std::string_view sql, std::span<const Value> params, std::size_t count) {
        require_read(take_read(transaction.execute(sql, params)).affected_rows == count, "native seed count");
    });
    take_read(transaction.commit());
    if (mode == Mode::file) {
        require_read(take_read(wal_size(path, false)) == 0, "native seed WAL was not retired");
    }
    for (const auto& test : cases_for(rows, composite)) {
        observe_reads(
            test,
            [&](const Input& input) {
                return take_read(database.query(test.sql, std::span<const Value>{input.parameters}));
            },
            smoke);
    }
}

void reference_reads(const std::filesystem::path& path, Mode mode, std::size_t rows, bool composite,
                     bool fresh, bool smoke) {
    auto owner = take_read(open_sqlite(path));
    auto* database = owner.get();
    require_read(std::string_view(sqlite3_libversion()) == SQLITE_VERSION,
                 "reference library/header mismatch");
    if (mode == Mode::file) {
        take_read(execute(database, "PRAGMA page_size=16384"));
    }
    take_read(execute(database, "PRAGMA cache_size=-2000"));
    const auto settings = take_read(configure_sqlite(database, mode));
    require_read(mode == Mode::memory || take_read(pragma(database, "PRAGMA page_size")) == Value{16'384},
                 "reference page size differs from the requested value");
    require_read(take_read(pragma(database, "PRAGMA cache_size")) == Value{std::int64_t{-2'000}} &&
                     take_read(pragma(database, "PRAGMA threads=0")) == Value{std::int64_t{0}},
                 "reference cache or worker setting differs from the requested value");
    std::cout << "{\"record\":\"reference_configuration\",\"journal\":" << json_string(settings.journal_mode)
              << ",\"version\":" << json_string(sqlite3_libversion()) << ",\"pragmas\":{";
    bool first = true;
    for (const auto& [name, value] : settings.pragmas) {
        std::cout << (first ? "" : ",") << json_string(name) << ':' << value;
        first = false;
    }
    std::cout << "}}\n";
    take_read(execute(database, fixture::create(composite, true)));
    take_read(execute(database, "BEGIN"));
    seed_inputs(rows, composite,
                [&](std::string_view sql, std::span<const Value> parameters, std::size_t count) {
                    auto statement = take_read(prepare(database, sql));
                    bind_read(database, statement.get(), parameters);
                    require_read(sqlite3_step(statement.get()) == SQLITE_DONE &&
                                     std::cmp_equal(sqlite3_changes(database), count),
                                 "reference seed count");
                    take_read(finish(database, statement));
                });
    take_read(execute(database, "COMMIT"));
    if (mode == Mode::file) {
        take_read(checkpoint(database));
        require_read(take_read(wal_size(path, true)) == 0, "reference seed WAL was not retired");
    }
    for (const auto& test : cases_for(rows, composite)) {
        if (fresh) {
            observe_reads(
                test,
                [&](const Input& input) {
                    auto statement = take_read(prepare(database, test.sql));
                    auto result = read_reference_result(database, statement.get(), input);
                    take_read(finish(database, statement));
                    return result;
                },
                smoke);
        } else {
            auto statement = take_read(prepare(database, test.sql));
            observe_reads(
                test,
                [&](const Input& input) {
                    auto result = read_reference_result(database, statement.get(), input);
                    require_read(sqlite3_reset(statement.get()) == SQLITE_OK, "reference reset failed");
                    return result;
                },
                smoke, statement.get());
            take_read(finish(database, statement));
        }
    }
    take_read(close_sqlite(owner));
}

} // namespace

int main(int argc, char** argv) try {
    const bool smoke = argc > 1 && std::string_view(argv[argc - 1]) == "--smoke";
    argc -= smoke ? 1 : 0;
    require_read(argc == 5 || argc == 6, "usage: text-reads native|reference|reference-fresh memory|file "
                                         "single|composite ROWS [PATH] [--smoke]");
    const std::string_view backend = argv[1];
    require_read(backend == "native" || backend == "reference" || backend == "reference-fresh",
                 "unknown read backend");
    const std::string_view location = argv[2];
    const auto mode = location == "file" ? Mode::file : Mode::memory;
    require_read((location == "memory" && argc == 5) || (location == "file" && argc == 6),
                 "file mode needs a unique database path");
    const std::string_view shape = argv[3];
    require_read(shape == "single" || shape == "composite", "unknown key shape");
    const auto rows = take_read(number(argv[4]));
    require_read(rows == 1'000 || rows == 100'000, "read trial row count is unavailable");
    const std::filesystem::path path = mode == Mode::file ? argv[5] : ":memory:";
    if (mode == Mode::file) {
        require_read(!std::filesystem::exists(path), "read fixture database already exists");
    }
    std::cout << "{\"record\":\"configuration\",\"backend\":" << json_string(backend)
              << ",\"mode\":" << json_string(location) << ",\"shape\":" << json_string(shape)
              << ",\"rows\":" << rows << ",\"workers\":1,\"reference_table\":\"without_rowid\"}\n";
    const bool composite = shape == "composite";
    if (backend == "native") {
        native_reads(path, mode, rows, composite, smoke);
    } else {
        reference_reads(path, mode, rows, composite, backend == "reference-fresh", smoke);
    }
    struct rusage usage{};
    require_read(getrusage(RUSAGE_SELF, &usage) == 0 && usage.ru_maxrss > 0, "cannot read native peak RSS");
    std::cout << "{\"record\":\"residency\",\"peak_rss_bytes\":" << usage.ru_maxrss << "}\n";
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
