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
#include <stop_token>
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

struct SnapshotIoCut {
    enum class Phase { census, stage, readback, sidecar, publication };
    Phase phase;
    const std::filesystem::path& source;
    const std::filesystem::path& source_wal;
    const std::filesystem::path& target_wal;
    bool fired = false;

    /// Reject one exact native pretransfer boundary without allocating inside the observer.
    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& cut = *static_cast<SnapshotIoCut*>(context);
        if (cut.fired || event.boundary != fault::Boundary::before) {
            return {};
        }
        const bool at_census = cut.phase == Phase::census && event.path == cut.source &&
                               event.operation == fault::Operation::read;
        const bool at_stage = cut.phase == Phase::stage && event.path != cut.source &&
                              event.path != cut.source_wal && event.path != cut.target_wal &&
                              event.operation == fault::Operation::write;
        const bool at_sidecar = cut.phase == Phase::sidecar && event.path == cut.target_wal &&
                                event.operation == fault::Operation::sync;
        const bool at_readback = cut.phase == Phase::readback && event.path != cut.source &&
                                 event.path != cut.source_wal && event.path != cut.target_wal &&
                                 event.operation == fault::Operation::read;
        const bool at_publication = cut.phase == Phase::publication && event.path != cut.target_wal &&
                                    event.path != cut.source && event.path != cut.source_wal &&
                                    event.operation == fault::Operation::sync_parent;
        if (at_census || at_stage || at_sidecar || at_readback || at_publication) {
            cut.fired = true;
            return {fault::Effect::fail_io};
        }
        return {};
    }
};

/// Failed validation or private transfer preserves source ownership and every prior acknowledged row.
void snapshot_transfer_faults(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    using Phase = SnapshotIoCut::Phase;
    current_case = "checked snapshot transfer";
    const Directory fixture(scratch.path() / "snapshot-io");
    const auto source = fixture.path / "source.gsdb";
    const auto source_wal = std::filesystem::path(source.string() + ".wal");
    const auto copy = fixture.path / "copy.gsdb";
    {
        auto seed = take(Database::open(source));
        initialize(seed);
    }
    {
        const auto db = take(Database::open(source));
        take(db.execute("UPDATE left_table SET amount = 11, label = 'new-left' WHERE id = 1"));
        for (const auto phase : {Phase::census, Phase::stage, Phase::readback, Phase::sidecar}) {
            const auto target = fixture.path / (phase == Phase::sidecar ? "log-cut.gsdb" : "stage-cut.gsdb");
            const auto wal = std::filesystem::path(target.string() + ".wal");
            SnapshotIoCut cut{phase, source, source_wal, wal};
            {
                fault::Observer observer{&cut, SnapshotIoCut::observe, true};
                const fault::ObserverScope scope(observer);
                const auto result = phase == Phase::census ? db.check_integrity() : db.backup_to(target);
                require(cut.fired && !result && result.error().code == ErrorCode::io,
                        "a checked source read or definite prepublication failure propagates I/O");
            }
            require(!std::filesystem::exists(target) &&
                        (!std::filesystem::exists(wal) || std::filesystem::file_size(wal) == 0),
                    "a failed copy cannot publish a main file or leave armed redo");
            success(db.check_integrity());
            require(read_state(db) == acknowledged_state(),
                    "each definite rejection preserves the live source");
        }
        const auto installed = fixture.path / "post-link.gsdb";
        const auto installed_wal = std::filesystem::path(installed.string() + ".wal");
        SnapshotIoCut published{Phase::publication, source, source_wal, installed_wal};
        {
            fault::Observer observer{&published, SnapshotIoCut::observe, true};
            const fault::ObserverScope scope(observer);
            const auto outcome = db.backup_to(installed);
            require(published.fired && !outcome && outcome.error().code == ErrorCode::indeterminate,
                    "the last parent sync can leave an installed copy without acknowledged publication");
        }
        success(db.check_integrity());
        require(std::filesystem::file_size(installed_wal) == 0 &&
                    reopen_state(installed) == acknowledged_state(),
                "an uncertain target must be reconciled in isolation at its own committed boundary");
        success(db.backup_to(copy));
        require(std::filesystem::exists(copy) && std::filesystem::file_size(copy.string() + ".wal") == 0,
                "successful publication owns an independent fresh sidecar");
        auto second = take(db.begin_transaction());
        prepare_second(second);
        success(second.commit());
        require(!db.backup_to(copy), "a later generation cannot overwrite a published backup");
        success(db.check_integrity());
        require(read_state(db) == merged_state(), "the original writer can advance after all rejected cuts");
        const auto snapshot = take(Database::open(copy));
        success(snapshot.check_integrity());
        require(read_state(snapshot) == acknowledged_state(),
                "the backup reopens at exactly its copied generation");
    }
    require(reopen_state(source) == merged_state() && reopen_state(copy) == acknowledged_state(),
            "independent reopen retains the successor and the earlier copied snapshot");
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

void check_consolidation_overlap(const glifistore::Database& database, fault::Operation operation);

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
        check_consolidation_overlap(db, fault::Operation::write);
        check_consolidation_overlap(db, fault::Operation::read);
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
    bool await_spill = false;
    std::filesystem::path log_path{};

    /// Pause at the first commit-plan read or the selected completed synchronization.
    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& pause = *static_cast<DurableTransportPause*>(context);
        if (event.operation == fault::Operation::write && event.boundary == fault::Boundary::before &&
            (event.path == pause.boundary_path ||
             (!pause.log_path.empty() && event.path == pause.log_path))) {
            pause.write_started = true;
        }
        if (pause.await_spill) {
            if (event.operation == fault::Operation::write && event.path.native().ends_with("/payload")) {
                pause.await_spill = false;
            }
            return {};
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

/// Retry only where the required locks are free. Contended calls must report busy immediately.
[[nodiscard]] glifistore::Result<bool> try_checkpoint_with_retry(const glifistore::Database& db,
                                                                 std::size_t minimum) {
    auto result = db.try_checkpoint_if_needed(minimum);
    for (std::size_t attempt = 1;
         attempt < 32 && !result && result.error().code == glifistore::ErrorCode::busy; ++attempt) {
        result = db.try_checkpoint_if_needed(minimum);
    }
    return result;
}

/// Separate writer contention during a private backup from gate contention during a cold read.
void conditional_checkpoint_contention(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    using std::chrono::seconds;
    current_case = "conditional checkpoint contention";
    const Directory fixture(scratch.path() / "checkpoint-contention");
    const auto source = fixture.path / "source.gsdb";
    const auto target = fixture.path / "copy.gsdb";
    {
        const auto seed = take(Database::open(source));
        take(seed.execute("CREATE TABLE cold_read (v BIGINT NOT NULL) STORAGE ROW"));
        take(seed.execute("INSERT INTO cold_read VALUES (7)"));
        take(seed.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
        take(seed.execute("INSERT INTO edits VALUES (1, 10)"));
        success(seed.checkpoint());
    }
    const auto db = take(Database::open(source, {.enable_deferred_checkpoint = true}));
    take(db.execute("UPDATE edits SET amount = 11 WHERE id = 1"));
    for (const bool reader : {true, false}) {
        DurableTransportPause pause{reader ? source : std::filesystem::path(target.string() + ".tmp"),
                                    fault::Effect::proceed};
        pause.planning_read = reader;
        std::optional<Result<QueryResult>> read;
        Result<void> copied;
        std::binary_semaphore done{0};
        std::optional<Result<bool>> high;
        std::optional<Result<bool>> low;
        std::jthread holder([&] {
            fault::Observer observer{&pause, DurableTransportPause::observe, reader};
            const fault::ObserverScope scope(observer);
            if (reader) {
                read.emplace(db.query("SELECT v FROM cold_read ORDER BY v"));
            } else {
                copied = db.backup_to(target);
            }
        });
        std::jthread probe;
        ResumeTransport release(pause.resume);
        require(pause.reached.try_acquire_for(seconds(10)), "the intended lock owner reaches its I/O cut");
        probe = std::jthread([&] {
            high.emplace(reader ? try_checkpoint_with_retry(db, kNoTarget)
                                : db.try_checkpoint_if_needed(kNoTarget));
            low.emplace(db.try_checkpoint_if_needed(1));
            done.release();
        });
        require(done.try_acquire_for(seconds(10)), "both admissions return while the owner is paused");
        release.release();
        probe.join();
        holder.join();
        require(low && !*low && low->error().code == ErrorCode::busy, "an occupied lock reports busy");
        if (reader) {
            require(high && *high && !**high && read && *read && (**read).rows.size() == 1 &&
                        (**read).rows.front().values == std::vector<Value>{Value{7}},
                    "a decline skips the occupied gate and the reader completes");
            require(take(try_checkpoint_with_retry(db, 1)), "gate contention preserved the pending record");
        } else {
            require(high && !*high && high->error().code == ErrorCode::busy,
                    "even a high threshold needs writer authority to observe debt");
            success(std::move(copied));
            require(!take(try_checkpoint_with_retry(db, 1)), "writer release permits an empty observation");
        }
    }
}

/// Readers may enter after durable home installation while only the conditional writer owns the WAL.
void conditional_checkpoint_handoff(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    using std::chrono::seconds;
    current_case = "conditional checkpoint WAL handoff";
    const Directory fixture(scratch.path() / "checkpoint-handoff");
    const auto source = fixture.path / "source.gsdb";
    const std::filesystem::path wal(source.string() + ".wal");
    constexpr std::string_view query = "SELECT amount FROM edits WHERE id = 1";
    const auto latest = [](const QueryResult& result) {
        return result.rows.size() == 1 && result.rows.front().values == std::vector<Value>{Value{12}};
    };

    struct RetirementPause {
        const std::filesystem::path& path;
        fault::Operation operation;
        std::binary_semaphore reached{0};
        std::binary_semaphore resume{0};
        bool fired = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& pause = *static_cast<RetirementPause*>(context);
            if (!pause.fired && event.boundary == fault::Boundary::before &&
                event.operation == pause.operation && event.path == pause.path) {
                pause.fired = true;
                pause.reached.release();
                pause.resume.acquire();
                return {fault::Effect::fail_io};
            }
            return {};
        }
    };

    {
        const auto db = take(
            Database::open(source, {.enable_deferred_checkpoint = true, .collect_commit_metrics = true}));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO edits VALUES (1, 10)"));
        success(db.checkpoint());
        take(db.execute("UPDATE edits SET amount = 11 WHERE id = 1"));
        take(db.execute("UPDATE edits SET amount = 12 WHERE id = 1"));
        const auto receipt = take(db.last_commit_metrics());
        require(receipt && receipt->prior_records == 1 && receipt->protocol == CommitProtocol::deferred_home,
                "two deferred records precede the conditional handoff");
        const auto extent = std::filesystem::file_size(wal);
        for (const auto operation : {fault::Operation::resize, fault::Operation::sync}) {
            RetirementPause pause{wal, operation};
            std::optional<Result<bool>> outcome;
            std::optional<Result<QueryResult>> read;
            std::binary_semaphore done{0};
            std::jthread writer([&] {
                fault::Observer observer{&pause, RetirementPause::observe};
                const fault::ObserverScope scope(observer);
                outcome.emplace(operation == fault::Operation::resize ? db.checkpoint_if_needed(2)
                                                                      : try_checkpoint_with_retry(db, 2));
            });
            std::jthread reader;
            ResumeTransport release(pause.resume);
            require(pause.reached.try_acquire_for(seconds(10)), "conditional settlement reaches the WAL cut");
            const auto competing = db.try_checkpoint_if_needed(1);
            require(!competing && competing.error().code == ErrorCode::busy, "retirement retains the writer");
            reader = std::jthread([&] {
                read.emplace(db.query(query));
                done.release();
            });
            require(done.try_acquire_for(seconds(10)), "reader completes before WAL retirement resumes");
            release.release();
            reader.join();
            writer.join();
            require(read && *read && latest(**read), "the reader observes the acknowledged generation");
            require(outcome && !*outcome && outcome->error().code == ErrorCode::io &&
                        std::filesystem::file_size(wal) ==
                            (operation == fault::Operation::resize ? extent : 0),
                    "the WAL error preserves the reached truncation state");
            require(!take(db.checkpoint_if_needed(3)), "a larger threshold skips the interrupted suffix");
        }
        require(take(db.checkpoint_if_needed(2)) && !take(db.checkpoint_if_needed(1)),
                "the full count survives both failures until the successful barrier");
        const auto after = take(db.last_commit_metrics());
        require(after && after->generation == receipt->generation && latest(take(db.query(query))),
                "retry preserves the logical generation and receipt");
    }
    const auto reopened = take(Database::open(source));
    require(latest(take(reopened.query(query))) && !take(reopened.checkpoint_if_needed(1)),
            "reopen exposes the latest row with settled WAL");
}

/// Hold an uncached directory read in each audit walk, before any backup settlement.
void audit_reader_handoff(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace paged = storage::paged;
    using std::chrono::seconds;
    current_case = "audit reader handoff";
    const Directory fixture(scratch.path() / "audit-reader-handoff");
    const auto source = fixture.path / "source.gsdb";
    const auto target = fixture.path / "target.gsdb";
    {
        const auto seed = take(Database::open(source));
        take(seed.execute("CREATE TABLE loan (id BIGINT PRIMARY KEY) STORAGE ROW"));
        take(seed.execute("INSERT INTO loan VALUES (77)"));
        success(seed.checkpoint());
    }
    const auto offset = [&] {
        const auto file = take(paged::File::open(source));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        return take(paged::page_offset(metadata.tables.at(0).table.row_directory.id));
    }();
    const auto db = take(Database::open(source));

    struct DirectoryPause {
        const std::filesystem::path& path;
        std::uint64_t offset;
        std::size_t remaining;
        std::binary_semaphore reached{0};
        std::binary_semaphore resume{0};

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& pause = *static_cast<DirectoryPause*>(context);
            if (event.operation == fault::Operation::read && event.boundary == fault::Boundary::before &&
                event.path == pause.path && event.offset == pause.offset && pause.remaining != 0 &&
                --pause.remaining == 0) {
                pause.reached.release();
                pause.resume.acquire();
                return {fault::Effect::fail_io};
            }
            return {};
        }
    };

    // The graph reaches the single directory leaf once, then SQL recovery visits it independently.
    for (const bool backup : {false, true}) {
        DirectoryPause pause{source, offset, backup ? 2U : 1U};
        Result<void> checked;
        std::optional<Result<QueryResult>> read;
        std::binary_semaphore done{0};
        std::jthread auditor([&] {
            fault::Observer observer{&pause, DirectoryPause::observe, true};
            const fault::ObserverScope scope(observer);
            checked = backup ? db.backup_to(target) : db.check_integrity();
        });
        std::jthread reader;
        ResumeTransport release(pause.resume);
        require(pause.reached.try_acquire_for(seconds(10)), "audit reaches the selected directory read");
        const auto competing = db.try_checkpoint_if_needed(1);
        require(!competing && competing.error().code == ErrorCode::busy, "audit retains the writer");
        reader = std::jthread([&] {
            read.emplace(db.query("SELECT id FROM loan"));
            done.release();
        });
        require(done.try_acquire_for(seconds(10)), "the committed row is readable during the private walk");
        release.release();
        reader.join();
        auditor.join();
        require(read && *read && (**read).rows.size() == 1 &&
                    (**read).rows.front().values.at(0) == Value{std::int64_t{77}},
                "the reader used its own checked buffers");
        require(!checked && checked.error().code == ErrorCode::io && !std::filesystem::exists(target) &&
                    !std::filesystem::exists(target.string() + ".wal") &&
                    !std::filesystem::exists(target.string() + ".tmp"),
                "the original walk error precedes all target activity");
    }
    success(db.check_integrity());
    take(db.execute("INSERT INTO loan VALUES (78)"));
    success(db.backup_to(target));
    const auto restored = take(take(Database::open(target)).query("SELECT id FROM loan ORDER BY id"));
    require(restored.rows.size() == 2 && restored.rows[0].values == std::vector<Value>{Value{77}} &&
                restored.rows[1].values == std::vector<Value>{Value{78}},
            "a fresh audit publishes the successor and permits verified backup");
}

/// Block a target barrier after settlement. Only a source reader can make progress here.
void backup_reader_handoff(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    using std::chrono::seconds;
    current_case = "backup reader handoff";
    const Directory fixture(scratch.path() / "backup-reader-handoff");
    const auto source = fixture.path / "source.gsdb";
    const auto target = fixture.path / "target.gsdb";
    const auto db = take(Database::open(source));
    take(db.execute("CREATE TABLE loan (id BIGINT PRIMARY KEY)"));
    take(db.execute("INSERT INTO loan VALUES (77)"));

    struct NoTransfers {
        std::size_t events{};

        static fault::Decision observe(void* context, const fault::Event&) noexcept {
            ++static_cast<NoTransfers*>(context)->events;
            return {fault::Effect::fail_io};
        }
    };

    NoTransfers work;
    {
        fault::Observer observer{&work, NoTransfers::observe, true};
        const fault::ObserverScope scope(observer);
        require(!take(db.checkpoint_if_needed(kNoTarget)) && work.events == 0,
                "a declined checkpoint never reaches either physical file");
    }

    DurableTransportPause pause{std::filesystem::path(target.string() + ".tmp"), fault::Effect::fail_io};
    Result<void> copied;
    std::binary_semaphore done{0};
    std::optional<Result<QueryResult>> read;
    std::jthread copier([&] {
        fault::Observer observer{&pause, DurableTransportPause::observe};
        const fault::ObserverScope scope(observer);
        copied = db.backup_to(target);
    });
    std::jthread reader;
    ResumeTransport release(pause.resume);
    require(pause.reached.try_acquire_for(seconds(10)), "a private target reaches its first barrier");
    reader = std::jthread([&] {
        read.emplace(db.query("SELECT id FROM loan"));
        done.release();
    });
    require(done.try_acquire_for(seconds(10)), "a reader finishes during destination synchronization");
    release.release();
    reader.join();
    copier.join();
    require(read && *read && (**read).rows.size() == 1 &&
                (**read).rows.front().values.at(0) == Value{std::int64_t{77}},
            "the read used the acknowledged source");
    require(!copied && copied.error().code == ErrorCode::io && !std::filesystem::exists(target),
            "a rejected private barrier leaves the destination vacant");
    take(db.execute("INSERT INTO loan VALUES (78)"));
    success(db.backup_to(target));
    const auto restored = take(take(Database::open(target)).query("SELECT id FROM loan ORDER BY id"));
    require(restored.rows.size() == 2 && restored.rows[0].values == std::vector<Value>{Value{77}} &&
                restored.rows[1].values == std::vector<Value>{Value{78}},
            "a fresh retry sees the next complete publication");
}

/// Reject the first private stage write or encoding read after both old-root readers complete.
void check_consolidation_overlap(const glifistore::Database& database, fault::Operation operation) {
    using namespace glifistore;
    using std::chrono::seconds;

    struct Pause {
        fault::Operation operation;
        std::binary_semaphore reached{0};
        std::binary_semaphore resume{0};
        bool fired = false;

        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& pause = *static_cast<Pause*>(context);
            if (!pause.fired && event.operation == pause.operation &&
                event.boundary == fault::Boundary::before && event.path.native().ends_with("/payload")) {
                pause.fired = true;
                pause.reached.release();
                pause.resume.acquire();
                return {fault::Effect::fail_io};
            }
            return {};
        }
    };

    Pause pause{operation};
    auto pinned = take(database.begin_transaction());
    std::exception_ptr writer_failure;
    std::exception_ptr reader_failure;
    std::binary_semaphore done{0};
    std::jthread writer([&] {
        try {
            fault::Observer observer{&pause, Pause::observe, true};
            const fault::ObserverScope scope(observer);
            const auto outcome = database.consolidate();
            require(!outcome && outcome.error().code == ErrorCode::io,
                    "the opt-in route reports a failed private transfer before publication");
        } catch (...) {
            writer_failure = std::current_exception();
        }
    });
    std::jthread reader;
    ResumeTransport release(pause.resume);
    const bool reached = pause.reached.try_acquire_for(seconds(10));
    if (reached) {
        reader = std::jthread([&] {
            try {
                constexpr auto point = "SELECT v FROM a_column WHERE id=769";
                const auto visible = [&](auto& owner) {
                    const auto result = take(owner.query(point));
                    return result.rows.size() == 1 && result.rows.front().values.size() == 1 &&
                           result.rows.front().values.front() == Value{std::int64_t{-769}};
                };
                require(visible(database) && visible(pinned),
                        "fresh and retained readers see the published tail");
            } catch (...) {
                reader_failure = std::current_exception();
            }
            done.release();
        });
    }
    const bool overlapped = reached && done.try_acquire_for(seconds(10));
    release.release();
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
    require(overlapped && pause.fired, "both readers finish before private consolidation resumes");
}

