// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "platform/dispatch_batch.hpp"

#include "platform/target.hpp"

#include <algorithm>
#include <atomic>
#include <dispatch/dispatch.h>
#include <exception>
#include <new>

namespace glifistore::platform {
namespace {

using glifistore::detail::failure_with_optional_text;

struct Batch {
    std::size_t count;
    const void* context;
    void (*invoke)(const void*, std::size_t);
    std::atomic<std::size_t> next{1};
    std::atomic<std::size_t> completed{0};
    std::atomic<bool> cancelled{false};
    std::atomic_flag exception_claimed = ATOMIC_FLAG_INIT;
    std::exception_ptr exception;

    /// Borrow the synchronous callback context and keep bounded claims in the batch.
    Batch(std::size_t item_count, const void* borrowed_context, void (*callable)(const void*, std::size_t))
        : count(item_count), context(borrowed_context), invoke(callable) {}

    /// Signal cancellation after callback failure and let one lane retain an exception.
    void run(std::size_t index) noexcept {
        try {
            invoke(context, index);
        } catch (...) {
            cancelled.store(true, std::memory_order_release);
            if (!exception_claimed.test_and_set(std::memory_order_relaxed)) {
                exception = std::current_exception();
            }
        }
    }

    /// Claim indices atomically and recheck cancellation immediately before invocation.
    void drain() noexcept {
        while (!cancelled.load(std::memory_order_acquire)) {
            // The admitted count plus at most 16 terminal claims cannot overflow.
            const auto index = next.fetch_add(1, std::memory_order_relaxed);
            if (index >= count || cancelled.load(std::memory_order_acquire)) {
                break;
            }
            run(index);
        }
    }
};

/// Drain one lane, then acknowledge its outputs with a release operation.
void dispatch_lane(void* context, std::size_t) noexcept {
    auto& batch = *static_cast<Batch*>(context);
    batch.drain();
    // The RMW release sequence publishes every lane's writes and exception state.
    batch.completed.fetch_add(1, std::memory_order_release);
}

/// Convert the selected callback exception into the checked batch diagnostic.
[[nodiscard]] Result<void> outcome(const Batch& batch) noexcept {
    if (batch.exception) {
        try {
            std::rethrow_exception(batch.exception);
        } catch (const std::bad_alloc&) {
            return failure_with_optional_text(ErrorCode::limit, "Dispatch callback exhausted memory");
        } catch (...) {
            return failure_with_optional_text(ErrorCode::execution, "Dispatch callback failed");
        }
    }
    return {};
}

} // namespace

/// Validate limits, run the first callback and acknowledge all native lanes before returning.
[[nodiscard]] Result<void> dispatch_batch(std::size_t count, std::size_t worker_limit, const void* context,
                                          void (*invoke)(const void*, std::size_t)) {
    if (count > kMaximumDispatchItems) {
        return failure_with_optional_text(ErrorCode::limit, "Dispatch batch exceeds 1,000,000 items");
    }
    if (worker_limit == 0 || worker_limit > kMaximumDispatchWorkers) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "Dispatch requires 1..16 workers");
    }
    if (count == 0) {
        return {};
    }
    if (invoke == nullptr) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "Dispatch batch requires a callable");
    }
    Batch batch{count, context, invoke};
    batch.run(0);
    if (count > 1 && !batch.cancelled.load(std::memory_order_acquire)) {
        if (worker_limit == 1) {
            batch.drain();
        } else {
            const auto lanes = std::min(worker_limit, count - 1);
            // The SDK AUTO sentinel is a null queue. Spell the same value as
            // C++ nullptr without the SDK macro's C/nullability cast extensions.
            dispatch_apply_f(lanes, nullptr, &batch, dispatch_lane);
            // Native completion makes callbacks quiescent. Acquire also gives the
            // C++ writes an explicit acknowledgement before output/error inspection.
            if (batch.completed.load(std::memory_order_acquire) != lanes) {
                return failure_with_optional_text(ErrorCode::execution, "Dispatch completion mismatch");
            }
        }
    }
    return outcome(batch);
}

} // namespace glifistore::platform
