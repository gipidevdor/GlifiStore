// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/concurrency/parallel_executor.hpp"

#include "glifistore/concurrency/spsc_queue.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <exception>
#include <limits>
#include <memory>
#include <new>
#include <stop_token>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace glifistore::concurrency {
namespace {

constexpr std::size_t kMaximumWorkers = 16;
constexpr std::size_t kMaximumItems = 1000000;
constexpr std::size_t kMaximumClaimWidth = 32;
static_assert(kMaximumItems <=
              std::numeric_limits<std::size_t>::max() - (kMaximumWorkers + 1) * kMaximumClaimWidth);

/// Keeps the selected executor outcome when its diagnostic cannot allocate.
[[nodiscard]] std::unexpected<Error> executor_failure(ErrorCode code, const char* message) noexcept {
    try {
        return std::unexpected(Error{code, message});
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{code, {}});
    }
}

struct Batch {
    std::size_t count;
    std::size_t claim_width;
    const void* context;
    void (*invoke)(const void*, std::size_t);
    std::atomic<std::size_t> next{0};
    std::atomic<bool> cancelled{false};
    std::atomic_flag exception_claimed = ATOMIC_FLAG_INIT;
    std::exception_ptr exception;

    /// Binds the caller-owned callback and bounds the indices available to claim.
    Batch(std::size_t item_count, std::size_t width, const void* borrowed_context,
          void (*callable)(const void*, std::size_t))
        : count(item_count), claim_width(width), context(borrowed_context), invoke(callable) {}

    /// Signals cancellation and records one callback exception.
    void capture_exception() noexcept {
        cancelled.store(true, std::memory_order_release);
        if (!exception_claimed.test_and_set(std::memory_order_relaxed)) {
            exception = std::current_exception();
        }
    }
};

/// Claims disjoint index ranges and checks cancellation before each invocation.
template <bool Grouped> void execute_claims(Batch& batch) noexcept {
    const auto width = Grouped ? batch.claim_width : std::size_t{1};
    while (!batch.cancelled.load(std::memory_order_acquire)) {
        auto index = batch.next.fetch_add(width, std::memory_order_relaxed);
        if (index >= batch.count) {
            return;
        }
        const auto last = std::min(index + width, batch.count);
        do {
            if (batch.cancelled.load(std::memory_order_acquire)) {
                return;
            }
            try {
                batch.invoke(batch.context, index);
            } catch (...) {
                batch.capture_exception();
                return;
            }
        } while (Grouped && ++index < last);
    }
}

/// Selects the scalar claim loop for one item per claim.
void execute(Batch& batch) noexcept {
    if (batch.claim_width == 1) {
        execute_claims<false>(batch);
    } else {
        execute_claims<true>(batch);
    }
}

struct BatchJob {
    Batch* batch;

    /// Borrows the batch which stays live until the worker acknowledges completion.
    explicit BatchJob(Batch* borrowed) noexcept : batch(borrowed) {}

    /// Transfers the queue entry's batch borrow to its next owner.
    BatchJob(BatchJob&& other) noexcept : batch(std::exchange(other.batch, nullptr)) {}

    BatchJob(const BatchJob&) = delete;
    BatchJob& operator=(const BatchJob&) = delete;
    BatchJob& operator=(BatchJob&&) = delete;
};

struct Worker {
    SpscQueue<BatchJob, 2> channel;
    std::atomic<bool> ready{false};
    std::atomic<bool> done{true};
    std::atomic<bool> protocol_failed{false};
    std::jthread thread;

    /// Joins the thread before destroying the channel or wake state.
    ~Worker() {
        stop();
    }

    /// Publishes readiness before notifying the worker.
    void wake() noexcept {
        ready.store(true, std::memory_order_release);
        ready.notify_one();
    }

    /// Requests stop, wakes any waiter and joins the started thread.
    void stop() noexcept {
        if (thread.joinable()) {
            thread.request_stop();
            wake();
            thread.join();
        }
    }

    /// Consumes posted jobs and acknowledges only after releasing each batch borrow.
    void start() {
        thread = std::jthread([this](std::stop_token stop_token) {
            while (true) {
                ready.wait(false, std::memory_order_acquire);
                ready.store(false, std::memory_order_relaxed);
                if (stop_token.stop_requested()) {
                    return;
                }
                {
                    auto job = channel.try_pop();
                    if (job) {
                        execute(*job->batch);
                    } else {
                        protocol_failed.store(true, std::memory_order_relaxed);
                    }
                }
                // All Batch accesses, including local job destruction, precede this acknowledgement.
                // Its notification uses pool-lifetime state, never the caller's borrowed stack Batch.
                done.store(true, std::memory_order_release);
                done.notify_one();
            }
        });
    }

