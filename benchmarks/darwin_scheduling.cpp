// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/concurrency/parallel_executor.hpp"
#include "platform/dispatch_batch.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <new>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace {

using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::concurrency::ParallelExecutor;
using glifistore::platform::dispatch_batch;
using Clock = std::chrono::steady_clock;
static_assert(Clock::is_steady);

constexpr std::size_t kMaximumSamples = 9;
constexpr std::size_t kMaximumValues = 524'288;
constexpr std::uint64_t kPeriod = 251;
constexpr std::uint64_t kSentinel = std::numeric_limits<std::uint64_t>::max();

#if defined(NDEBUG) && defined(__OPTIMIZE__)
constexpr bool kOptimized = true;
#else
constexpr bool kOptimized = false;
#endif
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
constexpr bool kInstrumented = true;
#elif __has_feature(undefined_behavior_sanitizer)
constexpr bool kInstrumented = true;
#elif __has_feature(thread_sanitizer)
constexpr bool kInstrumented = true;
#else
constexpr bool kInstrumented = false;
#endif
#else
constexpr bool kInstrumented = true;
#endif

enum class Backend : std::size_t { sequential, pool, dispatch };
constexpr std::array<std::string_view, 3> kBackendNames{"sequential", "pool", "dispatch"};
constexpr std::array<std::array<Backend, 3>, 6> kOrders{{
    {Backend::sequential, Backend::pool, Backend::dispatch},
    {Backend::dispatch, Backend::pool, Backend::sequential},
    {Backend::pool, Backend::sequential, Backend::dispatch},
    {Backend::dispatch, Backend::sequential, Backend::pool},
    {Backend::pool, Backend::dispatch, Backend::sequential},
    {Backend::sequential, Backend::dispatch, Backend::pool},
}};

struct Shape {
    std::string_view name;
    std::size_t chunks;
    std::size_t values_per_chunk;
};

constexpr std::array kShapes{Shape{"single", 1, 1}, Shape{"tiny", 64, 1}, Shape{"small", 64, 64},
                             Shape{"medium", 64, 4096}, Shape{"large", 128, 4096}};

struct Options {
    std::size_t workers = 4;
    std::size_t samples = 7;
};

/// Parses unique worker and sample settings within their measurement caps.
[[nodiscard]] Result<Options> arguments(std::span<const char* const> args) {
    Options options;
    bool workers_seen = false;
    bool samples_seen = false;
    for (std::size_t index = 1; index < args.size(); index += 2) {
        const std::string_view key(args[index]);
        if (index + 1 >= args.size() || (key != "--workers" && key != "--samples")) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "expected --workers N or --samples N"});
        }
        const std::string_view text(args[index + 1]);
        std::size_t number = 0;
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), number);
        if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "invalid numeric argument"});
        }
        auto& seen = key == "--workers" ? workers_seen : samples_seen;
        if (seen) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "repeated argument"});
        }
        seen = true;
        if (key == "--workers") {
            options.workers = number;
        } else {
            options.samples = number;
        }
    }
    if (options.workers == 0 || options.workers > 16 || options.samples == 0 ||
        options.samples > kMaximumSamples || options.samples % 2 == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "workers must be 1..16; samples odd 1..9"});
    }
    return options;
}

struct Work {
    std::span<const std::uint64_t> input;
    std::span<std::uint64_t> output;
    std::size_t grain;
    std::uint64_t salt;
};

/// Computes one disjoint chunk's deterministic polynomial sum.
void chunk(const void* context, std::size_t index) noexcept {
    const auto& work = *static_cast<const Work*>(context);
    const auto first = index * work.grain;
    std::uint64_t sum = 0;
    for (std::size_t offset = 0; offset < work.grain; ++offset) {
        const auto value = work.input[first + offset];
        sum += value * value + 3 * value + work.salt;
    }
    work.output[index] = sum;
}

// Closed-form sum over full fixture periods plus a 1..remainder prefix.
std::uint64_t expected_prefix(std::uint64_t count) noexcept {
    const auto prefix = [](std::uint64_t n) { return n * (n + 1) * (2 * n + 1) / 6 + 3 * n * (n + 1) / 2; };
    return (count / kPeriod) * prefix(kPeriod) + prefix(count % kPeriod);
}

/// Checks every output chunk against the difference of two closed-form prefix sums.
[[nodiscard]] Result<void> verify(const Work& work) {
    for (std::size_t index = 0; index < work.output.size(); ++index) {
        const auto first = static_cast<std::uint64_t>(index * work.grain);
        const auto count = static_cast<std::uint64_t>(work.grain);
        const auto expected = expected_prefix(first + count) - expected_prefix(first) + count * work.salt;
        if (work.output[index] != expected) {
            return std::unexpected(
                Error{ErrorCode::corruption, "scheduling result differs from exact oracle"});
        }
    }
    return {};
}

