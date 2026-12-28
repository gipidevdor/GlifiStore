// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/concurrency/parallel_executor.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace {

template <typename T> using Result = std::expected<T, std::string>;
using glifistore::concurrency::ParallelExecutor;
constexpr std::size_t kMaximumFileBytes = 8 * 1024 * 1024;
constexpr std::size_t kMaximumFiles = 10000;
constexpr std::size_t kMaximumJobs = 4;

enum class TokenKind { source, include_operand };

struct Token {
    std::string_view text;
    std::size_t line;
    TokenKind kind = TokenKind::source;
};

struct Diagnostic {
    std::string path;
    std::size_t line;
    std::string code;
    std::string message;
};

struct Contract {
    std::string_view path;
    std::string_view function;
    std::size_t overloads;
};

// This is an explicit change guard, not an inference of which C++ operations can fail.
// Add/change an entry together with the public API's error contract and tests.
constexpr std::array kContracts{
    Contract{"include/glifistore/database.hpp", "parameter", 12},
    Contract{"include/glifistore/database.hpp", "parameters", 1},
    Contract{"include/glifistore/database.hpp", "open", 2},
    Contract{"include/glifistore/database.hpp", "begin_transaction", 1},
    Contract{"include/glifistore/database.hpp", "prepare", 2},
    Contract{"include/glifistore/database.hpp", "execute", 8},
    Contract{"include/glifistore/database.hpp", "execute_bound", 1},
    Contract{"include/glifistore/database.hpp", "query", 4},
    Contract{"include/glifistore/database.hpp", "query_with_admission", 2},
    Contract{"include/glifistore/database.hpp", "explain", 2},
    Contract{"include/glifistore/database.hpp", "query_pages", 4},
    Contract{"include/glifistore/database.hpp", "execute_pages", 4},
    Contract{"include/glifistore/database.hpp", "checkpoint_if_needed", 1},
    Contract{"include/glifistore/database.hpp", "try_checkpoint_if_needed", 1},
    Contract{"include/glifistore/database.hpp", "commit", 1},
    Contract{"include/glifistore/database.hpp", "consolidate", 1},
    Contract{"include/glifistore/scalars.hpp", "parse", 6},
    Contract{"include/glifistore/scalars.hpp", "from_parts", 1},
    Contract{"include/glifistore/scalars.hpp", "from_days", 1},
    Contract{"include/glifistore/scalars.hpp", "from_microseconds", 1},
    Contract{"include/glifistore/scalars.hpp", "from_coordinate", 5},
    Contract{"include/glifistore/core/codec.hpp", "checked_add", 1},
    Contract{"include/glifistore/core/codec.hpp", "checked_multiply", 1},
    Contract{"include/glifistore/core/codec.hpp", "read_le", 1},
    Contract{"include/glifistore/core/codec.hpp", "write_le", 1},
    Contract{"include/glifistore/core/codec.hpp", "crc32c_zeroed", 1},
    Contract{"include/glifistore/sql/lexer.hpp", "tokenize", 1},
    Contract{"include/glifistore/sql/parser.hpp", "parse", 1},
    Contract{"src/storage/paged/file.hpp", "open_or_create", 1},
    Contract{"src/storage/paged/file.hpp", "read_page", 1},
    Contract{"src/storage/paged/file.hpp", "commit", 1},
    Contract{"include/glifistore/vector.hpp", "valid", 1},
    Contract{"include/glifistore/vector.hpp", "validate", 1},
    Contract{"include/glifistore/types.hpp", "get", 1},
    Contract{"include/glifistore/concurrency/immutable_publication.hpp", "prepare", 1},
    Contract{"include/glifistore/concurrency/immutable_publication.hpp", "snapshot", 1},
    Contract{"include/glifistore/concurrency/parallel_executor.hpp", "create", 1},
    Contract{"include/glifistore/concurrency/parallel_executor.hpp", "parallel_for", 2},
};

/// Recognizes the ASCII letter or underscore that starts a policy identifier.
bool identifier_start(char character) {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           character == '_';
}

/// Extends ASCII identifiers with decimal digits.
bool identifier_part(char character) {
    return identifier_start(character) || (character >= '0' && character <= '9');
}

/// Recognizes whitespace consumed by the scoped source tokenizer.
bool space(char character) {
    return character == ' ' || character == '\t' || character == '\r' || character == '\n' ||
           character == '\f' || character == '\v';
}

/// Checks a literal source prefix at the supplied cursor.
bool starts(std::string_view source, std::size_t offset, std::string_view text) {
    return source.substr(offset).starts_with(text);
}

/// Skips trailing horizontal whitespace to detect a continued physical line.
bool continued_line(std::string_view source, std::size_t begin, std::size_t end) {
    // Treat CRLF and trailing horizontal whitespace consistently, without depending
    // on the host's text-mode newline conversion or preprocessor extensions.
    while (end > begin && space(source[end - 1]) && source[end - 1] != '\n') {
        --end;
    }
    return end > begin && source[end - 1] == '\\';
}

