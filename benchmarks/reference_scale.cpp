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
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace {

using glifistore::Database;
using glifistore::ErrorCode;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Transaction;
using glifistore::Value;
using glifistore::bench::Reference;
using glifistore::bench::ReferenceSettings;
using glifistore::platform::BenchmarkResidentMemory;
using Clock = std::chrono::steady_clock;
using Nanoseconds = std::chrono::nanoseconds;

constexpr std::int64_t kMaxRows = 1'000'000;
constexpr std::int64_t kShardRows = 33'000;
constexpr std::int64_t kMaxColumns = 30;
constexpr std::int64_t kBatchRows = 32;
constexpr std::int64_t kPageRows = 128;
constexpr std::int64_t kJoinRows = 16;
constexpr std::size_t kWarmRuns = 5;
constexpr std::size_t kCountWorkload = 0;
constexpr std::size_t kPointWorkload = 3;
constexpr std::string_view kCount = "SELECT COUNT(*) FROM sample";
constexpr std::string_view kSum = "SELECT SUM(v1) FROM sample WHERE v1 >= ?";
constexpr std::string_view kGroups = "SELECT v2, COUNT(*) FROM sample GROUP BY v2 ORDER BY v2";
constexpr std::string_view kPoint = "SELECT * FROM sample WHERE id = ?";
constexpr std::string_view kPage = "SELECT * FROM sample WHERE id >= ? AND id < ? ORDER BY id";
constexpr std::string_view kJoin =
    "SELECT a.id,b.v1 FROM (SELECT id FROM sample WHERE id >= ? AND id < ?) AS a "
    "INNER JOIN (SELECT id,v1 FROM sample WHERE id >= ? AND id < ?) AS b ON a.id=b.id ORDER BY a.id";
constexpr std::string_view kUpdate = "UPDATE sample SET v1 = ? WHERE id = ?";
static_assert(Clock::is_steady);
static_assert(kShardRows * kMaxColumns <= glifistore::detail::kMaxCells);
static_assert(kShardRows <= glifistore::detail::kMaxRows);
static_assert(kMaxRows * (kMaxColumns + 3) < std::numeric_limits<std::int64_t>::max());

struct Options {
    std::string_view engine;
    std::string_view mode;
    std::string_view layout;
    std::int64_t rows;
    std::int64_t columns;
    std::string_view prefix;
    bool capacity_witness = false;
    bool paged_consolidation = false;
    bool one_worker = false;
};

struct Phase {
    std::int64_t ns = 0;
    BenchmarkResidentMemory memory;
};

struct QueryMeasurement {
    std::array<std::int64_t, kWarmRuns + 1> ns{};
    std::size_t rows = 0;
    std::uint64_t digest = 0;
};

constexpr std::array<std::string_view, 6> kWorkloads{"count", "filtered_sum", "grouped_count",
                                                     "point", "wide_page",    "equi_join"};

struct Observation {
    std::int64_t shards = 0;
    std::int64_t committed_rows = 0;
    std::optional<std::int64_t> accepted_before_rejection;
    std::string limit_reason;
    std::optional<Phase> open, load, commit, checkpoint, consolidate, rollback, reopen;
    std::array<QueryMeasurement, kWorkloads.size()> queries{};
    std::optional<ReferenceSettings> settings;
    std::uintmax_t main_bytes = 0;
    std::uintmax_t wal_bytes = 0;
    BenchmarkResidentMemory memory;
};

/// Converts a fixture failure into an aborted, unpublished process observation.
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

std::int64_t number(std::string_view text, std::int64_t minimum, std::int64_t maximum) {
    std::int64_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && value >= minimum &&
                value <= maximum,
            "benchmark dimension outside admitted bounds");
    return value;
}

