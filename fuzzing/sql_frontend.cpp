// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/sql/lexer.hpp"
#include "glifistore/sql/parser.hpp"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace {

constexpr std::size_t kMaximumInputBytes = 4096;

/// Throws when the lexer or parser violates a checked fuzz invariant.
void require(bool condition) {
    if (!condition) {
        throw std::logic_error("SQL frontend fuzz invariant violated");
    }
}

} // namespace

// Compiler-provided libFuzzer entry point; this is a C++23 verification executable,
// not a database binding. The campaign runner must also bound runs, time and RSS.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    if (size > kMaximumInputBytes) {
        return 0;
    }
    const auto input = std::string_view(reinterpret_cast<const char*>(data), size);
    const auto first = glifistore::sql::parse(input);
    const auto second = glifistore::sql::parse(input);
    require(first.has_value() == second.has_value());
    if (!first) {
        require(first.error().code == second.error().code && first.error().offset == second.error().offset &&
                first.error().message == second.error().message && first.error().offset <= size);
    } else {
        require(first->index() == second->index());
    }
    const auto tokens = glifistore::sql::tokenize(input);
    if (!tokens) {
        require(!first && tokens.error().offset <= size);
        return 0;
    }
    require(!tokens->empty());
    std::size_t previous_end = 0;
    for (const auto& token : *tokens) {
        require(token.offset >= previous_end && token.offset <= size &&
                token.text.size() <= size - token.offset);
        require(token.text == input.substr(token.offset, token.text.size()));
        if (token.kind != glifistore::sql::TokenKind::end) {
            require(token.text.data() == input.data() + token.offset);
        }
        previous_end = token.offset + token.text.size();
    }
    require(tokens->back().kind == glifistore::sql::TokenKind::end && tokens->back().offset == size &&
            tokens->back().text.empty());
    return 0;
}
