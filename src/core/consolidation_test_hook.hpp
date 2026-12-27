// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#ifndef GLIFISTORE_VFS_FAULT_TESTING
#error The private consolidation observer is available only in the fault engine
#endif

#include <cassert>
#include <utility>

namespace glifistore::detail::consolidation_testing {

struct Observer {
    void* context;
    void (*callback)(void*) noexcept;
};

inline thread_local const Observer* before_commit_observer = nullptr;

/// Borrows the observer and its context on the calling thread for the scope lifetime.
class ObserverScope {
  public:
    /// Installs the observer and saves any outer scope for restoration.
    explicit ObserverScope(Observer& observer) noexcept
        : previous_(std::exchange(before_commit_observer, &observer)) {
        assert(observer.callback);
    }

    /// Restores the outer scope after synchronous dispatch has returned.
    ~ObserverScope() {
        before_commit_observer = previous_;
    }

    ObserverScope(const ObserverScope&) = delete;
    ObserverScope& operator=(const ObserverScope&) = delete;

  private:
    const Observer* previous_;
};

/// Consumes the observer before invoking it with workers joined and no commit lock held by the caller.
inline void observe_before_commit() noexcept {
    if (const auto* observer = std::exchange(before_commit_observer, nullptr)) {
        observer->callback(observer->context);
    }
}

} // namespace glifistore::detail::consolidation_testing
