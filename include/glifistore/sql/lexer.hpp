// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/// @file
/// @brief SQL tokenization and borrowed source spans.
/// @ingroup api_sql

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <string_view>
#include <vector>

namespace glifistore::sql {

/// @brief Lexical token categories emitted by tokenize().
/// @ingroup api_sql
enum class TokenKind {
    identifier,        ///< Unquoted word, including keywords.
    quoted_identifier, ///< Double-quoted identifier.
    number,            ///< Numeric token before parser conversion.
    string,            ///< Single-quoted string.
    symbol,            ///< Punctuation, operator, or parameter marker.
    end                ///< End-of-input sentinel.
};

/// @brief One lexical token and its location in the original SQL input.
/// @ingroup api_sql
struct Token {
    TokenKind kind;        ///< Lexical category.
    std::string_view text; ///< Exact borrowed bytes, including quote delimiters and escapes.
    std::size_t offset;    ///< Zero-based byte offset. The end sentinel points one past the input.
};

/// @brief Splits SQL text into tokens, skipping whitespace and comments.
/// @ingroup api_sql
/// @param input SQL text of at most 1 MiB. Keep its storage alive and unchanged
/// for as long as any returned token view is used.
/// @return Owned vector of token records with borrowed text views. It ends with
/// one TokenKind::end record whose text is empty and whose offset is the input
/// size. Invalid lexical input returns ErrorCode::syntax. A size or token
/// budget violation returns ErrorCode::limit. An allocation failure returns
/// ErrorCode::limit with an empty diagnostic.
[[nodiscard]] Result<std::vector<Token>> tokenize(std::string_view input);

} // namespace glifistore::sql
