// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace glifistore::storage::detail {

inline constexpr std::size_t kBigintColumnBlockRows = 256;
inline constexpr std::size_t kBigintColumnBlockBytes =
    16 + kBigintColumnBlockRows / 8 + kBigintColumnBlockRows * sizeof(std::int64_t);

using BigintBlockSelection = std::array<std::uint64_t, kBigintColumnBlockRows / 64>;

/// The input is borrowed during encoding. NULL lanes can contain arbitrary values.
[[nodiscard]] Result<std::vector<std::byte>>
encode_bigint_column_block(ColumnVector<const std::int64_t> input, bool nullable = true);

/// A checked view borrows a complete block. Its owner must stay live and immutable.
class BigintColumnBlockView {
  public:
    /// Validate the complete block before returning a view that borrows its bytes.
    [[nodiscard]] static Result<BigintColumnBlockView> open(std::span<const std::byte> bytes);

    [[nodiscard]] std::size_t size() const noexcept;

    /// A canonical validity bitmap exists only if at least one lane is NULL.
    [[nodiscard]] bool has_nulls() const noexcept {
        return !validity_.empty();
    }

    /// Return an empty value for NULL and an error for an ordinal outside the checked block.
    [[nodiscard]] Result<std::optional<std::int64_t>> value_at(std::size_t row) const;

    /// Reconstruct the complete checked nonnullable block into exactly sized native scratch.
    [[nodiscard]] Result<void> copy_dense_values(std::span<std::int64_t> output) const noexcept;

    /// Select non-NULL rows in the closed interval. Reversed bounds give no matches.
    [[nodiscard]] BigintBlockSelection select_inclusive(std::int64_t lower,
                                                        std::int64_t upper) const noexcept;

  private:
    BigintColumnBlockView(std::span<const std::byte> validity, std::span<const std::byte> deltas,
                          std::size_t rows, unsigned width, std::uint64_t base,
                          std::uint64_t greatest_delta) noexcept;

    std::span<const std::byte> validity_;
    std::span<const std::byte> deltas_;
    std::size_t rows_;
    unsigned width_;
    std::uint64_t base_;
    std::uint64_t greatest_delta_;
};

} // namespace glifistore::storage::detail