/// Runs identical chunk work using the requested scheduler.
[[nodiscard]] Result<void> invoke(Backend backend, ParallelExecutor& pool, std::size_t workers,
                                  const Work& work) {
    switch (backend) {
    case Backend::sequential:
        for (std::size_t index = 0; index < work.output.size(); ++index) {
            chunk(&work, index);
        }
        return {};
    case Backend::pool:
        return pool.parallel_for(work.output.size(), [&work](std::size_t index) { chunk(&work, index); });
    case Backend::dispatch:
        return dispatch_batch(work.output.size(), workers, &work, chunk);
    }
    return std::unexpected(Error{ErrorCode::invalid_argument, "unknown scheduling backend"});
}

/// Times one scheduler invocation and verifies its exact output afterward.
[[nodiscard]] Result<std::int64_t> measure(Backend backend, ParallelExecutor& pool, std::size_t workers,
                                           Work& work, std::uint64_t salt) {
    std::ranges::fill(work.output, kSentinel);
    work.salt = salt;
    const auto start = Clock::now();
    const auto result = invoke(backend, pool, workers, work);
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
    if (!result) {
        return std::unexpected(result.error());
    }
    if (const auto verified = verify(work); !verified) {
        return std::unexpected(verified.error());
    }
    return elapsed;
}