Options options(int argc, char** argv) {
    require(argc >= 7 && argc <= 10, "expected engine mode layout rows columns scratch-prefix "
                                     "[--capacity] [--paged-consolidation] [--one-worker]");
    Options result{argv[1], argv[2], argv[3], number(argv[4], 1, kMaxRows), number(argv[5], 3, kMaxColumns),
                   argv[6]};
    for (int index = 7; index < argc; ++index) {
        const std::string_view flag{argv[index]};
        if (flag == "--capacity" && !result.capacity_witness) {
            result.capacity_witness = true;
        } else if (flag == "--paged-consolidation" && !result.paged_consolidation) {
            result.paged_consolidation = true;
        } else if (flag == "--one-worker" && !result.one_worker) {
            result.one_worker = true;
        } else {
            require(false, "unknown or repeated scale option");
        }
    }
    require(result.engine == "delta" || result.engine == "consolidated" || result.engine == "reference",
            "unknown benchmark engine");
    require(result.mode == "memory" || result.mode == "durable", "unknown benchmark medium");
    require(result.layout == "single" || result.layout == "partitioned", "unknown benchmark layout");
    require(!result.prefix.empty(), "scratch prefix is empty");
    if (result.capacity_witness) {
        require(result.engine != "reference" && result.mode == "durable" && result.layout == "single" &&
                    result.rows == kMaxRows && result.columns == kMaxColumns,
                "capacity witness requires the native single durable 1000000 by 30 fixture");
    }
    if (result.paged_consolidation) {
        require(result.engine == "consolidated" && result.mode == "durable",
                "paged consolidation requires the native consolidated durable fixture");
    }
    require(!result.one_worker || result.paged_consolidation,
            "the single participant control requires paged consolidation");
    return result;
}

std::int64_t elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<Nanoseconds>(Clock::now() - start).count();
}

void stamp(std::optional<Phase>& phase, Clock::time_point start) {
    const auto ns = elapsed(start);
    if (!phase) {
        phase.emplace();
    }
    phase->ns += ns;
    phase->memory = take(glifistore::platform::benchmark_resident_memory());
}

std::int64_t cell(std::int64_t id, std::int64_t column) {
    if (column == 0) {
        return id;
    }
    if (column == 1) {
        return id % 997 - 498;
    }
    if (column == 2) {
        return id % 8;
    }
    return (id * (column + 3) + column * 17) % 8191 - 4095;
}

void append_row(std::vector<std::int64_t>& values, std::int64_t id, std::int64_t columns) {
    for (std::int64_t column = 0; column < columns; ++column) {
        values.push_back(cell(id, column));
    }
}

std::string schema(std::int64_t columns) {
    std::string sql = "CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL";
    for (std::int64_t column = 1; column < columns; ++column) {
        sql += ",v" + std::to_string(column) + " BIGINT NOT NULL";
    }
    sql += ')';
    return sql;
}

std::string insert_sql(std::int64_t rows, std::int64_t columns) {
    std::string row = "(?";
    for (std::int64_t column = 1; column < columns; ++column) {
        row += ",?";
    }
    row += ')';
    std::string sql = "INSERT INTO sample VALUES ";
    for (std::int64_t index = 0; index < rows; ++index) {
        if (index != 0) {
            sql += ',';
        }
        sql += row;
    }
    return sql;
}

/// Present the same checked operations to the fixture through the public GlifiStore API.
class Native {
  public:
    [[nodiscard]] static Result<Native> open(std::string_view path, bool paged_consolidation,
                                             bool one_worker) {
        auto database = Database::open(
            path, {.max_workers = one_worker ? 1U : 0U, .enable_paged_consolidation = paged_consolidation});
        if (!database) {
            return std::unexpected(std::move(database.error()));
        }
        return Native{std::move(*database)};
    }

    [[nodiscard]] Result<void> begin() {
        auto transaction = database_.begin_transaction();
        if (!transaction) {
            return std::unexpected(std::move(transaction.error()));
        }
        transaction_.emplace(std::move(*transaction));
        return {};
    }

    [[nodiscard]] Result<void> commit() {
        auto result = transaction_->commit();
        transaction_.reset();
        return result;
    }

    [[nodiscard]] Result<void> rollback() {
        transaction_->rollback();
        transaction_.reset();
        return {};
    }

    [[nodiscard]] Result<void> consolidate() {
        return database_.consolidate();
    }

