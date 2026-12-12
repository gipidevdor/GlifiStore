// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <bitset>
#include <cstddef>
#include <span>

namespace glifistore::detail {

/// Check the declared members of one ordered primary key against their schema.
template <std::size_t MaxColumns> class CompositeKeyMembers {
  public:
    explicit CompositeKeyMembers(std::span<const Column> schema) noexcept : schema_(schema) {}

    [[nodiscard]] static bool valid_count(std::size_t schema_width, std::size_t key_width) noexcept {
        return key_width >= 2 && key_width <= schema_width && schema_width <= MaxColumns;
    }

    /// Admit one nonnullable member before it is used as a column ordinal.
    [[nodiscard]] bool add(std::size_t column) noexcept {
        if (column >= schema_.size() || column >= MaxColumns || schema_[column].nullable || seen_[column]) {
            return false;
        }
        seen_[column] = true;
        return true;
    }

  private:
    std::span<const Column> schema_;
    std::bitset<MaxColumns> seen_;
};

} // namespace glifistore::detail
