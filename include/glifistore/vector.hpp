// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/** @file
 *  @brief Borrowed column values, validity bitmaps and row selections.
 *  @ingroup api_primitives
 */

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace glifistore {

/** @brief Borrow a column and an optional validity bitmap.
 *  @tparam T Value type. Use a const-qualified type for a read-only column view.
 *  @ingroup api_primitives
 *
 *  Keep the values and bitmap alive throughout every access and synchronize conflicting accesses.
 *  Bitmap word `i / 64`, bit `i % 64`, describes value `i` with one for valid and zero for NULL.
 *  An empty bitmap treats every value as valid.
 */
template <typename T> struct ColumnVector {
    std::span<T> values;                     ///< Borrowed values in row order.
    std::span<const std::uint64_t> validity; ///< Borrowed validity words in bit order.

    /** @brief Inspect the validity of one value.
     *  @param index Zero-based value index.
     *  @return The validity bit, or `ErrorCode::invalid_argument` if the value index is out of range
     *  or its required bitmap word is missing. This check covers the requested index.
     */
    [[nodiscard]] Result<bool> valid(std::size_t index) const {
        if (index >= values.size()) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "column index out of range"});
        }
        if (validity.empty()) {
            return true;
        }
        if (index / 64 >= validity.size()) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "validity bitmap is too small"});
        }
        return (validity[index / 64] & (std::uint64_t{1} << (index % 64))) != 0;
    }
};

/** @brief Borrow row indices in selection order.
 *  @ingroup api_primitives
 *
 *  Keep the index storage alive throughout every use and synchronize conflicting access.
 *  Selection can contain duplicate indices.
 */
struct SelectionVector {
    std::span<const std::uint32_t> indices; ///< Borrowed zero-based row indices.

    /** @brief Check every selected row against the available row count.
     *  @param row_count Exclusive upper bound on the indices.
     *  @return Success when all indices are below @p row_count, or `ErrorCode::invalid_argument`
     *  at the first out-of-range index. An empty selection succeeds for any row count.
     */
    [[nodiscard]] Result<void> validate(std::size_t row_count) const {
        for (const auto index : indices) {
            if (index >= row_count) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "selection index out of range"});
            }
        }
        return {};
    }
};

} // namespace glifistore
