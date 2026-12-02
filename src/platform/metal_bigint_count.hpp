// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace glifistore::platform {

inline constexpr std::size_t kMaxMetalBigintCountRows = 100'000;
inline constexpr std::size_t kMaxMetalBigintCountThresholds = 128;

struct BigintCountThreshold {
    std::int64_t left_min;
    std::int64_t right_min;
};

enum class MetalBigintCountTiling { single_threshold, four_thresholds };
enum class MetalBigintCountPlacement { automatic, gpu_only };

class MetalBigintCount {
  public:
    MetalBigintCount(MetalBigintCount&&) noexcept;
    MetalBigintCount& operator=(MetalBigintCount&&) noexcept;
    ~MetalBigintCount();

    [[nodiscard]] static Result<MetalBigintCount>
    open(MetalBigintCountTiling tiling = MetalBigintCountTiling::single_threshold);
    [[nodiscard]] static Result<MetalBigintCount> open(MetalBigintCountTiling tiling,
                                                       MetalBigintCountPlacement placement);

    [[nodiscard]] std::size_t storage_bytes() const noexcept;

    // The caller serializes operations, movement and destruction. Input columns are copied.
    // Nonempty validity bitmaps have one word per 64 rows, rounded up.
    [[nodiscard]] Result<void> prepare(ColumnVector<const std::int64_t> left,
                                       ColumnVector<const std::int64_t> right);

    // Both spans are borrowed and disjoint through synchronous completion.
    // Count valid rows with left > left_min and right > right_min, in threshold order.
    [[nodiscard]] Result<void> count(std::span<const BigintCountThreshold> thresholds,
                                     std::span<std::uint32_t> results);

  private:
    MetalBigintCount() noexcept;
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace glifistore::platform
