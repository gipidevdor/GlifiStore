// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "reference_measurement.hpp"
#include "reference_native.hpp"
#include "reference_scale_sql.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <map>
#include <numeric>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Row;
using glifistore::Value;
using glifistore::bench::begin;
using glifistore::bench::commit;
using glifistore::bench::Native;
using glifistore::bench::Reference;
using Clock = std::chrono::steady_clock;
using Nanoseconds = std::chrono::nanoseconds;

template <class Engine>
concept WorkloadEngine = std::same_as<Engine, Native> || std::same_as<Engine, Reference>;

constexpr std::int64_t kMaxRows = 100'000;
constexpr std::int64_t kBatchRows = 32;
constexpr std::int64_t kGroups = 8;
constexpr std::int64_t kTiers = 4;
constexpr std::int64_t kWindowRows = 128;
constexpr std::int64_t kMaxOperations = 512;
static_assert(Clock::is_steady);

struct Options {
    std::string_view engine;
    std::string_view workload;
    std::int64_t rows;
    std::int64_t operations;
    std::filesystem::path file;
};

struct Series {
    std::vector<std::int64_t> ns;
    std::uint64_t checked_rows = 0;
};

using Samples = std::map<std::string, Series>;

struct Setup {
    std::int64_t open_ns = 0;
    std::int64_t load_ns = 0;
    std::int64_t commit_ns = 0;
    std::int64_t consolidate_ns = 0;
};

/// The standalone probe aborts the entire observation on any failed checked operation.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <class T> T take(Result<T> result) {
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

std::int64_t elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<Nanoseconds>(Clock::now() - start).count();
}

std::int64_t number(std::string_view text, std::int64_t minimum, std::int64_t maximum) {
    std::int64_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && value >= minimum &&
                value <= maximum,
            "workload dimension outside admitted bounds");
    return value;
}

Options options(int argc, char** argv) {
    require(argc == 6, "expected engine workload rows operations fresh-prefix");
    Options result{argv[1], argv[2], number(argv[3], 10, kMaxRows), number(argv[4], 1, kMaxOperations),
                   std::string(argv[5]) + ".db"};
    require(result.engine == "delta" || result.engine == "consolidated" || result.engine == "reference",
            "unknown workload engine");
    require(result.workload == "crud" || result.workload == "analytic" || result.workload == "text",
            "unknown workload family");
    require(!std::string_view(argv[5]).empty(), "workload prefix is empty");
    const auto parent = result.file.parent_path();
    require(!parent.empty() && std::filesystem::is_directory(parent), "workload needs a scratch parent");
    constexpr std::array<std::string_view, 7> suffixes{"",     ".wal",     ".lock",   "-wal",
                                                       "-shm", "-journal", ".scratch"};
    for (const auto suffix : suffixes) {
        require(std::filesystem::symlink_status(result.file.string() + std::string(suffix)).type() ==
                    std::filesystem::file_type::not_found,
                "workload database or sidecar already exists");
    }
    return result;
}

void record(Samples& samples, std::string_view name, std::int64_t ns, std::int64_t rows) {
    require(ns >= 0 && rows >= 0, "negative observation");
    auto& series = samples[std::string(name)];
    series.ns.push_back(ns);
    // Admission bounds every series to at most 512 samples of 100,000 rows.
    series.checked_rows += static_cast<std::uint64_t>(rows);
}

std::int64_t integer(const Row& row, std::size_t column) {
    return take(row.get<std::int64_t>(column)).get();
}

const std::string& text(const Row& row, std::size_t column) {
    return take(row.get<std::string>(column)).get();
}

void shape(const QueryResult& result, std::int64_t rows, std::size_t width) {
    require(rows >= 0 && std::cmp_equal(result.rows.size(), rows) && result.columns.size() == width,
            "unexpected query result shape");
}

void row_width(const Row& row, std::size_t width) {
    require(row.values.size() == width, "unexpected row width");
}

std::int64_t scalar(QueryResult result) {
    shape(result, 1, 1);
    row_width(result.rows.front(), 1);
    return integer(result.rows.front(), 0);
}

std::int64_t score(std::int64_t id) {
    return (id * 17) % 997 - 498;
}

std::int64_t bucket(std::int64_t id) {
    return id % kGroups;
}

