// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace glifistore {

/// Non-owning vector view; its values and bitmap must outlive the view.
template <typename T> struct ColumnVector {
    std::span<T> values;
    std::span<const std::uint64_t> validity;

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

struct SelectionVector {
    std::span<const std::uint32_t> indices;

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
