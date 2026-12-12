// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "concurrency/work_ranges.hpp"
#include "glifistore/concurrency/parallel_executor.hpp"
#include "glifistore/database.hpp"
#include "scratch_directory.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <barrier>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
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

using glifistore::ErrorCode;
using glifistore::concurrency::ParallelExecutor;
using glifistore::detail::WorkRanges;

/// Compares each prefix against lengths assigned one item at a time in cyclic order.
consteval bool balanced_work_partitions_match_item_distribution() {
    constexpr std::size_t kMaxExtent = 32;
    constexpr std::size_t kMaxRanges = 18;
    for (std::size_t extent = 0; extent <= kMaxExtent; ++extent) {
        for (std::size_t limit = 0; limit <= kMaxRanges; ++limit) {
            std::array<std::size_t, kMaxRanges> lengths{};
            std::size_t next = 0;
            for (std::size_t item = 0; limit != 0 && item < extent; ++item) {
                ++lengths[next];
                if (++next == limit) {
                    next = 0;
                }
            }

            const WorkRanges partition{extent, limit};
            std::size_t prefix = 0;
            for (std::size_t index = 0; index < partition.count(); ++index) {
                if (index >= lengths.size() || lengths[index] == 0) {
                    return false;
                }
                const auto range = partition.range(index);
                if (range.begin != prefix || range.end != prefix + lengths[index]) {
                    return false;
                }
                prefix += lengths[index];
            }
            if (prefix != (limit == 0 ? 0 : extent)) {
                return false;
            }
        }
    }
    return true;
}

static_assert(balanced_work_partitions_match_item_distribution());
constexpr auto kLargestExtent = std::numeric_limits<std::size_t>::max();
constexpr WorkRanges largest_pair{kLargestExtent, 2};
static_assert(largest_pair.range(0).end == kLargestExtent / 2 + 1 &&
              largest_pair.range(0).end == largest_pair.range(1).begin &&
              largest_pair.range(1).end == kLargestExtent);
constexpr WorkRanges largest_unit_partition{kLargestExtent, kLargestExtent};
static_assert(largest_unit_partition.count() == kLargestExtent &&
              largest_unit_partition.range(kLargestExtent - 1).begin == kLargestExtent - 1 &&
              largest_unit_partition.range(kLargestExtent - 1).end == kLargestExtent);

std::atomic<unsigned> function_visits{0};

/// Counts callback visits by work index with relaxed atomic counters.
void count_index(std::size_t) {
    function_visits.fetch_add(1, std::memory_order_relaxed);
}

template <typename Function>
concept AcceptedCallback = requires(ParallelExecutor& executor, Function&& function) {
    executor.parallel_for(1, static_cast<Function&&>(function));
};

static_assert(!AcceptedCallback<decltype(count_index)&>);
static_assert(AcceptedCallback<decltype(&count_index)>);

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Converts an unexpected failure into a test diagnostic.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

/// Checks consolidation schedules agree on cells and row order.
void require_same_rows(const glifistore::QueryResult& left, const glifistore::QueryResult& right) {
    require(left.columns == right.columns && left.rows.size() == right.rows.size(),
            "consolidation schedules agree on the result shape");
    for (std::size_t index = 0; index < left.rows.size(); ++index) {
        require(left.rows[index].values == right.rows[index].values,
                "consolidation schedules agree on cells and row order");
    }
}

/// Checks one-worker executor stays on the caller.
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

/// Checks caller-only allocation failure stops before the next index.
void caller_only_faults_and_admission() {
    constexpr std::array configurations{std::pair<std::size_t, std::size_t>{1, 8},
                                        std::pair<std::size_t, std::size_t>{4, 1}};
    const auto caller = std::this_thread::get_id();
    for (const auto& [workers, count] : configurations) {
        auto executor = take(ParallelExecutor::create(workers));
        const auto failed_index = count / 2;
        std::size_t visits = 0;
        bool invalid_dispatch = false;
        bool recursive_busy = true;
        const auto failed = executor->parallel_for(count, [&](std::size_t index) {
            invalid_dispatch |= std::this_thread::get_id() != caller || index != visits;
            ++visits;
            const auto recursive = executor->parallel_for(0);
            recursive_busy &= !recursive && recursive.error().code == ErrorCode::busy;
            if (index == failed_index) {
                throw std::bad_alloc{};
            }
        });
        require(!failed && failed.error().code == ErrorCode::limit && visits == failed_index + 1,
                "caller-only allocation failure stops before the next index");
        require(!invalid_dispatch && recursive_busy, "caller-only dispatch holds the admission gate");
        const auto other_failure = executor->parallel_for(count, [](std::size_t) { throw 7; });
        require(!other_failure && other_failure.error().code == ErrorCode::execution,
                "caller-only nonstandard exception maps to execution");
        visits = 0;
        success(executor->parallel_for(count, [&](std::size_t) { ++visits; }));
        require(visits == count, "caller-only dispatch remains reusable after failure");
    }
}

