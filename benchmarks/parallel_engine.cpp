// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace {

using glifistore::Database;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Transaction;
using glifistore::Value;
using Clock = std::chrono::steady_clock;
static_assert(Clock::is_steady);

constexpr std::size_t kWorkers = 4;
constexpr std::size_t kDeltaRows = 17;
constexpr std::size_t kNarrowTables = 8;
constexpr std::size_t kMaximumIterations = 9;
constexpr std::size_t kInsertBatch = 512;
constexpr std::size_t kLabelBytes = 64;
constexpr std::string_view kSelect = "SELECT id, amount, label, active FROM samples";

struct Workload {
    bool query;
    std::size_t rows_per_table;
};

/// Derives the table name for the wide query or narrow consolidation fixture.
std::string table_name(const Workload& workload, std::size_t index) {
    return workload.query ? "samples" : "narrow_" + std::to_string(index);
}

/// Maps each fixture row index to its sequential BIGINT key.
std::int64_t id_at(std::size_t index) {
    // Every workload seeds at most 16,401 sequential IDs per table.
    return static_cast<std::int64_t>(index);
}

/// Derives a deterministic BIGINT amount from the fixture key.
std::int64_t amount_at(std::size_t index) {
    return id_at(index) * 3 + 1;
}

/// Selects a repeated text byte from the fixture's alphabet cycle.
char label_character(std::size_t index) {
    return static_cast<char>('a' + index % 26);
}

/// Binds deterministic rows in bounded batches and checks each affected count.
[[nodiscard]] Result<void> insert_rows(Transaction& transaction, std::string_view table, bool wide,
                                       std::size_t first, std::size_t count) {
    const std::string prefix = "INSERT INTO " + std::string(table) + " VALUES ";
    const std::string_view placeholders = wide ? "(?, ?, ?, ?)" : "(?)";
    for (std::size_t inserted = 0; inserted < count;) {
        const auto batch_size = std::min(kInsertBatch, count - inserted);
        std::string sql = prefix;
        std::vector<Value> parameters;
        parameters.reserve(batch_size * (wide ? 4U : 1U));
        for (std::size_t row = 0; row < batch_size; ++row) {
            if (row != 0) {
                sql += ',';
            }
            sql += placeholders;
            const auto index = first + inserted + row;
            parameters.emplace_back(id_at(index));
            if (wide) {
                parameters.emplace_back(amount_at(index));
                parameters.push_back(
                    index % 7 == 0 ? Value{} : Value(std::string(kLabelBytes, label_character(index))));
                parameters.emplace_back(index % 2 == 0);
            }
        }
        const auto result = transaction.execute(sql, std::span<const Value>(parameters));
        if (!result) {
            return std::unexpected(result.error());
        }
        if (result->affected_rows != batch_size) {
            return std::unexpected(Error{ErrorCode::corruption, "benchmark insert row count differs"});
        }
        inserted += batch_size;
    }
    return {};
}

/// Creates and seeds the selected in-memory tables in one transaction.
[[nodiscard]] Result<void> seed_tables(const Database& database, const Workload& workload) {
    auto transaction = database.begin_transaction();
    if (!transaction) {
        return std::unexpected(transaction.error());
    }
    const auto table_count = workload.query ? std::size_t{1} : kNarrowTables;
    const auto columns = workload.query ? "id BIGINT PRIMARY KEY, amount BIGINT, label TEXT, active BOOLEAN"
                                        : "id BIGINT PRIMARY KEY";
    for (std::size_t index = 0; index < table_count; ++index) {
        const auto table = table_name(workload, index);
        const auto created =
            transaction->execute("CREATE TABLE " + table + " (" + columns + ") STORAGE HYBRID");
        if (!created) {
            return std::unexpected(created.error());
        }
        const auto inserted = insert_rows(*transaction, table, workload.query, 0, workload.rows_per_table);
        if (!inserted) {
            return std::unexpected(inserted.error());
        }
    }
    return transaction->commit();
}

