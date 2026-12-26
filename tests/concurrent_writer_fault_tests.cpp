// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "core/consolidation_test_hook.hpp"
#include "core/group_commit_test_hook.hpp"
#include "core/state.hpp"
#include "execution/paged_dml.hpp"
#include "execution/paged_table.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"
#include "scratch_directory.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/primary_index.hpp"
#include "vfs/fault_hook.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <latch>
#include <limits>
#include <optional>
#include <semaphore>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace {

namespace consolidation = glifistore::detail::consolidation_testing;
namespace fault = glifistore::vfs::detail::testing;
using Rows = std::vector<std::vector<glifistore::Value>>;
constexpr std::size_t kNoTarget = std::numeric_limits<std::size_t>::max();
std::string current_case;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(current_case + ": " + std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T>
T take(glifistore::Result<T> result, std::source_location location = std::source_location::current()) {
    if (!result) {
        throw std::runtime_error(current_case + ": " + result.error().message + " at test line " +
                                 std::to_string(location.line()));
    }
    return std::move(*result);
}

/// Converts an unexpected failure into a test diagnostic.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(current_case + ": " + result.error().message);
    }
}

struct Directory {
    std::filesystem::path path;

    /// Creates and owns a directory for one isolated fault case.
    explicit Directory(std::filesystem::path location) : path(std::move(location)) {
        require(std::filesystem::create_directory(path), "create isolated fault case directory");
    }

    /// Releases the temporary files owned by the fault fixture.
    ~Directory() {
        // The only contents are bounded disposable test databases and their sidecars.
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }

    Directory(const Directory&) = delete;
    Directory& operator=(const Directory&) = delete;
};

struct Record {
    fault::Operation operation;
    fault::Boundary boundary;
    std::uint64_t offset;
    std::uint64_t requested;
    std::uint64_t completed;
    bool pending_empty_wal_sync;

    bool operator==(const Record&) const = default;
};

struct Trace {
    std::array<Record, 128> events{};
    std::size_t count = 0;
    std::size_t target = kNoTarget;
    bool fired = false;
    bool overflow = false;
    bool wal_mutation_started = false;

    /// Records complete I/O boundaries and injects failure at one selected ordinal.
    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& trace = *static_cast<Trace*>(context);
        if (event.boundary == fault::Boundary::partial) {
            return {};
        }
        if (trace.count == trace.events.size()) {
            trace.overflow = true;
            return {};
        }
        const bool wal = event.path.native().ends_with(".wal");
        if (wal && event.boundary == fault::Boundary::before &&
            (event.operation == fault::Operation::resize || event.operation == fault::Operation::write)) {
            trace.wal_mutation_started = true;
        }
        const auto ordinal = trace.count;
        trace.events[trace.count++] = {
            event.operation, event.boundary,
            event.offset,    event.requested,
            event.completed, wal && !trace.wal_mutation_started && event.operation == fault::Operation::sync};
        if (!trace.fired && ordinal == trace.target) {
            trace.fired = true;
            return {fault::Effect::fail_io, 0};
        }
        return {};
    }
};

struct PrivateOrHomeWriteCut {
    const std::filesystem::path& main;
    bool private_scratch;
    bool fired = false;
    fault::Decision decision{fault::Effect::fail_io};

    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& cut = *static_cast<PrivateOrHomeWriteCut*>(context);
        if (!cut.fired && event.operation == fault::Operation::write &&
            event.boundary == fault::Boundary::before &&
            (cut.private_scratch ? event.path.native().ends_with("/payload") : event.path == cut.main)) {
            cut.fired = true;
            return cut.decision;
        }
        return {};
    }
};

