// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <dlfcn.h>
#include <fcntl.h>
#include <filesystem>
#include <iostream>
#include <limits.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <utility>
#include <variant>
#include <vector>

namespace {

using glifistore::Database;
using glifistore::Result;
using glifistore::Value;
using NativeFcntl = int (*)(int, int, ...);

constexpr std::int64_t kRows = 100'000;
constexpr std::int64_t kBatchRows = 128;
constexpr std::int64_t kUpdateValue = -496;
constexpr std::int64_t kPointKey = 1;
enum class Role { main, wal, unknown };

struct Event {
    Role role = Role::unknown;
    off_t bytes = -1;
    int status = -2;
    int error = 0;
};

struct Trace {
    std::array<Event, 32> events{};
    std::atomic<std::size_t> count = 0;
};

std::atomic<Trace*> active{nullptr};

[[nodiscard]] NativeFcntl native_fcntl() {
    // POSIX dlsym supports casting the returned address to the matching C function type.
    static const auto function = reinterpret_cast<NativeFcntl>(::dlsym(RTLD_NEXT, "fcntl"));
    if (!function) {
        std::abort();
    }
    return function;
}

class Scope {
  public:
    explicit Scope(Trace& trace) {
        if (active.exchange(&trace) != nullptr) {
            std::abort();
        }
    }

    ~Scope() {
        active.store(nullptr);
    }

    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};

[[nodiscard]] std::string_view name(Role role) noexcept {
    switch (role) {
    case Role::main:
        return "main";
    case Role::wal:
        return "wal";
    case Role::unknown:
        return "unknown";
    }
    std::abort();
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> [[nodiscard]] T take(Result<T> result) {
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

[[nodiscard]] std::string insert_sql(std::int64_t rows) {
    std::string sql = "INSERT INTO samples VALUES ";
    for (std::int64_t row = 0; row < rows; ++row) {
        sql += row == 0 ? "(?, ?)" : ", (?, ?)";
    }
    return sql;
}

void seed(Database& database) {
    const auto schema = take(
        database.execute("CREATE TABLE samples (id INTEGER PRIMARY KEY NOT NULL, value BIGINT NOT NULL)"));
    require(schema.rows.empty(), "CREATE TABLE returned rows");
    auto writer = take(database.begin_transaction());
    const auto full = insert_sql(kBatchRows);
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(2 * kBatchRows));
    for (std::int64_t first = 1; first <= kRows;) {
        const auto count = std::min(kBatchRows, kRows - first + 1);
        values.clear();
        for (auto id = first; id < first + count; ++id) {
            values.emplace_back(id);
            values.emplace_back(id % 997 - 498);
        }
        const auto tail = count == kBatchRows ? std::string{} : insert_sql(count);
        const auto inserted =
            take(writer.execute(count == kBatchRows ? full : tail, std::span<const Value>(values)));
        require(inserted.affected_rows == static_cast<std::size_t>(count), "incorrect seeded row count");
        first += count;
    }
    take(writer.commit());
}

void verify(Database& database, bool deletion) {
    const auto result = take(database.query("SELECT id, value FROM samples ORDER BY id"));
    require(result.columns == std::vector<std::string>{"id", "value"}, "incorrect result columns");
    require(result.rows.size() == static_cast<std::size_t>(kRows - (deletion ? 1 : 0)),
            "incorrect row count");
    auto id = deletion ? kPointKey + 1 : kPointKey;
    for (const auto& row : result.rows) {
        require(row.values.size() == 2, "incorrect result width");
        const auto* key = std::get_if<std::int64_t>(&row.values[0]);
        const auto* value = std::get_if<std::int64_t>(&row.values[1]);
        const auto expected = id == kPointKey ? kUpdateValue : id % 997 - 498;
        require(key && value && *key == id && *value == expected, "persisted row differs from oracle");
        ++id;
    }
}

void run(const std::filesystem::path& directory, bool deletion) {
    const auto operation = deletion ? "delete" : "update";
    const auto path = directory / (std::string(operation) + ".gsdb");
    require(!std::filesystem::exists(path), "probe database must be fresh");
    Trace trace;
    {
        auto database = take(Database::open(path, glifistore::DatabaseOptions{1}));
        seed(database);
        auto writer = take(database.begin_transaction());
        const std::array<Value, 2> update_parameters{Value{kUpdateValue}, Value{kPointKey}};
        const std::array<Value, 1> delete_parameters{Value{kPointKey}};
        const auto mutation =
            deletion ? take(writer.execute("DELETE FROM samples WHERE id = ?", delete_parameters))
                     : take(writer.execute("UPDATE samples SET value = ? WHERE id = ?", update_parameters));
        require(mutation.affected_rows == 1, "mutation must target one row");
        {
            const Scope scope(trace);
            take(writer.commit());
        }
        verify(database, deletion);
    }
    auto reopened = take(Database::open(path, glifistore::DatabaseOptions{1}));
    verify(reopened, deletion);
    const auto count = trace.count.load();
    require(count > 0 && count <= trace.events.size(), "missing or truncated full-sync trace");
    std::cout << "{\"case\":\"" << operation << "\",\"rows\":" << kRows
              << ",\"verified_after_reopen\":true,\"fullfsync_calls\":" << count << ",\"events\":[";
    for (std::size_t index = 0; index != count; ++index) {
        const auto& event = trace.events[index];
        require(event.role != Role::unknown && event.bytes >= 0, "could not classify synced descriptor");
        if (index != 0) {
            std::cout << ',';
        }
        std::cout << "{\"role\":\"" << name(event.role) << "\",\"bytes\":" << event.bytes
                  << ",\"status\":" << event.status << ",\"errno\":" << event.error << '}';
    }
    std::cout << "]}\n";
}

} // namespace

// The linked GlifiStore archives reference only F_SETFL and F_FULLFSYNC.
// Two-level namespace binding keeps this executable symbol local to its own references.
extern "C" int fcntl(int descriptor, int command, ...) {
    const auto original = native_fcntl();
    if (command == F_SETFL) {
        va_list args;
        va_start(args, command);
        const auto flags = va_arg(args, int);
        va_end(args);
        return original(descriptor, command, flags);
    }
    if (command != F_FULLFSYNC) {
        std::abort();
    }

    auto* trace = active.load();
    if (!trace) {
        return original(descriptor, command);
    }
    const auto index = trace->count.fetch_add(1);
    Event event;
    std::array<char, PATH_MAX> path{};
    struct stat status{};
    const int incoming_errno = errno;
    if (original(descriptor, F_GETPATH, path.data()) == 0 && ::fstat(descriptor, &status) == 0) {
        const std::string_view text(path.data());
        event.role = text.ends_with(".gsdb.wal") ? Role::wal
                     : text.ends_with(".gsdb")   ? Role::main
                                                 : Role::unknown;
        event.bytes = status.st_size;
    }
    errno = incoming_errno;
    event.status = original(descriptor, command);
    const int outgoing_errno = errno;
    event.error = event.status == -1 ? outgoing_errno : 0;
    if (index < trace->events.size()) {
        trace->events[index] = event;
    }
    errno = outgoing_errno;
    return event.status;
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "usage: fullsync-probe EMPTY_DIRECTORY");
        const auto directory = std::filesystem::canonical(argv[1]);
        require(std::filesystem::is_empty(directory), "use a fresh empty scratch directory");
        run(directory, false);
        run(directory, true);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
