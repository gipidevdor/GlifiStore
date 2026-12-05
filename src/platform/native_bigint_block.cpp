// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/native_bigint_block.hpp"

#include "glifistore/core/codec.hpp"
#include "platform/target.hpp"

#include <bit>
#include <cassert>

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
#include <arm_neon.h>
#endif

namespace glifistore::platform {

std::size_t decode_tagged_bigint_prefix(std::span<const std::byte> bytes, std::span<std::int64_t> cells,
                                        std::byte tag) noexcept {
    constexpr std::size_t cell_bytes = 1 + sizeof(std::int64_t);
    assert(bytes.size() / cell_bytes == cells.size() && bytes.size() % cell_bytes == 0);
    std::size_t valid = 0;
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    constexpr std::size_t tile_cells = 4;
    const uint8x8_t tags{0, 9, 18, 27, 0, 9, 18, 27};
    const uint8x16_t first_pair{1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15, 16, 17};
    const uint8x16_t second_pair{19, 20, 21, 22, 23, 24, 25, 26, 40, 41, 42, 43, 44, 45, 46, 47};
    const auto tag_word = std::to_integer<std::uint32_t>(tag) * 0x01010101U;
    for (; cells.size() - valid >= tile_cells; valid += tile_cells) {
        const auto* source = reinterpret_cast<const unsigned char*>(bytes.data()) + valid * cell_bytes;
        // The last load ends at byte 35, exactly at the end of the admitted four-cell tile.
        const uint8x16x3_t tile{{vld1q_u8(source), vld1q_u8(source + 16), vld1q_u8(source + 20)}};
        if (vget_lane_u32(vreinterpret_u32_u8(vqtbl3_u8(tile, tags)), 0) != tag_word) {
            break;
        }
        vst1q_s64(cells.data() + valid, vreinterpretq_s64_u8(vqtbl3q_u8(tile, first_pair)));
        vst1q_s64(cells.data() + valid + 2, vreinterpretq_s64_u8(vqtbl3q_u8(tile, second_pair)));
    }
#endif
    // Report the exact first mismatched tag and leave the rejected suffix untouched.
    for (; valid < cells.size(); ++valid) {
        const auto cell = bytes.subspan(valid * cell_bytes).first<cell_bytes>();
        if (cell.front() != tag) {
            break;
        }
        cells[valid] = std::bit_cast<std::int64_t>(core::read_le<std::uint64_t>(cell.subspan<1>()));
    }
    return valid;
}

} // namespace glifistore::platform
