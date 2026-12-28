// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/// @file
/// @brief Entry point for parsing one SQL statement.
/// @ingroup api_sql

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/sql/ast.hpp"

#include <cstddef>
#include <string_view>

namespace glifistore::sql {

/// @brief Parses one bounded SQL statement with an optional trailing semicolon.
/// @ingroup api_sql
/// @param input SQL text borrowed for the call.
/// @return A Statement owning the parsed syntax, or a lexical or parser error.
/// Reported source positions use zero-based byte offsets. An allocation failure
/// returns ErrorCode::limit with an empty diagnostic.
///
/// The parser decodes quoted text, folds unquoted identifiers to lowercase,
/// and numbers positional parameters in their order of appearance. Table and
/// column resolution, parameter binding, and execution-time validation occur
/// when the statement is executed.
[[nodiscard]] Result<Statement> parse(std::string_view input);

/// Parse with the same grammar and report the number of ordered markers only on complete success.
/// A rejection leaves the supplied counter intact. No binding, catalog access or statement evaluation occurs.
[[nodiscard]] Result<Statement> parse_with_arity(std::string_view input, std::size_t& markers);

} // namespace glifistore::sql
