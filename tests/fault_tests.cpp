// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/database.hpp"
#include "glifistore/storage/page_file.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "scratch_directory.hpp"
#include "vfs/fault_hook.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <spawn.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>
#include <variant>
#include <vector>

extern char** environ;

namespace {

using glifistore::ErrorCode;
using glifistore::storage::Snapshot;
using glifistore::storage::SnapshotFile;
using glifistore::storage::SnapshotPageUpdate;
namespace fault = glifistore::vfs::detail::testing;

constexpr int kCutExit = 73;
constexpr std::size_t kNoTarget = std::numeric_limits<std::size_t>::max();
constexpr std::uint64_t kPageBytes = 16384;
constexpr std::uint64_t kDataOffset = 2 * kPageBytes;
constexpr std::uint64_t kWalHeaderBytes = 128;
constexpr std::uint64_t kWalFrameBytes = 16400;
constexpr std::uint64_t kWalFooterBytes = 32;
constexpr std::int64_t kSparseLastAmount = 0x0123'4567'89ab'cdef;
std::string current_case;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(current_case + ": " + std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(current_case + ": " + result.error().message);
    }
    return std::move(*result);
}

/// Converts an unexpected failure into a test diagnostic.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(current_case + ": " + result.error().message);
    }
}

struct Record {
    fault::Operation operation;
    fault::Boundary boundary;
    bool wal;
    std::uint64_t offset;
    std::uint64_t requested;

    bool operator==(const Record&) const = default;
};

enum class Action { record, io, no_space, stop, prefix_io, prefix_stop, diagnostic_allocation_failure };

struct Trace {
    std::array<Record, 128> events{};
    std::size_t count = 0;
    std::size_t target = kNoTarget;
    Action action = Action::record;
    std::size_t prefix = 0;
    bool fired = false;
    bool overflow = false;

    /// Records I/O boundaries and injects an error, process stop or partial write at the selected ordinal.
    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& self = *static_cast<Trace*>(context);
        if (self.fired && self.action == Action::prefix_stop && event.boundary == fault::Boundary::partial) {
            std::_Exit(kCutExit);
        }
        const auto ordinal = self.count;
        if (ordinal == self.events.size()) {
            self.overflow = true;
            return {};
        }
        self.events[self.count++] = {event.operation, event.boundary, event.path.native().ends_with(".wal"),
                                     event.offset, event.requested};
        if (self.fired || ordinal != self.target) {
            return {};
        }
        self.fired = true;
        switch (self.action) {
        case Action::record:
            return {};
        case Action::io:
            return {fault::Effect::fail_io, 0};
        case Action::no_space:
            return {fault::Effect::fail_no_space, 0};
        case Action::stop:
            std::_Exit(kCutExit);
        case Action::prefix_io:
        case Action::prefix_stop:
            return {fault::Effect::write_prefix, self.prefix};
        case Action::diagnostic_allocation_failure:
            return {fault::Effect::fail_diagnostic_allocation};
        }
        return {};
    }
};

struct Scratch {
    glifistore::test::ScratchDirectory root;

    /// Builds a database path under the fixture’s private directory.
    std::filesystem::path path(std::string_view name) const {
        return root.path() / (std::string(name) + ".gsdb");
    }
};

/// Adds the WAL suffix to address the sidecar of this fixture.
std::filesystem::path wal_path(std::filesystem::path path) {
    path += ".wal";
    return path;
}

/// Copies the main file and WAL to an independent fault fixture.
void copy_pair(const std::filesystem::path& from, const std::filesystem::path& to) {
    const auto overwrite = std::filesystem::copy_options::overwrite_existing;
    require(std::filesystem::copy_file(from, to, overwrite), "copy main fixture");
    require(std::filesystem::copy_file(wal_path(from), wal_path(to), overwrite), "copy WAL fixture");
}

/// Removes the owned budget fixture’s main file and WAL.
void remove_pair(const std::filesystem::path& path) {
    require(std::filesystem::remove(path), "remove owned budget main file");
    require(std::filesystem::remove(wal_path(path)), "remove owned budget WAL");
}

/// Generates deterministic snapshot bytes from position and seed.
std::vector<std::byte> payload(std::size_t bytes, unsigned salt) {
    std::vector<std::byte> result(bytes);
    for (std::size_t index = 0; index < bytes; ++index) {
        result[index] = static_cast<std::byte>((index * 17 + salt) % 251);
    }
    return result;
}

/// Compares generation and exact logical snapshot bytes.
bool same(const Snapshot& left, const Snapshot& right) {
    return left.generation == right.generation && left.payload == right.payload;
}

/// Loads the persisted snapshot through the checked file API.
Snapshot raw_snapshot(const std::filesystem::path& path) {
    auto file = take(SnapshotFile::open(path));
    return take(file->read());
}

enum class Expected { either, old, next };

/// Accepts only an exact old or new snapshot after the selected reopen cut.
Snapshot verify_raw(const std::filesystem::path& path, const Snapshot& old, const Snapshot& next,
                    Expected expected = Expected::either) {
    const auto recovered = raw_snapshot(path);
    require((expected != Expected::next && same(recovered, old)) ||
                (expected != Expected::old && same(recovered, next)),
            "reopen must expose exact old or new generation and every payload byte");
    require(same(raw_snapshot(path), recovered), "second clean reopen is idempotent");
    require(std::filesystem::file_size(wal_path(path)) == 0, "clean recovery retires WAL");
    require(std::filesystem::file_size(path) < 2 * 1024 * 1024, "fixture stays below 2 MiB");
    return recovered;
}

using Values = std::vector<std::vector<glifistore::Value>>;

/// Returns owned rows in key order for exact state comparison.
Values query_rows(const glifistore::Database& database) {
    auto query = take(database.query("SELECT id, amount, label FROM entries"));
    Values rows;
    for (auto& row : query.rows) {
        rows.push_back(std::move(row.values));
    }
    std::ranges::sort(rows, [](const auto& left, const auto& right) {
        return std::get<std::int64_t>(left[0]) < std::get<std::int64_t>(right[0]);
    });
    return rows;
}

/// Stages the candidate SQL mutation before exposing the commit boundary.
glifistore::Transaction prepare_database_commit(glifistore::Database& database) {
    auto transaction = take(database.begin_transaction());
    take(transaction.execute("UPDATE entries SET amount = 99, label = 'new' WHERE id = 1"));
    take(transaction.execute("INSERT INTO entries VALUES (3, 30, 'added')"));
    return transaction;
}

/// Checks that each staged sparse update has one target row.
glifistore::Transaction prepare_sparse_paged_commit(glifistore::Database& database) {
    auto transaction = take(database.begin_transaction());
    const auto first = take(transaction.execute("UPDATE entries SET amount = 91 WHERE id = 1"));
    const auto last =
        take(transaction.execute("UPDATE entries SET amount = ? WHERE id = 3", kSparseLastAmount));
    require(first.affected_rows == 1 && last.affected_rows == 1,
            "each staged sparse update has one target row");
    return transaction;
}

struct Scenario {
    std::string name;
    std::filesystem::path seed;
    bool database = false;
    bool sparse_paged = false;
    Snapshot old;
    Snapshot next;
    Values old_rows;
    Values next_rows;
    Trace trace;
};

/// Records native commit events and bounds the trace used to select fault cuts.
void run_commit(const std::filesystem::path& path, const Scenario& scenario, Trace& trace) {
    fault::Observer observer{&trace, Trace::observe};
    if (!scenario.database) {
        auto file = take(SnapshotFile::open(path));
        glifistore::Result<void> result;
        {
            const fault::ObserverScope scope(observer);
            result = file->commit(scenario.next.payload, scenario.next.generation);
        }
        require(!trace.overflow, "bounded commit trace did not overflow");
        if (trace.action == Action::record) {
            success(std::move(result));
        } else {
            require(trace.fired && !result && result.error().code == ErrorCode::indeterminate,
                    "injected commit I/O must fire and return indeterminate");
            const auto read = file->read();
            const auto retry = file->commit(scenario.next.payload, scenario.next.generation);
            require(!read && read.error().code == ErrorCode::indeterminate && !retry &&
                        retry.error().code == ErrorCode::indeterminate,
                    "poisoned storage rejects reads and retries");
        }
    } else {
        auto database = take(glifistore::Database::open(path));
        auto transaction =
            scenario.sparse_paged ? prepare_sparse_paged_commit(database) : prepare_database_commit(database);
        glifistore::Result<void> result;
        {
            const fault::ObserverScope scope(observer);
            result = transaction.commit();
        }
        require(!trace.overflow, "bounded database trace did not overflow");
        if (trace.action == Action::record) {
            success(std::move(result));
        } else {
            require(trace.fired && !result && result.error().code == ErrorCode::indeterminate,
                    "storage uncertainty poisons the database commit");
            const auto selected = database.query("SELECT id FROM entries");
            const auto begin = database.begin_transaction();
            const auto terminal = transaction.query("SELECT id FROM entries");
            require(!selected && selected.error().code == ErrorCode::indeterminate && !begin &&
                        begin.error().code == ErrorCode::indeterminate && !terminal &&
                        terminal.error().code == ErrorCode::closed,
                    "database rejects new access and the uncertain committing transaction is terminal");
        }
    }
}

/// Checks owned commit reaches the expected WAL retirement boundary.
void fail_owned_commit_at_retirement(const std::filesystem::path& path, const Scenario& scenario,
                                     Trace& trace) {
    current_case = "owned commit at WAL retirement";
    auto file = take(SnapshotFile::open(path));
    auto next = scenario.next;
    const auto backing = reinterpret_cast<std::uintptr_t>(next.payload.data());
    const auto verify_owner = [&] {
        require(same(next, scenario.next) && reinterpret_cast<std::uintptr_t>(next.payload.data()) == backing,
                "failed owned commit retains the generation, exact payload and backing allocation");
    };
    fault::Observer observer{&trace, Trace::observe};
    glifistore::Result<void> result;
    {
        const fault::ObserverScope scope(observer);
        result = file->commit_owned(std::move(next));
    }
    require(trace.fired && !trace.overflow && !result && result.error().code == ErrorCode::indeterminate,
            "injected retirement I/O returns indeterminate");
    const auto& boundary = trace.events[trace.target];
    require(boundary.wal && boundary.operation == fault::Operation::resize &&
                boundary.boundary == fault::Boundary::before,
            "owned commit reaches the expected WAL retirement boundary");
    verify_owner();

    const auto read = file->read();
    const auto retry = file->commit_owned(std::move(next));
    require(!read && read.error().code == ErrorCode::indeterminate && !retry &&
                retry.error().code == ErrorCode::indeterminate,
            "poisoned storage rejects reads and owned retries");
    verify_owner();
}

/// Checks SQL rows agree with the recovered complete catalog and outer generation.
void verify_scenario(const std::filesystem::path& path, const Scenario& scenario,
                     Expected expected = Expected::either) {
    const auto recovered = verify_raw(path, scenario.old, scenario.next, expected);
    if (scenario.database) {
        auto database = take(glifistore::Database::open(path));
        require(query_rows(database) ==
                    (same(recovered, scenario.old) ? scenario.old_rows : scenario.next_rows),
                "SQL rows agree with the recovered complete catalog and outer generation");
    }
}

struct Counters {
    std::size_t returned = 0;
    std::size_t stopped = 0;
    std::size_t prefixes = 0;
};

struct CampaignPartition {
    std::optional<std::size_t> index;
    std::size_t next_case = 0;

    /// Assigns the next ordinal to a deterministic fault shard.
    bool includes_next() noexcept {
        const auto ordinal = next_case++;
        return !index || ordinal % 2 == *index;
    }

    /// Counts the fault cases assigned to this shard.
    std::size_t assigned_cases() const noexcept {
        return index ? next_case / 2 + (*index < next_case % 2) : next_case;
    }
};

