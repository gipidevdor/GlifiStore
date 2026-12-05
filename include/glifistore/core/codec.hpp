// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/** @file
 *  @brief Checked unsigned arithmetic, little-endian byte codecs and CRC32C.
 *  @ingroup api_primitives
 */

#pragma once

#include "glifistore/error.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <type_traits>

namespace glifistore::core {

/// Admit unqualified unsigned integral value types other than bool.
template <typename T>
concept UnsignedInteger =
    std::unsigned_integral<T> && std::same_as<T, std::remove_cv_t<T>> && !std::same_as<T, bool>;

/** @brief Add two unsigned values with an overflow check.
 *  @return The sum, or `ErrorCode::limit` if it is outside the range of T.
 *  @ingroup api_primitives
 */
template <UnsignedInteger T> [[nodiscard]] constexpr Result<T> checked_add(T left, T right) {
    if (right > std::numeric_limits<T>::max() - left) {
        return std::unexpected(Error{ErrorCode::limit, "unsigned addition overflow"});
    }
    return static_cast<T>(left + right);
}

/** @brief Multiply two unsigned values with an overflow check.
 *  @return The product, or `ErrorCode::limit` if it is outside the range of T.
 *  @ingroup api_primitives
 */
template <UnsignedInteger T> [[nodiscard]] constexpr Result<T> checked_multiply(T left, T right) {
    if (left != 0 && right > std::numeric_limits<T>::max() / left) {
        return std::unexpected(Error{ErrorCode::limit, "unsigned multiplication overflow"});
    }
    return static_cast<T>(left * right);
}

/** @brief Decode exactly sizeof(T) bytes, least significant byte first.
 *  @param bytes Live, borrowed bytes. Decoding uses the same byte order on all hosts.
 *  @ingroup api_primitives
 */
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

/** @brief Encode a value into exactly sizeof(T) bytes, least significant byte first.
 *  @param bytes Writable destination for this call.
 *  @param value Unsigned integer to encode.
 *  @ingroup api_primitives
 */
template <UnsignedInteger T>
constexpr void write_le(std::span<std::byte, sizeof(T)> bytes, T value) noexcept {
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        bytes[index] = static_cast<std::byte>(value & T{255});
        value = static_cast<T>(value >> 8);
    }
}

/** @brief Decode an unsigned integer at a checked byte offset in a little-endian buffer.
 *  @param bytes Live, borrowed input buffer.
 *  @param offset Start of the integer in bytes from the beginning of @p bytes.
 *  @return The decoded integer, or `ErrorCode::corruption` with @p offset if the extent is missing.
 *  @ingroup api_primitives
 */
template <UnsignedInteger T>
[[nodiscard]] Result<T> read_le(std::span<const std::byte> bytes, std::size_t offset) {
    if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) {
        return std::unexpected(Error{ErrorCode::corruption, "truncated little-endian integer", offset});
    }
    return read_le<T>(std::span<const std::byte, sizeof(T)>{bytes.data() + offset, sizeof(T)});
}

/** @brief Encode an unsigned integer at a checked byte offset in a little-endian buffer.
 *  @param bytes Writable destination for this call.
 *  @param offset Start of the integer in bytes from the beginning of @p bytes.
 *  @param value Unsigned integer to encode.
 *  @return `ErrorCode::limit` with @p offset if the extent is insufficient. Rejection preserves @p bytes.
 *  @ingroup api_primitives
 */
template <UnsignedInteger T>
[[nodiscard]] Result<void> write_le(std::span<std::byte> bytes, std::size_t offset, T value) {
    if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) {
        return std::unexpected(Error{ErrorCode::limit, "little-endian output is too small", offset});
    }
    write_le<T>(std::span<std::byte, sizeof(T)>{bytes.data() + offset, sizeof(T)}, value);
    return {};
}

namespace detail {

/// Generate the byte recurrence by stepping the reflected polynomial eight times.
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

/// Fold one byte through the low-byte table and shift the surviving state.
[[nodiscard]] constexpr std::uint32_t crc32c_step(std::uint32_t state, std::uint8_t byte) noexcept {
    const auto index = static_cast<std::uint8_t>(state ^ byte);
    return kCrc32cTable[index] ^ (state >> 8);
}

/// Apply the raw recurrence in byte order without finalizing the remainder.
[[nodiscard]] constexpr std::uint32_t crc32c_update(std::uint32_t state,
                                                    std::span<const std::byte> bytes) noexcept {
    for (const auto byte : bytes) {
        state = crc32c_step(state, std::to_integer<std::uint8_t>(byte));
    }
    return state;
}

} // namespace detail

/** @brief Incremental portable CRC-32C using the Castagnoli polynomial.
 *  @ingroup api_primitives
 *
 *  A new accumulator represents an empty input. Each update appends to the checksum state,
 *  and reading the checksum preserves that state for later updates. Copying saves the
 *  current state. The caller budgets input and logical zero bytes and synchronizes conflicting
 *  access to the accumulator or borrowed buffers.
 */
class Crc32c {
  public:
    /// Append borrowed bytes to the checksum state.
    constexpr void update(std::span<const std::byte> bytes) noexcept {
        state_ = detail::crc32c_update(state_, bytes);
    }

    /// Append a number of logical zero bytes using linear work and constant storage.
    constexpr void update_zeroes(std::size_t count) noexcept {
        for (std::size_t index = 0; index < count; ++index) {
            state_ = detail::crc32c_step(state_, 0);
        }
    }

    /// Return the current complemented checksum. The checksum for empty input is zero.
    [[nodiscard]] constexpr std::uint32_t checksum() const noexcept {
        return ~state_;
    }

  private:
    std::uint32_t state_ = ~std::uint32_t{0};
};

/** @brief Compute CRC-32C over borrowed bytes for accidental-corruption detection.
 *  @ingroup api_primitives
 */
[[nodiscard]] inline std::uint32_t crc32c(std::span<const std::byte> bytes) noexcept {
    Crc32c checksum;
    checksum.update(bytes);
    return checksum.checksum();
}

/** @brief Compute CRC-32C while treating a checked input range as zero bytes.
 *  @param bytes Borrowed input, read in place.
 *  @param offset Start of the logical zero range in bytes.
 *  @param count Length of the logical zero range. An empty range at the end is valid.
 *  @return The checksum or `ErrorCode::invalid_argument` with @p offset if the range is outside @p bytes.
 *  @ingroup api_primitives
 */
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
