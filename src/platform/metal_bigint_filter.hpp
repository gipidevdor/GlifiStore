// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace glifistore::platform {

inline constexpr std::size_t kMaxMetalBigintFilterRows = 100'000;

enum class BigintFilterBackend { scalar, metal };

// Inputs are borrowed until the call returns. Selection must not overlap them.
// Empty validity means all rows are valid. Otherwise 0 is NULL and nonzero is valid.
[[nodiscard]] Result<void> bigint_greater_than_scalar(std::span<const std::int64_t> values,
                                                      std::span<const std::uint8_t> validity,
                                                      std::int64_t threshold,
                                                      std::span<std::uint8_t> selection);

class MetalBigintFilter {
  public:
    // The default and a moved-from owner use the scalar path.
    MetalBigintFilter() noexcept;
    /// Transfer native capacity and leave the moved-from owner available for scalar use.
    MetalBigintFilter(MetalBigintFilter&&) noexcept;
    MetalBigintFilter& operator=(MetalBigintFilter&&) noexcept;
    /// Release buffers after synchronous calls have released their borrows.
    ~MetalBigintFilter();

    /// Validate the capacity and acquire one reusable native filtering context.
    [[nodiscard]] static Result<MetalBigintFilter> open(std::size_t capacity);

    // The caller serializes this operation, moves and destruction on the owner.
    // The input contract is the same as for bigint_greater_than_scalar.
    [[nodiscard]] Result<BigintFilterBackend> filter(std::span<const std::int64_t> values,
                                                     std::span<const std::uint8_t> validity,
                                                     std::int64_t threshold,
                                                     std::span<std::uint8_t> selection);

  private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace glifistore::platform