/// Enumerates partial-write cut positions for a captured event.
std::vector<std::size_t> prefixes(const Record& event) {
    if (event.operation != fault::Operation::write || event.boundary != fault::Boundary::before ||
        event.requested == 0) {
        return {};
    }
    const auto count = static_cast<std::size_t>(event.requested);
    std::vector<std::size_t> result{0, 1, count / 2, count - 1};
    if (!event.wal && event.requested == 16384 && event.offset < 2 * 16384) {
        // Cut inside changed root metadata and the checksum field, not only zero padding.
        result.push_back(17);
        result.push_back(45);
    }
    std::erase_if(result, [&](auto size) { return size >= count; });
    std::ranges::sort(result);
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

/// Waits for the child process and checks the requested cut exit status.
void stop_child(const std::filesystem::path& executable, std::string_view mode,
                const std::filesystem::path& path, std::string_view scenario, std::size_t target,
                Action action, std::size_t prefix) {
    std::array<std::string, 8> arguments{executable.string(),
                                         "--child",
                                         std::string(mode),
                                         path.string(),
                                         std::string(scenario),
                                         std::to_string(target),
                                         std::to_string(static_cast<unsigned>(action)),
                                         std::to_string(prefix)};
    std::array<char*, 9> pointers{};
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        pointers[index] = arguments[index].data();
    }
    pid_t child = 0;
    require(::posix_spawn(&child, executable.c_str(), nullptr, nullptr, pointers.data(), environ) == 0,
            "spawn a fresh process rather than running C++ after fork");
    int status = 0;
    pid_t waited = 0;
    do {
        waited = ::waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);
    require(waited == child && WIFEXITED(status) && WEXITSTATUS(status) == kCutExit,
            "child must terminate at the selected cut, not merely exit successfully");
}

/// Replays a successful commit trace with injected failure and partial-write cuts.
void commit_campaign(const std::filesystem::path& executable, const Scratch& scratch,
                     const Scenario& scenario, CampaignPartition& partition, Counters& counts) {
    const auto path = scratch.path("case");
    for (std::size_t ordinal = 0; ordinal < scenario.trace.count; ++ordinal) {
        for (const auto action : {Action::io, Action::no_space, Action::stop}) {
            if (!partition.includes_next()) {
                continue;
            }
            current_case = scenario.name + " commit ordinal=" + std::to_string(ordinal) +
                           " action=" + std::to_string(static_cast<unsigned>(action));
            copy_pair(scenario.seed, path);
            if (action == Action::stop) {
                stop_child(executable, "commit", path, scenario.name, ordinal, action, 0);
                ++counts.stopped;
            } else {
                Trace trace;
                trace.target = ordinal;
                trace.action = action;
                run_commit(path, scenario, trace);
                ++counts.returned;
            }
            verify_scenario(path, scenario);
        }
        for (const auto prefix : prefixes(scenario.trace.events[ordinal])) {
            for (const auto action : {Action::prefix_io, Action::prefix_stop}) {
                if (!partition.includes_next()) {
                    continue;
                }
                current_case = scenario.name + " prefix ordinal=" + std::to_string(ordinal) +
                               " bytes=" + std::to_string(prefix);
                copy_pair(scenario.seed, path);
                if (action == Action::prefix_stop) {
                    stop_child(executable, "commit", path, scenario.name, ordinal, action, prefix);
                    ++counts.stopped;
                } else {
                    Trace trace;
                    trace.target = ordinal;
                    trace.action = action;
                    trace.prefix = prefix;
                    run_commit(path, scenario, trace);
                    ++counts.returned;
                }
                ++counts.prefixes;
                verify_scenario(path, scenario);
            }
        }
    }
}

/// Builds paired base and successor snapshots with deterministic bytes.
Scenario raw_scenario(const Scratch& scratch, std::string name, bool empty) {
    Scenario scenario;
    scenario.name = std::move(name);
    scenario.seed = scratch.path(scenario.name);
    scenario.old = {1, payload(8 * 1024, 19)};
    scenario.next = {2, empty ? std::vector<std::byte>{} : payload(40 * 1024, 107)};
    {
        auto file = take(SnapshotFile::open(scenario.seed));
        success(file->commit(scenario.old.payload, scenario.old.generation));
    }
    const auto path = scratch.path("baseline");
    copy_pair(scenario.seed, path);
    run_commit(path, scenario, scenario.trace);
    verify_scenario(path, scenario, Expected::next);
    std::cout << scenario.name << " successful commit boundary events=" << scenario.trace.count << '\n';
    return scenario;
}

/// Checks two SQL statements form one persisted commit.
Scenario database_scenario(const Scratch& scratch, std::string name = "database") {
    Scenario scenario;
    scenario.name = std::move(name);
    scenario.seed = scratch.path(scenario.name);
    scenario.database = true;
    {
        auto database = take(glifistore::Database::open(scenario.seed));
        take(database.execute(
            "CREATE TABLE entries (id BIGINT PRIMARY KEY, amount BIGINT, label TEXT) STORAGE HYBRID"));
        take(database.execute("INSERT INTO entries VALUES (1, 10, 'old'), (2, 20, 'steady')"));
        scenario.old_rows = query_rows(database);
    }
    scenario.old = raw_snapshot(scenario.seed);
    const auto path = scratch.path("baseline");
    copy_pair(scenario.seed, path);
    run_commit(path, scenario, scenario.trace);
    scenario.next = raw_snapshot(path);
    {
        auto database = take(glifistore::Database::open(path));
        scenario.next_rows = query_rows(database);
    }
    require(scenario.next.generation == scenario.old.generation + 1,
            "two SQL statements form one persisted commit");
    verify_scenario(path, scenario, Expected::next);
    std::cout << "database successful commit boundary events=" << scenario.trace.count << '\n';
    return scenario;
}

/// Checks storage and SQL outcomes under sustained exhaustion at a synchronized WAL boundary.
void snapshot_commit_diagnostic_failure(const Scratch& scratch) {
    using glifistore::test::AllocationFailure;

    std::optional<AllocationFailure> exhausted;
    fault::Observer observer{&exhausted, [](void* context, const fault::Event& event) noexcept {
                                 if (event.operation == fault::Operation::sync &&
                                     event.boundary == fault::Boundary::after &&
                                     event.path.native().ends_with(".wal")) {
                                     static_cast<std::optional<AllocationFailure>*>(context)->emplace();
                                     return fault::Decision{fault::Effect::fail_diagnostic_allocation};
                                 }
                                 return fault::Decision{};
                             }};
    const auto empty_indeterminate = [](const auto& result) {
        return !result && result.error().code == ErrorCode::indeterminate && result.error().message.empty();
    };

    current_case = "snapshot allocation failure before WAL arm and after WAL sync";
    const auto raw = raw_scenario(scratch, "snapshot-diagnostic-fixture", false);
    {
        auto file = take(SnapshotFile::open(raw.seed));
        auto next = raw.next;
        const auto rejected = [&] {
            const AllocationFailure failure;
            return file->commit(next.payload, next.generation);
        }();
        require(!rejected && rejected.error().code == ErrorCode::limit && rejected.error().message.empty() &&
                    same(take(file->read()), raw.old) && std::filesystem::file_size(wal_path(raw.seed)) == 0,
                "failed borrowed preparation preserves the healthy owner and empty WAL");
        const auto blocked = [&] {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->commit_owned(std::move(next));
            const auto snapshot = file->read();
            const auto layout = file->layout();
            const auto retry = file->commit_owned(std::move(next));
            return empty_indeterminate(outcome) && empty_indeterminate(snapshot) &&
                   empty_indeterminate(layout) && empty_indeterminate(retry);
        }();
        const bool fired = exhausted.has_value();
        exhausted.reset();
        require(fired && blocked && same(next, raw.next),
                "the armed commit and later guards report indeterminate without consuming the owned input");
    }
    verify_scenario(raw.seed, raw, Expected::next);

    current_case = "same-extent borrowed commit keeps the cache through prepared and poisoned states";
    auto borrowed = raw.next;
    ++borrowed.generation;
    borrowed.payload.back() ^= std::byte{1};
    const auto expected = borrowed;
    {
        auto file = take(SnapshotFile::open(raw.seed));
        const auto rejected = [&] {
            const AllocationFailure failure;
            return file->commit(borrowed.payload, borrowed.generation);
        }();
        require(!rejected && rejected.error().code == ErrorCode::limit && same(borrowed, expected) &&
                    same(take(file->read()), raw.next) && std::filesystem::file_size(wal_path(raw.seed)) == 0,
                "failed page discovery preserves the borrowed input and healthy cache");
        const auto blocked = [&] {
            const fault::ObserverScope scope(observer);
            const auto outcome = file->commit(borrowed.payload, borrowed.generation);
            const auto read = file->read();
            const auto retry = file->commit(borrowed.payload, borrowed.generation);
            return empty_indeterminate(outcome) && empty_indeterminate(read) && empty_indeterminate(retry);
        }();
        const bool fired = exhausted.has_value();
        exhausted.reset();
        require(fired && blocked && same(borrowed, expected),
                "a borrowed commit fault preserves its input and poisons cache access");
    }
    static_cast<void>(verify_raw(raw.seed, raw.next, expected, Expected::next));

    current_case = "SQL commit diagnostic allocation failure after WAL sync";
    const auto sql = database_scenario(scratch, "database-diagnostic-fixture");
    {
        auto database = take(glifistore::Database::open(sql.seed));
        auto reader = take(database.begin_transaction());
        auto transaction = prepare_database_commit(database);
        const auto blocked = [&] {
            const fault::ObserverScope scope(observer);
            const auto outcome = transaction.commit();
            const auto selected = database.query("SELECT id FROM entries");
            const auto started = database.begin_transaction();
            const auto reader_commit = reader.commit();
            return empty_indeterminate(outcome) && empty_indeterminate(selected) &&
                   empty_indeterminate(started) && empty_indeterminate(reader_commit);
        }();
        const bool fired = exhausted.has_value();
        exhausted.reset();
        const auto terminal = transaction.query("SELECT id FROM entries");
        require(fired && blocked && !terminal && terminal.error().code == ErrorCode::closed,
                "the indeterminate storage result invalidates the database and ends the writer");
    }
    verify_scenario(sql.seed, sql, Expected::next);
}

