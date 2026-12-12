// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"
#include "storage/paged/wire.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#if !defined(__APPLE__) || !defined(__arm64__) || !defined(NDEBUG) || !defined(__OPTIMIZE__)
#error The append probe requires an optimized native macOS arm64 build.
#endif

namespace {

using glifistore::Database;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Transaction;
using glifistore::Value;
using glifistore::platform::benchmark_resident_memory;
using Clock = std::chrono::steady_clock;
using Cells = std::array<Value, 30>;

constexpr std::int64_t kMaxSeedRows = 999'999;
constexpr std::int64_t kBatchRows = 32;
constexpr std::size_t kColumns = std::tuple_size_v<Cells>;
constexpr std::size_t kPageBytes = glifistore::storage::paged::kPageBytes;
constexpr std::size_t kMinSparsePages = 7;
constexpr std::size_t kMaxSparsePages = 16;
constexpr std::string_view kCount = "SELECT COUNT(*) FROM append_sample";
constexpr std::string_view kLookup = "SELECT * FROM append_sample WHERE id = ?";
constexpr std::string_view kTail = "SELECT * FROM append_sample OFFSET ? ROWS FETCH NEXT 2 ROWS ONLY";
constexpr std::int64_t kAddedKey = 0;

static_assert(Clock::is_steady);

/// Stops the observation before emitting an accepted record.
void require(bool condition, std::string_view context) {
    if (!condition) {
        throw std::runtime_error(std::string(context));
    }
}

/// Unwraps the checked public operation at the probe boundary.
template <class T> auto take(Result<T> result) {
    if (!result) {
        throw std::runtime_error("checked append operation failed: " + result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

/// Uses only the public synchronous SELECT contract shared by both owners.
template <class Owner>
concept SqlReader = requires(Owner& owner, std::string_view sql, std::span<const Value> bindings) {
    { owner.query(sql, bindings) } -> std::same_as<Result<QueryResult>>;
};

struct Options {
    std::int64_t rows;
    std::filesystem::path database;
    bool sparse;
};

/// Checks all axes before constructing or opening the scratch fixture.
[[nodiscard]] Options options(int argc, char** argv) {
    require(argc == 4, "usage: append_probe ROWS SCRATCH_DATABASE prior|candidate");
    const std::string_view input = argv[1];
    std::int64_t rows = 0;
    const auto parsed = std::from_chars(input.data(), input.data() + input.size(), rows);
    require(parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() &&
                (rows == 10'000 || rows == 100'000 || rows == kMaxSeedRows),
            "unexpected seed row count");
    const std::string_view variant = argv[3];
    require(variant == "prior" || variant == "candidate", "unknown benchmark variant");
    require(*argv[2] != '\0', "empty scratch database path");
    return {rows, argv[2], variant == "candidate"};
}

/// All products fit in BIGINT over the admitted signed small fixture keys.
[[nodiscard]] std::int64_t expected_cell(std::int64_t key, std::size_t column) noexcept {
    if (column == 0) {
        return key;
    }
    const auto ordinal = static_cast<std::int64_t>(column);
    return key * (ordinal + 3) + 2 * ordinal - 31;
}

[[nodiscard]] Cells cells(std::int64_t key) {
    Cells values;
    for (std::size_t column = 0; column < values.size(); ++column) {
        values[column] = expected_cell(key, column);
    }
    return values;
}

[[nodiscard]] std::string schema() {
    std::string statement = "CREATE TABLE append_sample (id BIGINT PRIMARY KEY";
    for (std::size_t column = 1; column < kColumns; ++column) {
        statement += ", p" + std::to_string(column) + " BIGINT NOT NULL";
    }
    statement += ") STORAGE ROW";
    return statement;
}

[[nodiscard]] std::string insertion(std::int64_t rows) {
    std::string row = "(?";
    for (std::size_t column = 1; column < kColumns; ++column) {
        row += ", ?";
    }
    row += ')';
    std::string statement = "INSERT INTO append_sample VALUES " + row;
    for (std::int64_t index = 1; index < rows; ++index) {
        statement += ", " + row;
    }
    return statement;
}

/// Seed the same negative ascending keys for both variants using checked 960-value binds.
void seed_fixture(const Database& database, std::int64_t rows) {
    auto seed = take(database.begin_transaction());
    take(seed.execute(schema()));
    const auto full_sql = insertion(kBatchRows);
    std::vector<Value> bindings;
    bindings.reserve(static_cast<std::size_t>(kBatchRows) * kColumns);
    for (std::int64_t first = -rows; first < kAddedKey;) {
        const auto batch = std::min(kBatchRows, kAddedKey - first);
        bindings.clear();
        for (auto key = first; key < first + batch; ++key) {
            for (std::size_t column = 0; column < kColumns; ++column) {
                bindings.emplace_back(expected_cell(key, column));
            }
        }
        const auto partial_sql = batch == kBatchRows ? std::string{} : insertion(batch);
        const auto result = take(
            seed.execute(batch == kBatchRows ? full_sql : partial_sql, std::span<const Value>(bindings)));
        require(result.affected_rows == static_cast<std::size_t>(batch), "incorrect seed update count");
        first += batch;
    }
    take(seed.commit());
}

void exact_row(std::span<const Value> values, std::int64_t key) {
    require(values.size() == kColumns, "incorrect SQL row width");
    for (std::size_t column = 0; column < values.size(); ++column) {
        const auto* integer = std::get_if<std::int64_t>(&values[column]);
        require(integer && *integer == expected_cell(key, column), "incorrect SQL BIGINT cell");
    }
}

/// Check the visible row count and exact first, previous-last and added signed keys.
void exact_snapshot(SqlReader auto& owner, std::int64_t seed_rows, bool appended) {
    const auto count = take(owner.query(kCount));
    require(count.rows.size() == 1 && count.rows.front().values.size() == 1 &&
                count.rows.front().values.front() == Value{seed_rows + static_cast<std::int64_t>(appended)},
            "incorrect visible row count");
    for (const auto key : std::array{-seed_rows, std::int64_t{-1}, kAddedKey}) {
        const std::array<Value, 1> parameter{key};
        const auto result = take(owner.query(kLookup, parameter));
        const bool present = key != kAddedKey || appended;
        require(result.rows.size() == static_cast<std::size_t>(present), "incorrect primary-key visibility");
        if (present) {
            exact_row(result.rows.front().values, key);
        }
    }
}

/// Check the physical encounter suffix through the public paging contract after reopen.
void exact_encounter_order(const Database& database, std::int64_t seed_rows) {
    const std::array<Value, 1> offset{seed_rows - 1};
    const auto result = take(database.query(kTail, offset));
    require(result.rows.size() == 2, "incorrect reopened encounter suffix length");
    exact_row(result.rows[0].values, -1);
    exact_row(result.rows[1].values, kAddedKey);
}

[[nodiscard]] std::uintmax_t extent_if_present(const std::filesystem::path& path) {
    return std::filesystem::exists(path) ? std::filesystem::file_size(path) : 0;
}

[[nodiscard]] std::int64_t nanos(Clock::time_point begin, Clock::time_point end) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count();
}

struct Observation {
    std::int64_t insert_ns = 0;
    std::int64_t commit_ns = 0;
    std::uintmax_t main_before = 0;
    std::uintmax_t main_after = 0;
    std::uint64_t rss_before = 0;
    std::uint64_t rss_after = 0;
    std::uint64_t peak_through_append = 0;
};

[[nodiscard]] Observation observe(const Options& scenario) {
    auto wal = scenario.database;
    wal += ".wal";
    require(!std::filesystem::exists(scenario.database) && !std::filesystem::exists(wal),
            "append trial must own a fresh scratch database");
    Observation result;
    {
        const auto database = take(Database::open(scenario.database, {.max_workers = 1}));
        seed_fixture(database, scenario.rows);
        auto snapshot = take(database.begin_transaction());
        auto writer = take(database.begin_transaction());
        const auto sql = insertion(1);
        const auto appended = cells(kAddedKey);
        result.main_before = std::filesystem::file_size(scenario.database);
        require(extent_if_present(wal) == 0, "seed left live WAL bytes");
        result.rss_before = take(benchmark_resident_memory()).current_bytes;

        const auto insert_start = Clock::now();
        const auto inserted = writer.execute(sql, std::span<const Value>(appended));
        const auto insert_end = Clock::now();
        require(take(inserted).affected_rows == 1, "singleton did not stage one row");
        const auto commit_start = Clock::now();
        auto committed = writer.commit();
        const auto commit_end = Clock::now();
        take(std::move(committed));
        result.insert_ns = nanos(insert_start, insert_end);
        result.commit_ns = nanos(commit_start, commit_end);

        const auto residency = take(benchmark_resident_memory());
        result.rss_after = residency.current_bytes;
        result.peak_through_append = residency.peak_bytes;
        result.main_after = std::filesystem::file_size(scenario.database);
        require(result.main_before % kPageBytes == 0 && result.main_after % kPageBytes == 0 &&
                    result.main_after > result.main_before && extent_if_present(wal) == 0,
                "invalid V3 extent or surviving WAL at durable commit");
        const auto growth = result.main_after - result.main_before;
        if (scenario.sparse) {
            // Single-table canonical seeds through one million rows give at most three levels
            // in each tree. The bound allows both non-root levels to split on both paths.
            require(kMinSparsePages * kPageBytes <= growth && growth <= kMaxSparsePages * kPageBytes,
                    "candidate did not publish the bounded sparse tail");
        } else {
            // The observed prior's ordinary publication rewrites the one table. Its new
            // canonical records contain at least the existing fixed-width BIGINT bytes.
            const auto bigint_bytes = static_cast<std::uintmax_t>(scenario.rows) * kColumns * 8;
            require(growth >= bigint_bytes, "prior did not rewrite the matched table");
        }
        exact_snapshot(snapshot, scenario.rows, false);
        exact_snapshot(database, scenario.rows, true);
    }
    {
        const auto reopened = take(Database::open(scenario.database, {.max_workers = 1}));
        exact_snapshot(reopened, scenario.rows, true);
        exact_encounter_order(reopened, scenario.rows);
        require(std::filesystem::file_size(scenario.database) == result.main_after &&
                    extent_if_present(wal) == 0,
                "reopen changed the committed extent or WAL state");
    }
    return result;
}

void emit(const Options& scenario, const Observation& result) {
    std::cout << "{\"rows\":" << scenario.rows << ",\"columns\":" << kColumns << ",\"variant\":\""
              << (scenario.sparse ? "candidate" : "prior") << "\",\"insert_ns\":" << result.insert_ns
              << ",\"commit_ns\":" << result.commit_ns
              << ",\"insert_and_commit_ns\":" << result.insert_ns + result.commit_ns
              << ",\"main_before_bytes\":" << result.main_before
              << ",\"main_after_bytes\":" << result.main_after
              << ",\"growth_bytes\":" << result.main_after - result.main_before
              << ",\"rss_before_bytes\":" << result.rss_before << ",\"rss_after_bytes\":" << result.rss_after
              << ",\"peak_through_append_bytes\":" << result.peak_through_append
              << ",\"wal_bytes\":0,\"snapshot_verified\":true,\"reopen_verified\":true}\n";
}

} // namespace

int main(int argc, char** argv) try {
    const auto scenario = options(argc, argv);
    emit(scenario, observe(scenario));
    return std::cout ? 0 : 1;
} catch (const std::exception& error) {

    std::cerr << "Ordered singleton append observation failed: " << error.what() << '\n';
    return 1;
}
