// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <new>
#include <optional>

namespace glifistore::test {
namespace detail {
thread_local std::optional<std::size_t> allocations_before_failure;
}

/// Fail the current test thread's ordinary allocations after a successful prefix.
class AllocationFailure {
  public:
    explicit AllocationFailure(std::size_t successful_allocations = 0) noexcept {
        assert(!detail::allocations_before_failure);
        detail::allocations_before_failure = successful_allocations;
    }

    AllocationFailure(const AllocationFailure&) = delete;
    AllocationFailure& operator=(const AllocationFailure&) = delete;

    /// Disarm before assertions or unrelated work can allocate.
    ~AllocationFailure() {
        detail::allocations_before_failure.reset();
    }
};

namespace detail {
/// Allocate through the native test process with the current thread's cut applied.
[[nodiscard]] void* allocate(std::size_t size) {
    if (allocations_before_failure) {
        if (*allocations_before_failure == 0) {
            throw std::bad_alloc{};
        }
        --*allocations_before_failure;
    }
    for (;;) {
        if (auto* address = std::malloc(size == 0 ? 1 : size)) {
            return address;
        }
        if (const auto handler = std::get_new_handler()) {
            handler();
        } else {
            throw std::bad_alloc{};
        }
    }
}
} // namespace detail
} // namespace glifistore::test

// Include this helper in exactly one translation unit per test executable.
void* operator new(std::size_t size) {
    return glifistore::test::detail::allocate(size);
}

void* operator new[](std::size_t size) {
    return glifistore::test::detail::allocate(size);
}

void operator delete(void* address) noexcept {
    std::free(address);
}

void operator delete[](void* address) noexcept {
    std::free(address);
}

#if defined(__cpp_sized_deallocation)
void operator delete(void* address, std::size_t) noexcept {
    std::free(address);
}

void operator delete[](void* address, std::size_t) noexcept {
    std::free(address);
}
#endif
