// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/// @file
/// @brief SQL diagnostic codes for unambiguous native categories.

#pragma once

#include "glifistore/error.hpp"

#include <optional>
#include <string_view>

namespace glifistore::sql {

/// Return a static five-character SQLSTATE when the SQL category determines one.
/// An unclassified error retains its native code and transaction outcome.
[[nodiscard]] constexpr std::optional<std::string_view> sqlstate(ErrorCode code) noexcept {
    if (code == ErrorCode::syntax) {
        return "42601";
    }
    if (code == ErrorCode::unsupported) {
        return "0A000";
    }
    return std::nullopt;
}

} // namespace glifistore::sql