std::int64_t choose_id(const Options& scenario, std::int64_t iteration) {
    return 1 + (iteration * 997 + scenario.rows / 2) % scenario.rows;
}

std::string text_key(std::int64_t id) {
    // All admitted identities and the last exclusive bound fit six decimal digits.
    const auto digits = std::to_string(id);
    require(id > 0 && digits.size() <= 6, "text key outside fixture bounds");
    return "k" + std::string(6 - digits.size(), '0') + digits +
           std::string(static_cast<std::size_t>(id % 40), 'x');
}

std::string payload(std::int64_t id) {
    return "p" + std::to_string(bucket(id)) + "_" + std::to_string(id) + "_" +
           std::string(static_cast<std::size_t>(1 + id % 220), 'a');
}

std::string updated_payload(std::int64_t id, std::int64_t iteration) {
    return "updated_" + std::to_string(id) + "_" + std::to_string(iteration) +
           std::string(static_cast<std::size_t>(1 + iteration % 220), 'b');
}

std::array<Value, 3> fixture_row(std::int64_t id) {
    return {Value{id}, Value{score(id)}, Value{bucket(id)}};
}

std::string insert_sql(std::string_view table, std::int64_t rows, std::size_t width) {
    require(rows > 0 && rows <= kBatchRows && width >= 2 && width <= 3, "invalid insert batch shape");
    std::string row = "(?";
    for (std::size_t column = 1; column < width; ++column) {
        row += ",?";
    }
    row += ')';
    std::string sql = "INSERT INTO " + std::string(table) + " VALUES ";
    for (std::int64_t index = 0; index < rows; ++index) {
        if (index != 0) {
            sql += ',';
        }
        sql += row;
    }
    return sql;
}

template <WorkloadEngine Engine> void check_changes(const Engine& owner, std::int64_t expected) {
    require(std::cmp_equal(owner.changes(), expected), "unexpected affected row count");
}

template <std::size_t Width, WorkloadEngine Engine, class MakeRow>
    requires std::same_as<std::invoke_result_t<MakeRow, std::int64_t>, std::array<Value, Width>>
void insert_range(Engine& owner, std::string_view table, std::int64_t first, std::int64_t count,
                  MakeRow make_row) {
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(kBatchRows) * Width);
    const auto full_sql = insert_sql(table, kBatchRows, Width);
    for (std::int64_t inserted = 0; inserted < count;) {
        const auto batch = std::min(kBatchRows, count - inserted);
        values.clear();
        for (auto index = inserted; index < inserted + batch; ++index) {
            std::array<Value, Width> row = make_row(first + index);
            for (auto& value : row) {
                values.push_back(std::move(value));
            }
        }
        const auto sql = batch == kBatchRows ? std::string{} : insert_sql(table, batch, Width);
        take(owner.execute(batch == kBatchRows ? full_sql : sql, values));
        check_changes(owner, batch);
        inserted += batch;
    }
}

template <WorkloadEngine Engine> void durable_commit(Engine& owner) {
    take(commit(owner));
    if constexpr (std::is_same_v<Engine, Reference>) {
        take(owner.checkpoint());
    }
}

template <WorkloadEngine Engine> Setup seed(Engine& owner, const Options& scenario, std::int64_t opened_ns) {
    Setup setup;
    const auto opened = Clock::now();
    if (scenario.workload == "text") {
        take(owner.execute("CREATE TABLE text_rows (token TEXT PRIMARY KEY NOT NULL,"
                           "id BIGINT NOT NULL,payload TEXT NOT NULL)"));
    } else {
        take(owner.execute("CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL,"
                           "score BIGINT NOT NULL,bucket BIGINT NOT NULL)"));
        if (scenario.workload == "analytic") {
            take(owner.execute(
                "CREATE TABLE dimension (id INTEGER PRIMARY KEY NOT NULL,factor BIGINT NOT NULL)"));
            take(owner.execute("CREATE TABLE tier (id INTEGER PRIMARY KEY NOT NULL,factor BIGINT NOT NULL)"));
        }
    }
    setup.open_ns = opened_ns + elapsed(opened);
    const auto loaded = Clock::now();
    take(begin(owner));
    if (scenario.workload == "text") {
        insert_range<3>(owner, "text_rows", 1, scenario.rows, [](std::int64_t id) {
            return std::array<Value, 3>{Value{text_key(id)}, Value{id}, Value{payload(id)}};
        });
    } else {
        insert_range<3>(owner, "sample", 1, scenario.rows, fixture_row);
        if (scenario.workload == "analytic") {
            insert_range<2>(owner, "dimension", 0, kGroups, [](std::int64_t id) {
                return std::array<Value, 2>{Value{id}, Value{id % kTiers}};
            });
            insert_range<2>(owner, "tier", 0, kTiers,
                            [](std::int64_t id) { return std::array<Value, 2>{Value{id}, Value{id * 7}}; });
        }
    }
    setup.load_ns = elapsed(loaded);
    const auto committed = Clock::now();
    durable_commit(owner);
    setup.commit_ns = elapsed(committed);
    if constexpr (std::is_same_v<Engine, Native>) {
        if (scenario.engine == "consolidated") {
            const auto consolidated = Clock::now();
            take(owner.consolidate());
            setup.consolidate_ns = elapsed(consolidated);
        }
    }
    return setup;
}

