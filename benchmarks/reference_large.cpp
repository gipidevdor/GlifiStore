// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "reference_measurement.hpp"
#include "reference_native.hpp"
#include "reference_scale_sql.hpp"

#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Value;
using glifistore::bench::Native;
using glifistore::bench::Reference;
using Clock = std::chrono::steady_clock;

constexpr std::uint64_t mib = 1024U * 1024U;
constexpr std::uint64_t shard_mib = 32;
constexpr std::uint64_t maximum_mib = 32768;
constexpr std::size_t payload_bytes = 128U * 1024U;
constexpr std::int64_t rows_per_shard = 256;
constexpr std::int64_t batch_rows = 4;
constexpr std::string_view batch_sql = "INSERT INTO sample VALUES (?,?),(?,?),(?,?),(?,?)";
static_assert(rows_per_shard % batch_rows == 0);
static_assert(static_cast<std::uint64_t>(rows_per_shard) * payload_bytes == shard_mib * mib);
static_assert(maximum_mib * mib * 8 < std::numeric_limits<std::uint64_t>::max());

void require(bool condition, std::string_view explanation) {
    if (!condition) {
        throw std::runtime_error(std::string(explanation));
    }
}

template <class T> T take(Result<T> result) {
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

struct Options {
    std::string_view engine;
    std::uint64_t logical_mib;
    std::filesystem::path destination;
};

Options parse_options(int argc, char** argv) {
    require(argc == 4, "usage: reference large engine logical-MiB new-directory");
    const std::string_view engine(argv[1]);
    require(engine == "delta" || engine == "consolidated" || engine == "reference", "unknown engine");
    const std::string_view input(argv[2]);
    std::uint64_t requested = 0;
    const auto parsed = std::from_chars(input.data(), input.data() + input.size(), requested);
    require(parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() && requested >= shard_mib &&
                requested <= maximum_mib && requested % shard_mib == 0,
            "logical MiB must be a multiple of 32 between 32 and 32768");
    const std::filesystem::path destination(argv[3]);
    require(destination.is_absolute() && !destination.filename().empty(), "absolute new directory required");
    require(std::filesystem::is_directory(std::filesystem::symlink_status(destination.parent_path())),
            "scratch parent must be an existing real directory");
    require(std::filesystem::symlink_status(destination).type() == std::filesystem::file_type::not_found,
            "scratch destination already exists");
    const auto available = std::filesystem::space(destination.parent_path()).available;
    require(available != std::numeric_limits<std::uintmax_t>::max() && available >= requested * mib * 8,
            "insufficient scratch headroom for the requested logical extent");
    require(std::filesystem::create_directory(destination), "cannot create exclusive scratch directory");
    return {engine, requested, destination};
}

std::string payload(std::int64_t key) {
    // Both engines store identical bytes. The fixed prefix makes each row unique.
    std::string result(payload_bytes, static_cast<char>('a' + key % 26));
    const auto prefix = std::to_string(key);
    result.replace(0, prefix.size(), prefix);
    return result;
}

std::int64_t elapsed(Clock::time_point start) {
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
    require(ns > 0, "native clock did not advance");
    return ns;
}

void accumulate(std::int64_t& total, std::int64_t interval) {
    require(interval > 0 && total <= std::numeric_limits<std::int64_t>::max() - interval,
            "elapsed counter exhausted");
    total += interval;
}

struct Measurements {
    std::int64_t setup_ns = 0;
    std::int64_t load_ns = 0;
    std::int64_t commit_checkpoint_ns = 0;
    std::int64_t consolidation_ns = 0;
    std::int64_t scan_open_ns = 0;
    std::int64_t scan_ns = 0;
    std::int64_t verify_ns = 0;
    std::uint64_t main_bytes = 0;
    std::uint64_t read_payload_bytes = 0;
    std::uint64_t checked_rows = 0;
};

template <class Engine> Engine open_owner(const std::filesystem::path& path) {
    if constexpr (std::same_as<Engine, Native>) {
        return take(Native::open(path.string(), false, false));
    } else {
        return take(Reference::open(path.string(), true));
    }
}

std::filesystem::path shard_path(const Options& options, std::uint64_t index) {
    return options.destination /
           ("partition-" + std::to_string(index) + (options.engine == "reference" ? ".db" : ".gsdb"));
}

template <class Engine> void build_shard(const Options& options, std::uint64_t index, Measurements& metrics) {
    const auto path = shard_path(options, index);
    const auto first_key = static_cast<std::int64_t>(index) * rows_per_shard;
    auto start = Clock::now();
    auto owner = open_owner<Engine>(path);
    take(owner.execute("CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL, payload TEXT NOT NULL)"));
    take(glifistore::bench::begin(owner));
    accumulate(metrics.setup_ns, elapsed(start));
    start = Clock::now();
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(batch_rows * 2));
    for (std::int64_t row = 0; row < rows_per_shard; row += batch_rows) {
        values.clear();
        for (std::int64_t offset = 0; offset < batch_rows; ++offset) {
            const auto key = first_key + row + offset;
            values.emplace_back(key);
            values.emplace_back(payload(key));
        }
        take(owner.execute(batch_sql, values));
        require(std::cmp_equal(owner.changes(), batch_rows), "insert cardinality mismatch");
    }
    accumulate(metrics.load_ns, elapsed(start));
    start = Clock::now();
    take(glifistore::bench::commit(owner));
    if constexpr (std::same_as<Engine, Reference>) {
        take(owner.checkpoint());
    }
    accumulate(metrics.commit_checkpoint_ns, elapsed(start));
    if constexpr (std::same_as<Engine, Native>) {
        if (options.engine == "consolidated") {
            start = Clock::now();
            take(owner.consolidate());
            accumulate(metrics.consolidation_ns, elapsed(start));
        }
    }
    const auto bytes = std::filesystem::file_size(path);
    require(bytes <= std::numeric_limits<std::uint64_t>::max() - metrics.main_bytes,
            "file byte counter exhausted");
    metrics.main_bytes += bytes;
}

