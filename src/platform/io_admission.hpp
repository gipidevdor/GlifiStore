// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <array>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <new>
#include <string>
#include <string_view>
#include <utility>

namespace glifistore::platform::detail {

using glifistore::detail::failure_with_optional_text;

/// Bound a portable unsigned coordinate by the target's signed offset width.
template <std::signed_integral Offset> [[nodiscard]] constexpr std::uint64_t native_offset_limit() noexcept {
    if constexpr (std::numeric_limits<Offset>::digits >= std::numeric_limits<std::uint64_t>::digits) {
        return std::numeric_limits<std::uint64_t>::max();
    } else {
        return static_cast<std::uint64_t>(std::numeric_limits<Offset>::max());
    }
}

/// Use subtraction to admit the whole transfer without overflowing the end offset.
template <std::signed_integral Offset>
[[nodiscard]] Result<void> admit_native_range(std::uint64_t offset, std::size_t bytes) {
    constexpr auto maximum = native_offset_limit<Offset>();
    if (offset > maximum || bytes > maximum - offset) {
        return failure_with_optional_text(ErrorCode::limit, "native file range exceeds representable extent");
    }
    return {};
}

/// Reject empty or embedded-NUL paths before passing them to native C APIs.
[[nodiscard]] inline Result<void> admit_native_path(const std::filesystem::path& path) {
    const auto& native = path.native();
    if (native.empty() || native.find(std::filesystem::path::value_type{}) != native.npos) {
        return failure_with_optional_text(ErrorCode::invalid_argument,
                                          "native file path is empty or contains NUL");
    }
    return {};
}

/// Refuse to replace an owned descriptor before validating the path.
[[nodiscard]] inline Result<void> admit_native_open(bool owned, const std::filesystem::path& path) {
    if (owned) {
        return failure_with_optional_text(ErrorCode::invalid_argument,
                                          "native file already owns an open handle");
    }
    return admit_native_path(path);
}

/// Format the captured errno with a bounded operation label and preserve I/O classification.
[[nodiscard]] inline std::unexpected<Error> native_io_failure(std::string_view operation,
                                                              int native_code) noexcept {
    std::array<char, std::numeric_limits<int>::digits10 + 3> digits{};
    const auto converted = std::to_chars(digits.data(), digits.data() + digits.size(), native_code);
    const auto number =
        converted.ec == std::errc{}
            ? std::string_view{digits.data(), static_cast<std::size_t>(converted.ptr - digits.data())}
            : std::string_view{"unavailable"};
    try {
        Error result{ErrorCode::io, {}};
        constexpr std::string_view domain = ": errno ";
        result.message.reserve(operation.size() + domain.size() + number.size());
        result.message.append(operation);
        result.message.append(domain);
        result.message.append(number);
        return std::unexpected(std::move(result));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::io, {}});
    }
}

} // namespace glifistore::platform::detail
