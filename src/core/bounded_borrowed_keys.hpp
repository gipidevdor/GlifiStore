// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/state.hpp"

#include <algorithm>
#include <bit>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <set>
#include <span>
#include <type_traits>
#include <vector>

namespace glifistore::detail {

// Admitted keys are validated, non-null values with stable owners. Variant order
// and equality agree on this domain, including the alternative index.
template <typename Hash = std::hash<Value>>
    requires std::default_initializable<Hash> && std::invocable<Hash, const Value&> &&
             std::same_as<std::invoke_result_t<Hash, const Value&>, std::size_t>
class BoundedBorrowedKeys {
  public:
    // Called once, at the inversion, with the admitted prefix and current key.
    /// Allocates power-of-two hash slots for the validated prefix and first inversion.
    void start(std::size_t count) {
        assert(count > 0 && count <= kMaxRows && slots_.empty() && tree_.empty());
        slots_.resize(std::bit_ceil(2 * count));
    }

    /// Uses bounded hash probes and promotes to ordered lookup when probes fail.
    [[nodiscard]] bool insert(const Value& key) {
        if (slots_.empty()) {
            return tree_.insert(key).second;
        }
        const Slot entry{std::addressof(key), Hash{}(key)};
        if (size_ < slots_.size() / 2 || grow()) {
            if (auto* position = probe(slots_, entry, true)) {
                if (position->key != nullptr) {
                    return false;
                }
                *position = entry;
                ++size_;
                return true;
            }
        }
        promote();
        return tree_.insert(key).second;
    }

  private:
    struct Slot {
        const Value* key = nullptr;
        std::size_t hash = 0;
    };

    using BorrowedKey = std::reference_wrapper<const Value>;

    struct KeyLess {
        /// Compares stable borrowed key values for the ordered fallback.
        bool operator()(BorrowedKey left, BorrowedKey right) const {
            return left.get() < right.get();
        }
    };

    /// Probes a bounded sequence using an odd stride and detects matching keys.
    static Slot* probe(std::span<Slot> slots, const Slot& entry, bool check_duplicate) {
        constexpr std::size_t kMaxProbes = 32;
        const auto mask = slots.size() - 1;
        const auto step = std::rotr(entry.hash, std::numeric_limits<std::size_t>::digits / 2) | 1U;
        auto index = entry.hash & mask;
        for (auto remaining = std::min(kMaxProbes, slots.size()); remaining != 0; --remaining) {
            auto& current = slots[index];
            if (current.key == nullptr ||
                (check_duplicate && current.hash == entry.hash && *current.key == *entry.key)) {
                return &current;
            }
            index = (index + step) & mask;
        }
        return nullptr;
    }

    /// Reinserts all occupied slots into a larger table before swapping it in.
    [[nodiscard]] bool grow() {
        // The admitted row count bounds both this size and every replacement allocation.
        std::vector<Slot> grown(2 * slots_.size());
        for (const auto& entry : slots_) {
            if (entry.key != nullptr) {
                auto* position = probe(grown, entry, false);
                if (!position) {
                    return false;
                }
                *position = entry;
            }
        }
        slots_.swap(grown);
        return true;
    }

    /// Moves borrowed key references into the ordered set and releases hash slots.
    void promote() {
        for (const auto& entry : slots_) {
            if (entry.key != nullptr) {
                tree_.emplace(*entry.key);
            }
        }
        std::vector<Slot>{}.swap(slots_);
    }

    std::vector<Slot> slots_;
    std::set<BorrowedKey, KeyLess> tree_;
    std::size_t size_ = 0;
};

} // namespace glifistore::detail
