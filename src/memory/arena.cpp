// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/memory/arena.hpp"

#include <algorithm>
#include <bit>
#include <memory>
#include <new>

namespace glifistore::memory {

/// Allocates the fixed backing buffer for all arena requests.
Arena::Arena(std::size_t capacity_bytes)
    : buffer_(capacity_bytes == 0 ? nullptr : std::make_unique_for_overwrite<std::byte[]>(capacity_bytes)),
      capacity_bytes_(capacity_bytes) {}

/// Reports occupied bytes, including alignment padding.
std::size_t Arena::used_bytes() const noexcept {
    return used_bytes_;
}

/// Reports the size of the fixed backing buffer.
std::size_t Arena::capacity_bytes() const noexcept {
    return capacity_bytes_;
}

/// Reports the largest cursor position reached across resets.
std::size_t Arena::high_water_bytes() const noexcept {
    return high_water_bytes_;
}

/// Rewinds the bump cursor so subsequent allocations can reuse the buffer.
void Arena::reset() noexcept {
    used_bytes_ = 0;
}

/// Aligns the remaining buffer, then advances the cursor after the request fits.
void* Arena::do_allocate(std::size_t bytes, std::size_t alignment) {
    bytes = std::max(bytes, std::size_t{1});
    auto available = capacity_bytes_ - used_bytes_;
    if (!std::has_single_bit(alignment) || bytes > available) {
        throw std::bad_alloc{};
    }
    void* address = buffer_.get() + used_bytes_;
    void* const aligned = std::align(alignment, bytes, address, available);
    if (!aligned) {
        throw std::bad_alloc{};
    }
    // align removes padding from available. The request fits in the remainder.
    used_bytes_ = capacity_bytes_ - (available - bytes);
    high_water_bytes_ = std::max(high_water_bytes_, used_bytes_);
    return aligned;
}

/// Keeps individual allocations in place until the next reset.
void Arena::do_deallocate(void*, std::size_t, std::size_t) {}

/// Shares deallocation authority only with the same arena instance.
bool Arena::do_is_equal(const std::pmr::memory_resource& other) const noexcept {
    return this == &other;
}

} // namespace glifistore::memory