/// Sets the candidate schedule and creates a base-plus-delta query fixture.
[[nodiscard]] Result<Database> prepare(const Workload& workload, bool enabled) {
    glifistore::DatabaseOptions options;
    options.max_workers = kWorkers;
    options.enable_parallel_queries = workload.query && enabled;
    options.enable_catalog_wide_consolidation = !workload.query && enabled;
    options.enable_parallel_select_scans = false;
    options.enable_parallel_consolidation_ranges = false;
    auto database = Database::open(":memory:", options);
    if (!database) {
        return database;
    }
    if (const auto seeded = seed_tables(*database, workload); !seeded) {
        return std::unexpected(seeded.error());
    }
    if (workload.query) {
        if (const auto compacted = database->consolidate(); !compacted) {
            return std::unexpected(compacted.error());
        }
        auto transaction = database->begin_transaction();
        if (!transaction) {
            return std::unexpected(transaction.error());
        }
        if (const auto tail = insert_rows(*transaction, "samples", true, workload.rows_per_table, kDeltaRows);
            !tail) {
            return std::unexpected(tail.error());
        }
        if (const auto committed = transaction->commit(); !committed) {
            return std::unexpected(committed.error());
        }
    }
    return database;
}

/// Checks periodic NULL labels or their exact repeated text payload.
bool expected_label(const Value& value, std::size_t index) {
    if (index % 7 == 0) {
        return std::holds_alternative<std::monostate>(value);
    }
    const auto* label = std::get_if<std::string>(&value);
    return label && label->size() == kLabelBytes && std::ranges::all_of(*label, [index](char character) {
               return character == label_character(index);
           });
}

/// Checks returned columns and every typed value in fixture encounter order.
[[nodiscard]] Result<void> verify_rows(const QueryResult& result, bool wide, std::size_t row_count) {
    constexpr std::array<std::string_view, 4> columns{"id", "amount", "label", "active"};
    const auto expected_columns = std::span<const std::string_view>(columns).first(wide ? columns.size() : 1);
    if (result.rows.size() != row_count || !std::ranges::equal(result.columns, expected_columns)) {
        return std::unexpected(Error{ErrorCode::corruption, "benchmark result shape differs"});
    }
    for (std::size_t index = 0; index < row_count; ++index) {
        const auto& values = result.rows[index].values;
        if (values.size() != expected_columns.size() || values[0] != Value(id_at(index))) {
            return std::unexpected(Error{ErrorCode::corruption, "benchmark row order or key differs"});
        }
        if (wide && (values[1] != Value(amount_at(index)) || !expected_label(values[2], index) ||
                     values[3] != Value(index % 2 == 0))) {
            return std::unexpected(Error{ErrorCode::corruption, "benchmark projected values differ"});
        }
    }
    return {};
}

/// Times the SELECT call and verifies the owning result outside the interval.
[[nodiscard]] Result<std::int64_t> measure_select(const Database& database, std::size_t rows) {
    const auto start = Clock::now();
    const auto selected = database.query(kSelect);
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
    if (!selected) {
        return std::unexpected(selected.error());
    }
    if (const auto verified = verify_rows(*selected, true, rows + kDeltaRows); !verified) {
        return std::unexpected(verified.error());
    }
    return elapsed;
}

/// Times consolidation after fixture setup and checks every resulting narrow table.
[[nodiscard]] Result<std::int64_t> measure_consolidation(const Workload& workload, bool enabled) {
    auto database = prepare(workload, enabled);
    if (!database) {
        return std::unexpected(database.error());
    }
    const auto start = Clock::now();
    const auto consolidated = database->consolidate();
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
    if (!consolidated) {
        return std::unexpected(consolidated.error());
    }
    for (std::size_t index = 0; index < kNarrowTables; ++index) {
        const auto selected = database->query("SELECT id FROM " + table_name(workload, index));
        if (!selected) {
            return std::unexpected(selected.error());
        }
        if (const auto verified = verify_rows(*selected, false, workload.rows_per_table); !verified) {
            return std::unexpected(verified.error());
        }
    }
    return elapsed;
}