void buffered_row_partial_write() {
    using namespace glifistore;
    current_case = "buffered row partial write";
    detail::PagedTableBuffer rows(1);
    const Row first{{Value{std::string(10'000, 'a')}}};
    const Row second{{Value{std::string(10'000, 'b')}}};
    success(rows.append(1, first));
    auto saved = rows.checkpoint();
    const std::filesystem::path unused;
    PrivateOrHomeWriteCut cut{unused, true, false, {fault::Effect::write_prefix, 17}};
    {
        fault::Observer observer{&cut, PrivateOrHomeWriteCut::observe};
        const fault::ObserverScope scope(observer);
        const auto rejected = rows.append(2, second);
        require(cut.fired && !rejected && rejected.error().code == ErrorCode::io,
                "partial scratch write rejects the overflowing frame");
    }
    rows.restore(std::move(saved));
    require(rows.size() == 1 && take(rows.read(0)).values.values == first.values && !rows.read(1),
            "partial transfer leaves the prior tail usable and hides the rejected frame");
    success(rows.append(2, second));
    require(take(rows.read(0)).values.values == first.values &&
                take(rows.read(1)).values.values == second.values,
            "retry replaces the partial bytes and retains both complete frames");
}

struct LogicalState {
    Rows left;
    Rows right;

    bool operator==(const LogicalState&) const = default;
};

/// Returns owned rows in key order for exact state comparison.
template <typename Session>
Rows query_rows(Session& session, std::string_view table, std::string_view columns = "id, amount, label") {
    auto result = take(session.query("SELECT " + std::string(columns) + " FROM " + std::string(table)));
    Rows rows;
    rows.reserve(result.rows.size());
    for (auto& row : result.rows) {
        rows.push_back(std::move(row.values));
    }
    std::ranges::sort(rows, [](const auto& left, const auto& right) {
        // C.64: the library sort restores the moved pivot slot before comparing it again.
        // NOLINTNEXTLINE(clang-analyzer-cplusplus.Move)
        return std::get<std::int64_t>(left[0]) < std::get<std::int64_t>(right[0]);
    });
    return rows;
}

/// Captures both table states from the same open database.
LogicalState read_state(const glifistore::Database& database) {
    return {query_rows(database, "left_table"), query_rows(database, "right_table")};
}

/// Builds the exact state after the first acknowledged writer.
LogicalState acknowledged_state() {
    return {{{std::int64_t{1}, std::int64_t{11}, std::string{"new-left"}},
             {std::int64_t{2}, std::int64_t{20}, std::string{"steady-left"}}},
            {{std::int64_t{1}, std::int64_t{30}, std::string{"old-right"}},
             {std::int64_t{2}, std::int64_t{40}, std::string{"steady-right"}}}};
}

/// Adds the second writer’s changes to the previously acknowledged state.
LogicalState merged_state() {
    auto state = acknowledged_state();
    state.right[0] = {std::int64_t{1}, std::int64_t{31}, std::string{"new-right"}};
    state.right.push_back({std::int64_t{3}, std::int64_t{50}, std::string{"added-right"}});
    return state;
}

/// Seeds two independent tables for the competing writer fixture.
void initialize(glifistore::Database& database) {
    take(database.execute("CREATE TABLE left_table (id BIGINT PRIMARY KEY, amount BIGINT, label TEXT)"));
    take(database.execute("CREATE TABLE right_table (id BIGINT PRIMARY KEY, amount BIGINT, label TEXT)"));
    take(database.execute("INSERT INTO left_table VALUES (1, 10, 'old-left'), (2, 20, 'steady-left')"));
    take(database.execute("INSERT INTO right_table VALUES (1, 30, 'old-right'), (2, 40, 'steady-right')"));
}

/// Stages the second writer’s update and insert.
void prepare_second(glifistore::Transaction& second) {
    take(second.execute("UPDATE right_table SET amount = 31, label = 'new-right' WHERE id = 1"));
    take(second.execute("INSERT INTO right_table VALUES (3, 50, 'added-right')"));
}

/// Compares the baseline merge with an indeterminate cut that poisons the live authority.
void run_commit(const std::filesystem::path& path, bool stale_merge, Trace& trace) {
    using namespace glifistore;
    auto database = take(Database::open(path));
    initialize(database);
    auto first = take(database.begin_transaction());
    std::optional<Transaction> second;
    if (stale_merge) {
        second.emplace(take(database.begin_transaction()));
        prepare_second(*second);
    }
    take(first.execute("UPDATE left_table SET amount = 11, label = 'new-left' WHERE id = 1"));
    success(first.commit());
    if (!stale_merge) {
        second.emplace(take(database.begin_transaction()));
        prepare_second(*second);
    }
    require(read_state(database) == acknowledged_state(),
            "first writer is acknowledged while second writer remains private");

    fault::Observer observer{&trace, Trace::observe};
    Result<void> committed;
    {
        const fault::ObserverScope scope(observer);
        committed = second->commit();
    }
    require(!trace.overflow, "commit event trace remains within 128 logical boundaries");
    if (trace.target == kNoTarget) {
        success(std::move(committed));
        require(read_state(database) == merged_state(), "baseline commit publishes the complete merge");
        return;
    }

    require(trace.fired && !trace.events[trace.target].pending_empty_wal_sync && !committed &&
                committed.error().code == ErrorCode::indeterminate,
            "observed commit I/O failure is indeterminate");
    const auto query = database.query("SELECT * FROM left_table");
    const auto begin = database.begin_transaction();
    const auto write = database.execute("UPDATE left_table SET amount = 99");
    require(!query && query.error().code == ErrorCode::indeterminate && !begin &&
                begin.error().code == ErrorCode::indeterminate && !write &&
                write.error().code == ErrorCode::indeterminate,
            "poisoned authority rejects new reads, transactions and writes");
    const auto terminal_query = second->query("SELECT * FROM right_table");
    const auto terminal_commit = second->commit();
    const auto first_terminal = first.commit();
    require(!terminal_query && terminal_query.error().code == ErrorCode::closed && !terminal_commit &&
                terminal_commit.error().code == ErrorCode::closed && !first_terminal &&
                first_terminal.error().code == ErrorCode::closed,
            "both finished transactions are terminal after uncertain persistence");
}

/// Reopens the file and snapshots both tables as owning values.
LogicalState reopen_state(const std::filesystem::path& path) {
    // Returning owning values ensures the database/file lock is released before the next reopen.
    const auto database = take(glifistore::Database::open(path));
    return read_state(database);
}

/// Checks that recovery retains the first writer and either all or none of the second writer.
void verify_recovery(const std::filesystem::path& path, bool baseline) {
    const auto recovered = reopen_state(path);
    require(recovered == merged_state() || (!baseline && recovered == acknowledged_state()),
            "recovery retains the first writer and either all or none of the second writer");
    require(reopen_state(path) == recovered, "second clean reopen preserves the recovered state");
    auto wal = path;
    wal += ".wal";
    require(std::filesystem::file_size(wal) == 0, "clean recovery retires the WAL");
    require(std::filesystem::file_size(path) < 2 * 1024 * 1024,
            "each disposable main database stays below 2 MiB");
}

/// Records the baseline trace and exercises its eligible commit cuts.
std::size_t run_scenario(const glifistore::test::ScratchDirectory& scratch, std::string_view name,
                         bool stale_merge) {
    Trace baseline;
    {
        const Directory fixture(scratch.path() / (std::string(name) + "-baseline"));
        const auto path = fixture.path / "database.gsdb";
        current_case = std::string(name) + " baseline";
        run_commit(path, stale_merge, baseline);
        verify_recovery(path, true);
    }
    require(baseline.count > 0 && baseline.count <= baseline.events.size(),
            "baseline discovers a nonempty bounded commit trace");
    for (std::size_t ordinal = 0; ordinal < baseline.count; ++ordinal) {
        current_case = std::string(name) + " boundary=" + std::to_string(ordinal);
        const Directory fixture(scratch.path() / (std::string(name) + "-" + std::to_string(ordinal)));
        const auto path = fixture.path / "database.gsdb";
        Trace injected;
        injected.target = ordinal;
        run_commit(path, stale_merge, injected);
        require(injected.events[ordinal] == baseline.events[ordinal],
                "injection reaches the intended baseline logical I/O boundary");
        verify_recovery(path, false);
    }
    std::cout << name << " commit boundary events=" << baseline.count
              << " returned-error cases=" << baseline.count << '\n';
    return baseline.count;
}

/// A same-table rebase must preserve the first acknowledged row across every armed failure.
void row_version_rebase_faults(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    const Rows first{{Value{1}, Value{11}}, {Value{2}, Value{20}}};
    const Rows both{{Value{1}, Value{11}}, {Value{2}, Value{21}}};
    const auto run = [&](const std::filesystem::path& path, Trace& trace) {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO edits VALUES (1, 10), (2, 20)"));
        auto left = take(db.begin_transaction());
        auto right = take(db.begin_transaction());
        take(left.execute("UPDATE edits SET amount = amount + 1 WHERE id = 1"));
        take(right.execute("UPDATE edits SET amount = amount + 1 WHERE id = 2"));
        success(left.commit());
        require(query_rows(db, "edits", "id, amount") == first, "first row is acknowledged");
        fault::Observer observer{&trace, Trace::observe};
        Result<void> committed;
        {
            const fault::ObserverScope scope(observer);
            committed = right.commit();
        }
        require(!trace.overflow, "rebased commit has a bounded fault trace");
        if (trace.target == kNoTarget) {
            success(std::move(committed));
            require(query_rows(db, "edits", "id, amount") == both, "complete rebase preserves both writes");
        } else {
            require(trace.fired && !committed && committed.error().code == ErrorCode::indeterminate,
                    "armed row-rebase fault poisons the authority");
            const auto retry = right.commit();
            require(!retry && retry.error().code == ErrorCode::closed, "indeterminate rebase is terminal");
        }
    };
    const auto verify = [&](const std::filesystem::path& path, bool baseline) {
        const auto db = take(Database::open(path));
        const auto recovered = query_rows(db, "edits", "id, amount");
        require(recovered == both || (!baseline && recovered == first),
                "recovery never rolls back the first acknowledged row");
    };
    Trace baseline;
    {
        current_case = "row version rebase baseline";
        const Directory fixture(scratch.path() / "row-rebase-baseline");
        const auto path = fixture.path / "database.gsdb";
        run(path, baseline);
        verify(path, true);
    }
    require(baseline.count > 0, "row version rebase reaches durable I/O");
    for (std::size_t ordinal = 0; ordinal < baseline.count; ++ordinal) {
        current_case = "row version rebase boundary " + std::to_string(ordinal);
        const Directory fixture(scratch.path() / ("row-rebase-" + std::to_string(ordinal)));
        const auto path = fixture.path / "database.gsdb";
        Trace injected;
        injected.target = ordinal;
        run(path, injected);
        require(injected.events[ordinal] == baseline.events[ordinal], "fault reaches the exact baseline cut");
        verify(path, false);
    }
    std::cout << "same-table row-version rebase commit boundary events=" << baseline.count << '\n';
}

/// Independent thread-confined transactions stage and publish exact hits on the same table.
void row_version_writer_overlap(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    current_case = "same-table row-version writer overlap";
    const Directory fixture(scratch.path() / "row-version-overlap");
    const auto path = fixture.path / "database.gsdb";
    const auto db = take(Database::open(path, {.max_workers = 2}));
    take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
    take(db.execute("INSERT INTO edits VALUES (1, 10), (2, 20)"));
    auto pinned = take(db.begin_transaction());
    auto left = take(db.begin_transaction());
    take(left.execute("UPDATE edits SET amount = amount + 1 WHERE id = 1"));
    std::binary_semaphore staged(0);
    std::binary_semaphore publish(0);
    Result<void> right_result;
    std::jthread right([&] {
        auto transaction = db.begin_transaction();
        if (!transaction) {
            right_result = std::unexpected(std::move(transaction.error()));
            staged.release();
            return;
        }
        auto prepared = transaction->execute("UPDATE edits SET amount = amount + 1 WHERE id = 2");
        if (!prepared) {
            right_result = std::unexpected(std::move(prepared.error()));
            staged.release();
            return;
        }
        staged.release();
        publish.acquire();
        right_result = transaction->commit();
    });
    staged.acquire();
    publish.release();
    auto left_result = left.commit();
    right.join();
    success(std::move(left_result));
    success(std::move(right_result));
    require(query_rows(db, "edits", "id, amount") == Rows{{Value{1}, Value{11}}, {Value{2}, Value{21}}} &&
                query_rows(pinned, "edits", "id, amount") ==
                    Rows{{Value{1}, Value{10}}, {Value{2}, Value{20}}},
            "both exact-hit writers acknowledge while the earlier snapshot remains immutable");
}

/// Exact successful statement work establishes the cardinality ceiling independently of encounter rank.
void point_rebase_work_bound() {
    using namespace glifistore;
    current_case = "exact-hit cardinality/work witness";
    const storage::paged::SchemaDefinition schema{
        "edits", {{"id", SqlType::bigint, true, false}, {"amount", SqlType::bigint, false, false}}};
    constexpr std::string_view text =
        "UPDATE edits SET amount = CASE WHEN ? IS JSON AND ? IS JSON AND ? IS JSON AND ? IS JSON "
        "AND ? IS JSON AND ? IS JSON AND ? IS JSON AND ? IS JSON THEN amount + 1 ELSE 0 END WHERE id = 1";
    const auto parsed = take(sql::parse(text));
    const auto& update = std::get<sql::Update>(parsed);
    auto document = std::string(detail::kMaxTextBytes - 1, ' ');
    document.push_back('0');
    const std::vector<Value> parameters(8, Value{std::move(document)});
    const auto prepare = [&](std::size_t count, bool last) {
        const detail::PagedDmlTable source{schema, StorageMode::row, count, 0, count};
        const detail::PagedDmlPrimaryProbe probe =
            [&](const Value& key) -> Result<std::optional<detail::PagedDmlProbeRow>> {
            require(key == Value{1}, "the checked point key is unchanged");
            const auto rank = last ? count - 1 : 0;
            return detail::PagedDmlProbeRow{{rank + 1, Row{{Value{1}, Value{10}}}}, rank};
        };
        return detail::prepare_paged_point_update(source, update, parameters, probe, true);
    };
    const auto small = take(prepare(1, false));
    require(small && small->row && small->row->values.values[1] == Value{11} && small->rebase_rows > 1 &&
                small->rebase_rows < detail::kMaxRows,
            "actual variable assignment work leaves a nontrivial cardinality ceiling");
    for (const auto last : {false, true}) {
        const auto boundary = take(prepare(small->rebase_rows, last));
        require(boundary && boundary->row && boundary->row->values.values[1] == Value{11} &&
                    boundary->rebase_rows == small->rebase_rows,
                "the original result and work admission hold at the exact final row count");
        const auto exceeded = prepare(small->rebase_rows + 1, last);
        require(!exceeded && exceeded.error().code == ErrorCode::limit,
                "the next row exceeds the same total-work budget independently of rank");
    }

    const auto range_parsed = take(
        sql::parse("UPDATE edits SET amount = CASE WHEN ? IS JSON AND ? IS JSON AND ? IS JSON AND ? IS JSON "
                   "AND ? IS JSON AND ? IS JSON AND ? IS JSON AND ? IS JSON THEN amount + 1 ELSE 0 END "
                   "WHERE id >= 1 AND id <= 2"));
    const auto& range = std::get<sql::Update>(range_parsed);
    const auto prepare_range = [&](std::size_t count, bool last) {
        const detail::PagedDmlTable source{schema, StorageMode::row, count, 0, count};
        const detail::PagedDmlPrimaryProbe probe =
            [&](const Value& key) -> Result<std::optional<detail::PagedDmlProbeRow>> {
            if (key == Value{2}) {
                return std::nullopt;
            }
            require(key == Value{1}, "the bounded range visits only its normalized keys");
            const auto rank = last ? count - 1 : 0;
            return detail::PagedDmlProbeRow{{rank + 1, Row{{Value{1}, Value{10}}}}, rank};
        };
        return detail::prepare_paged_range_update(source, range, parameters, probe, 2, true);
    };
    const auto small_range = take(prepare_range(1, false));
    require(small_range && small_range->rows.size() == 1 && small_range->rebase_rows > 1 &&
                small_range->rebase_rows < detail::kMaxRows,
            "successful actual range work retains a nontrivial cardinality ceiling");
    for (const auto last : {false, true}) {
        const auto boundary = take(prepare_range(small_range->rebase_rows, last));
        require(boundary && boundary->rows.size() == 1 &&
                    boundary->rows.front().values.values[1] == Value{11} &&
                    boundary->rebase_rows == small_range->rebase_rows,
                "the range result and work admission hold at the exact final row count");
        const auto exceeded = prepare_range(small_range->rebase_rows + 1, last);
        require(!exceeded && exceeded.error().code == ErrorCode::limit,
                "the next range row exceeds the original work budget independently of rank");
    }
}

/// Generalize exact-hit dependencies only across independent rows and their actual owner.
void row_version_membership_and_tables(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    current_case = "disjoint row membership and multiple-table rebase";
    const auto path = scratch.path() / "row-membership-tables.gsdb";
    const Rows old_left{{Value{1}, Value{10}}, {Value{2}, Value{20}}, {Value{3}, Value{30}}};
    const Rows old_right{{Value{1}, Value{100}}, {Value{2}, Value{200}}, {Value{3}, Value{300}}};
    const Rows target_left{
        {Value{1}, Value{10}}, {Value{2}, Value{23}}, {Value{3}, Value{31}}, {Value{4}, Value{40}}};
    const Rows target_right{{Value{2}, Value{201}}, {Value{3}, Value{300}}};
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        take(db.execute("CREATE TABLE a (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("CREATE TABLE b (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("INSERT INTO a VALUES (1, 10), (2, 20), (3, 30)"));
        take(db.execute("INSERT INTO b VALUES (1, 100), (2, 200), (3, 300)"));
        auto pinned = take(db.begin_transaction());
        auto older = take(db.begin_transaction());
        take(older.execute("UPDATE a SET amount = amount + 1 WHERE id = 2"));
        take(older.execute("UPDATE b SET amount = amount + 1 WHERE id = 2"));
        take(older.execute("UPDATE a SET amount = amount + 2 WHERE id = 2"));
        take(db.execute("INSERT INTO a VALUES (4, 40)"));
        take(db.execute("DELETE FROM b WHERE id = 1"));
        take(db.execute("UPDATE a SET amount = amount + 1 WHERE id = 3"));
        success(older.commit());
        require(query_rows(db, "a", "id, amount") == target_left &&
                    query_rows(db, "b", "id, amount") == target_right &&
                    query_rows(pinned, "a", "id, amount") == old_left &&
                    query_rows(pinned, "b", "id, amount") == old_right,
                "different cardinalities, stable selected RowIds and all independent values survive");
        auto replaced_identity = take(db.begin_transaction());
        take(replaced_identity.execute("UPDATE a SET amount = 999 WHERE id = 2"));
        take(replaced_identity.execute("UPDATE b SET amount = 999 WHERE id = 2"));
        take(db.execute("DELETE FROM b WHERE id = 2"));
        take(db.execute("INSERT INTO b VALUES (2, 201)"));
        const auto result = replaced_identity.commit();
        require(!result && result.error().code == ErrorCode::conflict &&
                    query_rows(db, "a", "id, amount") == target_left &&
                    query_rows(db, "b", "id, amount") == target_right,
                "same key and value with a new RowId conflicts the entire multi-table transaction");
    }
    const auto reopened = take(Database::open(path));
    require(query_rows(reopened, "a", "id, amount") == target_left &&
                query_rows(reopened, "b", "id, amount") == target_right,
            "reopen retains all independent changes and the complete atomic outcome");
}

/// A checked miss writes only the generation but still conflicts with an older writer.
void delete_miss_commit(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    Trace baseline;
    const Rows base_rows{{Value{1}, Value{21}}, {Value{2}, Value{22}}};
    const auto bytes = [](const std::filesystem::path& path) {
        const std::ifstream input(path, std::ios::binary);
        require(input.good(), "open the bounded durable fixture for exact bytes");
        return std::string(std::istreambuf_iterator<char>(input.rdbuf()), std::istreambuf_iterator<char>());
    };
    const auto run = [&](Trace& trace) {
        const auto successful = trace.target == kNoTarget;
        bool rolled_back = false;
        bool retried = false;
        const Directory fixture(scratch.path() /
                                (successful ? "delete-miss" : "delete-miss-" + std::to_string(trace.target)));
        const auto path = fixture.path / "database.gsdb";
        const auto wal = std::filesystem::path(path.string() + ".wal");
        {
            const auto database = take(Database::open(path));
            take(database.execute("CREATE TABLE items (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
            take(database.execute("INSERT INTO items VALUES (1, 21), (2, 22)"));
        }
        const auto before = [&] {
            const auto file = take(storage::paged::File::open(path));
            return take(file->anchor());
        }();
        {
            const auto database = take(Database::open(path));
            auto older = take(database.begin_transaction());
            require(take(older.execute("UPDATE items SET amount = 99 WHERE id = 1")).affected_rows == 1,
                    "older writer changes the same table");
            auto missing = take(database.begin_transaction());
            require(take(missing.execute("DELETE FROM items WHERE id = 99")).affected_rows == 0 &&
                        take(missing.execute("DELETE FROM items WHERE NULL = id")).affected_rows == 0,
                    "both keyed misses affect zero rows");
            const auto stable_main = bytes(path);
            require(bytes(wal).empty(), "the reopened owner starts with an empty WAL");
            Result<void> committed;
            {
                fault::Observer observer{&trace, Trace::observe};
                const fault::ObserverScope scope(observer);
                committed = missing.commit();
            }
            require(!trace.overflow, "V3 publication uses a bounded I/O trace");
            if (successful) {
                success(std::move(committed));
                const auto conflict = older.commit();
                require(!conflict && conflict.error().code == ErrorCode::conflict,
                        "a committed miss advances the table revision");
            } else if (trace.fired && trace.events[trace.target].pending_empty_wal_sync) {
                require(!committed && committed.error().code == ErrorCode::io &&
                            !trace.wal_mutation_started && bytes(path) == stable_main && bytes(wal).empty() &&
                            query_rows(database, "items", "id, amount") == base_rows &&
                            query_rows(missing, "items", "id, amount") == base_rows &&
                            query_rows(older, "items", "id, amount") ==
                                Rows{{Value{1}, Value{99}}, {Value{2}, Value{22}}},
                        "the deferred pre-arm sync rejection leaves exact durable bytes and healthy private "
                        "owners");
                if (trace.events[trace.target].boundary == fault::Boundary::before) {
                    missing.rollback();
                    older.rollback();
                    rolled_back = true;
                    const auto closed = missing.commit();
                    require(!closed && closed.error().code == ErrorCode::closed,
                            "ordinary rollback closes the healthy rejected transaction");
                } else {
                    success(missing.commit());
                    retried = true;
                    const auto conflict = older.commit();
                    require(!conflict && conflict.error().code == ErrorCode::conflict,
                            "retry settles the deferred sync and acknowledges the same miss revision");
                }
            } else {
                require(trace.fired && !committed && committed.error().code == ErrorCode::indeterminate,
                        "interrupted V3 publication poisons the live authority");
                const auto terminal = missing.commit();
                const auto unavailable = database.query("SELECT * FROM items");
                require(!terminal && terminal.error().code == ErrorCode::closed && !unavailable &&
                            unavailable.error().code == ErrorCode::indeterminate,
                        "an indeterminate miss prevents reuse until reopen");
            }
        }
        const auto file = take(storage::paged::File::open(path));
        const auto recovered = take(file->anchor());
        const bool changed = recovered.generation == before.generation + 1;
        const bool original = recovered == before;
        require((!rolled_back && changed) || (!successful && !retried && original),
                "reopen selects the acknowledged V3 generation or the exact old anchor");
        const auto catalog = take(detail::recover_paged_catalog(*file));
        const auto rows = detail::materialize(catalog.tables.at("items"));
        require(rows.size() == 2 && rows[0].values == std::vector<Value>{Value{1}, Value{21}} &&
                    rows[1].values == std::vector<Value>{Value{2}, Value{22}},
                "either recovered generation has the exact unchanged logical values");
    };

    current_case = "keyed DELETE miss V3 publication";
    run(baseline);
    const auto events = std::span{baseline.events}.first(baseline.count);
    require(std::ranges::count_if(events, &Record::pending_empty_wal_sync) == 2 && baseline.count > 2,
            "baseline records both deferred pre-arm sync boundaries and the armed publication I/O");
    for (std::size_t ordinal = 0; ordinal < baseline.count; ++ordinal) {
        Trace injected;
        injected.target = ordinal;
        run(injected);
        require(injected.events[ordinal] == baseline.events[ordinal], "fault reaches the same I/O boundary");
    }
    std::cout << current_case << " verified " << baseline.count << " returned-error boundaries\n";
}

/// Interrupt each WAL boundary of a checked sparse append and recover exact rows.
void point_append_commit(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    Trace baseline;
    const Rows base{{Value{-2}, Value{22}}, {Value{-1}, Value{24}}};
    auto successor = base;
    successor.push_back({Value{20}, Value{26}});
    const auto run = [&](Trace& trace) {
        const auto successful = trace.target == kNoTarget;
        const Directory fixture(scratch.path() /
                                (successful ? "append" : "append-" + std::to_string(trace.target)));
        const auto path = fixture.path / "database.gsdb";
        {
            const auto database = take(Database::open(path, {.enable_small_deferred_commit = false}));
            take(database.execute("CREATE TABLE items (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
            take(database.execute("INSERT INTO items VALUES (-2, 22), (-1, 24)"));
            auto writer = take(database.begin_transaction());
            require(take(writer.execute("INSERT INTO items VALUES (20, 26)")).affected_rows == 1,
                    "a new ordered key stages one row");
            Result<void> committed;
            {
                fault::Observer observer{&trace, Trace::observe};
                const fault::ObserverScope scope(observer);
                committed = writer.commit();
            }
            require(!trace.overflow, "sparse append trace remains bounded");
            if (successful) {
                success(std::move(committed));
                require(query_rows(database, "items", "id, amount") == successor,
                        "acknowledged append contains the exact inserted row");
            } else {
                require(trace.fired && !trace.events[trace.target].pending_empty_wal_sync && !committed &&
                            committed.error().code == ErrorCode::indeterminate,
                        "a failed append I/O boundary poisons the live authority");
                const auto query = database.query("SELECT * FROM items");
                require(!query && query.error().code == ErrorCode::indeterminate,
                        "a poisoned append is reconciled by reopen");
            }
        }
        const auto database = take(Database::open(path));
        const auto recovered = query_rows(database, "items", "id, amount");
        require(recovered == successor || (!successful && recovered == base),
                "recovery selects exactly one complete append outcome");
        require(std::filesystem::file_size(path.string() + ".wal") == 0, "reopen retires the append WAL");
    };

    current_case = "ordered BIGINT singleton INSERT publication";
    run(baseline);
    require(baseline.count != 0, "sparse append records its publication I/O");
    for (std::size_t ordinal = 0; ordinal < baseline.count; ++ordinal) {
        Trace injected;
        injected.target = ordinal;
        run(injected);
        require(injected.events[ordinal] == baseline.events[ordinal],
                "fault reaches the same append boundary");
    }
    std::cout << current_case << " verified " << baseline.count << " returned-error boundaries\n";
}

/// Replay a complete structural path union interrupted before its first home image.
void structural_batch_fault(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace paged = storage::paged;
    current_case = "bounded structural batch recovery";
    const Directory fixture(scratch.path() / "sparse-structural-batch");
    const auto path = fixture.path / "database.gsdb";
    const auto wal = std::filesystem::path(path.string() + ".wal");
    const Rows base{{Value{1}, Value{10}},
                    {Value{2}, Value{20}},
                    {Value{3}, Value{30}},
                    {Value{4}, Value{40}},
                    {Value{5}, Value{50}}};
    const Rows successor{{Value{-2}, Value{82}},
                         {Value{1}, Value{10}},
                         {Value{4}, Value{41}},
                         {Value{5}, Value{50}},
                         {Value{8}, Value{80}}};
    {
        const auto db = take(Database::open(path, {.enable_small_deferred_commit = false}));
        take(db.execute("CREATE TABLE items (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("INSERT INTO items VALUES (1,10),(2,20),(3,30),(4,40),(5,50)"));
    }
    const auto inspect = [&](std::uint64_t id) {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto table = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        auto entry =
            take(paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, id, read));
        require(entry.has_value(), "the expected assigned identity is present");
        return std::pair{table, *entry};
    };
    const auto original = inspect(1);
    {
        const auto db = take(Database::open(path, {.enable_small_deferred_commit = false}));
        auto pinned = take(db.begin_transaction());
        auto edit = take(db.begin_transaction());
        take(edit.execute("UPDATE items SET amount = 41 WHERE id = 4"));
        take(edit.execute("DELETE FROM items WHERE id = 5"));
        take(edit.execute("INSERT INTO items VALUES (5,50)"));
        require(take(edit.execute("DELETE FROM items WHERE id >= 2 AND id < 4")).affected_rows == 2 &&
                    take(edit.execute("INSERT INTO items VALUES (8,80),(-2,82)")).affected_rows == 2 &&
                    query_rows(edit, "items", "id, amount") == successor &&
                    query_rows(pinned, "items", "id, amount") == base,
                "complete verified private mixed edit and earlier snapshot");
        PrivateOrHomeWriteCut cut{path, false};
        fault::Observer observer{&cut, PrivateOrHomeWriteCut::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto outcome = edit.commit();
            require(cut.fired && !outcome && outcome.error().code == ErrorCode::indeterminate &&
                        std::filesystem::file_size(wal) != 0,
                    "an interrupted home write retains the complete synchronized structural redo");
        }
    }
    const auto retained = inspect(1);
    const auto erased = inspect(2);
    const auto reinserted = inspect(6);
    const auto erased_original = inspect(5);
    const auto updated = inspect(4);
    const auto inserted = inspect(8);
    require(retained.second == original.second && retained.first.revision == original.first.revision + 1 &&
                retained.first.row_id_high_water == 8 &&
                std::holds_alternative<paged::RowTombstone>(erased_original.second.location) &&
                std::holds_alternative<paged::RowRecordLocation>(reinserted.second.location) &&
                updated.second.version == retained.first.revision &&
                std::holds_alternative<paged::RowTombstone>(erased.second.location) &&
                std::holds_alternative<paged::RowRecordLocation>(inserted.second.location) &&
                inserted.second.version == retained.first.revision && std::filesystem::file_size(wal) == 0,
            "replay preserves the exact untouched row and publishes every erased and inserted identity");
    const auto db = take(Database::open(path));
    require(query_rows(db, "items", "id, amount") == successor,
            "recovered primary mappings agree with every logical row in the structural batch");
}

/// Cut an unlinked row spool and the armed WAL's first home write on an actual keyless append.
void keyless_paged_append_commit(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace paged = storage::paged;
    current_case = "durable keyless paged append";
    const Directory fixture(scratch.path() / "paged-keyless-append");
    const auto path = fixture.path / "database.gsdb";
    auto wal = path;
    wal += ".wal";
    constexpr auto append = "INSERT INTO notes VALUES (2, ?), (3, ?), (4, ?)";
    std::string wide(70'000, 'm');
    wide[931] = '\0';
    const std::array parameters{Value{wide}, Value{wide}, Value{wide}};
    const Rows base{{Value{1}, Value{"base"}}};
    auto target = base;
    target.insert(target.end(), {{Value{2}, Value{wide}}, {Value{3}, Value{wide}}, {Value{4}, Value{wide}}});
    {
        const auto db = take(Database::open(path, {.enable_small_deferred_commit = false}));
        take(db.execute("CREATE TABLE notes (id BIGINT NOT NULL, payload TEXT) STORAGE ROW"));
        take(db.execute("INSERT INTO notes VALUES (1, 'base')"));
    }

    const auto inspect = [&](std::uint64_t id) {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& table = metadata.tables.at(0).table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        auto locator =
            take(paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, id, read));
        require(locator && std::holds_alternative<paged::RowRecordLocation>(locator->location),
                "the expected live identity owns a checked record");
        return std::pair{table, *locator};
    };
    const auto bytes = [](const std::filesystem::path& name) {
        const std::ifstream input(name, std::ios::binary);
        require(input.good(), "open the bounded fault fixture for exact bytes");
        return std::string(std::istreambuf_iterator<char>(input.rdbuf()), std::istreambuf_iterator<char>());
    };
    const auto original = inspect(1);
    {
        // The reopened native descriptor names the final main path for the home-write cut.
        const auto db = take(Database::open(path, {.enable_small_deferred_commit = false}));
        auto pinned = take(db.begin_transaction());
        const auto main_before = bytes(path);
        const auto wal_before = bytes(wal);
        {
            PrivateOrHomeWriteCut cut{path, true};
            fault::Observer observer{&cut, PrivateOrHomeWriteCut::observe};
            const fault::ObserverScope scope(observer);
            const auto outcome = db.execute(append, parameters);
            require(cut.fired && !outcome && outcome.error().code == ErrorCode::io,
                    "the large private input reaches a definite row spool write failure");
        }
        require(bytes(path) == main_before && bytes(wal) == wal_before &&
                    query_rows(db, "notes", "id, payload") == base &&
                    query_rows(pinned, "notes", "id, payload") == base,
                "failed preparation preserves exact main, WAL and current and pinned rows");
        {
            PrivateOrHomeWriteCut cut{path, false};
            fault::Observer observer{&cut, PrivateOrHomeWriteCut::observe};
            const fault::ObserverScope scope(observer);
            const auto outcome = db.execute(append, parameters);
            require(cut.fired && !outcome && outcome.error().code == ErrorCode::indeterminate &&
                        std::filesystem::file_size(wal) != 0,
                    "the first home write cut leaves the complete append WAL for replay");
        }
    }
    const auto retained = inspect(1);
    const auto last = inspect(4);
    require(retained.second == original.second && last.first.revision == original.first.revision + 1 &&
                last.first.row_id_high_water == 4 && last.second.row_id == 4 &&
                last.second.version == last.first.revision && std::filesystem::file_size(wal) == 0 &&
                std::filesystem::file_size(path) < 1024 * 1024,
            "replay preserves the exact old location and installs the bounded target generation");
    const auto reopened = take(Database::open(path));
    require(query_rows(reopened, "notes", "id, payload") == target,
            "reopen recovers every appended typed word and external TEXT byte");
}

/// Interrupt each publication boundary while replacing one consolidated BIGINT row with an overlay.
void column_overlay_commit(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace paged = storage::paged;

    struct Placement {
        paged::Anchor anchor;
        paged::TableDescriptor table;
        std::array<paged::RowDirectoryEntry, 3> locators;

        bool operator==(const Placement&) const = default;
    };

    struct Outcome {
        Placement placement;
        Rows rows;

        bool operator==(const Outcome&) const = default;
    };

    const auto overlay_rows = [](auto& owner) { return query_rows(owner, "cells", "id, amount, previous"); };
    const Rows base_rows{{Value{-2}, Value{22}, Value{-22}},
                         {Value{5}, Value{24}, Value{-24}},
                         {Value{20}, Value{26}, Value{-26}}};
    auto target_rows = base_rows;
    std::swap(target_rows[1][1], target_rows[1][2]);
    const auto placement = [](const std::filesystem::path& path) {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 1 && metadata.tables.front().name == "cells",
                "recovery admits the exact table identity");
        const auto& table = metadata.tables.front().table;
        const auto anchor = take(file->anchor());
        const auto reader = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto lookup = [&](std::uint64_t row_id) {
            const auto locator = take(paged::lookup_row_directory(table.row_directory, anchor.identity,
                                                                  table.table_id, row_id, reader));
            require(locator.has_value(), "a live row identity retains its checked directory location");
            return *locator;
        };
        return Placement{anchor, table, {lookup(1), lookup(2), lookup(3)}};
    };

    current_case = "durable BIGINT segment overlay";
    const Directory source(scratch.path() / "column-overlay-seed");
    const auto base_path = source.path / "database.gsdb";
    auto base_wal = base_path;
    base_wal += ".wal";
    {
        const auto database = take(Database::open(base_path, {.enable_small_deferred_commit = false}));
        take(database.execute("CREATE TABLE cells (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL, "
                              "previous BIGINT NOT NULL) STORAGE COLUMN"));
        take(database.execute("INSERT INTO cells VALUES (-2, 22, -22), (5, 24, -24), (20, 26, -26)"));
        success(database.consolidate());
    }
    const Outcome base{placement(base_path), base_rows};
    require(!base.placement.table.segment_manifest.is_null() && base.placement.table.consolidated_rows == 3 &&
                std::ranges::all_of(base.placement.locators,
                                    [](const auto& entry) {
                                        return std::holds_alternative<paged::SegmentRowLocation>(
                                            entry.location);
                                    }),
            "the base owns a real column segment and all three live segment locations");
    const auto bytes = [](const std::filesystem::path& filename) {
        const std::ifstream input(filename, std::ios::binary);
        require(input.good(), "open exact column overlay fixture bytes");
        return std::string(std::istreambuf_iterator<char>(input.rdbuf()), std::istreambuf_iterator<char>());
    };
    const auto stable_main = bytes(base_path);
    require(bytes(base_wal).empty(), "the copied stable authority includes its empty WAL");
    const auto run = [&](Trace& trace) {
        const auto successful = trace.target == kNoTarget;
        const Directory fixture(scratch.path() / (successful
                                                      ? "column-overlay"
                                                      : "column-overlay-" + std::to_string(trace.target)));
        const auto path = fixture.path / "database.gsdb";
        auto wal = path;
        wal += ".wal";
        require(std::filesystem::copy_file(base_path, path), "copy the same durable base for every cut");
        require(std::filesystem::copy_file(base_wal, wal), "copy the matching empty WAL for every cut");
        {
            const auto database = take(Database::open(path, {.enable_small_deferred_commit = false}));
            auto pinned = take(database.begin_transaction());
            auto writer = take(database.begin_transaction());
            require(take(writer.execute("UPDATE cells SET amount = previous, previous = amount WHERE id = 5"))
                                .affected_rows == 1 &&
                        overlay_rows(writer) == target_rows,
                    "the writer privately replaces the exact selected row");
            Result<void> committed;
            {
                fault::Observer observer{&trace, Trace::observe};
                const fault::ObserverScope scope(observer);
                committed = writer.commit();
            }
            require(!trace.overflow, "column overlay trace remains bounded");
            if (successful) {
                success(std::move(committed));
                require(overlay_rows(database) == target_rows && overlay_rows(pinned) == base_rows,
                        "the acknowledged overlay preserves the original pinned segment values");
            } else if (trace.fired && trace.events[trace.target].pending_empty_wal_sync) {
                require(!committed && committed.error().code == ErrorCode::io &&
                            !trace.wal_mutation_started && bytes(path) == stable_main && bytes(wal).empty() &&
                            overlay_rows(database) == base_rows && overlay_rows(pinned) == base_rows &&
                            overlay_rows(writer) == target_rows,
                        "pre-arm sync rejection preserves both copied files and private overlay");
                if (trace.events[trace.target].boundary == fault::Boundary::before) {
                    writer.rollback();
                    const auto closed = writer.commit();
                    require(!closed && closed.error().code == ErrorCode::closed,
                            "the definite rejection permits ordinary rollback");
                } else {
                    success(writer.commit());
                    require(overlay_rows(database) == target_rows && overlay_rows(pinned) == base_rows,
                            "retry settles the pending sync and the same overlay");
                }
            } else {
                require(trace.fired && !trace.events[trace.target].pending_empty_wal_sync && !committed &&
                            committed.error().code == ErrorCode::indeterminate,
                        "the observed overlay write failure is indeterminate");
                const auto query = database.query("SELECT * FROM cells");
                const auto terminal = writer.commit();
                require(!query && query.error().code == ErrorCode::indeterminate && !terminal &&
                            terminal.error().code == ErrorCode::closed,
                        "uncertain overlay rejects new reads and closes the writer");
            }
        }
        const auto recovered = placement(path);
        const auto database = take(Database::open(path));
        require(std::filesystem::file_size(wal) == 0 && std::filesystem::file_size(path) < 2 * 1024 * 1024,
                "recovery retires the WAL within the bounded fixture extent");
        return Outcome{recovered, overlay_rows(database)};
    };

    Trace baseline;
    const auto target = run(baseline);
    const auto& previous = base.placement;
    const auto& next = target.placement;
    const auto* record = std::get_if<paged::RowRecordLocation>(&next.locators[1].location);
    require(
        baseline.count != 0 && target.rows == target_rows &&
            next.anchor.generation == previous.anchor.generation + 1 &&
            next.anchor.high_water >= previous.anchor.high_water &&
            next.anchor.high_water - previous.anchor.high_water <= 6 &&
            next.table.segment_manifest == previous.table.segment_manifest &&
            next.table.primary_index == previous.table.primary_index &&
            next.table.row_id_high_water == previous.table.row_id_high_water &&
            next.table.consolidated_rows == previous.table.consolidated_rows &&
            next.locators[0] == previous.locators[0] && next.locators[2] == previous.locators[2] && record &&
            next.locators[1].row_id == previous.locators[1].row_id &&
            next.locators[1].version == next.anchor.generation &&
            record->page.birth == next.anchor.generation && record->page.id > previous.anchor.high_water &&
            record->slot == 1,
        "the exact target retains its manifest, index and sibling locations and adds one fresh row image");
    for (std::size_t ordinal = 0; ordinal < baseline.count; ++ordinal) {
        current_case = "durable BIGINT segment overlay boundary=" + std::to_string(ordinal);
        Trace injected;
        injected.target = ordinal;
        const auto recovered = run(injected);
        require(injected.events[ordinal] == baseline.events[ordinal],
                "fault reaches the same column overlay boundary");
        require(recovered == base || recovered == target,
                "recovery selects the exact old or target root, locations and SQL rows");
        if (baseline.events[ordinal].pending_empty_wal_sync) {
            require(recovered ==
                        (baseline.events[ordinal].boundary == fault::Boundary::before ? base : target),
                    "the pre-arm cut preserves the rolled-back base or acknowledged retry exactly");
        }
    }
    std::cout << "durable BIGINT segment overlay verified " << baseline.count
              << " returned-error boundaries\n";
}

struct InterveningInsert {
    const glifistore::Database& database;
    std::string_view statement;
    std::size_t invocations = 0;
    std::exception_ptr failure{};

    /// Commits a distinct writer and reports assertion failures after observer dispatch.
    static void publish(void* context) noexcept {
        auto& insert = *static_cast<InterveningInsert*>(context);
        ++insert.invocations;
        try {
            auto writer = take(insert.database.begin_transaction());
            require(take(writer.execute(insert.statement)).affected_rows == 1,
                    "intervening insert adds one row");
            success(writer.commit());
        } catch (...) {
            insert.failure = std::current_exception();
        }
    }
};

/// Publishes the insert after the outer transform and before its commit takes the mutex.
[[nodiscard]] glifistore::Result<void> consolidate_after_insert(const glifistore::Database& database,
                                                                std::string_view statement) {
    InterveningInsert insert{database, statement};
    consolidation::Observer observer{&insert, InterveningInsert::publish};
    const consolidation::ObserverScope scope(observer);
    auto result = database.consolidate();
    require(insert.invocations == 1, "one callback at the private-transform boundary");
    if (insert.failure) {
        std::rethrow_exception(insert.failure);
    }
    return result;
}

struct TablePlacement {
    std::size_t base_rows;
    std::size_t delta_rows;

    bool operator==(const TablePlacement&) const = default;
};

struct Placement {
    std::uint64_t generation;
    TablePlacement column;
    TablePlacement hybrid;
};

/// Decodes the reopened catalog to expose the published placement.
Placement read_placement(const std::filesystem::path& path) {
    using namespace glifistore;
    const auto file = take(storage::paged::File::open(path));
    const auto anchor = take(file->anchor());
    const auto catalog = take(detail::recover_paged_catalog(*file));
    const auto& column = catalog.tables.at("a_column_base");
    const auto& hybrid = catalog.tables.at("b_active");
    const auto& point = catalog.tables.at("z_points");
    require(catalog.generation == anchor.generation, "catalog generation matches durable root");
    require(column.storage == StorageMode::column && hybrid.storage == StorageMode::hybrid &&
                point.storage == StorageMode::row && point.delta.size() == 1,
            "reopened catalog preserves table modes and live placement");
    return {anchor.generation,
            {column.base ? column.base->row_count : 0, column.delta.size()},
            {hybrid.base ? hybrid.base->row_count : 0, hybrid.delta.size()}};
}

/// Forces a disjoint and a conflicting publication after selection in one scheduling mode.
void run_consolidation_interleaving(const glifistore::test::ScratchDirectory& scratch, bool catalog_wide) {
    using namespace glifistore;
    current_case =
        catalog_wide ? "catalog-wide consolidation interleaving" : "per-table consolidation interleaving";
    const Directory fixture(scratch.path() / (catalog_wide ? "catalog-wide" : "per-table"));
    const auto path = fixture.path / "database.gsdb";
    const DatabaseOptions options{
        .max_workers = 4,
        .enable_catalog_wide_consolidation = catalog_wide,
        .parallel_thresholds = {.consolidation_min_rows = 1, .catalog_consolidation_min_cells = 1}};
    const Rows column_seed{{std::int64_t{1}, std::int64_t{20}, std::string{"seed"}}};
    auto column_rows = column_seed;
    column_rows.push_back({std::int64_t{2}, std::int64_t{21}, std::string{"longer intervening value"}});
    const Rows hybrid_seed{{std::int64_t{1}, std::int64_t{100}, std::string{"active"}}};
    const Rows point_seed{{std::int64_t{1}, std::int64_t{30}}};
    const Rows point_rows{{std::int64_t{1}, std::int64_t{31}}};
    {
        const auto database = take(Database::open(path, options));
        take(database.execute("CREATE TABLE a_column_base (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL, "
                              "label TEXT NOT NULL) STORAGE COLUMN"));
        take(database.execute("INSERT INTO a_column_base VALUES (1, 20, 'seed')"));
        success(database.consolidate());
        take(database.execute("CREATE TABLE b_active (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL, "
                              "label TEXT NOT NULL) STORAGE HYBRID"));
        take(database.execute("INSERT INTO b_active VALUES (1, 100, 'active')"));
        take(database.execute(
            "CREATE TABLE z_points (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
        take(database.execute("INSERT INTO z_points VALUES (1, 30)"));
    }
    const auto captured = read_placement(path);
    require(captured.column == TablePlacement{1, 0} && captured.hybrid == TablePlacement{0, 1},
            "capture has a skipped COLUMN table and a selected HYBRID table");
    {
        const auto database = take(Database::open(path, options));
        auto reader = take(database.begin_transaction());
        success(consolidate_after_insert(
            database, "INSERT INTO a_column_base VALUES (2, 21, 'longer intervening value')"));
        require(query_rows(database, "a_column_base") == column_rows &&
                    query_rows(database, "b_active") == hybrid_seed,
                "publication retains the disjoint insert and the transformed row");
        require(query_rows(reader, "a_column_base") == column_seed &&
                    query_rows(reader, "b_active") == hybrid_seed &&
                    query_rows(reader, "z_points", "id, amount") == point_seed,
                "pinned reader retains the captured generation");
        require(take(database.execute("UPDATE z_points SET amount = 31 WHERE id = 1")).affected_rows == 1,
                "fixed-width edit uses the merged catalog");
        require(query_rows(reader, "z_points", "id, amount") == point_seed &&
                    query_rows(database, "z_points", "id, amount") == point_rows,
                "fixed-width edit publishes only to the current generation");
    }
    const auto merged = read_placement(path);
    {
        const auto database = take(Database::open(path, options));
        require(query_rows(database, "a_column_base") == column_rows &&
                    query_rows(database, "b_active") == hybrid_seed &&
                    query_rows(database, "z_points", "id, amount") == point_rows,
                "reopen recovers the insert, consolidated row and fixed-width edit");
        success(database.consolidate());
    }
    const auto consolidated = read_placement(path);
    require(consolidated.generation == merged.generation + 1 && consolidated.column == TablePlacement{2, 0} &&
                consolidated.hybrid == merged.hybrid,
            "second consolidation selects the retained delta");

    auto hybrid_rows = hybrid_seed;
    hybrid_rows.push_back({std::int64_t{2}, std::int64_t{110}, std::string{"extra"}});
    hybrid_rows.push_back({std::int64_t{3}, std::int64_t{120}, std::string{"winner"}});
    {
        const auto database = take(Database::open(path, options));
        take(database.execute("INSERT INTO b_active VALUES (2, 110, 'extra')"));
        const auto result =
            consolidate_after_insert(database, "INSERT INTO b_active VALUES (3, 120, 'winner')");
        require(!result && result.error().code == ErrorCode::conflict,
                "intervening insert on the selected table rejects the outer consolidation");
        require(query_rows(database, "b_active") == hybrid_rows,
                "rejection retains both acknowledged inserts");
    }
    const auto conflicted = read_placement(path);
    require(conflicted.generation == consolidated.generation + 2 &&
                conflicted.column == consolidated.column && conflicted.hybrid == TablePlacement{1, 2},
            "only the two inserts advance the durable generation after the second consolidation");
    const auto database = take(Database::open(path, options));
    require(query_rows(database, "a_column_base") == column_rows &&
                query_rows(database, "b_active") == hybrid_rows &&
                query_rows(database, "z_points", "id, amount") == point_rows,
            "reopen after conflict retains both acknowledgements and unrelated tables");
    std::cout << current_case << " passed\n";
}

/// Exercises the paged path across native groups, both conflict outcomes and two durability boundaries.
void run_paged_consolidation_interleaving(const glifistore::test::ScratchDirectory& scratch, bool mixed) {
    using namespace glifistore;
    current_case = mixed ? "typed paged consolidation interleaving" : "paged consolidation interleaving";
    const Directory fixture(scratch.path() / (mixed ? "typed-paged-consolidation" : "paged-consolidation"));
    const auto path = fixture.path / "database.gsdb";
    constexpr std::int64_t rows = 769; // Three full BIGINT column blocks and a partial tail.
    const DatabaseOptions options{.enable_paged_consolidation = true, .enable_small_deferred_commit = false};

    const auto count = [](auto& owner, std::string_view table) {
        return take(owner.query("SELECT COUNT(*) FROM " + std::string(table))).rows.at(0).values.at(0);
    };
    {
        const auto db = take(Database::open(path, options));
        auto seed = take(db.begin_transaction());
        take(seed.execute(mixed ? "CREATE TABLE a_column (id BIGINT PRIMARY KEY NOT NULL, v BIGINT NOT NULL, "
                                  "flag BOOLEAN) STORAGE COLUMN"
                                : "CREATE TABLE a_column (id BIGINT PRIMARY KEY NOT NULL, v BIGINT NOT NULL) "
                                  "STORAGE COLUMN"));
        take(seed.execute("CREATE TABLE b_hybrid (id BIGINT NOT NULL, v BIGINT NOT NULL) STORAGE HYBRID"));
        take(seed.execute("CREATE TABLE z_points (n BIGINT) STORAGE ROW"));
        std::string column_rows = "INSERT INTO a_column VALUES ";
        std::string hybrid_rows = "INSERT INTO b_hybrid VALUES ";
        for (std::int64_t id = 1; id <= rows; ++id) {
            if (id > 1) {
                column_rows += ',';
                hybrid_rows += ',';
            }
            column_rows += '(' + std::to_string(id) + ',' + std::to_string(-id);
            if (mixed) {
                column_rows += id % 2 == 0 ? ",NULL" : ",TRUE";
            }
            column_rows += ')';
            hybrid_rows += '(' + std::to_string(id) + ',' + std::to_string(id) + ')';
        }
        take(seed.execute(column_rows));
        take(seed.execute(hybrid_rows));
        success(seed.commit());
    }
    // Reopen the installed main so its native fault observer names the final path.
    {
        const auto db = take(Database::open(path, options));
        const auto initial_bytes = std::filesystem::file_size(path);
        {
            PrivateOrHomeWriteCut cut{path, true};
            fault::Observer observer{&cut, PrivateOrHomeWriteCut::observe};
            const fault::ObserverScope scope(observer);
            const auto outcome = db.consolidate();
            require(cut.fired && !outcome && outcome.error().code == ErrorCode::io,
                    "the opt-in route reports a failed private transfer before publication");
        }
        require(std::filesystem::file_size(path) == initial_bytes && count(db, "a_column") == Value{rows},
                "rejected paged preparation does not change the durable table");

        auto pinned = take(db.begin_transaction());
        success(consolidate_after_insert(db, "INSERT INTO z_points VALUES (1)"));
        require(count(db, "a_column") == Value{rows} && count(db, "b_hybrid") == Value{rows} &&
                    count(db, "z_points") == Value{std::int64_t{1}} &&
                    count(pinned, "z_points") == Value{std::int64_t{0}},
                "one paged publication preserves the disjoint write and the older snapshot");
        pinned.rollback();
        const auto consolidated_extent = std::filesystem::file_size(path);
        success(db.consolidate());
        require(std::filesystem::file_size(path) == consolidated_extent,
                "a fully placed catalog has a no-op consolidation");
        take(db.execute("INSERT INTO a_column (id,v) VALUES (?, ?)", rows + 1, -(rows + 1)));
        const auto winner = "INSERT INTO a_column (id,v) VALUES (" + std::to_string(rows + 2) + ',' +
                            std::to_string(-(rows + 2)) + ')';
        const auto conflict = consolidate_after_insert(db, winner);
        require(!conflict && conflict.error().code == ErrorCode::conflict &&
                    count(db, "a_column") == Value{rows + 2},
                "a same-table interleaving rejects only the stale consolidation");
        {
            PrivateOrHomeWriteCut cut{path, false};
            fault::Observer observer{&cut, PrivateOrHomeWriteCut::observe};
            const fault::ObserverScope scope(observer);
            const auto outcome = db.consolidate();
            require(cut.fired, "the native post-WAL write cut reaches the reopened main descriptor");
            require(!outcome && outcome.error().code == ErrorCode::indeterminate,
                    "a failed home write leaves the complete consolidation WAL for recovery");
        }
    }
    {
        const auto file = take(storage::paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.at(0).table.consolidated_rows == rows + 2 &&
                    metadata.tables.at(1).table.consolidated_rows == rows,
                "redo installs both checked physical placements and the intervening rows");
    }
    const auto db = take(Database::open(path, options));
    require(count(db, "a_column") == Value{rows + 2} && count(db, "b_hybrid") == Value{rows} &&
                count(db, "z_points") == Value{std::int64_t{1}},
            "reopen keeps all acknowledged values across the paged route");
    if (mixed) {
        const std::array parameters{Value{rows + 2}};
        require(take(db.query("SELECT COUNT(flag) FROM a_column")).rows.at(0).values.at(0) ==
                        Value{(rows + 1) / 2} &&
                    take(db.query("SELECT flag FROM a_column WHERE id = ?", parameters))
                            .rows.at(0)
                            .values.at(0) == Value{},
                "recovery retains nullable typed coordinates and the appended defaults");
    }
}

/// A metadata-only placement settles its exact old children through ordinary WAL recovery.
void run_retained_placement_fault(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace paged = glifistore::storage::paged;
    current_case = "retained row placement interrupted publication";
    const Directory fixture(scratch.path() / "retained-placement-fault");
    const auto path = fixture.path / "database.gsdb";
    auto wal = path;
    wal += ".wal";
    const std::string payload(50'000, 'p');
    const Rows expected{{Value{1}, payload}, {Value{2}, Value{std::string{"tail"}}}};
    {
        const auto db = take(Database::open(path, {.enable_small_deferred_commit = false}));
        take(db.execute("CREATE TABLE retained (id BIGINT PRIMARY KEY NOT NULL, payload TEXT NOT NULL) "
                        "STORAGE HYBRID"));
        take(db.execute("INSERT INTO retained VALUES (1, ?), (2, 'tail')", payload));
    }
    const auto inspect = [&] {
        const auto file = take(paged::File::open(path));
        return std::pair{take(file->anchor()),
                         take(detail::read_paged_catalog_metadata(*file)).tables.front().table};
    };
    const auto [before, previous] = inspect();
    {
        const auto db = take(Database::open(path, {.enable_small_deferred_commit = false}));
        auto pinned = take(db.begin_transaction());
        require(query_rows(pinned, "retained", "id, payload") == expected,
                "the checked predecessor exposes its original overflow before publication");
        PrivateOrHomeWriteCut cut{path, false};
        {
            fault::Observer observer{&cut, PrivateOrHomeWriteCut::observe};
            const fault::ObserverScope scope(observer);
            const auto outcome = db.consolidate();
            require(cut.fired && !outcome && outcome.error().code == ErrorCode::indeterminate &&
                        std::filesystem::file_size(wal) != 0,
                    "interrupted home metadata writes retain the synchronized WAL for recovery");
        }
        const auto poisoned = db.query("SELECT id FROM retained");
        require(!poisoned && poisoned.error().code == ErrorCode::indeterminate,
                "the interrupted live authority exposes no partially published catalog");
    }
    const auto [after, current] = inspect();
    auto target = previous;
    target.advance_layout_revision(after.generation);
    target.consolidated_rows = 2;
    require(after.generation == before.generation + 1 && current == target &&
                std::filesystem::file_size(wal) == 0,
            "redo installs the single logical placement with unchanged physical children");
    const auto reopened = take(Database::open(path));
    require(query_rows(reopened, "retained", "id, payload") == expected,
            "recovered placement preserves all typed values and their external bytes");
}

struct DurableTransportPause {
    std::filesystem::path boundary_path;
    fault::Effect effect;
    std::binary_semaphore reached{0};
    std::binary_semaphore resume{0};
    bool fired = false;
    bool write_started = false;

    bool planning_read = false;

    /// Pause at the first commit-plan read or the selected completed synchronization.
    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& pause = *static_cast<DurableTransportPause*>(context);
        if (event.path == pause.boundary_path && event.operation == fault::Operation::write &&
            event.boundary == fault::Boundary::before) {
            pause.write_started = true;
        }
        const bool reached = pause.planning_read
                                 ? !pause.write_started && event.operation == fault::Operation::read &&
                                       event.boundary == fault::Boundary::before
                                 : pause.write_started && event.operation == fault::Operation::sync &&
                                       event.boundary == fault::Boundary::after;
        if (!pause.fired && event.path == pause.boundary_path && reached) {
            pause.fired = true;
            pause.reached.release();
            pause.resume.acquire();
            return {pause.effect};
        }
        return {};
    }
};

/// Release a test-paused writer before any reader or writer thread can unwind and join.
class ResumeTransport {
  public:
    explicit ResumeTransport(std::binary_semaphore& resume) noexcept : resume_(resume) {}

    ~ResumeTransport() {
        release();
    }

    ResumeTransport(const ResumeTransport&) = delete;
    ResumeTransport& operator=(const ResumeTransport&) = delete;

    void release() noexcept {
        if (std::exchange(pending_, false)) {
            resume_.release();
        }
    }

  private:
    std::binary_semaphore& resume_;
    bool pending_ = true;
};

struct PrivatePreparationPause {
    std::binary_semaphore reached{0};
    std::binary_semaphore resume{0};
    bool fired = false;

    /// Pause a private scratch transfer before the transaction can publish any bytes.
    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& pause = *static_cast<PrivatePreparationPause*>(context);
        if (!pause.fired && event.operation == fault::Operation::write &&
            event.boundary == fault::Boundary::before && event.path.native().ends_with("/payload")) {
            pause.fired = true;
            pause.reached.release();
            pause.resume.acquire();
        }
        return {};
    }
};

/// A separate transaction can stage and read its own rows while another private write is paused.
void run_private_preparation_overlap(const glifistore::test::ScratchDirectory& scratch, bool autocommit) {
    using namespace glifistore;
    using std::chrono::seconds;
    current_case =
        autocommit ? "concurrent autocommit input preparation" : "concurrent private SQL preparation";
    const Directory fixture(scratch.path() / (autocommit ? "autocommit-preparation" : "private-preparation"));
    const auto path = fixture.path / "database.gsdb";
    const DatabaseOptions options{.max_workers = 2};
    const auto db = take(Database::open(path, options));
    take(db.execute("CREATE TABLE left_table (id BIGINT NOT NULL, payload TEXT) STORAGE ROW"));
    take(db.execute("CREATE TABLE right_table (id BIGINT NOT NULL, payload TEXT) STORAGE ROW"));
    take(db.execute("INSERT INTO left_table VALUES (1, 'old')"));
    take(db.execute("INSERT INTO right_table VALUES (1, 'old')"));
    const Rows old{{Value{1}, Value{std::string{"old"}}}};
    // The autocommit result spool retains up to 128 KiB before spilling.
    const std::string wide(autocommit ? 200'000 : 50'000, 'a');
    const Rows left_target =
        autocommit ? Rows{old.front(), {Value{2}, Value{wide}}} : Rows{{Value{1}, Value{wide}}};
    const Rows right_private{{Value{1}, Value{std::string{"private"}}}};
    auto pinned = take(db.begin_transaction());

    PrivatePreparationPause pause;
    std::exception_ptr first_failure;
    std::exception_ptr second_failure;
    std::binary_semaphore second_done{0};
    std::jthread first([&] {
        try {
            if (autocommit) {
                fault::Observer observer{&pause, PrivatePreparationPause::observe};
                const fault::ObserverScope scope(observer);
                take(db.execute("INSERT INTO left_table VALUES (2, ?)", wide));
                return;
            }
            auto transaction = take(db.begin_transaction());
            {
                fault::Observer observer{&pause, PrivatePreparationPause::observe};
                const fault::ObserverScope scope(observer);
                take(transaction.execute("UPDATE left_table SET payload = ?", wide));
            }
            require(query_rows(transaction, "left_table", "id, payload") == left_target,
                    "the first prepared mutation owns its complete private rows");
            success(transaction.commit());
        } catch (...) {
            first_failure = std::current_exception();
        }
    });
    std::jthread second;
    ResumeTransport resume(pause.resume);
    const bool reached = pause.reached.try_acquire_for(seconds(10));
    if (reached) {
        second = std::jthread([&] {
            try {
                auto transaction = take(db.begin_transaction());
                take(transaction.execute("UPDATE right_table SET payload = 'private'"));
                require(query_rows(transaction, "right_table", "id, payload") == right_private &&
                            query_rows(db, "right_table", "id, payload") == old &&
                            query_rows(db, "left_table", "id, payload") == old,
                        "independent private staging and published reads agree while the first stage waits");
                transaction.rollback();
            } catch (...) {
                second_failure = std::current_exception();
            }
            second_done.release();
        });
    }
    const bool overlapped = reached && second_done.try_acquire_for(seconds(10));
    resume.release();
    first.join();
    if (second.joinable()) {
        second.join();
    }
    if (first_failure) {
        std::rethrow_exception(first_failure);
    }
    if (second_failure) {
        std::rethrow_exception(second_failure);
    }
    require(reached && pause.fired && overlapped,
            "a second private write completes while the first scratch transfer is paused");
    require(query_rows(db, "left_table", "id, payload") == left_target &&
                query_rows(db, "right_table", "id, payload") == old &&
                query_rows(pinned, "left_table", "id, payload") == old,
            "commit and rollback preserve the published and pinned generations");
}

struct ReadOverlapCase {
    std::string_view name;
    bool older_root;
    bool consolidated;
    bool wal_boundary;
    bool reject;
    bool planning_read = false;
};

/// Witness old-root SQL during private planning or armed transport, then ordinary ack or terminal poison.
void run_durable_read_overlap(const glifistore::test::ScratchDirectory& scratch, ReadOverlapCase scenario) {
    using namespace glifistore;
    namespace paged = glifistore::storage::paged;
    using std::chrono::seconds;
    current_case = std::string(scenario.name);
    const Directory fixture(scratch.path() / scenario.name);
    const auto path = fixture.path / "database.gsdb";
    const DatabaseOptions options{.max_workers = 2, .enable_small_deferred_commit = false};
    {
        const auto db = take(Database::open(path, options));
        take(db.execute(scenario.consolidated
                            ? "CREATE TABLE facts (id BIGINT PRIMARY KEY NOT NULL, a BIGINT NOT NULL, "
                              "b BIGINT NOT NULL) STORAGE COLUMN"
                            : "CREATE TABLE facts (id BIGINT PRIMARY KEY NOT NULL, a BIGINT NOT NULL, "
                              "b BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("INSERT INTO facts VALUES (1,0,0),(2,2,-2),(3,3,-3)"));
        if (scenario.consolidated) {
            success(db.consolidate());
        }
    }
    const auto [initial, previous] = [&] {
        const auto file = take(paged::File::open(path));
        const auto roots = take(file->root_set());
        require(roots.credit_count == 0 && !roots.previous_root.is_null(),
                "the overlap fixture admits a predecessor and no content credits");
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 1 &&
                    metadata.tables.front().table.segment_manifest.is_null() != scenario.consolidated,
                "the fixture uses its selected record or segment placement");
        return std::pair{take(file->anchor()), roots.previous_root};
    }();
    const auto base_value = scenario.older_root ? std::int64_t{10} : std::int64_t{0};
    const auto expected = [](std::int64_t a) -> Rows {
        return {{std::int64_t{1}, a, -a},
                {std::int64_t{2}, std::int64_t{2}, std::int64_t{-2}},
                {std::int64_t{3}, std::int64_t{3}, std::int64_t{-3}}};
    };
    constexpr auto point_sql = "SELECT id,a,b FROM facts WHERE id=1";
    const auto check_point = [&](auto& owner, std::int64_t a) {
        const auto result = take(owner.query(point_sql));
        require(result.rows.size() == 1 && result.rows.front().values == expected(a).front(),
                "the reached point belongs to the exact complete visible generation");
    };
    {
        // Reopening retains the actual main and WAL paths in the native fault observer.
        const auto db = take(Database::open(path, options));
        auto pinned = take(db.begin_transaction());
        if (scenario.older_root) {
            take(db.execute("UPDATE facts SET a=10,b=-10 WHERE id=1"));
        }
        check_point(db, base_value);
        check_point(pinned, 0);
        DurableTransportPause pause{scenario.wal_boundary ? std::filesystem::path(path.string() + ".wal")
                                                          : path,
                                    scenario.reject ? fault::Effect::fail_io : fault::Effect::proceed};
        pause.planning_read = scenario.planning_read;
        std::optional<Result<void>> writer_result;
        std::exception_ptr writer_failure;
        std::exception_ptr reader_failure;
        std::binary_semaphore reader_done{0};
        std::jthread writer([&] {
            try {
                auto transaction = take(db.begin_transaction());
                take(transaction.execute("UPDATE facts SET a=20,b=-20 WHERE id=1"));
                fault::Observer observer{&pause, DurableTransportPause::observe, scenario.planning_read};
                const fault::ObserverScope scope(observer);
                writer_result.emplace(transaction.commit());
            } catch (...) {
                writer_failure = std::current_exception();
            }
        });
        std::jthread reader;
        ResumeTransport resume(pause.resume);
        const bool reached = pause.reached.try_acquire_for(seconds(10));
        if (reached) {
            reader = std::jthread([&] {
                try {
                    check_point(db, base_value);
                    check_point(pinned, 0);
                    auto pages = take(db.query_pages("SELECT id,a,b FROM facts ORDER BY id"));
                    Rows actual;
                    while (const auto batch = take(pages.next())) {
                        for (const auto& row : *batch) {
                            actual.push_back(row.values);
                        }
                    }
                    require(actual == expected(base_value), "paged result delivers the whole published base");
                } catch (...) {
                    reader_failure = std::current_exception();
                }
                reader_done.release();
            });
        }
        const bool overlapped = reached && reader_done.try_acquire_for(seconds(10));
        resume.release();
        writer.join();
        if (reader.joinable()) {
            reader.join();
        }
        if (writer_failure) {
            std::rethrow_exception(writer_failure);
        }
        if (reader_failure) {
            std::rethrow_exception(reader_failure);
        }
        require(reached && pause.fired && writer_result && overlapped,
                "checked old-root readers complete while the durable writer remains paused");
        if (scenario.reject) {
            require(!*writer_result && writer_result->error().code == ErrorCode::indeterminate,
                    "a rejected armed transfer keeps the ordinary indeterminate outcome");
            const auto poisoned = db.query(point_sql);
            const auto pinned_poisoned = pinned.query(point_sql);
            require(!poisoned && poisoned.error().code == ErrorCode::indeterminate && !pinned_poisoned &&
                        pinned_poisoned.error().code == ErrorCode::indeterminate,
                    "terminal poison applies to new and earlier pinned read calls");
        } else {
            success(std::move(*writer_result));
            check_point(db, 20);
            check_point(pinned, 0);
        }
        pinned.rollback();
    }
    // Both chosen failure cuts occur after a complete synchronized WAL. Reopen must install its target.
    {
        const auto file = take(paged::File::open(path));
        const auto target = take(file->anchor());
        if (scenario.older_root) {
            require(target.generation == initial.generation + 2 && target.root.id > initial.high_water,
                    "the older root forces a fresh tail RootSet during the overlap");
        } else {
            require(target.generation == initial.generation + 1 && target.root.id == previous.id,
                    "the admitted predecessor is reused without exposing its new incarnation");
        }
    }
    const auto reopened = take(Database::open(path, options));
    require(query_rows(reopened, "facts", "id,a,b") == expected(20),
            "reopened publication retains the exact complete successor");
}

/// Hold the elected collector outside the queue lock until the requested members are registered.
struct GroupRendezvous {
    explicit GroupRendezvous(std::ptrdiff_t count) : registered(count) {}

    std::latch registered;
    std::binary_semaphore elected{0};
    std::binary_semaphore resume{0};

    static void queued(void* context) noexcept {
        static_cast<GroupRendezvous*>(context)->registered.count_down();
    }

    static void collect(void* context) noexcept {
        auto& gate = *static_cast<GroupRendezvous*>(context);
        gate.elected.release();
        gate.resume.acquire();
    }
};

struct GroupIoProbe {
    enum class Cut { none, wal_write, main_sync };
    const std::filesystem::path& main;
    Cut cut;
    std::size_t main_syncs = 0;
    std::size_t wal_syncs = 0;
    std::uint64_t wal_write_bytes = 0;
    bool fired = false;

    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& probe = *static_cast<GroupIoProbe*>(context);
        if (event.boundary != fault::Boundary::before) {
            return {};
        }
        const bool main = event.path == probe.main;
        const bool wal = event.path.native().ends_with(".wal");
        if (event.operation == fault::Operation::sync) {
            probe.main_syncs += static_cast<std::size_t>(main);
            probe.wal_syncs += static_cast<std::size_t>(wal);
        }
        if (wal && event.operation == fault::Operation::write) {
            probe.wal_write_bytes += event.requested;
        }
        if (!probe.fired &&
            ((probe.cut == Cut::wal_write && wal && event.operation == fault::Operation::write) ||
             (probe.cut == Cut::main_sync && main && event.operation == fault::Operation::sync))) {
            probe.fired = true;
            return {fault::Effect::fail_io, 0};
        }
        return {};
    }
};

struct CensusIndexReads {
    const std::filesystem::path& main;
    std::span<const std::uint64_t> offsets;
    std::optional<std::uint64_t> cut;
    std::size_t count{};
    bool fired{};

    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& trace = *static_cast<CensusIndexReads*>(context);
        if (event.operation == fault::Operation::read && event.boundary == fault::Boundary::before &&
            event.path == trace.main &&
            std::ranges::find(trace.offsets, event.offset) != trace.offsets.end()) {
            ++trace.count;
            if (!trace.fired && trace.cut == event.offset) {
                trace.fired = true;
                return {fault::Effect::fail_io, 0};
            }
        }
        return {};
    }
};

/// Check actual commit-time metadata reads across exact ownership and a later rebase.
void private_replacement_inventory(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace paged = storage::paged;
    current_case = "private-replacement-inventory";
    const Directory fixture(scratch.path() / current_case);
    const auto path = fixture.path / "database.gsdb";
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE a_point (id BIGINT PRIMARY KEY,value BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO a_point VALUES (1,10),(2,20)"));
        take(db.execute("CREATE TABLE untouched (id BIGINT PRIMARY KEY)"));
        success(db.checkpoint());
    }
    const auto offset = [&] {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 2 && metadata.tables.back().name == "untouched",
                "the observation targets the independent second descriptor");
        return take(paged::page_offset(metadata.tables.back().descriptor.id));
    }();
    const std::array offsets{offset};
    {
        const auto db = take(Database::open(path));
        auto first = take(db.begin_transaction());
        CensusIndexReads cold{path, offsets, offset};
        {
            fault::Observer observer{&cold, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            auto failed = first.execute("UPDATE a_point SET value=11 WHERE id=1");
            require(cold.fired && !failed && failed.error().code == ErrorCode::io,
                    "an unproved catalog still reaches and rejects the first failed descriptor read");
        }
        first.rollback();
        auto single = take(db.begin_transaction());
        take(single.execute("UPDATE a_point SET value=11 WHERE id=1"));
        CensusIndexReads exact{path, offsets, offset};
        {
            fault::Observer observer{&exact, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            success(single.commit());
        }
        require(exact.count == 0, "an exact owner borrows the admitted inventory");
        auto stale = take(db.begin_transaction());
        take(stale.execute("UPDATE a_point SET value=22 WHERE id=2"));
        take(db.execute("UPDATE a_point SET value=12 WHERE id=1"));
        CensusIndexReads changed{path, offsets, std::nullopt};
        {
            fault::Observer observer{&changed, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            success(stale.commit());
        }
        require(changed.count > 0, "a changed generation rechecks current catalog authority");
    }
    const auto reopened = take(Database::open(path));
    require(query_rows(reopened, "a_point", "id,value") ==
                    Rows{{Value{1}, Value{12}}, {Value{2}, Value{22}}} &&
                query_rows(reopened, "untouched", "id").empty(),
            "private preparation preserves both writes and the untouched table after reopen");
}

/// Verify native index transfers, the original logical page budget and first cold SQL mutation.
void cold_catalog_census(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace paged = storage::paged;
    constexpr std::size_t rows = 2'048;
    constexpr std::size_t columns = 8;
    constexpr std::size_t batch = 256;
    for (const bool descending : {false, true}) {
        current_case = descending ? "reverse-census" : "ordered-census";
        const Directory fixture(scratch.path() / current_case);
        const auto path = fixture.path / "census.gsdb";
        {
            const auto db = take(Database::open(path, {.max_workers = 1}));
            take(db.execute("CREATE TABLE data (id BIGINT PRIMARY KEY,v1 BIGINT NOT NULL,v2 BIGINT NOT NULL,"
                            "v3 BIGINT NOT NULL,v4 BIGINT NOT NULL,v5 BIGINT NOT NULL,v6 BIGINT NOT NULL,"
                            "v7 BIGINT NOT NULL)"));
            auto transaction = take(db.begin_transaction());
            std::string insert = "INSERT INTO data VALUES ";
            for (std::size_t row = 0; row < batch; ++row) {
                if (row != 0) {
                    insert += ',';
                }
                insert += "(?,?,?,?,?,?,?,?)";
            }
            std::vector<Value> values;
            values.reserve(batch * columns);
            for (std::size_t first = 0; first < rows; first += batch) {
                values.clear();
                for (std::size_t i = first; i < first + batch; ++i) {
                    const auto key = static_cast<std::int64_t>(descending ? rows - 1 - i : i);
                    for (std::size_t column = 0; column < columns; ++column) {
                        values.emplace_back(key + static_cast<std::int64_t>(column));
                    }
                }
                require(take(transaction.execute(insert, values)).affected_rows == batch,
                        "prepare every dense row in native encounter order");
            }
            success(transaction.commit());
        }
        auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 1, "one bounded dense source table");
        const auto& table = metadata.tables.front().table;
        paged::PageImage image;
        success(file->read_page(table.primary_index, paged::PageKind::index, image));
        const auto root =
            take(paged::PrimaryIndexView::open(image, table.primary_index, take(file->anchor()).identity,
                                               {table.table_id, table.schema_version, SqlType::bigint, 0}));
        require(root.height() == 1 && root.size() > 1, "catalog proof crosses multiple native index leaves");
        std::vector<std::uint64_t> offsets{take(paged::page_offset(table.primary_index.id))};
        for (std::size_t slot = 0; slot < root.size(); ++slot) {
            offsets.push_back(take(paged::page_offset(root.child(slot)->id)));
        }
        CensusIndexReads ordinary_reads{path, offsets, std::nullopt};
        detail::PagedCatalogSummary ordinary{};
        {
            fault::Observer observer{&ordinary_reads, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            ordinary = take(detail::read_paged_catalog(*file));
        }
        require(ordinary.live_rows == rows && ordinary.primary_keys == rows &&
                    ordinary_reads.count == rows * 2 + offsets.size(),
                "ordinary census reaches two index pages per row and then the complete index tree");
        auto epoch = take(file->pin_root_epoch());
        CensusIndexReads native_reads{path, offsets, std::nullopt};
        detail::PagedCatalogExtent measured{};
        {
            fault::Observer observer{&native_reads, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            measured = take(detail::measure_paged_catalog(*file, *epoch, ordinary.page_reads));
        }
        const auto recovered = take(detail::recover_paged_catalog(*file));
        require(measured.anchor == epoch->anchor() && measured.bytes == recovered.canonical_catalog_extent &&
                    measured.cells == rows * columns && measured.tables.size() == 1 &&
                    measured.tables.front().rows == rows &&
                    native_reads.count == offsets.size() * (descending ? 2 : 1),
                "checked frames verify every row with one physical ordered index traversal and ordinary "
                "reverse fallback");
        const auto bound = ordinary.page_reads - 1;
        const auto ordinary_limited = detail::read_paged_catalog(*file, {.max_page_reads = bound});
        const auto native_limited = detail::measure_paged_catalog(*file, *epoch, bound);
        require(!ordinary_limited && !native_limited && ordinary_limited.error().code == ErrorCode::limit &&
                    native_limited.error().code == ordinary_limited.error().code &&
                    native_limited.error().message == ordinary_limited.error().message,
                "reused nodes and omitted complete traversal debit the original page-read budget");
        CensusIndexReads cut{path, offsets, offsets.back()};
        {
            fault::Observer observer{&cut, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            const auto rejected = detail::measure_paged_catalog(*file, *epoch);
            require(cut.fired && !rejected && rejected.error().code == ErrorCode::io &&
                        rejected.error().message == "injected VFS I/O failure",
                    "a newly reached leaf transfer preserves its first native I/O failure");
        }
        epoch.reset();
        file.reset();
        const auto db = take(Database::open(path, {.max_workers = 1, .enable_group_commit = true}));
        auto transaction = take(db.begin_transaction());
        CensusIndexReads cold{path, offsets, std::nullopt};
        {
            fault::Observer observer{&cold, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            require(take(transaction.execute("UPDATE data SET v7 = v7 + 1 WHERE id = 0")).affected_rows == 1,
                    "the cold private writer reaches the same checked checkpoint and exact row");
        }
        require(cold.count <= offsets.size() * (descending ? 2 : 1) + 8,
                "cold SQL prepares without redoing the index traversal for every source key");
        success(transaction.commit());
        const auto result = take(db.query("SELECT * FROM data ORDER BY id"));
        require(result.rows.size() == rows, "all original rows remain visible after commit");
        for (std::size_t row = 0; row < rows; ++row) {
            require(result.rows[row].values.size() == columns, "the complete schema remains visible");
            for (std::size_t col = 0; col < columns; ++col) {
                const auto expected = static_cast<std::int64_t>(row + col + (row == 0 && col == 7 ? 1 : 0));
                require(result.rows[row].values[col] == Value{expected},
                        "cold prepare and durable publication preserve every logical cell");
            }
        }
        std::cout << current_case << ": index pages " << offsets.size() << ", ordinary requested reads "
                  << ordinary_reads.count << ", measured requested reads " << native_reads.count
                  << ", cold SQL requested reads " << cold.count << '\n';
    }
}

/// The exact group fixture exercises capacity fallback, stale validation, and common armed outcomes.
void bounded_group_commit(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    using Cut = GroupIoProbe::Cut;
    constexpr std::string_view update = "UPDATE edits SET amount = amount + 1 WHERE id = ?";

    struct Scenario {
        std::string_view name;
        Cut cut;
        bool cow;
        bool automatic = false;
    };

    constexpr std::array cases{Scenario{"ordinary", Cut::none, false},
                               Scenario{"cow", Cut::none, true},
                               Scenario{"wal-cut", Cut::wal_write, false},
                               Scenario{"main-cut", Cut::main_sync, false},
                               Scenario{"auto-ordinary", Cut::none, false, true},
                               Scenario{"auto-wal-cut", Cut::wal_write, false, true},
                               Scenario{"auto-main-cut", Cut::main_sync, false, true}};
    for (const auto& scenario : cases) {
        const auto cut = scenario.cut;
        current_case = "group publication " + std::string(scenario.name);
        const auto path = scratch.path() / ("group-commit-" + std::string(scenario.name) + ".gsdb");
        const auto capacity = cut == Cut::none ? detail::kMaxGroupCommitParticipants : std::size_t{2};
        Rows original;
        {
            const auto db = take(Database::open(path, {.max_workers = 1}));
            take(
                db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
            for (std::size_t index = 0; index <= capacity; ++index) {
                const auto key = static_cast<std::int64_t>(index + 1);
                take(db.execute("INSERT INTO edits VALUES (?, ?)", key, key * 10));
                original.push_back({Value{key}, Value{key * 10}});
            }
        }
        const auto prior_generation = [&] {
            auto file = take(storage::paged::File::open(path));
            return take(file->anchor()).generation;
        }();
        auto target = original;
        for (std::size_t index = 0; index < capacity; ++index) {
            target[index][1] = Value{std::get<std::int64_t>(original[index][1]) + 1};
        }
        if (cut == Cut::none) {
            target.back()[1] = Value{std::get<std::int64_t>(original.back()[1]) + 1};
        }
        {
            const auto db = take(Database::open(path, {.max_workers = 1,
                                                       .enable_cow_commit = scenario.cow,
                                                       .enable_group_commit = !scenario.automatic,
                                                       .enable_small_deferred_commit = false}));
            auto pinned = take(db.begin_transaction());
            std::vector<Transaction> transactions;
            transactions.reserve(capacity);
            for (std::size_t index = 0; index < capacity; ++index) {
                auto member = take(db.begin_transaction());
                require(take(member.execute(update, static_cast<std::int64_t>(index + 1))).affected_rows == 1,
                        "prepare one independent exact-hit row");
                transactions.push_back(std::move(member));
            }
            GroupRendezvous rendezvous(static_cast<std::ptrdiff_t>(capacity));
            GroupIoProbe probe{path, cut};
            std::vector<Result<void>> results(capacity);
            std::vector<std::jthread> workers;
            workers.reserve(capacity);
            workers.emplace_back([&] {
                group::Observer event{&rendezvous, GroupRendezvous::queued, GroupRendezvous::collect};
                group::ObserverScope group_scope(event);
                fault::Observer io{&probe, GroupIoProbe::observe};
                fault::ObserverScope io_scope(io);
                results.front() = transactions.front().commit();
            });
            rendezvous.elected.acquire();
            for (std::size_t index = 1; index < capacity; ++index) {
                workers.emplace_back([&, index] {
                    group::Observer event{&rendezvous, GroupRendezvous::queued, nullptr};
                    group::ObserverScope group_scope(event);
                    results[index] = transactions[index].commit();
                });
            }
            rendezvous.registered.wait();
            std::optional<Result<QueryResult>> extra;
            if (cut == Cut::none) {
                // The queue is full. An overlapping ninth caller uses the existing writer route;
                // all eight captured members must then validate their stale disjoint rows.
                extra.emplace(db.execute(update, static_cast<std::int64_t>(capacity + 1)));
            }
            rendezvous.resume.release();
            workers.clear();
            if (cut == Cut::none) {
                require(extra && *extra && (**extra).affected_rows == 1,
                        "a full queue delegates the ninth request to ordinary publication");
                for (auto& result : results) {
                    success(std::move(result));
                }
                require(probe.main_syncs == 1 && probe.wal_syncs == 2,
                        "eight group members share one three-sync publication");
                if (scenario.cow) {
                    require(probe.wal_write_bytes == 160,
                            "grouped fresh COW uses the exact metadata-only marker");
                } else {
                    require(probe.wal_write_bytes > 160, "ordinary grouped redo retains checked page images");
                }
                require(query_rows(db, "edits", "id, amount") == target &&
                            query_rows(pinned, "edits", "id, amount") == original,
                        "new readers see the complete union while the old snapshot remains intact");
            } else {
                require(probe.fired, "group reaches selected armed I/O boundary");
                for (const auto& result : results) {
                    require(!result && result.error().code == ErrorCode::indeterminate,
                            "every armed group member returns indeterminate");
                }
                for (auto& member : transactions) {
                    const auto closed = member.commit();
                    require(!closed && closed.error().code == ErrorCode::closed,
                            "indeterminate group releases every private transaction");
                }
            }
            pinned.rollback();
        }
        {
            const auto file = take(storage::paged::File::open(path));
            const auto generation = take(file->anchor()).generation;
            const auto expected = prior_generation + (cut == Cut::none ? 2 : cut == Cut::main_sync ? 1 : 0);
            require(generation == expected,
                    "the group changes exactly one physical generation or rolls back");
        }
        const auto reopened = take(Database::open(path));
        require(query_rows(reopened, "edits", "id, amount") == (cut == Cut::wal_write ? original : target),
                "recovery cannot expose a partial group");
    }
}

/// A prospective registration is bounded and disappears with the disqualified private history.
void automatic_group_registration(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    current_case = "automatic group registration lifetime and capacity";
    const auto path = scratch.path() / "automatic-group-registration.gsdb";
    const auto db = take(Database::open(path, {.max_workers = 1}));
    take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
    constexpr std::string_view update = "UPDATE edits SET amount = amount + 1 WHERE id = ?";
    constexpr auto capacity = detail::kMaxGroupCommitRegistrations;
    for (std::uint32_t key = 1; key <= capacity + 2; ++key) {
        take(db.execute("INSERT INTO edits VALUES (?, ?)", static_cast<std::int64_t>(key),
                        static_cast<std::int64_t>(key * 10)));
    }
    std::size_t queued = 0;
    group::Observer event{&queued, [](void* count) noexcept { ++*static_cast<std::size_t*>(count); },
                          nullptr};
    const group::ObserverScope scope(event);
    // Read-only, failed and abandoned prospective histories cannot make the single writer wait.
    auto read_only = take(db.begin_transaction());
    take(read_only.query("SELECT amount FROM edits WHERE id = 1"));
    auto disqualified = take(db.begin_transaction());
    take(disqualified.execute(update, std::int64_t{1}));
    take(disqualified.query("SELECT amount FROM edits WHERE id = 1"));
    auto rejected = take(db.begin_transaction());
    take(rejected.execute(update, std::int64_t{2}));
    const auto bad = rejected.execute("UPDATE edits SET missing = 1 WHERE id = 2");
    require(!bad, "a rejected database-dependent statement closes the bounded history");
    auto abandoned = take(db.begin_transaction());
    take(abandoned.execute(update, std::int64_t{3}));
    abandoned.rollback();
    auto single = take(db.begin_transaction());
    take(single.execute(update, std::int64_t{4}));
    success(single.commit());
    require(queued == 0, "single writer avoids collection despite inactive potential owners");
    disqualified.rollback();
    rejected.rollback();
    read_only.rollback();

    std::vector<Transaction> held;
    held.reserve(capacity);
    for (std::uint32_t key = 1; key <= capacity; ++key) {
        auto member = take(db.begin_transaction());
        take(member.execute(update, static_cast<std::int64_t>(key)));
        held.push_back(std::move(member));
    }
    auto overflow = take(db.begin_transaction());
    take(overflow.execute(update, static_cast<std::int64_t>(capacity + 1)));
    success(overflow.commit());
    require(queued == 0, "a full prospective registration count declines the extra hint");
    held.clear();
    auto after = take(db.begin_transaction());
    take(after.execute(update, static_cast<std::int64_t>(capacity + 2)));
    success(after.commit());
    require(queued == 0, "destroying every private owner releases the complete count");
    const auto rows = take(db.query("SELECT id, amount FROM edits ORDER BY id"));
    require(rows.rows.size() == capacity + 2, "registration does not change relation cardinality");
    for (std::uint32_t index = 0; index < capacity + 2; ++index) {
        const auto key = static_cast<std::int64_t>(index + 1);
        const auto changed = key == 4 || index >= capacity;
        require(rows.rows[index].values == std::vector<Value>{Value{key}, Value{key * 10 + changed}},
                "only committed private histories change their exact cells");
    }
}

/// Independent exact-hit histories across tables share a single catalog/root publication.
void multi_table_group_commit(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    using Cut = GroupIoProbe::Cut;
    constexpr std::array cuts{Cut::none, Cut::wal_write, Cut::main_sync};
    const Rows old_a{{Value{1}, Value{10}}, {Value{2}, Value{20}}};
    const Rows old_b{{Value{1}, Value{100}, Value{10}},
                     {Value{2}, Value{200}, Value{20}},
                     {Value{3}, Value{300}, Value{30}}};
    const Rows base_a{{Value{1}, Value{10}}, {Value{2}, Value{20}}, {Value{3}, Value{30}}};
    const Rows base_b{{Value{2}, Value{200}, Value{20}}, {Value{3}, Value{300}, Value{30}}};
    const Rows target_a{{Value{1}, Value{11}}, {Value{2}, Value{21}}, {Value{3}, Value{30}}};
    const Rows target_b{{Value{2}, Value{202}, Value{20}}, {Value{3}, Value{300}, Value{33}}};
    for (std::size_t scenario = 0; scenario < cuts.size(); ++scenario) {
        const auto cut = cuts[scenario];
        current_case = "multi-table group publication " + std::to_string(scenario);
        const auto path = scratch.path() / ("multi-group-" + std::to_string(scenario) + ".gsdb");
        {
            const auto db = take(Database::open(path, {.max_workers = 1}));
            take(db.execute("CREATE TABLE a (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
            take(db.execute("CREATE TABLE b (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL, "
                            "other BIGINT NOT NULL) STORAGE ROW"));
            take(db.execute("INSERT INTO a VALUES (1, 10), (2, 20)"));
            take(db.execute("INSERT INTO b VALUES (1, 100, 10), (2, 200, 20), (3, 300, 30)"));
        }
        const auto generation = [&] {
            const auto file = take(storage::paged::File::open(path));
            return take(file->anchor()).generation;
        }();
        {
            const auto db = take(Database::open(
                path,
                {.max_workers = 1, .enable_group_commit = true, .enable_small_deferred_commit = false}));
            auto pinned = take(db.begin_transaction());
            auto left = take(db.begin_transaction());
            auto right = take(db.begin_transaction());
            // Both callers update two tables, including the same numeric key in different tables.
            take(left.execute("UPDATE a SET amount = amount + 1 WHERE id = 2"));
            take(left.execute("UPDATE b SET other = other + 3 WHERE id >= 3 AND id <= 4"));
            take(right.execute("UPDATE a SET amount = amount + 1 WHERE id >= 0 AND id <= 1"));
            take(right.execute("UPDATE b SET amount = amount + 2 WHERE id = 2"));
            // Different live count and rank geometry in each table before the group's admission.
            take(db.execute("INSERT INTO a VALUES (3, 30)"));
            take(db.execute("DELETE FROM b WHERE id = 1"));
            GroupRendezvous rendezvous(2);
            GroupIoProbe io_probe{path, cut};
            Result<void> left_result;
            Result<void> right_result;
            std::jthread leader([&] {
                group::Observer event{&rendezvous, GroupRendezvous::queued, GroupRendezvous::collect};
                group::ObserverScope group_scope(event);
                fault::Observer io{&io_probe, GroupIoProbe::observe};
                fault::ObserverScope io_scope(io);
                left_result = left.commit();
            });
            rendezvous.elected.acquire();
            std::jthread follower([&] {
                group::Observer event{&rendezvous, GroupRendezvous::queued, nullptr};
                group::ObserverScope scope(event);
                right_result = right.commit();
            });
            rendezvous.registered.wait();
            rendezvous.resume.release();
            leader.join();
            follower.join();
            if (cut == Cut::none) {
                success(std::move(left_result));
                success(std::move(right_result));
                require(io_probe.main_syncs == 1 && io_probe.wal_syncs == 2,
                        "the independent multi-table group shares one three-sync boundary");
                require(query_rows(db, "a", "id, amount") == target_a &&
                            query_rows(db, "b", "id, amount, other") == target_b &&
                            query_rows(pinned, "a", "id, amount") == old_a &&
                            query_rows(pinned, "b", "id, amount, other") == old_b,
                        "the complete grouped successor and pinned old cells are visible");
            } else {
                require(io_probe.fired && !left_result && !right_result &&
                            left_result.error().code == ErrorCode::indeterminate &&
                            right_result.error().code == ErrorCode::indeterminate,
                        "every member receives the same armed failure outcome");
                const auto closed_left = left.commit();
                const auto closed_right = right.commit();
                require(!closed_left && closed_left.error().code == ErrorCode::closed && !closed_right &&
                            closed_right.error().code == ErrorCode::closed,
                        "both member contexts close after the indeterminate outcome");
            }
        }
        {
            const auto file = take(storage::paged::File::open(path));
            const auto expected = generation + (cut == Cut::wal_write ? 2 : 3);
            require(take(file->anchor()).generation == expected,
                    "the full union requires exactly one new generation after the two independent mutations");
        }
        const auto reopened = take(Database::open(path));
        require(query_rows(reopened, "a", "id, amount") == (cut == Cut::wal_write ? base_a : target_a) &&
                    query_rows(reopened, "b", "id, amount, other") ==
                        (cut == Cut::wal_write ? base_b : target_b),
                "recovery admits only a complete multi-table successor or its exact predecessor");
    }
}

/// Disjoint structural and replacement histories use the one-table mixed writer.
void structural_group_commit(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    using Cut = GroupIoProbe::Cut;
    constexpr std::array cuts{Cut::none, Cut::wal_write, Cut::main_sync};
    const Rows old_rows{
        {Value{1}, Value{10}}, {Value{3}, Value{30}}, {Value{5}, Value{50}}, {Value{9}, Value{90}}};
    const Rows predecessor{
        {Value{1}, Value{10}}, {Value{3}, Value{30}}, {Value{5}, Value{50}}, {Value{7}, Value{70}}};
    const Rows target{{Value{3}, Value{31}}, {Value{7}, Value{70}}};
    for (std::size_t scenario = 0; scenario < cuts.size(); ++scenario) {
        const auto cut = cuts[scenario];
        current_case = "structural group publication " + std::to_string(scenario);
        const auto path = scratch.path() / ("structural-group-" + std::to_string(scenario) + ".gsdb");
        {
            const auto db = take(Database::open(path, {.max_workers = 1}));
            take(
                db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
            take(db.execute("INSERT INTO edits VALUES (1,10),(3,30),(5,50),(9,90)"));
        }
        const auto generation = [&] {
            const auto file = take(storage::paged::File::open(path));
            return take(file->anchor()).generation;
        }();
        {
            const auto db = take(Database::open(
                path,
                {.max_workers = 1, .enable_group_commit = true, .enable_small_deferred_commit = false}));
            auto pinned = take(db.begin_transaction());
            auto first = take(db.begin_transaction());
            auto second = take(db.begin_transaction());
            require(take(first.execute("DELETE FROM edits WHERE id >= 1 AND id <= 2")).affected_rows == 1,
                    "first member erases one hit and observes a hole");
            require(take(first.execute("UPDATE edits SET amount = 999 WHERE id = 1")).affected_rows == 0,
                    "the private miss is covered by the original erased hit");
            take(second.execute("DELETE FROM edits WHERE id = 5"));
            take(second.execute("UPDATE edits SET amount = amount + 1 WHERE id = 3"));
            take(db.execute("INSERT INTO edits VALUES (7,70)"));
            take(db.execute("DELETE FROM edits WHERE id = 9"));
            GroupRendezvous rendezvous(2);
            GroupIoProbe io_probe{path, cut};
            Result<void> first_result;
            Result<void> second_result;
            std::jthread leader([&] {
                group::Observer event{&rendezvous, GroupRendezvous::queued, GroupRendezvous::collect};
                group::ObserverScope group_scope(event);
                fault::Observer io{&io_probe, GroupIoProbe::observe};
                fault::ObserverScope io_scope(io);
                first_result = first.commit();
            });
            rendezvous.elected.acquire();
            std::jthread follower([&] {
                group::Observer event{&rendezvous, GroupRendezvous::queued, nullptr};
                group::ObserverScope group_scope(event);
                second_result = second.commit();
            });
            rendezvous.registered.wait();
            rendezvous.resume.release();
            leader.join();
            follower.join();
            if (cut == Cut::none) {
                success(std::move(first_result));
                success(std::move(second_result));
                require(io_probe.main_syncs == 1 && io_probe.wal_syncs == 2,
                        "both structural members share one publication boundary");
                require(query_rows(db, "edits", "id, amount") == target &&
                            query_rows(pinned, "edits", "id, amount") == old_rows,
                        "the grouped sparse union and previous snapshot are exact");
            } else {
                require(io_probe.fired && !first_result && !second_result &&
                            first_result.error().code == ErrorCode::indeterminate &&
                            second_result.error().code == ErrorCode::indeterminate,
                        "the complete structural group receives its common armed outcome");
            }
        }
        {
            const auto file = take(storage::paged::File::open(path));
            const auto expected = generation + (cut == Cut::wal_write ? 2 : 3);
            require(take(file->anchor()).generation == expected,
                    "the union publishes one successor after two disjoint structural changes");
        }
        const auto reopened = take(Database::open(path));
        require(query_rows(reopened, "edits", "id, amount") == (cut == Cut::wal_write ? predecessor : target),
                "the recovered state admits exactly the complete group or predecessor");
    }
}

/// The ordinary scalar DELETE entry point can also join a structural publication.
void autocommit_erasure_group(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    current_case = "group autocommit erasure";
    const auto path = scratch.path() / "autocommit-erasure-group.gsdb";
    const Rows old_rows{{Value{1}, Value{10}}, {Value{2}, Value{20}}, {Value{3}, Value{30}}};
    const Rows target{{Value{2}, Value{20}}};
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("INSERT INTO edits VALUES (1,10),(2,20),(3,30)"));
    }
    const auto generation = [&] {
        const auto file = take(storage::paged::File::open(path));
        return take(file->anchor()).generation;
    }();
    {
        const auto db = take(Database::open(
            path, {.max_workers = 1, .enable_group_commit = true, .enable_deferred_checkpoint = true}));
        auto pinned = take(db.begin_transaction());
        GroupRendezvous rendezvous(2);
        Result<QueryResult> first;
        Result<QueryResult> second;
        std::jthread leader([&] {
            group::Observer event{&rendezvous, GroupRendezvous::queued, GroupRendezvous::collect};
            group::ObserverScope scope(event);
            first = db.execute("DELETE FROM edits WHERE id = ?", 1);
        });
        rendezvous.elected.acquire();
        std::jthread follower([&] {
            group::Observer event{&rendezvous, GroupRendezvous::queued, nullptr};
            group::ObserverScope scope(event);
            second = db.execute("DELETE FROM edits WHERE id = ?", 3);
        });
        rendezvous.registered.wait();
        rendezvous.resume.release();
        leader.join();
        follower.join();
        require(first && second && first->affected_rows == 1 && second->affected_rows == 1,
                "both scalar autocommit DELETEs acknowledge their own affected count");
        require(query_rows(db, "edits", "id, amount") == target &&
                    query_rows(pinned, "edits", "id, amount") == old_rows,
                "the grouped successor and pinned old rows remain exact");
        success(db.checkpoint());
    }
    {
        const auto file = take(storage::paged::File::open(path));
        require(take(file->anchor()).generation == generation + 1,
                "two autocommit erasures share one durable generation");
    }
    const auto reopened = take(Database::open(path));
    require(query_rows(reopened, "edits", "id, amount") == target, "autocommit group recovers both erasures");
}

/// Both independent contexts survive a definite allocation rejection during group planning.
void group_prepare_allocation_failure(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    current_case = "group pre-arm allocation failure";
    const auto path = scratch.path() / "group-allocation.gsdb";
    const auto db = take(Database::open(path, {.max_workers = 1, .enable_group_commit = true}));
    take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
    take(db.execute("INSERT INTO edits VALUES (1, 10), (2, 20)"));
    auto first = take(db.begin_transaction());
    auto second = take(db.begin_transaction());
    take(first.execute("UPDATE edits SET amount = 11 WHERE id = 1"));
    take(second.execute("UPDATE edits SET amount = 21 WHERE id = 2"));
    GroupRendezvous rendezvous(2);
    Result<void> first_result;
    Result<void> second_result;
    std::jthread leader([&] {
        group::Observer event{&rendezvous, GroupRendezvous::queued, GroupRendezvous::collect};
        group::ObserverScope scope(event);
        glifistore::test::AllocationFailure fail;
        first_result = first.commit();
    });
    rendezvous.elected.acquire();
    std::jthread follower([&] {
        group::Observer event{&rendezvous, GroupRendezvous::queued, nullptr};
        group::ObserverScope scope(event);
        second_result = second.commit();
    });
    rendezvous.registered.wait();
    rendezvous.resume.release();
    leader.join();
    follower.join();
    require(!first_result && first_result.error().code == ErrorCode::limit && !second_result &&
                second_result.error().code == ErrorCode::limit,
            "definite exhausted group and individual preparation leave both contexts active");
    require(query_rows(db, "edits", "id, amount") == Rows{{Value{1}, Value{10}}, {Value{2}, Value{20}}},
            "no successor is visible after a definite allocation failure");
    success(first.commit());
    success(second.commit());
    require(query_rows(db, "edits", "id, amount") == Rows{{Value{1}, Value{11}}, {Value{2}, Value{21}}},
            "the original private contexts can retry after pre-arm failure");
}

/// Overlap and newly filled holes both decline the group without losing independent writers.
void overlapping_group_keys(const glifistore::test::ScratchDirectory& scratch, bool phantom = false) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    current_case = phantom ? "group range phantom fallback" : "group same-key fallback";
    const auto path = scratch.path() / (phantom ? "group-phantom.gsdb" : "group-conflict.gsdb");
    const auto db = take(Database::open(path, {.max_workers = 1, .enable_group_commit = true}));
    take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
    take(db.execute(phantom ? "INSERT INTO edits VALUES (1, 10), (3, 30)"
                            : "INSERT INTO edits VALUES (1, 10)"));
    auto first = take(db.begin_transaction());
    auto second = take(db.begin_transaction());
    take(first.execute(phantom ? "DELETE FROM edits WHERE id >= 3 AND id <= 4"
                               : "UPDATE edits SET amount = 11 WHERE id = 1"));
    take(second.execute(phantom ? "UPDATE edits SET amount = 11 WHERE id = 1"
                                : "UPDATE edits SET amount = 12 WHERE id = 1"));
    if (phantom) {
        take(db.execute("INSERT INTO edits VALUES (4, 40)"));
    }
    GroupRendezvous rendezvous(2);
    Result<void> first_result;
    Result<void> second_result;
    std::jthread leader([&] {
        group::Observer event{&rendezvous, GroupRendezvous::queued, GroupRendezvous::collect};
        group::ObserverScope scope(event);
        first_result = first.commit();
    });
    rendezvous.elected.acquire();
    std::jthread follower([&] {
        group::Observer event{&rendezvous, GroupRendezvous::queued, nullptr};
        group::ObserverScope scope(event);
        second_result = second.commit();
    });
    rendezvous.registered.wait();
    rendezvous.resume.release();
    leader.join();
    follower.join();
    if (phantom) {
        require(!first_result && first_result.error().code == ErrorCode::conflict,
                "the first member observes a newly filled range hole");
        success(std::move(second_result));
        require(query_rows(db, "edits", "id, amount") ==
                    Rows{{Value{1}, Value{11}}, {Value{3}, Value{30}}, {Value{4}, Value{40}}},
                "the rejected range leaves both original hits and phantom unchanged");
    } else {
        success(std::move(first_result));
        require(!second_result && second_result.error().code == ErrorCode::conflict,
                "the incompatible second member follows the ordinary predecessor conflict route");
        require(query_rows(db, "edits", "id, amount") == Rows{{Value{1}, Value{11}}},
                "only the first independent publication changes the overlapping row");
    }
}

} // namespace

/// Runs writer fault cuts or the explicit consolidation publication schedules.
int main(int argc, char** argv) {
    try {
        const glifistore::test::ScratchDirectory scratch;
        if (argc == 2 && std::string_view(argv[1]) == "--consolidation-interleaving") {
            run_consolidation_interleaving(scratch, false);
            run_consolidation_interleaving(scratch, true);
            run_paged_consolidation_interleaving(scratch, false);
            run_paged_consolidation_interleaving(scratch, true);
            run_retained_placement_fault(scratch);
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--group-commit") {
            private_replacement_inventory(scratch);
            cold_catalog_census(scratch);
            bounded_group_commit(scratch);
            automatic_group_registration(scratch);
            multi_table_group_commit(scratch);
            structural_group_commit(scratch);
            autocommit_erasure_group(scratch);
            overlapping_group_keys(scratch);
            overlapping_group_keys(scratch, true);
            group_prepare_allocation_failure(scratch);
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--durable-read-overlap") {
            run_private_preparation_overlap(scratch, false);
            run_private_preparation_overlap(scratch, true);
            row_version_writer_overlap(scratch);
            row_version_membership_and_tables(scratch);
            point_rebase_work_bound();
            for (const auto scenario :
                 std::array{ReadOverlapCase{"private-point-plan", true, false, false, false, true},
                            ReadOverlapCase{"tail-wal", true, false, true, false},
                            ReadOverlapCase{"predecessor-main", false, true, false, false},
                            ReadOverlapCase{"tail-poison", true, true, true, true},
                            ReadOverlapCase{"predecessor-poison", false, false, false, true}}) {
                run_durable_read_overlap(scratch, scenario);
            }
            return 0;
        }
        require(
            argc == 1,
            "expected no arguments, --consolidation-interleaving, --durable-read-overlap or --group-commit");
        buffered_row_partial_write();
        const auto stale = run_scenario(scratch, "stale-disjoint", true);
        const auto unchanged = run_scenario(scratch, "unchanged-generation", false);
        row_version_rebase_faults(scratch);
        delete_miss_commit(scratch);
        point_append_commit(scratch);
        structural_batch_fault(scratch);
        keyless_paged_append_commit(scratch);
        column_overlay_commit(scratch);
        std::cout << "concurrent writer returned-error recovery cases=" << stale + unchanged << '\n';
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
