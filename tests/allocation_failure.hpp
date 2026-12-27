// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <new>
#include <optional>

namespace glifistore::test {
struct AllocationLimits {
    std::size_t successful_allocations = std::numeric_limits<std::size_t>::max();
    std::size_t maximum_bytes = std::numeric_limits<std::size_t>::max();
};

namespace detail {
thread_local std::optional<AllocationLimits> allocation_limits;
}

/// Bound the current test thread's ordinary allocations by count or request size.
class AllocationFailure {
  public:
    explicit AllocationFailure(std::size_t successful_allocations = 0) noexcept
        : AllocationFailure(AllocationLimits{.successful_allocations = successful_allocations}) {}

    explicit AllocationFailure(AllocationLimits limits) noexcept {
        assert(!detail::allocation_limits);
        detail::allocation_limits = limits;
    }

    AllocationFailure(const AllocationFailure&) = delete;
    AllocationFailure& operator=(const AllocationFailure&) = delete;

    /// Disarm before assertions or unrelated work can allocate.
    ~AllocationFailure() {
        detail::allocation_limits.reset();
    }
};

namespace detail {
/// Allocate through the native test process with the current thread's cut applied.
[[nodiscard]] void* allocate(std::size_t size) {
    if (allocation_limits) {
        if (allocation_limits->successful_allocations == 0 || size > allocation_limits->maximum_bytes) {
            throw std::bad_alloc{};
        }
        --allocation_limits->successful_allocations;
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

// R.10/R.11 test exception: replace the native allocation hooks to observe
// exhaustion in existing owners. Include this helper in one translation unit
// per test executable.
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
