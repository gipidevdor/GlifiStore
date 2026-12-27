// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <string_view>

namespace glifistore::platform {

// Return the first matching byte's offset, or input.size() if it is absent.
[[nodiscard]] inline std::size_t find_sql_quote_scalar(std::string_view input, char delimiter) noexcept {
    for (std::size_t offset = 0; offset < input.size(); ++offset) {
        if (input[offset] == delimiter) {
            return offset;
        }
    }
    return input.size();
}

[[nodiscard]] std::size_t find_sql_quote(std::string_view input, char delimiter) noexcept;
[[nodiscard]] bool sql_quote_neon_compiled() noexcept;

} // namespace glifistore::platform