/// Throws the self-test diagnostic when the scheduling invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Checks scheduler equivalence, range coverage and callback bounds.
void self_test() {
    require(dispatch_batch(0, 4, nullptr, nullptr).has_value(), "empty batch");
    const auto null = dispatch_batch(1, 4, nullptr, nullptr);
    require(!null && null.error().code == ErrorCode::invalid_argument, "missing callback rejects");
    for (const auto workers : {std::size_t{0}, std::size_t{17}}) {
        const auto invalid = dispatch_batch(0, workers, nullptr, nullptr);
        require(!invalid && invalid.error().code == ErrorCode::invalid_argument, "worker bounds");
    }
    const auto excess = dispatch_batch(1'000'001, 4, nullptr, nullptr);
    require(!excess && excess.error().code == ErrorCode::limit, "item ceiling");
    std::uint64_t sum = 0;
    const auto sum_context = std::ref(sum);
    const auto maximum =
        dispatch_batch(1'000'000, 1, &sum_context, [](const void* context, std::size_t index) {
            static_cast<const std::reference_wrapper<std::uint64_t>*>(context)->get() += index + 1;
        });
    require(maximum && sum == 500'000'500'000ULL, "maximum admitted batch");
    for (const auto workers : {std::size_t{1}, std::size_t{3}, std::size_t{16}}) {
        struct State {
            std::array<std::atomic<unsigned int>, 131> visits{};
            std::atomic<unsigned int> active{0};
            std::atomic<unsigned int> peak{0};
            std::thread::id caller = std::this_thread::get_id();
            bool caller_participated = false;
        } state;

        const auto state_context = std::ref(state);
        const auto exact = dispatch_batch(
            state.visits.size(), workers, &state_context, [](const void* context, std::size_t index) {
                auto& data = static_cast<const std::reference_wrapper<State>*>(context)->get();
                if (index == 0) {
                    data.caller_participated = std::this_thread::get_id() == data.caller;
                }
                const auto active = data.active.fetch_add(1, std::memory_order_relaxed) + 1;
                auto peak = data.peak.load(std::memory_order_relaxed);
                while (peak < active &&
                       !data.peak.compare_exchange_weak(peak, active, std::memory_order_relaxed)) {
                }
                data.visits.at(index).fetch_add(1, std::memory_order_relaxed);
                std::this_thread::yield();
                data.active.fetch_sub(1, std::memory_order_relaxed);
            });
        require(exact && state.caller_participated, "caller participation and success");
        require(state.active.load() == 0 && state.peak.load() <= workers, "bounded callbacks quiesce");
        for (const auto& visits : state.visits) {
            require(visits.load() == 1, "exactly once");
        }
    }
    for (const auto allocation_failure : {false, true}) {
        struct State {
            std::atomic<int> active{0};
            bool allocation;
        } state{{0}, allocation_failure};

        const auto state_context = std::ref(state);
        const auto failed =
            dispatch_batch(131, 4, &state_context, [](const void* context, std::size_t index) {
                auto& data = static_cast<const std::reference_wrapper<State>*>(context)->get();
                struct Active {
                    std::atomic<int>& count;
                    /// Registers one active callback before its measured body starts.
                    explicit Active(std::atomic<int>& value) : count(value) {
                        count.fetch_add(1);
                    }
                    /// Removes the callback from the active count when its scope ends.
                    ~Active() {
                        count.fetch_sub(1);
                    }
                } active(data.active);
                if (index == 3) {
                    if (data.allocation) {
                        throw std::bad_alloc();
                    }
                    throw std::runtime_error("intentional callback failure");
                }
            });
        require(!failed &&
                    failed.error().code == (allocation_failure ? ErrorCode::limit : ErrorCode::execution),
                "callback error classification");
        require(state.active.load() == 0, "callback exception quiescence");
    }
    const std::array<const char*, 5> repeated{"probe", "--workers", "4", "--workers", "4"};
    require(!arguments(repeated), "repeated CLI key");
    std::cout << "Darwin scheduling adapter boundary and ownership checks passed\n";
}

/// Measures scheduler setup separately and rotates exact verified workload samples.
[[nodiscard]] Result<void> run(const Options& options) {
    const auto setup_start = Clock::now();
    auto created = ParallelExecutor::create(options.workers);
    const auto setup_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - setup_start).count();
    if (!created) {
        return std::unexpected(created.error());
    }
    auto pool = std::move(*created);
    std::vector<std::uint64_t> input(kMaximumValues);
    for (std::size_t index = 0; index < input.size(); ++index) {
        input[index] = index % kPeriod + 1;
    }
    std::array<std::uint64_t, 128> output{};
    Work first{std::span<const std::uint64_t>(input).first(64), std::span(output).first(64), 1, 1};
    const auto first_dispatch = measure(Backend::dispatch, *pool, options.workers, first, 1);
    if (!first_dispatch) {
        return std::unexpected(first_dispatch.error());
    }
    const bool eligible = kOptimized && !kInstrumented;
    std::cout << "format_version,record,shape,workers,chunks,values_per_chunk,backend,sample,position,"
                 "elapsed_ns,median_ns,verified,performance_build\n";
    std::cout << "1,setup,pool_create," << options.workers << ",0,0,pool,0,0," << setup_ns << ",,true,"
              << eligible << '\n';
    std::cout << "1,setup,first_adapter_batch," << options.workers << ",64,1,dispatch,0,0," << *first_dispatch
              << ",,true," << eligible << '\n';
    for (const auto& shape : kShapes) {
        Work work{std::span<const std::uint64_t>(input).first(shape.chunks * shape.values_per_chunk),
                  std::span(output).first(shape.chunks), shape.values_per_chunk, 1};
        for (const auto backend : kOrders.front()) {
            if (const auto warm = measure(backend, *pool, options.workers, work, 1); !warm) {
                return std::unexpected(warm.error());
            }
        }
        std::array<std::array<std::int64_t, kMaximumSamples>, 3> samples{};
        std::array<std::array<std::size_t, kMaximumSamples>, 3> positions{};
        for (std::size_t sample = 0; sample < options.samples; ++sample) {
            const auto& order = kOrders[sample % kOrders.size()];
            for (std::size_t position = 0; position < order.size(); ++position) {
                const auto backend = order[position];
                const auto measured = measure(backend, *pool, options.workers, work, sample + 2);
                if (!measured) {
                    return std::unexpected(measured.error());
                }
                const auto slot = static_cast<std::size_t>(backend);
                samples[slot][sample] = *measured;
                positions[slot][sample] = position + 1;
            }
        }
        for (std::size_t backend = 0; backend < samples.size(); ++backend) {
            auto sorted = samples[backend];
            std::ranges::sort(std::span(sorted).first(options.samples));
            const auto median = sorted[options.samples / 2];
            for (std::size_t sample = 0; sample < options.samples; ++sample) {
                std::cout << "1,sample," << shape.name << ',' << options.workers << ',' << shape.chunks << ','
                          << shape.values_per_chunk << ',' << kBackendNames[backend] << ',' << sample + 1
                          << ',' << positions[backend][sample] << ',' << samples[backend][sample] << ','
                          << median << ",true," << eligible << '\n';
            }
        }
    }
    if (!std::cout) {
        return std::unexpected(Error{ErrorCode::io, "cannot write scheduling measurements"});
    }
    return {};
}

} // namespace

/// Dispatches the scheduler self-test or a validated benchmark configuration.
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--self-test") {
            self_test();
            return 0;
        }
        const auto options = arguments(std::span<const char* const>(argv, static_cast<std::size_t>(argc)));
        if (!options) {
            std::cerr
                << "usage: glifistore_darwin_scheduling_benchmark [--workers 1..16] [--samples odd 1..9]\n"
                << options.error().message << '\n';
            return 2;
        }
        const auto result = run(*options);
        if (!result) {
            std::cerr << result.error().message << '\n';
            return 1;
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
