#pragma once

#include "glifistore/error.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace glifistore::core {

template <typename T>
concept UnsignedInteger = std::unsigned_integral<T> && !std::same_as<T, bool>;

template <UnsignedInteger T> [[nodiscard]] Result<T> checked_add(T left, T right) {
    if (right > std::numeric_limits<T>::max() - left) {
        return std::unexpected(Error{ErrorCode::limit, "unsigned addition overflow"});
    }
    return left + right;
}

template <UnsignedInteger T> [[nodiscard]] Result<T> checked_multiply(T left, T right) {
    if (left != 0 && right > std::numeric_limits<T>::max() / left) {
        return std::unexpected(Error{ErrorCode::limit, "unsigned multiplication overflow"});
    }
    return left * right;
}

template <UnsignedInteger T>
[[nodiscard]] Result<T> read_le(std::span<const std::byte> bytes, std::size_t offset) {
    if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) {
        return std::unexpected(Error{ErrorCode::corruption, "truncated little-endian integer", offset});
    }
    T value = 0;
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        value = static_cast<T>(
            value | static_cast<T>(static_cast<T>(std::to_integer<std::uint8_t>(bytes[offset + index]))
                                   << (index * 8)));
    }
    return value;
}

template <UnsignedInteger T>
[[nodiscard]] Result<void> write_le(std::span<std::byte> bytes, std::size_t offset, T value) {
    if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) {
        return std::unexpected(Error{ErrorCode::limit, "little-endian output is too small", offset});
    }
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        bytes[offset + index] = static_cast<std::byte>(value & T{255});
        value = static_cast<T>(value >> 8);
    }
    return {};
}

/// Portable Castagnoli CRC. The checksum detects accidental corruption, not malicious modification.
[[nodiscard]] inline std::uint32_t crc32c(std::span<const std::byte> bytes) {
    std::uint32_t checksum = ~std::uint32_t{0};
    for (const auto byte : bytes) {
        checksum ^= std::to_integer<std::uint8_t>(byte);
        for (unsigned bit = 0; bit < 8; ++bit) {
            checksum = (checksum >> 1) ^ ((checksum & 1U) ? 0x82f63b78U : 0U);
        }
    }
    return ~checksum;
}

} // namespace glifistore::core