/// Checks that point commit shares main synchronization with the first target root.
void fixed_width_point_recovery(const Scratch& scratch) {
    using glifistore::Database;
    current_case = "fixed-width point recovery";
    const auto seed = scratch.path("fixed-point-seed");
    const auto oracle = scratch.path("fixed-point-complete-encode");
    const auto path = scratch.path("fixed-point-interrupted");
    {
        auto database = take(Database::open(seed));
        take(database.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO entries VALUES (1, 10), (2, 20)"));
    }
    const auto old = raw_snapshot(seed);
    copy_pair(seed, oracle);
    {
        auto database = take(Database::open(oracle));
        take(database.execute("UPDATE entries SET amount = 99 WHERE id <= 1"));
    }
    const auto expected = raw_snapshot(oracle);

    const auto point_commit = [&path](Trace& trace) -> glifistore::Result<void> {
        auto database = take(Database::open(path));
        auto transaction = take(database.begin_transaction());
        take(transaction.execute("UPDATE entries SET amount = 99 WHERE id = 1"));
        fault::Observer observer{&trace, Trace::observe};
        const fault::ObserverScope scope(observer);
        return transaction.commit();
    };
    copy_pair(seed, path);
    Trace recorded;
    success(point_commit(recorded));
    require(!recorded.overflow && same(raw_snapshot(path), expected),
            "point commit equals the complete encoding byte-for-byte");

    auto events = std::span(recorded.events).first(recorded.count);
    const auto syncs = std::ranges::count_if(events, [](const Record& event) {
        return event.operation == fault::Operation::sync && event.boundary == fault::Boundary::before;
    });
    const auto first_root = std::ranges::find_if(events, [](const Record& event) {
        return !event.wal && event.operation == fault::Operation::write &&
               event.boundary == fault::Boundary::before && event.offset < kDataOffset;
    });
    const auto first_main_sync = std::ranges::find_if(events, [](const Record& event) {
        return !event.wal && event.operation == fault::Operation::sync &&
               event.boundary == fault::Boundary::before;
    });
    require(syncs == 4 && first_root < first_main_sync && first_main_sync != events.end(),
            "point commit shares main synchronization with the first target root");
    const auto first_apply = std::ranges::find_if(events, [](const Record& event) {
        return !event.wal && event.operation == fault::Operation::write &&
               event.boundary == fault::Boundary::before;
    });
    require(first_apply != events.end(), "point commit reaches main write after WAL sync");
    copy_pair(seed, path);
    Trace faulted;
    faulted.target = static_cast<std::size_t>(first_apply - events.begin());
    faulted.action = Action::io;
    const auto interrupted = point_commit(faulted);
    require(faulted.fired && !interrupted && interrupted.error().code == ErrorCode::indeterminate,
            "failure applying the point image reports an indeterminate commit");
    static_cast<void>(verify_raw(path, old, expected, Expected::next));
    auto reopened = take(Database::open(path));
    auto rows = take(reopened.query("SELECT id, amount FROM entries ORDER BY id"));
    require(rows.rows.size() == 2 && take(rows.rows[0].get<std::int64_t>(0)).get() == 1 &&
                take(rows.rows[0].get<std::int64_t>(1)).get() == 99 &&
                take(rows.rows[1].get<std::int64_t>(0)).get() == 2 &&
                take(rows.rows[1].get<std::int64_t>(1)).get() == 20,
            "point WAL replay reopens with exactly the expected SQL values");
    std::cout << "fixed-width point recovery: sync_requests=" << syncs
              << ", verified exact complete-encode payload after apply failure\n";
}

/// Checks that partial point batch apply leaves an indeterminate commit.
void point_batch_recovery(const Scratch& scratch) {
    using glifistore::Database;
    current_case = "fixed-width point batch recovery";
    const auto seed = scratch.path("point-batch-seed");
    const auto oracle = scratch.path("point-batch-complete-encode");
    const auto path = scratch.path("point-batch-interrupted");
    constexpr std::size_t kRows = 2000;
    constexpr std::size_t kStride = 18;
    {
        auto database = take(Database::open(seed));
        take(database.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, value BIGINT NOT NULL)"));
        std::string sql = "INSERT INTO entries VALUES (1, 0)";
        for (std::size_t id = 2; id <= kRows; ++id) {
            sql += ", (" + std::to_string(id) + ", 0)";
        }
        take(database.execute(sql));
    }
    const auto old = raw_snapshot(seed);
    require(old.payload.size() >= kRows * kStride, "row suffix fits payload");
    const auto row_start = old.payload.size() - kRows * kStride;
    std::size_t crossing = 0;
    for (std::size_t index = 0; index + 1 < kRows; ++index) {
        const auto offset = row_start + index * kStride + 10;
        if (offset % kPageBytes > kPageBytes - 8) {
            crossing = index + 1;
            break;
        }
    }
    require(crossing != 0, "a fixed-width value straddles two pages");
    const auto first = std::to_string(crossing);
    const auto last = std::to_string(kRows);
    copy_pair(seed, oracle);
    {
        auto database = take(Database::open(oracle));
        take(database.execute("UPDATE entries SET value = -99 WHERE id = " + first + " OR id = " + last));
    }
    const auto expected = raw_snapshot(oracle);

    const auto commit_batch = [&](Trace& trace) -> glifistore::Result<void> {
        auto database = take(Database::open(path));
        auto transaction = take(database.begin_transaction());
        take(transaction.execute("UPDATE entries SET value = -98 WHERE id = " + first));
        take(transaction.execute("UPDATE entries SET value = -99 WHERE id = " + last));
        take(transaction.execute("UPDATE entries SET value = value - 1 WHERE id = " + first));
        fault::Observer observer{&trace, Trace::observe};
        const fault::ObserverScope scope(observer);
        return transaction.commit();
    };
    copy_pair(seed, path);
    Trace recorded;
    success(commit_batch(recorded));
    require(!recorded.overflow && same(raw_snapshot(path), expected),
            "coalesced batch with a straddled field equals the complete canonical encoder");

    const auto events = std::span(recorded.events).first(recorded.count);
    const auto first_apply = std::ranges::find_if(events, [](const Record& event) {
        return !event.wal && event.operation == fault::Operation::write &&
               event.boundary == fault::Boundary::before && event.offset >= kDataOffset;
    });
    require(first_apply != events.end(), "batch applies main images after WAL sync");
    copy_pair(seed, path);
    Trace interrupted;
    interrupted.target = static_cast<std::size_t>(first_apply - events.begin());
    interrupted.action = Action::prefix_io;
    interrupted.prefix = 9;
    const auto failure = commit_batch(interrupted);
    require(interrupted.fired && !failure && failure.error().code == ErrorCode::indeterminate,
            "partial point batch apply leaves an indeterminate commit");
    static_cast<void>(verify_raw(path, old, expected, Expected::next));
    std::cout << "Fixed-width point batch recovery matched the complete encoder after a partial write\n";
}

/// Records the bounded sequence of recovery I/O events for replay cuts.
void run_recovery(const std::filesystem::path& path, Trace& trace) {
    fault::Observer observer{&trace, Trace::observe};
    glifistore::Result<std::unique_ptr<SnapshotFile>> result;
    {
        const fault::ObserverScope scope(observer);
        result = SnapshotFile::open(path);
    }
    require(!trace.overflow, "bounded recovery trace did not overflow");
    if (trace.action == Action::record) {
        take(std::move(result));
    } else {
        require(trace.fired && !result && result.error().code == ErrorCode::io,
                "injected recovery failure returns no usable handle and its I/O error");
    }
}

/// Opens and locks an existing fixture to read one raw root slot.
std::array<std::byte, kPageBytes> read_root(const std::filesystem::path& path, std::uint64_t slot) {
    glifistore::vfs::detail::NativeFile file;
    require(!take(file.open(path)), "root fixture already exists");
    success(file.lock());
    std::array<std::byte, kPageBytes> bytes{};
    success(file.read(slot * kPageBytes, bytes));
    return bytes;
}

/// Checks that retry against the existing WAL still requires namespace binding before any write.
void wal_namespace_retry(const Scratch& scratch) {
    current_case = "WAL namespace binding after interrupted sidecar creation";
    const auto path = scratch.path("wal-namespace-retry");
    const auto wal = wal_path(path);
    take(SnapshotFile::open(path)).reset();
    const auto left = read_root(path, 0);
    const auto right = read_root(path, 1);
    require(std::filesystem::remove(wal), "remove the owned empty fixture WAL");

    Trace initial;
    initial.target = 2;
    initial.action = Action::io;
    run_recovery(path, initial);
    require(initial.count == 3 && initial.events[1].wal &&
                initial.events[1].operation == fault::Operation::sync &&
                initial.events[1].boundary == fault::Boundary::after && initial.events[2].wal &&
                initial.events[2].operation == fault::Operation::sync_parent &&
                initial.events[2].boundary == fault::Boundary::before && std::filesystem::file_size(wal) == 0,
            "a newly created empty WAL remains visible when its directory request fails");

    Trace retry;
    retry.target = 0;
    retry.action = Action::io;
    run_recovery(path, retry);
    require(retry.count == 1 && retry.events[0].wal &&
                retry.events[0].operation == fault::Operation::sync_parent &&
                retry.events[0].boundary == fault::Boundary::before,
            "retry against the existing WAL still requires namespace binding before any write");
    require(read_root(path, 0) == left && read_root(path, 1) == right &&
                std::filesystem::file_size(path) == kDataOffset && std::filesystem::file_size(wal) == 0,
            "failed binding keeps both file contents unchanged");

    Trace success_trace;
    run_recovery(path, success_trace);
    require(success_trace.count == 2 && success_trace.events[1].wal &&
                success_trace.events[1].operation == fault::Operation::sync_parent &&
                success_trace.events[1].boundary == fault::Boundary::after &&
                same(raw_snapshot(path), Snapshot{}),
            "successful directory request admits the exact generation-zero checkpoint");
    std::cout << "Legacy WAL namespace retry binds an existing sidecar before writable admission\n";
}

/// Checks that the distinct main images and aliased WAL keep their exact bytes.
void exclusive_wal_open(const Scratch& scratch) {
    current_case = "Legacy exclusive WAL handle across aliases";
    const auto primary = scratch.path("primary-wal-owner");
    const auto alias = scratch.path("aliased-wal-owner");
    take(SnapshotFile::open(primary)).reset();
    take(SnapshotFile::open(alias)).reset();
    const auto first_left = read_root(primary, 0);
    const auto first_right = read_root(primary, 1);
    const auto alias_left = read_root(alias, 0);
    const auto alias_right = read_root(alias, 1);
    require(std::filesystem::remove(wal_path(alias)), "remove owned WAL fixture");
    std::filesystem::create_hard_link(wal_path(primary), wal_path(alias));
    auto first = take(SnapshotFile::open(primary));
    Trace trace;
    fault::Observer observer{&trace, Trace::observe};
    {
        const fault::ObserverScope scope(observer);
        const auto next = SnapshotFile::open(alias);
        require(!next && next.error().code == ErrorCode::busy,
                "different main cannot admit a WAL owned through an alias");
    }
    require(trace.count == 0 && same(take(first->read()), Snapshot{}),
            "the contender leaves before binding or mutating either file");
    first.reset();
    require(same(raw_snapshot(alias), Snapshot{}), "released WAL admits the second main");
    require(read_root(primary, 0) == first_left && read_root(primary, 1) == first_right &&
                read_root(alias, 0) == alias_left && read_root(alias, 1) == alias_right &&
                std::filesystem::file_size(primary) == kDataOffset &&
                std::filesystem::file_size(alias) == kDataOffset &&
                std::filesystem::file_size(wal_path(primary)) == 0 &&
                std::filesystem::file_size(wal_path(alias)) == 0,
            "the distinct main images and aliased WAL keep their exact bytes");
    std::cout << "Legacy WAL ownership admission preserves a shared empty sidecar\n";
}

/// Checks retry against a visible valid pager still needs directory binding.
void pager_namespace_retry(const Scratch& scratch) {
    using glifistore::storage::PageFile;
    current_case = "Foundation pager namespace binding after interrupted creation";
    const auto path = scratch.path("pager-namespace-retry");
    const auto open = [&](Trace& trace) {
        fault::Observer observer{&trace, Trace::observe};
        const fault::ObserverScope scope(observer);
        return PageFile::open(path, 4096, 8);
    };
    const auto require_directory_boundary = [](const Trace& trace, std::size_t ordinal) {
        require(!trace.overflow && trace.count == ordinal + 1 && trace.fired &&
                    trace.events[ordinal].operation == fault::Operation::sync_parent &&
                    trace.events[ordinal].boundary == fault::Boundary::before,
                "injected error occurs at the checked parent directory request");
    };

    Trace initial;
    initial.target = 6;
    initial.action = Action::io;
    const auto create = open(initial);
    require(!create && create.error().code == ErrorCode::io,
            "failed directory request yields no newly created pager owner");
    require_directory_boundary(initial, initial.target);
    require(initial.events[5].operation == fault::Operation::sync &&
                initial.events[5].boundary == fault::Boundary::after &&
                std::filesystem::file_size(path) == kDataOffset,
            "allocation maps remain visible after the completed file sync");
    const auto left = read_root(path, 0);
    const auto right = read_root(path, 1);
    require(left == right, "both initial allocation maps are exact peers");

    Trace retry;
    retry.target = 0;
    retry.action = Action::io;
    const auto existing = open(retry);
    require(!existing && existing.error().code == ErrorCode::io,
            "retry against a visible valid pager still needs directory binding");
    require_directory_boundary(retry, retry.target);
    require(read_root(path, 0) == left && read_root(path, 1) == right &&
                std::filesystem::file_size(path) == kDataOffset,
            "retry does not modify either allocation map");

    Trace admitted;
    auto pager = take(open(admitted));
    require(admitted.count == 2 && admitted.events[1].operation == fault::Operation::sync_parent &&
                admitted.events[1].boundary == fault::Boundary::after && pager->page_count() == 0,
            "successful binding admits the original empty pager");
    require(take(pager->allocate()) == 1, "allocation can proceed after successful binding");
    std::cout << "Foundation pager directory retry rejects both injected I/O failures before admission\n";
}

/// Checks reopen derives allocation from the selected durable generation.
void pager_allocation_publication_cuts(const Scratch& scratch) {
    using glifistore::storage::PageFile;
    current_case = "Foundation pager allocation-map publication failures";
    const auto is_indeterminate = [](const auto& result) {
        return !result && result.error().code == ErrorCode::indeterminate;
    };
    for (const bool first_slot_published : {false, true}) {
        const auto path = scratch.path(first_slot_published ? "pager-one-root-written" : "pager-old-roots");
        take(PageFile::open(path, 4096, 8)).reset();
        const auto old = read_root(path, 0);
        auto pager = take(PageFile::open(path, 4096, 8));
        Trace trace;
        // Record header, record payload and data sync complete before either map write.
        trace.target = first_slot_published ? 10 : 6;
        trace.action = Action::io;
        fault::Observer observer{&trace, Trace::observe};
        {
            const fault::ObserverScope scope(observer);
            require(is_indeterminate(pager->allocate()),
                    "failure during map publication reports indeterminate");
        }
        require(trace.fired && trace.events[trace.target].operation == fault::Operation::write &&
                    trace.events[trace.target].boundary == fault::Boundary::before &&
                    trace.events[trace.target].offset == (first_slot_published ? 0 : kPageBytes),
                "write and synchronize the generation-selected slot before its peer");
        require(pager->page_count() == 0 && is_indeterminate(pager->allocate()) &&
                    is_indeterminate(pager->read(1)),
                "poisoned owner retains last acknowledged count and rejects reuse");
        pager.reset();
        require(read_root(path, 0) == old && (read_root(path, 1) != old) == first_slot_published,
                "allocation supersedes only the previously synchronized metadata slot");
        pager = take(PageFile::open(path, 4096, 8));
        require(pager->page_count() == (first_slot_published ? 1U : 0U),
                "reopen derives allocation from the selected durable generation");
        require(take(pager->allocate()) == (first_slot_published ? 2U : 1U),
                "post-reopen allocation includes exactly the selected bits");
    }

    const auto path = scratch.path("pager-deallocate-one-root-written");
    auto pager = take(PageFile::open(path, 4096, 8));
    require(take(pager->allocate()) == 1, "deallocation witness starts with one allocated record");
    pager.reset();
    const auto old = read_root(path, 1);
    pager = take(PageFile::open(path, 4096, 8));
    Trace trace;
    trace.target = 4;
    trace.action = Action::io;
    fault::Observer observer{&trace, Trace::observe};
    {
        const fault::ObserverScope scope(observer);
        require(is_indeterminate(pager->deallocate(1)),
                "deallocation publication failure reports indeterminate");
    }
    require(trace.fired && trace.events[trace.target].operation == fault::Operation::write &&
                trace.events[trace.target].boundary == fault::Boundary::before &&
                trace.events[trace.target].offset == kPageBytes && pager->page_count() == 1 &&
                is_indeterminate(pager->deallocate(1)),
            "deallocation poisons the owner without adopting its staged removal");
    pager.reset();
    require(read_root(path, 0) != old && read_root(path, 1) == old,
            "only the synchronized successor slot records the removal");
    pager = take(PageFile::open(path, 4096, 8));
    require(pager->page_count() == 0 && !pager->read(1) && take(pager->allocate()) == 1,
            "reopen admits the durable free bit before reuse");
    std::cout << "Foundation pager publication failures preserve live authority and rebuild free bits\n";
}

/// Exhausts the error diagnostic after completed pager I/O and checks live rejection and reopen state.
void pager_mutation_diagnostic_failure(const Scratch& scratch) {
    using glifistore::storage::PageFile;
    enum class Mutation { allocate, deallocate, write, sync };

    struct Cut {
        std::string_view name;
        Mutation mutation;
        std::size_t target;
        fault::Operation operation;
        std::uint64_t reopened_count;
    };

    // Cut after the first allocation-map sync, the record payload write, or the explicit sync.
    constexpr std::array cuts{
        Cut{"allocate", Mutation::allocate, 9, fault::Operation::sync, 2},
        Cut{"deallocate", Mutation::deallocate, 3, fault::Operation::sync, 0},
        Cut{"write", Mutation::write, 3, fault::Operation::write, 1},
        Cut{"sync", Mutation::sync, 1, fault::Operation::sync, 1},
    };
    const auto is_indeterminate = [](const auto& result) {
        return !result && result.error().code == ErrorCode::indeterminate;
    };
    constexpr std::uint32_t kPagerBytes = 4096;
    std::array<std::byte, kPagerBytes> payload{};
    payload.front() = std::byte{0x42};
    for (const auto& cut : cuts) {
        current_case = "Foundation pager diagnostic allocation failure after " + std::string(cut.name);
        const auto path = scratch.path("pager-diagnostic-" + std::string(cut.name));
        auto pager = take(PageFile::open(path, kPagerBytes, 8));
        require(take(pager->allocate()) == 1, "start with one acknowledged allocation");
        Trace trace;
        trace.target = cut.target;
        trace.action = Action::diagnostic_allocation_failure;
        fault::Observer observer{&trace, Trace::observe};
        const auto check_result = [&](const auto& result) {
            require(is_indeterminate(result) && result.error().message.empty(),
                    "the failed diagnostic returns indeterminate without allocating a message");
        };
        {
            const fault::ObserverScope scope(observer);
            const auto short_write = pager->write(1, std::span(payload).first(kPagerBytes - 1));
            const auto invalid_page = pager->deallocate(0);
            require(!short_write && short_write.error().code == ErrorCode::invalid_argument &&
                        !invalid_page && invalid_page.error().code == ErrorCode::invalid_argument &&
                        pager->page_count() == 1 && trace.count == 0,
                    "reject invalid mutations before any native I/O");
            switch (cut.mutation) {
            case Mutation::allocate:
                check_result(pager->allocate());
                break;
            case Mutation::deallocate:
                check_result(pager->deallocate(1));
                break;
            case Mutation::write:
                check_result(pager->write(1, payload));
                break;
            case Mutation::sync:
                check_result(pager->sync());
                break;
            }
            require(trace.fired && trace.count == cut.target + 1 &&
                        trace.events[cut.target].operation == cut.operation &&
                        trace.events[cut.target].boundary == fault::Boundary::after,
                    "stop immediately after the selected completed native I/O");
            require(pager->page_count() == 1 && is_indeterminate(pager->read(1)) &&
                        is_indeterminate(pager->allocate()) && is_indeterminate(pager->deallocate(1)) &&
                        is_indeterminate(pager->write(0, payload)) && is_indeterminate(pager->sync()) &&
                        trace.count == cut.target + 1,
                    "retain the acknowledged map and reject every later operation before native I/O");
        }
        pager.reset();
        pager = take(PageFile::open(path, kPagerBytes, 8));
        require(pager->page_count() == cut.reopened_count, "reopen selects the completed map publication");
        if (cut.mutation == Mutation::write) {
            require(std::ranges::equal(take(pager->read(1)), payload), "reopen reads the completed record");
        }
    }
}

/// Finds the first main-file root write and requires slot one.
std::size_t first_root_write(const Trace& trace) {
    const auto events = std::span(trace.events).first(trace.count);
    const auto first = std::ranges::find_if(events, [](const Record& event) {
        return !event.wal && event.operation == fault::Operation::write &&
               event.boundary == fault::Boundary::before && event.offset < kDataOffset;
    });
    require(first != events.end() && first->offset == kPageBytes,
            "first root write replaces slot one and preserves the sole matching root in slot zero");
    return static_cast<std::size_t>(first - events.begin());
}

/// Checks that commit cut preserves the exact old matching root.
void degraded_root_cuts(const Scratch& scratch) {
    const auto seed = scratch.path("one-matching-root");
    const auto degraded = scratch.path("degraded-root-seed");
    const auto interrupted = scratch.path("degraded-root-interrupted");
    const auto replay = scratch.path("degraded-root-replay");
    Scenario scenario;
    scenario.old = {1, payload(8 * 1024, 19)};
    scenario.next = {2, payload(40 * 1024, 107)};
    take(SnapshotFile::open(seed)).reset();
    const auto older_peer = read_root(seed, 1);
    success(take(SnapshotFile::open(seed))->commit(scenario.old.payload, scenario.old.generation));
    const auto anchor = read_root(seed, 0);

    for (const bool invalid_peer : {false, true}) {
        current_case = invalid_peer ? "invalid-root-peer cut" : "older-root-peer cut";
        auto peer = older_peer;
        if (invalid_peer) {
            peer.front() ^= std::byte{1};
        }
        copy_pair(seed, degraded);
        {
            glifistore::vfs::detail::NativeFile file;
            require(!take(file.open(degraded)), "degraded root fixture already exists");
            success(file.lock());
            success(file.write(kPageBytes, peer));
            success(file.sync());
        }

        copy_pair(degraded, interrupted);
        Trace commit_baseline;
        run_commit(interrupted, scenario, commit_baseline);
        Trace commit_cut;
        commit_cut.target = first_root_write(commit_baseline);
        commit_cut.action = Action::prefix_io;
        commit_cut.prefix = 17;
        copy_pair(degraded, interrupted);
        run_commit(interrupted, scenario, commit_cut);
        require(read_root(interrupted, 0) == anchor, "commit cut preserves the exact old matching root");

        copy_pair(interrupted, replay);
        Trace recovery_baseline;
        run_recovery(replay, recovery_baseline);
        const auto& bound = recovery_baseline.events[1];
        const auto& wal_sync = recovery_baseline.events[2];
        require(
            recovery_baseline.count > 2 && bound.wal && bound.operation == fault::Operation::sync_parent &&
                bound.boundary == fault::Boundary::after && wal_sync.wal &&
                wal_sync.operation == fault::Operation::sync && wal_sync.boundary == fault::Boundary::before,
            "recovery binds the namespace and syncs the validated WAL before main mutation");
        static_cast<void>(verify_raw(replay, scenario.old, scenario.next, Expected::next));

        Trace sync_cut;
        sync_cut.target = 2;
        sync_cut.action = Action::io;
        copy_pair(interrupted, replay);
        run_recovery(replay, sync_cut);
        require(sync_cut.count == 3 && read_root(replay, 0) == anchor,
                "failed replay WAL sync occurs before any main mutation");
        static_cast<void>(verify_raw(replay, scenario.old, scenario.next, Expected::next));

        Trace recovery_cut;
        recovery_cut.target = first_root_write(recovery_baseline);
        recovery_cut.action = Action::prefix_io;
        recovery_cut.prefix = 17;
        copy_pair(interrupted, replay);
        run_recovery(replay, recovery_cut);
        require(read_root(replay, 0) == anchor, "recovery cut preserves the exact old matching root");
        static_cast<void>(verify_raw(replay, scenario.old, scenario.next, Expected::next));
    }
    std::cout << "degraded root cuts: older and invalid peers preserve the matching root during commit and "
                 "replay\n";
}

/// Flips and verifies one byte in the framed portion of the main file.
void corrupt_framed_main_byte(const std::filesystem::path& path, const Scenario& scenario) {
    constexpr std::size_t index = 23;
    require(scenario.next.payload.size() > index, "repair fixture has the framed target byte");
    const std::array changed{scenario.next.payload[index] ^ std::byte{1}};
    glifistore::vfs::detail::NativeFile file;
    require(!take(file.open(path)), "repair fixture already exists");
    success(file.lock());
    success(file.write(kDataOffset + index, changed));
    success(file.sync());
    std::array<std::byte, 1> observed{};
    success(file.read(kDataOffset + index, observed));
    require(observed == changed && observed[0] != scenario.next.payload[index],
            "same-generation replay starts from an actually changed framed main byte");
}

/// Selects interrupted commit states and injects faults at recovery I/O boundaries.
void recovery_campaign(const std::filesystem::path& executable, const Scratch& scratch,
                       const Scenario& scenario, CampaignPartition& partition, Counters& counts) {
    std::array<std::size_t, 3> targets{kNoTarget, kNoTarget, kNoTarget};
    for (std::size_t ordinal = 0; ordinal < scenario.trace.count; ++ordinal) {
        const auto& event = scenario.trace.events[ordinal];
        if (event.boundary != fault::Boundary::before) {
            continue;
        }
        if (!event.wal && event.operation == fault::Operation::write && targets[0] == kNoTarget) {
            targets[0] = ordinal; // A complete successor WAL, before any main publication.
        }
        if (event.wal && event.operation == fault::Operation::resize) {
            targets[1] = ordinal; // Last resize: mirrored new roots, complete same-generation WAL.
        }
        if (event.wal && event.operation == fault::Operation::write && event.requested == kWalFooterBytes &&
            event.offset >= kWalHeaderBytes) {
            targets[2] = ordinal; // Incomplete WAL without its footer.
        }
    }
    for (std::size_t kind = 0; kind < 4; ++kind) {
        const auto target = targets[kind == 3 ? 1 : kind];
        require(target != kNoTarget, "recovery fixture preparation cut exists");
        const auto seed = scratch.path("recovery-" + std::to_string(kind));
        copy_pair(scenario.seed, seed);
        Trace prepare;
        prepare.target = target;
        prepare.action = Action::io;
        if (kind == 1) {
            fail_owned_commit_at_retirement(seed, scenario, prepare);
        } else {
            run_commit(seed, scenario, prepare);
        }
        if (kind == 3) {
            corrupt_framed_main_byte(seed, scenario);
        }
        const auto path = scratch.path("recovery-case");
        copy_pair(seed, path);
        Trace baseline;
        run_recovery(path, baseline);
        const auto expected = kind == 2 ? Expected::old : Expected::next;
        verify_raw(path, scenario.old, scenario.next, expected);
        require(baseline.count != 0, "prepared recovery actually mutates or synchronizes files");
        std::cout << "recovery image=" << kind << " boundary events=" << baseline.count << '\n';
        for (std::size_t ordinal = 0; ordinal < baseline.count; ++ordinal) {
            for (const auto action : {Action::io, Action::stop}) {
                if (!partition.includes_next()) {
                    continue;
                }
                current_case =
                    "recovery image=" + std::to_string(kind) + " ordinal=" + std::to_string(ordinal);
                copy_pair(seed, path);
                if (action == Action::stop) {
                    stop_child(executable, "recovery", path, scenario.name, ordinal, action, 0);
                    ++counts.stopped;
                } else {
                    Trace trace;
                    trace.target = ordinal;
                    trace.action = action;
                    run_recovery(path, trace);
                    ++counts.returned;
                }
                verify_raw(path, scenario.old, scenario.next, expected);
            }
            for (const auto prefix : prefixes(baseline.events[ordinal])) {
                for (const auto action : {Action::prefix_io, Action::prefix_stop}) {
                    if (!partition.includes_next()) {
                        continue;
                    }
                    current_case = "recovery image=" + std::to_string(kind) +
                                   " prefix ordinal=" + std::to_string(ordinal) +
                                   " bytes=" + std::to_string(prefix);
                    copy_pair(seed, path);
                    if (action == Action::prefix_stop) {
                        stop_child(executable, "recovery", path, scenario.name, ordinal, action, prefix);
                        ++counts.stopped;
                    } else {
                        Trace trace;
                        trace.target = ordinal;
                        trace.action = action;
                        trace.prefix = prefix;
                        run_recovery(path, trace);
                        ++counts.returned;
                    }
                    ++counts.prefixes;
                    verify_raw(path, scenario.old, scenario.next, expected);
                }
            }
        }
    }
}

struct WriteBudget {
    std::uint64_t main_data_bytes = 0;
    std::uint64_t main_root_bytes = 0;
    std::uint64_t wal_bytes = 0;
    std::size_t data_pages = 0;
    std::size_t roots = 0;
};

/// Totals checked root, data and WAL write requests from a bounded trace.
WriteBudget write_budget(const Trace& trace) {
    require(!trace.overflow, "successful write-budget trace stays within its fixed buffer");
    WriteBudget budget;
    auto add = [](std::uint64_t& total, std::uint64_t bytes) {
        require(bytes <= std::numeric_limits<std::uint64_t>::max() - total,
                "logical requested-byte counter does not overflow");
        total += bytes;
    };
    for (std::size_t index = 0; index < trace.count; ++index) {
        const auto& event = trace.events[index];
        if (event.operation != fault::Operation::write || event.boundary != fault::Boundary::before) {
            continue;
        }
        if (event.wal) {
            add(budget.wal_bytes, event.requested);
        } else if (event.offset >= kDataOffset) {
            require((event.offset - kDataOffset) % kPageBytes == 0 && event.requested == kPageBytes,
                    "data writes request complete fixed-address pages");
            add(budget.main_data_bytes, event.requested);
            ++budget.data_pages;
        } else {
            require((event.offset == 0 || event.offset == kPageBytes) && event.requested == kPageBytes,
                    "root writes request complete root slots");
            add(budget.main_root_bytes, event.requested);
            ++budget.roots;
        }
    }
    return budget;
}

/// Checks two full root writes, an unchanged main extent and an empty WAL.
void verify_common_budget(const std::filesystem::path& path, std::uintmax_t before,
                          const WriteBudget& budget) {
    require(budget.roots == 2 && budget.main_root_bytes == 2 * kPageBytes,
            "successful commit writes exactly two root slots");
    require(std::filesystem::file_size(path) == before, "fixed-length update does not grow main extent");
    require(std::filesystem::file_size(wal_path(path)) == 0, "successful budget commit retires WAL");
    require(before < 5 * 1024 * 1024, "retained budget pair stays below 5 MiB after setup");
}

/// Checks that large budget fixture reopens with the exact target generation and bytes.
void raw_write_budgets(const Scratch& scratch) {
    for (const auto bytes :
         {std::size_t{64 * 1024}, std::size_t{1024 * 1024}, std::size_t{4 * 1024 * 1024}}) {
        current_case = "raw write budget bytes=" + std::to_string(bytes);
        const auto path = scratch.path("raw-budget");
        auto next = payload(bytes, 71);
        Trace trace;
        std::uintmax_t before = 0;
        {
            auto file = take(SnapshotFile::open(path));
            success(file->commit(next, 1));
            before = std::filesystem::file_size(path);
            next[bytes / 2 + 17] ^= std::byte{1};
            fault::Observer observer{&trace, Trace::observe};
            {
                const fault::ObserverScope scope(observer);
                success(file->commit(next, 2));
            }
        }
        const auto budget = write_budget(trace);
        require(budget.data_pages == 1 && budget.main_data_bytes == kPageBytes &&
                    budget.wal_bytes == kWalHeaderBytes + kWalFrameBytes + kWalFooterBytes,
                "one changed byte writes one data page and one WAL frame at every payload size");
        verify_common_budget(path, before, budget);
        for (unsigned reopened = 0; reopened < 2; ++reopened) {
            const auto observed = raw_snapshot(path);
            require(observed.generation == 2 && observed.payload == next,
                    "large budget fixture reopens with the exact target generation and bytes");
        }
        std::cout << "raw write budget payload=" << bytes << " main_data=" << budget.main_data_bytes
                  << " main_roots=" << budget.main_root_bytes << " wal=" << budget.wal_bytes
                  << " main_growth=0; logical requested bytes\n";
        remove_pair(path);
    }
}

/// Checks that poison rejects layout, page reads and retries without writing the buffer.
void run_page_images(const std::filesystem::path& path, Trace& trace) {
    auto file = take(SnapshotFile::open(path));
    std::array<std::byte, kPageBytes> first{};
    std::array<std::byte, kPageBytes> unchanged{};
    std::array<std::byte, kPageBytes> last{};
    success(file->read_page(0, 1, first));
    success(file->read_page(1, 1, unchanged));
    success(file->read_page(3, 1, last));
    first[2] ^= std::byte{0x15};
    last[6] ^= std::byte{0x76};
    const std::array page_updates{SnapshotPageUpdate{0, first}, SnapshotPageUpdate{1, unchanged},
                                  SnapshotPageUpdate{3, last}};
    fault::Observer observer{&trace, Trace::observe};
    const auto result = [&]() {
        const fault::ObserverScope scope(observer);
        return file->commit_page_images(page_updates, 2);
    }();
    if (!trace.fired) {
        success(result);
        return;
    }

    require(!result && result.error().code == ErrorCode::indeterminate,
            "armed same-extent write reports indeterminate");
    const auto layout = file->layout();
    std::array<std::byte, kPageBytes> destination;
    destination.fill(std::byte{0xa3});
    const auto read = file->read_page(0, 1, destination);
    const auto retry = file->commit_page_images(page_updates, 2);
    require(!layout && layout.error().code == ErrorCode::indeterminate && !read &&
                read.error().code == ErrorCode::indeterminate && !retry &&
                retry.error().code == ErrorCode::indeterminate &&
                std::ranges::all_of(destination, [](auto byte) { return byte == std::byte{0xa3}; }),
            "poison rejects layout, page reads and retries without writing the buffer");
}

/// Checks pre-arm rejection and recovery cuts for same-extent page images.
void same_extent_page_images_faults(const std::filesystem::path& executable, const Scratch& scratch) {
    current_case = "same-extent page images";
    const auto seed = scratch.path("sparse-page-seed");
    const auto path = scratch.path("sparse-page-case");
    const auto original = payload(3 * kPageBytes + 7, 45);
    {
        auto file = take(SnapshotFile::open(seed));
        success(file->commit(original, 1));
        Trace trace;
        fault::Observer observer{&trace, Trace::observe};
        {
            const fault::ObserverScope scope(observer);
            std::array<std::byte, kPageBytes> image{};
            success(file->read_page(0, 1, image));
            const std::array stale{SnapshotPageUpdate{0, image}};
            const auto wrong = file->commit_page_images(stale, 3);
            require(!wrong && wrong.error().code == ErrorCode::conflict, "stale batch rejected");
            const std::array bad{SnapshotPageUpdate{0, image}, SnapshotPageUpdate{0, image}};
            const auto duplicate = file->commit_page_images(bad, 2);
            require(!duplicate && duplicate.error().code == ErrorCode::invalid_argument,
                    "duplicate batch rejected as a pre-arm admission error");
        }
        require(trace.count == 0, "cached page reads and pre-arm batch rejects issue no native transfers");
    }
    auto target = original;
    target[2] ^= std::byte{0x15};
    target.back() ^= std::byte{0x76};
    copy_pair(seed, path);
    Trace baseline;
    run_page_images(path, baseline);
    const auto before = std::filesystem::file_size(seed);
    const auto written = write_budget(baseline);
    require(written.data_pages == 2 && written.main_data_bytes == 2 * kPageBytes &&
                written.wal_bytes == kWalHeaderBytes + 2 * kWalFrameBytes + kWalFooterBytes,
            "sparse batch writes exactly the two different page images");
    verify_common_budget(path, before, written);
    require(same(raw_snapshot(path), Snapshot{2, target}), "ordinary batch publishes exact target bytes");

    {
        auto file = take(SnapshotFile::open(path));
        std::array<std::byte, kPageBytes> image{};
        success(file->read_page(3, 2, image));
        const std::array unchanged{SnapshotPageUpdate{3, image}};
        Trace trace;
        fault::Observer observer{&trace, Trace::observe};
        {
            const fault::ObserverScope scope(observer);
            success(file->commit_page_images(unchanged, 3));
        }
        const auto no_op = write_budget(trace);
        require(no_op.data_pages == 0 && no_op.wal_bytes == kWalHeaderBytes + kWalFooterBytes &&
                    same(take(file->read()), Snapshot{3, target}),
                "unchanged image advances generation with zero frames");
        verify_common_budget(path, before, no_op);
    }

    const auto events = std::span(baseline.events).first(baseline.count);
    const auto first_apply = std::ranges::find_if(events, [](const Record& event) {
        return !event.wal && event.operation == fault::Operation::write &&
               event.boundary == fault::Boundary::before && event.offset >= kDataOffset;
    });
    require(first_apply != events.end(), "found first main data write for replay witness");
    const auto apply_ordinal = static_cast<std::size_t>(first_apply - events.begin());

    copy_pair(seed, path);
    Trace returned;
    returned.target = apply_ordinal;
    returned.action = Action::prefix_io;
    returned.prefix = 9;
    run_page_images(path, returned);
    require(returned.fired && same(raw_snapshot(path), Snapshot{2, target}) &&
                std::filesystem::file_size(wal_path(path)) == 0,
            "complete WAL replays exact target after partial returned main write");

    copy_pair(seed, path);
    stop_child(executable, "page-images", path, "", apply_ordinal, Action::prefix_stop, 9);
    require(same(raw_snapshot(path), Snapshot{2, target}) && std::filesystem::file_size(wal_path(path)) == 0,
            "complete WAL replays exact target after partial main process cut");
    std::cout << "Same-extent page images passed: two frames, zero-frame no-op, pre-arm preservation, "
                 "one returned partial write and one partial-write process cut\n";
}

/// Checks the paged writer syncs the complete WAL before applying the catalog root page.
void paged_catalog_publication_faults(const std::filesystem::path& executable, const Scratch& scratch) {
    using glifistore::Database;
    using glifistore::DatabaseOptions;
    current_case = "durable paged catalog";
    Scenario scenario;
    scenario.seed = scratch.path("paged-catalog-seed");
    scenario.database = true;
    scenario.old_rows = {{std::int64_t{1}, std::int64_t{10}, std::string("old")},
                         {std::int64_t{2}, std::int64_t{20}, std::string("steady")}};
    scenario.next_rows = {{std::int64_t{1}, std::int64_t{99}, std::string("new")},
                          {std::int64_t{2}, std::int64_t{20}, std::string("steady")},
                          {std::int64_t{3}, std::int64_t{30}, std::string("added")}};
    {
        auto database =
            take(Database::open(scenario.seed, DatabaseOptions{.enable_paged_bigint_rows = true}));
        take(database.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, amount BIGINT, label TEXT) "
                              "STORAGE ROW"));
        take(database.execute("INSERT INTO entries VALUES (1, 10, 'old'), (2, 20, 'steady')"));
    }
    scenario.old = raw_snapshot(scenario.seed);
    const auto path = scratch.path("paged-catalog-case");
    copy_pair(scenario.seed, path);
    run_commit(path, scenario, scenario.trace);
    scenario.next = raw_snapshot(path);

    constexpr std::string_view magic = "GSCAT002";
    const auto paged = [&](const Snapshot& snapshot) {
        return snapshot.payload.size() == 3 * kPageBytes &&
               std::ranges::equal(std::span(snapshot.payload).first(magic.size()),
                                  std::as_bytes(std::span(magic)));
    };
    require(paged(scenario.old) && paged(scenario.next) &&
                scenario.next.generation == scenario.old.generation + 1,
            "reopening without options keeps durable paged writes in one new generation");

    const auto verify_recovery = [&](Expected expected) {
        verify_scenario(path, scenario, expected);
        auto database = take(Database::open(path));
        constexpr std::string_view point_query = "SELECT id, amount, label FROM entries WHERE id = ?";
        const std::array<glifistore::Value, 1> first_key{std::int64_t{1}};
        const std::array<glifistore::Value, 1> inserted_key{std::int64_t{3}};
        const auto first = take(database.query(point_query, first_key));
        const auto inserted = take(database.query(point_query, inserted_key));
        const auto& rows = expected == Expected::old ? scenario.old_rows : scenario.next_rows;
        require(first.rows.size() == 1 && first.rows.front().values == rows.front(),
                "recovered point lookup follows the matching record generation");
        require(expected == Expected::old
                    ? inserted.rows.empty()
                    : inserted.rows.size() == 1 && inserted.rows.front().values == rows.back(),
                "recovered point lookup sees the added key exactly on the new side");
    };
    verify_recovery(Expected::next);
    const auto events = std::span(scenario.trace.events).first(scenario.trace.count);
    const auto footer = std::ranges::find_if(events, [](const Record& event) {
        return event.wal && event.operation == fault::Operation::write &&
               event.boundary == fault::Boundary::before && event.requested == kWalFooterBytes;
    });
    const auto wal_synced = std::ranges::find_if(events, [](const Record& event) {
        return event.wal && event.operation == fault::Operation::sync &&
               event.boundary == fault::Boundary::after;
    });
    const auto first_apply = std::ranges::find_if(events, [](const Record& event) {
        return !event.wal && event.operation == fault::Operation::write &&
               event.boundary == fault::Boundary::before && event.offset >= kDataOffset;
    });
    require(footer != events.end() && wal_synced != events.end() && first_apply != events.end() &&
                footer < wal_synced && wal_synced < first_apply && first_apply->offset == kDataOffset,
            "the paged writer syncs the complete WAL before applying the catalog root page");
    const auto footer_ordinal = static_cast<std::size_t>(footer - events.begin());
    const auto apply_ordinal = static_cast<std::size_t>(first_apply - events.begin());

    copy_pair(scenario.seed, path);
    stop_child(executable, "commit", path, "database", footer_ordinal, Action::stop, 0);
    verify_recovery(Expected::old);

    constexpr std::size_t kPartialCatalogBytes = 29;
    copy_pair(scenario.seed, path);
    stop_child(executable, "commit", path, "database", apply_ordinal, Action::prefix_stop,
               kPartialCatalogBytes);
    verify_recovery(Expected::next);

    copy_pair(scenario.seed, path);
    Trace returned;
    returned.target = apply_ordinal;
    returned.action = Action::prefix_io;
    returned.prefix = kPartialCatalogBytes;
    run_commit(path, scenario, returned);
    verify_recovery(Expected::next);
    std::cout << "Durable paged catalog passed: old at pre-footer cut, exact target after torn apply, "
                 "SQL point results and returned failure poison\n";
}