/// The timer includes the durable boundary. Verification reads are separate observations.
template <WorkloadEngine Engine>
void mutate(Engine& owner, Samples& samples, std::string_view name, std::string_view sql,
            std::span<const Value> args, std::int64_t affected) {
    const auto started = Clock::now();
    take(begin(owner));
    const auto execute_started = Clock::now();
    take(owner.execute(sql, args));
    const auto execute_ns = elapsed(execute_started);
    check_changes(owner, affected);
    const auto commit_started = Clock::now();
    durable_commit(owner);
    const auto commit_ns = elapsed(commit_started);
    const auto total_ns = elapsed(started);
    record(samples, name, total_ns, affected);
    record(samples, std::string(name) + "_execute", execute_ns, affected);
    record(samples, std::string(name) + "_commit_checkpoint", commit_ns, affected);
}

void verify_facts(const QueryResult& result, std::int64_t first, std::int64_t count,
                  std::span<const std::int64_t> scores, bool ordered) {
    shape(result, count, 3);
    std::vector<bool> seen(static_cast<std::size_t>(count));
    std::int64_t expected_id = first;
    for (const auto& row : result.rows) {
        row_width(row, 3);
        const auto id = integer(row, 0);
        require(id >= first && id < first + count && id > 0 && std::cmp_less_equal(id, scores.size()),
                "projection returned an identity outside its oracle range");
        const auto index = static_cast<std::size_t>(id - first);
        require(!seen[index] && (!ordered || id == expected_id) &&
                    integer(row, 1) == scores[static_cast<std::size_t>(id - 1)] &&
                    integer(row, 2) == bucket(id),
                "projection differs from its fact oracle");
        seen[index] = true;
        ++expected_id;
    }
}

std::vector<std::int64_t> fixture_scores(std::int64_t rows) {
    std::vector<std::int64_t> values;
    values.reserve(static_cast<std::size_t>(rows));
    for (std::int64_t id = 1; id <= rows; ++id) {
        values.push_back(score(id));
    }
    return values;
}

template <WorkloadEngine Engine>
void expect_range(Engine& owner, std::int64_t first, std::int64_t count,
                  std::span<const std::int64_t> scores) {
    const std::array<Value, 2> bounds{Value{first}, Value{first + count}};
    const auto result = take(owner.query("SELECT id,score,bucket FROM sample WHERE id >= ? AND id < ? "
                                         "ORDER BY id",
                                         bounds));
    verify_facts(result, first, count, scores, true);
}

template <WorkloadEngine Engine> void expect_absent(Engine& owner, std::int64_t first, std::int64_t end) {
    const std::array<Value, 2> bounds{Value{first}, Value{end}};
    const auto result = take(owner.query("SELECT id FROM sample WHERE id >= ? AND id < ?", bounds));
    shape(result, 0, 1);
}

