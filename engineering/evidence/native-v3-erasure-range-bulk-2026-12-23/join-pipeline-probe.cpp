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
constexpr auto kBatch = std::int64_t{512};
constexpr auto kRepeated = std::size_t{7};
constexpr auto kQuery = "SELECT s.id,t.factor FROM (SELECT id,bucket,v1,v2,v3,v4 FROM fact "
                        "WHERE id >= ? AND id < ?) AS s JOIN dim d ON s.bucket=d.id "
                        "JOIN tier t ON d.factor=t.id ORDER BY s.id";
constexpr auto kProjectedJoin = "SELECT s.id,t.factor FROM (SELECT id,bucket FROM fact "
                                "WHERE id >= ? AND id < ?) AS s JOIN dim d ON s.bucket=d.id "
                                "JOIN tier t ON d.factor=t.id ORDER BY s.id";
constexpr auto kOrderedProjection = "SELECT id,v2 AS factor FROM fact WHERE id >= ? AND id < ? ORDER BY id";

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

    void execute(std::string_view sql, std::span<const Value> args = {}) {
        static_cast<void>(take(transaction_->execute(sql, args)));
    }

    void finish(bool consolidate) {
        take(transaction_->commit());
        transaction_.reset();
        if (consolidate) {
            take(database_.consolidate());
        }
        take(database_.checkpoint());
    }

    [[nodiscard]] QueryResult query(std::string_view sql, std::span<const Value> args) {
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

    void execute(std::string_view sql, std::span<const Value> args = {}) {
        take(database_.execute(sql, args));
    }

    void finish(bool consolidate) {
        require(!consolidate, "reference arm has a single placement");
        take(database_.execute("COMMIT"));
        take(database_.checkpoint());
    }

    [[nodiscard]] auto query(std::string_view sql, std::span<const Value> args) {
        return take(database_.query(sql, args));
    }

  private:
    bench::Reference database_;
};

[[nodiscard]] std::string insert_shape(std::int64_t count) {
    std::string sql = "INSERT INTO fact VALUES ";
    for (std::int64_t row = 0; row < count; ++row) {
        sql += row == 0 ? "(?,?,?,?,?,?)" : ",(?,?,?,?,?,?)";
    }
    return sql;
}

template <typename Owner>
void seed(const std::filesystem::path& path, std::int64_t count, bool consolidated) {
    require(!std::filesystem::exists(path), "probe requires a newly created file");
    Owner owner(path);
    owner.begin();
    owner.execute("CREATE TABLE fact (id BIGINT PRIMARY KEY NOT NULL,bucket "
                  "BIGINT NOT NULL,"
                  "v1 BIGINT NOT NULL,v2 BIGINT NOT NULL,v3 BIGINT NOT NULL,v4 "
                  "BIGINT NOT NULL)");
    owner.execute("CREATE TABLE dim (id BIGINT PRIMARY KEY NOT NULL,factor "
                  "BIGINT NOT NULL)");
    owner.execute("CREATE TABLE tier (id BIGINT PRIMARY KEY NOT NULL,factor "
                  "BIGINT NOT NULL)");
    owner.execute("INSERT INTO dim VALUES (0,0),(1,1),(2,2),(3,3),(4,0),(5,1),(6,2),(7,3)");
    owner.execute("INSERT INTO tier VALUES (0,0),(1,7),(2,14),(3,21)");
    const auto full = insert_shape(kBatch);
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(kBatch) * 6);
    for (std::int64_t first = 0; first < count; first += kBatch) {
        const auto group = std::min(kBatch, count - first);
        values.clear();
        for (auto row = first; row < first + group; ++row) {
            values.insert(values.end(), {Value{row}, Value{row % 8}, Value{-row}, Value{row * 3}, Value{17},
                                         Value{row % 11}});
        }
        const auto partial = group == kBatch ? std::string{} : insert_shape(group);
        owner.execute(group == kBatch ? full : partial, values);
    }
    owner.finish(consolidated);
}

template <typename Owner>
void read(const std::filesystem::path& path, std::int64_t rows, std::string_view shape,
          std::string_view mode) {
    require(std::filesystem::exists(path), "probe requires a seeded file");
    const auto requested = shape == "broad" ? rows : 32;
    const std::string_view sql = shape == "narrow_projected_join"       ? kProjectedJoin
                                 : shape == "narrow_ordered_projection" ? kOrderedProjection
                                                                        : kQuery;
    const auto before = take(bench::capture_metrics());
    const auto start = Clock::now();
    Owner owner(path);
    const auto reopen = elapsed(start);
    std::array<std::int64_t, kRepeated + 1> latency{};
    for (std::size_t call = 0; call < latency.size(); ++call) {
        const auto first =
            shape == "broad" ? 0 : (static_cast<std::int64_t>(call) * 193) % (rows - requested + 1);
        const auto end = first + requested;
        const std::array<Value, 2> args{Value{first}, Value{end}};
        const auto query_start = Clock::now();
        const auto result = owner.query(sql, args);
        latency[call] = elapsed(query_start);
        require(result.columns.size() == 2 && result.columns[0] == "id" && result.columns[1] == "factor",
                "pipeline result labels differ");
        require(std::cmp_equal(result.rows.size(), requested), "pipeline oracle cardinality differs");
        for (std::int64_t ordinal = 0; ordinal < requested; ++ordinal) {
            const auto id = first + ordinal;
            const auto& row = result.rows[static_cast<std::size_t>(ordinal)];
            require(row.values.size() == 2 && row.values[0] == Value{id} &&
                        row.values[1] == Value{shape == "narrow_ordered_projection" ? id * 3 : id % 4 * 7},
                    "pipeline typed row oracle differs");
        }
    }
    const auto after = take(bench::capture_metrics());
    const auto wall = elapsed(start);
    std::cout << "{\"rows\":" << rows << ",\"shape\":\"" << shape << "\",\"mode\":\"" << mode
              << "\",\"oracle_rows\":" << requested << ",\"reopen_ns\":" << reopen << ",\"query_ns\":[";
    for (std::size_t call = 0; call < latency.size(); ++call) {
        if (call != 0) {
            std::cout << ',';
        }
        std::cout << latency[call];
    }
    std::cout << "],\"process_metrics\":";
    take(bench::write_process_metrics(std::cout, before, after, wall));
    std::cout << "}\n";
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 6, "usage: join_pipeline_probe seed|read "
                       "native_delta|native_consolidated|reference path rows "
                       "broad|narrow|narrow_projected_join|narrow_ordered_projection");
    const std::string_view command{argv[1]}, mode{argv[2]}, input{argv[4]}, shape{argv[5]};
    std::int64_t rows = 0;
    const auto parsed = std::from_chars(input.data(), input.data() + input.size(), rows);
    require(parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() && rows >= 1000 &&
                rows <= 100000,
            "row scale outside admitted probe bounds");
    require(mode == "native_delta" || mode == "native_consolidated" || mode == "reference",
            "invalid comparison arm");
    require(shape == "broad" || shape == "narrow" || shape == "narrow_projected_join" ||
                shape == "narrow_ordered_projection",
            "invalid comparison shape");
    if (command == "seed") {
        if (mode == "reference") {
            seed<External>(argv[3], rows, false);
        } else {
            seed<Native>(argv[3], rows, mode == "native_consolidated");
        }
    } else {
        require(command == "read", "invalid probe operation");
        if (mode == "reference") {
            read<External>(argv[3], rows, shape, mode);
        } else {
            read<Native>(argv[3], rows, shape, mode);
        }
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