    [[nodiscard]] Result<void> execute(std::string_view sql, std::span<const Value> args = {}) {
        auto result = transaction_ ? transaction_->execute(sql, args) : database_.execute(sql, args);
        if (!result) {
            return std::unexpected(std::move(result.error()));
        }
        changed_rows_ = result->affected_rows;
        return {};
    }

    std::uint64_t changes() const noexcept {
        return changed_rows_;
    }

    [[nodiscard]] Result<QueryResult> query(std::string_view sql, std::span<const Value> args = {}) {
        return transaction_ ? transaction_->query(sql, args) : database_.query(sql, args);
    }

  private:
    explicit Native(Database database) : database_(std::move(database)) {}

    Database database_;
    std::optional<Transaction> transaction_;
    std::uint64_t changed_rows_ = 0;
};

template <class Engine> [[nodiscard]] Result<void> begin(Engine& owner) {
    if constexpr (std::is_same_v<Engine, Native>) {
        return owner.begin();
    } else {
        return owner.execute("BEGIN");
    }
}

template <class Engine> [[nodiscard]] Result<void> commit(Engine& owner) {
    if constexpr (std::is_same_v<Engine, Native>) {
        return owner.commit();
    } else {
        return owner.execute("COMMIT");
    }
}

template <class Engine> [[nodiscard]] Result<void> rollback(Engine& owner) {
    if constexpr (std::is_same_v<Engine, Native>) {
        return owner.rollback();
    } else {
        return owner.execute("ROLLBACK");
    }
}

/// Keep only the next bind batch and enforce the expected row/cell rejection at its first row.
template <class Engine>
std::optional<std::string> load(Engine& owner, std::int64_t first, std::int64_t count, std::int64_t columns,
                                std::int64_t allowed, std::int64_t& accepted) {
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(kBatchRows * columns));
    const auto full_sql = insert_sql(kBatchRows, columns);
    for (accepted = 0; accepted < count;) {
        const auto room = accepted < allowed ? allowed - accepted : 1;
        const auto batch = std::min({kBatchRows, count - accepted, room});
        values.clear();
        for (auto index = accepted; index < accepted + batch; ++index) {
            for (std::int64_t column = 0; column < columns; ++column) {
                values.emplace_back(cell(first + index, column));
            }
        }
        const auto sql = batch == kBatchRows ? std::string{} : insert_sql(batch, columns);
        auto inserted = owner.execute(batch == kBatchRows ? full_sql : sql, values);
        if (!inserted) {
            const std::string_view expected = allowed == glifistore::detail::kMaxRows
                                                  ? "table exceeds row limit"
                                                  : "table exceeds row or cell limit";
            require(accepted == allowed && inserted.error().code == ErrorCode::limit &&
                        inserted.error().message == expected,
                    inserted.error().message);
            return std::move(inserted.error().message);
        }
        require(accepted < allowed, "fixture unexpectedly crossed its expected capacity limit");
        accepted += batch;
    }
    return std::nullopt;
}

std::int64_t integer(const glifistore::Row& row, std::size_t index) {
    return take(row.get<std::int64_t>(index)).get();
}

std::int64_t scalar(QueryResult result) {
    require(result.rows.size() == 1 && result.rows.front().values.size() == 1,
            "unexpected scalar result shape");
    return integer(result.rows.front(), 0);
}

void append_result(std::vector<std::int64_t>& out, QueryResult result, std::size_t width) {
    require(result.columns.size() == width, "unexpected projected column count");
    for (const auto& row : result.rows) {
        require(row.values.size() == width, "unexpected projected row width");
        for (std::size_t index = 0; index < width; ++index) {
            out.push_back(integer(row, index));
        }
    }
}

std::uint64_t digest(std::span<const std::int64_t> values) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const auto value : values) {
        auto bits = static_cast<std::uint64_t>(value);
        for (int byte = 0; byte < 8; ++byte) {
            hash = (hash ^ (bits & 255U)) * 1099511628211ULL;
            bits >>= 8U;
        }
    }
    return hash;
}

