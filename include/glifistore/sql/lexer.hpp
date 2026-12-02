// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <string_view>
#include <vector>

namespace glifistore::sql {

enum class TokenKind { identifier, quoted_identifier, number, string, symbol, end };

struct Token {
    TokenKind kind;
    std::string_view text;
    std::size_t offset;
};

/// Token views borrow input; the caller retains it until parsing finishes.
[[nodiscard]] Result<std::vector<Token>> tokenize(std::string_view input);

} // namespace glifistore::sql
