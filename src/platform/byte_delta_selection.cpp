// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/column/byte_delta_selection.hpp"

#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <array>
#include <utility>

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
#include <arm_neon.h>
#include <cstring>
#endif

namespace glifistore::storage::detail {

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
namespace {

/// Compare unsigned lanes inclusively and reduce matching lane weights into one row mask.
template <core::UnsignedInteger T>
[[nodiscard]] std::uint64_t select_vector(uint8x16_t bytes, T lower, T upper) noexcept {
    if constexpr (std::same_as<T, std::uint8_t>) {
        const auto matches = vandq_u8(vcgeq_u8(bytes, vdupq_n_u8(lower)), vcleq_u8(bytes, vdupq_n_u8(upper)));
        const auto weights = vcreate_u8(0x8040'2010'0804'0201ULL);
        const auto low = vaddv_u8(vand_u8(vget_low_u8(matches), weights));
        const auto high = vaddv_u8(vand_u8(vget_high_u8(matches), weights));
        return low | (static_cast<std::uint64_t>(high) << 8);
    } else if constexpr (std::same_as<T, std::uint16_t>) {
        const auto lanes = vreinterpretq_u16_u8(bytes);
        const auto matches =
            vandq_u16(vcgeq_u16(lanes, vdupq_n_u16(lower)), vcleq_u16(lanes, vdupq_n_u16(upper)));
        return vaddvq_u16(vandq_u16(matches, vmovl_u8(vcreate_u8(0x8040'2010'0804'0201ULL))));
    } else if constexpr (std::same_as<T, std::uint32_t>) {
        const auto lanes = vreinterpretq_u32_u8(bytes);
        const auto matches =
            vandq_u32(vcgeq_u32(lanes, vdupq_n_u32(lower)), vcleq_u32(lanes, vdupq_n_u32(upper)));
        return vaddvq_u32(vandq_u32(matches, vmovl_u16(vcreate_u16(0x0008'0004'0002'0001ULL))));
    } else {
        static_assert(std::same_as<T, std::uint64_t>);
        const auto lanes = vreinterpretq_u64_u8(bytes);
        const auto matches =
            vandq_u64(vcgeq_u64(lanes, vdupq_n_u64(lower)), vcleq_u64(lanes, vdupq_n_u64(upper)));
        return vaddvq_u64(vandq_u64(matches, vmovl_u32(vcreate_u32(0x0000'0002'0000'0001ULL))));
    }
}

/// Consume complete vector loads before decoding the scalar tail into the same mask.
template <core::UnsignedInteger T>
[[nodiscard]] std::uint64_t select_word(std::span<const std::byte> bytes, T lower, T upper) noexcept {
    std::uint64_t mask = 0;
    std::size_t row = 0;
    constexpr std::size_t kVectorBytes = 16;
    while (bytes.size() >= kVectorBytes) {
        const auto lanes = vld1q_u8(reinterpret_cast<const unsigned char*>(bytes.data()));
        mask |= select_vector(lanes, lower, upper) << row;
        bytes = bytes.subspan(kVectorBytes);
        row += kVectorBytes / sizeof(T);
    }
    while (!bytes.empty()) {
        const auto delta = core::read_le<T>(bytes.template first<sizeof(T)>());
        const auto matched =
            static_cast<std::uint64_t>(lower <= delta) & static_cast<std::uint64_t>(delta <= upper);
        mask |= matched << row;
        bytes = bytes.subspan(sizeof(T));
        ++row;
    }
    return mask;
}

/// Partition encoded deltas into at most 64 admitted rows per selection word.
template <core::UnsignedInteger T>
[[nodiscard]] BigintBlockSelection select_words(std::span<const std::byte> bytes, std::uint64_t lower,
                                                std::uint64_t upper) noexcept {
    BigintBlockSelection selection{};
    for (std::size_t word = 0; !bytes.empty(); ++word) {
        const auto length = std::min(bytes.size(), 64 * sizeof(T));
        selection[word] = select_word(bytes.first(length), static_cast<T>(lower), static_cast<T>(upper));
        bytes = bytes.subspan(length);
    }
    return selection;
}

/// Deinterleave adjacent byte flags and pack the second flag group above the first.
template <int Bits> [[nodiscard]] uint8x8_t pack_pairs(uint8x8_t low, uint8x8_t high) noexcept {
    return vsli_n_u8(vuzp1_u8(low, high), vuzp2_u8(low, high), Bits);
}

/// Construct a lookup from each nibble value to its matching delta bits.
template <unsigned Width>
    requires(Width == 2 || Width == 4)
[[nodiscard]] uint8x16_t nibble_matches(std::uint8_t lower, std::uint8_t upper) noexcept {
    constexpr std::array<std::uint8_t, 16> deltas{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    const auto nibbles = vld1q_u8(deltas.data());
    const auto start = vdupq_n_u8(lower);
    const auto length = vdupq_n_u8(static_cast<std::uint8_t>(upper - lower));
    const auto in_range = [&](uint8x16_t values) noexcept {
        return vcleq_u8(vsubq_u8(values, start), length);
    };
    if constexpr (Width == 2) {
        const auto first = vandq_u8(in_range(vandq_u8(nibbles, vdupq_n_u8(3))), vdupq_n_u8(1));
        const auto second = vandq_u8(in_range(vshrq_n_u8(nibbles, 2)), vdupq_n_u8(2));
        return vorrq_u8(first, second);
    } else {
        return vandq_u8(in_range(nibbles), vdupq_n_u8(1));
    }
}

/// Look up both nibbles per byte and pack their flag bits in input order.
template <unsigned Width>
    requires(Width == 2 || Width == 4)
[[nodiscard]] std::uint64_t select_subbyte_vector(uint8x16_t bytes, uint8x16_t table) noexcept {
    const auto lower = vqtbl1q_u8(table, vandq_u8(bytes, vdupq_n_u8(15)));
    const auto upper = vqtbl1q_u8(table, vshrq_n_u8(bytes, 4));
    const auto matches = vorrq_u8(lower, vshlq_n_u8(upper, 4 / Width));
    const auto pairs = pack_pairs<8 / Width>(vget_low_u8(matches), vget_high_u8(matches));
    if constexpr (Width == 2) {
        return vget_lane_u64(vreinterpret_u64_u8(pairs), 0);
    } else {
        const auto packed = pack_pairs<4>(pairs, pairs);
        return vget_lane_u32(vreinterpret_u32_u8(packed), 0);
    }
}

/// Use nibble lookups for complete vectors and extract the admitted partial byte tail.
template <unsigned Width>
    requires(Width == 2 || Width == 4)
[[nodiscard]] BigintBlockSelection select_packed_words(std::span<const std::byte> bytes, std::size_t rows,
                                                       std::uint8_t lower, std::uint8_t upper) noexcept {
    constexpr std::size_t kDeltasPerByte = 8 / Width;
    constexpr std::size_t kVectorRows = 16 * kDeltasPerByte;
    constexpr auto kDeltaMask = (1U << Width) - 1;
    const auto table = nibble_matches<Width>(lower, upper);
    const auto length = static_cast<unsigned>(upper - lower);
    BigintBlockSelection selection{};
    for (std::size_t word = 0; rows != 0; ++word) {
        const auto word_rows = std::min(rows, std::size_t{64});
        std::size_t row = 0;
        std::uint64_t flags = 0;
        for (; word_rows - row >= kVectorRows; row += kVectorRows) {
            const auto* data = reinterpret_cast<const unsigned char*>(bytes.data() + row / kDeltasPerByte);
            flags |= select_subbyte_vector<Width>(vld1q_u8(data), table) << row;
        }
        for (; row < word_rows; ++row) {
            const auto byte = std::to_integer<unsigned>(bytes[row / kDeltasPerByte]);
            const auto delta = (byte >> ((row % kDeltasPerByte) * Width)) & kDeltaMask;
            flags |= static_cast<std::uint64_t>(delta - lower <= length) << row;
        }
        selection[word] = flags;
        bytes = bytes.subspan((word_rows + kDeltasPerByte - 1) / kDeltasPerByte);
        rows -= word_rows;
    }
    return selection;
}

struct SplitByteLanes {
    std::array<std::uint8_t, kSplitDeltaVectorRows> byte;
    std::array<std::int8_t, kSplitDeltaVectorRows> right;
    std::array<std::int8_t, kSplitDeltaVectorRows> left;
};

/// Precompute byte gathers and shifts for lanes whose deltas cross byte boundaries.
consteval SplitByteLanes split_byte_lanes(unsigned width) noexcept {
    SplitByteLanes plan{};
    for (std::size_t row = 0; row < kSplitDeltaVectorRows; ++row) {
        const auto start = row * width;
        const auto shift = static_cast<std::int8_t>(start % 8);
        plan.byte[row] = static_cast<std::uint8_t>(start / 8);
        plan.right[row] = static_cast<std::int8_t>(-shift);
        plan.left[row] = static_cast<std::int8_t>(8 - shift);
    }
    return plan;
}

/// Gather split-byte lanes from bounded vector loads, then decode the scalar tail.
template <unsigned Width>
    requires(Width == 3 || Width == 5 || Width == 6 || Width == 7)
[[nodiscard]] BigintBlockSelection select_split_words(std::span<const std::byte> bytes, std::size_t rows,
                                                      std::uint8_t lower, std::uint8_t upper) noexcept {
    constexpr auto plan = split_byte_lanes(Width);
    constexpr auto kDeltaMask = (1U << Width) - 1;
    constexpr std::size_t kGroupBytes = kSplitDeltaVectorRows * Width / 8;
    const auto index = vld1q_u8(plan.byte.data());
    const auto next = vaddq_u8(index, vdupq_n_u8(1));
    const auto right = vld1q_s8(plan.right.data());
    const auto left = vld1q_s8(plan.left.data());
    const auto mask = vdupq_n_u8(kDeltaMask);
    BigintBlockSelection selection{};
    std::size_t row = 0;
    for (; rows - row >= kSplitDeltaVectorRows; row += kSplitDeltaVectorRows) {
        uint8x16_t packed{};
        std::memcpy(&packed, bytes.data() + row * Width / 8, kGroupBytes);
        const auto low = vshlq_u8(vqtbl1q_u8(packed, index), right);
        const auto high = vshlq_u8(vqtbl1q_u8(packed, next), left);
        const auto deltas = vandq_u8(vorrq_u8(low, high), mask);
        selection[row / 64] |= select_vector(deltas, lower, upper) << (row % 64);
    }
    const auto extent = static_cast<unsigned>(upper - lower);
    for (; row < rows; ++row) {
        const auto start = row * Width;
        const auto shift = start % 8;
        auto value = std::to_integer<unsigned>(bytes[start / 8]);
        if (Width > 8 - shift) {
            value |= std::to_integer<unsigned>(bytes[start / 8 + 1]) << 8;
        }
        const auto delta = (value >> shift) & kDeltaMask;
        selection[row / 64] |= static_cast<std::uint64_t>(delta - lower <= extent) << (row % 64);
    }
    return selection;
}

} // namespace

/// Select the unsigned lane type for the admitted whole-byte delta widths.
std::optional<BigintBlockSelection> select_byte_deltas(std::span<const std::byte> bytes, unsigned width_bytes,
                                                       std::uint64_t lower, std::uint64_t upper) noexcept {
    switch (width_bytes) {
    case 1:
        return select_words<std::uint8_t>(bytes, lower, upper);
    case 2:
        return select_words<std::uint16_t>(bytes, lower, upper);
    case 4:
        return select_words<std::uint32_t>(bytes, lower, upper);
    case 8:
        return select_words<std::uint64_t>(bytes, lower, upper);
    }
    std::unreachable();
}

/// Dispatch two- or four-bit aligned deltas to their nibble lookup.
std::optional<BigintBlockSelection> select_subbyte_deltas(std::span<const std::byte> bytes, std::size_t rows,
                                                          unsigned width_bits, std::uint8_t lower,
                                                          std::uint8_t upper) noexcept {
    return width_bits == 2 ? select_packed_words<2>(bytes, rows, lower, upper)
                           : select_packed_words<4>(bytes, rows, lower, upper);
}

/// Dispatch an admitted split width to its compile-time byte gather plan.
std::optional<BigintBlockSelection> select_split_byte_deltas(std::span<const std::byte> bytes,
                                                             std::size_t rows, unsigned width,
                                                             std::uint8_t lower,
                                                             std::uint8_t upper) noexcept {
    switch (width) {
    case 3:
        return select_split_words<3>(bytes, rows, lower, upper);
    case 5:
        return select_split_words<5>(bytes, rows, lower, upper);
    case 6:
        return select_split_words<6>(bytes, rows, lower, upper);
    case 7:
        return select_split_words<7>(bytes, rows, lower, upper);
    }
    std::unreachable();
}
#else
/// Request the reference path when native whole-byte selection is unavailable.
std::optional<BigintBlockSelection> select_byte_deltas(std::span<const std::byte>, unsigned, std::uint64_t,
                                                       std::uint64_t) noexcept {
    return std::nullopt;
}

/// Request the reference path when native nibble selection is unavailable.
std::optional<BigintBlockSelection> select_subbyte_deltas(std::span<const std::byte>, std::size_t, unsigned,
                                                          std::uint8_t, std::uint8_t) noexcept {
    return std::nullopt;
}

/// Request the reference path when native split-width selection is unavailable.
std::optional<BigintBlockSelection> select_split_byte_deltas(std::span<const std::byte>, std::size_t,
                                                             unsigned, std::uint8_t, std::uint8_t) noexcept {
    return std::nullopt;
}
#endif

} // namespace glifistore::storage::detail