struct QueryFixture {
    std::int64_t point;
    std::int64_t page_start;
    std::int64_t join_start;
    std::int64_t page_end;
    std::int64_t join_end;
    std::int64_t columns;
    std::int64_t shard_rows;
    std::array<std::vector<std::int64_t>, kWorkloads.size()> expected;
};

QueryFixture fixture(const Options& scenario, std::int64_t shard_rows) {
    const auto point = scenario.rows / 2 + 1;
    const auto page_start = scenario.layout == "partitioned" && scenario.rows > shard_rows
                                ? shard_rows - kPageRows / 2 + 1
                                : std::max<std::int64_t>(1, point - kPageRows / 2);
    QueryFixture result{point,
                        page_start,
                        std::max<std::int64_t>(1, std::min(shard_rows, scenario.rows) / 2),
                        std::min(page_start + kPageRows, scenario.rows + 1),
                        0,
                        scenario.columns,
                        shard_rows,
                        {}};
    result.join_end = std::min(result.join_start + kJoinRows, scenario.rows + 1);
    result.expected[kCountWorkload] = {scenario.rows};
    append_row(result.expected[kPointWorkload], point, scenario.columns);
    if (scenario.capacity_witness) {
        return result;
    }
    std::int64_t sum = 0;
    std::array<std::int64_t, 8> groups{};
    for (std::int64_t id = 1; id <= scenario.rows; ++id) {
        sum += std::max<std::int64_t>(0, cell(id, 1));
        ++groups[static_cast<std::size_t>(id % 8)];
    }
    result.expected[1] = {sum};
    for (std::size_t group = 0; group < groups.size(); ++group) {
        if (groups[group] != 0) {
            result.expected[2].push_back(static_cast<std::int64_t>(group));
            result.expected[2].push_back(groups[group]);
        }
    }
    for (auto id = page_start; id < result.page_end; ++id) {
        append_row(result.expected[4], id, scenario.columns);
    }
    for (auto id = result.join_start; id < result.join_end; ++id) {
        result.expected[5].push_back(id);
        result.expected[5].push_back(cell(id, 1));
    }
    return result;
}

template <class Engine> std::int64_t total_rows(std::span<Engine> owners) {
    std::int64_t total = 0;
    for (auto& owner : owners) {
        total += scalar(take(owner.query(kCount)));
    }
    return total;
}

template <class Engine>
std::vector<std::int64_t> read_workload(std::span<Engine> owners, const QueryFixture& data,
                                        std::size_t workload) {
    std::vector<std::int64_t> values;
    switch (workload) {
    case 0:
        values.push_back(total_rows(owners));
        break;
    case 1: {
        const std::array<Value, 1> args{std::int64_t{0}};
        std::int64_t sum = 0;
        for (auto& owner : owners) {
            const auto part = take(owner.query(kSum, args));
            require(part.rows.size() == 1 && part.rows.front().values.size() == 1,
                    "unexpected sum result shape");
            const auto& value = part.rows.front().values.front();
            if (!std::holds_alternative<std::monostate>(value)) {
                sum += integer(part.rows.front(), 0);
            }
        }
        values.push_back(sum);
        break;
    }
    case 2: {
        std::array<std::int64_t, 8> groups{};
        for (auto& owner : owners) {
            const auto part = take(owner.query(kGroups));
            for (const auto& row : part.rows) {
                const auto group = integer(row, 0);
                require(group >= 0 && group < std::ssize(groups), "unexpected group key");
                groups[static_cast<std::size_t>(group)] += integer(row, 1);
            }
        }
        for (std::size_t group = 0; group < groups.size(); ++group) {
            if (groups[group] != 0) {
                values.push_back(static_cast<std::int64_t>(group));
                values.push_back(groups[group]);
            }
        }
        break;
    }
    case 3: {
        const std::array<Value, 1> args{data.point};
        const auto shard = static_cast<std::size_t>((data.point - 1) / data.shard_rows);
        append_result(values, take(owners[shard].query(kPoint, args)),
                      static_cast<std::size_t>(data.columns));
        break;
    }
    case 4: {
        const std::array<Value, 2> args{data.page_start, data.page_end};
        const auto first = (data.page_start - 1) / data.shard_rows;
        const auto last = (data.page_end - 2) / data.shard_rows;
        for (auto shard = first; shard <= last; ++shard) {
            append_result(values, take(owners[static_cast<std::size_t>(shard)].query(kPage, args)),
                          static_cast<std::size_t>(data.columns));
        }
        break;
    }
    case 5: {
        const std::array<Value, 4> args{data.join_start, data.join_end, data.join_start, data.join_end};
        append_result(values, take(owners.front().query(kJoin, args)), 2);
        break;
    }
    default:
        throw std::runtime_error("unknown benchmark workload");
    }
    return values;
}

