// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/** @file
 *  @brief Fixed-budget storage for short-lived PMR allocations.
 *  @ingroup api_primitives
 */

#pragma once

#include <cstddef>
#include <memory>
#include <memory_resource>

namespace glifistore::memory {

/** @brief Thread-confined PMR arena with fixed-capacity owned storage.
 *  @ingroup api_primitives
 *
 *  Allocations consume space until reset(), including alignment padding. An allocation that
 *  cannot fit throws `std::bad_alloc`. Clients initialize the storage they receive. All PMR
 *  clients borrow this resource and must release their storage while the arena is still alive.
 *  The caller destroys arena-backed objects before resetting or destroying the resource.
 */
class Arena final : public std::pmr::memory_resource {
  public:
    /// Allocate the backing store with the given byte budget.
    explicit Arena(std::size_t capacity_bytes);
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;
    /// Return bytes consumed since construction or reset, including alignment padding.
    [[nodiscard]] std::size_t used_bytes() const noexcept;

    /// Return the fixed backing-store capacity in bytes.
    [[nodiscard]] std::size_t capacity_bytes() const noexcept;

    /// Return the highest recorded used byte count over the resource's lifetime.
    [[nodiscard]] std::size_t high_water_bytes() const noexcept;

    /** @brief Reuse the backing store from its beginning and preserve the high-water mark.
     *  @pre Destroy all arena-backed objects and release all outstanding allocations first.
     */
    void reset() noexcept;

  private:
    /// Align the bump cursor within the fixed backing extent before advancing it.
    void* do_allocate(std::size_t bytes, std::size_t alignment) override;
    /// Retain individual allocations until the whole monotonic arena is reset.
    void do_deallocate(void*, std::size_t, std::size_t) override;
    /// Treat only the identical memory resource as interchangeable.
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override;
    std::unique_ptr<std::byte[]> buffer_;
    std::size_t capacity_bytes_;
    std::size_t used_bytes_ = 0;
    std::size_t high_water_bytes_ = 0;
};

} // namespace glifistore::memory