/// Tokenizes only the source forms used by this policy. It is not a C++ parser or preprocessor.
/// Comments and complete ordinary/raw literals are opaque. Include operands are retained as opaque tokens.
[[nodiscard]] Result<std::vector<Token>> tokenize(std::string_view source) {
    for (std::size_t index = 0; index < source.size(); ++index) {
        if (source[index] == '\r' && (index + 1 == source.size() || source[index + 1] != '\n')) {
            return std::unexpected("source line endings must be LF or CRLF; lone CR is unsupported");
        }
    }
    std::vector<Token> tokens;
    std::size_t offset = 0;
    std::size_t line = 1;
    bool line_start = true;
    auto skip_to = [&](std::size_t end) {
        for (; offset < end; ++offset) {
            if (source[offset] == '\n') {
                ++line;
                line_start = true;
            }
        }
    };
    auto failure = [&](std::string_view reason) {
        return std::unexpected(std::string(reason) + " at line " + std::to_string(line));
    };
    while (offset < source.size()) {
        if (space(source[offset])) {
            skip_to(offset + 1);
            continue;
        }
        if (line_start && source[offset] == '#') {
            const auto newline = source.find('\n', offset + 1);
            const auto finish = newline == std::string_view::npos ? source.size() : newline;
            auto skip_directive_space = [&](std::size_t& position) {
                while (position < finish) {
                    if (space(source[position])) {
                        ++position;
                    } else if (starts(source, position, "/*")) {
                        const auto closing = source.find("*/", position + 2);
                        if (closing == std::string_view::npos || closing + 2 > finish) {
                            return false;
                        }
                        position = closing + 2;
                    } else if (starts(source, position, "//")) {
                        position = finish;
                    } else {
                        break;
                    }
                }
                return true;
            };
            std::size_t directive = offset + 1;
            if (!skip_directive_space(directive)) {
                return failure("multiline comments inside preprocessing directives are unsupported");
            }
            std::size_t end = directive;
            while (end < finish && identifier_part(source[end])) {
                ++end;
            }
            const auto name = source.substr(directive, end - directive);
            if (name == "include" || name == "include_next" || name == "import") {
                if (continued_line(source, offset, finish)) {
                    return failure("continued include directives are forbidden by source policy");
                }
                if (!skip_directive_space(end) || end == finish) {
                    return failure("missing or unsupported include operand");
                }
                const auto operand_start = end;
                if (source[end] == '<' || source[end] == '"') {
                    const char closing_character = source[end] == '<' ? '>' : '"';
                    const auto closing = source.find(closing_character, end + 1);
                    if (closing == std::string_view::npos || closing >= finish || closing == end + 1) {
                        return failure("unterminated or empty literal include operand");
                    }
                    end = closing + 1;
                    tokens.push_back({source.substr(operand_start, end - operand_start), line,
                                      TokenKind::include_operand});
                    if (!skip_directive_space(end) || end != finish) {
                        return failure("unsupported tokens after literal include operand");
                    }
                } else {
                    tokens.push_back({source.substr(operand_start, finish - operand_start), line,
                                      TokenKind::include_operand});
                }
                skip_to(finish);
                continue;
            }
        }
        if (starts(source, offset, "//")) {
            const auto newline = source.find('\n', offset + 2);
            const auto finish = newline == std::string_view::npos ? source.size() : newline;
            if (continued_line(source, offset, finish)) {
                return failure("continued line comments are forbidden by source policy");
            }
            skip_to(finish);
            continue;
        }
        if (starts(source, offset, "/*")) {
            const auto end = source.find("*/", offset + 2);
            if (end == std::string_view::npos) {
                return failure("unterminated block comment");
            }
            skip_to(end + 2);
            continue;
        }
        line_start = false;
        constexpr std::array raw_prefixes{std::string_view{"u8R\""}, std::string_view{"uR\""},
                                          std::string_view{"UR\""}, std::string_view{"LR\""},
                                          std::string_view{"R\""}};
        bool literal = false;
        for (const auto prefix : raw_prefixes) {
            if (!starts(source, offset, prefix)) {
                continue;
            }
            const auto delimiter_start = offset + prefix.size();
            const auto opening = source.find('(', delimiter_start);
            if (opening == std::string_view::npos || opening - delimiter_start > 16) {
                return failure("invalid raw string delimiter");
            }
            const auto delimiter = source.substr(delimiter_start, opening - delimiter_start);
            for (const auto character : delimiter) {
                if (space(character) || character == ')' || character == '\\') {
                    return failure("invalid raw string delimiter");
                }
            }
            const auto closing = ")" + std::string(delimiter) + "\"";
            const auto end = source.find(closing, opening + 1);
            if (end == std::string_view::npos) {
                return failure("unterminated raw string literal");
            }
            skip_to(end + closing.size());
            literal = true;
            break;
        }
        if (literal) {
            continue;
        }
        constexpr std::array quoted_prefixes{std::string_view{"u8\""}, std::string_view{"u\""},
                                             std::string_view{"U\""},  std::string_view{"L\""},
                                             std::string_view{"\""},   std::string_view{"u8'"},
                                             std::string_view{"u'"},   std::string_view{"U'"},
                                             std::string_view{"L'"},   std::string_view{"'"}};
        for (const auto prefix : quoted_prefixes) {
            if (!starts(source, offset, prefix)) {
                continue;
            }
            const auto quote = prefix.back();
            std::size_t end = offset + prefix.size();
            bool closed = false;
            while (end < source.size()) {
                if (source[end] == '\\') {
                    if (source.size() - end < 2) {
                        return failure("unterminated quoted literal escape");
                    }
                    end += 2;
                } else if (source[end] == quote) {
                    ++end;
                    closed = true;
                    break;
                } else if (source[end] == '\n' || source[end] == '\r') {
                    return failure("newline in ordinary quoted literal");
                } else {
                    ++end;
                }
            }
            if (!closed) {
                return failure("unterminated quoted literal");
            }
            skip_to(end);
            literal = true;
            break;
        }
        if (literal) {
            continue;
        }
        if (source[offset] == '\\') {
            return failure("source escapes or line splices outside literals are forbidden by source policy");
        }
        const auto begin = offset;
        if (identifier_start(source[offset])) {
            do {
                ++offset;
            } while (offset < source.size() && identifier_part(source[offset]));
        } else if (source[offset] >= '0' && source[offset] <= '9') {
            do {
                ++offset;
            } while (offset < source.size() &&
                     (identifier_part(source[offset]) || source[offset] == '.' || source[offset] == '\''));
        } else if (starts(source, offset, "::") || starts(source, offset, "[[") ||
                   starts(source, offset, "]]") || starts(source, offset, "->")) {
            offset += 2;
        } else {
            ++offset;
        }
        tokens.push_back({source.substr(begin, offset - begin), line});
    }
    return tokens;
}

/// Recognizes Result or expected followed by the template argument delimiter.
std::optional<std::size_t> expected_type_start(std::span<const Token> tokens, std::size_t index) {
    if (tokens[index].kind != TokenKind::source || index + 1 >= tokens.size() ||
        tokens[index + 1].text != "<") {
        return std::nullopt;
    }
    if (tokens[index].text == "Result") {
        return index;
    }
    if (tokens[index].text == "expected" && index >= 2 && tokens[index - 1].text == "::" &&
        tokens[index - 2].text == "std") {
        return index - 2;
    }
    return std::nullopt;
}

struct AngleMatch {
    std::uint32_t previous_or_close;
    std::uint32_t depth;
};

/// Pairs nested angle tokens to bound each candidate result type.
std::vector<AngleMatch> match_result_angles(std::span<const Token> tokens) {
    constexpr auto kNoPendingMatch = std::numeric_limits<std::uint32_t>::max();
    static_assert(kMaximumFileBytes < kNoPendingMatch);
    // Every token occupies at least one byte of the admitted source file.
    assert(tokens.size() <= kMaximumFileBytes);
    std::uint32_t depth = 0;
    auto pending = kNoPendingMatch;
    std::vector<AngleMatch> matches;
    for (std::size_t index = 0; index < tokens.size(); ++index) {
        const auto text = tokens[index].text;
        if (text == "<") {
            ++depth;
            if (index != 0 && expected_type_start(tokens, index - 1)) {
                const auto next = static_cast<std::uint32_t>(matches.size());
                matches.push_back({pending, depth});
                pending = next;
            }
        } else if (text == ">" && depth != 0) {
            if (pending != kNoPendingMatch && matches[pending].depth == depth) {
                auto& match = matches[pending];
                pending = match.previous_or_close;
                match = {static_cast<std::uint32_t>(index), 0};
            }
            --depth;
        }
    }
    return matches;
}

struct DeclarationAttributes {
    bool open = false;
    bool pending_nodiscard = false;
    bool nodiscard = false;