/// Checks that three records occupy separate pages and the fifth page is the index root.
void sparse_paged_catalog_publication_faults(const std::filesystem::path& executable,
                                             const Scratch& scratch) {
    using glifistore::Database;
    using glifistore::DatabaseOptions;
    using glifistore::Value;
    using glifistore::core::read_le;
    using glifistore::core::write_le;
    current_case = "sparse multipage catalog";
    Scenario scenario;
    scenario.seed = scratch.path("sparse-paged-seed");
    scenario.database = true;
    scenario.sparse_paged = true;
    {
        auto database =
            take(Database::open(scenario.seed, DatabaseOptions{.enable_paged_bigint_rows = true}));
        take(database.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL, "
                              "label TEXT NOT NULL) STORAGE ROW"));
        auto writer = take(database.begin_transaction());
        // The encoding and slot overhead make any two 8 KiB TEXT records exceed one record page.
        for (std::int64_t key = 1; key <= 3; ++key) {
            const std::string label(8 * 1024, static_cast<char>('a' + key));
            take(writer.execute("INSERT INTO entries VALUES (?, ?, ?)", key, 10 * key, label));
            scenario.old_rows.push_back({key, key * 10, label});
        }
        success(writer.commit());
    }

    scenario.old = raw_snapshot(scenario.seed);
    const auto old_bytes = std::span(scenario.old.payload);
    constexpr std::string_view magic = "GSCAT003";
    require(old_bytes.size() == 5 * kPageBytes &&
                std::ranges::equal(old_bytes.first(magic.size()), std::as_bytes(std::span(magic))) &&
                take(read_le<std::uint64_t>(old_bytes, 24)) == 5 &&
                take(read_le<std::uint32_t>(old_bytes, 36)) == 3,
            "three records occupy separate pages and the fifth page is the index root");
    scenario.next = scenario.old;
    ++scenario.next.generation;
    const auto next_bytes = std::span(scenario.next.payload);
    // The two generation fields are the catalog header and the nested schema header.
    for (const auto offset : {8U, 48U}) {
        require(take(read_le<std::uint64_t>(old_bytes, offset)) == scenario.old.generation,
                "the seed generations match their defined byte locations");
        success(write_le(next_bytes, offset, scenario.next.generation));
    }
    const auto replace_amount = [&](std::size_t page_index, std::uint64_t key, std::uint64_t amount) {
        const auto page = next_bytes.subspan(page_index * kPageBytes, kPageBytes);
        constexpr std::array tag{std::byte{'G'}, std::byte{'S'}, std::byte{'R'}, std::byte{'1'}};
        require(std::ranges::equal(page.first(tag.size()), tag) && take(read_le<std::uint16_t>(page, 4)) == 1,
                "each edited record page contains exactly one slot");
        const auto slot_offset = take(read_le<std::uint16_t>(page, 8));
        const auto slot_size = take(read_le<std::uint16_t>(page, 10));
        require(slot_offset <= page.size() && slot_size >= 18 && slot_size <= page.size() - slot_offset,
                "the independently located row lies inside the page");
        const auto row = page.subspan(slot_offset, slot_size);
        require(row[0] == std::byte{1} && row[9] == std::byte{1} &&
                    take(read_le<std::uint64_t>(row, 1)) == key &&
                    take(read_le<std::uint64_t>(row, 10)) == 10 * key,
                "the slot holds the original key and BIGINT value at their typed offsets");
        success(write_le(row, 10, amount));
        // A prefix reaches the changed BIGINT but stops inside its eight bytes.
        return static_cast<std::size_t>(slot_offset) + 14;
    };
    replace_amount(1, 1, 91);
    const auto last_prefix = replace_amount(3, 3, static_cast<std::uint64_t>(kSparseLastAmount));
    scenario.next_rows = scenario.old_rows;
    scenario.next_rows[0][1] = std::int64_t{91};
    scenario.next_rows[2][1] = kSparseLastAmount;

    const auto path = scratch.path("sparse-paged-case");
    copy_pair(scenario.seed, path);
    const auto main_size = std::filesystem::file_size(path);
    run_commit(path, scenario, scenario.trace);
    const auto budget = write_budget(scenario.trace);
    const auto events = std::span(scenario.trace.events).first(scenario.trace.count);
    const std::array expected_pages{kDataOffset, kDataOffset + kPageBytes, kDataOffset + 3 * kPageBytes};
    std::vector<std::uint64_t> changed_pages;
    for (const auto& event : events) {
        if (!event.wal && event.operation == fault::Operation::write &&
            event.boundary == fault::Boundary::before && event.offset >= kDataOffset) {
            changed_pages.push_back(event.offset);
        }
    }
    require(std::ranges::equal(changed_pages, expected_pages) && budget.main_data_bytes == 3 * kPageBytes &&
                budget.wal_bytes == kWalHeaderBytes + 3 * kWalFrameBytes + kWalFooterBytes,
            "one WAL batch writes only metadata and the two separated record pages");
    verify_common_budget(path, main_size, budget);

    const auto verify_recovery = [&](Expected expected) {
        verify_scenario(path, scenario, expected);
        const auto database = take(Database::open(path));
        const auto& rows = expected == Expected::old ? scenario.old_rows : scenario.next_rows;
        for (const auto& row : rows) {
            const std::array<Value, 1> key{row.front()};
            const auto result =
                take(database.query("SELECT id, amount, label FROM entries WHERE id = ?", key));
            require(result.rows.size() == 1 && result.rows.front().values == row,
                    "each record is visible through the recovered index at the expected generation");
        }
    };
    verify_recovery(Expected::next);

    const auto footer = std::ranges::find_if(events, [](const Record& event) {
        return event.wal && event.operation == fault::Operation::write &&
               event.boundary == fault::Boundary::before && event.requested == kWalFooterBytes;
    });
    const auto synced = std::ranges::find_if(events, [](const Record& event) {
        return event.wal && event.operation == fault::Operation::sync &&
               event.boundary == fault::Boundary::after;
    });
    const auto last_apply = std::ranges::find_if(events, [&](const Record& event) {
        return !event.wal && event.operation == fault::Operation::write &&
               event.boundary == fault::Boundary::before && event.offset == expected_pages.back();
    });
    require(footer != events.end() && synced != events.end() && last_apply != events.end() &&
                footer < synced && synced < last_apply,
            "the last changed record page is applied after the complete WAL is synced");
    const auto footer_ordinal = static_cast<std::size_t>(footer - events.begin());
    const auto apply_ordinal = static_cast<std::size_t>(last_apply - events.begin());

    copy_pair(scenario.seed, path);
    stop_child(executable, "commit", path, "sparse-paged", footer_ordinal, Action::stop, 0);
    verify_recovery(Expected::old);

    copy_pair(scenario.seed, path);
    stop_child(executable, "commit", path, "sparse-paged", apply_ordinal, Action::prefix_stop, last_prefix);
    verify_recovery(Expected::next);

    copy_pair(scenario.seed, path);
    Trace returned;
    returned.target = apply_ordinal;
    returned.action = Action::prefix_io;
    returned.prefix = last_prefix;
    run_commit(path, scenario, returned);
    verify_recovery(Expected::next);
    std::cout << "Sparse paged catalog passed: three frames, exact old before footer, exact target after "
                 "torn record apply and returned I/O\n";
}

