// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <memory_resource>
#include <vector>

namespace glifistore::memory {

/// Fixed-budget, thread-confined PMR arena. Allocation never falls back to an upstream resource.
class Arena final : public std::pmr::memory_resource {
  public:
    explicit Arena(std::size_t capacity_bytes);
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;
    [[nodiscard]] std::size_t used_bytes() const noexcept;
    [[nodiscard]] std::size_t capacity_bytes() const noexcept;
    [[nodiscard]] std::size_t high_water_bytes() const noexcept;
    /// All allocations must be dead before reset; resetting does not run destructors.
    void reset() noexcept;

  private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override;
    void do_deallocate(void*, std::size_t, std::size_t) override;
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override;
    std::vector<std::byte> buffer_;
    std::size_t used_bytes_ = 0;
    std::size_t high_water_bytes_ = 0;
};

} // namespace glifistore::memory
