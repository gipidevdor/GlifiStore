// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/sql/ast.hpp"

#include <string_view>

namespace glifistore::sql {

/// Parse one bounded SQL statement. The AST owns all strings and literal values.
[[nodiscard]] Result<Statement> parse(std::string_view input);

} // namespace glifistore::sql
