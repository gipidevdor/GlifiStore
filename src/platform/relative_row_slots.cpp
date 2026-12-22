// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/relative_row_slots.hpp"

#include "storage/paged/rows.hpp"
#include "storage/paged/wire_fields.hpp"

#include <algorithm>
#include <limits>

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
#include <arm_neon.h>
#endif

namespace glifistore::storage::detail {
namespace {

constexpr auto kSlotBytes = paged::kRelativeRowPageSlotBytes;
constexpr auto kHeaderBytes = paged::kRelativeRowPageHeaderBytes;
constexpr auto kMaximumWord = std::numeric_limits<std::uint16_t>::max();
static_assert(kSlotBytes == 6 && paged::kPagePayloadBytes <= kMaximumWord);

struct CheckedPrefix {
    std::size_t extent;
    std::int32_t difference = -1;
};

/// Consume complete slots from an admitted span without exceeding its payload extent.
bool scan_scalar_slots(std::span<const std::byte> slots, std::uint16_t max_difference, std::size_t body_size,
                       CheckedPrefix& prefix) noexcept {
    for (; !slots.empty(); slots = slots.subspan(kSlotBytes)) {
        const auto difference = paged::wire_fields::get<std::uint16_t>(slots, 0);
        const auto offset = paged::wire_fields::get<std::uint16_t>(slots, 2);
        const auto length = paged::wire_fields::get<std::uint16_t>(slots, 4);
        if (difference <= prefix.difference || difference > max_difference || offset != prefix.extent ||
            length == 0 || length > paged::kMaxInlineRowBytes || length > body_size - prefix.extent) {
            return false;
        }
        prefix.extent += length;
        prefix.difference = difference;
    }
    return true;
}

template <bool Native>
std::optional<std::size_t> validate_slots(std::span<const std::byte> slots, std::uint64_t first_row,
                                          std::size_t body_size) noexcept {
    if (slots.empty() || slots.size() % kSlotBytes != 0 ||
        slots.size() / kSlotBytes > paged::kMaxRowPageSlots || first_row == 0 ||
        body_size > paged::kPagePayloadBytes || body_size < kHeaderBytes ||
        slots.size() / kSlotBytes > (body_size - kHeaderBytes) / (kSlotBytes + 1) ||
        paged::wire_fields::get<std::uint16_t>(slots, 0) != 0) {
        return std::nullopt;
    }
    const auto max_difference = static_cast<std::uint16_t>(
        std::min<std::uint64_t>(kMaximumWord, std::numeric_limits<std::uint64_t>::max() - first_row));
    CheckedPrefix prefix{kHeaderBytes + slots.size()};
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    constexpr std::size_t kGroupBytes = 8 * kSlotBytes;
    if constexpr (Native) {
        if (slots.size() >= kGroupBytes + kSlotBytes) {
            if (!scan_scalar_slots(slots.first(kSlotBytes), max_difference, body_size, prefix)) {
                return std::nullopt;
            }
            slots = slots.subspan(kSlotBytes);
            // Read only complete 48-byte groups through byte pointers. The lookup indices recover
            // eight canonical little-endian words per field without alignment or typed alias assumptions.
            const auto indices =
                vcombine_u8(vcreate_u8(0x1312'0d0c'0706'0100ULL), vcreate_u8(0x2b2a'2524'1f1e'1918ULL));
            const auto offset_indices = vaddq_u8(indices, vdupq_n_u8(2));
            const auto length_indices = vaddq_u8(indices, vdupq_n_u8(4));
            const auto difference_limit = vdupq_n_u16(max_difference);
            const auto body_limit = vdupq_n_u16(static_cast<std::uint16_t>(body_size));
            const auto length_limit = vdupq_n_u16(static_cast<std::uint16_t>(paged::kMaxInlineRowBytes));
            const auto zero = vdupq_n_u16(0);
            auto previous_differences = zero; // The initial scalar difference is exactly zero.
            auto previous_ends = vdupq_n_u16(static_cast<std::uint16_t>(prefix.extent));
            do {
                const auto bytes = vld1q_u8_x3(reinterpret_cast<const unsigned char*>(slots.data()));
                const auto differences = vreinterpretq_u16_u8(vqtbl3q_u8(bytes, indices));
                const auto offsets = vreinterpretq_u16_u8(vqtbl3q_u8(bytes, offset_indices));
                const auto lengths = vreinterpretq_u16_u8(vqtbl3q_u8(bytes, length_indices));
                const auto predecessors = vextq_u16(previous_differences, differences, 7);
                // Saturating subtraction yields zero for a coordinate beyond the body. A positive
                // checked length cannot fit there. Admitted sums are bounded by body_limit.
                const auto remaining = vqsubq_u16(body_limit, offsets);
                auto invalid = vorrq_u16(vceqq_u16(lengths, zero), vcgtq_u16(lengths, remaining));
                invalid = vorrq_u16(invalid, vcgtq_u16(lengths, length_limit));
                invalid = vorrq_u16(invalid, vcgtq_u16(differences, difference_limit));
                invalid = vorrq_u16(invalid, vcleq_u16(differences, predecessors));
                if (vmaxvq_u16(invalid) != 0) {
                    return std::nullopt;
                }
                const auto ends = vaddq_u16(offsets, lengths);
                if (vmaxvq_u16(veorq_u16(offsets, vextq_u16(previous_ends, ends, 7))) != 0) {
                    return std::nullopt;
                }
                previous_differences = differences;
                previous_ends = ends;
                slots = slots.subspan(kGroupBytes);
            } while (slots.size() >= kGroupBytes);
            prefix.difference = vgetq_lane_u16(previous_differences, 7);
            prefix.extent = vgetq_lane_u16(previous_ends, 7);
        }
    }
#endif
    if (!scan_scalar_slots(slots, max_difference, body_size, prefix)) {
        return std::nullopt;
    }
    return prefix.extent;
}

} // namespace

std::optional<std::size_t> validate_relative_row_slots(std::span<const std::byte> slots,
                                                       std::uint64_t first_row,
                                                       std::size_t body_size) noexcept {
    return validate_slots<true>(slots, first_row, body_size);
}

std::optional<std::size_t> validate_relative_row_slots_scalar(std::span<const std::byte> slots,
                                                              std::uint64_t first_row,
                                                              std::size_t body_size) noexcept {
    return validate_slots<false>(slots, first_row, body_size);
}

} // namespace glifistore::storage::detail
