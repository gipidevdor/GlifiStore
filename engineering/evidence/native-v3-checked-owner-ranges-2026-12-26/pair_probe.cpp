// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "reference_measurement.hpp"
#include "reference_scale_sql.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace glifistore;
namespace bench = glifistore::bench;
using Clock = std::chrono::steady_clock;
constexpr auto kSchema = "CREATE TABLE pairs (a BIGINT NOT NULL,b BIGINT NOT "
                         "NULL,payload BIGINT NOT NULL,PRIMARY KEY(b,a))";
constexpr auto kPoint = "SELECT a,b,payload FROM pairs WHERE a=? AND b=?";
constexpr auto kUpdate = "UPDATE pairs SET a=64,payload=payload+1 WHERE a=? AND b=?";
constexpr auto kDelete = "DELETE FROM pairs WHERE a=? AND b=?";
constexpr std::int64_t kBatch = 512;
constexpr std::size_t kHits = 32;
constexpr std::size_t kMisses = 4;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(Result<T> result) {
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

[[nodiscard]] std::int64_t elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

class Native {
  public:
    explicit Native(const std::filesystem::path& path)
        : database_(take(Database::open(path, {.max_workers = 1}))) {}

    void begin() {
        transaction_.emplace(take(database_.begin_transaction()));
    }

    void commit() {
        take(transaction_->commit());
        transaction_.reset();
    }

    void rollback() {
        transaction_->rollback();
        transaction_.reset();
    }

    void checkpoint() {
        take(database_.checkpoint());
    }

    [[nodiscard]] std::uint64_t execute(std::string_view sql, std::span<const Value> args = {}) {
        return take(transaction_->execute(sql, args)).affected_rows;
    }

    [[nodiscard]] QueryResult query(std::string_view sql, std::span<const Value> args = {}) {
        return take(database_.query(sql, args));
    }

  private:
    Database database_;
    std::optional<Transaction> transaction_;
};

class External {
  public:
    explicit External(const std::filesystem::path& path)
        : database_(take(bench::Reference::open(path.string(), true))) {
        require(database_.settings().journal_mode == "wal", "reference durability mode differs");
    }

    void begin() {
        take(database_.execute("BEGIN"));
    }

    void commit() {
        take(database_.execute("COMMIT"));
    }

    void rollback() {
        take(database_.execute("ROLLBACK"));
    }

    void checkpoint() {
        take(database_.checkpoint());
    }

    [[nodiscard]] std::uint64_t execute(std::string_view sql, std::span<const Value> args = {}) {
        take(database_.execute(sql, args));
        return static_cast<std::uint64_t>(database_.changes());
    }

    [[nodiscard]] auto query(std::string_view sql, std::span<const Value> args = {}) {
        return take(database_.query(sql, args));
    }

  private:
    bench::Reference database_;
};

[[nodiscard]] std::int64_t leading(std::int64_t row) noexcept {
    return row / 64;
}

[[nodiscard]] std::int64_t trailing(std::int64_t row) noexcept {
    return row % 64;
}

[[nodiscard]] std::int64_t payload(std::int64_t row) noexcept {
    return row * 3 - 17;
}

[[nodiscard]] auto args_for(std::int64_t row) noexcept {
    return std::array{Value{trailing(row)}, Value{leading(row)}};
}

void verify(const Row& row, std::int64_t expected, bool updated = false) {
    require(row.values == std::vector<Value>{Value{updated ? 64 : trailing(expected)},
                                             Value{leading(expected)},
                                             Value{payload(expected) + static_cast<std::int64_t>(updated)}},
            "independent typed tuple oracle differs");
}

[[nodiscard]] std::string insert_shape(std::int64_t count) {
    std::string sql = "INSERT INTO pairs VALUES ";
    for (std::int64_t row = 0; row < count; ++row) {
        sql += row == 0 ? "(?,?,?)" : ",(?,?,?)";
    }
    return sql;
}

struct Measurement {
    std::int64_t load{};
    std::int64_t reopen{};
    std::int64_t canonical_miss{};
    std::int64_t checkpoint_warmup{};
    std::array<std::int64_t, kHits> hits{};
    std::array<std::int64_t, kMisses> misses{};
    std::int64_t update{};
    std::int64_t update_commit{};
    std::int64_t erase{};
    std::int64_t erase_commit{};
    std::uintmax_t extent_loaded{};
    std::uintmax_t extent_mutated{};
    bench::BenchmarkProcessMetrics before{};
    bench::BenchmarkProcessMetrics after{};
    std::int64_t wall{};
};

template <typename Owner>
Measurement run(const std::filesystem::path& path, std::int64_t count, bool canonical,
                bool retained_checkpoint) {
    require(!std::filesystem::exists(path), "pair probe requires a fresh file");
    Measurement result;
    const auto started = Clock::now();
    result.before = take(bench::capture_metrics());
    {
        Owner owner(path);
        owner.begin();
        static_cast<void>(owner.execute(kSchema));
        const auto start = Clock::now();
        std::vector<Value> values;
        values.reserve(static_cast<std::size_t>(kBatch) * 3);
        const auto full = insert_shape(kBatch);
        for (std::int64_t first = 0; first < count; first += kBatch) {
            values.clear();
            const auto group = std::min(kBatch, count - first);
            for (std::int64_t row = first; row < first + group; ++row) {
                values.emplace_back(trailing(row));
                values.emplace_back(leading(row));
                values.emplace_back(payload(row));
            }
            const auto partial = group == kBatch ? std::string{} : insert_shape(group);
            require(owner.execute(group == kBatch ? full : partial, values) ==
                        static_cast<std::uint64_t>(group),
                    "load cardinality differs");
        }
        owner.commit();
        owner.checkpoint();
        result.load = elapsed(start);
        result.extent_loaded = std::filesystem::file_size(path);
        if (canonical) {
            const std::array args{Value{-1}, Value{leading(count / 2)}};
            const auto probe_start = Clock::now();
            const auto actual = owner.query(kPoint, args);
            result.canonical_miss = elapsed(probe_start);
            require(actual.rows.empty(), "canonical first miss unexpectedly found a row");
        }
    }
    const auto reopen = Clock::now();
    Owner owner(path);
    result.reopen = elapsed(reopen);
    const auto warm = owner.query(kPoint, args_for(count / 2));
    require(warm.rows.size() == 1, "warm point missing");
    verify(warm.rows.front(), count / 2);
    for (std::size_t attempt = 0; attempt < kHits; ++attempt) {
        const auto row = (static_cast<std::int64_t>(attempt + 1) * 97) % count;
        const auto args = args_for(row);
        const auto start = Clock::now();
        const auto actual = owner.query(kPoint, args);
        result.hits[attempt] = elapsed(start);
        require(actual.rows.size() == 1, "indexed point cardinality differs");
        verify(actual.rows.front(), row);
    }
    for (std::size_t attempt = 0; attempt < kMisses; ++attempt) {
        // A live separator exists between every two miss positions, even at the smallest scale.
        const std::array offsets{count / 2, count / 5, (count / 5) * 3, (count / 5) * 4};
        static_assert(offsets.size() == kMisses);
        const std::array args{Value{-1}, Value{leading(offsets[attempt])}};
        const auto start = Clock::now();
        const auto actual = owner.query(kPoint, args);
        result.misses[attempt] = elapsed(start);
        require(actual.rows.empty(), "absent second coordinate unexpectedly found a row");
    }
    if (retained_checkpoint) {
        const std::array args{Value{-1}, Value{leading(count / 2)}};
        const auto admit = Clock::now();
        owner.begin();
        require(owner.execute(kDelete, args) == 0, "checkpoint warmup expected an absent pair");
        owner.rollback();
        result.checkpoint_warmup = elapsed(admit);
        require(std::filesystem::file_size(path) == result.extent_loaded,
                "checkpoint warmup must not change the durable main extent");
    }
    const auto update_row = (count / 2 / 64) * 64 - 1;
    const auto erase_row = count / 4;
    const auto mutate = [&](std::string_view sql, std::int64_t row, std::int64_t& prepare,
                            std::int64_t& commit) {
        const auto args = args_for(row);
        const auto start = Clock::now();
        owner.begin();
        require(owner.execute(sql, args) == 1, "mutation cardinality differs");
        prepare = elapsed(start);
        const auto commit_start = Clock::now();
        owner.commit();
        owner.checkpoint();
        commit = elapsed(commit_start);
    };
    mutate(kUpdate, update_row, result.update, result.update_commit);
    mutate(kDelete, erase_row, result.erase, result.erase_commit);
    result.extent_mutated = std::filesystem::file_size(path);
    result.after = take(bench::capture_metrics());
    result.wall = elapsed(started);
    const auto verify_window = [&](const auto& actual, std::int64_t first, std::int64_t end) {
        const auto removed = erase_row >= first && erase_row < end;
        require(std::cmp_equal(actual.rows.size(), end - first - static_cast<std::int64_t>(removed)),
                "whole row oracle cardinality differs");
        std::size_t index = 0;
        for (auto row = first; row < end; ++row) {
            if (row != erase_row) {
                verify(actual.rows[index++], row, row == update_row);
            }
        }
    };
    if (count <= 100000) {
        verify_window(owner.query("SELECT a,b,payload FROM pairs ORDER BY b,a"), 0, count);
    } else {
        // Bounded disjoint leading-key windows keep the complete oracle inside the public
        // query result and statement work limits. Every expected row belongs to one window.
        constexpr std::int64_t rows_per_window = 32'768;
        for (std::int64_t first = 0; first < count; first += rows_per_window) {
            const auto end = std::min(first + rows_per_window, count);
            const std::array args{Value{leading(first)}, Value{leading(end - 1) + 1}};
            const auto actual =
                owner.query("SELECT a,b,payload FROM pairs WHERE b>=? AND b<? ORDER BY b,a", args);
            verify_window(actual, first, end);
        }
    }
    return result;
}

void print(const Measurement& result, std::int64_t rows, std::string_view mode) {
    const auto array = [](const auto& items) {
        std::cout << '[';
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (i != 0) {
                std::cout << ',';
            }
            std::cout << items[i];
        }
        std::cout << ']';
    };
    std::cout << "{\"rows\":" << rows << ",\"mode\":\"" << mode << "\",\"oracle_rows\":" << rows - 1
              << ",\"load_ns\":" << result.load << ",\"canonical_miss_ns\":" << result.canonical_miss
              << ",\"checkpoint_warmup_ns\":" << result.checkpoint_warmup
              << ",\"reopen_ns\":" << result.reopen << ",\"hits_ns\":";
    array(result.hits);
    std::cout << ",\"misses_ns\":";
    array(result.misses);
    std::cout << ",\"update_ns\":" << result.update << ",\"update_commit_ns\":" << result.update_commit
              << ",\"delete_ns\":" << result.erase << ",\"delete_commit_ns\":" << result.erase_commit
              << ",\"main_extent_loaded\":" << result.extent_loaded
              << ",\"main_extent_mutated\":" << result.extent_mutated << ",\"process_metrics\":";
    take(bench::write_process_metrics(std::cout, result.before, result.after, result.wall));
    std::cout << "}\n";
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 4 || (argc == 5 && (std::string_view{argv[4]} == "canonical" ||
                                        std::string_view{argv[4]} == "retained-checkpoint")),
            "usage: pair_probe native|reference path rows [canonical|retained-checkpoint]");
    const bool canonical = argc == 5 && std::string_view{argv[4]} == "canonical";
    const bool retained_checkpoint = argc == 5 && std::string_view{argv[4]} == "retained-checkpoint";
    const std::string_view mode{argv[1]}, input{argv[3]};
    std::int64_t rows = 0;
    const auto parsed = std::from_chars(input.data(), input.data() + input.size(), rows);
    require(parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() && rows >= 1000 &&
                rows <= 1'000'000,
            "row scale outside admitted probe bounds");
    require(mode == "native" || mode == "reference", "invalid comparison arm");
    print(mode == "native" ? run<Native>(argv[2], rows, canonical, retained_checkpoint)
                           : run<External>(argv[2], rows, canonical, retained_checkpoint),
          rows, mode);
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