void verify(const QueryResult& result, std::int64_t first_key, Measurements& metrics) {
    require(result.columns.size() == 2 && std::cmp_equal(result.rows.size(), rows_per_shard),
            "scan shape mismatch");
    for (std::int64_t index = 0; index < rows_per_shard; ++index) {
        const auto key = first_key + index;
        const auto& row = result.rows[static_cast<std::size_t>(index)];
        require(row.values.size() == 2, "scan cell count mismatch");
        const auto* actual_key = std::get_if<std::int64_t>(&row.values[0]);
        const auto* text = std::get_if<std::string>(&row.values[1]);
        require(actual_key && *actual_key == key && text && *text == payload(key), "scan value mismatch");
        metrics.read_payload_bytes += text->size();
        ++metrics.checked_rows;
    }
}

template <class Engine> void scan_shard(const Options& options, std::uint64_t index, Measurements& metrics) {
    auto start = Clock::now();
    auto owner = open_owner<Engine>(shard_path(options, index));
    accumulate(metrics.scan_open_ns, elapsed(start));
    start = Clock::now();
    auto result = take(owner.query("SELECT id,payload FROM sample ORDER BY id"));
    accumulate(metrics.scan_ns, elapsed(start));
    start = Clock::now();
    verify(result, static_cast<std::int64_t>(index) * rows_per_shard, metrics);
    accumulate(metrics.verify_ns, elapsed(start));
}

template <class Engine> void run(const Options& options) {
    const auto partitions = options.logical_mib / shard_mib;
    Measurements metrics;
    const auto before = take(glifistore::bench::capture_metrics());
    const auto start = Clock::now();
    for (std::uint64_t index = 0; index < partitions; ++index) {
        build_shard<Engine>(options, index, metrics);
    }
    const auto load_wall_ns = elapsed(start);
    const auto scan_start = Clock::now();
    for (std::uint64_t index = 0; index < partitions; ++index) {
        scan_shard<Engine>(options, index, metrics);
    }
    const auto scan_wall_ns = elapsed(scan_start);
    const auto wall_ns = elapsed(start);
    const auto after = take(glifistore::bench::capture_metrics());
    require(metrics.read_payload_bytes == options.logical_mib * mib &&
                metrics.checked_rows == partitions * static_cast<std::uint64_t>(rows_per_shard),
            "complete dataset oracle mismatch");
    std::cout << "{\"status\":\"ok\",\"oracle\":\"verified\",\"engine\":\"" << options.engine
              << "\",\"workload\":\"large_partitioned_text\",\"logical_mib\":" << options.logical_mib
              << ",\"partitions\":" << partitions << ",\"rows\":" << metrics.checked_rows
              << ",\"logical_payload_bytes\":" << metrics.read_payload_bytes
              << ",\"main_bytes\":" << metrics.main_bytes << ",\"setup_ns\":" << metrics.setup_ns
              << ",\"load_ns\":" << metrics.load_ns
              << ",\"commit_checkpoint_ns\":" << metrics.commit_checkpoint_ns
              << ",\"consolidate_ns\":" << metrics.consolidation_ns
              << ",\"scan_open_ns\":" << metrics.scan_open_ns << ",\"scan_ns\":" << metrics.scan_ns
              << ",\"verify_ns\":" << metrics.verify_ns << ",\"load_wall_ns\":" << load_wall_ns
              << ",\"scan_wall_ns\":" << scan_wall_ns << ",\"wall_ns\":" << wall_ns
              << ",\"process_metrics\":";
    take(glifistore::bench::write_process_metrics(std::cout, before, after, wall_ns));
    std::cout << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    const auto options = parse_options(argc, argv);
    if (options.engine == "reference") {
        run<Reference>(options);
    } else {
        run<Native>(options);
    }
    return 0;
} catch (const std::exception& exception) {

    std::cerr << exception.what() << '\n';
    return 1;
}
