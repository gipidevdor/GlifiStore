// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <array>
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
[[nodiscard]] constexpr T read_le(std::span<const std::byte, sizeof(T)> bytes) noexcept {
    T value = 0;
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        value =
            static_cast<T>(value | static_cast<T>(static_cast<T>(std::to_integer<std::uint8_t>(bytes[index]))
                                                  << (index * 8)));
    }
    return value;
}

template <UnsignedInteger T>
constexpr void write_le(std::span<std::byte, sizeof(T)> bytes, T value) noexcept {
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        bytes[index] = static_cast<std::byte>(value & T{255});
        value = static_cast<T>(value >> 8);
    }
}

template <UnsignedInteger T>
[[nodiscard]] Result<T> read_le(std::span<const std::byte> bytes, std::size_t offset) {
    if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) {
        return std::unexpected(Error{ErrorCode::corruption, "truncated little-endian integer", offset});
    }
    return read_le<T>(std::span<const std::byte, sizeof(T)>{bytes.data() + offset, sizeof(T)});
}

template <UnsignedInteger T>
[[nodiscard]] Result<void> write_le(std::span<std::byte> bytes, std::size_t offset, T value) {
    if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) {
        return std::unexpected(Error{ErrorCode::limit, "little-endian output is too small", offset});
    }
    write_le<T>(std::span<std::byte, sizeof(T)>{bytes.data() + offset, sizeof(T)}, value);
    return {};
}

namespace detail {

consteval std::array<std::uint32_t, 256> make_crc32c_table() {
    std::array<std::uint32_t, 256> table{};
    for (std::size_t index = 0; index < table.size(); ++index) {
        auto remainder = static_cast<std::uint32_t>(index);
        for (unsigned bit = 0; bit < 8; ++bit) {
            remainder = (remainder >> 1) ^ ((remainder & 1U) ? 0x82f63b78U : 0U);
        }
        table[index] = remainder;
    }
    return table;
}

inline constexpr auto kCrc32cTable = make_crc32c_table();

[[nodiscard]] constexpr std::uint32_t crc32c_step(std::uint32_t state, std::uint8_t byte) noexcept {
    const auto index = static_cast<std::uint8_t>(state ^ byte);
    return kCrc32cTable[index] ^ (state >> 8);
}

[[nodiscard]] constexpr std::uint32_t crc32c_update(std::uint32_t state,
                                                    std::span<const std::byte> bytes) noexcept {
    for (const auto byte : bytes) {
        state = crc32c_step(state, std::to_integer<std::uint8_t>(byte));
    }
    return state;
}

} // namespace detail

/// Incremental portable Castagnoli checksum; checksum() does not finalize or reset the state.
/// Caller controls the byte/zero-count budget. Concurrent mutation requires external synchronization.
class Crc32c {
  public:
    constexpr void update(std::span<const std::byte> bytes) noexcept {
        state_ = detail::crc32c_update(state_, bytes);
    }

    constexpr void update_zeroes(std::size_t count) noexcept {
        for (std::size_t index = 0; index < count; ++index) {
            state_ = detail::crc32c_step(state_, 0);
        }
    }

    [[nodiscard]] constexpr std::uint32_t checksum() const noexcept {
        return ~state_;
    }

  private:
    std::uint32_t state_ = ~std::uint32_t{0};
};

/// CRC detects accidental corruption, not malicious modification or checksum collisions.
[[nodiscard]] inline std::uint32_t crc32c(std::span<const std::byte> bytes) noexcept {
    Crc32c checksum;
    checksum.update(bytes);
    return checksum.checksum();
}

/// Compute as if one checked range contained zero bytes; input is neither copied nor mutated.
[[nodiscard]] inline Result<std::uint32_t> crc32c_zeroed(std::span<const std::byte> bytes, std::size_t offset,
                                                         std::size_t count) {
    if (offset > bytes.size() || count > bytes.size() - offset) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "CRC zero range is outside input", offset});
    }
    Crc32c checksum;
    checksum.update(bytes.first(offset));
    checksum.update_zeroes(count);
    checksum.update(bytes.subspan(offset + count));
    return checksum.checksum();
}

} // namespace glifistore::core
