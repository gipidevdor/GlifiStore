// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/concurrency/parallel_executor.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <new>
#include <span>
#include <stop_token>
#include <system_error>
#include <thread>
#include <utility>

namespace glifistore::concurrency {
namespace {

constexpr std::size_t kMaximumWorkers = 16;
constexpr std::size_t kMaximumItems = 1000000;
constexpr std::size_t kMaximumClaimWidth = 32;
static_assert(kMaximumItems <=
              std::numeric_limits<std::size_t>::max() - (kMaximumWorkers + 1) * kMaximumClaimWidth);

using Invoke = void (*)(const void*, std::size_t);

class WorkerBatch;

class Batch {
  public:
    /// Binds the caller-owned callback and bounds the indices available to claim.
    Batch(std::size_t count, std::size_t width, const void* context, Invoke invoke) noexcept
        : count_(count), claim_width_(width), context_(context), invoke_(invoke) {}

    /// Chooses the scalar claim loop for one item per claim.
    void run() noexcept {
        if (claim_width_ == 1) {
            run_claims<false>();
        } else {
            run_claims<true>();
        }
    }

  private:
    friend class WorkerBatch;

    /// Publishes the cancellation request to the claiming participants.
    void cancel() noexcept {
        cancelled_.store(true, std::memory_order_release);
    }

    /// Signals cancellation and records one callback exception.
    void capture_exception() noexcept {
        cancel();
        if (!exception_claimed_.test_and_set(std::memory_order_relaxed)) {
            exception_ = std::current_exception();
        }
    }

    /// Claims disjoint index ranges and checks cancellation before each invocation.
    template <bool Grouped> void run_claims() noexcept {
        const auto width = Grouped ? claim_width_ : std::size_t{1};
        while (!cancelled_.load(std::memory_order_acquire)) {
            auto index = next_.fetch_add(width, std::memory_order_relaxed);
            if (index >= count_) {
                return;
            }
            const auto last = std::min(index + width, count_);
            do {
                if (cancelled_.load(std::memory_order_acquire)) {
                    return;
                }
                try {
                    invoke_(context_, index);
                } catch (...) {
                    capture_exception();
                    return;
                }
            } while (Grouped && ++index < last);
        }
    }

    const std::size_t count_;
    const std::size_t claim_width_;
    const void* const context_;
    const Invoke invoke_;
    std::atomic<std::size_t> next_{0};
    std::atomic<bool> cancelled_{false};
    std::atomic_flag exception_claimed_ = ATOMIC_FLAG_INIT;
    std::exception_ptr exception_;
};

// Keep each handoff on its own cache line on the native Apple target.
class alignas(128) Worker {
  public:
    /// Joins the thread before destroying the channel or wake state.
    ~Worker() {
        stop();
    }

    /// Posts a non-null borrow whose owner waits for this worker before releasing it.
    [[nodiscard]] bool post(Batch& batch) noexcept {
        // The acquired prior acknowledgement orders the worker's slot clear before reuse.
        if (pending_ != nullptr) {
            return false;
        }
        done_.store(false, std::memory_order_relaxed);
        pending_ = &batch;
        return true;
    }

    /// Publishes readiness before notifying the worker.
    void wake() noexcept {
        ready_.store(true, std::memory_order_release);
        ready_.notify_one();
    }

    /// Consumes posted jobs and acknowledges only after releasing each batch borrow.
    void start() {
        thread_ = std::jthread([this](std::stop_token stop_token) {
            while (true) {
                ready_.wait(false, std::memory_order_acquire);
                ready_.store(false, std::memory_order_relaxed);
                if (stop_token.stop_requested()) {
                    return;
                }
                {
                    // The readiness acquire publishes the slot and the borrowed batch.
                    if (auto* job = std::exchange(pending_, nullptr)) {
                        job->run();
                    } else {
                        protocol_failed_.store(true, std::memory_order_relaxed);
                    }
                }
                // All Batch accesses, including local job destruction, precede this acknowledgement.
                // Its notification uses pool-lifetime state, never the caller's borrowed stack Batch.
                done_.store(true, std::memory_order_release);
                done_.notify_one();
            }
        });
    }

