// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "trace.hpp"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

constexpr std::size_t kSlotBytes = 16'384;
constinit Trace trace{};
constinit Cut armed{};
constinit std::atomic<pthread_t> owner{nullptr};

/// Admit only the calling thread after the native startup sequence.
bool observing() noexcept {
    const auto selected = owner.load(std::memory_order_acquire);
    return selected && pthread_equal(pthread_self(), selected) != 0;
}

/// Observe each requested pread and optionally stop at the second metadata
/// slot.
ssize_t traced_read(int descriptor, void* bytes, std::size_t count, off_t offset) {
    if (observing()) {
        if (trace.read_count < trace.reads.size()) {
            trace.reads[trace.read_count] = {static_cast<std::uint64_t>(offset), count};
        }
        ++trace.read_count;
        if (armed != Cut::none) {
            if (offset == 0) {
                count = std::min(count, kSlotBytes);
            } else if (offset == static_cast<off_t>(kSlotBytes)) {
                if (armed == Cut::end_of_file) {
                    return 0;
                }
                errno = EIO;
                return -1;
            }
        }
    }
    return ::pread(descriptor, bytes, count, offset);
}

/// Count fstat on the admitted caller thread and forward the native status.
int traced_stat(int descriptor, struct stat* status) {
    if (observing()) {
        ++trace.stat_count;
    }
    return ::fstat(descriptor, status);
}

struct Interposition {
    const void* replacement;
    const void* original;
};

// The native loader's interposition records carry ABI addresses as void
// pointers.
[[gnu::used, gnu::section("__DATA,__interpose")]] const std::array kInterpositions{
    Interposition{reinterpret_cast<const void*>(traced_read), reinterpret_cast<const void*>(::pread)},
    Interposition{reinterpret_cast<const void*>(traced_stat), reinterpret_cast<const void*>(::fstat)},
};

} // namespace

/// Start a fresh per-thread observation and arm the requested cut.
void start_trace(Cut cut) noexcept {
    trace = {};
    armed = cut;
    owner.store(pthread_self(), std::memory_order_release);
}

/// Stop observing before verification calls can contribute native requests.
Trace finish_trace() noexcept {
    owner.store(nullptr, std::memory_order_release);
    return trace;
}