template <WorkloadEngine Engine> void crud(Engine& owner, const Options& scenario, Samples& samples) {
    const auto batch = std::min(kBatchRows, scenario.rows);
    auto scores = fixture_scores(scenario.rows);
    const auto batch_sql = insert_sql("sample", batch, 3);
    for (std::int64_t iteration = 0; iteration < scenario.operations; ++iteration) {
        const auto id = choose_id(scenario, iteration);
        const auto replacement = 1'000'000 + iteration;
        const std::array<Value, 2> update{Value{replacement}, Value{id}};
        mutate(owner, samples, "single_update", "UPDATE sample SET score = ? WHERE id = ?", update, 1);
        scores[static_cast<std::size_t>(id - 1)] = replacement;
        expect_range(owner, id, 1, scores);

        const auto inserted_id = scenario.rows + 1 + iteration * (batch + 1);
        const auto row = fixture_row(inserted_id);
        mutate(owner, samples, "single_insert", "INSERT INTO sample VALUES (?,?,?)", row, 1);
        const std::array<Value, 1> inserted_key{Value{inserted_id}};
        const auto point = take(owner.query("SELECT id,score,bucket FROM sample WHERE id = ?", inserted_key));
        shape(point, 1, 3);
        row_width(point.rows.front(), 3);
        require(std::ranges::equal(point.rows.front().values, row), "inserted point differs from its oracle");
        mutate(owner, samples, "single_delete", "DELETE FROM sample WHERE id = ?", inserted_key, 1);
        expect_absent(owner, inserted_id, inserted_id + 1);

        const auto first = 1 + iteration % (scenario.rows - batch + 1);
        const auto batch_replacement = -1'000'000 - iteration;
        const std::array<Value, 3> update_bounds{Value{batch_replacement}, Value{first},
                                                 Value{first + batch}};
        mutate(owner, samples, "batch_update", "UPDATE sample SET score = ? WHERE id >= ? AND id < ?",
               update_bounds, batch);
        for (auto current = first; current < first + batch; ++current) {
            scores[static_cast<std::size_t>(current - 1)] = batch_replacement;
        }
        expect_range(owner, first, batch, scores);

        const auto batch_start = inserted_id + 1;
        const auto batch_end = batch_start + batch;
        std::vector<Value> inserts;
        inserts.reserve(static_cast<std::size_t>(batch) * 3);
        for (auto current = batch_start; current < batch_end; ++current) {
            const auto cells = fixture_row(current);
            inserts.insert(inserts.end(), cells.begin(), cells.end());
        }
        mutate(owner, samples, "batch_insert", batch_sql, inserts, batch);
        const std::array<Value, 2> delete_bounds{Value{batch_start}, Value{batch_end}};
        const auto inserted = take(owner.query("SELECT id,score,bucket FROM sample WHERE id >= ? AND id < ? "
                                               "ORDER BY id",
                                               delete_bounds));
        shape(inserted, batch, 3);
        for (std::int64_t index = 0; index < batch; ++index) {
            const auto& actual = inserted.rows[static_cast<std::size_t>(index)];
            row_width(actual, 3);
            const auto expected = fixture_row(batch_start + index);
            require(std::ranges::equal(actual.values, expected), "batch insertion differs from its oracle");
        }
        mutate(owner, samples, "batch_delete", "DELETE FROM sample WHERE id >= ? AND id < ?", delete_bounds,
               batch);
        expect_absent(owner, batch_start, batch_end);
    }
    verify_facts(take(owner.query("SELECT id,score,bucket FROM sample")), 1, scenario.rows, scores, false);
}

std::vector<std::int64_t> score_order(std::int64_t rows) {
    std::vector<std::int64_t> ids(static_cast<std::size_t>(rows));
    std::iota(ids.begin(), ids.end(), std::int64_t{1});
    std::ranges::sort(ids, [](std::int64_t left, std::int64_t right) {
        if (score(left) != score(right)) {
            return score(left) > score(right);
        }
        return left < right;
    });
    return ids;
}

template <WorkloadEngine Engine, std::invocable<const QueryResult&> Check>
void read(Engine& owner, Samples& samples, std::string_view name, std::string_view sql,
          std::span<const Value> args, std::int64_t output_rows, Check check) {
    const auto started = Clock::now();
    const auto result = take(owner.query(sql, args));
    const auto ns = elapsed(started);
    require(std::cmp_equal(result.rows.size(), output_rows), "unexpected read output cardinality");
    check(result);
    record(samples, name, ns, output_rows);
}

