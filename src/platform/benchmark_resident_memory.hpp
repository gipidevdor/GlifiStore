// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstdint>
#include <mach/mach.h>
#include <sys/resource.h>

namespace glifistore::platform {

struct BenchmarkResidentMemory {
    std::uint64_t current_bytes = 0;
    std::uint64_t peak_bytes = 0;
};

/// The Darwin process high-water mark and Mach resident size are in bytes.
[[nodiscard]] inline Result<BenchmarkResidentMemory> benchmark_resident_memory() {
    mach_task_basic_info_data_t task{};
    mach_msg_type_number_t task_count = MACH_TASK_BASIC_INFO_COUNT;
    rusage usage{};
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&task),
                  &task_count) != KERN_SUCCESS ||
        getrusage(RUSAGE_SELF, &usage) != 0 || usage.ru_maxrss < 0) {
        return std::unexpected(Error{ErrorCode::io, "cannot read native process resident memory"});
    }
    return BenchmarkResidentMemory{task.resident_size, static_cast<std::uint64_t>(usage.ru_maxrss)};
}

} // namespace glifistore::platform