constexpr std::size_t kBudgetRows = 128;
constexpr std::size_t kBudgetTextBytes = 4 * 1024 * 1024;
constexpr std::size_t kBudgetRowTextBytes = kBudgetTextBytes / kBudgetRows;

/// Cycles through lowercase ASCII to keep generated fixture bytes deterministic.
char budget_character(std::size_t index) {
    return static_cast<char>('a' + index % 26);
}

/// Seeds all budget rows and their deterministic text in one checked batch.
void seed_sql_budget(const std::filesystem::path& path) {
    auto database = take(glifistore::Database::open(path, glifistore::DatabaseOptions{1}));
    take(database.execute(
        "CREATE TABLE samples (id BIGINT PRIMARY KEY, payload TEXT, tick BIGINT) STORAGE HYBRID"));
    std::string insert = "INSERT INTO samples VALUES ";
    std::vector<glifistore::Value> parameters;
    parameters.reserve(kBudgetRows);
    for (std::size_t index = 0; index < kBudgetRows; ++index) {
        if (index != 0) {
            insert += ',';
        }
        insert += '(' + std::to_string(index) + ", ?, 0)";
        parameters.emplace_back(std::string(kBudgetRowTextBytes, budget_character(index)));
    }
    const auto inserted = take(database.execute(insert, std::span<const glifistore::Value>(parameters)));
    require(inserted.affected_rows == kBudgetRows, "one parameterized statement seeds all budget rows");
}

