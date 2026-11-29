#include "glifistore/concurrency/parallel_executor.hpp"

#include <array>
#include <atomic>
#include <barrier>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <iostream>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace {

using glifistore::ErrorCode;
using glifistore::concurrency::ParallelExecutor;

std::atomic<unsigned> function_visits{0};

void count_index(std::size_t) {
    function_visits.fetch_add(1, std::memory_order_relaxed);
}

template <typename Function>
concept AcceptedCallback = requires(ParallelExecutor& executor, Function&& function) {
    executor.parallel_for(1, static_cast<Function&&>(function));
};

static_assert(!AcceptedCallback<decltype(count_index)&>);
static_assert(AcceptedCallback<decltype(&count_index)>);

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void bounds_and_serial_path() {
    auto zero = ParallelExecutor::create(0);
    auto excessive = ParallelExecutor::create(17);
    require(!zero && zero.error().code == ErrorCode::invalid_argument, "zero workers rejected");
    require(!excessive && excessive.error().code == ErrorCode::invalid_argument, "worker cap enforced");
    auto serial = take(ParallelExecutor::create(1));
    require(serial->worker_count() == 1, "worker count includes caller");
    require(serial->index_atomics_are_lock_free(), "native executor indices are lock-free in this campaign");
    const auto caller = std::this_thread::get_id();
    bool wrong_thread = false;
    std::size_t visits = 0;
    success(serial->parallel_for(32, [&](std::size_t) {
        wrong_thread = wrong_thread || std::this_thread::get_id() != caller;
        ++visits;
    }));
    require(!wrong_thread && visits == 32, "one-worker executor stays on the caller");
    success(serial->parallel_for(0));
    auto empty = serial->parallel_for(1);
    require(!empty && empty.error().code == ErrorCode::invalid_argument, "nonempty batch needs callable");
    bool called = false;
    auto limited = serial->parallel_for(1000001, [&](std::size_t) { called = true; });
    require(!limited && limited.error().code == ErrorCode::limit && !called, "item cap rejects before work");
    // Destroying an idle maximum-sized executor also exercises startup/stop wake races.
    auto maximum = take(ParallelExecutor::create(16));
    require(maximum->worker_count() == 16, "maximum admitted worker count");
}

void concurrent_overlap_and_exactly_once() {
    auto executor = take(ParallelExecutor::create(2));
    std::barrier rendezvous(2);
    std::atomic<unsigned> active{0};
    std::atomic<unsigned> peak{0};
    success(executor->parallel_for(2, [&](std::size_t) {
        const auto now = active.fetch_add(1) + 1;
        auto previous = peak.load();
        while (previous < now && !peak.compare_exchange_weak(previous, now)) {
        }
        rendezvous.arrive_and_wait();
        active.fetch_sub(1);
    }));
    require(peak.load() == 2 && active.load() == 0, "caller and worker genuinely overlap");

    std::array<std::atomic<unsigned>, 4096> hits{};
    success(executor->parallel_for(hits.size(), [&](std::size_t index) { hits[index].fetch_add(1); }));
    for (const auto& count : hits) {
        require(count.load() == 1, "each index executes exactly once");
    }
}

void move_only_callable_and_repeated_batches() {
    auto executor = take(ParallelExecutor::create(4));
    std::array<int, 8> values{};
    auto owner = std::make_unique<int>(17);
    success(executor->parallel_for(values.size(), [state = std::move(owner), &values](std::size_t index) {
        values[index] = *state + static_cast<int>(index);
    }));
    require(!owner, "callable moves its unique owner");
    for (std::size_t index = 0; index < values.size(); ++index) {
        require(values[index] == 17 + static_cast<int>(index), "move-only callable state survives all jobs");
    }
    // Back-to-back tiny batches exercise late Worker notifications and immediate stack-batch reuse.
    for (std::uint64_t round = 0; round < 2000; ++round) {
        std::array<std::uint64_t, 3> output{};
        success(executor->parallel_for(
            output.size(), [round, &output](std::size_t index) { output[index] = round * 3 + index + 1; }));
        for (std::size_t index = 0; index < output.size(); ++index) {
            require(output[index] == round * 3 + index + 1, "each reused batch is complete before return");
        }
    }
}

