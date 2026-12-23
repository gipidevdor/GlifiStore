// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "reference_measurement.hpp"
#include "reference_scale_sql.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <concepts>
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
constexpr auto kSchema = "CREATE TABLE ranked (id INTEGER PRIMARY KEY NOT NULL, payload BIGINT NOT "
                         "NULL, guard BIGINT NOT NULL)";
constexpr auto kPoint = "UPDATE ranked SET payload = CASE WHEN guard < 0 THEN "
                        "payload + 3 ELSE payload - 2 END WHERE id = ?";
constexpr auto kRange = "UPDATE ranked SET payload = CASE WHEN id < ? THEN payload + 7 ELSE "
                        "payload - 2 END WHERE id >= ? AND id <= ?";
constexpr auto kRead = "SELECT id,payload,guard FROM ranked WHERE id >= ? AND id < ?";
constexpr std::int64_t kOracleWindow = 100'000;
constexpr std::int64_t kAttempts = 4;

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

    void checkpoint() {
        take(database_.checkpoint());
    }

    [[nodiscard]] std::uint64_t execute(std::string_view sql, std::span<const Value> args = {}) {
        return take(transaction_->execute(sql, args)).affected_rows;
    }

    template <typename Visit> void rows(std::int64_t count, const Visit& visit) {
        for (std::int64_t first = 0; first < count; first += kOracleWindow) {
            const std::array args{Value{first}, Value{std::min(first + kOracleWindow, count)}};
            auto pages = take(database_.query_pages(kRead, args));
            while (const auto next = take(pages.next())) {
                for (const auto& row : *next) {
                    visit(row);
                }
            }
        }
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

    void checkpoint() {
        take(database_.checkpoint());
    }

    [[nodiscard]] std::uint64_t execute(std::string_view sql, std::span<const Value> args = {}) {
        take(database_.execute(sql, args));
        return static_cast<std::uint64_t>(database_.changes());
    }

    template <typename Visit> void rows(std::int64_t count, const Visit& visit) {
        for (std::int64_t first = 0; first < count; first += kOracleWindow) {
            const std::array args{Value{first}, Value{std::min(first + kOracleWindow, count)}};
            const auto result = take(database_.query(kRead, args));
            for (const auto& row : result.rows) {
                visit(row);
            }
        }
    }

  private:
    bench::Reference database_;
};

[[nodiscard]] std::string insert_shape(std::int64_t count) {
    std::string sql = "INSERT INTO ranked VALUES ";
    for (std::int64_t row = 0; row < count; ++row) {
        sql += row == 0 ? "(?,?,?)" : ",(?,?,?)";
    }
    return sql;
}

[[nodiscard]] std::int64_t point_key(std::int64_t rows, std::int64_t attempt) noexcept {
    return rows * 3 / 4 + 13 * attempt;
}

[[nodiscard]] std::int64_t range_start(std::int64_t rows, std::int64_t attempt) noexcept {
    return rows * 7 / 8 + 13 * attempt;
}

[[nodiscard]] std::int64_t payload_for(std::int64_t rows, std::int64_t key) noexcept {
    auto payload = key * 2;
    for (std::int64_t attempt = 0; attempt < kAttempts; ++attempt) {
        if (key == point_key(rows, attempt)) {
            payload += key > 0 ? 3 : -2;
        }
        const auto first = range_start(rows, attempt);
        if (key >= first && key < first + 4) {
            payload += key < first + 2 ? 7 : -2;
        }
    }
    return payload;
}

struct Timing {
    std::array<std::int64_t, kAttempts> preparation_ns{};
    std::array<std::int64_t, kAttempts> durable_ns{};
    std::uint64_t affected{};
    std::uintmax_t extent_before{};
    std::uintmax_t extent_after{};
    std::int64_t total_ns{};
    bench::BenchmarkProcessMetrics before{};
    bench::BenchmarkProcessMetrics after{};
};

template <typename Owner>
Timing run_updates(Owner& owner, const std::filesystem::path& path, std::int64_t rows, bool range) {
    Timing timing;
    timing.extent_before = std::filesystem::file_size(path);
    timing.before = take(bench::capture_metrics());
    const auto started = Clock::now();
    for (std::int64_t attempt = 0; attempt < kAttempts; ++attempt) {
        const auto index = static_cast<std::size_t>(attempt);
        const auto first = range_start(rows, attempt);
        const std::array parameters{Value{first + 2}, Value{first}, Value{first + 3}};
        const std::array point{Value{point_key(rows, attempt)}};
        const auto preparation_started = Clock::now();
        owner.begin();
        const auto affected = range ? owner.execute(kRange, parameters) : owner.execute(kPoint, point);
        timing.preparation_ns[index] = elapsed(preparation_started);
        require(affected == (range ? 4U : 1U), "mutation cardinality differs");
        timing.affected += affected;
        const auto commit_started = Clock::now();
        owner.commit();
        owner.checkpoint();
        timing.durable_ns[index] = elapsed(commit_started);
    }
    timing.total_ns = elapsed(started);
    timing.after = take(bench::capture_metrics());
    timing.extent_after = std::filesystem::file_size(path);
    return timing;
}

