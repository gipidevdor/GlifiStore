// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "lexer/sql_space_scan.hpp"

#include "platform/target.hpp"

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
#include <arm_neon.h>
#include <bit>
#include <cstdint>
#include <limits>
#endif

namespace glifistore::platform {

/// Skip full whitespace vectors and resolve the first nonspace lane or scalar tail.
std::size_t sql_ascii_space_prefix(std::string_view input) noexcept {
    std::size_t offset = 0;
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    constexpr std::size_t kBitsPerLane = 4;
    const auto space = vdupq_n_u8(' ');
    const auto first_control = vdupq_n_u8('\t');
    const auto control_extent = vdupq_n_u8('\r' - '\t');
    const auto* bytes = reinterpret_cast<const unsigned char*>(input.data());
    for (; input.size() - offset >= kSqlSpaceVectorBytes; offset += kSqlSpaceVectorBytes) {
        const auto block = vld1q_u8(bytes + offset);
        const auto controls = vcleq_u8(vsubq_u8(block, first_control), control_extent);
        const auto spaces = vorrq_u8(vceqq_u8(block, space), controls);
        // Pack the comparison lanes into four bits each in little-endian order.
        const auto nibbles = vshrn_n_u16(vreinterpretq_u16_u8(spaces), kBitsPerLane);
        const auto mask = vget_lane_u64(vreinterpret_u64_u8(nibbles), 0);
        if (mask != std::numeric_limits<std::uint64_t>::max()) {
            return offset + static_cast<std::size_t>(std::countr_one(mask)) / kBitsPerLane;
        }
    }
#endif
    while (offset < input.size()) {
        const char byte = input[offset];
        if (byte != ' ' && (byte < '\t' || byte > '\r')) {
            break;
        }
        ++offset;
    }
    return offset;
}

} // namespace glifistore::platform
