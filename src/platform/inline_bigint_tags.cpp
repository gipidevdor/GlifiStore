// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/inline_bigint_tags.hpp"

#include "storage/paged/row_values.hpp"
#include "storage/paged/wire_fields.hpp"

#include <bit>
#include <cstdint>
#include <utility>

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
#include <arm_neon.h>
#endif

namespace glifistore::storage::detail {

bool matches_inline_bigint_tags(std::span<const std::byte> bytes, std::byte tag) noexcept {
    constexpr auto kStride = paged::kInlineBigintCellBytes;
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    constexpr std::size_t kGroupCells = 8;
    constexpr auto kGroupBytes = kGroupCells * kStride;
    static_assert(kStride == 9 && 64 <= kGroupBytes);
    if (bytes.size() >= kGroupBytes) {
        // The eight tags are at 0, 9, ..., 63 in the complete 64-byte load.
        const auto offsets = vcreate_u8(0x3f36'2d24'1b12'0900ULL);
        const auto expected = vdup_n_u8(std::to_integer<std::uint8_t>(tag));
        auto differences = vdup_n_u8(0);
        do {
            const auto payload = vld1q_u8_x4(reinterpret_cast<const unsigned char*>(bytes.data()));
            const auto tags = vqtbl4_u8(payload, offsets);
            differences = vorr_u8(differences, veor_u8(tags, expected));
            bytes = bytes.subspan(kGroupBytes);
        } while (bytes.size() >= kGroupBytes);
        if (vmaxv_u8(differences) != 0) {
            return false;
        }
    }
#endif
    for (; bytes.size() >= kStride; bytes = bytes.subspan(kStride)) {
        if (bytes.front() != tag) {
            return false;
        }
    }
    return bytes.empty();
}

bool encode_compact_bigint_lanes(std::span<const std::int64_t> values, std::span<std::byte> bytes) noexcept {
    constexpr auto width = sizeof(std::uint32_t);
    if (bytes.size() % width != 0 || bytes.size() / width != values.size()) {
        return false;
    }
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    while (values.size() >= 2) {
        const auto input = vld1q_s64(values.data());
        const auto narrow = vmovn_s64(input);
        const auto matched = vceqq_s64(input, vmovl_s32(narrow));
        if (vminvq_u32(vreinterpretq_u32_u64(matched)) == 0) {
            return false;
        }
        // The native little-endian byte lanes are the canonical wire words.
        vst1_u8(reinterpret_cast<unsigned char*>(bytes.data()), vreinterpret_u8_s32(narrow));
        values = values.subspan(2);
        bytes = bytes.subspan(2 * width);
    }
#endif
    for (const auto value : values) {
        if (!std::in_range<std::int32_t>(value)) {
            return false;
        }
        paged::wire_fields::put(bytes, std::bit_cast<std::uint32_t>(static_cast<std::int32_t>(value)));
        bytes = bytes.subspan(width);
    }
    return true;
}

bool decode_compact_bigint_lanes(std::span<const std::byte> bytes, std::span<std::int64_t> values) noexcept {
    constexpr auto width = sizeof(std::uint32_t);
    if (bytes.size() % width != 0 || bytes.size() / width != values.size()) {
        return false;
    }
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    while (values.size() >= 4) {
        const auto lanes =
            vreinterpretq_s32_u8(vld1q_u8(reinterpret_cast<const unsigned char*>(bytes.data())));
        vst1q_s64(values.data(), vmovl_s32(vget_low_s32(lanes)));
        vst1q_s64(values.data() + 2, vmovl_s32(vget_high_s32(lanes)));
        bytes = bytes.subspan(4 * width);
        values = values.subspan(4);
    }
#endif
    for (auto& value : values) {
        value = std::bit_cast<std::int32_t>(paged::wire_fields::get<std::uint32_t>(bytes, 0));
        bytes = bytes.subspan(width);
    }
    return true;
}

namespace {

constexpr auto kNarrowWordBytes = sizeof(std::uint16_t);

/// Store one admitted wire word or the sole exceptional value in encounter
/// order.
bool write_narrow_lane(std::int64_t value, std::size_t ordinal, std::span<std::byte> bytes,
                       ExceptionalBigintLane& exceptional) noexcept {
    if (std::in_range<std::int16_t>(value)) {
        paged::wire_fields::put(bytes, std::bit_cast<std::uint16_t>(static_cast<std::int16_t>(value)));
        return true;
    }
    if (exceptional.ordinal != 0) {
        return false;
    }
    exceptional = {ordinal, value};
    paged::wire_fields::put(bytes, std::uint16_t{0});
    return true;
}

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
/// Publish all four detached words only when each lane round-trips exactly.
bool write_narrow_group(int64x2_t first, int64x2_t second, std::span<std::byte> bytes) noexcept {
    const auto narrow = vmovn_s32(vcombine_s32(vmovn_s64(first), vmovn_s64(second)));
    const auto widened = vmovl_s16(narrow);
    const auto first_match = vceqq_s64(first, vmovl_s32(vget_low_s32(widened)));
    const auto second_match = vceqq_s64(second, vmovl_s32(vget_high_s32(widened)));
    if (vminvq_u32(vreinterpretq_u32_u64(vandq_u64(first_match, second_match))) != 0) {
        vst1_u8(reinterpret_cast<unsigned char*>(bytes.data()), vreinterpret_u8_s16(narrow));
        return true;
    }
    return false;
}
#endif

} // namespace

std::optional<ExceptionalBigintLane> encode_narrow_bigint_lanes(std::span<const std::int64_t> values,
                                                                std::span<std::byte> bytes) noexcept {
    if (bytes.size() % kNarrowWordBytes != 0 || bytes.size() / kNarrowWordBytes != values.size()) {
        return std::nullopt;
    }
    ExceptionalBigintLane exceptional;
    std::size_t ordinal = 1;
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    while (values.size() >= 4) {
        const auto first = vld1q_s64(values.data());
        const auto second = vld1q_s64(values.data() + 2);
        if (write_narrow_group(first, second, bytes)) {
            ordinal += 4;
        } else {
            for (std::size_t lane = 0; lane < 4; ++lane) {
                if (!write_narrow_lane(values[lane], ordinal++, bytes.subspan(lane * kNarrowWordBytes),
                                       exceptional)) {
                    return std::nullopt;
                }
            }
        }
        values = values.subspan(4);
        bytes = bytes.subspan(4 * kNarrowWordBytes);
    }
#endif
    for (const auto value : values) {
        if (!write_narrow_lane(value, ordinal++, bytes, exceptional)) {
            return std::nullopt;
        }
        bytes = bytes.subspan(kNarrowWordBytes);
    }
    return exceptional;
}

std::optional<ExceptionalBigintLane> encode_narrow_bigint_tagged_lanes(std::span<const std::byte> cells,
                                                                       std::span<std::byte> bytes) noexcept {
    constexpr auto stride = paged::kInlineBigintCellBytes;
    if (cells.size() % stride != 0 || bytes.size() % kNarrowWordBytes != 0 ||
        cells.size() / stride != bytes.size() / kNarrowWordBytes) {
        return std::nullopt;
    }
    ExceptionalBigintLane exceptional;
    std::size_t ordinal = 1;
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    static_assert(stride == sizeof(std::uint64_t) + 1);
    if (cells.size() >= 8 * stride) {
        while (cells.size() >= 4 * stride) {
            // Each unaligned load covers only its own eight payload bytes, including
            // the last lane.
            const auto word = [cells](std::size_t lane) {
                return vcreate_s64(paged::wire_fields::get<std::uint64_t>(cells, lane * stride + 1));
            };
            const auto first = vcombine_s64(word(0), word(1));
            const auto second = vcombine_s64(word(2), word(3));
            if (write_narrow_group(first, second, bytes)) {
                ordinal += 4;
            } else {
                // The exceptional ordinal is global, including when a prior group
                // retained it.
                for (std::size_t lane = 0; lane < 4; ++lane) {
                    if (!write_narrow_lane(vget_lane_s64(word(lane), 0), ordinal++,
                                           bytes.subspan(lane * kNarrowWordBytes), exceptional)) {
                        return std::nullopt;
                    }
                }
            }
            cells = cells.subspan(4 * stride);
            bytes = bytes.subspan(4 * kNarrowWordBytes);
        }
    }
#endif
    for (; !cells.empty(); cells = cells.subspan(stride)) {
        const auto value = std::bit_cast<std::int64_t>(paged::wire_fields::get<std::uint64_t>(cells, 1));
        if (!write_narrow_lane(value, ordinal++, bytes, exceptional)) {
            return std::nullopt;
        }
        bytes = bytes.subspan(kNarrowWordBytes);
    }
    return exceptional;
}

bool decode_narrow_bigint_lanes(std::span<const std::byte> bytes, std::span<std::int64_t> values) noexcept {
    if (bytes.size() % kNarrowWordBytes != 0 || bytes.size() / kNarrowWordBytes != values.size()) {
        return false;
    }
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    while (values.size() >= 8) {
        const auto lanes =
            vreinterpretq_s16_u8(vld1q_u8(reinterpret_cast<const unsigned char*>(bytes.data())));
        const auto first = vmovl_s16(vget_low_s16(lanes));
        const auto second = vmovl_s16(vget_high_s16(lanes));
        vst1q_s64(values.data(), vmovl_s32(vget_low_s32(first)));
        vst1q_s64(values.data() + 2, vmovl_s32(vget_high_s32(first)));
        vst1q_s64(values.data() + 4, vmovl_s32(vget_low_s32(second)));
        vst1q_s64(values.data() + 6, vmovl_s32(vget_high_s32(second)));
        bytes = bytes.subspan(8 * kNarrowWordBytes);
        values = values.subspan(8);
    }
#endif
    for (auto& value : values) {
        value = std::bit_cast<std::int16_t>(paged::wire_fields::get<std::uint16_t>(bytes, 0));
        bytes = bytes.subspan(kNarrowWordBytes);
    }
    return true;
}

} // namespace glifistore::storage::detail