    /// Tracks declaration-prefix tokens used to find the required attribute.
    void observe(std::span<const Token> tokens, std::size_t index) noexcept {
        const auto& token = tokens[index];
        const auto text = token.text;
        if (token.kind == TokenKind::source && (text == ";" || text == "{" || text == "}")) {
            *this = {};
        } else if (text == "[[") {
            open = true;
        } else if (text == "]]") {
            nodiscard |= pending_nodiscard;
            open = false;
            pending_nodiscard = false;
        } else if (open && text == "nodiscard" && index != 0 &&
                   (tokens[index - 1].text == "[[" || tokens[index - 1].text == ",")) {
            pending_nodiscard = true;
        }
    }
};

/// Associates checked return types with function names and verifies their attributes.
std::map<std::string_view, std::size_t> expected_functions(std::string_view path,
                                                           std::span<const Token> tokens,
                                                           std::vector<Diagnostic>& diagnostics) {
    const auto angles = match_result_angles(tokens);
    auto candidate = angles.begin();
    DeclarationAttributes attributes;
    std::map<std::string_view, std::size_t> functions;
    for (std::size_t index = 0; index < tokens.size(); ++index) {
        attributes.observe(tokens, index);
        const auto type_start = expected_type_start(tokens, index);
        if (!type_start) {
            continue;
        }
        const auto match = *candidate++;
        if (match.depth != 0) {
            diagnostics.push_back({std::string(path), tokens[index].line, "expected-shape",
                                   "unbalanced explicit Result/std::expected type"});
            continue;
        }
        const auto closing = static_cast<std::size_t>(match.previous_or_close);
        if (*type_start > 0 && tokens[*type_start - 1].text == "->") {
            diagnostics.push_back(
                {std::string(path), tokens[index].line, "expected-shape",
                 "fallible functions must declare a leading Result/std::expected return type"});
            continue;
        }
        if (closing + 2 >= tokens.size() || tokens[closing + 1].text.empty() ||
            !identifier_start(tokens[closing + 1].text.front()) || tokens[closing + 2].text != "(") {
            continue; // Includes aliases, members and parameter types, which are not function returns.
        }
        const auto function = tokens[closing + 1].text;
        ++functions[function];
        if (!attributes.nodiscard) {
            diagnostics.push_back({std::string(path), tokens[index].line, "expected-nodiscard",
                                   std::string(function) + " must explicitly declare [[nodiscard]]"});
        }
    }
    return functions;
}

/// Finds banned source tokens while respecting the policy's scoped exceptions.
void inspect_banned(std::string_view path, std::span<const Token> tokens,
                    std::vector<Diagnostic>& diagnostics) {
    constexpr std::array symbols{
        std::string_view{"malloc"}, std::string_view{"calloc"},        std::string_view{"realloc"},
        std::string_view{"free"},   std::string_view{"aligned_alloc"}, std::string_view{"exit"},
        std::string_view{"abort"},  std::string_view{"quick_exit"},    std::string_view{"_Exit"}};
    const bool worker_module =
        path.starts_with("src/concurrency/") || path.starts_with("include/glifistore/concurrency/");
    const bool allocation_fixture = path == "tests/allocation_failure.hpp";
    for (std::size_t index = 0; index < tokens.size(); ++index) {
        if (tokens[index].kind != TokenKind::source) {
            continue;
        }
        const auto text = tokens[index].text;
        const bool deleted_member = text == "delete" && index > 0 && index + 1 < tokens.size() &&
                                    tokens[index - 1].text == "=" && tokens[index + 1].text == ";";
        if (text == "new" || (text == "delete" && !deleted_member)) {
            const bool replacement_operator =
                allocation_fixture && index >= 2 && tokens[index - 1].text == "operator" &&
                ((text == "new" && index >= 3 && tokens[index - 2].text == "*" &&
                  tokens[index - 3].text == "void") ||
                 (text == "delete" && tokens[index - 2].text == "void"));
            if (replacement_operator) {
                continue;
            }
            diagnostics.push_back(
                {std::string(path), tokens[index].line, "raw-allocation",
                 "raw new/delete expressions are forbidden; use RAII factories/construct_at"});
        }
        if (std::ranges::find(symbols, text) != symbols.end()) {
            const bool fixture_primitive = allocation_fixture && (text == "malloc" || text == "free");
            if (fixture_primitive && index >= 2 && index + 1 < tokens.size() &&
                tokens[index - 2].text == "std" && tokens[index - 1].text == "::" &&
                tokens[index + 1].text == "(") {
                continue;
            }
            diagnostics.push_back({std::string(path), tokens[index].line, "forbidden-symbol",
                                   std::string(text) + " is reserved by the owned source policy"});
        }
        if (worker_module && text == "detach" && index > 0 && index + 1 < tokens.size() &&
            tokens[index - 1].kind == TokenKind::source && tokens[index + 1].kind == TokenKind::source &&
            (tokens[index - 1].text == "." || tokens[index - 1].text == "->") &&
            tokens[index + 1].text == "(") {
            diagnostics.push_back({std::string(path), tokens[index].line, "cpp-core-cp26",
                                   "retain and join the worker in its owning scope"});
        }
    }
}

/// Canonicalizes include paths before matching platform policy rules.
std::string normalized_path(std::string_view path, bool fold_case = false) {
    std::string spelling(path);
    for (auto& character : spelling) {
        if (character == '\\') {
            character = '/';
        } else if (fold_case && character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character - 'A' + 'a');
        }
    }
    std::vector<std::string_view> components;
    std::size_t cursor = 0;
    while (cursor < spelling.size()) {
        const auto separator = spelling.find('/', cursor);
        const auto end = separator == std::string::npos ? spelling.size() : separator;
        const auto component = std::string_view(spelling).substr(cursor, end - cursor);
        if (!component.empty() && component != ".") {
            if (component == ".." && !components.empty() && components.back() != "..") {
                components.pop_back();
            } else {
                components.push_back(component);
            }
        }
        if (separator == std::string::npos) {
            break;
        }
        cursor = separator + 1;
    }
    std::string normalized;
    normalized.reserve(spelling.size());
    if (spelling.starts_with('/')) {
        normalized += '/';
    }
    for (const auto component : components) {
        if (!normalized.empty() && normalized.back() != '/') {
            normalized += '/';
        }
        normalized += component;
    }
    return normalized;
}

