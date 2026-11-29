#include "glifistore/database.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "vfs/fault_hook.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <spawn.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <sys/wait.h>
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
std::string current_case;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(current_case + ": " + std::string(message));
    }
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(current_case + ": " + result.error().message);
    }
    return std::move(*result);
}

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
};

enum class Action { record, io, no_space, stop, prefix_io, prefix_stop };

struct Trace {
    std::array<Record, 128> events{};
    std::size_t count = 0;
    std::size_t target = kNoTarget;
    Action action = Action::record;
    std::size_t prefix = 0;
    bool fired = false;
    bool overflow = false;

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
        }
        return {};
    }
};

struct Scratch {
    std::filesystem::path directory;

    Scratch() {
        const char* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const char* home = std::getenv("HOME");
        require(configured || home, "configure test scratch location");
        const auto root = configured ? std::filesystem::path(configured)
                                     : std::filesystem::path(home) / ".cache/glifistore-tests";
        directory =
            root / ("faults-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        require(std::filesystem::create_directories(directory), "create unique scratch directory");
    }

    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }

    std::filesystem::path path(std::string_view name) const {
        return directory / (std::string(name) + ".gsdb");
    }
};

std::filesystem::path wal_path(std::filesystem::path path) {
    path += ".wal";
    return path;
}

void copy_pair(const std::filesystem::path& from, const std::filesystem::path& to) {
    const auto overwrite = std::filesystem::copy_options::overwrite_existing;
    require(std::filesystem::copy_file(from, to, overwrite), "copy main fixture");
    require(std::filesystem::copy_file(wal_path(from), wal_path(to), overwrite), "copy WAL fixture");
}

void remove_pair(const std::filesystem::path& path) {
    require(std::filesystem::remove(path), "remove owned budget main file");
    require(std::filesystem::remove(wal_path(path)), "remove owned budget WAL");
}

std::vector<std::byte> payload(std::size_t bytes, unsigned salt) {
    std::vector<std::byte> result(bytes);
    for (std::size_t index = 0; index < bytes; ++index) {
        result[index] = static_cast<std::byte>((index * 17 + salt) % 251);
    }
    return result;
}

bool same(const Snapshot& left, const Snapshot& right) {
    return left.generation == right.generation && left.payload == right.payload;
}

Snapshot raw_snapshot(const std::filesystem::path& path) {
    auto file = take(SnapshotFile::open(path));
    return take(file->read());
}

enum class Expected { either, old, next };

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

glifistore::Transaction prepare_database_commit(glifistore::Database& database) {
    auto transaction = take(database.begin_transaction());
    take(transaction.execute("UPDATE entries SET amount = 99, label = 'new' WHERE id = 1"));
    take(transaction.execute("INSERT INTO entries VALUES (3, 30, 'added')"));
    return transaction;
}

struct Scenario {
    std::string name;
    std::filesystem::path seed;
    bool database = false;
    Snapshot old;
    Snapshot next;
    Values old_rows;
    Values next_rows;
    Trace trace;
};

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
        auto transaction = prepare_database_commit(database);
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

void commit_campaign(const std::filesystem::path& executable, const Scratch& scratch,
                     const Scenario& scenario, Counters& counts) {
    const auto path = scratch.path("case");
    for (std::size_t ordinal = 0; ordinal < scenario.trace.count; ++ordinal) {
        for (const auto action : {Action::io, Action::no_space, Action::stop}) {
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

Scenario database_scenario(const Scratch& scratch) {
    Scenario scenario;
    scenario.name = "database";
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

std::array<std::byte, kPageBytes> read_root(const std::filesystem::path& path, std::uint64_t slot) {
    glifistore::vfs::detail::NativeFile file;
    require(!take(file.open(path)), "root fixture already exists");
    success(file.lock());
    std::array<std::byte, kPageBytes> bytes{};
    success(file.read(slot * kPageBytes, bytes));
    return bytes;
}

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
        const auto& first = recovery_baseline.events.front();
        require(recovery_baseline.count > 0 && first.wal && first.operation == fault::Operation::sync &&
                    first.boundary == fault::Boundary::before,
                "recovery syncs the validated WAL before main mutation");
        static_cast<void>(verify_raw(replay, scenario.old, scenario.next, Expected::next));

        Trace sync_cut;
        sync_cut.target = 0;
        sync_cut.action = Action::io;
        copy_pair(interrupted, replay);
        run_recovery(replay, sync_cut);
        require(sync_cut.count == 1 && read_root(replay, 0) == anchor,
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

void recovery_campaign(const std::filesystem::path& executable, const Scratch& scratch,
                       const Scenario& scenario, Counters& counts) {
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

void verify_common_budget(const std::filesystem::path& path, std::uintmax_t before,
                          const WriteBudget& budget) {
    require(budget.roots == 2 && budget.main_root_bytes == 2 * kPageBytes,
            "successful commit writes exactly two root slots");
    require(std::filesystem::file_size(path) == before, "fixed-length update does not grow main extent");
    require(std::filesystem::file_size(wal_path(path)) == 0, "successful budget commit retires WAL");
    require(before < 5 * 1024 * 1024, "retained budget pair stays below 5 MiB after setup");
}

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

constexpr std::size_t kBudgetRows = 128;
constexpr std::size_t kBudgetTextBytes = 4 * 1024 * 1024;
constexpr std::size_t kBudgetRowTextBytes = kBudgetTextBytes / kBudgetRows;

char budget_character(std::size_t index) {
    return static_cast<char>('a' + index % 26);
}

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
        scenario.database = std::string_view(argv[4]) == "database";
        scenario.next = {2, std::string_view(argv[4]) == "empty" ? std::vector<std::byte>{}
                                                                 : payload(40 * 1024, 107)};
        run_commit(path, scenario, trace);
    }
    require(false, "selected process cut did not terminate the child");
    return 1;
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc > 1 && std::string_view(argv[1]) == "--child") {
            return child_main(argc, argv);
        }
        require(argc == 1, "unexpected arguments");
        const auto executable = std::filesystem::canonical(argv[0]);
        const Scratch scratch;
        Counters counts;
        auto large = raw_scenario(scratch, "large", false);
        {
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
        commit_campaign(executable, scratch, large, counts);
        commit_campaign(executable, scratch, raw_scenario(scratch, "empty", true), counts);
        commit_campaign(executable, scratch, database_scenario(scratch), counts);
        fixed_width_point_recovery(scratch);
        point_batch_recovery(scratch);
        degraded_root_cuts(scratch);
        recovery_campaign(executable, scratch, large, counts);
        raw_write_budgets(scratch);
        same_extent_page_images_faults(executable, scratch);
        sql_write_budget(scratch);
        std::cout << "Fault campaign passed: returned_errors=" << counts.returned
                  << ", process_cuts=" << counts.stopped << ", sampled_prefix_cases=" << counts.prefixes
                  << "; native process interruption only, not physical power loss\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
