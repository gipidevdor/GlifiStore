// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#ifndef GLIFISTORE_VFS_FAULT_TESTING
#error The private fault observer is available only in dedicated test variants
#endif

#include "glifistore/error.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <new>
#include <utility>

namespace glifistore::vfs::detail::testing {

enum class Operation { write, resize, sync, sync_parent, read, punch_hole };
enum class Boundary { before, after, partial };
enum class Effect { proceed, fail_io, fail_no_space, write_prefix, fail_diagnostic_allocation };

struct Event {
    Operation operation;
    Boundary boundary;
    const std::filesystem::path& path;
    std::uint64_t offset;
    std::uint64_t requested;
    std::uint64_t completed;
};

struct Decision {
    Effect effect = Effect::proceed;
    std::size_t prefix_bytes = 0;
};

struct Observer {
    void* context;
    Decision (*callback)(void*, const Event&) noexcept;
    /// Existing mutation-only traces keep their original event population by default.
    bool observe_reads = false;
};

inline thread_local Observer* current_observer = nullptr;
inline thread_local bool dispatching = false;

/// The thread-confined observer/context and all event path views must outlive dispatch.
/// Callbacks must not throw, reenter the VFS or change observer ownership.
class ObserverScope {
  public:
    /// Install a thread-local observer while retaining the preceding scope for restoration.
    explicit ObserverScope(Observer& observer) noexcept
        : previous_(std::exchange(current_observer, &observer)) {
        assert(!dispatching && observer.callback);
    }

    /// Restore the preceding hook after ensuring dispatch has returned.
    ~ObserverScope() {
        assert(!dispatching);
        current_observer = previous_;
    }

    ObserverScope(const ObserverScope&) = delete;
    ObserverScope& operator=(const ObserverScope&) = delete;

  private:
    Observer* previous_;
};

/// Guard callback dispatch against reentry and leave observation disabled outside its scope.
[[nodiscard]] inline Decision observe(const Event& event) noexcept {
    if (!current_observer || (event.operation == Operation::read && !current_observer->observe_reads)) {
        return {};
    }
    assert(!dispatching);
    dispatching = true;
    const auto decision = current_observer->callback(current_observer->context, event);
    dispatching = false;
    return decision;
}

/// Model exhaustion while constructing an I/O diagnostic, or return the selected diagnostic.
[[nodiscard]] inline Error injected_error(Effect effect) {
    if (effect == Effect::fail_diagnostic_allocation) {
        throw std::bad_alloc{};
    }
    return Error{ErrorCode::io, effect == Effect::fail_no_space ? "injected VFS no-space failure"
                                                                : "injected VFS I/O failure"};
}

} // namespace glifistore::vfs::detail::testing
