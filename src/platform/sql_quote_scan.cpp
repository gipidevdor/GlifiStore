// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "lexer/sql_quote_scan.hpp"

#include "platform/target.hpp"

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
#include <arm_neon.h>
#include <bit>
#include <cstdint>
#endif

namespace glifistore::platform {

/// Skip complete nonmatching blocks, then recover the first matching lane and scalar tail.
[[nodiscard]] std::size_t find_sql_quote(std::string_view input, char delimiter) noexcept {
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    constexpr std::size_t kBlockBytes = 16;
    constexpr std::size_t kBulkBytes = 4 * kBlockBytes;
    constexpr std::size_t kBitsPerLane = 4;
    const auto quote = vdupq_n_u8(static_cast<std::uint8_t>(delimiter));
    // On this admitted target std::uint8_t is the unsigned char byte type.
    const auto* bytes = reinterpret_cast<const unsigned char*>(input.data());
    std::size_t offset = 0;
    for (; input.size() - offset >= kBulkBytes; offset += kBulkBytes) {
        const auto* block = bytes + offset;
        const auto first = vceqq_u8(vld1q_u8(block), quote);
        const auto second = vceqq_u8(vld1q_u8(block + kBlockBytes), quote);
        const auto third = vceqq_u8(vld1q_u8(block + 2 * kBlockBytes), quote);
        const auto fourth = vceqq_u8(vld1q_u8(block + 3 * kBlockBytes), quote);
        if (vmaxvq_u8(vorrq_u8(vorrq_u8(first, second), vorrq_u8(third, fourth))) != 0) {
            break;
        }
    }
    for (; input.size() - offset >= kBlockBytes; offset += kBlockBytes) {
        const auto equal = vceqq_u8(vld1q_u8(bytes + offset), quote);
        // Narrow each little-endian pair of lanes to two consecutive nibbles.
        const auto nibbles = vshrn_n_u16(vreinterpretq_u16_u8(equal), kBitsPerLane);
        const auto mask = vget_lane_u64(vreinterpret_u64_u8(nibbles), 0);
        if (mask != 0) {
            return offset + static_cast<std::size_t>(std::countr_zero(mask)) / kBitsPerLane;
        }
    }
    return offset + find_sql_quote_scalar(input.substr(offset), delimiter);
#else
    return find_sql_quote_scalar(input, delimiter);
#endif
}

/// Expose whether the qualified native quote scanner is compiled into this binary.
[[nodiscard]] bool sql_quote_neon_compiled() noexcept {
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    return true;
#else
    return false;
#endif
}

} // namespace glifistore::platform