/// Recognizes native headers under the platform isolation rule.
bool native_header(std::string_view header) {
    constexpr std::array names{std::string_view{"windows.h"},
                               std::string_view{"winsock.h"},
                               std::string_view{"winsock2.h"},
                               std::string_view{"ws2tcpip.h"},
                               std::string_view{"winnt.h"},
                               std::string_view{"winbase.h"},
                               std::string_view{"fileapi.h"},
                               std::string_view{"handleapi.h"},
                               std::string_view{"memoryapi.h"},
                               std::string_view{"synchapi.h"},
                               std::string_view{"processthreadsapi.h"},
                               std::string_view{"unistd.h"},
                               std::string_view{"fcntl.h"},
                               std::string_view{"pthread.h"},
                               std::string_view{"dlfcn.h"},
                               std::string_view{"dirent.h"},
                               std::string_view{"syscall.h"},
                               std::string_view{"io.h"},
                               std::string_view{"process.h"},
                               std::string_view{"targetconditionals.h"},
                               std::string_view{"availability.h"},
                               std::string_view{"availabilitymacros.h"},
                               std::string_view{"osbyteorder.h"},
                               std::string_view{"arm_neon.h"},
                               std::string_view{"arm_acle.h"},
                               std::string_view{"arm_sve.h"},
                               std::string_view{"riscv_vector.h"},
                               std::string_view{"cpuid.h"},
                               std::string_view{"intrin.h"}};
    const auto slash = header.find_last_of('/');
    const auto name = slash == std::string_view::npos ? header : header.substr(slash + 1);
    if (std::ranges::find(names, name) != names.end() || name.ends_with("intrin.h")) {
        return true;
    }
    if (slash == std::string_view::npos) {
        return false;
    }
    constexpr std::array prefixes{std::string_view{"sys/"},        std::string_view{"mach/"},
                                  std::string_view{"mach-o/"},     std::string_view{"linux/"},
                                  std::string_view{"asm/"},        std::string_view{"asm-generic/"},
                                  std::string_view{"dispatch/"},   std::string_view{"libkern/"},
                                  std::string_view{"os/"},         std::string_view{"corefoundation/"},
                                  std::string_view{"foundation/"}, std::string_view{"security/"},
                                  std::string_view{"metal/"}};
    auto directories = header.substr(0, slash + 1);
    while (!directories.empty()) {
        // Every remaining directory suffix ends in a slash.
        const auto width = directories.find('/') + 1;
        if (std::ranges::find(prefixes, directories.substr(0, width)) != prefixes.end()) {
            return true;
        }
        directories.remove_prefix(width);
    }
    return false;
}

/// Recognizes native macros reserved for the platform layer.
bool native_macro(std::string_view token) {
    constexpr std::array names{std::string_view{"_WIN32"},
                               std::string_view{"_WIN64"},
                               std::string_view{"_WIN32_WINNT"},
                               std::string_view{"WINVER"},
                               std::string_view{"NOMINMAX"},
                               std::string_view{"NTDDI_VERSION"},
                               std::string_view{"__APPLE__"},
                               std::string_view{"__MACH__"},
                               std::string_view{"__linux__"},
                               std::string_view{"__linux"},
                               std::string_view{"__unix__"},
                               std::string_view{"__unix"},
                               std::string_view{"_M_ARM"},
                               std::string_view{"_M_ARM64"},
                               std::string_view{"_M_ARM64EC"},
                               std::string_view{"_M_X64"},
                               std::string_view{"_M_AMD64"},
                               std::string_view{"_M_IX86"},
                               std::string_view{"__arm__"},
                               std::string_view{"__aarch64__"},
                               std::string_view{"__arm64__"},
                               std::string_view{"__x86_64__"},
                               std::string_view{"__amd64__"},
                               std::string_view{"__i386__"},
                               std::string_view{"__riscv"},
                               std::string_view{"__riscv_xlen"},
                               std::string_view{"__ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__"}};
    constexpr std::array prefixes{std::string_view{"TARGET_OS_"}, std::string_view{"TARGET_CPU_"},
                                  std::string_view{"TARGET_RT_"}, std::string_view{"__ARM_"},
                                  std::string_view{"__AVX"},      std::string_view{"__SSE"},
                                  std::string_view{"__MMX"}};
    if (std::ranges::find(names, token) != names.end()) {
        return true;
    }
    return std::ranges::any_of(prefixes, [token](auto prefix) { return token.starts_with(prefix); });
}

/// Recognizes native functions and types reserved for the platform layer.
bool native_api(std::string_view token) {
    constexpr std::array names{std::string_view{"pread"},
                               std::string_view{"pwrite"},
                               std::string_view{"fsync"},
                               std::string_view{"fdatasync"},
                               std::string_view{"flock"},
                               std::string_view{"fstat"},
                               std::string_view{"ftruncate"},
                               std::string_view{"fcntl"},
                               std::string_view{"mmap"},
                               std::string_view{"munmap"},
                               std::string_view{"msync"},
                               std::string_view{"madvise"},
                               std::string_view{"posix_fadvise"},
                               std::string_view{"posix_memalign"},
                               std::string_view{"sysconf"},
                               std::string_view{"clock_gettime"},
                               std::string_view{"gettimeofday"},
                               std::string_view{"dlopen"},
                               std::string_view{"dlsym"},
                               std::string_view{"dlclose"},
                               std::string_view{"CreateFileA"},
                               std::string_view{"CreateFileW"},
                               std::string_view{"CreateFile2"},
                               std::string_view{"ReadFile"},
                               std::string_view{"WriteFile"},
                               std::string_view{"GetFileSizeEx"},
                               std::string_view{"GetLastError"},
                               std::string_view{"CloseHandle"},
                               std::string_view{"SetFilePointerEx"},
                               std::string_view{"SetEndOfFile"},
                               std::string_view{"FlushFileBuffers"},
                               std::string_view{"LockFileEx"},
                               std::string_view{"UnlockFileEx"},
                               std::string_view{"CreateFileMappingA"},
                               std::string_view{"CreateFileMappingW"},
                               std::string_view{"MapViewOfFile"},
                               std::string_view{"UnmapViewOfFile"},
                               std::string_view{"VirtualAlloc"},
                               std::string_view{"VirtualFree"},
                               std::string_view{"GetSystemInfo"},
                               std::string_view{"GetNativeSystemInfo"},
                               std::string_view{"GetCurrentThreadId"},
                               std::string_view{"QueryPerformanceCounter"},
                               std::string_view{"QueryPerformanceFrequency"},
                               std::string_view{"GetTickCount64"},
                               std::string_view{"GetProcAddress"},
                               std::string_view{"LoadLibraryA"},
                               std::string_view{"LoadLibraryW"},
                               std::string_view{"FreeLibrary"},
                               std::string_view{"IsProcessorFeaturePresent"},
                               std::string_view{"__builtin_cpu_supports"},
                               std::string_view{"__builtin_cpu_init"},
                               std::string_view{"__crc32cb"},
                               std::string_view{"__crc32ch"},
                               std::string_view{"__crc32cw"},
                               std::string_view{"__crc32cd"},
                               std::string_view{"MTLCreateSystemDefaultDevice"},
                               std::string_view{"vld1q_u8"},
                               std::string_view{"vst1q_u8"},
                               std::string_view{"vaddq_u32"},
                               std::string_view{"vceqq_u8"}};
    constexpr std::array prefixes{std::string_view{"pthread_"}, std::string_view{"_mm_"},
                                  std::string_view{"_mm256_"}, std::string_view{"_mm512_"}};
    if (std::ranges::find(names, token) != names.end()) {
        return true;
    }
    return std::ranges::any_of(prefixes, [token](auto prefix) { return token.starts_with(prefix); });
}

