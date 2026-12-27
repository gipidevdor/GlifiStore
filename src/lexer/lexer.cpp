// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "lexer/sql_quote_scan.hpp"
#include "lexer/sql_space_scan.hpp"
#include "lexer/tokenize.hpp"

#include <algorithm>
#include <cctype>
#include <new>
#include <string>

namespace glifistore::sql {
namespace {
constexpr std::size_t kMaxSqlBytes = 1024 * 1024;
constexpr std::size_t kMaxTokens = 65536;
constexpr std::size_t kShortTokenCapacity = 16;
constexpr std::size_t kLargeTokenPrefix = 1024;
constexpr std::size_t kLargeTokenGrowth = 8;

/// Admit ASCII letters and underscore consistently across locales.
bool identifier_start(char value) {
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || value == '_';
}

/// Use the same ASCII digit range for identifiers, fractions and exponents.
bool digit(char value) {
    return value >= '0' && value <= '9';
}

/// Prefer a complete two-byte operator and reject a lone exclamation mark.
std::size_t symbol_bytes(std::string_view input, std::size_t cursor) noexcept {
    const char first = input[cursor];
    switch (first) {
    case '<':
    case '>':
    case '!':
        if (input.size() - cursor > 1) {
            const char second = input[cursor + 1];
            if (second == '=' || (first == '<' && second == '>')) {
                return 2;
            }
        }
        return first == '!' ? 0 : 1;
    case '(':
    case ')':
    case ',':
    case '[':
    case ']':
    case ';':
    case '?':
    case '+':
    case '-':
    case '*':
    case '/':
    case '=':
    case '.':
        return 1;
    default:
        return 0;
    }
}

/// Advance one bounded cursor and retain borrowed spans with original byte offsets.
template <bool kAccelerateQuotes>
[[nodiscard]] Result<std::vector<Token>> tokenize_impl(std::string_view input) try {
    if (input.size() > kMaxSqlBytes) {
        return std::unexpected(Error{ErrorCode::limit, "SQL exceeds 1 MiB limit"});
    }
    std::vector<Token> tokens;
    const auto emit = [&](Token token) {
        const auto count = tokens.size();
        if (count >= kLargeTokenPrefix && count == tokens.capacity()) {
            // Each remaining source byte can start at most one token. Include the sentinel.
            tokens.reserve(std::min(
                {count + input.size() - token.offset + 1, count * kLargeTokenGrowth, kMaxTokens + 1}));
        }
        tokens.push_back(token);
    };
    std::size_t cursor = 0;
    while (cursor < input.size()) {
        if (tokens.size() >= kMaxTokens) {
            return std::unexpected(Error{ErrorCode::limit, "SQL exceeds token limit", cursor});
        }
        const char value = input[cursor];
        if (value == ' ' || std::isspace(static_cast<unsigned char>(value)) != 0) {
            ++cursor;
            if (input.size() - cursor >= platform::kSqlSpaceVectorBytes && input[cursor] == ' ') {
                cursor += platform::sql_ascii_space_prefix(input.substr(cursor));
            }
            continue;
        }
        if (value == '-' && input.size() - cursor > 1 && input[cursor + 1] == '-') {
            const auto newline = input.find('\n', cursor + 2);
            cursor = newline == std::string_view::npos ? input.size() : newline + 1;
            continue;
        }
        if (value == '/' && input.size() - cursor > 1 && input[cursor + 1] == '*') {
            const auto end = input.find("*/", cursor + 2);
            if (end == std::string_view::npos) {
                return std::unexpected(Error{ErrorCode::syntax, "unterminated SQL comment", cursor});
            }
            cursor = end + 2;
            continue;
        }
        const auto start = cursor;
        if (identifier_start(value)) {
            while (++cursor < input.size() && (identifier_start(input[cursor]) || digit(input[cursor]))) {
            }
            const auto suffix_bytes = input.size() - cursor;
            if (tokens.empty() && suffix_bytes >= 16 && suffix_bytes <= 128) {
                tokens.reserve(kShortTokenCapacity);
            }
            emit({TokenKind::identifier, input.substr(start, cursor - start), start});
        } else if (value == '\'' || value == '"') {
            ++cursor;
            bool closed = false;
            while (cursor < input.size()) {
                if constexpr (kAccelerateQuotes) {
                    constexpr std::size_t kScalarPrefixBytes = 4;
                    constexpr std::size_t kMinimumAcceleratedRemainder = kScalarPrefixBytes + 16;
                    const auto remaining = input.size() - cursor;
                    if (remaining >= kMinimumAcceleratedRemainder) {
                        // Keep close quotes and doubled delimiters on the scalar path.
                        const std::string_view prefix(input.data() + cursor, kScalarPrefixBytes);
                        const auto offset = platform::find_sql_quote_scalar(prefix, value);
                        cursor += offset;
                        if (offset == kScalarPrefixBytes) {
                            cursor += platform::find_sql_quote(input.substr(cursor), value);
                            if (cursor == input.size()) {
                                break;
                            }
                        }
                    } else if (input[cursor] != value) {
                        ++cursor;
                        continue;
                    }
                } else if (input[cursor] != value) {
                    ++cursor;
                    continue;
                }
                ++cursor;
                if (cursor < input.size() && input[cursor] == value) {
                    ++cursor;
                } else {
                    closed = true;
                    break;
                }
            }
            if (!closed) {
                return std::unexpected(Error{ErrorCode::syntax, "unterminated quoted SQL token", start});
            }
            emit({value == '\'' ? TokenKind::string : TokenKind::quoted_identifier,
                  input.substr(start, cursor - start), start});
        } else if (digit(value) || (value == '.' && cursor + 1 < input.size() && digit(input[cursor + 1]))) {
            while (cursor < input.size() && digit(input[cursor])) {
                ++cursor;
            }
            if (cursor < input.size() && input[cursor] == '.') {
                ++cursor;
                while (cursor < input.size() && digit(input[cursor])) {
                    ++cursor;
                }
            }
            if (cursor < input.size() && (input[cursor] == 'e' || input[cursor] == 'E')) {
                ++cursor;
                if (cursor < input.size() && (input[cursor] == '+' || input[cursor] == '-')) {
                    ++cursor;
                }
                const auto exponent_start = cursor;
                while (cursor < input.size() && digit(input[cursor])) {
                    ++cursor;
                }
                if (cursor == exponent_start) {
                    return std::unexpected(Error{ErrorCode::syntax, "missing numeric exponent", start});
                }
            }
            emit({TokenKind::number, input.substr(start, cursor - start), start});
        } else {
            const auto bytes = symbol_bytes(input, cursor);
            if (bytes == 0) {
                return std::unexpected(Error{ErrorCode::syntax, "invalid SQL character", cursor});
            }
            cursor += bytes;
            emit({TokenKind::symbol, input.substr(start, cursor - start), start});
        }
    }
    emit({TokenKind::end, {}, input.size()});
    return tokens;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}
} // namespace

/// Enable native quote search while sharing delimiter and offset rules.
[[nodiscard]] Result<std::vector<Token>> tokenize(std::string_view input) {
    return tokenize_impl<true>(input);
}

/// Exercise scalar quote search through the same token emitter and guards.
[[nodiscard]] Result<std::vector<Token>> detail::tokenize_scalar_quotes(std::string_view input) {
    return tokenize_impl<false>(input);
}

} // namespace glifistore::sql
