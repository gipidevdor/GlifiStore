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
#include <string_view>

namespace glifistore::platform::detail {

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
        return std::unexpected(Error{ErrorCode::limit, "native file range exceeds representable extent"});
    }
    return {};
}

/// Reject empty or embedded-NUL paths before passing them to native C APIs.
[[nodiscard]] inline Result<void> admit_native_path(const std::filesystem::path& path) {
    const auto& native = path.native();
    if (native.empty() || native.find(std::filesystem::path::value_type{}) != native.npos) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "native file path is empty or contains NUL"});
    }
    return {};
}

/// Refuse to replace an owned descriptor before validating the path.
[[nodiscard]] inline Result<void> admit_native_open(bool owned, const std::filesystem::path& path) {
    if (owned) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "native file already owns an open handle"});
    }
    return admit_native_path(path);
}

/// Format the captured native number deterministically beside its error domain.
template <std::integral NativeCode>
    requires(!std::same_as<NativeCode, bool>)
[[nodiscard]] Error native_io_error(std::string_view operation, std::string_view domain,
                                    NativeCode native_code) {
    // Keep numeric formatting local and deterministic. Error::message may still
    // allocate until the separately specified bounded diagnostic type is adopted.
    std::array<char, std::numeric_limits<NativeCode>::digits10 + 3> digits{};
    const auto converted = std::to_chars(digits.data(), digits.data() + digits.size(), native_code);
    Error result{ErrorCode::io, {}};
    result.message.append(operation);
    result.message.append(": ");
    result.message.append(domain);
    if (converted.ec == std::errc{}) {
        result.message.append(
            std::string_view{digits.data(), static_cast<std::size_t>(converted.ptr - digits.data())});
    } else {
        // The buffer bound covers every value of NativeCode; retain a diagnostic
        // if a nonconforming conversion implementation nevertheless fails.
        result.message.append("unavailable");
    }
    return result;
}

} // namespace glifistore::platform::detail
