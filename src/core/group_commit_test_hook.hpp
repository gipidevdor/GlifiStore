// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#ifndef GLIFISTORE_VFS_FAULT_TESTING
#error The private group observer is available only in the fault engine
#endif

#include <utility>

namespace glifistore::detail::group_commit_testing {

struct Observer {
    void* context;
    // The queued callback must never block or enter the engine: the queue lock is held.
    void (*queued)(void*) noexcept;
    // The leader's callback runs without queue, writer or file locks.
    void (*collect)(void*) noexcept;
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

inline void observe_collect() noexcept {
    if (observer && observer->collect) {
        observer->collect(observer->context);
    }
}

} // namespace glifistore::detail::group_commit_testing