bool includes_workload(const Options& scenario, std::size_t workload) noexcept {
    return !scenario.capacity_witness || workload == kCountWorkload || workload == kPointWorkload;
}

template <class Engine>
void read_queries(std::span<Engine> owners, const Options& scenario, const QueryFixture& data,
                  Observation& observation) {
    const auto columns = static_cast<std::size_t>(data.columns);
    const std::array widths{std::size_t{1}, std::size_t{1}, std::size_t{2}, columns, columns, std::size_t{2}};
    for (std::size_t workload = 0; workload < kWorkloads.size(); ++workload) {
        if (!includes_workload(scenario, workload)) {
            continue;
        }
        auto& estimate = observation.queries[workload];
        for (auto& sample : estimate.ns) {
            const auto started = Clock::now();
            const auto values = read_workload(owners, data, workload);
            sample = elapsed(started);
            if (values != data.expected[workload]) {
                throw std::runtime_error("result differs from fixture oracle: " +
                                         std::string(kWorkloads[workload]));
            }
        }
        estimate.rows = data.expected[workload].size() / widths[workload];
        estimate.digest = digest(data.expected[workload]);
    }
}

std::uintmax_t size_if_present(const std::string& path) {
    if (!std::filesystem::exists(path)) {
        return 0;
    }
    return std::filesystem::file_size(path);
}

