// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/memory/arena.hpp"

#include <algorithm>
#include <memory>
#include <new>

namespace glifistore::memory {

/// Allocates the fixed backing buffer for all arena requests.
Arena::Arena(std::size_t capacity_bytes) : buffer_(capacity_bytes) {}

/// Reports occupied bytes, including alignment padding.
std::size_t Arena::used_bytes() const noexcept {
    return used_bytes_;
}

/// Reports the size of the fixed backing buffer.
std::size_t Arena::capacity_bytes() const noexcept {
    return buffer_.size();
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
    if (alignment == 0 || (alignment & (alignment - 1)) != 0 || used_bytes_ == buffer_.size()) {
        throw std::bad_alloc{};
    }
    bytes = std::max(bytes, std::size_t{1});
    void* address = buffer_.data() + used_bytes_;
    std::size_t available_bytes = buffer_.size() - used_bytes_;
    void* aligned = std::align(alignment, bytes, address, available_bytes);
    if (!aligned) {
        throw std::bad_alloc{};
    }
    const auto padding_bytes =
        static_cast<std::size_t>(static_cast<std::byte*>(aligned) - (buffer_.data() + used_bytes_));
    used_bytes_ += padding_bytes + bytes;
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
