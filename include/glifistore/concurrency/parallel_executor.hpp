// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/** @file
 *  @brief Bounded synchronous execution of indexed callbacks.
 *  @ingroup api_concurrency
 */

#pragma once

#include "glifistore/error.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <type_traits>

namespace glifistore::concurrency {

/** @brief Worker owner that admits one synchronous batch at a time.
 *  @ingroup api_concurrency
 *
 *  The caller participates in admitted nonempty batches. An overlapping or recursive batch can
 *  return `ErrorCode::busy` before invoking callbacks. Batch completion and worker waits can block.
 *  A failure retains its error code if there is insufficient memory for a diagnostic message.
 */
class ParallelExecutor {
    struct Impl;

    class ConstructionToken {
        friend class ParallelExecutor;
        ConstructionToken() = default;

      public:
        ConstructionToken(const ConstructionToken&) = default;
    };

  public:
    /// Factory-only constructor used by create() to transfer initialized worker state.
    explicit ParallelExecutor(ConstructionToken, std::unique_ptr<Impl> impl);
    /// Stop and join every worker. No parallel_for() call may overlap destruction.
    ~ParallelExecutor();
    ParallelExecutor(const ParallelExecutor&) = delete;
    ParallelExecutor& operator=(const ParallelExecutor&) = delete;
    ParallelExecutor(ParallelExecutor&&) = delete;
    ParallelExecutor& operator=(ParallelExecutor&&) = delete;

    /** @brief Create the worker owner and start its background workers.
     *  @param max_workers Total participants including the caller, from 1 through 16.
     *  @return `ErrorCode::invalid_argument` for an invalid count, `ErrorCode::limit` on allocation
     *  failure, or `ErrorCode::busy` if worker startup fails.
     */
    [[nodiscard]] static Result<std::unique_ptr<ParallelExecutor>> create(std::size_t max_workers);

    /** @brief Invoke the callable once for each index in `[0, count)` on success.
     *  @tparam Function Callable type whose const invocation accepts an index and returns void.
     *  @param count Number of indices, up to 1,000,000. Zero does not invoke the callable.
     *  @param function Callable borrowed without copying for the duration of this call.
     *  @return `ErrorCode::busy` for overlapping admission, or `ErrorCode::closed` when a
     *  worker channel has failed and the executor requires recreation. A null function pointer
     *  is invalid for a nonempty admitted batch.
     *
     *  Synchronize shared mutable state within the callback. Distinct indices may run concurrently
     *  in any order and on any participant. Callbacks must make progress under that schedule.
     *  An exception requests cancellation and the call waits for started callbacks to finish.
     *  The first captured exception can depend on scheduling. `std::bad_alloc` maps to
     *  `ErrorCode::limit`. Other callback exceptions map to `ErrorCode::execution`.
     */
    template <typename Function>
        requires std::is_object_v<std::remove_reference_t<Function>> &&
                 (!std::is_volatile_v<std::remove_reference_t<Function>>) &&
                 std::invocable<const std::remove_reference_t<Function>&, std::size_t> &&
                 std::same_as<std::invoke_result_t<const std::remove_reference_t<Function>&, std::size_t>,
                              void>
    [[nodiscard]] Result<void> parallel_for(std::size_t count, Function&& function) {
        using Callable = std::remove_reference_t<Function>;
        if constexpr (std::is_pointer_v<Callable> && std::is_function_v<std::remove_pointer_t<Callable>>) {
            if (function == nullptr) {
                return parallel_for_impl(count, nullptr, nullptr);
            }
        }
        return parallel_for_impl(count, std::addressof(function), [](const void* context, std::size_t index) {
            std::invoke(*static_cast<const Callable*>(context), index);
        });
    }

    /** @brief Admit an empty batch without a callable.
     *  @param count Must be zero for success. The usual count, admission and health checks still apply.
     */
    [[nodiscard]] Result<void> parallel_for(std::size_t count);

    /// Return the configured participant count, including the caller.
    [[nodiscard]] std::size_t worker_count() const noexcept;

    /// Return true when size_t atomics are always lock-free and every worker channel has lock-free indices.
    [[nodiscard]] bool index_atomics_are_lock_free() const noexcept;

  private:
    /// Dispatch borrowed callable state and wait for every admitted worker to finish.
    [[nodiscard]] Result<void> parallel_for_impl(std::size_t count, const void* context,
                                                 void (*invoke)(const void*, std::size_t));
    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::concurrency
