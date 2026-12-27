// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/packed_bigint_storage.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <sys/mman.h>

namespace glifistore::platform {

namespace {

template <std::size_t CellCount> struct PackedBigintExtent {
    std::array<std::int64_t, CellCount> cells;

    /// Begin the array lifetime without touching unassigned pages.
    PackedBigintExtent() noexcept {}
};

/// Create a typed array without committing its unused pages.
template <std::size_t CellCount> [[nodiscard]] auto* map_extent() noexcept {
    using Extent = PackedBigintExtent<CellCount>;
    constexpr auto bytes = sizeof(Extent);
    static_assert(bytes == CellCount * sizeof(std::int64_t));
    void* const backing = ::mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (backing == MAP_FAILED) {
        return static_cast<Extent*>(nullptr);
    }
    if (backing == nullptr) {
        static_cast<void>(::munmap(backing, bytes));
        return static_cast<Extent*>(nullptr);
    }
    return std::construct_at(static_cast<Extent*>(backing));
}

/// Select the first bounded array shape that can hold the requested signed cells.
template <std::size_t CellCount> [[nodiscard]] std::int64_t* map_dense_extent(std::size_t capacity) noexcept {
    if constexpr (CellCount < kMaximumDenseBigintMapping) {
        if (capacity > CellCount) {
            return map_dense_extent<CellCount * 2>(capacity);
        }
    }
    const auto extent = map_extent<CellCount>();
    return extent ? extent->cells.data() : nullptr;
}

} // namespace

/// Own an independent writable extent, or report native mapping refusal for allocator fallback.
[[nodiscard]] std::shared_ptr<std::int64_t[]> map_packed_bigint_cells(std::size_t count) {
    if (count == 0 || count > kPackedBigintSlabCells) {
        return {};
    }
    auto* const extent = map_extent<kPackedBigintSlabCells>();
    if (!extent) {
        return {};
    }
    // Each admitted block initializes its live objects before any read.
    return {extent->cells.data(), [extent](std::int64_t*) noexcept {
                std::destroy_at(extent);
                static_cast<void>(::munmap(extent, sizeof(*extent)));
            }};
}

/// Reserve a checked dense capacity with the same typed layout on all Darwin targets.
[[nodiscard]] std::int64_t* map_dense_bigint_cells(std::size_t capacity) noexcept {
    if (capacity < kMinimumDenseBigintMapping || capacity > kMaximumDenseBigintMapping) {
        return nullptr;
    }
    return map_dense_extent<kMinimumDenseBigintMapping>(capacity);
}

/// The typed array occupies the mapping from its first word to its rounded boundary.
void unmap_dense_bigint_cells(std::int64_t* cells, std::size_t capacity) noexcept {
    assert(capacity >= kMinimumDenseBigintMapping && capacity <= kMaximumDenseBigintMapping);
    static_cast<void>(::munmap(cells, std::bit_ceil(capacity) * sizeof(std::int64_t)));
}

} // namespace glifistore::platform
