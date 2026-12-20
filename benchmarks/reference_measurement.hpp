// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/core/codec.hpp"
#include "platform/benchmark_process_metrics.hpp"

#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <new>
#include <optional>
#include <ostream>
#include <sstream>
#include <utility>

namespace glifistore::bench {

using platform::BenchmarkProcessMetrics;

[[nodiscard]] inline Result<BenchmarkProcessMetrics> capture_metrics() {
    return platform::benchmark_process_metrics();
}

/// Validate cumulative counters before emitting a single JSON object.
///
/// The caller supplies the positive wall interval and an output stream.
/// A benchmark accepting the result must discard its whole record on failure.
[[nodiscard]] inline Result<void> write_process_metrics(std::ostream& output,
                                                        const BenchmarkProcessMetrics& before,
                                                        const BenchmarkProcessMetrics& after,
                                                        std::int64_t wall_ns) try {
    if (wall_ns <= 0 || before.process <= 0 || before.process != after.process ||
        before.start_abstime != after.start_abstime || before.cpu_user_ns > after.cpu_user_ns ||
        before.cpu_system_ns > after.cpu_system_ns || before.disk_read_bytes > after.disk_read_bytes ||
        before.disk_write_bytes > after.disk_write_bytes || before.block_input_ops > after.block_input_ops ||
        before.block_output_ops > after.block_output_ops || before.pageins > after.pageins ||
        before.context_switches > after.context_switches ||
        before.memory.peak_bytes > after.memory.peak_bytes ||
        (before.page_faults && after.page_faults && *before.page_faults > *after.page_faults) ||
        (before.energy_nj && after.energy_nj && *before.energy_nj > *after.energy_nj)) {
        return std::unexpected(Error{ErrorCode::io, "invalid native process accounting interval"});
    }
    const auto user = after.cpu_user_ns - before.cpu_user_ns;
    const auto system = after.cpu_system_ns - before.cpu_system_ns;
    const auto input = after.block_input_ops - before.block_input_ops;
    const auto writes = after.block_output_ops - before.block_output_ops;
    const auto read_bytes = after.disk_read_bytes - before.disk_read_bytes;
    const auto write_bytes = after.disk_write_bytes - before.disk_write_bytes;
    const auto cpu = core::checked_add(user, system);
    if (!cpu) {
        return std::unexpected(cpu.error());
    }
    const auto operations = core::checked_add(input, writes);
    if (!operations) {
        return std::unexpected(operations.error());
    }
    const auto faults = before.page_faults && after.page_faults
                            ? std::optional{*after.page_faults - *before.page_faults}
                            : std::nullopt;
    const auto energy = before.energy_nj && after.energy_nj && (*before.energy_nj || *after.energy_nj)
                            ? std::optional{*after.energy_nj - *before.energy_nj}
                            : std::nullopt;
    const auto wall = static_cast<double>(wall_ns);
    constexpr double kNanosecondsPerSecond = 1'000'000'000.0;
    const auto per_second = [wall](std::uint64_t quantity) {
        return static_cast<double>(quantity) / wall * kNanosecondsPerSecond;
    };
    std::ostringstream json;
    json.imbue(std::locale::classic());
    const auto emit_optional = [&](const std::optional<std::uint64_t>& value) {
        if (value) {
            json << *value;
        } else {
            json << "null";
        }
    };
    json << std::setprecision(std::numeric_limits<double>::max_digits10)
         << "{\"scope\":\"self_process\",\"wall_ns\":" << wall_ns << ",\"cpu_user_ns\":" << user
         << ",\"cpu_system_ns\":" << system << ",\"cpu_total_ns\":" << *cpu
         << ",\"cpu_utilization_percent\":" << static_cast<double>(*cpu) / wall * 100.0
         << ",\"disk_read_bytes\":" << read_bytes << ",\"disk_write_bytes\":" << write_bytes
         << ",\"disk_read_bytes_per_second\":" << per_second(read_bytes)
         << ",\"disk_write_bytes_per_second\":" << per_second(write_bytes) << ",\"block_input_ops\":" << input
         << ",\"block_output_ops\":" << writes << ",\"block_ops_per_second\":" << per_second(*operations)
         << ",\"page_faults\":";
    emit_optional(faults);
    json << ",\"pageins\":" << after.pageins - before.pageins
         << ",\"context_switches\":" << after.context_switches - before.context_switches << ",\"energy_nj\":";
    emit_optional(energy);
    json << ",\"average_power_watts\":";
    if (energy) {
        json << static_cast<double>(*energy) / wall;
    } else {
        json << "null";
    }
    json << ",\"current_rss_bytes\":" << after.memory.current_bytes
         << ",\"peak_rss_bytes\":" << after.memory.peak_bytes << '}';
    if (!json) {
        return std::unexpected(Error{ErrorCode::io, "cannot assemble native process accounting"});
    }
    const auto text = json.view();
    if (!std::in_range<std::streamsize>(text.size())) {
        return std::unexpected(Error{ErrorCode::limit, "native process accounting output extent"});
    }
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!output) {
        return std::unexpected(Error{ErrorCode::io, "cannot emit native process accounting"});
    }
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
} catch (const std::ios_base::failure&) {
    return glifistore::detail::failure_with_optional_text(ErrorCode::io,
                                                          "cannot emit native process accounting");
}

} // namespace glifistore::bench