/// Checks caller and worker genuinely overlap.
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

    std::array<std::atomic<unsigned>, 4099> hits{};
    success(executor->parallel_for(hits.size(), [&](std::size_t index) { hits[index].fetch_add(1); }));
    for (const auto& count : hits) {
        require(count.load() == 1, "each index executes exactly once");
    }
}

/// Checks move-only callable state survives all jobs.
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

/// Reuse the same worker handoffs with two alternating stack-batch owners.
void worker_handoffs_between_callers() {
    auto executor = take(ParallelExecutor::create(4));
    std::barrier handoff(2);
    std::array valid{true, true};
    const auto run = [&](std::size_t caller) {
        for (std::size_t round = 0; round < 128; ++round) {
            handoff.arrive_and_wait();
            if (round % 2 == caller) {
                std::array<std::size_t, 4> output{};
                const auto result = executor->parallel_for(
                    output.size(), [&](std::size_t index) { output[index] = round + index; });
                valid[caller] &=
                    result.has_value() && output == std::array{round, round + 1, round + 2, round + 3};
            }
        }
    };
    std::jthread other([&] { run(1); });
    run(0);
    other.join();
    require(valid[0] && valid[1], "alternating callers receive the exact result from each borrowed batch");
}

/// Checks that const move-only lvalue callable is borrowed without copying.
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

/// Checks that recursive caller invocation rejects without deadlock.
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

    /// Constructs the typed exception used to test callback failure propagation.
    explicit CallbackFailure(int value) noexcept : marker(value) {}

    /// Supplies the stable diagnostic for the injected callback exception.
    const char* what() const noexcept override {
        return "intentional parallel callback failure";
    }
};

/// Checks that reused batch visits once and cannot access the previous borrowed context.
void controlled_exception_and_borrowed_context_lifetime() {
    constexpr std::size_t kItems = 128;
    constexpr unsigned kThrowing = 1;
    constexpr unsigned kPeer = 2;
    constexpr unsigned kReady = kThrowing + 3 * kPeer;
    constexpr unsigned kReturned = 256;

    struct State {
        std::barrier<> entered{4};
        std::array<std::atomic<unsigned>, kItems> hits{};
        std::atomic<unsigned> events{0};
        std::atomic<unsigned> active{0};
        std::atomic<unsigned> finished{0};
        std::atomic<bool> release_peers{false};
        std::atomic<bool> premature_destruction{false};
        std::atomic<bool> destroyed{false};
        std::atomic<bool> invalid_index{false};
    } state;

    struct Callable {
        State& state;

        /// Records whether the callable was destroyed during an active worker callback.
        ~Callable() {
            if (state.active.load(std::memory_order_acquire) != 0) {
                state.premature_destruction.store(true, std::memory_order_relaxed);
            }
            state.destroyed.store(true, std::memory_order_release);
        }

        /// Marks each invocation and exposes the configured blocking and failure schedules.
        void operator()(std::size_t index) const {
            if (index >= state.hits.size()) {
                state.invalid_index.store(true, std::memory_order_relaxed);
                return;
            }
            state.hits[index].fetch_add(1, std::memory_order_relaxed);
            state.active.fetch_add(1, std::memory_order_relaxed);

            struct Exit {
                State& state;

                /// Acknowledges callback completion and decrements active-worker ownership.
                ~Exit() {
                    state.finished.fetch_add(1, std::memory_order_relaxed);
                    state.active.fetch_sub(1, std::memory_order_release);
                }
            } release{state};

            if (index < 4) {
                state.entered.arrive_and_wait();
                if (index == 0) {
                    state.events.fetch_add(kThrowing, std::memory_order_release);
                    state.events.notify_all();
                    throw CallbackFailure(91);
                }
                state.events.fetch_add(kPeer, std::memory_order_release);
                state.events.notify_all();
                state.release_peers.wait(false, std::memory_order_acquire);
            }
        }
    };

    auto executor = take(ParallelExecutor::create(4));
    std::atomic<bool> expected_failure{false};
    std::jthread invoker([&] {
        {
            const Callable callable{state};
            const auto result = executor->parallel_for(kItems, callable);
            expected_failure.store(!result && result.error().code == ErrorCode::execution,
                                   std::memory_order_release);
        }
        state.events.fetch_add(kReturned, std::memory_order_release);
        state.events.notify_all();
    });

    struct ReleasePeers {
        std::atomic<bool>& flag;

        /// Unblocks waiting peers when the test leaves the scheduling scope.
        ~ReleasePeers() {
            flag.store(true, std::memory_order_release);
            flag.notify_all();
        }
    } release{state.release_peers};

    auto observed = state.events.load(std::memory_order_acquire);
    while (observed < kReady) {
        state.events.wait(observed, std::memory_order_acquire);
        observed = state.events.load(std::memory_order_acquire);
    }
    const bool peers_kept_alive = observed == kReady && state.active.load(std::memory_order_acquire) >= 3 &&
                                  !state.destroyed.load(std::memory_order_acquire);
    state.release_peers.store(true, std::memory_order_release);
    state.release_peers.notify_all();
    invoker.join();
    require(peers_kept_alive && expected_failure.load(std::memory_order_acquire),
            "error return remains behind explicitly parked running peers");
    require(state.active.load() == 0 && state.destroyed.load() && !state.premature_destruction.load() &&
                !state.invalid_index.load(),
            "borrowed callable is destroyed only after all callback accesses end");
    std::array<unsigned, kItems> completed_hits{};
    unsigned invoked = 0;
    for (std::size_t index = 0; index < kItems; ++index) {
        completed_hits[index] = state.hits[index].load();
        require(completed_hits[index] <= 1, "cancelled batch never invokes one index twice");
        invoked += completed_hits[index];
    }
    require(invoked >= 4 && state.finished.load() == invoked,
            "every callback that entered completed or unwound before return");
    std::array<std::atomic<unsigned>, kItems> reused{};
    success(executor->parallel_for(kItems, [&](std::size_t index) { reused[index].fetch_add(1); }));
    for (std::size_t index = 0; index < kItems; ++index) {
        require(reused[index].load() == 1 && state.hits[index].load() == completed_hits[index],
                "reused batch visits once and cannot access the previous borrowed context");
    }
}