    /// Acquires the worker acknowledgement before the caller can release the batch.
    void wait_done() const noexcept {
        while (!done.load(std::memory_order_acquire)) {
            done.wait(false, std::memory_order_acquire);
        }
    }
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
    std::size_t worker_count;
    std::atomic_flag admitted = ATOMIC_FLAG_INIT;
    bool poisoned = false;
    std::vector<std::unique_ptr<Worker>> workers;

    /// Owns all background wake states before starting their threads.
    explicit Impl(std::size_t maximum_workers) : worker_count(maximum_workers) {
        workers.reserve(maximum_workers - 1);
        for (std::size_t index = 1; index < maximum_workers; ++index) {
            workers.push_back(std::make_unique<Worker>());
        }
        // Every Worker owns its wake state before threads start. Its destructor also covers partial startup.
        for (const auto& worker : workers) {
            worker->start();
        }
    }
};

/// Takes ownership of the validated worker pool.
ParallelExecutor::ParallelExecutor(ConstructionToken, std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

ParallelExecutor::~ParallelExecutor() = default;

/// Bounds the pool size and maps construction failures to checked errors.
[[nodiscard]] Result<std::unique_ptr<ParallelExecutor>> ParallelExecutor::create(std::size_t max_workers) {
    if (max_workers == 0 || max_workers > kMaximumWorkers) {
        return executor_failure(ErrorCode::invalid_argument,
                                "executor requires 1..16 workers including the caller");
    }
    try {
        auto impl = std::make_unique<Impl>(max_workers);
        return std::make_unique<ParallelExecutor>(ConstructionToken{}, std::move(impl));
    } catch (const std::bad_alloc&) {
        return executor_failure(ErrorCode::limit, "insufficient memory to create parallel executor");
    } catch (const std::system_error&) {
        return executor_failure(ErrorCode::busy, "cannot start parallel executor workers");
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
        return executor_failure(ErrorCode::limit, "parallel batch exceeds 1,000,000 items");
    }
    if (impl_->admitted.test_and_set(std::memory_order_acquire)) {
        return executor_failure(ErrorCode::busy, "parallel executor already has an admitted batch");
    }
    const Admission admission(impl_->admitted);
    if (impl_->poisoned) {
        return executor_failure(ErrorCode::closed,
                                "parallel executor requires recreation after a channel failure");
    }
    if (count == 0) {
        return {};
    }
    if (invoke == nullptr) {
        return executor_failure(ErrorCode::invalid_argument, "parallel batch requires a callable");
    }
    const auto background_count = std::min(count - 1, impl_->workers.size());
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
        Batch batch(count, claim_width, context, invoke);
        std::size_t posted = 0;
        for (; posted < background_count; ++posted) {
            auto& worker = *impl_->workers[posted];
            worker.done.store(false, std::memory_order_relaxed);
            BatchJob job(&batch);
            if (!worker.channel.try_push(std::move(job))) {
                // No worker is notified until posting ends, so cancellation runs no callbacks.
                batch.cancelled.store(true, std::memory_order_release);
                impl_->poisoned = true;
                break;
            }
        }
        for (std::size_t index = 0; index < posted; ++index) {
            impl_->workers[index]->wake();
        }
        execute(batch);
        for (std::size_t index = 0; index < posted; ++index) {
            impl_->workers[index]->wait_done();
            if (impl_->workers[index]->protocol_failed.load(std::memory_order_relaxed)) {
                impl_->poisoned = true;
            }
        }
        // Acquiring all acknowledgements makes every callback and the sole exception writer quiescent.
        if (batch.exception) {
            std::rethrow_exception(batch.exception);
        }
    } catch (const std::bad_alloc&) {
        return executor_failure(ErrorCode::limit, "parallel callback exhausted memory");
    } catch (...) {
        return executor_failure(ErrorCode::execution, "parallel callback failed");
    }
    if (impl_->poisoned) {
        return executor_failure(ErrorCode::closed, "parallel executor channel failed; recreate the executor");
    }
    return {};
}

/// Reports the participant limit including the caller.
std::size_t ParallelExecutor::worker_count() const noexcept {
    return impl_->worker_count;
}

/// Requires always-lock-free index atomics and checks each live worker channel.
bool ParallelExecutor::index_atomics_are_lock_free() const noexcept {
    if constexpr (!std::atomic<std::size_t>::is_always_lock_free) {
        return false;
    }
    return std::ranges::all_of(impl_->workers,
                               [](const auto& worker) { return worker->channel.is_lock_free(); });
}

} // namespace glifistore::concurrency
