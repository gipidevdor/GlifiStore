#pragma once

#include "glifistore/sql/lexer.hpp"

namespace glifistore::sql::detail {

// Private reference entry point for a matched tokenizer comparison.
[[nodiscard]] Result<std::vector<Token>> tokenize_scalar_quotes(std::string_view input);

} // namespace glifistore::sql::detail
