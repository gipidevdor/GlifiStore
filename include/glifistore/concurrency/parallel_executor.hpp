// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <type_traits>

namespace glifistore::concurrency {

/// Synchronous bounded executor. The calling thread participates in every nonempty batch.
/// A callable may run concurrently on distinct indices and must synchronize any shared mutable state.
/// Admission is a single atomic attempt; an overlapping or recursive batch returns busy before callbacks run.
/// Workers and completion waits may block, so the executor is not advertised as lock-free.
class ParallelExecutor {
    struct Impl;

    class ConstructionToken {
        friend class ParallelExecutor;
        ConstructionToken() = default;

      public:
        ConstructionToken(const ConstructionToken&) = default;
    };

  public:
    explicit ParallelExecutor(ConstructionToken, std::unique_ptr<Impl> impl);
    /// Destruction requires no parallel_for call in progress; it stops and joins every worker before freeing state.
    ~ParallelExecutor();
    ParallelExecutor(const ParallelExecutor&) = delete;
    ParallelExecutor& operator=(const ParallelExecutor&) = delete;
    ParallelExecutor(ParallelExecutor&&) = delete;
    ParallelExecutor& operator=(ParallelExecutor&&) = delete;

    /// max_workers includes the caller and must be in [1, 16]. Worker startup failures return busy.
    [[nodiscard]] static Result<std::unique_ptr<ParallelExecutor>> create(std::size_t max_workers);

    /// Each index is invoked exactly once on success; count is limited to 1,000,000.
    /// A callback exception cancels remaining work; every started callback finishes before an error is returned.
    /// A captured bad_alloc maps to limit, while other callback exceptions map to execution.
    /// The first captured exception determines the error; its identity may depend on concurrent scheduling.
    /// The callable is synchronously borrowed without copies or allocation and must outlive this call.
    /// Its const invocation must synchronize shared mutable state. It is never retained after return.
    /// Callbacks must make progress under any permitted invocation order or index-to-thread assignment.
    /// Constructing an Error message may allocate; this boundary is not noexcept.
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

    /// A zero-item batch needs no callable; a nonzero count returns invalid_argument.
    [[nodiscard]] Result<void> parallel_for(std::size_t count);
    [[nodiscard]] std::size_t worker_count() const noexcept;
    /// True only when size_t atomics are always lock-free and each worker channel reports lock-free indices.
    [[nodiscard]] bool index_atomics_are_lock_free() const noexcept;

  private:
    [[nodiscard]] Result<void> parallel_for_impl(std::size_t count, const void* context,
                                                 void (*invoke)(const void*, std::size_t));
    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::concurrency