template <class Engine> Observation observe(const Options& scenario) {
    const bool durable = scenario.mode == "durable";
    const auto open = [&](std::string_view path) {
        if constexpr (std::is_same_v<Engine, Native>) {
            return Engine::open(path, scenario.paged_consolidation, scenario.one_worker);
        } else {
            return Engine::open(path, durable);
        }
    };
    const auto shard_rows = scenario.layout == "single" ? scenario.rows : kShardRows;
    const auto shards = 1 + (scenario.rows - 1) / shard_rows;
    const auto capacity =
        std::is_same_v<Engine, Native>
            ? std::min(static_cast<std::int64_t>(glifistore::detail::kMaxRows),
                       static_cast<std::int64_t>(glifistore::detail::kMaxCells) / scenario.columns)
            : kMaxRows;
    Observation observation;
    observation.shards = shards;
    std::vector<Engine> owners;
    std::vector<std::string> paths;
    owners.reserve(static_cast<std::size_t>(shards));
    paths.reserve(static_cast<std::size_t>(shards));
    const auto create = schema(scenario.columns);
    for (std::int64_t shard = 0; shard < shards; ++shard) {
        const auto path = durable ? std::string(scenario.prefix) + "-" + std::to_string(shard) +
                                        (scenario.capacity_witness ? ".gsdb" : ".db")
                                  : ":memory:";
        require(!durable || !std::filesystem::exists(path), "benchmark needs a fresh scratch database");
        paths.push_back(path);
        auto started = Clock::now();
        auto& owner = owners.emplace_back(take(open(path)));
        take(owner.execute(create));
        stamp(observation.open, started);
        if constexpr (std::is_same_v<Engine, Reference>) {
            if (!observation.settings) {
                observation.settings = owner.settings();
            }
        }
        started = Clock::now();
        take(begin(owner));
        const auto first = shard * shard_rows + 1;
        const auto count = std::min(shard_rows, scenario.rows - first + 1);
        std::int64_t accepted = 0;
        auto rejected = load(owner, first, count, scenario.columns, capacity, accepted);
        stamp(observation.load, started);
        if (rejected) {
            require(!scenario.capacity_witness, *rejected);
            observation.accepted_before_rejection = accepted;
            observation.limit_reason = std::move(*rejected);
            started = Clock::now();
            take(rollback(owner));
            stamp(observation.rollback, started);
            require(scalar(take(owner.query(kCount))) == 0, "rejected insert retained committed rows");
            observation.memory = take(glifistore::platform::benchmark_resident_memory());
            return observation;
        }
        if (scenario.capacity_witness) {
            const std::array<Value, 1> extra{count + 1};
            const auto overflow = owner.execute("INSERT INTO sample (id) VALUES (?)", extra);
            require(!overflow && overflow.error().code == ErrorCode::limit &&
                        overflow.error().message == "table exceeds row limit",
                    "million-row fixture must reject the next row before evaluating its values");
            require(scalar(take(owner.query(kCount))) == count, "rejected row changed the transaction count");
        }
        started = Clock::now();
        take(commit(owner));
        stamp(observation.commit, started);
        observation.committed_rows += count;
        if constexpr (std::is_same_v<Engine, Reference>) {
            if (durable) {
                started = Clock::now();
                take(owner.checkpoint());
                stamp(observation.checkpoint, started);
            }
        }
    }
    if constexpr (std::is_same_v<Engine, Native>) {
        if (scenario.engine == "consolidated") {
            for (auto& owner : owners) {
                const auto started = Clock::now();
                take(owner.consolidate());
                stamp(observation.consolidate, started);
            }
        }
    }
    const auto data = fixture(scenario, shard_rows);
    read_queries(std::span(owners), scenario, data, observation);
    auto& owner = owners[static_cast<std::size_t>((data.point - 1) / shard_rows)];
    const auto started = Clock::now();
    take(begin(owner));
    const std::array<Value, 2> change{std::int64_t{-1'000'000}, data.point};
    take(owner.execute(kUpdate, change));
    require(owner.changes() == 1, "rollback witness must stage exactly one change");
    if (scenario.capacity_witness) {
        auto expected = data.expected[kPointWorkload];
        expected[1] = std::get<std::int64_t>(change[0]);
        require(read_workload(std::span(owners), data, kPointWorkload) == expected,
                "transaction SELECT must observe its staged update");
    }
    take(rollback(owner));
    stamp(observation.rollback, started);
    require(read_workload(std::span(owners), data, kPointWorkload) == data.expected[kPointWorkload],
            "rollback changed the point");
    if (durable) {
        for (const auto& path : paths) {
            observation.main_bytes += size_if_present(path);
            observation.wal_bytes +=
                size_if_present(path + (std::is_same_v<Engine, Reference> ? "-wal" : ".wal"));
        }
        const auto reopen_started = Clock::now();
        owners.clear();
        for (const auto& path : paths) {
            owners.emplace_back(take(open(path)));
        }
        stamp(observation.reopen, reopen_started);
        require(total_rows(std::span(owners)) == scenario.rows &&
                    read_workload(std::span(owners), data, kPointWorkload) == data.expected[kPointWorkload],
                "reopened database differs from its fixture");
    }
    observation.memory = take(glifistore::platform::benchmark_resident_memory());
    return observation;
}

void emit_text(std::string_view text) {
    constexpr std::string_view hex = "0123456789abcdef";
    std::cout << '"';
    for (const auto raw : text) {
        if (raw == '"' || raw == '\\') {
            std::cout << '\\' << raw;
        } else if (const auto byte = static_cast<unsigned char>(raw); byte < 32) {
            std::cout << "\\u00" << hex[byte >> 4U] << hex[byte & 15U];
        } else {
            std::cout << raw;
        }
    }
    std::cout << '"';
}

void emit_phase(std::string_view name, const std::optional<Phase>& phase, bool first = false) {
    if (!first) {
        std::cout << ',';
    }
    emit_text(name);
    if (phase) {
        std::cout << ":{\"ns\":" << phase->ns << ",\"rss_bytes\":" << phase->memory.current_bytes
                  << ",\"peak_rss_bytes\":" << phase->memory.peak_bytes << '}';
    } else {
        std::cout << ":null";
    }
}