    /// Waits until the worker releases its borrow and reports channel health.
    [[nodiscard]] bool acknowledge() const noexcept {
        if (!done_.load(std::memory_order_acquire)) {
            // Only the admitted caller can reset done_, after this acknowledgment returns.
            done_.wait(false, std::memory_order_acquire);
        }
        return !protocol_failed_.load(std::memory_order_relaxed);
    }

  private:
    /// Requests stop, wakes any waiter and joins the started thread.
    void stop() noexcept {
        if (thread_.joinable()) {
            thread_.request_stop();
            wake();
            thread_.join();
        }
    }

    Batch* pending_ = nullptr;
    std::atomic<bool> ready_{false};
    std::atomic<bool> done_{true};
    std::atomic<bool> protocol_failed_{false};
    std::jthread thread_;
};

class WorkerBatch {
    using Workers = std::span<Worker>;
    enum class Phase : std::uint8_t { posting, dispatched };

  public:
    /// Owns the complete dispatch and returns a callback failure only after all acknowledgments.
    [[nodiscard]] static std::exception_ptr run(Workers workers, bool& poisoned, std::size_t count,
                                                std::size_t width, const void* context,
                                                Invoke invoke) noexcept {
        WorkerBatch dispatch(workers, poisoned, count, width, context, invoke);
        for (auto& worker : workers) {
            if (!worker.post(dispatch.batch_)) {
                // Cancellation precedes every notification, so a failed post starts no callbacks.
                dispatch.batch_.cancel();
                poisoned = true;
                break;
            }
            ++dispatch.posted_;
        }
        dispatch.wake_posted();
        dispatch.batch_.run();
        dispatch.join_posted();
        return std::move(dispatch.batch_.exception_);
    }

  private:
    /// Binds the admitted worker prefix to this batch's lifetime.
    WorkerBatch(Workers workers, bool& poisoned, std::size_t count, std::size_t width, const void* context,
                Invoke invoke) noexcept
        : batch_(count, width, context, invoke), workers_(workers), poisoned_(poisoned) {}

    /// Drains every accepted job before destroying its batch, including during early exits.
    ~WorkerBatch() {
        if (posted_ != 0) {
            batch_.cancel();
            if (phase_ == Phase::posting) {
                wake_posted();
            }
            join_posted();
        }
    }

    /// Borrows exactly the worker prefix that accepted this batch.
    [[nodiscard]] Workers posted_workers() const noexcept {
        return workers_.first(posted_);
    }

    /// Starts every accepted worker after the last attempted post.
    void wake_posted() noexcept {
        for (auto& worker : posted_workers()) {
            worker.wake();
        }
        phase_ = Phase::dispatched;
    }

    /// Waits for every accepted worker and settles any channel failure under admission.
    void join_posted() noexcept {
        for (const auto& worker : posted_workers()) {
            // Every acknowledgment releases a borrow, even if a channel already failed.
            poisoned_ |= !worker.acknowledge();
        }
        posted_ = 0;
    }

    Batch batch_;
    Workers workers_;
    bool& poisoned_;
    std::size_t posted_ = 0;
    Phase phase_ = Phase::posting;
};

class Admission {
  public:
    /// Guards the caller's already-acquired admission flag.
    explicit Admission(std::atomic_flag& gate) noexcept : gate_(gate) {}

    /// Releases the batch gate after all admitted work is quiescent.
    ~Admission() {
        gate_.clear(std::memory_order_release);
    }

    Admission(const Admission&) = delete;
    Admission& operator=(const Admission&) = delete;

  private:
    std::atomic_flag& gate_;
};

} // namespace

struct ParallelExecutor::Impl {
    const std::size_t worker_count;
    std::atomic_flag admitted = ATOMIC_FLAG_INIT;
    bool poisoned = false;
    std::unique_ptr<Worker[]> workers;

    /// Owns all background wake states before starting their threads.
    explicit Impl(std::size_t maximum_workers)
        : worker_count(maximum_workers),
          workers(maximum_workers > 1 ? std::make_unique<Worker[]>(maximum_workers - 1) : nullptr) {
        for (auto& worker : background_workers()) {
            worker.start();
        }
    }