/// Reopens the SQL fixture and checks all keys, text bytes and the sole updated tick.
void verify_sql_budget(const std::filesystem::path& path) {
    auto database = take(glifistore::Database::open(path, glifistore::DatabaseOptions{1}));
    const auto selected = take(database.query("SELECT id, payload, tick FROM samples"));
    require(selected.rows.size() == kBudgetRows, "budget update preserves the complete SQL row count");
    std::array<bool, kBudgetRows> seen{};
    for (const auto& row : selected) {
        const auto id = take(row.get<std::int64_t>(0));
        const auto text = take(row.get<std::string>(1));
        const auto tick = take(row.get<std::int64_t>(2));
        require(id.get() >= 0 && std::in_range<std::size_t>(id.get()), "SQL budget ID remains representable");
        const auto index = static_cast<std::size_t>(id.get());
        require(index < kBudgetRows && !seen[index], "SQL budget IDs remain unique and in range");
        require(text.get().size() == kBudgetRowTextBytes &&
                    std::ranges::all_of(text.get(),
                                        [index](char value) { return value == budget_character(index); }) &&
                    tick.get() == (index == 0 ? 1 : 0),
                "budget reopen preserves every text byte and changes only the selected integer");
        seen[index] = true;
    }
}

/// Checks SQL witness advances one generation without changing encoded payload length.
void sql_write_budget(const Scratch& scratch) {
    current_case = "SQL write budget 128 rows / 4 MiB text";
    const auto path = scratch.path("sql-budget");
    seed_sql_budget(path);
    const auto before = std::filesystem::file_size(path);
    std::uint64_t old_generation = 0;
    std::size_t old_bytes = 0;
    {
        const auto old = raw_snapshot(path);
        old_generation = old.generation;
        old_bytes = old.payload.size();
    }
    Trace trace;
    {
        auto database = take(glifistore::Database::open(path, glifistore::DatabaseOptions{1}));
        fault::Observer observer{&trace, Trace::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto updated = take(database.execute("UPDATE samples SET tick = 1 WHERE id = 0"));
            require(updated.affected_rows == 1, "SQL witness changes exactly one row");
        }
    }
    const auto budget = write_budget(trace);
    require(budget.data_pages >= 1 && budget.data_pages <= 2 &&
                budget.main_data_bytes == budget.data_pages * kPageBytes &&
                budget.wal_bytes == kWalHeaderBytes + budget.data_pages * kWalFrameBytes + kWalFooterBytes &&
                budget.wal_bytes <= 32960,
            "fixed-width SQL update writes at most two data pages and matching WAL frames");
    verify_common_budget(path, before, budget);
    for (unsigned reopened = 0; reopened < 2; ++reopened) {
        const auto observed = raw_snapshot(path);
        require(observed.generation == old_generation + 1 && observed.payload.size() == old_bytes,
                "SQL witness advances one generation without changing encoded payload length");
        verify_sql_budget(path);
    }
    std::cout << "SQL write budget rows=" << kBudgetRows << " text=" << kBudgetTextBytes
              << " main_data=" << budget.main_data_bytes << " main_roots=" << budget.main_root_bytes
              << " wal=" << budget.wal_bytes << " main_growth=0; logical requested bytes\n";
    remove_pair(path);
}