template <WorkloadEngine Engine> void analytic(Engine& owner, const Options& scenario, Samples& samples) {
    const auto scores = fixture_scores(scenario.rows);
    const auto sorted = score_order(scenario.rows);
    const auto window_rows = std::min(kWindowRows, scenario.rows);
    const auto window_sorted = score_order(window_rows);
    std::vector<std::int64_t> ranks(static_cast<std::size_t>(window_rows));
    for (std::int64_t index = 0; index < window_rows; ++index) {
        const auto id = window_sorted[static_cast<std::size_t>(index)];
        ranks[static_cast<std::size_t>(id - 1)] = index + 1;
    }
    std::array<std::int64_t, kGroups> counts{};
    std::array<std::int64_t, kGroups> sums{};
    for (std::int64_t id = 1; id <= scenario.rows; ++id) {
        const auto group = static_cast<std::size_t>(bucket(id));
        ++counts[group];
        sums[group] += score(id);
    }
    for (std::int64_t iteration = 0; iteration < scenario.operations; ++iteration) {
        read(owner, samples, "full_scan", "SELECT id,score,bucket FROM sample", {}, scenario.rows,
             [&](const QueryResult& output) { verify_facts(output, 1, scenario.rows, scores, false); });
        read(owner, samples, "non_indexed_order", "SELECT id,score,bucket FROM sample ORDER BY score DESC,id",
             {}, scenario.rows, [&](const QueryResult& output) {
                 shape(output, scenario.rows, 3);
                 for (std::size_t index = 0; index < sorted.size(); ++index) {
                     const auto id = sorted[index];
                     const auto& row = output.rows[index];
                     row_width(row, 3);
                     require(integer(row, 0) == id && integer(row, 1) == score(id) &&
                                 integer(row, 2) == bucket(id),
                             "ordered projection differs from its sorting oracle");
                 }
             });
        read(owner, samples, "grouped_join",
             "SELECT d.id,COUNT(*),SUM(s.score) FROM sample s JOIN dimension d ON s.bucket=d.id "
             "GROUP BY d.id ORDER BY d.id",
             {}, kGroups, [&](const QueryResult& output) {
                 shape(output, kGroups, 3);
                 for (std::size_t group = 0; group < counts.size(); ++group) {
                     const auto& row = output.rows[group];
                     row_width(row, 3);
                     require(std::cmp_equal(integer(row, 0), group) && integer(row, 1) == counts[group] &&
                                 integer(row, 2) == sums[group],
                             "joined aggregation differs from its oracle");
                 }
             });
        const auto first = choose_id(scenario, iteration);
        const auto end = std::min(first + kBatchRows, scenario.rows + 1);
        const std::array<Value, 2> join_bounds{Value{first}, Value{end}};
        read(
            owner, samples, "three_table_join",
            "SELECT s.id,d.factor,t.factor FROM (SELECT id,bucket FROM sample WHERE id >= ? AND id < ?) AS s "
            "JOIN dimension d ON s.bucket=d.id JOIN tier t ON d.factor=t.id ORDER BY s.id",
            join_bounds, end - first, [&](const QueryResult& output) {
                shape(output, end - first, 3);
                for (std::int64_t index = 0; index < end - first; ++index) {
                    const auto id = first + index;
                    const auto factor = bucket(id) % kTiers;
                    const auto& row = output.rows[static_cast<std::size_t>(index)];
                    row_width(row, 3);
                    require(integer(row, 0) == id && integer(row, 1) == factor &&
                                integer(row, 2) == factor * 7,
                            "three-table join differs from its oracle");
                }
            });
        const std::array<Value, 1> window_limit{Value{window_rows}};
        read(owner, samples, "window_rank",
             "SELECT id,ROW_NUMBER() OVER(ORDER BY score DESC,id) FROM sample WHERE id <= ? ORDER BY id",
             window_limit, window_rows, [&](const QueryResult& output) {
                 shape(output, window_rows, 2);
                 for (std::size_t index = 0; index < ranks.size(); ++index) {
                     const auto& row = output.rows[index];
                     row_width(row, 2);
                     require(std::cmp_equal(integer(row, 0), index + 1) && integer(row, 1) == ranks[index],
                             "window rank differs from its sorting oracle");
                 }
             });
    }
}