    /// Borrows the fixed background worker set for the admitted caller.
    [[nodiscard]] std::span<Worker> background_workers() noexcept {
        return {workers.get(), worker_count - 1};
    }
};

/// Takes ownership of the validated worker pool.
ParallelExecutor::ParallelExecutor(ConstructionToken, std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

ParallelExecutor::~ParallelExecutor() = default;

/// Bounds the pool size and maps construction failures to checked errors.
[[nodiscard]] Result<std::unique_ptr<ParallelExecutor>> ParallelExecutor::create(std::size_t max_workers) {
    if (max_workers == 0 || max_workers > kMaximumWorkers) {
        return glifistore::detail::failure_with_optional_text(
            ErrorCode::invalid_argument, "executor requires 1..16 workers including the caller");
    }
    try {
        auto impl = std::make_unique<Impl>(max_workers);
        return std::make_unique<ParallelExecutor>(ConstructionToken{}, std::move(impl));
    } catch (const std::bad_alloc&) {
        return glifistore::detail::failure_with_optional_text(
            ErrorCode::limit, "insufficient memory to create parallel executor");
    } catch (const std::system_error&) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::busy,
                                                              "cannot start parallel executor workers");
    }
}

/// Runs the admission path for an empty batch or a missing callback.
[[nodiscard]] Result<void> ParallelExecutor::parallel_for(std::size_t count) {
    return parallel_for_impl(count, nullptr, nullptr);
}

/// Runs an admitted batch on the caller and any selected workers, then reports failures after they finish.
[[nodiscard]] Result<void> ParallelExecutor::parallel_for_impl(std::size_t count, const void* context,
                                                               void (*invoke)(const void*, std::size_t)) {
    if (count > kMaximumItems) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::limit,
                                                              "parallel batch exceeds 1,000,000 items");
    }
    if (impl_->admitted.test_and_set(std::memory_order_acquire)) {
        return glifistore::detail::failure_with_optional_text(
            ErrorCode::busy, "parallel executor already has an admitted batch");
    }
    const Admission admission(impl_->admitted);
    if (impl_->poisoned) {
        return glifistore::detail::failure_with_optional_text(
            ErrorCode::closed, "parallel executor requires recreation after a channel failure");
    }
    if (count == 0) {
        return {};
    }
    if (invoke == nullptr) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::invalid_argument,
                                                              "parallel batch requires a callable");
    }
    const auto workers = impl_->background_workers();
    const auto background_count = std::min(count - 1, workers.size());
    try {
        if (background_count == 0) {
            for (std::size_t index = 0; index < count; ++index) {
                invoke(context, index);
            }
            return {};
        }

        constexpr std::size_t kMinRangeClaimItems = 512;
        // Keep enough independent claims for incidental differences in callback cost.
        const auto claim_width = count < kMinRangeClaimItems
                                     ? 1
                                     : std::clamp(count / ((background_count + 1) * kMaximumClaimWidth),
                                                  std::size_t{1}, kMaximumClaimWidth);
        if (auto failure = WorkerBatch::run(workers.first(background_count), impl_->poisoned, count,
                                            claim_width, context, invoke)) {
            std::rethrow_exception(std::move(failure));
        }
    } catch (const std::bad_alloc&) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::limit,
                                                              "parallel callback exhausted memory");
    } catch (...) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::execution,
                                                              "parallel callback failed");
    }
    if (impl_->poisoned) {
        return glifistore::detail::failure_with_optional_text(
            ErrorCode::closed, "parallel executor channel failed; recreate the executor");
    }
    return {};
}

/// Reports the participant limit including the caller.
std::size_t ParallelExecutor::worker_count() const noexcept {
    return impl_->worker_count;
}

/// Reports the native lock-free capability of the batch claim cursor.
bool ParallelExecutor::index_atomics_are_lock_free() const noexcept {
    return std::atomic<std::size_t>::is_always_lock_free;
}

} // namespace glifistore::concurrency