/// Checks both snapshot roots store the exact portable CRC32C of the logical bytes.
void parallel_snapshot_preparation(const Scratch& scratch) {
    using glifistore::Database;
    using glifistore::DatabaseOptions;
    using glifistore::core::crc32c;
    using glifistore::core::read_le;

    current_case = "parallel full-snapshot preparation";
    const auto seed = scratch.path("parallel-pages-seed");
    const auto serial_path = scratch.path("parallel-pages-serial");
    const auto parallel_path = scratch.path("parallel-pages-worker");
    std::string initial(6 * kPageBytes + 37, '\0');
    for (std::size_t index = 0; index < initial.size(); ++index) {
        initial[index] = static_cast<char>((index * 17 + 13) % 251);
    }
    std::fill(initial.end() - 16, initial.end(), 'x');
    constexpr DatabaseOptions serial_options{.max_workers = 1};
    DatabaseOptions parallel{.max_workers = 3};
    parallel.parallel_thresholds.snapshot_checksum_min_bytes = 2 * kPageBytes;
    parallel.parallel_thresholds.snapshot_min_shared_pages = 2;
    auto checksum_only = parallel;
    checksum_only.enable_parallel_snapshot_pages = false;

    const auto run = [](const std::filesystem::path& path, DatabaseOptions options, std::string_view text,
                        Trace& trace, bool first_commit = false) {
        current_case = "parallel snapshot commit for " + path.filename().string() + " at extent " +
                       std::to_string(text.size()) + " and cut " + std::to_string(trace.target);
        auto database = take(Database::open(path, options));
        auto transaction = take(database.begin_transaction());
        if (first_commit) {
            take(transaction.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, label TEXT)"));
        }
        const auto affected = take(transaction.execute(
            first_commit ? "INSERT INTO entries VALUES (1, ?)" : "UPDATE entries SET label = ? WHERE id = 1",
            text));
        require(affected.affected_rows == 1, "binary text mutation uses the full snapshot path");
        glifistore::Result<void> result;
        fault::Observer observer{&trace, Trace::observe};
        {
            const fault::ObserverScope scope(observer);
            result = transaction.commit();
        }
        require(!trace.overflow, "full commit trace is bounded");
        if (trace.action == Action::record) {
            success(std::move(result));
        } else {
            require(trace.fired && !result && result.error().code == ErrorCode::indeterminate,
                    "matching I/O cut returns indeterminate");
        }
    };
    const auto records = [](const Trace& trace) { return std::span{trace.events}.first(trace.count); };
    const auto disk_bytes = [](const std::filesystem::path& path) {
        glifistore::vfs::detail::NativeFile file;
        require(take(file.open_existing(path)), "open committed bytes for comparison");
        const auto size = take(file.size());
        require(size < 2 * 1024 * 1024, "comparison file stays below 2 MiB");
        std::vector<std::byte> bytes(static_cast<std::size_t>(size));
        success(file.read(0, bytes));
        return bytes;
    };
    const auto verify_modes = [&](const Trace& serial, const Trace& workers) {
        require(std::ranges::equal(records(serial), records(workers)), "native commit events match");
        require(disk_bytes(serial_path) == disk_bytes(parallel_path), "both main files match byte for byte");
        require(disk_bytes(wal_path(serial_path)) == disk_bytes(wal_path(parallel_path)),
                "both WAL files match byte for byte");
    };
    const auto verify_checkpoint_crc = [&](const std::filesystem::path& path, const Snapshot& expected) {
        const auto bytes = disk_bytes(path);
        const auto crc = crc32c(expected.payload);
        for (const auto offset : {std::uint64_t{0}, kPageBytes}) {
            const auto root = std::span(bytes).subspan(static_cast<std::size_t>(offset));
            require(take(read_le<std::uint64_t>(root, 16)) == expected.generation &&
                        take(read_le<std::uint64_t>(root, 32)) == expected.payload.size() &&
                        take(read_le<std::uint32_t>(root, 40)) == crc,
                    "both snapshot roots store the exact portable CRC32C of the logical bytes");
        }
    };
    const auto verify_ordinals = [&](const Trace& trace, std::span<const std::uint64_t> expected) {
        std::vector<std::uint64_t> pages;
        for (const auto& event : records(trace)) {
            if (!event.wal && event.operation == fault::Operation::write &&
                event.boundary == fault::Boundary::before && event.offset >= kDataOffset) {
                pages.push_back((event.offset - kDataOffset) / kPageBytes);
            }
        }
        require(std::ranges::equal(pages, expected), "changed pages are written once in ordinal order");
        require(write_budget(trace).wal_bytes ==
                    kWalHeaderBytes + pages.size() * kWalFrameBytes + kWalFooterBytes,
                "ordered WAL has exactly one frame per changed page");
    };

    take(SnapshotFile::open(seed)).reset();
    copy_pair(seed, serial_path);
    copy_pair(seed, parallel_path);
    Trace first;
    Trace first_parallel;
    run(serial_path, serial_options, initial, first, true);
    run(parallel_path, checksum_only, initial, first_parallel, true);
    verify_modes(first, first_parallel);
    verify_ordinals(first_parallel, std::array<std::uint64_t, 7>{0, 1, 2, 3, 4, 5, 6});
    const auto old = raw_snapshot(serial_path);
    require(old.generation == 1 && old.payload.size() > 6 * kPageBytes && old.payload.size() < 7 * kPageBytes,
            "first full snapshot has seven pages and a short tail");
    verify_checkpoint_crc(parallel_path, old);
    copy_pair(serial_path, seed);

    auto label = initial;
    label[2 * kPageBytes] = label[2 * kPageBytes] == 'Y' ? 'Z' : 'Y';
    label.resize(7 * kPageBytes + 31, '\0');
    const auto grown_label = label;
    Trace grow;
    Trace grow_parallel;
    run(serial_path, serial_options, label, grow);
    run(parallel_path, parallel, label, grow_parallel);
    verify_modes(grow, grow_parallel);
    verify_ordinals(grow_parallel, std::array<std::uint64_t, 3>{0, 2, 7});
    current_case = "parallel snapshot reopen after growth";
    const auto grown = raw_snapshot(serial_path);
    verify_checkpoint_crc(parallel_path, grown);
    static_cast<void>(verify_raw(parallel_path, old, grown, Expected::next));

    for (const auto removed : {std::size_t{0}, std::size_t{16}}) {
        label.resize(initial.size() - removed);
        Trace serial;
        Trace workers;
        auto options = parallel;
        // Keep a discovery-only case alongside the combined-worker cases.
        options.enable_parallel_snapshot_checksum = removed != 0;
        run(serial_path, serial_options, label, serial);
        run(parallel_path, options, label, workers);
        verify_modes(serial, workers);
        if (removed == 0) {
            verify_ordinals(workers, std::array<std::uint64_t, 1>{0});
        } else {
            verify_ordinals(workers, std::array<std::uint64_t, 2>{0, 6});
        }
        current_case = "parallel snapshot reopen after shrink by " + std::to_string(removed);
        const auto shrunk = raw_snapshot(serial_path);
        verify_checkpoint_crc(parallel_path, shrunk);
        static_cast<void>(verify_raw(parallel_path, old, shrunk, Expected::next));
    }

    struct Cut {
        bool wal;
        fault::Operation operation;
        fault::Boundary boundary;
        std::uint64_t offset;
        Action action;
        Expected recovered;
    };

    const std::array cuts{
        Cut{true, fault::Operation::write, fault::Boundary::before, kWalHeaderBytes, Action::io,
            Expected::old},
        Cut{true, fault::Operation::sync, fault::Boundary::after, 0, Action::io, Expected::next},
        Cut{false, fault::Operation::write, fault::Boundary::before, kDataOffset, Action::prefix_io,
            Expected::next},
    };
    for (const auto& cut : cuts) {
        const auto events = records(grow);
        const auto target = std::ranges::find_if(events, [&](const Record& event) {
            return event.wal == cut.wal && event.operation == cut.operation &&
                   event.boundary == cut.boundary && event.offset == cut.offset;
        });
        require(target != events.end(), "baseline contains the intended I/O cut");
        copy_pair(seed, serial_path);
        copy_pair(seed, parallel_path);
        Trace serial;
        serial.target = static_cast<std::size_t>(target - events.begin());
        serial.action = cut.action;
        serial.prefix = 67;
        Trace workers = serial;
        run(serial_path, serial_options, grown_label, serial);
        run(parallel_path, parallel, grown_label, workers);
        verify_modes(serial, workers);
        const auto wal = disk_bytes(wal_path(parallel_path));
        require(take(read_le<std::uint32_t>(wal, 52)) == crc32c(grown.payload),
                "the WAL target stores the exact portable CRC32C even when commit is interrupted");
        current_case = "serial snapshot reopen after cut " + std::to_string(serial.target);
        static_cast<void>(verify_raw(serial_path, old, grown, cut.recovered));
        current_case = "parallel snapshot reopen after cut " + std::to_string(serial.target);
        static_cast<void>(verify_raw(parallel_path, old, grown, cut.recovered));
    }
    remove_pair(seed);
    remove_pair(serial_path);
    remove_pair(parallel_path);

    constexpr std::size_t threshold = 2 * kPageBytes;
    current_case = "parallel snapshot checksum with one participant";
    const auto single_path = scratch.path("single-worker-checksum");
    {
        glifistore::detail::DatabaseState database;
        database.file = take(SnapshotFile::open(single_path));
        database.max_workers = 1;
        database.enable_parallel_snapshot_checksum = true;
        database.parallel_thresholds.snapshot_checksum_min_bytes = threshold;
        const Snapshot expected{1, payload(threshold + 11, 19)};
        auto target = expected;
        const std::lock_guard lock(database.commit_mutex);
        success(database.commit_snapshot(std::move(target)));
        require(!database.executor, "a single participant writes the checksum without creating a pool");
        verify_checkpoint_crc(single_path, expected);
    }
    remove_pair(single_path);

    current_case = "parallel snapshot checksum threshold and busy fallback";
    const auto admission_path = scratch.path("parallel-checksum-admission");
    {
        glifistore::detail::DatabaseState database;
        database.file = take(SnapshotFile::open(admission_path));
        database.max_workers = 3;
        database.enable_parallel_snapshot_checksum = true;
        database.parallel_thresholds.snapshot_checksum_min_bytes = threshold;
        const std::lock_guard lock(database.commit_mutex);

        success(database.commit_snapshot(Snapshot{1, payload(threshold - 1, 13)}));
        require(!database.executor, "a payload one byte below the checksum threshold leaves the pool absent");
        success(database.commit_snapshot(Snapshot{2, payload(threshold, 29)}));
        require(database.executor && database.executor->worker_count() == 3,
                "the exact checksum threshold admits all configured participants");

        const Snapshot expected{3, payload(threshold + 11, 37)};
        auto target = expected;
        glifistore::Result<void> committed;
        // A caller-only batch holds admission. The recursive commit must compute the CRC serially.
        success(database.executor->parallel_for(
            1, [&](std::size_t) { committed = database.commit_snapshot(std::move(target)); }));
        success(std::move(committed));
        verify_checkpoint_crc(admission_path, expected);
    }
    remove_pair(admission_path);

    current_case = "parallel WAL bytes across frame windows";
    constexpr std::size_t first_window_frames = 64;
    constexpr std::size_t frame_count = first_window_frames + 9;
    const Snapshot dense_target{1, payload((frame_count - 1) * kPageBytes + 31, 59)};
    const auto busy_path = scratch.path("parallel-wal-occupied");
    take(SnapshotFile::open(seed)).reset();
    const auto interrupted = [&](const std::filesystem::path& path, std::size_t cut, bool workers,
                                 bool busy = false) {
        copy_pair(seed, path);
        glifistore::detail::DatabaseState database;
        database.file = take(SnapshotFile::open(path));
        database.max_workers = 3;
        database.enable_parallel_wal_frames = workers;
        database.parallel_thresholds.snapshot_wal_min_frames = frame_count;
        auto next = dense_target;
        Trace trace;
        trace.target = cut;
        trace.action = Action::io;
        const auto commit = [&] {
            // Count native requests and the synchronization cut without retaining every after event.
            fault::Observer observer{&trace, [](void* context, const fault::Event& event) noexcept {
                                         if (event.boundary == fault::Boundary::before ||
                                             event.operation == fault::Operation::sync) {
                                             return Trace::observe(context, event);
                                         }
                                         return fault::Decision{};
                                     }};
            const fault::ObserverScope scope(observer);
            const auto result = database.commit_snapshot(std::move(next));
            require(trace.fired && !trace.overflow && !result &&
                        result.error().code == ErrorCode::indeterminate,
                    "interrupted frame windows retain the native failure outcome");
        };
        const std::lock_guard lock(database.commit_mutex);
        if (busy) {
            auto* pool = take(glifistore::detail::acquire_executor(database));
            success(pool->parallel_for(1, [&](std::size_t) { commit(); }));
        } else {
            commit();
        }
        require(static_cast<bool>(database.executor) == workers,
                "the actual changed-frame threshold controls lazy pool creation");
        return trace;
    };

    for (const bool complete : {false, true}) {
        const auto cut = complete ? frame_count + 4 : first_window_frames + 2;
        const auto serial = interrupted(serial_path, cut, false);
        const auto workers = interrupted(parallel_path, cut, true);
        verify_modes(serial, workers);
        require(disk_bytes(serial_path) == disk_bytes(seed) &&
                    std::ranges::all_of(records(workers), &Record::wal),
                "the frame windows perform no main-file I/O before the cut");
        const auto wal = disk_bytes(wal_path(parallel_path));
        const auto written_frames = complete ? frame_count : first_window_frames;
        require(wal.size() ==
                    kWalHeaderBytes + written_frames * kWalFrameBytes + (complete ? kWalFooterBytes : 0),
                "the cut leaves exactly the expected WAL byte extent");
        for (std::size_t ordinal = 0; ordinal < written_frames; ++ordinal) {
            const auto offset = static_cast<std::size_t>(kWalHeaderBytes + ordinal * kWalFrameBytes);
            const auto frame = std::span{wal}.subspan(offset, kWalFrameBytes);
            require(take(read_le<std::uint64_t>(frame, 0)) == ordinal &&
                        take(read_le<std::uint32_t>(frame, 8)) ==
                            take(glifistore::core::crc32c_zeroed(frame, 8, 4)),
                    "each retained frame has the original ordinal and exact portable CRC32C");
        }
        if (complete) {
            const auto occupied = interrupted(busy_path, cut, true, true);
            require(std::ranges::equal(records(serial), records(occupied)) &&
                        disk_bytes(wal_path(busy_path)) == wal,
                    "busy frame preparation falls back to the exact serial writes");
            static_cast<void>(verify_raw(busy_path, {}, dense_target, Expected::next));
            remove_pair(busy_path);
        }
        const auto recovered = complete ? Expected::next : Expected::old;
        static_cast<void>(verify_raw(serial_path, {}, dense_target, recovered));
        static_cast<void>(verify_raw(parallel_path, {}, dense_target, recovered));
    }

    current_case = "parallel WAL admission for a sparse update";
    {
        glifistore::detail::DatabaseState database;
        database.file = take(SnapshotFile::open(parallel_path));
        database.max_workers = 3;
        database.enable_parallel_wal_frames = true;
        database.parallel_thresholds.snapshot_wal_min_frames = frame_count;
        auto expected = dense_target;
        ++expected.generation;
        expected.payload.front() ^= std::byte{1};
        auto next = expected;
        const std::lock_guard lock(database.commit_mutex);
        success(database.commit_snapshot(std::move(next)));
        require(!database.executor && same(take(database.file->read()), expected),
                "the large payload's single changed frame keeps the pool absent");
    }
    remove_pair(seed);
    remove_pair(serial_path);
    remove_pair(parallel_path);
}