/// Warms both modes, alternates pair order and emits individual times and medians.
template <typename Measure>
    requires std::same_as<std::invoke_result_t<Measure&, bool>, Result<std::int64_t>>
[[nodiscard]] Result<void> run_pairs(const Workload& workload, std::size_t iterations, Measure measure) {
    std::array<std::array<std::int64_t, kMaximumIterations>, 2> samples{};
    for (std::size_t pair = 0; pair <= iterations; ++pair) {
        const bool opt_in_first = pair % 2 != 0;
        for (const bool enabled : {opt_in_first, !opt_in_first}) {
            const auto sample = measure(enabled);
            if (!sample) {
                return std::unexpected(sample.error());
            }
            if (pair != 0) {
                samples[enabled][pair - 1] = *sample;
            }
        }
    }
    for (const bool enabled : {false, true}) {
        auto sorted = samples[enabled];
        std::ranges::sort(std::span(sorted).first(iterations));
        const auto median = sorted[iterations / 2];
        for (std::size_t pair = 1; pair <= iterations; ++pair) {
            const int position = enabled == (pair % 2 != 0) ? 1 : 2;
            std::cout << (workload.query ? "select" : "consolidate") << ','
                      << (workload.query ? workload.rows_per_table : 0) << ','
                      << (workload.query ? kDeltaRows : workload.rows_per_table) << ','
                      << (workload.query ? std::size_t{1} : kNarrowTables) << ',' << kWorkers << ','
                      << (enabled ? "opt_in" : "reference") << ',' << pair << ',' << position << ','
                      << samples[enabled][pair - 1] << ',' << median << '\n';
        }
    }
    if (!std::cout.flush()) {
        return std::unexpected(Error{ErrorCode::io, "could not write benchmark CSV"});
    }
    return {};
}

/// Measures SELECT and catalog consolidation over the declared sizes.
[[nodiscard]] Result<void> run(std::size_t iterations) {
    std::cout << "operation,base_rows_per_table,delta_rows_per_table,tables,workers,mode,pair,position,"
                 "elapsed_ns,median_ns\n";
    for (const auto rows : std::array<std::size_t, 2>{4096, 16384}) {
        const Workload workload{true, rows};
        const auto reference = prepare(workload, false);
        if (!reference) {
            return std::unexpected(reference.error());
        }
        const auto opt_in = prepare(workload, true);
        if (!opt_in) {
            return std::unexpected(opt_in.error());
        }
        const auto measured = run_pairs(workload, iterations, [&](bool enabled) {
            return measure_select(enabled ? *opt_in : *reference, rows);
        });
        if (!measured) {
            return measured;
        }
    }
    for (const auto rows : std::array<std::size_t, 2>{1024, 4096}) {
        const Workload workload{false, rows};
        const auto measured = run_pairs(
            workload, iterations, [&](bool enabled) { return measure_consolidation(workload, enabled); });
        if (!measured) {
            return measured;
        }
    }
    return {};
}

/// Parses the bounded odd sample count for the execution pairs.
[[nodiscard]] Result<std::size_t> iterations_for(int argc, char** argv) {
    if (argc == 1) {
        return 5;
    }
    if (argc == 2) {
        const std::string_view text(argv[1]);
        std::size_t iterations = 0;
        const auto converted = std::from_chars(text.data(), text.data() + text.size(), iterations);
        if (converted.ec == std::errc{} && converted.ptr == text.data() + text.size() &&
            iterations <= kMaximumIterations && iterations % 2 == 1) {
            return iterations;
        }
    }
    return std::unexpected(
        Error{ErrorCode::invalid_argument, "expected an odd sample count from 1 through 9"});
}

} // namespace

/// Validates the sample count and runs the paired engine workloads.
int main(int argc, char** argv) {
    try {
        const auto iterations = iterations_for(argc, argv);
        if (!iterations) {
            std::cerr << iterations.error().message << '\n';
            return 2;
        }
        if (const auto result = run(*iterations); !result) {
            std::cerr << result.error().message << '\n';
            return 1;
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
