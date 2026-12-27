// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/core/codec.hpp"
#include "glifistore/error.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <cstdint>
#include <libproc.h>
#include <limits>
#include <optional>
#include <sys/proc_info.h>
#include <sys/resource.h>
#include <unistd.h>
#include <utility>

namespace glifistore::platform {

/// Cumulative native accounting for a single process, with optional SDK fields.
struct BenchmarkProcessMetrics {
    pid_t process = 0;
    std::uint64_t start_abstime = 0;
    std::uint64_t cpu_user_ns = 0;
    std::uint64_t cpu_system_ns = 0;
    std::uint64_t disk_read_bytes = 0;
    std::uint64_t disk_write_bytes = 0;
    std::uint64_t block_input_ops = 0;
    std::uint64_t block_output_ops = 0;
    std::optional<std::uint64_t> page_faults;
    std::uint64_t pageins = 0;
    std::uint64_t context_switches = 0;
    std::optional<std::uint64_t> energy_nj;
    BenchmarkResidentMemory memory;
};

namespace detail {

[[nodiscard]] inline Result<std::uint64_t> benchmark_timeval_ns(const timeval& value) {
    constexpr std::uint64_t kNanosecondsPerSecond = 1'000'000'000;
    constexpr std::uint64_t kNanosecondsPerMicrosecond = 1'000;
    if (!std::in_range<std::uint64_t>(value.tv_sec) || value.tv_usec < 0 || value.tv_usec >= 1'000'000) {
        return std::unexpected(Error{ErrorCode::io, "invalid native process time"});
    }
    const auto seconds =
        core::checked_multiply(static_cast<std::uint64_t>(value.tv_sec), kNanosecondsPerSecond);
    if (!seconds) {
        return std::unexpected(seconds.error());
    }
    return core::checked_add(*seconds,
                             static_cast<std::uint64_t>(value.tv_usec) * kNanosecondsPerMicrosecond);
}

[[nodiscard]] inline Result<void> benchmark_disk_counters(BenchmarkProcessMetrics& metrics) {
#if defined(RUSAGE_INFO_V6)
    rusage_info_v6 current{};
    // ES.48: Darwin's historical opaque output-pointer signature requires this
    // cast; RUSAGE_INFO_V6 identifies the exact, live SDK structure extent.
    if (proc_pid_rusage(metrics.process, RUSAGE_INFO_V6, reinterpret_cast<rusage_info_t*>(&current)) == 0) {
        metrics.start_abstime = current.ri_proc_start_abstime;
        metrics.disk_read_bytes = current.ri_diskio_bytesread;
        metrics.disk_write_bytes = current.ri_diskio_byteswritten;
        metrics.pageins = current.ri_pageins;
        metrics.energy_nj = current.ri_energy_nj;
        return {};
    }
#endif
    rusage_info_v2 baseline{};
    // ES.48: use the SDK V2 structure for the requested fallback flavor.
    if (proc_pid_rusage(metrics.process, RUSAGE_INFO_V2, reinterpret_cast<rusage_info_t*>(&baseline)) != 0) {
        return std::unexpected(Error{ErrorCode::io, "cannot read native process disk accounting"});
    }
    metrics.start_abstime = baseline.ri_proc_start_abstime;
    metrics.disk_read_bytes = baseline.ri_diskio_bytesread;
    metrics.disk_write_bytes = baseline.ri_diskio_byteswritten;
    metrics.pageins = baseline.ri_pageins;
    return {};
}

} // namespace detail

/// Observe only the current process. The caller owns the wall-clock boundary.
[[nodiscard]] inline Result<BenchmarkProcessMetrics> benchmark_process_metrics() {
    BenchmarkProcessMetrics result;
    result.process = getpid();
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0 || usage.ru_inblock < 0 || usage.ru_oublock < 0 ||
        usage.ru_nvcsw < 0 || usage.ru_nivcsw < 0) {
        return std::unexpected(Error{ErrorCode::io, "cannot read native process accounting"});
    }
    const auto user = detail::benchmark_timeval_ns(usage.ru_utime);
    if (!user) {
        return std::unexpected(user.error());
    }
    const auto system = detail::benchmark_timeval_ns(usage.ru_stime);
    if (!system) {
        return std::unexpected(system.error());
    }
    const auto switches = core::checked_add(static_cast<std::uint64_t>(usage.ru_nvcsw),
                                            static_cast<std::uint64_t>(usage.ru_nivcsw));
    if (!switches) {
        return std::unexpected(switches.error());
    }
    result.cpu_user_ns = *user;
    result.cpu_system_ns = *system;
    result.block_input_ops = static_cast<std::uint64_t>(usage.ru_inblock);
    result.block_output_ops = static_cast<std::uint64_t>(usage.ru_oublock);
    result.context_switches = *switches;
    if (auto accounting = detail::benchmark_disk_counters(result); !accounting) {
        return std::unexpected(std::move(accounting.error()));
    }
    proc_taskinfo task{};
    static_assert(sizeof(task) <= static_cast<std::size_t>(std::numeric_limits<int>::max()));
    constexpr auto kTaskInfoSize = static_cast<int>(sizeof(task));
    if (proc_pidinfo(result.process, PROC_PIDTASKINFO, 0, &task, kTaskInfoSize) == kTaskInfoSize &&
        task.pti_faults >= 0) {
        result.page_faults = static_cast<std::uint64_t>(task.pti_faults);
    }
    const auto memory = benchmark_resident_memory();
    if (!memory) {
        return std::unexpected(memory.error());
    }
    result.memory = *memory;
    return result;
}

} // namespace glifistore::platform
