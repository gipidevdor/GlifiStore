#pragma once

#include "platform/metal_bigint_count.hpp"

namespace glifistore::platform {

class ReferenceMetalBigintCount {
  public:
    ReferenceMetalBigintCount(ReferenceMetalBigintCount&&) noexcept;
    ReferenceMetalBigintCount& operator=(ReferenceMetalBigintCount&&) noexcept;
    ~ReferenceMetalBigintCount();

    [[nodiscard]] static Result<ReferenceMetalBigintCount>
    open(MetalBigintCountTiling tiling = MetalBigintCountTiling::single_threshold);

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
    ReferenceMetalBigintCount() noexcept;
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace glifistore::platform