/// Checks include operands and native tokens against module boundaries.
void inspect_platform(std::string_view path, std::span<const Token> tokens,
                      std::vector<Diagnostic>& diagnostics) {
    const auto source_path = normalized_path(path);
    const bool portable_core = source_path.starts_with("include/") || source_path.starts_with("src/");
    if (!portable_core || source_path.starts_with("src/platform/")) {
        return;
    }
    if (source_path.ends_with(".mm")) {
        diagnostics.push_back({std::string(path), 1, "platform-native-source",
                               "Objective-C++ production sources must remain inside src/platform"});
    }
    for (const auto& token : tokens) {
        if (token.kind == TokenKind::include_operand) {
            const auto text = token.text;
            const bool literal = text.size() >= 3 && ((text.front() == '<' && text.back() == '>') ||
                                                      (text.front() == '"' && text.back() == '"'));
            if (!literal) {
                diagnostics.push_back({std::string(path), token.line, "platform-include-shape",
                                       "portable core requires a literal inspectable include operand"});
                continue;
            }
            const auto header = normalized_path(text.substr(1, text.size() - 2), true);
            const bool private_platform =
                header.starts_with("platform/") || header.find("/platform/") != std::string::npos;
            if (private_platform &&
                !(source_path == "src/vfs/native_file.hpp" && header == "platform/native_file.hpp")) {
                diagnostics.push_back({std::string(path), token.line, "platform-backend-include",
                                       "private platform headers may be included only inside src/platform; "
                                       "the VFS may include its selector"});
            } else if (native_header(header)) {
                diagnostics.push_back({std::string(path), token.line, "platform-native-header",
                                       "native OS/ISA header must remain inside src/platform: " + header});
            }
        } else if (native_macro(token.text)) {
            diagnostics.push_back(
                {std::string(path), token.line, "platform-target-macro",
                 "recognized OS/ISA macro must remain inside src/platform: " + std::string(token.text)});
        } else if (native_api(token.text)) {
            diagnostics.push_back(
                {std::string(path), token.line, "platform-native-api",
                 "recognized native API name must remain inside src/platform: " + std::string(token.text)});
        }
    }
}

/// Verifies the public Result alias spells the required expected type.
bool correct_result_alias(std::span<const Token> tokens) {
    constexpr std::array alias{
        std::string_view{"template"}, std::string_view{"<"},        std::string_view{"typename"},
        std::string_view{"T"},        std::string_view{">"},        std::string_view{"using"},
        std::string_view{"Result"},   std::string_view{"="},        std::string_view{"std"},
        std::string_view{"::"},       std::string_view{"expected"}, std::string_view{"<"},
        std::string_view{"T"},        std::string_view{","},        std::string_view{"Error"},
        std::string_view{">"},        std::string_view{";"}};
    for (std::size_t index = 0; index + alias.size() <= tokens.size(); ++index) {
        bool equal = true;
        for (std::size_t part = 0; part < alias.size(); ++part) {
            if (tokens[index + part].text != alias[part]) {
                equal = false;
                break;
            }
        }
        if (equal) {
            return true;
        }
    }
    return false;
}

/// Verifies each explicit checked-return contract against the discovered API.
void inspect_contracts(std::string_view path, const std::map<std::string_view, std::size_t>& functions,
                       std::span<const Contract> contracts, std::vector<Diagnostic>& diagnostics) {
    for (const auto& contract : contracts) {
        if (contract.path != path) {
            continue;
        }
        const auto found = functions.find(contract.function);
        const auto count = found == functions.end() ? 0 : found->second;
        if (count != contract.overloads) {
            diagnostics.push_back(
                {std::string(path), 1, "expected-contract",
                 std::string(contract.function) + " requires " + std::to_string(contract.overloads) +
                     " explicit expected-returning declarations; found " + std::to_string(count)});
        }
    }
}

/// Tokenizes source and applies return-type, platform and banned-token checks.
[[nodiscard]] Result<std::vector<Diagnostic>> inspect(std::string_view path, std::string_view source,
                                                      bool public_header,
                                                      std::span<const Contract> contracts) {
    const auto tokens = tokenize(source);
    if (!tokens) {
        return std::unexpected(tokens.error());
    }
    std::vector<Diagnostic> diagnostics;
    inspect_banned(path, *tokens, diagnostics);
    inspect_platform(path, *tokens, diagnostics);
    if (public_header) {
        const auto functions = expected_functions(path, *tokens, diagnostics);
        inspect_contracts(path, functions, contracts, diagnostics);
    }
    if (path == "include/glifistore/error.hpp" && !correct_result_alias(*tokens)) {
        diagnostics.push_back(
            {std::string(path), 1, "expected-alias", "Result<T> must be exactly std::expected<T, Error>"});
    }
    return diagnostics;
}

/// Reads a capped source file before policy tokenization.
[[nodiscard]] Result<std::string> read_file(const std::filesystem::path& path) {
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > kMaximumFileBytes) {
        return std::unexpected("cannot read bounded source file: " + path.generic_string());
    }
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return std::unexpected("cannot open source file: " + path.generic_string());
    }
    std::string source(static_cast<std::size_t>(size), '\0');
    input.read(source.data(), static_cast<std::streamsize>(source.size()));
    if (!input || input.peek() != std::ifstream::traits_type::eof()) {
        return std::unexpected("cannot read stable source file: " + path.generic_string());
    }
    return source;
}

/// Loads and checks one source file under its path-specific policy.
[[nodiscard]] Result<std::vector<Diagnostic>> inspect_file(const std::filesystem::path& root,
                                                           const std::string& path) {
    auto source = read_file(root / path);
    if (!source) {
        return std::unexpected(std::move(source.error()));
    }
    const bool public_header = path.starts_with("include/glifistore/");
    auto result = inspect(path, *source, public_header, kContracts);
    if (!result) {
        return std::unexpected(path + ": " + result.error());
    }
    return result;
}

/// Filters source paths by the extensions admitted by the policy checker.
bool cpp_file(const std::filesystem::path& path) {
    constexpr std::array extensions{
        std::string_view{".c"},   std::string_view{".cc"},  std::string_view{".cpp"},
        std::string_view{".cxx"}, std::string_view{".h"},   std::string_view{".hh"},
        std::string_view{".hpp"}, std::string_view{".hxx"}, std::string_view{".inl"},
        std::string_view{".ipp"}, std::string_view{".ixx"}, std::string_view{".cppm"},
        std::string_view{".mm"}};
    return std::ranges::find(extensions, path.extension().generic_string()) != extensions.end();
}

