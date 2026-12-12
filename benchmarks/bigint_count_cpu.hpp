// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/vector.hpp"
#include "platform/metal_bigint_count.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace glifistore::benchmarks {

// Borrow live views for one checked call. Counts must not overlap the inputs.
[[nodiscard]] Result<void> count_borrowed_bigints(ColumnVector<const std::int64_t> left,
                                                  ColumnVector<const std::int64_t> right,
                                                  std::span<const platform::BigintCountThreshold> thresholds,
                                                  std::span<std::uint32_t> counts);

// Both owners retain only prepared arrays. Moved-from owners may be reassigned or destroyed.
class BigintCountRows {
  public:
    BigintCountRows(BigintCountRows&&) noexcept = default;
    BigintCountRows& operator=(BigintCountRows&&) noexcept = default;

    [[nodiscard]] static Result<BigintCountRows> prepare(ColumnVector<const std::int64_t> left,
                                                         ColumnVector<const std::int64_t> right);
    [[nodiscard]] Result<void> count(std::span<const platform::BigintCountThreshold> thresholds,
                                     std::span<std::uint32_t> counts) const;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::size_t storage_bytes() const noexcept;

  private:
    friend class IndexedBigintCounts;
    BigintCountRows() = default;

    // The first and second halves hold the left and right coordinates.
    std::vector<std::int64_t> values_;
};

class IndexedBigintCounts {
  public:
    IndexedBigintCounts(IndexedBigintCounts&&) noexcept = default;
    IndexedBigintCounts& operator=(IndexedBigintCounts&&) noexcept = default;

    [[nodiscard]] static Result<IndexedBigintCounts> prepare(const BigintCountRows& points);
    [[nodiscard]] Result<void> count(std::span<const platform::BigintCountThreshold> thresholds,
                                     std::span<std::uint32_t> counts) const;
    [[nodiscard]] std::size_t storage_bytes() const noexcept;

  private:
    IndexedBigintCounts() = default;

    std::vector<std::int64_t> sorted_left_;
    std::vector<std::int64_t> right_levels_;
};

} // namespace glifistore::benchmarks
