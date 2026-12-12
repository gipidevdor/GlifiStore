// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/concurrency/spsc_queue.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>

namespace {

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

struct MoveOnly {
    inline static std::atomic<std::int64_t> live{0};
    inline static std::atomic<std::int64_t> moves{0};
    std::int64_t value;

    /// Tracks each live move-only owner with a relaxed atomic counter.
    explicit MoveOnly(std::int64_t initial) noexcept : value(initial) {
        live.fetch_add(1, std::memory_order_relaxed);
    }

    /// Tracks each live move-only owner with a relaxed atomic counter.
    MoveOnly(MoveOnly&& other) noexcept : value(std::exchange(other.value, -1)) {
        live.fetch_add(1, std::memory_order_relaxed);
        moves.fetch_add(1, std::memory_order_relaxed);
    }

    /// Decrements the live-owner count on destruction.
    ~MoveOnly() {
        live.fetch_sub(1, std::memory_order_relaxed);
    }

    MoveOnly(const MoveOnly&) = delete;
    MoveOnly& operator=(const MoveOnly&) = delete;
    MoveOnly& operator=(MoveOnly&&) = delete;
};

using Queue = glifistore::concurrency::SpscQueue<MoveOnly, 2>;
static_assert(!std::is_copy_constructible_v<Queue>);
static_assert(!std::is_move_constructible_v<Queue>);
static_assert(Queue::capacity() == 2);
static_assert(noexcept(std::declval<Queue&>().try_push(std::declval<MoveOnly&&>())));
static_assert(noexcept(std::declval<Queue&>().try_pop()));

/// Checks that full rejection does not consume the item.
void full_empty_and_ownership() {
    require(MoveOnly::live.load() == 0, "payloads survive an earlier test");
    {
        Queue queue;
        require(queue.is_lock_free(), "native size_t queue indices must be lock-free in this campaign");
        require(!queue.try_pop(), "new queue is empty");
        MoveOnly first(11);
        MoveOnly second(22);
        MoveOnly rejected(33);
        require(queue.try_push(std::move(first)), "first item admitted");
        require(queue.try_push(std::move(second)), "second item admitted up to logical capacity");
        const auto before_rejection = MoveOnly::moves.load();
        require(!queue.try_push(std::move(rejected)), "full queue rejects item");
        // F.18: try_push consumes the payload only after detecting capacity.
        // NOLINTNEXTLINE(bugprone-use-after-move)
        require(rejected.value == 33 && MoveOnly::moves.load() == before_rejection,
                "full rejection does not consume the item");
        {
            auto item = queue.try_pop();
            require(item && item->value == 11, "FIFO ownership transfer");
        }
        require(queue.try_push(std::move(rejected)), "released capacity can be reused");
        auto second_item = queue.try_pop();
        auto third_item = queue.try_pop();
        require(second_item && second_item->value == 22, "second FIFO item");
        require(third_item && third_item->value == 33, "third FIFO item after wrap");
        require(!queue.try_pop(), "drained queue is empty");
    }
    require(MoveOnly::live.load() == 0, "all moved payload objects are destroyed");
}

/// Checks that non-power-of-two capacity admits every slot.
void arbitrary_capacity_and_repeated_wrap() {
    glifistore::concurrency::SpscQueue<std::uint64_t, 3> queue;
    for (std::uint64_t round = 0; round < 10000; ++round) {
        for (std::uint64_t item = 0; item < 3; ++item) {
            auto value = round * 3 + item;
            require(queue.try_push(std::move(value)), "non-power-of-two capacity admits every slot");
        }
        auto rejected = round;
        require(!queue.try_push(std::move(rejected)), "non-power-of-two full detection");
        for (std::uint64_t item = 0; item < 3; ++item) {
            const auto value = queue.try_pop();
            require(value && *value == round * 3 + item, "repeated wrapped FIFO sequence");
        }
        require(!queue.try_pop(), "repeated wrapped empty detection");
    }
}

/// Checks unique owner moved into queue.
void retained_items_and_unique_ownership() {
    require(MoveOnly::live.load() == 0, "payload baseline before queue teardown");
    {
        glifistore::concurrency::SpscQueue<MoveOnly, 4> queue;
        {
            MoveOnly first(7);
            MoveOnly second(8);
            require(queue.try_push(std::move(first)) && queue.try_push(std::move(second)),
                    "queue retains independently owned payloads");
        }
        require(MoveOnly::live.load() == 2, "two queued payloads remain alive");
    }
    require(MoveOnly::live.load() == 0, "quiescent queue destruction destroys queued payloads");

    glifistore::concurrency::SpscQueue<std::unique_ptr<int>, 2> pointers;
    auto pointer = std::make_unique<int>(42);
    const auto* address = pointer.get();
    require(pointers.try_push(std::move(pointer)) && !pointer, "unique owner moved into queue");
    auto received = pointers.try_pop();
    require(received && received->get() == address && **received == 42, "same unique owner returned");
}

/// Checks that threaded transfer preserves FIFO and full-rejection ownership.
void concurrent_ordered_transfer() {
    using TransferQueue = glifistore::concurrency::SpscQueue<MoveOnly, 256>;
    require(MoveOnly::live.load() == 0, "payload baseline before threaded transfer");
    constexpr std::int64_t kItems = 100000;
    {
        TransferQueue queue;
        std::atomic<bool> failed{false};
        std::jthread producer([&] {
            for (std::int64_t index = 0; index < kItems; ++index) {
                MoveOnly item(index);
                while (!queue.try_push(std::move(item))) {
                    // F.18: a failed push leaves the payload intact for the next retry.
                    // NOLINTNEXTLINE(bugprone-use-after-move)
                    if (item.value != index) {
                        failed.store(true, std::memory_order_relaxed);
                    }
                    std::this_thread::yield();
                }
            }
        });
        std::jthread consumer([&] {
            for (std::int64_t index = 0; index < kItems;) {
                auto item = queue.try_pop();
                if (!item) {
                    std::this_thread::yield();
                    continue;
                }
                if (item->value != index) {
                    failed.store(true, std::memory_order_relaxed);
                }
                ++index;
            }
        });
        producer.join();
        consumer.join();
        require(!failed.load(), "threaded transfer preserves FIFO and full-rejection ownership");
        require(!queue.try_pop(), "threaded transfer drains every item");
    }
    require(MoveOnly::live.load() == 0, "threaded payload lifetime accounting");
}

} // namespace

/// Runs queue ownership, lifetime and concurrent progress witnesses.
int main() {
    try {
        full_empty_and_ownership();
        arbitrary_capacity_and_repeated_wrap();
        retained_items_and_unique_ownership();
        concurrent_ordered_transfer();
        std::cout << "SPSC index atomics: runtime lock-free=true, always lock-free="
                  << (Queue::is_always_lock_free ? "true" : "false") << '\n';
        std::cout << "concurrency tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
