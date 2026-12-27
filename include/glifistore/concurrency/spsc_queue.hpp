// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/** @file
 *  @brief Fixed-capacity FIFO ownership transfer between two endpoints.
 *  @ingroup api_concurrency
 */

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>

namespace glifistore::concurrency {

/** @brief Fixed-capacity single-producer, single-consumer FIFO channel.
 *  @ingroup api_concurrency
 *  @tparam T Payload type with nonthrowing move construction and destruction.
 *  @tparam Capacity Number of items the queue can hold, at least two.
 *
 *  Only the producer calls try_push() and only the consumer calls try_pop(). Construction,
 *  destruction and endpoint reassignment require both endpoints to be quiescent. Queue storage
 *  is inline. Payload operations have their own allocation and progress contracts.
 */
template <typename T, std::size_t Capacity> class SpscQueue {
    static_assert(Capacity >= 2, "SPSC capacity must be at least two items");
    static_assert(Capacity < std::numeric_limits<std::size_t>::max(), "SPSC backing size overflows");
    static_assert(std::is_nothrow_move_constructible_v<T>, "SPSC payload move construction must not throw");
    static_assert(std::is_nothrow_destructible_v<T>, "SPSC payload destruction must not throw");

    // Padding keeps the endpoint-owned counters separate on the first macOS targets.
    // Its size is a layout choice, not a correctness assumption about cache-line sizes.
    struct alignas(128) Cursor {
        std::atomic<std::size_t> position{0};
    };

  public:
    /// Compile-time lock-free property of the queue's index atomics.
    static constexpr bool is_always_lock_free = std::atomic<std::size_t>::is_always_lock_free;

    SpscQueue() noexcept = default;
    ~SpscQueue() = default;
    SpscQueue(const SpscQueue&) = delete;
    SpscQueue& operator=(const SpscQueue&) = delete;
    SpscQueue(SpscQueue&&) = delete;
    SpscQueue& operator=(SpscQueue&&) = delete;

    /// Return the maximum number of items the queue can hold.
    [[nodiscard]] static constexpr std::size_t capacity() noexcept {
        return Capacity;
    }

    /// Report the runtime lock-free property of the two index atomics.
    [[nodiscard]] bool is_lock_free() const noexcept {
        return producer_.position.is_lock_free() && consumer_.position.is_lock_free();
    }

    /** @brief Try to move a payload into the FIFO from the producer endpoint.
     *  @param value Item to transfer.
     *  @return True after publishing the item, or false if full, leaving @p value untouched.
     */
    [[nodiscard]] bool try_push(T&& value) noexcept {
        const auto position = producer_.position.load(std::memory_order_relaxed);
        const auto following = next(position);
        if (following == consumer_.position.load(std::memory_order_acquire)) {
            return false;
        }
        // The consumer's release makes its prior move/destruction complete before slot reuse.
        slots_[position].emplace(std::move(value));
        producer_.position.store(following, std::memory_order_release);
        return true;
    }

    /** @brief Try to remove the oldest published item from the consumer endpoint.
     *  @return An owning item, or `std::nullopt` when no published item is available.
     */
    [[nodiscard]] std::optional<T> try_pop() noexcept {
        const auto position = consumer_.position.load(std::memory_order_relaxed);
        if (position == producer_.position.load(std::memory_order_acquire)) {
            return std::nullopt;
        }
        // The producer's release publishes the completed payload construction to this consumer.
        std::optional<T> result(std::in_place, std::move(*slots_[position]));
        slots_[position].reset();
        consumer_.position.store(next(position), std::memory_order_release);
        return result;
    }

  private:
    /// Wrap the ring over its usable slots and the extra slot that separates full from empty.
    [[nodiscard]] static constexpr std::size_t next(std::size_t position) noexcept {
        // A spare slot distinguishes full from empty, with no monotonic-counter wrap assumptions.
        return position == Capacity ? 0 : position + 1;
    }

    std::array<std::optional<T>, Capacity + 1> slots_{};
    Cursor producer_;
    Cursor consumer_;
};

} // namespace glifistore::concurrency