void verify_text_row(const Row& row, std::int64_t id, std::string_view expected) {
    row_width(row, 3);
    require(text(row, 0) == text_key(id) && integer(row, 1) == id && text(row, 2) == expected,
            "text row differs from its byte oracle");
}

template <WorkloadEngine Engine>
void text_workload(Engine& owner, const Options& scenario, Samples& samples) {
    for (std::int64_t iteration = 0; iteration < scenario.operations; ++iteration) {
        const auto id = choose_id(scenario, iteration);
        const std::array<Value, 1> key{Value{text_key(id)}};
        read(owner, samples, "text_point_hit", "SELECT token,id,payload FROM text_rows WHERE token = ?", key,
             1, [&](const QueryResult& output) {
                 shape(output, 1, 3);
                 verify_text_row(output.rows.front(), id, payload(id));
             });
        const std::array<Value, 1> miss{Value{"missing" + std::to_string(iteration)}};
        read(owner, samples, "text_point_miss", "SELECT token,id,payload FROM text_rows WHERE token = ?",
             miss, 0, [](const QueryResult& output) { shape(output, 0, 3); });
        const auto end = std::min(id + kBatchRows, scenario.rows + 1);
        const std::array<Value, 2> bounds{Value{text_key(id)}, Value{text_key(end)}};
        read(owner, samples, "text_range",
             "SELECT token,id,payload FROM text_rows WHERE token >= ? AND token < ? ORDER BY token", bounds,
             end - id, [&](const QueryResult& output) {
                 shape(output, end - id, 3);
                 for (std::int64_t index = 0; index < end - id; ++index) {
                     verify_text_row(output.rows[static_cast<std::size_t>(index)], id + index,
                                     payload(id + index));
                 }
             });
        const std::array<Value, 1> equal{Value{payload(id)}};
        read(owner, samples, "text_non_indexed_equal",
             "SELECT token,id,payload FROM text_rows WHERE payload = ?", equal, 1,
             [&](const QueryResult& output) {
                 shape(output, 1, 3);
                 verify_text_row(output.rows.front(), id, payload(id));
             });
        const auto group = bucket(id);
        const std::array<Value, 1> pattern{Value{"p" + std::to_string(group) + "%"}};
        const auto first = group == 0 ? kGroups : group;
        const auto matches = 1 + (scenario.rows - first) / kGroups;
        read(owner, samples, "text_non_indexed_like",
             "SELECT token,id,payload FROM text_rows WHERE payload LIKE ? ORDER BY id", pattern, matches,
             [&](const QueryResult& output) {
                 shape(output, matches, 3);
                 for (std::int64_t index = 0; index < matches; ++index) {
                     const auto match = first + index * kGroups;
                     verify_text_row(output.rows[static_cast<std::size_t>(index)], match, payload(match));
                 }
             });
    }
    std::vector<std::int64_t> updates(static_cast<std::size_t>(scenario.rows), -1);
    for (std::int64_t iteration = 0; iteration < scenario.operations; ++iteration) {
        const auto id = choose_id(scenario, iteration);
        const auto replacement = updated_payload(id, iteration);
        const std::array<Value, 2> args{Value{replacement}, Value{text_key(id)}};
        mutate(owner, samples, "text_update", "UPDATE text_rows SET payload = ? WHERE token = ?", args, 1);
        const std::array<Value, 1> key{Value{text_key(id)}};
        const auto output = take(owner.query("SELECT token,id,payload FROM text_rows WHERE token = ?", key));
        shape(output, 1, 3);
        verify_text_row(output.rows.front(), id, replacement);
        updates[static_cast<std::size_t>(id - 1)] = iteration;
    }
    const auto output = take(owner.query("SELECT token,id,payload FROM text_rows"));
    shape(output, scenario.rows, 3);
    std::vector<bool> seen(static_cast<std::size_t>(scenario.rows));
    for (const auto& row : output.rows) {
        const auto id = integer(row, 1);
        require(id > 0 && id <= scenario.rows, "text identity outside its oracle");
        const auto index = static_cast<std::size_t>(id - 1);
        require(!seen[index], "duplicate text identity");
        seen[index] = true;
        verify_text_row(row, id, updates[index] < 0 ? payload(id) : updated_payload(id, updates[index]));
    }
}

