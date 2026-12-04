// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "vfs/fault_hook.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace {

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

    bool operator==(const Record&) const = default;
};

struct Trace {
    std::array<Record, 128> events{};
    std::size_t count = 0;
    std::size_t target = kNoTarget;
    bool fired = false;
    bool overflow = false;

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
        const auto ordinal = trace.count;
        trace.events[trace.count++] = {event.operation, event.boundary, event.offset, event.requested,
                                       event.completed};
        if (!trace.fired && ordinal == trace.target) {
            trace.fired = true;
            return {fault::Effect::fail_io, 0};
        }
        return {};
    }
};

struct LogicalState {
    Rows left;
    Rows right;

    bool operator==(const LogicalState&) const = default;
};

/// Returns owned rows in key order for exact state comparison.
Rows query_rows(const glifistore::Database& database, std::string_view table) {
    auto result = take(database.query("SELECT id, amount, label FROM " + std::string(table)));
    Rows rows;
    rows.reserve(result.rows.size());
    for (auto& row : result.rows) {
        rows.push_back(std::move(row.values));
    }
    std::ranges::sort(rows, [](const auto& left, const auto& right) {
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

    require(trace.fired && !committed && committed.error().code == ErrorCode::indeterminate,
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
std::size_t run_scenario(const Directory& scratch, std::string_view name, bool stale_merge) {
    Trace baseline;
    {
        const Directory fixture(scratch.path / (std::string(name) + "-baseline"));
        const auto path = fixture.path / "database.gsdb";
        current_case = std::string(name) + " baseline";
        run_commit(path, stale_merge, baseline);
        verify_recovery(path, true);
    }
    require(baseline.count > 0 && baseline.count <= baseline.events.size(),
            "baseline discovers a nonempty bounded commit trace");
    for (std::size_t ordinal = 0; ordinal < baseline.count; ++ordinal) {
        current_case = std::string(name) + " boundary=" + std::to_string(ordinal);
        const Directory fixture(scratch.path / (std::string(name) + "-" + std::to_string(ordinal)));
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

} // namespace

/// Runs writer fault cuts against acknowledged, merged and reopened states.
int main() {
    try {
        const Directory scratch(
            std::filesystem::temp_directory_path() /
            ("glifistore-concurrent-writer-faults-" +
             std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())));
        const auto stale = run_scenario(scratch, "stale-disjoint", true);
        const auto unchanged = run_scenario(scratch, "unchanged-generation", false);
        std::cout << "concurrent writer returned-error recovery cases=" << stale + unchanged << '\n';
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