void emit(const Options& scenario, const Observation& result) {
    std::cout << "{\"engine\":";
    emit_text(scenario.engine);
    std::cout << ",\"mode\":";
    emit_text(scenario.mode);
    std::cout << ",\"layout\":";
    emit_text(scenario.layout);
    std::cout << ",\"rows\":" << scenario.rows << ",\"columns\":" << scenario.columns
              << ",\"shards\":" << result.shards << ",\"committed_rows\":" << result.committed_rows
              << ",\"peak_rss_bytes\":" << result.memory.peak_bytes
              << ",\"rss_bytes\":" << result.memory.current_bytes << ",\"main_bytes\":" << result.main_bytes
              << ",\"wal_bytes\":" << result.wal_bytes;
    const bool rejected = result.accepted_before_rejection.has_value();
    std::cout << ",\"status\":";
    emit_text(rejected ? "limit" : "ok");
    if (scenario.capacity_witness) {
        std::cout << ",\"capacity_witness\":true,\"rejected_next_row\":true";
    }
    if (scenario.paged_consolidation) {
        std::cout << ",\"paged_consolidation\":true";
        std::cout << ",\"consolidation_worker_mode\":";
        emit_text(scenario.one_worker ? "single" : "automatic");
    }
    if (rejected) {
        std::cout << ",\"accepted_before_rejection\":" << *result.accepted_before_rejection
                  << ",\"limit_reason\":";
        emit_text(result.limit_reason);
    }
    if (result.settings) {
        std::cout << ",\"sql_version\":";
        emit_text(Reference::version());
        std::cout << ",\"sql_source_id\":";
        emit_text(Reference::source_id());
        std::cout << ",\"settings\":{\"journal_mode\":";
        emit_text(result.settings->journal_mode);
        std::cout << ",\"variable_limit\":" << result.settings->variable_limit;
        for (const auto& [name, value] : result.settings->pragmas) {
            std::cout << ',';
            emit_text(name);
            std::cout << ':' << value;
        }
        std::cout << "},\"compile_options\":[";
        bool first = true;
        for (const auto option : Reference::compile_options()) {
            if (!std::exchange(first, false)) {
                std::cout << ',';
            }
            emit_text(option);
        }
        std::cout << ']';
    }
    std::cout << ",\"phases\":{";
    emit_phase("open", result.open, true);
    emit_phase("load", result.load);
    emit_phase("commit", result.commit);
    emit_phase("checkpoint", result.checkpoint);
    emit_phase("consolidate", result.consolidate);
    emit_phase("rollback", result.rollback);
    emit_phase("reopen", result.reopen);
    std::cout << "},\"queries\":{";
    if (!rejected) {
        bool first = true;
        for (std::size_t workload = 0; workload < kWorkloads.size(); ++workload) {
            if (!includes_workload(scenario, workload)) {
                continue;
            }
            if (!std::exchange(first, false)) {
                std::cout << ',';
            }
            emit_text(kWorkloads[workload]);
            const auto& sample = result.queries[workload];
            std::cout << ":{\"rows\":" << sample.rows << ",\"digest\":\"" << std::hex << sample.digest
                      << std::dec << "\",\"first_ns\":" << sample.ns.front() << ",\"warm_samples_ns\":[";
            for (std::size_t run = 1; run < sample.ns.size(); ++run) {
                if (run != 1) {
                    std::cout << ',';
                }
                std::cout << sample.ns[run];
            }
            std::cout << "]}";
        }
    }
    std::cout << "}}\n";
}

} // namespace

int main(int argc, char** argv) try {
    const auto scenario = options(argc, argv);
    auto result = scenario.engine == "reference" ? observe<Reference>(scenario) : observe<Native>(scenario);
    result.memory.peak_bytes = take(glifistore::platform::benchmark_resident_memory()).peak_bytes;
    emit(scenario, result);
    return std::cout ? 0 : 1;
} catch (const std::exception& error) {

    std::cerr << "Scale observation failed: " << error.what() << '\n';
    return 1;
}