std::uintmax_t size_if_present(const std::filesystem::path& path) {
    return std::filesystem::exists(path) ? std::filesystem::file_size(path) : 0;
}

void emit_samples(std::ostream& out, const Samples& samples) {
    out << ",\"samples\":{";
    bool first = true;
    for (const auto& [name, series] : samples) {
        if (!std::exchange(first, false)) {
            out << ',';
        }
        out << '"' << name << "\":[";
        bool first_sample = true;
        for (const auto ns : series.ns) {
            if (!std::exchange(first_sample, false)) {
                out << ',';
            }
            out << ns;
        }
        out << ']';
    }
    out << "},\"checked_rows\":{";
    first = true;
    for (const auto& [name, series] : samples) {
        if (!std::exchange(first, false)) {
            out << ',';
        }
        out << '"' << name << "\":" << series.checked_rows;
    }
    out << '}';
}

template <WorkloadEngine Engine> Engine open(const Options& scenario) {
    if constexpr (std::is_same_v<Engine, Native>) {
        return take(Engine::open(scenario.file.string(), false, false));
    } else {
        return take(Engine::open(scenario.file.string(), true));
    }
}

template <WorkloadEngine Engine> void observe(const Options& scenario) {
    const auto setup_started = Clock::now();
    auto owner = open<Engine>(scenario);
    const auto setup = seed(owner, scenario, elapsed(setup_started));
    const auto setup_ns = elapsed(setup_started);
    const auto before = take(glifistore::bench::capture_metrics());
    const auto started = Clock::now();
    Samples samples;
    if (scenario.workload == "crud") {
        crud(owner, scenario, samples);
    } else if (scenario.workload == "analytic") {
        analytic(owner, scenario, samples);
    } else {
        text_workload(owner, scenario, samples);
    }
    const auto count_sql =
        scenario.workload == "text" ? "SELECT COUNT(*) FROM text_rows" : "SELECT COUNT(*) FROM sample";
    require(scalar(take(owner.query(count_sql))) == scenario.rows, "final workload cardinality differs");
    const auto wall_ns = elapsed(started);
    const auto after = take(glifistore::bench::capture_metrics());
    const auto wal = scenario.file.string() + (std::is_same_v<Engine, Reference> ? "-wal" : ".wal");
    const auto main_bytes = size_if_present(scenario.file);
    const auto wal_bytes = size_if_present(wal);
    require(main_bytes > 0 && wal_bytes == 0,
            "workload ended without its expected durable file or WAL retirement");
    std::ostringstream out;
    out << "{\"status\":\"ok\",\"oracle\":\"verified\",\"engine\":\"" << scenario.engine
        << "\",\"workload\":\"" << scenario.workload << "\",\"rows\":" << scenario.rows
        << ",\"operations\":" << scenario.operations << ",\"setup_ns\":" << setup_ns
        << ",\"setup_open_ns\":" << setup.open_ns << ",\"setup_load_ns\":" << setup.load_ns
        << ",\"setup_commit_ns\":" << setup.commit_ns << ",\"consolidate_ns\":" << setup.consolidate_ns
        << ",\"main_bytes\":" << main_bytes << ",\"wal_bytes\":" << wal_bytes;
    if constexpr (std::is_same_v<Engine, Reference>) {
        const auto& settings = owner.settings();
        out << ",\"reference_version\":\"" << Reference::version()
            << "\",\"reference_settings\":{\"journal_mode\":\"" << settings.journal_mode
            << "\",\"variable_limit\":" << settings.variable_limit;
        for (const auto& [name, value] : settings.pragmas) {
            out << ",\"" << name << "\":" << value;
        }
        out << '}';
    }
    emit_samples(out, samples);
    out << ",\"process_metrics\":";
    take(glifistore::bench::write_process_metrics(out, before, after, wall_ns));
    out << "}\n";
    require(static_cast<bool>(out), "cannot encode workload observation");
    std::cout << out.str();
}

} // namespace

int main(int argc, char** argv) try {
    const auto scenario = options(argc, argv);
    if (scenario.engine == "reference") {
        observe<Reference>(scenario);
    } else {
        observe<Native>(scenario);
    }
    return std::cout ? 0 : 1;
} catch (const std::exception& error) {

    std::cerr << "Extended workload observation failed: " << error.what() << '\n';
    return 1;
}