/// Collects owned C++ inputs for repeatable policy diagnostics.
[[nodiscard]] Result<std::vector<std::string>> source_paths(const std::filesystem::path& root) {
    std::vector<std::string> paths;
    constexpr std::array directories{std::string_view{"include"},    std::string_view{"src"},
                                     std::string_view{"tests"},      std::string_view{"tools"},
                                     std::string_view{"cli"},        std::string_view{"examples"},
                                     std::string_view{"benchmarks"}, std::string_view{"fuzzing"}};
    const auto upstream = root / "tests/sql_logic/upstream";
    for (const auto directory : directories) {
        std::error_code error;
        const auto base = root / directory;
        const auto status = std::filesystem::symlink_status(base, error);
        if (status.type() == std::filesystem::file_type::not_found && directory != "include" &&
            directory != "src") {
            continue;
        }
        if (error || !std::filesystem::is_directory(status)) {
            return std::unexpected("missing or unsafe source directory: " + base.generic_string());
        }
        auto entry = std::filesystem::recursive_directory_iterator(base, error);
        const auto end = std::filesystem::recursive_directory_iterator{};
        while (entry != end && !error) {
            if (entry->path() == upstream) {
                entry.disable_recursion_pending();
                entry.increment(error);
                continue;
            }
            const auto entry_status = entry->symlink_status(error);
            if (error) {
                break;
            }
            if (std::filesystem::is_symlink(entry_status) ||
                (!std::filesystem::is_directory(entry_status) &&
                 !std::filesystem::is_regular_file(entry_status))) {
                return std::unexpected("unsafe source entry: " + entry->path().generic_string());
            }
            if (std::filesystem::is_regular_file(entry_status) && cpp_file(entry->path())) {
                paths.push_back(entry->path().lexically_relative(root).generic_string());
                if (paths.size() > kMaximumFiles) {
                    return std::unexpected("source inventory exceeds bounded 10000-file limit");
                }
            }
            if (!error) {
                entry.increment(error);
            }
        }
        if (error) {
            return std::unexpected("cannot enumerate source directory: " + base.generic_string());
        }
    }
    std::ranges::sort(paths);
    return paths;
}

/// Raises the fixture diagnostic when a policy self-test fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Exercises scoped expected-return detection across nested declarations.
void expected_declaration_self_test() {
    const std::array tokens{
        Token{">", 1},
        Token{"[[", 2},
        Token{"[[", 2},
        Token{"nodiscard", 2},
        Token{";", 2, TokenKind::include_operand},
        Token{"]]", 2},
        Token{"Result", 3},
        Token{"<", 3},
        Token{"std", 3},
        Token{"::", 3},
        Token{"expected", 3},
        Token{"<", 3, TokenKind::include_operand},
        Token{"int", 3},
        Token{">", 3},
        Token{";", 4},
        Token{"[[", 4},
        Token{"nodiscard", 4},
    };
    const auto matches = match_result_angles(tokens);
    require(matches.size() == 2, "one pending angle entry per expected spelling");
    const auto direct_match = [&](std::size_t index) {
        std::size_t depth = 1;
        for (auto closing = index + 2; closing < tokens.size(); ++closing) {
            if (tokens[closing].text == "<") {
                ++depth;
            } else if (tokens[closing].text == ">" && --depth == 0) {
                return closing;
            }
        }
        return tokens.size();
    };
    for (const auto& [ordinal, index] : {std::pair{0U, 6U}, std::pair{1U, 10U}}) {
        const auto candidate = matches[ordinal];
        const auto closing = candidate.depth == 0 ? candidate.previous_or_close : tokens.size();
        require(closing == direct_match(index), "pairing preserves each direct lexical angle match");
    }

    // The test fixture retains the former direct attribute witness for comparison.
    const auto direct_attribute = [&](std::size_t start, std::size_t end) {
        for (auto index = start; index + 2 < end; ++index) {
            if (tokens[index].text != "[[") {
                continue;
            }
            for (auto attribute = index + 1; attribute < end && tokens[attribute].text != "]]"; ++attribute) {
                if (tokens[attribute].text == "nodiscard" &&
                    (tokens[attribute - 1].text == "[[" || tokens[attribute - 1].text == ",")) {
                    for (auto closing = attribute + 1; closing < end; ++closing) {
                        if (tokens[closing].text == "]]") {
                            return true;
                        }
                    }
                }
            }
        }
        return false;
    };
    DeclarationAttributes attributes;
    std::size_t begin = 0;
    for (std::size_t index = 0; index < tokens.size(); ++index) {
        require(attributes.nodiscard == direct_attribute(begin, index),
                "attribute state preserves direct lexical witnesses");
        if (tokens[index].kind == TokenKind::source && tokens[index].text == ";") {
            begin = index + 1;
        }
        attributes.observe(tokens, index);
    }

    const auto source = tokenize("Result<int> unchecked();\n"
                                 "auto trailing() -> std::expected<int, Error>;\n"
                                 "[[outer [[nodiscard]] Result<int> nested();\n"
                                 "[[nodiscard ; ]] Result<int> reset();\n"
                                 "Result<std::expected<int, Error> inner();");
    require(source.has_value(), "declaration comparison fixture tokenizes");
    std::vector<Diagnostic> diagnostics;
    constexpr std::string_view path = "fixture.hpp";
    const auto functions = expected_functions(path, *source, diagnostics);
    const std::map<std::string_view, std::size_t> counts{
        {"inner", 1}, {"nested", 1}, {"reset", 1}, {"unchecked", 1}};
    require(functions == counts, "expected declaration counts preserve nested matching");
    const std::array expected{
        Diagnostic{std::string(path), 1, "expected-nodiscard",
                   "unchecked must explicitly declare [[nodiscard]]"},
        Diagnostic{std::string(path), 2, "expected-shape",
                   "fallible functions must declare a leading Result/std::expected return type"},
        Diagnostic{std::string(path), 4, "expected-nodiscard", "reset must explicitly declare [[nodiscard]]"},
        Diagnostic{std::string(path), 5, "expected-shape", "unbalanced explicit Result/std::expected type"},
        Diagnostic{std::string(path), 5, "expected-nodiscard", "inner must explicitly declare [[nodiscard]]"},
    };
    require(std::ranges::equal(diagnostics, expected,
                               [](const auto& left, const auto& right) {
                                   return std::tie(left.path, left.line, left.code, left.message) ==
                                          std::tie(right.path, right.line, right.code, right.message);
                               }),
            "expected declaration diagnostics preserve their original order and content");
}