/// Checks callback allocation failure maps to resource limit.
void exceptions_quiesce_and_executor_reuses() {
    auto executor = take(ParallelExecutor::create(2));
    auto failed = executor->parallel_for(128, [](std::size_t) { throw CallbackFailure(73); });
    require(!failed && failed.error().code == ErrorCode::execution,
            "callback exception maps to expected error");
    require(failed.error().message == "parallel callback failed", "callback diagnostics are stable");
    auto allocation_failed = executor->parallel_for(4099, [](std::size_t) { throw std::bad_alloc(); });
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

/// Keeps resource, validation and callback outcomes when a diagnostic cannot allocate.
void checked_executor_diagnostics() {
    using glifistore::test::AllocationFailure;
    const auto rejected_owner = ParallelExecutor::create(0);
    require(!rejected_owner && rejected_owner.error().code == ErrorCode::invalid_argument &&
                rejected_owner.error().message == "executor requires 1..16 workers including the caller" &&
                rejected_owner.error().offset == 0,
            "worker-count rejection keeps its diagnostic when allocation succeeds");
    const auto invalid_owner = [] {
        const AllocationFailure exhausted;
        return ParallelExecutor::create(0);
    }();
    require(!invalid_owner && invalid_owner.error().code == ErrorCode::invalid_argument &&
                invalid_owner.error().message.empty() && invalid_owner.error().offset == 0,
            "exhaustion drops only the worker-count diagnostic text");

    std::size_t rejections = 0;
    bool created = false;
    for (std::size_t cut = 0; cut != 32; ++cut) {
        auto candidate = [&] {
            const AllocationFailure exhausted{cut};
            return ParallelExecutor::create(4);
        }();
        if (candidate) {
            success((*candidate)->parallel_for(16, [](std::size_t) {}));
            created = true;
            break;
        }
        require(candidate.error().code == ErrorCode::limit, "factory unwind preserves resource failure");
        ++rejections;
    }
    require(rejections > 1 && created, "allocation cuts cross worker setup and a successful factory call");

    auto executor = take(ParallelExecutor::create(4));
    for (const auto count : {std::size_t{1}, std::size_t{19}}) {
        const auto exhausted_callback = [&] {
            const AllocationFailure exhausted;
            return executor->parallel_for(count, [](std::size_t) { throw std::bad_alloc{}; });
        }();
        const auto failed_callback = [&] {
            const AllocationFailure exhausted;
            return executor->parallel_for(count, [](std::size_t) { throw 7; });
        }();
        require(!exhausted_callback && exhausted_callback.error().code == ErrorCode::limit &&
                    exhausted_callback.error().message.empty() && !failed_callback &&
                    failed_callback.error().code == ErrorCode::execution &&
                    failed_callback.error().message.empty(),
                "callback outcomes survive sustained diagnostic allocation failure");
    }
    bool busy = false;
    success(executor->parallel_for(1, [&](std::size_t) {
        const AllocationFailure exhausted;
        const auto nested = executor->parallel_for(0);
        busy = !nested && nested.error().code == ErrorCode::busy;
    }));
    require(busy, "nested admission remains busy with an exhausted allocator");
    success(executor->parallel_for(16, [](std::size_t) {}));
}

/// Rejects allocation cuts before consolidation publishes any table revision.
void consolidation_allocation_cuts() {
    using glifistore::Database;
    using glifistore::test::AllocationFailure;
    constexpr std::string_view select = "SELECT id, label FROM samples ORDER BY id";
    for (const auto workers : {std::size_t{1}, std::size_t{4}}) {
        std::size_t rejections = 0;
        bool completed = false;
        for (std::size_t cut = 0; cut != 96; ++cut) {
            auto database = take(Database::open(":memory:", {.max_workers = workers,
                                                             .enable_catalog_wide_consolidation = true,
                                                             .parallel_thresholds = {
                                                                 .consolidation_min_rows = 1,
                                                                 .catalog_consolidation_min_cells = 1,
                                                                 .consolidation_range_min_rows = 1,
                                                             }}));
            take(database.execute("CREATE TABLE samples (id BIGINT PRIMARY KEY, label TEXT) STORAGE HYBRID"));
            take(database.execute("INSERT INTO samples VALUES (1, 'a label longer than inline storage'), "
                                  "(2, NULL), (3, 'third'), (4, 'fourth')"));
            const auto prior = take(database.query(select));
            auto writer = take(database.begin_transaction());
            take(writer.execute("UPDATE samples SET label = 'writer' WHERE id = 1"));
            const auto status = [&] {
                const AllocationFailure exhausted{cut};
                return database.consolidate();
            }();
            require_same_rows(prior, take(database.query(select)));
            if (status) {
                const auto conflict = writer.commit();
                require(!conflict && conflict.error().code == ErrorCode::conflict,
                        "successful consolidation publishes its selected table revision");
                completed = true;
                break;
            }
            require(status.error().code == ErrorCode::limit, "consolidation allocation cut returns limit");
            success(writer.commit());
            ++rejections;
        }
        require(rejections > 1 && completed, "cuts exercise private preparation and eventual publication");
    }
}

/// A durable consolidation publishes the complete layout and preserves row ownership.
void durable_consolidation_ownership() {
    using glifistore::Database;
    using glifistore::storage::paged::File;
    const glifistore::DatabaseOptions options{.max_workers = 1};
    const glifistore::test::ScratchDirectory scratch;
    const auto path = scratch.path() / "consolidation-extent.gsdb";
    constexpr std::string_view select = "SELECT id, label FROM samples ORDER BY id";
    {
        const auto database = take(Database::open(path, options));
        take(database.execute("CREATE TABLE samples (id BIGINT PRIMARY KEY, label TEXT) STORAGE HYBRID"));
        take(database.execute("INSERT INTO samples VALUES (1, NULL), (2, 'base row')"));
        success(database.consolidate());
        auto delta = take(database.begin_transaction());
        const std::string label(2048, 'x');
        for (std::int64_t id = 3; id <= 51; ++id) {
            take(delta.execute("INSERT INTO samples VALUES (?, ?)", id,
                               std::string_view{label}.substr(static_cast<std::size_t>(id % 3))));
        }
        success(delta.commit());
    }
    const auto before = take(take(File::open(path))->anchor());
    glifistore::QueryResult expected;
    {
        const auto database = take(Database::open(path, options));
        auto pinned = take(database.begin_transaction());
        expected = take(pinned.query(select));
        success(database.consolidate());
        require_same_rows(expected, take(database.query(select)));
        require_same_rows(expected, take(pinned.query(select)));
    }
    const auto after = take(take(File::open(path))->anchor());
    require(after.generation == before.generation + 1 && after.high_water > before.high_water,
            "consolidation publishes one new V3 checkpoint");
    const auto reopened = take(Database::open(path, options));
    require_same_rows(expected, take(reopened.query(select)));
}

/// Checks that catalog-wide consolidation admits success or a losing generation conflict.
void catalog_wide_consolidation() {
    using glifistore::Database;
    using glifistore::DatabaseOptions;
    auto serial = take(Database::open(
        ":memory:", DatabaseOptions{.max_workers = 1, .enable_catalog_wide_consolidation = true}));
    auto per_table = take(Database::open(
        ":memory:", DatabaseOptions{.max_workers = 4, .enable_parallel_consolidation_ranges = false}));
    auto catalog_wide =
        take(Database::open(":memory:", DatabaseOptions{.max_workers = 4,
                                                        .enable_catalog_wide_consolidation = true,
                                                        .enable_parallel_consolidation_ranges = false}));
    const std::array<Database*, 3> databases{&serial, &per_table, &catalog_wide};
    for (auto* database : databases) {
        take(database->execute("CREATE TABLE samples (id BIGINT PRIMARY KEY) STORAGE COLUMN"));
        take(database->execute("CREATE TABLE measurements (id BIGINT PRIMARY KEY) STORAGE HYBRID"));
        take(database->execute("CREATE TABLE mixed (id BIGINT PRIMARY KEY, reading TEXT) STORAGE HYBRID"));
        take(database->execute("CREATE TABLE staging (id BIGINT PRIMARY KEY) STORAGE ROW"));
    }

    std::string samples = "INSERT INTO samples VALUES ";
    std::string measurements = "INSERT INTO measurements VALUES ";
    std::string mixed = "INSERT INTO mixed VALUES ";
    for (std::int64_t id = 0; id < 280; ++id) {
        if (id != 0) {
            samples += ',';
            measurements += ',';
            mixed += ',';
        }
        samples += '(' + std::to_string(id) + ')';
        measurements += '(' + std::to_string(1000 + id) + ')';
        mixed += '(' + std::to_string(id) + ',' +
                 (id % 7 == 0 ? "NULL" : "'series-" + std::to_string(id) + '\'') + ')';
    }
    for (auto* database : databases) {
        take(database->execute(samples));
        take(database->execute(measurements));
        take(database->execute(mixed));
        take(database->execute("INSERT INTO staging VALUES (42)"));
        success(database->consolidate());
    }

    auto pinned = take(catalog_wide.begin_transaction());
    for (auto* database : databases) {
        take(database->execute("INSERT INTO samples VALUES (280), (281)"));
        take(database->execute("INSERT INTO measurements VALUES (1280), (1281)"));
        take(database->execute("INSERT INTO mixed VALUES (280, 'last'), (281, NULL)"));
        take(database->execute("INSERT INTO staging VALUES (43)"));
    }
    success(serial.consolidate());
    success(per_table.consolidate());

    // These overlapping calls can see distinct generations or share a base generation.
    // The public results must reflect a single full installation in either schedule.
    std::barrier start(2);
    glifistore::Result<void> other;
    std::jthread concurrent([&] {
        start.arrive_and_wait();
        other = catalog_wide.consolidate();
    });
    start.arrive_and_wait();
    const auto current = catalog_wide.consolidate();
    concurrent.join();
    require((current || other) && (current || current.error().code == ErrorCode::conflict) &&
                (other || other.error().code == ErrorCode::conflict),
            "catalog-wide consolidation admits success or a losing generation conflict");

    struct Expected {
        std::string_view query;
        std::size_t pinned_count;
        std::size_t current_count;
    };

    constexpr std::array checks{Expected{"SELECT * FROM samples ORDER BY id", 280, 282},
                                Expected{"SELECT * FROM measurements ORDER BY id", 280, 282},
                                Expected{"SELECT * FROM mixed ORDER BY id", 280, 282},
                                Expected{"SELECT * FROM staging ORDER BY id", 1, 2}};
    for (const auto& [query, pinned_count, current_count] : checks) {
        auto reference = take(serial.query(query));
        require(reference.rows.size() == current_count, "newly committed rows appear before snapshot check");
        require_same_rows(reference, take(per_table.query(query)));
        require_same_rows(reference, take(catalog_wide.query(query)));
        reference.rows.resize(pinned_count);
        require_same_rows(reference, take(pinned.query(query)));
    }
    success(catalog_wide.consolidate());
}

/// Compares range consolidation across schedules, pinned snapshots and file reopen.
void row_range_consolidation() {
    using glifistore::Database;
    using glifistore::DatabaseOptions;
    using glifistore::ParallelThresholds;

    const glifistore::test::ScratchDirectory scratch;
    const auto path = scratch.path() / "ranges.gsdb";

    ParallelThresholds thresholds;
    thresholds.consolidation_min_rows = 128;
    thresholds.catalog_consolidation_min_cells = 256;
    thresholds.consolidation_range_min_rows = 256;
    auto serial = take(
        Database::open(":memory:", DatabaseOptions{.max_workers = 1, .parallel_thresholds = thresholds}));
    auto per_table = take(
        Database::open(":memory:", DatabaseOptions{.max_workers = 2, .parallel_thresholds = thresholds}));
    const DatabaseOptions catalog_options{
        .max_workers = 16, .enable_catalog_wide_consolidation = true, .parallel_thresholds = thresholds};

    constexpr std::array checks{std::string_view{"SELECT n FROM tall"},
                                std::string_view{"SELECT n FROM tall WHERE n IS NULL"},
                                std::string_view{"SELECT n FROM tall WHERE n < -100"},
                                std::string_view{"SELECT n FROM tall WHERE n > 9000"},
                                std::string_view{"SELECT * FROM mixed"},
                                std::string_view{"SELECT label FROM mixed WHERE n = 1017"},
                                std::string_view{"SELECT n FROM mixed WHERE n >= 1500 ORDER BY n "
                                                 "OFFSET 1 ROWS FETCH NEXT 3 ROWS ONLY"}};
    std::string initial = "INSERT INTO tall VALUES (NULL)";
    for (std::size_t index = 1; index < 255; ++index) {
        initial += index < 128 ? ", (NULL)" : ", (" + std::to_string(index) + ')';
    }
    std::string more = "INSERT INTO tall VALUES (256)";
    for (std::size_t index = 257; index < 512; ++index) {
        more += ", (" + std::to_string(index) + ')';
    }
    more += ", (9001)";
    std::string mixed = "INSERT INTO mixed VALUES (1000, 'long text in the first range')";
    for (std::size_t index = 1; index < 517; ++index) {
        mixed += ", (" + std::to_string(1000 + index) +
                 (index % 7 == 0 ? ", NULL)" : ", 'long text number " + std::to_string(index) + "')");
    }

    {
        auto catalog = take(Database::open(path, catalog_options));
        const std::array<Database*, 3> databases{&serial, &per_table, &catalog};
        for (auto* database : databases) {
            take(database->execute("CREATE TABLE tall (n BIGINT) STORAGE COLUMN"));
            take(database->execute(initial));
            success(database->consolidate());
            require(take(database->query(checks[0])).rows.size() == 255, "column below the split boundary");
            take(database->execute("INSERT INTO tall VALUES (-915)"));
            success(database->consolidate());
            const auto nulls = take(database->query(checks[1]));
            const auto minimum = take(database->query(checks[2]));
            require(nulls.rows.size() == 128 && minimum.rows.size() == 1 &&
                        take(minimum.rows.front().get<std::int64_t>(0)).get() == -915,
                    "two ranges preserve an all-NULL range and a trailing minimum");
        }
        const auto pinned_rows = take(serial.query(checks[0]));
        auto pinned_per_table = take(per_table.begin_transaction());
        auto pinned_catalog = take(catalog.begin_transaction());
        for (auto* database : databases) {
            take(database->execute(more));
            take(database->execute("CREATE TABLE mixed (n BIGINT PRIMARY KEY, label TEXT) STORAGE HYBRID"));
            take(database->execute(mixed));
            success(database->consolidate());
            take(database->execute("INSERT INTO mixed VALUES (1517, NULL)"));
            const auto duplicate = database->execute("INSERT INTO mixed VALUES (1017, 'duplicate')");
            require(!duplicate && duplicate.error().code == glifistore::ErrorCode::constraint,
                    "boxed delta insertion checks ownership of an existing dense base key");
            success(database->consolidate());
        }
        for (auto query : checks) {
            const auto expected = take(serial.query(query));
            require_same_rows(expected, take(per_table.query(query)));
            require_same_rows(expected, take(catalog.query(query)));
        }
        const auto maximum = take(catalog.query(checks[3]));
        require(maximum.rows.size() == 1 && take(maximum.rows.front().get<std::int64_t>(0)).get() == 9001,
                "range reduction retains a maximum in the last delta range");
        require_same_rows(pinned_rows, take(pinned_per_table.query(checks[0])));
        require_same_rows(pinned_rows, take(pinned_catalog.query(checks[0])));
    }
    auto reopened = take(Database::open(path, catalog_options));
    for (auto query : checks) {
        require_same_rows(take(serial.query(query)), take(reopened.query(query)));
    }
}

/// Verify that split jobs respect packed run boundaries, including adjacent deleted slots.
void fragmented_packed_range_consolidation() {
    using namespace glifistore;
    DatabaseOptions options{.max_workers = 4};
    options.parallel_thresholds.consolidation_min_rows = 64;
    options.parallel_thresholds.consolidation_range_min_rows = 64;
    auto database = take(Database::open(":memory:", options));
    take(database.execute("CREATE TABLE fragmented (id BIGINT PRIMARY KEY, score BIGINT NOT NULL)"));
    std::string insert = "INSERT INTO fragmented VALUES ";
    for (std::size_t row = 0; row < 271; ++row) {
        if (row != 0) {
            insert += ',';
        }
        insert += '(' + std::to_string(row) + ',' + std::to_string(row * 71) + ')';
    }
    take(database.execute(insert));
    auto original = take(database.begin_transaction());
    for (const std::int64_t key : {61, 62, 63, 64, 127, 128, 255}) {
        const std::array<Value, 1> parameters{key};
        require(take(database.execute("DELETE FROM fragmented WHERE id = ?", parameters)).affected_rows == 1,
                "the selected physical slot becomes a gap in the current delta");
    }
    constexpr std::string_view query = "SELECT id, score FROM fragmented ORDER BY id";
    auto packed = take(database.begin_transaction());
    const auto expected = take(packed.query(query));
    success(database.consolidate());
    require(expected.rows.size() == 264 && take(original.query(query)).rows.size() == 271,
            "consolidation retains both admitted row sequences");
    require_same_rows(expected, take(database.query(query)));
    require_same_rows(expected, take(packed.query(query)));

    auto predecessor = take(database.begin_transaction());
    constexpr std::string_view aggregates =
        "SELECT MIN(score), MAX(score), SUM(score), COUNT(*) FROM fragmented";
    const auto base_totals = take(predecessor.query(aggregates));
    take(database.execute("INSERT INTO fragmented VALUES (271,-100), (272,20000)"));
    success(database.consolidate());
    require_same_rows(base_totals, take(predecessor.query(aggregates)));
    const auto result = take(database.query(aggregates));
    constexpr std::array<Value, 4> expected_totals{-100, 20000, 2563475, 266};
    require(result.rows.size() == 1 && std::ranges::equal(result.rows.front().values, expected_totals),
            "reconsolidation counts the shared base summary once and merges the live delta");
}

/// Verify that packed backing lifetimes cross appends, a private edit and consolidation.
void wide_packed_backing_lifetime() {
    using namespace glifistore;
    constexpr std::size_t kWidth = 30;
    constexpr std::size_t kBatch = 32;
    constexpr std::size_t kRows = 832;
    constexpr std::int64_t kChangedKey = 768;
    constexpr std::int64_t kReplacement = -418;
    constexpr std::string_view kSelect = "SELECT id, c1, c29 FROM wide_backing ORDER BY id";
    const glifistore::test::ScratchDirectory scratch;
    const auto path = scratch.path() / "wide-backing.gsdb";
    const DatabaseOptions options{.max_workers = 1};
    std::string schema = "CREATE TABLE wide_backing (id BIGINT PRIMARY KEY";
    std::string insert = "INSERT INTO wide_backing VALUES ";
    for (std::size_t column = 1; column < kWidth; ++column) {
        schema += ", c" + std::to_string(column) + " BIGINT NOT NULL";
    }
    schema += ')';
    for (std::size_t row = 0; row < kBatch; ++row) {
        insert += row == 0 ? "(?" : ",(?";
        for (std::size_t column = 1; column < kWidth; ++column) {
            insert += ",?";
        }
        insert += ')';
    }
    const auto expect = [](const QueryResult& result, bool updated) {
        require(result.rows.size() == kRows, "the wide packed shape keeps every row");
        for (std::size_t row = 0; row < kRows; ++row) {
            const auto key = static_cast<std::int64_t>(row);
            const std::array<Value, 3> wanted{
                key, updated && key == kChangedKey ? kReplacement : key * 32 + 1, key * 32 + 29};
            require(std::ranges::equal(result.rows[row].values, wanted),
                    "packed backing preserves the exact values across blocks");
        }
    };
    {
        auto database = take(Database::open(path, options));
        take(database.execute(schema));
        auto writer = take(database.begin_transaction());
        std::vector<Value> cells(kBatch * kWidth);
        for (std::size_t start = 0; start < kRows; start += kBatch) {
            for (std::size_t row = 0; row < kBatch; ++row) {
                const auto key = static_cast<std::int64_t>(start + row);
                cells[row * kWidth] = key;
                for (std::size_t column = 1; column < kWidth; ++column) {
                    cells[row * kWidth + column] = key * 32 + static_cast<std::int64_t>(column);
                }
            }
            require(take(writer.execute(insert, cells)).affected_rows == kBatch,
                    "each packed append consumes the complete checked batch");
        }
        success(writer.commit());
        expect(take(database.query(kSelect)), false);
    }
    {
        auto database = take(Database::open(path, options));
        auto pinned = take(database.begin_transaction());
        const std::array<Value, 2> edit{kReplacement, kChangedKey};
        require(take(database.execute("UPDATE wide_backing SET c1 = ? WHERE id = ?", edit)).affected_rows ==
                    1,
                "the point edit detaches an inherited packed block");
        success(database.consolidate());
        expect(take(database.query(kSelect)), true);
        expect(take(pinned.query(kSelect)), false);
    }
    auto reopened = take(Database::open(path, options));
    expect(take(reopened.query(kSelect)), true);
}

/// Checks that default range consolidation and count scans preserve the exact integer results.
void default_range_consolidation() {
    using glifistore::Database;
    using glifistore::DatabaseOptions;

    constexpr auto options = DatabaseOptions{};
    static_assert(options.enable_parallel_consolidation_ranges && options.enable_parallel_select_scans);
    constexpr auto rows = std::max(options.parallel_thresholds.consolidation_range_min_rows,
                                   options.parallel_thresholds.select_scan_min_rows);
    constexpr std::size_t batch_rows = 1024;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE tall (n BIGINT) STORAGE COLUMN"));
    auto writer = take(database.begin_transaction());
    for (std::size_t first = 0; first < rows; first += batch_rows) {
        const auto count = std::min(batch_rows, rows - first);
        std::string insert = "INSERT INTO tall VALUES ";
        for (std::size_t index = 0; index < count; ++index) {
            if (index != 0) {
                insert += ", ";
            }
            const auto ordinal = first + index;
            insert += ordinal % 2 == 0 ? "(NULL)" : "(" + std::to_string(ordinal) + ')';
        }
        require(take(writer.execute(insert)).affected_rows == count, "insert a bounded tall-table batch");
    }
    success(writer.commit());

    auto pinned = take(database.begin_transaction());
    success(database.consolidate());
    require_same_rows(take(pinned.query("SELECT n FROM tall")), take(database.query("SELECT n FROM tall")));
    const auto counts = take(database.query("SELECT COUNT(n), COUNT(*) FROM tall"));
    require(counts.rows.size() == 1 && counts.rows.front().values.size() == 2 &&
                take(counts.rows.front().get<std::int64_t>(0)).get() == static_cast<std::int64_t>(rows / 2) &&
                take(counts.rows.front().get<std::int64_t>(1)).get() == static_cast<std::int64_t>(rows),
            "default range consolidation and count scans preserve the exact integer results");
}

/// Checks that mixed layout includes its delta NULL.
void consolidated_filtered_bigints() {
    using glifistore::Database;
    using glifistore::DatabaseOptions;
    using glifistore::Value;

    constexpr std::size_t repetitions = 128;
    constexpr std::array values{"NULL", "-9223372036854775808", "-1", "0", "1", "9223372036854775807"};
    std::string statement = "INSERT INTO bounds_test VALUES (0, NULL, NULL)";
    for (std::size_t row = 1; row < repetitions * 6; ++row) {
        statement += ", (0, " + std::string(values[row % values.size()]) + ", NULL)";
    }

    struct Case {
        std::string_view predicate;
        std::int64_t multiples;
        bool parameter = false;
        bool null_key = false;
    };

    constexpr std::array cases{Case{"v = ?", 1, true},
                               Case{"v <> ?", 4, true},
                               Case{"v < ?", 2, true},
                               Case{"v <= ?", 3, true},
                               Case{"v > ?", 2, true},
                               Case{"v >= ?", 3, true},
                               Case{"? < v", 2, true},
                               Case{"v < ?", 0, true, true},
                               Case{"v IS NULL", 1},
                               Case{"v IS NOT NULL", 5},
                               Case{"v >= -9223372036854775808", 5},
                               Case{"id >= ?", 6, true},
                               Case{"id <> ?", 0, true},
                               Case{"id IS NOT NULL", 6},
                               Case{"missing IS NULL", 6},
                               Case{"missing IS NOT NULL", 0}};
    const auto verify = [&](auto& owner) {
        for (const auto& test : cases) {
            std::array<Value, 1> parameters{test.null_key ? Value{} : Value{std::int64_t{0}}};
            const auto used = std::span<const Value>(parameters).first(test.parameter ? 1 : 0);
            const auto result = take(
                owner.query("SELECT COUNT(id) FROM bounds_test WHERE " + std::string(test.predicate), used));
            require(result.rows.size() == 1 &&
                        take(result.rows.front().template get<std::int64_t>(0)).get() ==
                            test.multiples * static_cast<std::int64_t>(repetitions),
                    test.predicate);
        }
    };
    for (const std::size_t workers : {1U, 4U}) {
        DatabaseOptions options{.max_workers = workers};
        options.parallel_thresholds.select_scan_min_rows = 64;
        auto database = take(Database::open(":memory:", options));
        take(database.execute("CREATE TABLE bounds_test (id BIGINT NOT NULL, v BIGINT, missing BIGINT)"));
        take(database.execute(statement));
        auto pinned = take(database.begin_transaction());
        success(database.consolidate());
        verify(database);
        verify(pinned);
        take(database.execute("INSERT INTO bounds_test VALUES (0, NULL, NULL)"));
        const auto mixed = take(database.query("SELECT COUNT(*) FROM bounds_test WHERE v IS NULL"));
        require(mixed.rows.size() == 1 && take(mixed.rows.front().get<std::int64_t>(0)).get() ==
                                              static_cast<std::int64_t>(repetitions + 1),
                "mixed layout includes its delta NULL");
    }
}

} // namespace

/// Runs batch ownership, worker admission and cancellation schedules.
int main() {
    try {
        bounds_and_serial_path();
        caller_only_faults_and_admission();
        concurrent_overlap_and_exactly_once();
        worker_handoffs_between_callers();
        move_only_callable_and_repeated_batches();
        borrowed_callable_forms();
        overlapping_and_recursive_admission();
        controlled_exception_and_borrowed_context_lifetime();
        exceptions_quiesce_and_executor_reuses();
        checked_executor_diagnostics();
        consolidation_allocation_cuts();
        durable_consolidation_ownership();
        catalog_wide_consolidation();
        row_range_consolidation();
        fragmented_packed_range_consolidation();
        wide_packed_backing_lifetime();
        default_range_consolidation();
        consolidated_filtered_bigints();
        std::cout << "parallel executor tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