void emit(std::string_view name, const Timing& timing) {
    const auto array = [](const auto& samples) {
        std::cout << '[';
        for (std::size_t index = 0; index < samples.size(); ++index) {
            if (index != 0) {
                std::cout << ',';
            }
            std::cout << samples[index];
        }
        std::cout << ']';
    };
    std::cout << "\"" << name << "\":{\"preparation_ns\":";
    array(timing.preparation_ns);
    std::cout << ",\"durable_ns\":";
    array(timing.durable_ns);
    std::cout << ",\"total_ns\":" << timing.total_ns << ",\"affected\":" << timing.affected
              << ",\"main_extent_before\":" << timing.extent_before
              << ",\"main_extent_after\":" << timing.extent_after << ",\"process_metrics\":";
    take(bench::write_process_metrics(std::cout, timing.before, timing.after, timing.total_ns));
    std::cout << '}';
}

template <typename Owner>
void run(const std::filesystem::path& path, std::int64_t count, std::string_view arm) {
    require(!std::filesystem::exists(path), "probe requires a private fresh database");
    const std::array holes{std::int64_t{17}, count / 8, count / 5, count / 3, count / 2};
    Timing point;
    Timing range;
    std::int64_t setup_ns = 0;
    {
        const auto setup = Clock::now();
        Owner owner(path);
        owner.begin();
        if constexpr (std::same_as<Owner, Native>) {
            static_cast<void>(owner.execute(std::string(kSchema) + " STORAGE ROW"));
        } else {
            static_cast<void>(owner.execute(kSchema));
        }
        constexpr std::int64_t batch = 512;
        const auto full_sql = insert_shape(batch);
        std::vector<Value> values;
        values.reserve(static_cast<std::size_t>(batch * 3));
        for (std::int64_t first = 0; first < count; first += batch) {
            const auto used = std::min(batch, count - first);
            values.clear();
            for (std::int64_t row = first; row < first + used; ++row) {
                values.emplace_back(row);
                values.emplace_back(row * 2);
                values.emplace_back(-row);
            }
            const auto sql = used == batch ? full_sql : insert_shape(used);
            require(std::cmp_equal(owner.execute(sql, values), used), "seed count differs");
        }
        owner.commit();
        owner.checkpoint();
        owner.begin();
        for (const auto key : holes) {
            const std::array args{Value{key}};
            require(owner.execute("DELETE FROM ranked WHERE id = ?", args) == 1,
                    "fragmentation count differs");
        }
        owner.commit();
        owner.checkpoint();
        setup_ns = elapsed(setup);
        point = run_updates(owner, path, count, false);
        range = run_updates(owner, path, count, true);
    }
    std::int64_t visited = 0;
    std::int64_t key = 0;
    std::uint64_t checksum = 0;
    {
        Owner reopened(path);
        reopened.rows(count, [&](const Row& row) {
            while (std::ranges::find(holes, key) != holes.end()) {
                ++key;
            }
            require(key < count && row.values.size() == 3 && row.values[0] == Value{key} &&
                        row.values[1] == Value{payload_for(count, key)} && row.values[2] == Value{-key},
                    "reopened cell differs from the independent expected relation");
            checksum = checksum * 1099511628211ULL + static_cast<std::uint64_t>(key) +
                       static_cast<std::uint64_t>(payload_for(count, key));
            ++key;
            ++visited;
        });
    }
    require(visited == count - static_cast<std::int64_t>(holes.size()) && key == count,
            "reopened cardinality differs");
    std::cout << "{\"arm\":\"" << arm << "\",\"source_rows\":" << count
              << ",\"width\":3,\"holes\":5,\"attempts\":" << kAttempts << ",\"setup_ns\":" << setup_ns
              << ",\"oracle_window\":" << kOracleWindow << ",\"verified_rows\":" << visited
              << ",\"checksum\":" << checksum << ',';
    emit("point", point);
    std::cout << ',';
    emit("range", range);
    std::cout << "}\n";
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: rank_probe native|reference PRIVATE_PATH ROWS");
    const std::string_view rows_text(argv[3]);
    std::int64_t rows = 0;
    const auto parsed = std::from_chars(rows_text.data(), rows_text.data() + rows_text.size(), rows);
    require(parsed.ec == std::errc{} && parsed.ptr == rows_text.data() + rows_text.size() && rows >= 1000 &&
                rows <= 1'000'000,
            "rank probe row extent outside admission");
    const std::string_view arm(argv[1]);
    if (arm == "native") {
        run<Native>(argv[2], rows, arm);
    } else if (arm == "reference") {
        run<External>(argv[2], rows, arm);
    } else {
        throw std::runtime_error("unknown rank probe arm");
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