/// Tests ownership boundaries, tokenizer behavior and policy diagnostics.
void self_test() {
    expected_declaration_self_test();
    const auto accepted = inspect("fixture.hpp", R"fixture(
        #include <new>
        /* a leading comment is preprocessing whitespace */ #include <new>
        // new int; delete p; malloc(10); exit(1);
        /* free(p); abort(); */
        const auto ordinary = "new int; delete p; realloc(p, 3)";
        const auto raw = u8R"tag(new int; delete p;
                                std::exit(1);)tag";
        constexpr auto number = 1'000;
        class Owner { Owner(const Owner&) = delete; };
        [[nodiscard]] Result<int> good();
        [[nodiscard("check the error")]] std::expected<int, Error> also_good();
        [[maybe_unused, nodiscard]] Result<int> combined_attributes();
        void argument(Result<int> input);
    )fixture",
                                  true, {});
    require(accepted && accepted->empty(), "valid fixture, literals and deleted members must pass");
    constexpr std::array rejected{
        std::string_view{"auto p = new int;"},
        std::string_view{"delete p;"},
        std::string_view{"delete[] p;"},
        std::string_view{"std::malloc(4);"},
        std::string_view{"calloc(1, 4);"},
        std::string_view{"std::realloc(p, 4);"},
        std::string_view{"std::free(p);"},
        std::string_view{"aligned_alloc(8, 8);"},
        std::string_view{"std::exit(1);"},
        std::string_view{"::abort();"},
        std::string_view{"quick_exit(1);"},
        std::string_view{"_Exit(1);"},
        std::string_view{"(std::malloc)(4);"},
        std::string_view{"auto allocate = &std::malloc;"},
        std::string_view{"Result<int> unchecked();"},
        std::string_view{"std::expected<int, Error> unchecked();"},
        std::string_view{"[[nodiscard]] Result<int> checked(); Result<int> unchecked();"},
        std::string_view{"[[nodiscard]] auto trailing() -> Result<int>;"},
        std::string_view{"#define HIDDEN_ALLOCATION new int"}};
    for (const auto fixture : rejected) {
        const auto result = inspect("fixture.hpp", fixture, true, {});
        require(result && !result->empty(), "negative enforcement fixture must be rejected");
    }
    constexpr std::string_view allocation_hooks =
        "void* operator new(size_t); void operator delete[](void*); std::malloc(8); std::free(p);";
    const auto hooks = inspect("tests/allocation_failure.hpp", allocation_hooks, false, {});
    require(hooks && hooks->empty(), "fault allocator accepts its replacement operators and primitives");
    const auto wrong_hook_path = inspect("tests/other.hpp", allocation_hooks, false, {});
    require(wrong_hook_path && wrong_hook_path->size() == 4, "replacement rules stay in the fault allocator");
    const auto bad_hooks =
        inspect("tests/allocation_failure.hpp",
                "auto p = new int; auto alloc = &std::malloc; operator delete(p);", false, {});
    require(bad_hooks && bad_hooks->size() == 3, "fault allocator cannot use ordinary owning raw allocation");
    const auto process_exit =
        inspect("tests/fixture.cpp", "std::_Exit(42); auto stop = &std::_Exit;", false, {});
    require(process_exit && process_exit->size() == 2,
            "process-exit calls and borrowed primitives are both rejected");
    const auto detached =
        inspect("src/concurrency/fixture.cpp", "worker.detach();\nworker->detach();", false, {});
    require(detached && detached->size() == 2 && detached->front().line == 1 && detached->back().line == 2 &&
                detached->front().code == "cpp-core-cp26" && detached->back().code == "cpp-core-cp26",
            "CP.26 rejects both direct worker detachment spellings");
    const auto joined =
        inspect("include/glifistore/concurrency/fixture.hpp",
                "worker.join(); // worker.detach();\nconst auto label = \"worker.detach()\";", true, {});
    require(joined && joined->empty(), "CP.26 preserves joined workers and opaque text");
    const auto unrelated = inspect("src/core/fixture.cpp", "block.detach();", false, {});
    require(unrelated && unrelated->empty(), "CP.26 stays inside the concurrency modules");
    constexpr std::array contract{Contract{"fixture.hpp", "open", 1}};
    const auto wrong_channel = inspect("fixture.hpp", "[[nodiscard]] bool open();", true, contract);
    require(wrong_channel && wrong_channel->size() == 1 && wrong_channel->front().code == "expected-contract",
            "a known API changed from expected to bool must be rejected");
    const auto valid_channel = inspect("fixture.hpp", "[[nodiscard]] Result<int> open();", true, contract);
    require(valid_channel && valid_channel->empty(), "expected API inventory must accept its contract");
    const auto alias = inspect("include/glifistore/error.hpp",
                               "template <typename T> using Result = std::expected<T, Error>;", true, {});
    require(alias && alias->empty(), "Result must denote the standard expected type");
    const auto wrong_alias = inspect("include/glifistore/error.hpp",
                                     "template <typename T> using Result = std::optional<T>;", true, {});
    require(wrong_alias && wrong_alias->size() == 1, "non-expected Result aliases must be rejected");
    require(!tokenize("R\"tag(unclosed"), "unterminated raw string must fail closed");
    require(!tokenize("/* unclosed"), "unterminated block comment must fail closed");
    require(!tokenize("n\\\new int;"), "line splicing cannot hide a forbidden keyword");
    require(!tokenize("#include <new> \\\r\nnew int;"), "CRLF continued includes must be rejected");
    require(!tokenize("// comment \\\r\nnew int;"), "CRLF continued comments must be rejected");
    require(!tokenize("// comment\rnew int;"), "lone CR cannot hide a forbidden keyword");
    const auto positions = inspect("fixture.hpp", "// hidden new\n\nnew int;", false, {});
    require(positions && positions->size() == 1 && positions->front().line == 3,
            "diagnostic line positions remain stable");
    const auto include_tokens = tokenize("# /**/ include /* operand */ <new> // ignored\n");
    require(include_tokens && include_tokens->size() == 1 &&
                include_tokens->front().kind == TokenKind::include_operand &&
                include_tokens->front().text == "<new>",
            "include operand is retained opaquely without becoming a raw-new token");
    const auto portable = inspect("src/core/fixture.cpp", R"fixture(
        #include <new>
        #include <span>
        #include "core/portable.hpp"
        #include "core/subsys/foundation_types.hpp"
        #include "core/sys"
        // #include <windows.h>; _WIN32; pread(fd, bytes, count, offset);
        /* __APPLE__ mmap(ptr); */
        constexpr auto text = "#include <sys/mman.h> __AVX2__ WriteFile(handle)";
        constexpr auto raw = R"tag(_M_ARM64 #include <arm_neon.h> fsync(fd))tag";
        file.open(); file.read(); file.write(); file.sync(); vfs::sync_parent(path);
        auto feature = __cpp_lib_expected;
    )fixture",
                                  false, {});
    require(portable && portable->empty(),
            "portable adapters, literals and standard headers remain admitted");
    const auto selector = inspect("src/vfs/native_file.hpp",
                                  "#include \"platform/./native_file.hpp\"\nfile.read();", false, {});
    require(selector && selector->empty(), "common VFS may include its normalized platform selector");
    const auto adapter = inspect("src/platform/darwin_file.hpp",
                                 "#include <unistd.h>\n#ifdef __APPLE__\nfsync(fd);\n#endif\n", false, {});
    require(adapter && adapter->empty(),
            "native operations and detection remain admitted inside platform adapters");
    const auto metal_adapter = inspect("src/platform/fixture.mm", "#import <Metal/Metal.h>\n", false, {});
    require(metal_adapter && metal_adapter->empty(), "the native Metal bridge is admitted in the platform");
    const auto leaked_bridge = inspect("src/core/fixture.mm", "", false, {});
    require(leaked_bridge && !leaked_bridge->empty(), "Objective-C++ bridge source stays in the platform");
    constexpr std::array platform_rejected{
        std::string_view{"#include <windows.h>"},
        std::string_view{"#include <Windows.h>"},
        std::string_view{"#include <unistd.h>"},
        std::string_view{"#include <fcntl.h>"},
        std::string_view{"#include <sys/stat.h>"},
        std::string_view{"#include <mach/mach.h>"},
        std::string_view{"#include <TargetConditionals.h>"},
        std::string_view{"#include <arm_neon.h>"},
        std::string_view{"#include <arm_acle.h>"},
        std::string_view{"#include <Metal/Metal.h>"},
        std::string_view{"#import <Metal/Metal.h>"},
        std::string_view{"MTLCreateSystemDefaultDevice();"},
        std::string_view{"#include <immintrin.h>"},
        std::string_view{"#include <pmmintrin.h>"},
        std::string_view{"#include <xmmintrin.h>"},
        std::string_view{"#include <../include/sys/mman.h>"},
        std::string_view{"#include <dir/../include/./sys/types.h>"},
        std::string_view{"#include <subsys/include/sys/types.h>"},
        std::string_view{"# /**/ include /**/ <unistd.h> /* trailing comment */"},
        std::string_view{"#include \"platform/native_file.hpp\""},
        std::string_view{"#include \"platform/detail/../darwin_file.hpp\""},
        std::string_view{"#include \"../platform/darwin_file.hpp\""},
        std::string_view{R"(#include "..\platform\target.hpp")"},
        std::string_view{"#include HEADER_NAME"},
        std::string_view{"#if defined(_WIN32)\n#endif"},
        std::string_view{"#ifdef __APPLE__\n#endif"},
        std::string_view{"#if __MACH__ || __linux__\n#endif"},
        std::string_view{"#if __aarch64__ || _M_X64 || __AVX2__\n#endif"},
        std::string_view{"::pread(fd, bytes, count, offset);"},
        std::string_view{"auto operation = &::pwrite;"},
        std::string_view{"::fsync(fd); ::flock(fd, lock); ::mmap(ptr);"},
        std::string_view{"ReadFile(handle); FlushFileBuffers(handle);"},
        std::string_view{"__builtin_cpu_supports(\"avx2\");"},
        std::string_view{"_mm256_loadu_si256(ptr);"}};
    for (const auto fixture : platform_rejected) {
        const auto result = inspect("src/core/fixture.cpp", fixture, false, {});
        require(result && !result->empty(),
                "spelled native dependency must be rejected outside the platform directory");
    }
    const auto leaked_backend =
        inspect("src/vfs/native_file.hpp", "#include \"platform/darwin_file.hpp\"", false, {});
    require(leaked_backend && !leaked_backend->empty(),
            "VFS selector permission does not admit backend leakage");
    const auto leaked_descriptor =
        inspect("include/glifistore/fixture.hpp", "#include \"platform/target.hpp\"", true, {});
    require(leaked_descriptor && !leaked_descriptor->empty(),
            "private descriptors do not enter the public API");
    const auto near_platform = inspect("src/platform_extra/fixture.cpp", "#include <unistd.h>", false, {});
    require(near_platform && !near_platform->empty(),
            "similar directory prefixes do not bypass the adapter boundary");
    for (const auto host_path : {"tools/fixture.cpp", "cli/fixture.cpp", "examples/fixture.cpp"}) {
        const auto host = inspect(host_path, "#include <unistd.h>\nfsync(fd);", false, {});
        require(host && host->empty(), "host-tool platform usage is outside the explicit portable-core rule");
    }
    std::cout << "C++23 policy self-tests passed\n";
}

