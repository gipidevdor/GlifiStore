// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using glifistore::CommitMetrics;
using glifistore::Database;
using glifistore::Result;
using glifistore::Value;
using Clock = std::chrono::steady_clock;
static_assert(Clock::is_steady);

/// One invalid result rejects the complete diagnostic before publishing any sample.
void require(bool valid, std::string_view message) {
    if (!valid) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> [[nodiscard]] T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

struct Options {
    std::filesystem::path parent;
    std::int64_t rows{};
    std::string_view type;
    std::size_t iterations{};
};

/// Admit only the fixed cohort dimensions and a bounded sample count.
[[nodiscard]] Options options(std::span<const std::string_view> args) {
    require(args.size() == 8 && args[0] == "--directory" && !args[1].empty() && args[2] == "--rows" &&
                args[4] == "--type" && args[6] == "--iterations",
            "expected --directory PARENT --rows 100000|1000000 --type bigint|text --iterations 1..63");
    require(args[3] == "100000" || args[3] == "1000000", "unsupported row count");
    require(args[5] == "bigint" || args[5] == "text", "unsupported value type");
    std::size_t iterations{};
    const auto number = args[7];
    const auto parsed = std::from_chars(number.data(), number.data() + number.size(), iterations);
    require(parsed.ec == std::errc{} && parsed.ptr == number.data() + number.size() && iterations > 0 &&
                iterations <= 63,
            "iterations outside 1..63");
    require(std::filesystem::is_directory(args[1]), "expected an existing benchmark parent directory");
    return {args[1], args[3] == "100000" ? 100'000 : 1'000'000, args[5], iterations};
}

/// Own one exclusively-created child of the caller's parent, including only this fixture and WAL.
class Fixture {
  public:
    explicit Fixture(const std::filesystem::path& parent)
        : directory_(parent / ("writer-probe-" + std::to_string(Clock::now().time_since_epoch().count()))) {
        require(std::filesystem::create_directory(directory_), "scratch directory already exists");
    }

    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    ~Fixture() {
        if (owned_) {
            std::error_code ignored;
            std::filesystem::remove_all(directory_, ignored);
        }
    }

    [[nodiscard]] std::filesystem::path path() const {
        return directory_ / "writer.gsdb";
    }

    void cleanup() {
        std::filesystem::remove_all(directory_);
        owned_ = false;
    }

  private:
    std::filesystem::path directory_;
    bool owned_ = true;
};

/// The update and its oracle use exact same-width, independently reproducible payloads.
[[nodiscard]] Value payload(const Options& input, bool changed) {
    if (input.type == "text") {
        return std::string(16, changed ? 'b' : 'a');
    }
    return std::int64_t{changed ? 1 : 0};
}

/// Use one explicit fixture transaction and two bounded bind shapes.
void seed(const std::filesystem::path& path, const Options& input) {
    const auto db = take(Database::open(path, {.max_workers = 1}));
    auto owner = take(db.begin_transaction());
    static_cast<void>(take(owner.execute(
        input.type == "text" ? "CREATE TABLE edits (id BIGINT PRIMARY KEY, v TEXT NOT NULL) STORAGE ROW"
                             : "CREATE TABLE edits (id BIGINT PRIMARY KEY, v BIGINT NOT NULL) STORAGE ROW")));
    constexpr std::int64_t batch = 1'024;
    std::string sql = "INSERT INTO edits VALUES ";
    for (std::int64_t index = 0; index < batch; ++index) {
        sql += index == 0 ? "(?,?)" : ",(?,?)";
    }
    std::vector<Value> values;
    values.reserve(2 * batch);
    const auto base = payload(input, false);
    for (std::int64_t first = 0; first < input.rows; first += batch) {
        const auto count = std::min(batch, input.rows - first);
        values.clear();
        for (std::int64_t row = 1; row <= count; ++row) {
            values.emplace_back(first + row);
            values.push_back(base);
        }
        const auto length = sql.size() - static_cast<std::size_t>(batch - count) * 6;
        const auto inserted = take(owner.execute(std::string_view(sql).substr(0, length), values));
        require(inserted.affected_rows == static_cast<std::uint64_t>(count), "incomplete seed batch");
    }
    success(owner.commit());
    success(db.checkpoint());
}

struct Sample {
    std::string_view phase;
    std::size_t iteration;
    std::int64_t id;
    std::int64_t prepare_ns;
    std::int64_t commit_ns;
    std::int64_t checkpoint_ns;
    CommitMetrics receipt;
};

/// SQL, durable publication and subsequent checkpoint have adjacent time boundaries.
[[nodiscard]] Sample update(const Database& db, const Options& input, std::int64_t id, std::string_view phase,
                            std::size_t iteration, const std::filesystem::path& wal, bool checkpoint) {
    const std::array arguments{payload(input, true), Value{id}};
    const auto begin = Clock::now();
    auto owner = take(db.begin_transaction());
    const auto changed = take(owner.execute("UPDATE edits SET v = ? WHERE id = ?", arguments));
    require(changed.affected_rows == 1, "point update missed its unique row");
    const auto prepared = Clock::now();
    const auto observed = owner.commit_with_metrics();
    const auto published = Clock::now();
    if (!observed) {
        throw std::runtime_error(observed.error().message);
    }
    if (checkpoint) {
        success(db.checkpoint());
    }
    const auto settled = checkpoint ? Clock::now() : published;
    require(observed->has_value(), "durable commit lacks caller receipt");
    if (checkpoint) {
        require(std::filesystem::file_size(wal) == 0, "checkpoint left resident WAL");
    }
    const auto ns = [](Clock::duration duration) {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
    };
    return {phase,     iteration, id, ns(prepared - begin), ns(published - prepared), ns(settled - published),
            **observed};
}

/// Bounded key arithmetic never exceeds 126 × 7919.
[[nodiscard]] std::int64_t key(std::size_t ordinal, std::int64_t rows) noexcept {
    return 1 + (static_cast<std::int64_t>(ordinal + 1) * 7'919) % rows;
}

/// Reopen after fixture creation, warm one point and collect two equal-size settlement profiles.
[[nodiscard]] std::vector<Sample> measure(const std::filesystem::path& path, const Options& input) {
    const auto db = take(Database::open(path, {.max_workers = 1, .collect_commit_metrics = true}));
    const auto wal = std::filesystem::path(path.string() + ".wal");
    const auto warm = update(db, input, 1, "warmup", 0, wal, true);
    std::vector<Sample> samples;
    samples.reserve(2 * input.iterations);
    for (std::size_t index = 0; index < 2 * input.iterations; ++index) {
        const auto iteration = index % input.iterations + 1;
        const bool prefix = index < input.iterations;
        const auto sample = update(db, input, key(index, input.rows), prefix ? "prefix" : "checkpoint",
                                   iteration, wal, !prefix || iteration == input.iterations);
        require(sample.receipt.generation == warm.receipt.generation + index + 1 &&
                    sample.receipt.frames > 0 && sample.receipt.wal.syncs > 0,
                "missing or nonconsecutive physical publication");
        samples.push_back(sample);
    }
    return samples;
}

/// Reopen through the public database API and verify the exact changed rows independently.
void verify(const std::filesystem::path& path, const Options& input) {
    const auto db = take(Database::open(path, {.max_workers = 1}));
    const auto changed = payload(input, true);
    const auto check = [](const glifistore::QueryResult& result, const Value& expected) {
        require(result.rows.size() == 1 && result.rows.front().values.size() == 1 &&
                    result.rows.front().values.front() == expected,
                "reopened SQL oracle differs");
    };
    check(take(db.query("SELECT COUNT(*) FROM edits")), Value{input.rows});
    const std::array parameters{changed};
    const auto count = static_cast<std::int64_t>(2 * input.iterations + 1);
    check(take(db.query("SELECT COUNT(*) FROM edits WHERE v = ?", parameters)), Value{count});
    const auto point = [&](std::int64_t id) {
        const std::array binding{Value{id}};
        check(take(db.query("SELECT v FROM edits WHERE id = ?", binding)), changed);
    };
    point(1);
    for (std::size_t index = 0; index < 2 * input.iterations; ++index) {
        point(key(index, input.rows));
    }
}

/// Emit the selected physical transport by name.
[[nodiscard]] constexpr std::string_view protocol(glifistore::CommitProtocol profile) noexcept {
    using enum glifistore::CommitProtocol;
    switch (profile) {
    case ordinary_redo:
        return "ordinary_redo";
    case retained_redo:
        return "retained_redo";
    case deferred_home:
        return "deferred_home";
    case cow_intent:
        return "cow_intent";
    case sealed_tail:
        return "sealed_tail";
    }
    return "unknown";
}

/// Emit only complete observations. No stream work overlaps a measured clock interval.
void report(const Options& input, std::span<const Sample> samples) {
    std::cout
        << "rows,type,phase,iteration,id,prepare_ns,commit_ns,checkpoint_ns,commit_checkpoint_ns,total_ns,"
           "generation,frames,protocol,prior_records,prior_wal_bytes,main_write_bytes,main_writes,"
           "main_syncs,main_sync_wait_ns,wal_write_bytes,wal_writes,wal_syncs,wal_sync_wait_ns,"
           "read_gate_wait_ns,publication_ns\n";
    for (const auto& sample : samples) {
        const auto& receipt = sample.receipt;
        const auto durable = sample.commit_ns + sample.checkpoint_ns;
        std::cout << input.rows << ',' << input.type << ',' << sample.phase << ',' << sample.iteration << ','
                  << sample.id << ',' << sample.prepare_ns << ',' << sample.commit_ns << ','
                  << sample.checkpoint_ns << ',' << durable << ',' << sample.prepare_ns + durable << ','
                  << receipt.generation << ',' << receipt.frames << ',' << protocol(receipt.protocol) << ','
                  << receipt.prior_records << ',' << receipt.prior_wal_bytes;
        for (const auto& file : {receipt.main, receipt.wal}) {
            std::cout << ',' << file.write_bytes << ',' << file.writes << ',' << file.syncs << ','
                      << file.sync_wait_ns;
        }
        std::cout << ',' << receipt.read_gate_wait_ns << ',' << receipt.publication_ns << '\n';
    }
    std::cout.flush();
    require(std::cout.good(), "writer probe output failed");
}

} // namespace

/// Run one private, bounded writer profile per invocation.
int main(int argc, char** argv) try {
    require(argc == 9, "expected --directory PARENT --rows N --type bigint|text --iterations I");
    std::array<std::string_view, 8> args{};
    for (int index = 1; index < argc; ++index) {
        args[static_cast<std::size_t>(index - 1)] = argv[index];
    }
    const auto input = options(args);
    Fixture fixture(input.parent);
    const auto path = fixture.path();
    seed(path, input);
    const auto samples = measure(path, input);
    verify(path, input);
    fixture.cleanup();
    report(input, samples);
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
