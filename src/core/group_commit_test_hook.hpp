// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#ifndef GLIFISTORE_VFS_FAULT_TESTING
#error The private group observer is available only in the fault engine
#endif

#include <cstddef>
#include <utility>

namespace glifistore::detail::group_commit_testing {

struct Observer {
    void* context;
    // The queued callback must never block or enter the engine: the queue lock is held.
    void (*queued)(void*) noexcept;
    // The leader's callback runs without queue, writer or file locks.
    void (*collect)(void*) noexcept;
    // A reader may pause only after its lane grant, before the shared file gate.
    void (*lane_granted)(void*) noexcept = nullptr;
    // The SELECT still owns its lane and private result after its final file access.
    void (*detached)(void*) noexcept = nullptr;
    // The pinned cursor will re-enter the file gate before any further use.
    void (*scan_pause)(void*) noexcept = nullptr;
    // The calling reader holds its input owners. Record bounded work without reentry.
    void (*join_preview)(void*, std::size_t) noexcept = nullptr;
    // Signal one failed initial shared attempt without owning a file or queue lock.
    void (*gate_wait)(void*) noexcept = nullptr;
    // Record a fully assigned ordinal before the ordinary demand check. Never block or reenter.
    void (*rank_ordinal)(void*, bool) noexcept = nullptr;
    // Count one settled private sort decision under the gate. Never block or reenter.
    void (*rank_decision)(void*) noexcept = nullptr;
};

inline thread_local const Observer* observer = nullptr;

class ObserverScope {
  public:
    explicit ObserverScope(const Observer& value) noexcept : previous_(std::exchange(observer, &value)) {}

    ~ObserverScope() {
        observer = previous_;
    }

    ObserverScope(const ObserverScope&) = delete;
    ObserverScope& operator=(const ObserverScope&) = delete;

  private:
    const Observer* previous_;
};

inline void observe_queued() noexcept {
    if (observer && observer->queued) {
        observer->queued(observer->context);
    }
}

inline void observe_lane_granted() noexcept {
    if (observer && observer->lane_granted) {
        observer->lane_granted(observer->context);
    }
}

inline void observe_gate_wait() noexcept {
    if (observer && observer->gate_wait) {
        observer->gate_wait(observer->context);
    }
}

inline void observe_scan_pause() noexcept {
    if (observer && observer->scan_pause) {
        observer->scan_pause(observer->context);
    }
}

inline void observe_detached() noexcept {
    if (observer && observer->detached) {
        observer->detached(observer->context);
    }
}

inline void observe_collect() noexcept {
    if (observer && observer->collect) {
        observer->collect(observer->context);
    }
}

} // namespace glifistore::detail::group_commit_testing