/// Checks bounded groups of sources and reports diagnostics in stable source order.
int check(const std::filesystem::path& root, std::size_t jobs) {
    const auto paths = source_paths(root);
    if (!paths) {
        std::cerr << paths.error() << '\n';
        return 2;
    }
    std::unique_ptr<ParallelExecutor> executor;
    if (jobs > 1 && paths->size() > 1) {
        auto created = ParallelExecutor::create(jobs);
        if (created) {
            executor = std::move(*created);
        }
    }
    std::vector<Diagnostic> diagnostics;
    for (std::size_t first = 0; first < paths->size();) {
        const auto count = executor ? std::min(jobs, paths->size() - first) : 1;
        std::array<Result<std::vector<Diagnostic>>, kMaximumJobs> outcomes;
        if (count > 1) {
            const auto checked =
                executor->parallel_for(count, [&root, &paths, &outcomes, first](std::size_t index) {
                    outcomes[index] = inspect_file(root, (*paths)[first + index]);
                });
            if (!checked) {
                // The joined batch emitted nothing. Release its outcomes before retrying on the caller.
                executor.reset();
                continue;
            }
        } else {
            outcomes.front() = inspect_file(root, (*paths)[first]);
        }
        for (auto& result : std::span(outcomes).first(count)) {
            if (!result) {
                std::cerr << result.error() << '\n';
                return 2;
            }
            diagnostics.insert(diagnostics.end(), std::make_move_iterator(result->begin()),
                               std::make_move_iterator(result->end()));
        }
        first += count;
    }
    for (const auto& contract : kContracts) {
        if (!std::ranges::binary_search(*paths, contract.path)) {
            diagnostics.push_back({std::string(contract.path), 1, "expected-contract",
                                   "required public API header is missing from the source inventory"});
        }
    }
    std::ranges::sort(diagnostics, [](const auto& left, const auto& right) {
        return std::tie(left.path, left.line, left.code, left.message) <
               std::tie(right.path, right.line, right.code, right.message);
    });
    for (const auto& diagnostic : diagnostics) {
        std::cerr << diagnostic.path << ':' << diagnostic.line << ": " << diagnostic.code << ": "
                  << diagnostic.message << '\n';
    }
    if (!diagnostics.empty()) {
        return 1;
    }
    std::cout << "C++23 scoped policy passed: " << paths->size() << " owned source files\n";
    return 0;
}

} // namespace

/// Selects the policy self-test or repository check with a bounded worker count.
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--self-test") {
            self_test();
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) != "--jobs") {
            return check(std::filesystem::path(argv[1]), 1);
        }
        if (argc == 4 && std::string_view(argv[1]) == "--jobs") {
            const std::string_view argument(argv[2]);
            std::size_t jobs = 0;
            const auto* end = argument.data() + argument.size();
            const auto parsed = std::from_chars(argument.data(), end, jobs);
            if (parsed.ec == std::errc{} && parsed.ptr == end && jobs >= 1 && jobs <= kMaximumJobs) {
                return check(std::filesystem::path(argv[3]), jobs);
            }
        }
        std::cerr << "usage: glifistore_cpp23_policy [--jobs N] <repository-root> | --self-test\n";
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "C++23 policy tool failure: " << error.what() << '\n';
        return 2;
    }
}