void borrowed_callable_forms() {
    auto executor = take(ParallelExecutor::create(3));
    std::array<int, 8> values{};
    auto mutable_binding = [owner = std::make_unique<int>(11), &values](std::size_t index) {
        values[index] = *owner;
    };
    success(executor->parallel_for(values.size(), mutable_binding));
    for (const auto value : values) {
        require(value == 11, "move-only lvalue callable is borrowed without copying");
    }
    const auto const_binding = [owner = std::make_unique<int>(29), &values](std::size_t index) {
        values[index] = *owner;
    };
    success(executor->parallel_for(values.size(), const_binding));
    for (const auto value : values) {
        require(value == 29, "const move-only lvalue callable is borrowed without copying");
    }
    void (*nullable)(std::size_t) = nullptr;
    auto missing = executor->parallel_for(1, nullable);
    require(!missing && missing.error().code == ErrorCode::invalid_argument,
            "null function pointer rejects before work");
    success(executor->parallel_for(0, nullable));
    function_visits.store(0, std::memory_order_relaxed);
    success(executor->parallel_for(16, &count_index));
    success(executor->parallel_for(16, std::ref(count_index)));
    require(function_visits.load(std::memory_order_relaxed) == 32,
            "nonnull function pointer and wrapped function reference are supported");
}

void overlapping_and_recursive_admission() {
    auto executor = take(ParallelExecutor::create(2));
    std::atomic<bool> entered{false};
    std::atomic<bool> allow_finish{false};
    std::atomic<bool> outer_succeeded{false};
    std::jthread outer([&] {
        auto result = executor->parallel_for(1, [&](std::size_t) {
            entered.store(true, std::memory_order_release);
            entered.notify_one();
            allow_finish.wait(false, std::memory_order_acquire);
        });
        outer_succeeded.store(result.has_value(), std::memory_order_release);
    });
    entered.wait(false, std::memory_order_acquire);
    bool wrong_callback = false;
    auto rejected = executor->parallel_for(8, [&](std::size_t) { wrong_callback = true; });
    const bool correctly_rejected = !rejected && rejected.error().code == ErrorCode::busy && !wrong_callback;
    allow_finish.store(true, std::memory_order_release);
    allow_finish.notify_one();
    outer.join();
    require(correctly_rejected && outer_succeeded.load(), "overlapping invocation rejects before work");

    bool recursive_busy = false;
    success(executor->parallel_for(1, [&](std::size_t) {
        auto nested = executor->parallel_for(1, [&](std::size_t) { wrong_callback = true; });
        recursive_busy = !nested && nested.error().code == ErrorCode::busy;
    }));
    require(recursive_busy && !wrong_callback, "recursive caller invocation rejects without deadlock");
}

struct CallbackFailure final : std::exception {
    int marker;

    explicit CallbackFailure(int value) noexcept : marker(value) {}

    const char* what() const noexcept override {
        return "intentional parallel callback failure";
    }
};

void exceptions_quiesce_and_executor_reuses() {
    auto executor = take(ParallelExecutor::create(2));
    std::barrier rendezvous(2);
    std::atomic<bool> other_finished{false};
    auto failed = executor->parallel_for(2, [&](std::size_t index) {
        rendezvous.arrive_and_wait();
        if (index == 0) {
            throw CallbackFailure(73);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        other_finished.store(true, std::memory_order_release);
    });
    require(!failed && failed.error().code == ErrorCode::execution,
            "callback exception maps to expected error");
    require(failed.error().message == "parallel callback failed", "callback diagnostics are stable");
    require(other_finished.load(std::memory_order_acquire), "error return waits for every running callback");
    auto allocation_failed = executor->parallel_for(128, [](std::size_t) { throw std::bad_alloc(); });
    require(!allocation_failed && allocation_failed.error().code == ErrorCode::limit,
            "callback allocation failure maps to resource limit");
    auto nonstandard_failed = executor->parallel_for(128, [](std::size_t) { throw 7; });
    require(!nonstandard_failed && nonstandard_failed.error().code == ErrorCode::execution,
            "nonstandard callback exception maps to expected error");
    std::atomic<std::size_t> calls{0};
    success(executor->parallel_for(128, [&](std::size_t) { calls.fetch_add(1); }));
    require(calls.load() == 128, "executor is reusable after a callback exception");
    for (unsigned round = 0; round < 32; ++round) {
        auto simultaneous = executor->parallel_for(128, [](std::size_t) { throw CallbackFailure(19); });
        require(!simultaneous && simultaneous.error().code == ErrorCode::execution,
                "simultaneous callback failures return one expected error");
        success(executor->parallel_for(1, [](std::size_t) {}));
    }
}

} // namespace

int main() {
    try {
        bounds_and_serial_path();
        concurrent_overlap_and_exactly_once();
        move_only_callable_and_repeated_batches();
        borrowed_callable_forms();
        overlapping_and_recursive_admission();
        exceptions_quiesce_and_executor_reuses();
        std::cout << "parallel executor tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