/// Checks that preflight generation rejection leaves snapshot healthy without VFS mutation.
void run_cut_campaigns(const std::filesystem::path& executable, const Scratch& scratch,
                       CampaignPartition partition) {
    Counters counts;
    const auto large = raw_scenario(scratch, "large", false);
    if (partition.index != std::size_t{1}) {
        current_case = "raw commit generation preflight";
        auto file = take(SnapshotFile::open(large.seed));
        Trace trace;
        fault::Observer observer{&trace, Trace::observe};
        {
            const fault::ObserverScope scope(observer);
            const auto rejected = file->commit(large.next.payload, 4);
            require(!rejected && rejected.error().code == ErrorCode::conflict,
                    "known preflight rejection has its own error class");
        }
        require(trace.count == 0 && same(take(file->read()), large.old),
                "preflight generation rejection leaves snapshot healthy without VFS mutation");
    }
    commit_campaign(executable, scratch, large, partition, counts);
    commit_campaign(executable, scratch, raw_scenario(scratch, "empty", true), partition, counts);
    commit_campaign(executable, scratch, database_scenario(scratch), partition, counts);
    recovery_campaign(executable, scratch, large, partition, counts);
    current_case = "fault campaign totals";
    require(partition.assigned_cases() != 0 && counts.returned + counts.stopped == partition.assigned_cases(),
            "completed case totals match the campaign assignment");
    std::cout << "Fault campaign passed: returned_errors=" << counts.returned
              << ", process_cuts=" << counts.stopped << ", sampled_prefix_cases=" << counts.prefixes
              << "; native process interruption only, not physical power loss\n";
}

/// Runs the selected durability, malformed-input and work-bound fault cases.
void run_fault_witnesses(const std::filesystem::path& executable, const Scratch& scratch) {
    fixed_width_point_recovery(scratch);
    point_batch_recovery(scratch);
    wal_namespace_retry(scratch);
    exclusive_wal_open(scratch);
    pager_namespace_retry(scratch);
    pager_allocation_publication_cuts(scratch);
    pager_mutation_diagnostic_failure(scratch);
    snapshot_commit_diagnostic_failure(scratch);
    degraded_root_cuts(scratch);
    raw_write_budgets(scratch);
    same_extent_page_images_faults(executable, scratch);
    paged_catalog_publication_faults(executable, scratch);
    sparse_paged_catalog_publication_faults(executable, scratch);
    sql_write_budget(scratch);
    parallel_snapshot_preparation(scratch);
}

/// Runs the selected child commit or recovery path with the scripted process cut.
int child_main(int argc, char** argv) {
    require(argc == 8, "child argument count");
    Trace trace;
    trace.target = static_cast<std::size_t>(std::stoull(argv[5]));
    trace.action = static_cast<Action>(std::stoul(argv[6]));
    trace.prefix = static_cast<std::size_t>(std::stoull(argv[7]));
    const std::filesystem::path path(argv[3]);
    if (std::string_view(argv[2]) == "recovery") {
        run_recovery(path, trace);
    } else if (std::string_view(argv[2]) == "page-images") {
        run_page_images(path, trace);
    } else {
        Scenario scenario;
        scenario.sparse_paged = std::string_view(argv[4]) == "sparse-paged";
        scenario.database = std::string_view(argv[4]) == "database" || scenario.sparse_paged;
        scenario.next = {2, std::string_view(argv[4]) == "empty" ? std::vector<std::byte>{}
                                                                 : payload(40 * 1024, 107)};
        run_commit(path, scenario, trace);
    }
    require(false, "selected process cut did not terminate the child");
    return 1;
}

} // namespace

/// Runs deterministic storage fault cuts and compares durable and reopened states.
int main(int argc, char** argv) {
    try {
        if (argc > 1 && std::string_view(argv[1]) == "--child") {
            return child_main(argc, argv);
        }
        if (argc == 2 && std::string_view(argv[1]) == "--parallel-snapshot-pages") {
            parallel_snapshot_preparation(Scratch{});
            return 0;
        }
        const bool full = argc == 1;
        const bool witnesses = argc == 2 && std::string_view(argv[1]) == "--witnesses";
        CampaignPartition partition;
        if (!full && !witnesses) {
            require(argc == 3 && std::string_view(argv[1]) == "--campaign-shard",
                    "expected --campaign-shard 0 or 1, or --witnesses");
            const std::string_view index(argv[2]);
            require(index == "0" || index == "1", "campaign shard index must be 0 or 1");
            partition.index = static_cast<std::size_t>(index.front() - '0');
        }
        const auto executable = std::filesystem::canonical(argv[0]);
        const Scratch scratch;
        if (!witnesses) {
            run_cut_campaigns(executable, scratch, partition);
        }
        if (full || witnesses) {
            run_fault_witnesses(executable, scratch);
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
