// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>

namespace glifistore::concurrency {

/// Bounded single-producer/single-consumer ownership-transfer channel.
/// Exactly one producer may call try_push and exactly one consumer may call try_pop.
/// Construction, destruction and endpoint reassignment require both endpoints to be quiescent.
/// Queue operations allocate no storage; payload moves/destructors retain their own progress contract.
/// Only the index atomics' lock-free property is reported, not the progress of arbitrary payload code.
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
    static constexpr bool is_always_lock_free = std::atomic<std::size_t>::is_always_lock_free;

    SpscQueue() noexcept = default;
    ~SpscQueue() = default;
    SpscQueue(const SpscQueue&) = delete;
    SpscQueue& operator=(const SpscQueue&) = delete;
    SpscQueue(SpscQueue&&) = delete;
    SpscQueue& operator=(SpscQueue&&) = delete;

    [[nodiscard]] static constexpr std::size_t capacity() noexcept {
        return Capacity;
    }

    [[nodiscard]] bool is_lock_free() const noexcept {
        return producer_.position.is_lock_free() && consumer_.position.is_lock_free();
    }

    /// Returns false without moving value when the channel is full.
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

    /// Transfers ownership of one item, or returns nullopt when no published item is available.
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
    [[nodiscard]] static constexpr std::size_t next(std::size_t position) noexcept {
        // A spare slot distinguishes full from empty, with no monotonic-counter wrap assumptions.
        return position == Capacity ? 0 : position + 1;
    }

    std::array<std::optional<T>, Capacity + 1> slots_{};
    Cursor producer_;
    Cursor consumer_;
};

} // namespace glifistore::concurrency
