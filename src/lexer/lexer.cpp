#include "glifistore/sql/lexer.hpp"

#include <cctype>
#include <string>

namespace glifistore::sql {
namespace {
constexpr std::size_t kMaxSqlBytes = 1024 * 1024;
constexpr std::size_t kMaxTokens = 65536;

bool identifier_start(char value) {
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || value == '_';
}

bool digit(char value) {
    return value >= '0' && value <= '9';
}
} // namespace

[[nodiscard]] Result<std::vector<Token>> tokenize(std::string_view input) {
    if (input.size() > kMaxSqlBytes) {
        return std::unexpected(Error{ErrorCode::limit, "SQL exceeds 1 MiB limit"});
    }
    std::vector<Token> tokens;
    std::size_t cursor = 0;
    while (cursor < input.size()) {
        if (tokens.size() >= kMaxTokens) {
            return std::unexpected(Error{ErrorCode::limit, "SQL exceeds token limit", cursor});
        }
        const char value = input[cursor];
        if (std::isspace(static_cast<unsigned char>(value)) != 0) {
            ++cursor;
            continue;
        }
        if (input.substr(cursor, 2) == "--") {
            const auto newline = input.find('\n', cursor + 2);
            cursor = newline == std::string_view::npos ? input.size() : newline + 1;
            continue;
        }
        if (input.substr(cursor, 2) == "/*") {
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
            tokens.push_back({TokenKind::identifier, input.substr(start, cursor - start), start});
        } else if (value == '\'' || value == '"') {
            ++cursor;
            bool closed = false;
            while (cursor < input.size()) {
                if (input[cursor++] == value) {
                    if (cursor < input.size() && input[cursor] == value) {
                        ++cursor;
                    } else {
                        closed = true;
                        break;
                    }
                }
            }
            if (!closed) {
                return std::unexpected(Error{ErrorCode::syntax, "unterminated quoted SQL token", start});
            }
            tokens.push_back({value == '\'' ? TokenKind::string : TokenKind::quoted_identifier,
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
            tokens.push_back({TokenKind::number, input.substr(start, cursor - start), start});
        } else {
            const auto pair = input.substr(cursor, 2);
            if (pair == "<=" || pair == ">=" || pair == "<>" || pair == "!=") {
                cursor += 2;
            } else if (std::string_view("(),;?+-*/=<>.").find(value) != std::string_view::npos) {
                ++cursor;
            } else {
                return std::unexpected(Error{ErrorCode::syntax, "invalid SQL character", cursor});
            }
            tokens.push_back({TokenKind::symbol, input.substr(start, cursor - start), start});
        }
    }
    tokens.push_back({TokenKind::end, {}, input.size()});
    return tokens;
}

} // namespace glifistore::sql
