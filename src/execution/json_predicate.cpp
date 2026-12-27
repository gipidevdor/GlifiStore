// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/json_predicate.hpp"

#include <charconv>
#include <concepts>
#include <cstdint>
#include <optional>
#include <utility>

namespace glifistore::detail {
namespace {

constexpr std::size_t kMaxDepth = 64;
constexpr std::size_t kMaxPathBytes = 4096;

bool digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

bool identifier_start(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

bool whitespace(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

/// The caller retains the complete byte owner for the lifetime of the cursor.
class Cursor {
  public:
    explicit Cursor(std::string_view bytes) : remaining(bytes) {}

    char peek() const noexcept {
        return remaining.empty() ? '\0' : remaining.front();
    }

    bool take(char c) noexcept {
        if (remaining.empty() || remaining.front() != c) {
            return false;
        }
        remaining.remove_prefix(1);
        return true;
    }

    bool take_word(std::string_view word) noexcept {
        if (!remaining.starts_with(word)) {
            return false;
        }
        remaining.remove_prefix(word.size());
        return true;
    }

    void spaces() noexcept {
        while (whitespace(peek())) {
            remaining.remove_prefix(1);
        }
    }

    /// The callback receives decoded Unicode scalars, including escaped controls.
    template <typename Emit>
        requires std::invocable<const Emit&, char32_t>
    bool string(const Emit& emit) {
        if (!take('"')) {
            return false;
        }
        while (!remaining.empty()) {
            if (take('"')) {
                return true;
            }
            const auto code = take('\\') ? escape() : scalar();
            if (!code) {
                return false;
            }
            emit(*code);
        }
        return false;
    }

    /// Validate a complete string without tracking decoded scalars.
    bool string() {
        return string([](char32_t) {});
    }

    std::string_view remaining;

  private:
    std::optional<char32_t> hex_quad() noexcept {
        if (remaining.size() < 4) {
            return std::nullopt;
        }
        std::uint32_t value{};
        const auto* end = remaining.data() + 4;
        const auto parsed = std::from_chars(remaining.data(), end, value, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != end) {
            return std::nullopt;
        }
        remaining.remove_prefix(4);
        return static_cast<char32_t>(value);
    }

    std::optional<char32_t> escape() noexcept {
        if (remaining.empty()) {
            return std::nullopt;
        }
        const auto c = remaining.front();
        remaining.remove_prefix(1);
        switch (c) {
        case '"':
        case '\\':
        case '/':
            return static_cast<char32_t>(c);
        case 'b':
            return U'\b';
        case 'f':
            return U'\f';
        case 'n':
            return U'\n';
        case 'r':
            return U'\r';
        case 't':
            return U'\t';
        case 'u':
            break;
        default:
            return std::nullopt;
        }
        const auto first = hex_quad();
        if (!first || *first < 0xd800 || *first > 0xdfff) {
            return first;
        }
        if (*first >= 0xdc00 || !take_word("\\u")) {
            return std::nullopt;
        }
        const auto second = hex_quad();
        if (!second || *second < 0xdc00 || *second > 0xdfff) {
            return std::nullopt;
        }
        return 0x10000 + ((*first - 0xd800) << 10) + (*second - 0xdc00);
    }

    std::optional<char32_t> scalar() noexcept {
        const auto first = static_cast<unsigned char>(remaining.front());
        if (first < 0x20 || (first >= 0x80 && first < 0xc2) || first > 0xf4) {
            return std::nullopt;
        }
        if (first < 0x80) {
            remaining.remove_prefix(1);
            return first;
        }
        const unsigned width = first < 0xe0 ? 2U : first < 0xf0 ? 3U : 4U;
        if (remaining.size() < width) {
            return std::nullopt;
        }
        char32_t result = first & (0x7fU >> width);
        for (unsigned index = 1; index < width; ++index) {
            const auto byte = static_cast<unsigned char>(remaining[index]);
            if ((byte & 0xc0U) != 0x80U) {
                return std::nullopt;
            }
            result = (result << 6) | (byte & 0x3fU);
        }
        if ((width == 3 && result < 0x800) || (width == 4 && result < 0x10000) || result > 0x10ffff ||
            (result >= 0xd800 && result <= 0xdfff)) {
            return std::nullopt;
        }
        remaining.remove_prefix(width);
        return result;
    }
};

/// The optional step position is absent on branches outside the selected path.
class Reader {
  public:
    Reader(std::string_view bytes, std::span<const JsonPathStep> path) : cursor_(bytes), path_(path) {}

    [[nodiscard]] Result<JsonInspection> inspect() {
        cursor_.spaces();
        const auto first = cursor_.peek();
        const auto shape = first == '{'   ? JsonShape::object
                           : first == '[' ? JsonShape::array
                                          : JsonShape::scalar;
        if (!value(0, 0)) {
            if (too_deep_) {
                return std::unexpected(Error{ErrorCode::limit, "JSON exceeds 64 container levels"});
            }
            return JsonInspection{};
        }
        cursor_.spaces();
        return cursor_.remaining.empty() ? JsonInspection{shape, exists_} : JsonInspection{};
    }

  private:
    bool digits() noexcept {
        if (!digit(cursor_.peek())) {
            return false;
        }
        do {
            cursor_.remaining.remove_prefix(1);
        } while (digit(cursor_.peek()));
        return true;
    }

    bool number() noexcept {
        cursor_.take('-');
        if (!cursor_.take('0') && !digits()) {
            return false;
        }
        if (cursor_.take('.') && !digits()) {
            return false;
        }
        if (cursor_.take('e') || cursor_.take('E')) {
            if (!cursor_.take('+')) {
                cursor_.take('-');
            }
            return digits();
        }
        return true;
    }

    bool value(std::size_t depth, std::optional<std::size_t> step) {
        if (exists_ || step == path_.size()) {
            exists_ = true;
            step.reset();
        }
        const auto first = cursor_.peek();
        if (first == '{' || first == '[') {
            if (depth == kMaxDepth) {
                too_deep_ = true;
                return false;
            }
            cursor_.remaining.remove_prefix(1);
            return container(first == '{', depth + 1, step);
        }
        if (first == '"') {
            return cursor_.string();
        }
        if (first == 'n') {
            return cursor_.take_word("null");
        }
        if (first == 't') {
            return cursor_.take_word("true");
        }
        if (first == 'f') {
            return cursor_.take_word("false");
        }
        return number();
    }

    /// Decode one object key and compare it only while path selection is active.
    std::optional<bool> match_key(const std::u32string* key) {
        if (!key || exists_) {
            return cursor_.string() ? std::optional{false} : std::nullopt;
        }
        std::u32string_view suffix(*key);
        bool matches = true;
        if (!cursor_.string([&](char32_t scalar) {
                if (matches && suffix.starts_with(scalar)) {
                    suffix.remove_prefix(1);
                } else {
                    matches = false;
                }
            })) {
            return std::nullopt;
        }
        return matches && suffix.empty();
    }

    bool container(bool object, std::size_t depth, std::optional<std::size_t> step) {
        const auto closing = object ? '}' : ']';
        cursor_.spaces();
        if (cursor_.take(closing)) {
            return true;
        }
        const auto* key = step ? std::get_if<std::u32string>(&path_[*step]) : nullptr;
        const auto* index = step ? std::get_if<std::size_t>(&path_[*step]) : nullptr;
        auto remaining = index ? std::optional{*index} : std::nullopt;
        do {
            cursor_.spaces();
            bool matches = false;
            if (object) {
                const auto matched = match_key(key);
                if (!matched) {
                    return false;
                }
                matches = *matched;
                cursor_.spaces();
                if (!cursor_.take(':')) {
                    return false;
                }
                cursor_.spaces();
            } else if (remaining && !exists_) {
                matches = *remaining == 0;
                if (matches) {
                    remaining.reset();
                } else {
                    --*remaining;
                }
            }
            if (!value(depth, matches ? std::optional{*step + 1} : std::nullopt)) {
                return false;
            }
            cursor_.spaces();
        } while (cursor_.take(','));
        return cursor_.take(closing);
    }

    Cursor cursor_;
    std::span<const JsonPathStep> path_;
    bool exists_ = false;
    bool too_deep_ = false;
};

} // namespace

[[nodiscard]] Result<JsonPath> bind_json_path(std::string_view path) {
    if (path.size() > kMaxPathBytes) {
        return std::unexpected(Error{ErrorCode::limit, "JSON_EXISTS path exceeds 4096 bytes"});
    }
    Cursor cursor(path);
    cursor.spaces();
    if (!cursor.take_word("strict") || !whitespace(cursor.peek())) {
        return std::unexpected(Error{ErrorCode::unsupported, "JSON_EXISTS requires a strict path"});
    }
    cursor.spaces();
    if (!cursor.take('$')) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "JSON_EXISTS requires a root path"});
    }
    JsonPath steps;
    cursor.spaces();
    while (!cursor.remaining.empty()) {
        if (steps.size() == kMaxDepth) {
            return std::unexpected(Error{ErrorCode::limit, "JSON_EXISTS path exceeds 64 steps"});
        }
        if (cursor.take('.')) {
            std::u32string key;
            if (cursor.peek() == '"') {
                if (!cursor.string([&](char32_t c) { key.push_back(c); })) {
                    return std::unexpected(
                        Error{ErrorCode::invalid_argument, "invalid JSON_EXISTS member name"});
                }
            } else {
                if (!identifier_start(cursor.peek())) {
                    return std::unexpected(
                        Error{ErrorCode::invalid_argument, "expected JSON_EXISTS member name"});
                }
                do {
                    key.push_back(static_cast<char32_t>(cursor.peek()));
                    cursor.remaining.remove_prefix(1);
                } while (identifier_start(cursor.peek()) || digit(cursor.peek()));
            }
            steps.emplace_back(std::move(key));
        } else if (cursor.take('[')) {
            std::size_t index{};
            const auto* begin = cursor.remaining.data();
            const auto parsed = std::from_chars(begin, begin + cursor.remaining.size(), index);
            if (parsed.ec != std::errc{}) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "invalid JSON_EXISTS array subscript"});
            }
            cursor.remaining.remove_prefix(static_cast<std::size_t>(parsed.ptr - begin));
            if (!cursor.take(']')) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "unterminated JSON_EXISTS array subscript"});
            }
            steps.emplace_back(index);
        } else {
            return std::unexpected(Error{ErrorCode::unsupported, "unsupported JSON_EXISTS path step"});
        }
        cursor.spaces();
    }
    return steps;
}

[[nodiscard]] Result<JsonInspection> inspect_json(std::string_view document,
                                                  std::span<const JsonPathStep> path) {
    return Reader(document, path).inspect();
}

} // namespace glifistore::detail