/// Invalid queue geometry must fail before creating either durable owner.
void read_admission_limits(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    current_case = "durable reader capacity limits";
    const Directory fixture(scratch.path() / "read-capacity");
    const auto path = fixture.path / "database.gsdb";
    const auto invalid = Database::open(path, {.max_waiting_readers = 65'537});
    require(!invalid && invalid.error().code == ErrorCode::invalid_argument &&
                std::filesystem::is_empty(fixture.path),
            "an excessive waiting capacity rejects before creating main or WAL files");
    const auto db = take(Database::open(path, {.max_workers = 1, .max_waiting_readers = 65'536}));
    take(db.execute("CREATE TABLE capacity_check (id BIGINT)"));
    require(take(db.query("SELECT id FROM capacity_check")).rows.empty(),
            "the maximum waiting allowance admits an ordinary uncontended read");
}

/// A released secondary lane serves queued readers in order while the first lane is still blocked.
void saturated_read_handoff(const glifistore::test::ScratchDirectory& scratch, bool allow_waiting) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    using std::chrono::seconds;
    current_case = allow_waiting ? "saturated reader handoff" : "immediate reader admission";
    const Directory fixture(scratch.path() / (allow_waiting ? "read-handoff" : "no-read-queue"));
    const auto path = fixture.path / "database.gsdb";
    const DatabaseOptions options{.max_workers = 2, .max_waiting_readers = allow_waiting ? 2U : 0U};
    constexpr std::array names{"blocked_read", "leaving_read", "rejected_read", "retained_read",
                               "reused_read"};
    {
        const auto seed = take(Database::open(path));
        for (const auto* name : names) {
            take(seed.execute("CREATE TABLE " + std::string(name) + " (v BIGINT NOT NULL) STORAGE ROW"));
            take(seed.execute("INSERT INTO " + std::string(name) + " VALUES (7)"));
        }
    }
    const auto db = take(Database::open(path, options));
    auto pinned = take(db.begin_transaction());
    take(db.execute("INSERT INTO retained_read VALUES (8)"));
    std::array<DurableTransportPause, 5> stops{{{path, fault::Effect::proceed},
                                                {path, fault::Effect::proceed},
                                                {path, fault::Effect::fail_io},
                                                {path, fault::Effect::proceed},
                                                {path, fault::Effect::proceed}}};
    std::binary_semaphore queued{0};
    std::binary_semaphore finished{0};
    std::exception_ptr overflow_failure;
    std::array<std::exception_ptr, 5> failures{};
    std::array<std::jthread, 5> threads;
    std::jthread overflow;
    // Unwind every stop before joining any reader, even if an excess caller queues by mistake.
    std::array<ResumeTransport, 5> release{ResumeTransport{stops[0].resume}, ResumeTransport{stops[1].resume},
                                           ResumeTransport{stops[2].resume}, ResumeTransport{stops[3].resume},
                                           ResumeTransport{stops[4].resume}};
    const auto start = [&](std::size_t index) {
        stops[index].planning_read = true;
        threads[index] = std::jthread([&, index] {
            try {
                group::Observer event{
                    &queued,
                    [](void* context) noexcept { static_cast<std::binary_semaphore*>(context)->release(); },
                    nullptr};
                const group::ObserverScope queue_scope(event);
                fault::Observer io{&stops[index], DurableTransportPause::observe, true};
                const fault::ObserverScope scope(io);
                const auto sql = "SELECT v FROM " + std::string(names[index]) + " ORDER BY v";
                const auto result = index == 3 ? pinned.query(sql) : db.query(sql);
                if (index == 2) {
                    require(!result && result.error().code == ErrorCode::io,
                            "the first waiting reader returns the injected read failure");
                } else {
                    require(result && result->rows.size() == 1 &&
                                result->rows.front().values == std::vector<Value>{Value{7}},
                            "each admitted reader sees its exact published or retained generation");
                }
            } catch (...) {
                failures[index] = std::current_exception();
            }
        });
    };
    start(0);
    require(stops[0].reached.try_acquire_for(seconds(10)), "the first lane is held");
    start(1);
    require(stops[1].reached.try_acquire_for(seconds(10)), "the second lane is held");
    if (allow_waiting) {
        start(2);
        require(queued.try_acquire_for(seconds(10)), "the first waiting reader is linked");
        start(3);
        require(queued.try_acquire_for(seconds(10)), "the retained reader queues second");
    }
    overflow = std::jthread([&] {
        try {
            bool linked = false;
            group::Observer event{
                &linked, [](void* context) noexcept { *static_cast<bool*>(context) = true; }, nullptr};
            const group::ObserverScope queue_scope(event);
            const auto result = db.query("SELECT v FROM retained_read ORDER BY v");
            require(!linked && !result && result.error().code == ErrorCode::busy,
                    "an excess reader rejects without ever entering the blocked queue");
        } catch (...) {
            overflow_failure = std::current_exception();
        }
        finished.release();
    });
    require(finished.try_acquire_for(seconds(10)), "saturation rejects before either occupied lane returns");
    overflow.join();
    if (overflow_failure) {
        std::rethrow_exception(overflow_failure);
    }
    release[1].release();
    if (allow_waiting) {
        require(stops[2].reached.try_acquire_for(seconds(10)), "the oldest waiter takes the second lane");
        // The first assignment has removed one node, although both lanes are occupied again.
        start(4);
        require(queued.try_acquire_for(seconds(10)), "direct assignment returns one waiting credit");
        release[2].release();
        require(stops[3].reached.try_acquire_for(seconds(10)),
                "rejection passes the second lane to its older successor");
        release[3].release();
        require(stops[4].reached.try_acquire_for(seconds(10)),
                "the newly admitted waiter follows the retained reader");
        release[4].release();
        threads[4].join();
    }
    release[0].release();
    for (auto& thread : threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    for (const auto& failure : failures) {
        if (failure) {
            std::rethrow_exception(failure);
        }
    }
    require(take(db.query("SELECT v FROM retained_read ORDER BY v")).rows.size() == 2,
            "a free lane admits the latest generation after saturation");
}

/// A fault-only reader stop outside the queue mutex and file gate.
struct SelectPause {
    std::binary_semaphore reached{0};
    std::binary_semaphore resume{0};

    static void pause(void* context) noexcept {
        auto& gate = *static_cast<SelectPause*>(context);
        gate.reached.release();
        gate.resume.acquire();
    }
};

/// A checked request can give back its lane before a long exclusive integrity walk finishes.
void initial_gate_withdrawal(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    using std::chrono::seconds;
    current_case = "durable SELECT initial gate withdrawal";
    const Directory fixture(scratch.path() / "select-gate-withdrawal");
    const auto path = fixture.path / "database.gsdb";
    {
        const auto seed = take(Database::open(path));
        take(seed.execute("CREATE TABLE gate_data (v BIGINT NOT NULL) STORAGE ROW"));
        take(seed.execute("INSERT INTO gate_data VALUES (42)"));
        success(seed.checkpoint());
    }
    // The creation descriptor retains its private stage spelling. Observe a fresh named owner.
    const auto db = take(Database::open(path, {.max_workers = 1, .max_waiting_readers = 0}));
    constexpr auto sql = "SELECT v FROM gate_data";
    const auto prepared = take(db.prepare(sql));
    DurableTransportPause pause{path, fault::Effect::proceed};
    pause.planning_read = true;
    Result<void> checked;
    std::binary_semaphore contended{0};
    std::binary_semaphore finished{0};
    std::optional<Result<QueryResult>> read;
    std::stop_source stop;
    std::jthread audit([&] {
        fault::Observer observer{&pause, DurableTransportPause::observe, true};
        const fault::ObserverScope scope(observer);
        checked = db.check_integrity();
    });
    std::jthread reader;
    // On any thrown assertion release the exclusive owner before joining either borrower.
    ResumeTransport release(pause.resume);
    require(pause.reached.try_acquire_for(seconds(10)), "integrity owns the file gate before lane admission");
    const auto probe = [&](bool timed) {
        reader = std::jthread([&, timed] {
            group::Observer event{.context = &contended,
                                  .queued = nullptr,
                                  .collect = nullptr,
                                  .gate_wait = [](void* context) noexcept {
                                      static_cast<std::binary_semaphore*>(context)->release();
                                  }};
            const group::ObserverScope scope(event);
            if (timed) {
                read.emplace(db.query_with_admission(
                    prepared,
                    {.deadline = std::chrono::steady_clock::now() + seconds(1), .check_execution = true}));
            } else {
                read.emplace(
                    db.query_with_admission(sql, {.stop = stop.get_token(), .check_execution = true}));
            }
            finished.release();
        });
        require(contended.try_acquire_for(seconds(10)), "the reserved lane misses its first shared probe");
        if (!timed) {
            stop.request_stop();
        }
        require(finished.try_acquire_for(seconds(10)),
                "the reader withdraws while the file remains exclusive");
        reader.join();
        require(read && !*read && read->error().code == (timed ? ErrorCode::timed_out : ErrorCode::cancelled),
                "the first-gate wait preserves the exact withdrawal category");
    };
    probe(false);
    probe(true);
    release.release();
    audit.join();
    success(checked);
    const auto answer = take(db.query_with_admission(prepared, {.check_execution = true}));
    require(answer.rows.size() == 1 && answer.rows.front().values == std::vector<Value>{Value{42}},
            "both early exits restored the sole grant and the committed owner");
}

/// Withdraw interior and tail borrowers, refill every credit and pass a stopped grant on in FIFO order.
void queued_select_withdrawal(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    using std::chrono::seconds;
    current_case = "durable SELECT queue withdrawal";
    const Directory fixture(scratch.path() / "select-withdrawal");
    const auto db =
        take(Database::open(fixture.path / "database.gsdb", {.max_workers = 1, .max_waiting_readers = 3}));
    take(db.execute("CREATE TABLE pull_read (v BIGINT NOT NULL) STORAGE ROW"));
    take(db.execute("INSERT INTO pull_read VALUES (7)"));
    static constexpr std::string_view sql = "SELECT v FROM pull_read ORDER BY v";

    struct Borrower {
        std::binary_semaphore linked{0};
        std::binary_semaphore finished{0};
        SelectPause grant;
        std::stop_source stop;
        std::optional<Result<QueryResult>> result;
        bool released = false;
    };

    std::array<Borrower, 7> calls;
    std::array<std::jthread, 7> readers;

    // Release every grant and request every withdrawal before the first join during exception unwind.
    struct Unwind {
        std::array<Borrower, 7>& calls;

        ~Unwind() {
            for (auto& call : calls) {
                call.stop.request_stop();
                if (!call.released) {
                    call.grant.resume.release();
                }
            }
        }
    } unwind{calls};

    const auto start = [&](std::size_t index) {
        readers[index] = std::jthread([&, index] {
            auto& call = calls[index];
            group::Observer event{
                &call, [](void* context) noexcept { static_cast<Borrower*>(context)->linked.release(); },
                nullptr,
                [](void* context) noexcept { SelectPause::pause(&static_cast<Borrower*>(context)->grant); }};
            const group::ObserverScope scope(event);
            const auto deadline = std::chrono::steady_clock::now() + seconds(index == 5 ? 1 : 60);
            ReadAdmission admission{.deadline = deadline, .stop = call.stop.get_token()};
            if (index == 4) {
                admission.deadline = std::chrono::steady_clock::time_point::max();
            }
            if (index == 5) {
                admission.stop = {};
            }
            call.result.emplace(db.query_with_admission(sql, admission));
            call.finished.release();
        });
        if (index != 0) {
            require(calls[index].linked.try_acquire_for(seconds(10)), "a waiting credit is assigned");
        }
    };
    const auto granted = [&](std::size_t index) {
        require(calls[index].grant.reached.try_acquire_for(seconds(10)),
                "the oldest live reader gets the lane");
    };
    const auto finish = [&](std::size_t index, std::optional<ErrorCode> expected) {
        auto& call = calls[index];
        require(call.finished.try_acquire_for(seconds(10)), "the selected reader returns independently");
        readers[index].join();
        require(call.result.has_value(), "the selected reader produced a result");
        const auto& result = *call.result;
        if (expected) {
            require(!result && result.error().code == *expected, "withdrawal reports the exact reason");
        } else {
            require(result && result->rows.size() == 1 &&
                        result->rows.front().values == std::vector<Value>{Value{7}},
                    "the surviving reader receives the committed row");
        }
    };
    const auto resume = [&](std::size_t index) {
        calls[index].released = true;
        calls[index].grant.resume.release();
    };
    start(0);
    granted(0);
    start(1);
    start(2);
    start(3);
    calls[2].stop.request_stop();
    finish(2, ErrorCode::cancelled);
    start(4);
    calls[4].stop.request_stop();
    finish(4, ErrorCode::cancelled);
    start(5);
    finish(5, ErrorCode::timed_out);
    start(6);
    resume(0);
    finish(0, std::nullopt);
    granted(1);
    calls[1].stop.request_stop();
    resume(1);
    finish(1, ErrorCode::cancelled);
    for (const std::size_t next : {3U, 6U}) {
        granted(next);
        resume(next);
        finish(next, std::nullopt);
    }
}

/// A queued caller rechecks health before selecting its fresh or retained root.
void queued_select_publication(const glifistore::test::ScratchDirectory& scratch, bool reject) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    using std::chrono::seconds;
    current_case = reject ? "poison at lane grant" : "durable SELECT generation at lane grant";
    const Directory fixture(scratch.path() / (reject ? "select-poison" : "select-grant"));
    const auto path = fixture.path / "database.gsdb";
    const auto db = take(Database::open(path, {.max_workers = 1, .max_waiting_readers = 4}));
    take(db.execute("CREATE TABLE sample_data (id BIGINT PRIMARY KEY NOT NULL, v BIGINT NOT NULL)"));
    take(db.execute("CREATE TABLE keys_data (id BIGINT PRIMARY KEY NOT NULL)"));
    take(db.execute("INSERT INTO sample_data VALUES (1, 7)"));
    take(db.execute("INSERT INTO keys_data VALUES (1)"));
    auto writer = take(db.begin_transaction());
    require(take(writer.execute("UPDATE sample_data SET v = 8 WHERE id = 1")).affected_rows == 1,
            "stage the complete successor before occupying the lane");
    static constexpr std::string_view point = "SELECT v FROM sample_data WHERE id = 1";
    static constexpr std::string_view joined =
        "SELECT s.v FROM sample_data s JOIN keys_data k ON s.id = k.id";

    SelectPause grant;
    std::binary_semaphore linked{0};
    std::binary_semaphore finished{0};
    const auto signal = [](void* context) noexcept {
        static_cast<std::binary_semaphore*>(context)->release();
    };
    const auto verify = [&](const Result<QueryResult>& result, std::int64_t expected) {
        if (reject) {
            require(!result && result.error().code == ErrorCode::indeterminate,
                    "the armed failure rejects even a caller holding a prior snapshot");
        } else {
            require(result && result->rows.size() == 1 &&
                        result->rows.front().values == std::vector<Value>{Value{expected}},
                    "queued scalar and relational readers bind to the admitted or retained owner");
        }
    };
    DurableTransportPause poison{std::filesystem::path(path.string() + ".wal"), fault::Effect::fail_io};
    // Fail immediately after synchronizing the complete record, still before any reader resumes.
    poison.resume.release();
    std::array<std::exception_ptr, 5> failures{};
    Result<void> committed;
    std::array<std::jthread, 5> readers;
    std::jthread publisher;
    ResumeTransport release{grant.resume};
    readers.front() = std::jthread([&] {
        try {
            auto owner = take(db.begin_transaction());
            group::Observer event{&grant, nullptr, nullptr, SelectPause::pause};
            const group::ObserverScope scope(event);
            verify(owner.query(point), 7);
        } catch (...) {
            failures.front() = std::current_exception();
        }
    });
    require(grant.reached.try_acquire_for(seconds(10)),
            "one caller reserves the only lane before file access");
    for (std::size_t index = 1; index < readers.size(); ++index) {
        readers[index] = std::jthread([&, index] {
            try {
                group::Observer event{&linked, signal, nullptr};
                const group::ObserverScope scope(event);
                const auto result = [&]() -> Result<QueryResult> {
                    if (index == 3) {
                        auto pinned = take(db.begin_transaction());
                        return pinned.query(point);
                    }
                    if (index == 4) {
                        return db.execute(point);
                    }
                    return db.query(index == 1 ? point : joined);
                }();
                verify(result, index == 3 ? 7 : 8);
            } catch (...) {
                failures[index] = std::current_exception();
            }
        });
        require(linked.try_acquire_for(seconds(10)), "the next SELECT is already queued before publication");
    }
    publisher = std::jthread([&, owner = std::move(writer)]() mutable {
        if (reject) {
            fault::Observer observer{&poison, DurableTransportPause::observe};
            const fault::ObserverScope scope(observer);
            committed = owner.commit();
        } else {
            committed = owner.commit();
        }
        finished.release();
    });
    require(finished.try_acquire_for(seconds(10)), "reserved and queued readers leave the file gate free");
    publisher.join();
    if (reject) {
        require(poison.fired && !committed && committed.error().code == ErrorCode::indeterminate,
                "publication poisons the owner while every waiter is linked");
    } else {
        success(std::move(committed));
    }
    release.release();
    for (auto& reader : readers) {
        reader.join();
    }
    for (const auto& failure : failures) {
        if (failure) {
            std::rethrow_exception(failure);
        }
    }
}

/// A writer completes while an older scan still owns its private sort state and result lane.
void detached_select_publication(const glifistore::test::ScratchDirectory& scratch, bool excess,
                                 bool withdraw = false) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    using std::chrono::seconds;
    current_case = excess ? "postscan parameter failure" : "postscan order and publication";
    const Directory fixture(scratch.path() / (excess ? "detached-failure" : "detached-order"));
    const auto db =
        take(Database::open(fixture.path / "database.gsdb", {.max_workers = 1, .max_waiting_readers = 0}));
    take(db.execute("CREATE TABLE scans (id BIGINT PRIMARY KEY NOT NULL, v BIGINT NOT NULL) STORAGE ROW"));
    take(db.execute("INSERT INTO scans VALUES (1, 7), (2, 3), (3, 5)"));
    auto writer = take(db.begin_transaction());
    take(writer.execute("UPDATE scans SET v = 2 WHERE id = 1"));
    std::stop_source delivery;
    static constexpr std::string_view sql = "SELECT v FROM scans ORDER BY v";
    SelectPause detached;
    std::binary_semaphore completed{0};
    std::optional<Result<QueryResult>> read;
    Result<void> committed;
    std::jthread reader([&] {
        group::Observer event{&detached, nullptr, nullptr, nullptr, SelectPause::pause};
        const group::ObserverScope scope(event);
        const std::array parameters{Value{1}};
        const ReadAdmission admission{.stop = delivery.get_token(), .check_execution = true};
        if (excess) {
            read.emplace(db.query_with_admission(sql, admission, parameters));
        } else if (withdraw) {
            read.emplace(db.query_with_admission(sql, admission));
        } else {
            read.emplace(db.query(sql));
        }
    });
    std::jthread publisher;
    ResumeTransport release{detached.resume};
    require(detached.reached.try_acquire_for(seconds(10)), "the scalar scan has finished its file accesses");
    const auto busy = db.query(sql);
    require(!busy && busy.error().code == ErrorCode::busy, "the detached result still owns its lane");
    publisher = std::jthread([&, owner = std::move(writer)]() mutable {
        committed = owner.commit();
        completed.release();
    });
    require(completed.try_acquire_for(seconds(10)), "publication completes before the old reader sorts");
    publisher.join();
    success(std::move(committed));
    delivery.request_stop();
    release.release();
    reader.join();
    require(read.has_value(), "the detached statement returns an outcome");
    if (withdraw) {
        require(!*read && read->error().code == ErrorCode::cancelled,
                "withdrawal discards the detached result and releases the sole lane");
    } else if (excess) {
        require(!*read && read->error().message == "SQL parameter count mismatch",
                "publication preserves the postscan parameter diagnostic");
    } else {
        const auto result = take(std::move(*read));
        require(result.rows.size() == 3 && result.rows[0].values == std::vector<Value>{Value{3}} &&
                    result.rows[1].values == std::vector<Value>{Value{5}} &&
                    result.rows[2].values == std::vector<Value>{Value{7}},
                "the private sort sees the complete original input");
    }
    const auto fresh = take(db.query(sql));
    require(fresh.rows.size() == 3 && fresh.rows[0].values == std::vector<Value>{Value{2}} &&
                fresh.rows[1].values == std::vector<Value>{Value{3}} &&
                fresh.rows[2].values == std::vector<Value>{Value{5}},
            "the returned lane reads the sorted successor after either outcome");
}

/// Visit a durable scan boundary once, then count physical read attempts only on the resuming thread.
struct ScanPause {
    SelectPause gate;
    bool resumed = false;
    std::size_t subsequent_reads = 0;
    std::size_t empty_previews_before_pause = 0;
    std::size_t ranked_before_pause = 0;
    std::size_t paged_ranks_before_pause = 0;
    std::size_t decisions_before_pause = 0;

    static void compared(void* context) noexcept {
        auto& pause = *static_cast<ScanPause*>(context);
        if (!pause.resumed) {
            ++pause.decisions_before_pause;
        }
    }

    static void ranked(void* context, bool paged) noexcept {
        auto& pause = *static_cast<ScanPause*>(context);
        if (!pause.resumed) {
            ++pause.ranked_before_pause;
            if (paged) {
                ++pause.paged_ranks_before_pause;
            }
        }
    }

    static void preview(void* context, std::size_t retained) noexcept {
        auto& pause = *static_cast<ScanPause*>(context);
        if (!pause.resumed && retained == 0) {
            ++pause.empty_previews_before_pause;
        }
    }

    static void stop(void* context) noexcept {
        auto& pause = *static_cast<ScanPause*>(context);
        if (!pause.resumed) {
            SelectPause::pause(&pause.gate);
            pause.resumed = true;
        }
    }

    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& pause = *static_cast<ScanPause*>(context);
        if (pause.resumed && event.operation == fault::Operation::read &&
            event.boundary == fault::Boundary::before) {
            ++pause.subsequent_reads;
        }
        return {};
    }
};

/// Close the construction owner so a ranked read has to inspect the checked source.
void seed_suspended_scan(const glifistore::Database& db, std::int64_t rows) {
    using namespace glifistore;
    constexpr std::int64_t batch = 520;
    require(rows > 0 && rows % batch == 0, "the source contains complete batches");
    auto seed = take(db.begin_transaction());
    take(seed.execute(
        "CREATE TABLE measures (id BIGINT PRIMARY KEY NOT NULL, v BIGINT NOT NULL) STORAGE ROW"));
    for (std::int64_t base = 0; base < rows; base += batch) {
        std::string sql = "INSERT INTO measures VALUES ";
        for (std::int64_t delta = 1; delta <= batch; ++delta) {
            if (delta > 1) {
                sql += ',';
            }
            sql += '(' + std::to_string(base + delta) + ",1)";
        }
        require(take(seed.execute(sql)).affected_rows == static_cast<std::uint64_t>(batch),
                "seed the complete increasing primary key interval");
    }
    success(seed.commit());
}

enum class GrantWitness { unchecked, disjoint, pruned, resident_ranks, paged_ranks, group_prefix, rank_sort };

/// Publish a change during a cooperative read, or poison the owner before resumption.
void suspended_scan_publication(const glifistore::test::ScratchDirectory& scratch, bool reject,
                                std::string_view statement = "SELECT SUM(v), COUNT(*) FROM measures",
                                std::int64_t rows = 8'320, bool check_execution = false,
                                GrantWitness witness = GrantWitness::unchecked) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    using std::chrono::seconds;
    current_case = reject ? "poison at scan resumption" : "durable publication during scan";
    const Directory fixture(scratch.path() / (reject ? "suspended-poison" : "suspended-scan"));
    const auto path = fixture.path / "database.gsdb";
    const DatabaseOptions options{.max_workers = 1,
                                  .max_waiting_readers = 0,
                                  .enable_join_window_pruning = witness == GrantWitness::pruned};
    {
        const auto seed = take(Database::open(path, options));
        seed_suspended_scan(seed, rows);
        if (witness == GrantWitness::group_prefix) {
            const auto plain = seed.query(statement);
            require(!plain && plain.error().code == ErrorCode::invalid_argument &&
                        plain.error().message == "invalid BIGINT division",
                    "the undisturbed predicate fails immediately after the complete group prefix");
        }
    }
    const auto db = take(Database::open(path, options));
    auto writer = take(db.begin_transaction());
    require(take(writer.execute("UPDATE measures SET v = 5 WHERE id = ?", rows)).affected_rows == 1,
            "stage the final key before reserving the only lane");
    std::stop_source withdrawal;
    ScanPause pause;
    DurableTransportPause poison{std::filesystem::path(path.string() + ".wal"), fault::Effect::fail_io};
    poison.resume.release();
    std::binary_semaphore completed{0};
    std::optional<Result<QueryResult>> read;
    Result<void> committed;
    std::jthread reader([&] {
        group::Observer event{&pause,
                              nullptr,
                              nullptr,
                              nullptr,
                              nullptr,
                              ScanPause::stop,
                              ScanPause::preview,
                              nullptr,
                              ScanPause::ranked,
                              ScanPause::compared};
        const group::ObserverScope scope(event);
        fault::Observer io{&pause, ScanPause::observe, true};
        const fault::ObserverScope transport(io);
        read.emplace(db.query_with_admission(
            statement, {.stop = withdrawal.get_token(), .check_execution = check_execution}));
    });
    std::jthread publisher;
    ResumeTransport release{pause.gate.resume};
    require(pause.gate.reached.try_acquire_for(seconds(10)),
            "the first complete scan quantum yields the gate");
    publisher = std::jthread([&, owner = std::move(writer)]() mutable {
        if (reject) {
            fault::Observer observer{&poison, DurableTransportPause::observe};
            const fault::ObserverScope scope(observer);
            committed = owner.commit();
        } else {
            committed = owner.commit();
        }
        completed.release();
    });
    require(completed.try_acquire_for(seconds(10)), "publication completes before the final scan rows");
    publisher.join();
    // Keep an independent registration on the successor. Admission must inspect the oldest live
    // generation, then follow that floor across the maintenance-only publication below.
    std::optional<Transaction> successor;
    if (!reject) {
        successor.emplace(take(db.begin_transaction()));
    }
    const auto excess = db.query(statement);
    require(!excess && excess.error().code == (reject ? ErrorCode::indeterminate : ErrorCode::busy),
            "owner health precedes saturation while the suspended scan holds the only lane");
    const auto blocked = [&](ErrorCode expected) {
        Trace native;
        fault::Observer observer{&native, Trace::observe, true};
        const fault::ObserverScope scope(observer);
        const auto reclaim = db.reclaim_pages();
        const auto sparse = db.release_unreachable_space();
        require(!reclaim && reclaim.error().code == expected && !sparse && sparse.error().code == expected &&
                    native.count == 0,
                "owner health and the pinned root reject both maintenance routes before any native I/O");
    };
    blocked(reject ? ErrorCode::indeterminate : ErrorCode::busy);
    withdrawal.request_stop();
    release.release();
    reader.join();
    require(read.has_value() && pause.resumed, "the admitted statement resumes exactly once");
    if (witness == GrantWitness::disjoint || witness == GrantWitness::pruned) {
        require(pause.empty_previews_before_pause == 1,
                "the first grant follows an admitted preview with no retained candidates");
    }
    if (witness == GrantWitness::group_prefix) {
        require(pause.ranked_before_pause == 0 && pause.decisions_before_pause == 0,
                "group membership yields before any window ordering or assignment");
    }
    constexpr std::size_t prefix = 8'192 - 4'160;
    if (witness == GrantWitness::rank_sort) {
        require(pause.decisions_before_pause == prefix && pause.ranked_before_pause == 0,
                "the writer enters after complete window comparisons before the first rank store");
    }
    if (witness == GrantWitness::resident_ranks || witness == GrantWitness::paged_ranks) {
        require(pause.decisions_before_pause == 0 && pause.ranked_before_pause == prefix &&
                    pause.paged_ranks_before_pause == (witness == GrantWitness::paged_ranks ? prefix : 0),
                "one whole ordinal per step completes the staging quantum on the reached rank owner");
    }
    if (reject) {
        require(poison.fired && !committed && committed.error().code == ErrorCode::indeterminate && !*read &&
                    read->error().code == ErrorCode::indeterminate && pause.subsequent_reads == 0,
                "an armed failure stops the suspended scan before any subsequent native read");
        return;
    }
    success(std::move(committed));
    if (check_execution) {
        require(!*read && read->error().code == ErrorCode::cancelled && pause.subsequent_reads == 0,
                "the first completed grant rejects before further I/O or speculative replay");
        successor.reset();
        require(take(db.reclaim_pages()) != 0, "withdrawal releases the retained epoch");
        require(query_rows(db, "measures", "SUM(v), COUNT(*)") == Rows{{Value{rows + 4}, Value{rows}}},
                "the returned lane sees the complete new publication");
        return;
    }
    const auto prior = take(std::move(*read));
    require(prior.rows.size() == 1 &&
                prior.rows.front().values == std::vector<Value>{Value{rows}, Value{rows}},
            "the resumed scan visits its original tail exactly once");
    require(take(db.reclaim_pages()) != 0,
            "only the current snapshot remains and permits the first reserve publication");
    blocked(ErrorCode::busy);
    const Rows expected{{Value{rows + 4}, Value{rows}}};
    require(successor && query_rows(*successor, "measures", "SUM(v), COUNT(*)") == expected,
            "the former current root remains exact after maintenance makes it historical");
    successor.reset();
    take(db.reclaim_pages());
    success(db.check_integrity());
    require(query_rows(db, "measures", "SUM(v), COUNT(*)") == expected,
            "a fresh scan through the reclaimed generation includes the published last-row edit");
}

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

struct DirectPlanCase {
    std::string_view name;
    std::string_view sql;
    Rows expected;
    bool reject = false;
    std::string payload{};
};

/// Stop the writer on a real source read before it can arm a commit or change the reader bindings.
void direct_plan_overlap(const glifistore::test::ScratchDirectory& scratch, const DirectPlanCase& scenario) {
    using namespace glifistore;
    using std::chrono::seconds;
    current_case = std::string(scenario.name);
    const Directory fixture(scratch.path() / scenario.name);
    const auto path = fixture.path / "database.gsdb";
    const DatabaseOptions options{.max_workers = 2};
    {
        const auto seed = take(Database::open(path, options));
        if (scenario.payload.empty()) {
            take(seed.execute("CREATE TABLE edits (id BIGINT NOT NULL, v BIGINT NOT NULL) STORAGE ROW"));
            take(seed.execute("INSERT INTO edits VALUES (1,10),(2,20)"));
        } else {
            take(seed.execute("CREATE TABLE edits (id BIGINT NOT NULL, v TEXT) STORAGE ROW"));
            take(seed.execute("INSERT INTO edits VALUES (1, 'old')"));
        }
    }
    const Rows old = scenario.payload.empty() ? Rows{{Value{1}, Value{10}}, {Value{2}, Value{20}}}
                                              : Rows{{Value{1}, Value{std::string{"old"}}}};
    {
        const auto db = take(Database::open(path, options));
        auto pinned = take(db.begin_transaction());
        DurableTransportPause pause{path, scenario.reject ? fault::Effect::fail_io : fault::Effect::proceed};
        pause.planning_read = true;
        std::optional<Result<QueryResult>> outcome;
        pause.await_spill = !scenario.payload.empty();
        pause.log_path = path.string() + ".wal";
        std::exception_ptr writer_failure;
        std::exception_ptr reader_failure;
        std::binary_semaphore done{0};
        std::jthread writer([&] {
            try {
                fault::Observer observer{&pause, DurableTransportPause::observe, true};
                const fault::ObserverScope scope(observer);
                if (scenario.payload.empty()) {
                    outcome.emplace(db.execute(scenario.sql));
                } else {
                    outcome.emplace(db.execute(scenario.sql, scenario.payload));
                }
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
                    const auto probe = db.try_checkpoint_if_needed(1);
                    require(!probe && probe.error().code == ErrorCode::busy, "direct plan retains writer");
                    require(query_rows(db, "edits", "id, v") == old &&
                                query_rows(pinned, "edits", "id, v") == old,
                            "both readers see the predecessor while planning");
                } catch (...) {
                    reader_failure = std::current_exception();
                }
                done.release();
            });
        }
        const bool overlapped = reached && done.try_acquire_for(seconds(10));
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
        require(overlapped && outcome, "direct plan admits a concurrent read");
        if (scenario.reject) {
            require(!*outcome && outcome->error().code == ErrorCode::io && !pause.write_started &&
                        query_rows(db, "edits", "id, v") == old,
                    "failed private read rejects before publication");
            outcome.emplace(db.execute(scenario.sql));
        }
        require(take(std::move(*outcome)).affected_rows == 1 &&
                    query_rows(db, "edits", "id, v") == scenario.expected &&
                    query_rows(pinned, "edits", "id, v") == old,
                "the successful statement publishes exactly once");
    }
    const auto reopened = take(Database::open(path, options));
    require(query_rows(reopened, "edits", "id, v") == scenario.expected, "direct result survives reopen");
    success(reopened.check_integrity());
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

/// A completed physical placement survives direct changes only on its recorded ROW exceptions.
void completed_placement_reads(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    current_case = "completed-placement-reads";
    const Directory fixture(scratch.path() / current_case);
    const auto path = fixture.path / "database.gsdb";
    constexpr DatabaseOptions options{.enable_paged_consolidation = true,
                                      .enable_small_deferred_commit = false,
                                      .enable_automatic_group_commit = false};
    {
        const auto db = take(Database::open(path, options));
        take(db.execute("CREATE TABLE placed (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE COLUMN"));
        std::string insert = "INSERT INTO placed VALUES ";
        for (std::size_t key = 0; key < 512; ++key) {
            if (key != 0) {
                insert += ',';
            }
            insert += '(' + std::to_string(key) + ",1)";
        }
        take(db.execute(insert));
        success(db.checkpoint());
    }
    const auto observe = [](const Database& db) {
        Trace trace;
        fault::Observer observer{&trace, Trace::observe, true};
        const fault::ObserverScope scope(observer);
        success(db.consolidate());
        return trace.count;
    };
    {
        const auto db = take(Database::open(path, options));
        success(db.check_integrity());
        success(db.consolidate());
        require(observe(db) == 0, "a complete placement requires no repeat discovery");
        auto overlay = take(db.begin_transaction());
        take(overlay.execute("UPDATE placed SET n = 9 WHERE id = 12"));
        success(overlay.commit());
        require(observe(db) != 0, "an overlay invalidates the completed prefix");
        require(observe(db) == 0, "an acknowledged overlay rewrite supplies a new complete generation");
        take(db.execute("CREATE TABLE journal (n BIGINT NOT NULL) STORAGE ROW"));
        require(observe(db) != 0, "creating a disjoint table cannot borrow physical coverage");
        take(db.execute("CREATE TABLE audit_log (n BIGINT NOT NULL) STORAGE ROW"));
        auto refresh = take(db.begin_transaction());
        take(refresh.execute("UPDATE placed SET n = 7 WHERE id = 13"));
        success(refresh.commit());
        success(db.consolidate());
        require(observe(db) == 0, "both omitted tables explicitly request row storage");
        take(db.execute("INSERT INTO journal VALUES (1),(2)"));
        require(observe(db) == 0, "a direct append preserves the checked placements of other tables");
        take(db.execute("INSERT INTO audit_log VALUES (4),(5)"));
        require(observe(db) == 0, "a second ROW identity inherits the same checked placements");
        take(db.execute("UPDATE journal SET n = 3 WHERE n = 2"));
        require(observe(db) == 0, "a direct row replacement keeps the unrelated column groups clean");
        take(db.execute("DELETE FROM journal WHERE n = 1"));
        require(observe(db) == 0, "a direct row erasure keeps the unrelated column groups clean");
        auto rows_only = take(db.begin_transaction());
        take(rows_only.execute("UPDATE journal SET n = 3 WHERE n = 3"));
        take(rows_only.execute("INSERT INTO audit_log VALUES (6)"));
        success(rows_only.commit());
        require(observe(db) == 0, "a private ROW append and same-value UPDATE preserve complete placement");
        auto changed = take(db.begin_transaction());
        take(changed.execute("UPDATE placed SET n = 11 WHERE id = 14"));
        success(changed.commit());
        require(observe(db) != 0, "a changed physical table cannot inherit the row-only exception");
        success(db.checkpoint());
    }
    {
        const auto reopened = take(Database::open(path, options));
        success(reopened.check_integrity());
        std::size_t grants = 0;
        namespace group = detail::group_commit_testing;
        const group::Observer witness{
            .context = &grants,
            .queued = nullptr,
            .collect = nullptr,
            .lane_granted = [](void* context) noexcept { ++*static_cast<std::size_t*>(context); }};
        const group::ObserverScope hooks(witness);
        require(observe(reopened) != 0 && grants == 0,
                "a verified clean directory completes before a second private admission");
        const auto before = take(reopened.query("SELECT n FROM placed WHERE id = 14"));
        require(grants == 1 && observe(reopened) != 0 && grants == 1,
                "another clean request rechecks physical coverage without borrowing a lane");
        const auto after = take(reopened.query("SELECT n FROM placed WHERE id = 14"));
        require(before.rows.size() == 1 && after.rows.size() == 1 &&
                    before.rows.front().values == std::vector<Value>{Value{std::int64_t{11}}} &&
                    before.rows.front().values == after.rows.front().values && grants == 2,
                "only the point readers need grants and the acknowledged overlay remains settled");
    }
    const auto db = take(Database::open(path, options));
    success(db.check_integrity());
    require(observe(db) != 0, "reopen discovers the actual locators under a new owner");
    const auto visible = take(db.query("SELECT n FROM placed WHERE id = 12"));
    require(visible.rows.size() == 1 && visible.rows.front().values.front() == Value{std::int64_t{9}},
            "completed placement preserves the changed cell after reopen");
    require(query_rows(db, "journal", "n") == Rows{{Value{std::int64_t{3}}}},
            "reused placement preserves each acknowledged row edit across reopen");
    require(query_rows(db, "audit_log", "n") ==
                Rows{{Value{std::int64_t{4}}}, {Value{std::int64_t{5}}}, {Value{std::int64_t{6}}}},
            "the second ROW table retains its own acknowledged append across reopen");

    // Capture exact directory coordinates without closing the qualified SQL publication.
    namespace paged = storage::paged;
    const auto mixed = fixture.path / "partial.gsdb";
    const auto backup = fixture.path / "placed.gsdb";
    const auto owner = take(Database::open(mixed, options));
    take(owner.execute("CREATE TABLE cold_data (n BIGINT NOT NULL) STORAGE COLUMN"));
    take(owner.execute("CREATE TABLE hot_data (n BIGINT NOT NULL) STORAGE COLUMN"));
    take(owner.execute("CREATE TABLE row_log (n BIGINT NOT NULL) STORAGE ROW"));
    take(owner.execute("CREATE TABLE warm_data (n BIGINT NOT NULL) STORAGE COLUMN"));
    std::string values = " VALUES (1)";
    for (std::size_t row = 1; row < 512; ++row) {
        values += ",(1)";
    }
    take(owner.execute("INSERT INTO cold_data" + values));
    take(owner.execute("INSERT INTO hot_data" + values));
    take(owner.execute("INSERT INTO warm_data" + values));
    success(owner.check_integrity());
    success(owner.consolidate());
    require(observe(owner) == 0, "both column tables start fully placed");
    success(owner.backup_to(backup));
    const auto directory = [&] {
        const auto file = take(paged::File::open(backup));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 4 && metadata.tables.front().name == "cold_data" &&
                    !metadata.tables.front().table.segment_manifest.is_null(),
                "the copied catalog identifies the untouched segment");
        return take(paged::page_offset(metadata.tables.front().table.row_directory.id));
    }();
    const auto settle_dirty = [&](std::string_view reason) {
        const std::array offsets{directory};
        CensusIndexReads blocked{mixed, offsets, directory};
        fault::Observer observer{&blocked, CensusIndexReads::observe, true};
        const fault::ObserverScope scope(observer);
        success(owner.consolidate());
        require(blocked.count == 0, reason);
    };
    auto later = take(owner.begin_transaction());
    take(later.execute("INSERT INTO row_log VALUES (1)"));
    take(owner.execute("INSERT INTO hot_data VALUES (2)"));
    success(later.commit());
    settle_dirty("a rebased ROW append keeps the latest dirty suffix and clean peers");
    require(observe(owner) == 0, "the settled peer and rewritten suffix cover the new publication");
    auto batch = take(owner.begin_transaction());
    take(batch.execute("INSERT INTO hot_data VALUES (3)"));
    take(batch.execute("INSERT INTO warm_data VALUES (4)"));
    take(batch.execute("INSERT INTO row_log VALUES (2)"));
    success(batch.commit());
    settle_dirty("two dirty columns in one private batch leave the clean peer directory unread");
    require(observe(owner) == 0, "the private batch settles both column suffixes together");
    require(query_rows(owner, "hot_data WHERE n = 3", "n") == Rows{{Value{std::int64_t{3}}}} &&
                query_rows(owner, "warm_data WHERE n = 4", "n") == Rows{{Value{std::int64_t{4}}}},
            "each rewritten suffix retains its own appended value");
    const auto changed = take(owner.query("SELECT COUNT(*) FROM hot_data WHERE n = 2"));
    require(changed.rows.size() == 1 && changed.rows.front().values.front() == Value{std::int64_t{1}},
            "the append survives selective placement exactly once");
    success(owner.check_integrity());
}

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
        CensusIndexReads admission{path, offsets, std::nullopt};
        {
            fault::Observer observer{&admission, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            require(take(first.execute("UPDATE a_point SET value=11 WHERE id=1")).affected_rows == 1,
                    "the first private UPDATE uses the verified open inventory");
        }
        require(admission.count == 1,
                "the mandatory census reaches the unrelated descriptor once after native open");
        first.rollback();
    }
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
        transaction.rollback();
        CensusIndexReads promoted{path, offsets, offsets.back()};
        {
            fault::Observer observer{&promoted, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            take(db.execute("CREATE TABLE unrelated (id BIGINT)"));
        }
        require(!promoted.fired && promoted.count == 0,
                "after rollback the direct creator reuses only the independently measured base");
        take(db.execute("INSERT INTO unrelated VALUES (42)"));
        require(take(db.reclaim_pages()) != 0, "physical reclamation publishes a new owner");
        CensusIndexReads reclaimed{path, offsets, offsets.back()};
        {
            // Observe the next admission only. The maintenance walk must still check the graph.
            fault::Observer observer{&reclaimed, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            require(take(db.execute("INSERT INTO unrelated VALUES (43)")).affected_rows == 1,
                    "the keyless append succeeds on the reclaimed generation");
        }
        require(!reclaimed.fired && reclaimed.count == 0 &&
                    query_rows(db, "unrelated", "id") == Rows{{Value{42}}, {Value{43}}},
                "reclamation preserves the current catalog extent without repeating the unrelated census");
        require(take(db.query("SELECT v7 FROM data WHERE id = 0")).rows.front().values.front() ==
                    Value{std::int64_t{7}},
                "current accounting never imports a rolled-back private edit");
        auto fresh = take(db.begin_transaction());
        require(take(fresh.execute("UPDATE data SET v7 = v7 + 1 WHERE id = 0")).affected_rows == 1,
                "a successor rechecks the target under its own owner");
        success(fresh.commit());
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

/// Cover more tables than the learned gap ring, in reverse name order.
void wide_pair_audit(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace paged = storage::paged;
    current_case = "wide-pair-audit";
    const Directory fixture(scratch.path() / current_case);
    const auto path = fixture.path / "wide.gsdb";
    constexpr std::array names{"zz", "yy", "xx", "cc", "bb", "aa"};
    {
        const auto db = take(Database::open(path));
        for (const auto* name : names) {
            take(db.execute(std::string("CREATE TABLE ") + name +
                            " (a BIGINT NOT NULL,b BIGINT NOT NULL, PRIMARY KEY(b,a))"));
            take(db.execute(std::string("INSERT INTO ") + name + " VALUES (1,1),(3,3)"));
        }
        success(db.checkpoint());
    }
    const auto offsets = [&] {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        std::array<std::uint64_t, names.size()> pages{};
        require(metadata.tables.size() == pages.size(), "every audited table has its own directory");
        for (std::size_t index = 0; index < pages.size(); ++index) {
            pages[index] = take(paged::page_offset(metadata.tables[index].table.row_directory.id));
        }
        return pages;
    }();
    const auto db = take(Database::open(path, {.max_workers = 1}));
    const auto check = [&] {
        CensusIndexReads trace{path, offsets, std::nullopt};
        fault::Observer observer{&trace, CensusIndexReads::observe, true};
        const fault::ObserverScope scope(observer);
        for (const auto* name : names) {
            require(
                take(db.query(std::string("SELECT a FROM ") + name + " WHERE a = 2 AND b = 2")).rows.empty(),
                "each interior gap is empty");
        }
        return trace.count;
    };
    require(check() >= names.size(), "cold negative probes visit every table");
    success(db.check_integrity());
    require(check() == 0, "a fifth or later relation keeps its complete authority");
}

/// A credit-only successor preserves a completed key census, while reopen must recheck the directory.
void physical_pair_census(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace paged = storage::paged;
    current_case = "pair-maintenance-witness";
    const Directory fixture(scratch.path() / current_case);
    const auto path = fixture.path / "pairs.gsdb";
    constexpr auto sql = "SELECT a,b,payload FROM pairs WHERE a=? AND b=?";
    const std::array args{Value{std::int64_t{-1}}, Value{std::int64_t{2}}};
    constexpr DatabaseOptions options{.max_workers = 1};
    {
        const auto db = take(Database::open(path, options));
        take(db.execute("CREATE TABLE pairs (a BIGINT NOT NULL,b BIGINT NOT NULL,payload BIGINT NOT NULL,"
                        "PRIMARY KEY(b,a))"));
        take(db.execute("INSERT INTO pairs VALUES (1,1,7),(2,2,8),(3,3,9)"));
        take(db.execute("UPDATE pairs SET payload=10 WHERE a=2 AND b=2"));
        success(db.checkpoint());
    }
    const auto offset = [&] {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        return take(paged::page_offset(metadata.tables.front().table.row_directory.id));
    }();
    const std::array directory{offset};
    {
        const auto db = take(Database::open(path, options));
        take(db.execute("CREATE TABLE unrelated_dml (payload BIGINT NOT NULL) STORAGE ROW"));
        CensusIndexReads cold{path, directory, std::nullopt};
        {
            fault::Observer observer{&cold, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            require(take(db.query(sql, args)).rows.empty(), "the first miss is authoritative");
        }
        require(cold.count != 0, "a new owner checks the live directory");
        take(db.execute("INSERT INTO unrelated_dml VALUES (7)"));
        take(db.execute("UPDATE unrelated_dml SET payload = 9 WHERE payload = 7"));
        take(db.execute("DELETE FROM unrelated_dml WHERE payload = 9"));
        CensusIndexReads retained{path, directory, offset};
        {
            fault::Observer observer{&retained, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            require(take(db.query(sql, args)).rows.empty(), "other direct edits preserve this exact gap");
        }
        require(!retained.fired && retained.count == 0, "other direct writers skip a repeated census");
        require(take(db.reclaim_pages()) != 0, "a reserve publication changes the physical owner");
        CensusIndexReads cut{path, directory, offset};
        {
            fault::Observer observer{&cut, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            require(take(db.query(sql, args)).rows.empty(), "the acknowledged census remains authoritative");
        }
        require(!cut.fired && cut.count == 0, "credit publication avoids a fresh row census");
    }
    {
        const auto verified = take(Database::open(path, options));
        CensusIndexReads interrupted{path, directory, offset};
        {
            fault::Observer observer{&interrupted, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            const auto checked = verified.check_integrity();
            require(interrupted.fired && !checked && checked.error().code == ErrorCode::io,
                    "an interrupted integrity pass cannot install evidence");
        }
        CensusIndexReads missing{path, directory, offset};
        {
            fault::Observer observer{&missing, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            const auto answer = verified.query(sql, args);
            require(missing.fired && !answer && answer.error().code == ErrorCode::io,
                    "the cold authoritative route still runs after audit failure");
        }
        success(verified.check_integrity());
        // Both components are in range. No earlier negative inquiry completed here.
        const std::array interior{Value{std::int64_t{2}}, Value{std::int64_t{3}}};
        CensusIndexReads qualified{path, directory, offset};
        {
            fault::Observer observer{&qualified, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            require(take(verified.query(sql, interior)).rows.empty(),
                    "a recovered complete relation covers an interior miss before positive lookups");
        }
        require(!qualified.fired && qualified.count == 0, "a verified terminal miss avoids directory I/O");
        const std::array live{Value{std::int64_t{2}}, Value{std::int64_t{2}}};
        require(take(verified.query(sql, live)).rows.at(0).values.at(2) == Value{std::int64_t{10}},
                "an audited lookup still resolves a checked live row");
        CensusIndexReads accounting{path, directory, offset};
        {
            fault::Observer observer{&accounting, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            take(verified.execute("CREATE TABLE account_test (v BIGINT)"));
        }
        require(!accounting.fired && accounting.count == 0, "DDL uses the full admitted audit accounting");
        CensusIndexReads changed{path, directory, offset};
        {
            fault::Observer observer{&changed, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            const auto outcome = verified.query(sql, args);
            require(changed.fired && !outcome && outcome.error().code == ErrorCode::io,
                    "an ordinary SQL publication expires even the unchanged table's audit evidence");
        }
    }
    const auto reopened = take(Database::open(path, options));
    CensusIndexReads cut{path, directory, offset};
    {
        fault::Observer observer{&cut, CensusIndexReads::observe, true};
        const fault::ObserverScope scope(observer);
        const auto rejected = reopened.query(sql, args);
        require(cut.fired && !rejected && rejected.error().code == ErrorCode::io,
                "after reopen a physical directory fault remains visible");
    }
    require(take(reopened.query(sql, args)).rows.empty(), "a complete census can follow an interrupted one");
    take(reopened.execute("INSERT INTO pairs VALUES (-1,2,81)"));
    require(take(reopened.query(sql, args)).rows.at(0).values.at(2) == Value{std::int64_t{81}},
            "a logical publication supersedes every previously learned absence");
}

/// A complete open-owner audit can also admit an unchanged pair edit without materializing the relation again.
void verified_pair_edits(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace paged = storage::paged;
    current_case = "verified-pair-edits";
    const Directory fixture(scratch.path() / current_case);
    const auto path = fixture.path / "relation.gsdb";
    constexpr DatabaseOptions options{.max_workers = 1};
    constexpr auto sql = "UPDATE verified SET n=n+1 WHERE a=0 AND b=0";
    {
        const auto db = take(Database::open(path, options));
        take(db.execute("CREATE TABLE verified (a BIGINT NOT NULL,b BIGINT NOT NULL,n BIGINT NOT NULL,"
                        "PRIMARY KEY(b,a))"));
        auto tx = take(db.begin_transaction());
        for (std::size_t batch = 0; batch < 8; ++batch) {
            std::string statement = "INSERT INTO verified VALUES ";
            for (std::size_t index = 0; index < 256; ++index) {
                if (index != 0) {
                    statement += ',';
                }
                const auto row = batch * 256 + index;
                statement += "(" + std::to_string(row % 64) + "," + std::to_string(row / 64) + ",31)";
            }
            require(take(tx.execute(statement)).affected_rows == 256, "seed the complete pair relation");
        }
        success(tx.commit());
    }
    const auto last_page = [&] {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& table = metadata.tables.front().table;
        paged::PageImage page;
        success(file->read_page(table.row_directory, paged::PageKind::row_directory, page));
        const auto root = take(paged::RowDirectoryView::open(page, table.row_directory,
                                                             take(file->anchor()).identity, table.table_id));
        require(root.height() == 1 && root.size() > 1, "the point and tail occupy independent leaves");
        return take(paged::page_offset(root.child(root.size() - 1)->page.id));
    }();
    const std::array offsets{last_page};
    {
        const auto db = take(Database::open(path, options));
        success(db.check_integrity());
        auto transaction = take(db.begin_transaction());
        CensusIndexReads blocked{path, offsets, last_page};
        {
            fault::Observer observer{&blocked, CensusIndexReads::observe, true};
            const fault::ObserverScope scope(observer);
            require(take(transaction.execute(sql)).affected_rows == 1,
                    "the audited point check settles one live update");
        }
        require(!blocked.fired && blocked.count == 0,
                "a private checked point never reads the distant live leaf");
        transaction.rollback();
        require(take(db.query("SELECT n FROM verified WHERE a=0 AND b=0")).rows.at(0).values.at(0) ==
                    Value{std::int64_t{31}},
                "discarding the verified private candidate keeps its predecessor unchanged");
        require(take(db.execute(sql)).affected_rows == 1,
                "a new checked edit still publishes through commit");
    }
    const auto reopened = take(Database::open(path, options));
    require(take(reopened.query("SELECT n FROM verified WHERE a=0 AND b=0")).rows.at(0).values.at(0) ==
                Value{std::int64_t{32}},
            "only one acknowledged edit survives reopening");
    success(reopened.check_integrity());
}

/// A checked same-root group stages real page images without closing the gate to old readers.
void private_group_planning(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    using std::chrono::seconds;
    current_case = "private group planning";
    const Directory fixture(scratch.path() / "private-group-plan");
    const auto path = fixture.path / "database.gsdb";
    const DatabaseOptions options{.max_workers = 1,
                                  .enable_group_commit = true,
                                  .enable_small_deferred_commit = false,
                                  .collect_commit_metrics = true};
    {
        const auto seed = take(Database::open(path, options));
        take(seed.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
        take(seed.execute("INSERT INTO edits VALUES (1,10),(2,20)"));
        success(seed.checkpoint());
    }
    const auto db = take(Database::open(path, options));
    auto pinned = take(db.begin_transaction());
    auto first = take(db.begin_transaction());
    auto second = take(db.begin_transaction());
    constexpr auto update = "UPDATE edits SET amount=amount+1 WHERE id=?";
    take(first.execute(update, 1));
    take(second.execute(update, 2));
    GroupRendezvous admitted(2);
    DurableTransportPause pause{path, fault::Effect::proceed};
    pause.planning_read = true;
    pause.log_path = path.string() + ".wal";
    std::array<Result<std::optional<CommitMetrics>>, 2> outcomes;
    std::optional<Result<QueryResult>> read;
    std::binary_semaphore delivered{0};
    std::jthread follower;
    std::jthread reader;
    std::jthread leader([&] {
        group::Observer event{&admitted, GroupRendezvous::queued, GroupRendezvous::collect};
        const group::ObserverScope capture(event);
        fault::Observer io{&pause, DurableTransportPause::observe, true};
        const fault::ObserverScope scope(io);
        outcomes[0] = first.commit_with_metrics();
    });
    ResumeTransport release_capture(admitted.resume);
    ResumeTransport release_plan(pause.resume);
    require(admitted.elected.try_acquire_for(seconds(10)), "a collector owns the captured prefix");
    follower = std::jthread([&] {
        group::Observer event{&admitted, GroupRendezvous::queued, nullptr};
        const group::ObserverScope scope(event);
        outcomes[1] = second.commit_with_metrics();
    });
    admitted.registered.wait();
    release_capture.release();
    require(pause.reached.try_acquire_for(seconds(10)), "the union reaches its first private file read");
    reader = std::jthread([&] {
        read.emplace(db.query("SELECT id, amount FROM edits ORDER BY id"));
        delivered.release();
    });
    const bool overlapped = delivered.try_acquire_for(seconds(10));
    release_plan.release();
    reader.join();
    leader.join();
    follower.join();
    const Rows old{{Value{1}, Value{10}}, {Value{2}, Value{20}}};
    const Rows current{{Value{1}, Value{11}}, {Value{2}, Value{21}}};
    require(overlapped && pause.fired && read && *read && (**read).rows.size() == 2 &&
                (**read).rows[0].values == old[0] && (**read).rows[1].values == old[1],
            "a newly admitted SELECT returns the whole prior answer before staging resumes");
    const auto primary = take(std::move(outcomes[0]));
    const auto peer = take(std::move(outcomes[1]));
    require(primary && peer && primary->schedule.participants == 2 && primary->schedule.captured == 2 &&
                primary->schedule.capture_id == peer->schedule.capture_id &&
                primary->generation == peer->generation,
            "private admission still acknowledges exactly one common two-member generation");
    require(query_rows(pinned, "edits", "id, amount") == old &&
                query_rows(db, "edits", "id, amount") == current,
            "the pinned predecessor and the acknowledged successor retain their independent contents");
    // Opening an older private source can evict the successor from the one shared slot.
    auto left = take(db.begin_transaction());
    auto right = take(db.begin_transaction());
    take(left.execute(update, 1));
    take(right.execute(update, 2));
    take(pinned.execute(update, 1));
    GroupRendezvous retry(2);
    DurableTransportPause miss{path, fault::Effect::fail_io};
    miss.planning_read = true;
    miss.log_path = path.string() + ".wal";
    leader = std::jthread([&] {
        group::Observer event{&retry, GroupRendezvous::queued, GroupRendezvous::collect};
        const group::ObserverScope capture(event);
        fault::Observer io{&miss, DurableTransportPause::observe, true};
        const fault::ObserverScope scope(io);
        outcomes[0] = left.commit_with_metrics();
    });
    ResumeTransport release_retry(retry.resume);
    ResumeTransport release_failure(miss.resume);
    require(retry.elected.try_acquire_for(seconds(10)), "a collector captures the next pair");
    follower = std::jthread([&] {
        group::Observer event{&retry, GroupRendezvous::queued, nullptr};
        const group::ObserverScope scope(event);
        outcomes[1] = right.commit_with_metrics();
    });
    retry.registered.wait();
    release_retry.release();
    require(miss.reached.try_acquire_for(seconds(10)), "a displaced slot requires an ordinary reread");
    release_failure.release();
    leader.join();
    follower.join();
    require(!miss.write_started && !outcomes[0] && !outcomes[1] &&
                outcomes[0].error().code == ErrorCode::io && outcomes[1].error().code == ErrorCode::io &&
                query_rows(db, "edits", "id, amount") == current,
            "a failed cache miss is shared and does not publish");
    const Rows own_left{{Value{1}, Value{12}}, {Value{2}, Value{21}}};
    const Rows own_right{{Value{1}, Value{11}}, {Value{2}, Value{22}}};
    require(query_rows(left, "edits", "id, amount") == own_left &&
                query_rows(right, "edits", "id, amount") == own_right,
            "each member still owns the original uncommitted changes");
    left.rollback();
    right.rollback();
    pinned.rollback();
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

/// A batch arriving during publication must elect its own first queued caller on completion.
void queued_group_handoff(const glifistore::test::ScratchDirectory& scratch) {
    using namespace glifistore;
    namespace group = detail::group_commit_testing;
    current_case = "durable group handoff";
    const auto path = scratch.path() / "group-handoff.gsdb";
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("INSERT INTO edits VALUES (1,10),(2,20),(3,30),(4,40)"));
    }
    const auto generation = [&] {
        const auto file = take(storage::paged::File::open(path));
        return take(file->anchor()).generation;
    }();
    {
        const auto db = take(Database::open(path, {.max_workers = 1,
                                                   .enable_group_commit = true,
                                                   .enable_small_deferred_commit = false,
                                                   .collect_commit_metrics = true}));
        std::array<Result<std::optional<CommitMetrics>>, 4> results;
        std::vector<Transaction> transactions;
        transactions.reserve(results.size());
        for (std::size_t index = 0; index < results.size(); ++index) {
            auto member = take(db.begin_transaction());
            take(member.execute("UPDATE edits SET amount = amount + 1 WHERE id = ?",
                                static_cast<std::int64_t>(index + 1)));
            transactions.push_back(std::move(member));
        }
        GroupRendezvous first(2);
        GroupRendezvous next(1);
        GroupRendezvous last(1);
        DurableTransportPause pause{path, fault::Effect::proceed};
        std::vector<std::jthread> workers;
        workers.reserve(results.size());
        ResumeTransport resume_first(first.resume);
        ResumeTransport resume_io(pause.resume);
        workers.emplace_back([&] {
            group::Observer event{&first, GroupRendezvous::queued, GroupRendezvous::collect};
            group::ObserverScope scope(event);
            fault::Observer io{&pause, DurableTransportPause::observe};
            fault::ObserverScope io_scope(io);
            results[0] = transactions[0].commit_with_metrics();
        });
        first.elected.acquire();
        workers.emplace_back([&] {
            group::Observer event{&first, GroupRendezvous::queued, nullptr};
            group::ObserverScope scope(event);
            results[1] = transactions[1].commit_with_metrics();
        });
        first.registered.wait();
        resume_first.release();
        require(pause.reached.try_acquire_for(std::chrono::seconds{10}),
                "first group reaches durable transfer");
        // The next two calls enqueue behind the active publisher in a known order.
        next.resume.release();
        workers.emplace_back([&] {
            group::Observer event{&next, GroupRendezvous::queued, GroupRendezvous::collect};
            group::ObserverScope scope(event);
            results[2] = transactions[2].commit_with_metrics();
        });
        next.registered.wait();
        workers.emplace_back([&] {
            group::Observer event{&last, GroupRendezvous::queued, nullptr};
            group::ObserverScope scope(event);
            results[3] = transactions[3].commit_with_metrics();
        });
        last.registered.wait();
        resume_io.release();
        workers.clear();
        // The second publication may already have replaced the owner's latest sample before
        // either first-batch caller receives its acknowledgement. Each caller owns its receipt.
        const auto latest = take(db.last_commit_metrics());
        require(latest && latest->generation == generation + 2, "owner exposes only the last handoff");
        for (std::size_t leader = 0; leader < results.size(); leader += 2) {
            const auto elected = take(std::move(results[leader]));
            const auto follower = take(std::move(results[leader + 1]));
            require(elected && follower && elected->generation == generation + 1 + leader / 2 &&
                        follower->generation == elected->generation,
                    "both members retain their own group's physical generation after handoff");
            const auto& schedule = elected->schedule;
            require(schedule.participants == 2 && schedule.captured == 2 &&
                        schedule.capture_id == 1 + leader / 2 &&
                        follower->schedule.capture_id == schedule.capture_id &&
                        follower->schedule.queue_ns == schedule.queue_ns &&
                        follower->schedule.preparation_ns == schedule.preparation_ns &&
                        schedule.declined_group_ns == 0 &&
                        schedule.initial_gate_wait_ns <= schedule.preparation_ns,
                    "overlapping captures have distinct identities and share one writer per generation");
            if (leader == 2) {
                require(elected->publication_ns == latest->publication_ns &&
                            elected->main.write_bytes == latest->main.write_bytes &&
                            elected->wal.write_bytes == latest->wal.write_bytes &&
                            elected->wal.syncs == latest->wal.syncs,
                        "second group matches the independently sampled owner");
            }
            // Initial binding and retained redo can change the number of WAL barriers per group.
            require(elected->frames != 0 && follower->frames == elected->frames &&
                        follower->protocol == elected->protocol && elected->main.syncs == 1 &&
                        elected->wal.syncs != 0 && follower->main.syncs == elected->main.syncs &&
                        follower->wal.syncs == elected->wal.syncs &&
                        follower->main.write_bytes == elected->main.write_bytes &&
                        follower->wal.write_bytes == elected->wal.write_bytes &&
                        follower->publication_ns == elected->publication_ns,
                    "each follower receives the complete publication sample without dividing its I/O");
        }
        require(next.elected.try_acquire_for(std::chrono::seconds{10}),
                "the first waiting request takes the next batch");
    }
    {
        const auto file = take(storage::paged::File::open(path));
        require(take(file->anchor()).generation == generation + 2, "two batches publish two generations");
    }
    const auto reopened = take(Database::open(path));
    require(
        query_rows(reopened, "edits", "id, amount") ==
            Rows{{Value{1}, Value{11}}, {Value{2}, Value{21}}, {Value{3}, Value{31}}, {Value{4}, Value{41}}},
        "durable handoff preserves both complete groups");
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
    const auto db = take(Database::open(
        path, {.max_workers = 1, .enable_group_commit = true, .collect_commit_metrics = true}));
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
    Result<std::optional<CommitMetrics>> first_result;
    Result<std::optional<CommitMetrics>> second_result;
    std::jthread leader([&] {
        group::Observer event{&rendezvous, GroupRendezvous::queued, GroupRendezvous::collect};
        group::ObserverScope scope(event);
        first_result = first.commit_with_metrics();
    });
    rendezvous.elected.acquire();
    std::jthread follower([&] {
        group::Observer event{&rendezvous, GroupRendezvous::queued, nullptr};
        group::ObserverScope scope(event);
        second_result = second.commit_with_metrics();
    });
    rendezvous.registered.wait();
    rendezvous.resume.release();
    leader.join();
    follower.join();
    const auto check_fallback = [&](const std::optional<CommitMetrics>& ack) {
        const auto last = take(db.last_commit_metrics());
        require(ack && ack->schedule.participants == 1 && ack->schedule.captured == 2 &&
                    ack->schedule.capture_id != 0 && last && ack->generation == last->generation,
                "a declined union identifies the capture and charges only the acknowledged writer");
    };
    if (phantom) {
        require(!first_result && first_result.error().code == ErrorCode::conflict,
                "the first member observes a newly filled range hole");
        const auto ack = take(std::move(second_result));
        check_fallback(ack);
        require(query_rows(db, "edits", "id, amount") ==
                    Rows{{Value{1}, Value{11}}, {Value{3}, Value{30}}, {Value{4}, Value{40}}},
                "the rejected range leaves both original hits and phantom unchanged");
    } else {
        const auto ack = take(std::move(first_result));
        check_fallback(ack);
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
            completed_placement_reads(scratch);
            run_retained_placement_fault(scratch);
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--group-commit") {
            private_replacement_inventory(scratch);
            cold_catalog_census(scratch);
            physical_pair_census(scratch);
            wide_pair_audit(scratch);
            verified_pair_edits(scratch);
            private_group_planning(scratch);
            bounded_group_commit(scratch);
            queued_group_handoff(scratch);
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
            conditional_checkpoint_contention(scratch);
            conditional_checkpoint_handoff(scratch);
            audit_reader_handoff(scratch);
            backup_reader_handoff(scratch);
            read_admission_limits(scratch);
            saturated_read_handoff(scratch, true);
            saturated_read_handoff(scratch, false);
            initial_gate_withdrawal(scratch);
            queued_select_withdrawal(scratch);
            queued_select_publication(scratch, false);
            queued_select_publication(scratch, true);
            detached_select_publication(scratch, false);
            detached_select_publication(scratch, true);
            suspended_scan_publication(scratch, false);
            suspended_scan_publication(scratch, true);
            detached_select_publication(scratch, false, true);
            static constexpr std::string_view scan = "SELECT SUM(v), COUNT(*) FROM measures";
            suspended_scan_publication(scratch, false, scan, 8'320, true);
            suspended_scan_publication(scratch, true, scan, 8'320, true);
            suspended_scan_publication(scratch, false, "SELECT * FROM measures OFFSET 8192 ROWS", 8'320,
                                       true);
            suspended_scan_publication(scratch, false, "SELECT id,v FROM measures WHERE v=0", 8'320, true);
            suspended_scan_publication(scratch, false,
                                       "SELECT v,ROW_NUMBER() OVER(ORDER BY id) FROM measures WHERE id>=8320",
                                       8'320, true);
            suspended_scan_publication(
                scratch, false, "SELECT SUM(a.v),COUNT(*) FROM measures a JOIN measures b ON a.id+0=b.id",
                520, true);
            suspended_scan_publication(
                scratch, false, "SELECT SUM(a.v),COUNT(*) FROM measures a JOIN measures b ON a.id=b.id");
            suspended_scan_publication(
                scratch, false,
                "SELECT SUM(a.v),COUNT(*) FROM "
                "(SELECT id,v FROM measures WHERE id>=1 AND id<10000) a "
                "JOIN (SELECT id FROM measures WHERE id>=1 AND id<10000) b ON a.id=b.id");
            // A speculative dense ranking scan must propagate poison before ordinary replay.
            suspended_scan_publication(
                scratch, true, "SELECT v,ROW_NUMBER() OVER(ORDER BY id) FROM measures WHERE id>=8320");
            // Both sources together are shorter than a grant. Arithmetic forces eager candidate visits.
            suspended_scan_publication(scratch, true,
                                       "SELECT SUM(a.v),COUNT(*) FROM measures a JOIN measures b "
                                       "ON a.id+0=b.id",
                                       520);
            // A single repeated key contributes 520 x 16 pairs. Neither source nor the left probes
            // alone can reach the grant. Keep one selected right ordinal per left row.
            suspended_scan_publication(scratch, false,
                                       "SELECT SUM(a.v),COUNT(*) FROM measures a "
                                       "JOIN (SELECT id,v FROM measures WHERE id<=16) b "
                                       "ON a.v=b.v WHERE b.id=1",
                                       520);
            // Every equality window has 128 candidates but the signed residual rejects them all.
            suspended_scan_publication(scratch, true,
                                       "SELECT COUNT(*) FROM measures a "
                                       "JOIN (SELECT id,v FROM measures WHERE id<=128) b "
                                       "ON a.v=b.v AND a.id<b.v",
                                       520);
            // The first derived input stages the common table in 4,160 steps. The other input
            // reuses it. Only the 4,096 empty probe windows can complete the first grant.
            suspended_scan_publication(scratch, false,
                                       "SELECT COUNT(*) FROM (SELECT id,v FROM measures WHERE id+0<=4096) a "
                                       "JOIN (SELECT id,v FROM measures WHERE id>1 AND id<=129) b "
                                       "ON a.v=b.id AND a.id<b.v",
                                       4'160, true, GrantWitness::disjoint);
            // Here all keys tie. The optional range proof empties every over-budget run.
            suspended_scan_publication(scratch, true,
                                       "SELECT COUNT(*) FROM (SELECT id,v FROM measures WHERE id+0<=4096) a "
                                       "JOIN (SELECT id,v FROM measures WHERE id<=128) b "
                                       "ON a.v=b.v AND a.id<b.v",
                                       4'160, true, GrantWitness::pruned);
            // Staging borrows one owner. Keyless numbering supplies the remaining 4,032 steps.
            suspended_scan_publication(scratch, false,
                                       "SELECT SUM(v),COUNT(*) FROM "
                                       "(SELECT v,ROW_NUMBER() OVER () AS n FROM measures) d WHERE n>0",
                                       4'160, false, GrantWitness::resident_ranks);
            // Six occupied slots force private cells. Three functions settle together per key order.
            constexpr std::string_view ranked =
                "SELECT ROW_NUMBER() OVER (ORDER BY v),RANK() OVER (ORDER BY v),"
                "DENSE_RANK() OVER (ORDER BY v),ROW_NUMBER() OVER (ORDER BY id),"
                "RANK() OVER (ORDER BY id),DENSE_RANK() OVER (ORDER BY id) "
                "FROM (SELECT id,v FROM measures) d";
            suspended_scan_publication(scratch, false, ranked, 4'160, true, GrantWitness::rank_sort);
            suspended_scan_publication(scratch, true, ranked, 4'160, true, GrantWitness::rank_sort);
            // Empty keys precede every ordered specification. Keep the private assignment oracle
            // independent of the number of comparisons chosen by the native library.
            constexpr std::string_view keyless_first =
                "SELECT ROW_NUMBER() OVER (),ROW_NUMBER() OVER (ORDER BY v),"
                "RANK() OVER (ORDER BY v),DENSE_RANK() OVER (ORDER BY v) "
                "FROM (SELECT id,v FROM measures) d";
            suspended_scan_publication(scratch, false, keyless_first, 4'160, true, GrantWitness::paged_ranks);
            suspended_scan_publication(scratch, true, keyless_first, 4'160, true, GrantWitness::paged_ranks);
            // The named source stages 4,160 rows. Membership or rejection supplies the next 4,032.
            suspended_scan_publication(scratch, false,
                                       "SELECT COUNT(*) AS hits,COUNT(*) AS total "
                                       "FROM (SELECT id,v FROM measures) d GROUP BY v",
                                       4'160);
            suspended_scan_publication(scratch, false,
                                       "SELECT v,COUNT(*) FROM (SELECT id,v FROM measures) d "
                                       "WHERE v=0 GROUP BY v",
                                       4'160, true);
            suspended_scan_publication(
                scratch, true,
                "SELECT id,COUNT(*) AS n,ROW_NUMBER() OVER (ORDER BY id) AS r "
                "FROM (SELECT id,v FROM measures) d WHERE 100/(4033-id)>=0 GROUP BY id",
                4'160, true, GrantWitness::group_prefix);
            run_private_preparation_overlap(scratch, false);
            run_private_preparation_overlap(scratch, true);
            using glifistore::Value;
            constexpr std::string_view increment = "UPDATE edits SET v=v+1 WHERE id<2";
            const Rows updated{{Value{1}, Value{11}}, {Value{2}, Value{20}}};
            const std::string wide(200'000, '7');
            direct_plan_overlap(scratch, {"direct-insert",
                                          "INSERT INTO edits VALUES (2,?)",
                                          {{Value{1}, Value{std::string{"old"}}}, {Value{2}, Value{wide}}},
                                          false,
                                          wide});
            direct_plan_overlap(scratch, {"direct-update", increment, updated});
            direct_plan_overlap(scratch, {"direct-reject", increment, updated, true});
            direct_plan_overlap(scratch,
                                {"direct-delete", "DELETE FROM edits WHERE id<2", {{Value{2}, Value{20}}}});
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
        snapshot_transfer_faults(scratch);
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
