// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/packed_bigint_storage.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <type_traits>
#include <vector>

namespace glifistore::detail {

template <typename T>
    requires std::is_object_v<T> && (!std::is_const_v<T> && !std::is_volatile_v<T>)
class DenseColumnAllocator {
  public:
    using value_type = T;
    using is_always_equal = std::true_type;

    constexpr DenseColumnAllocator() noexcept = default;

    /// Rebound allocators have no private identity or owner state.
    template <typename U> explicit constexpr DenseColumnAllocator(const DenseColumnAllocator<U>&) noexcept {}

    /// Begin a private signed slot's lifetime without writing a placeholder.
    // ES.20: only overwrite builders default-insert. They settle the initialized prefix before any read.
    void construct(std::int64_t* cell) noexcept
        requires std::same_as<T, std::int64_t>
    {
        std::uninitialized_default_construct_n(cell, 1);
    }

    /// Map an admitted large signed capacity; keep the exact ordinary allocation for other requests.
    [[nodiscard]] T* allocate(std::size_t capacity) {
        if constexpr (std::same_as<T, std::int64_t>) {
            if (maps(capacity)) {
                if (auto* cells = platform::map_dense_bigint_cells(capacity)) {
                    return cells;
                }
                throw std::bad_alloc{};
            }
        }
        return std::allocator<T>{}.allocate(capacity);
    }

    /// The vector supplies the same capacity on release, so no allocation registry is needed.
    void deallocate(T* cells, std::size_t capacity) noexcept {
        if constexpr (std::same_as<T, std::int64_t>) {
            if (maps(capacity)) {
                platform::unmap_dense_bigint_cells(cells, capacity);
                return;
            }
        }
        std::allocator<T>{}.deallocate(cells, capacity);
    }

    template <typename U> constexpr bool operator==(const DenseColumnAllocator<U>&) const noexcept {
        return true;
    }

  private:
    /// Apply identical admission on allocation and release.
    [[nodiscard]] static constexpr bool maps(std::size_t capacity) noexcept {
        return capacity >= platform::kMinimumDenseBigintMapping &&
               capacity <= platform::kMaximumDenseBigintMapping;
    }
};

using DenseBigintColumn = std::vector<std::int64_t, DenseColumnAllocator<std::int64_t>>;

} // namespace glifistore::detail
