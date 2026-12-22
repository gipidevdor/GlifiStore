// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/primary_bigint_slots.hpp"

#include "storage/paged/primary_index.hpp"
#include "storage/paged/wire_fields.hpp"

#include <bit>
#include <cstdint>
#include <limits>

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
#include <arm_neon.h>
#endif

namespace glifistore::storage::detail {
namespace {

using paged::wire_fields::get;
constexpr std::size_t kKeyBytes = sizeof(std::int64_t);
constexpr std::uint32_t kLengthWord = static_cast<std::uint32_t>(kKeyBytes) << 16;
static_assert(paged::kPagePayloadBytes <= std::numeric_limits<std::uint16_t>::max());
static_assert(paged::kPrimaryIndexLeafSlotBytes == 12 && paged::kPrimaryIndexBranchSlotBytes == 20);

struct CheckedPrefix {
    std::span<const std::byte> slots;
    std::span<const std::byte> keys;
    std::uint32_t offset;
    std::int64_t previous;
};

/// Decode one signed canonical key without relying on aligned typed aliasing.
[[nodiscard]] std::int64_t signed_key(std::span<const std::byte> bytes) noexcept {
    return std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, 0));
}

template <bool Leaf>
constexpr std::size_t kSlotBytes =
    Leaf ? paged::kPrimaryIndexLeafSlotBytes : paged::kPrimaryIndexBranchSlotBytes;

/// Check the exact packed offset and length word and the role-specific target.
template <bool Leaf>
[[nodiscard]] bool valid_slot(std::span<const std::byte> slot, std::uint32_t offset,
                              paged::PageRef parent) noexcept {
    const auto id = get<std::uint64_t>(slot, 4);
    if (get<std::uint32_t>(slot, 0) != (kLengthWord | offset) || id == 0) {
        return false;
    }
    if constexpr (!Leaf) {
        const auto birth = get<std::uint64_t>(slot, 12);
        return id <= paged::kMaxPageId && id != parent.id && birth != 0 && birth <= parent.birth;
    }
    return true;
}

/// Advance only within a complete admitted slot/key prefix.
template <bool Leaf> void advance(CheckedPrefix& prefix, std::size_t count) noexcept {
    prefix.slots = prefix.slots.subspan(count * kSlotBytes<Leaf>);
    prefix.keys = prefix.keys.subspan(count * kKeyBytes);
    prefix.offset += static_cast<std::uint32_t>(count * kKeyBytes);
}

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
/// Recover two little-endian signed key lanes from a checked complete key span.
[[nodiscard]] int64x2_t load_keys(std::span<const std::byte> keys) noexcept {
    return vreinterpretq_s64_u8(vld1q_u8(reinterpret_cast<const unsigned char*>(keys.data())));
}

/// Reduce a lane mask without depending on unsupported 64-bit horizontal max.
[[nodiscard]] bool invalid_lanes(uint64x2_t mask) noexcept {
    return vmaxvq_u32(vreinterpretq_u32_u64(mask)) != 0;
}

/// Four complete 12-byte leaf slots fit three native byte vectors. Each key
/// pair is contiguous and compared with its predecessor, including the last
/// key of the preceding group.
[[nodiscard]] bool validate_leaf_groups(CheckedPrefix& prefix) noexcept {
    constexpr std::size_t kGroup = 4;
    const auto word_indices =
        vcombine_u8(vcreate_u8(0x0f0e'0d0c'0302'0100ULL), vcreate_u8(0x2726'2524'1b1a'1918ULL));
    const auto first_id_indices =
        vcombine_u8(vcreate_u8(0x0b0a'0908'0706'0504ULL), vcreate_u8(0x1716'1514'1312'1110ULL));
    const auto next_id_indices =
        vcombine_u8(vcreate_u8(0x2322'2120'1f1e'1d1cULL), vcreate_u8(0x2f2e'2d2c'2b2a'2928ULL));
    const auto steps =
        vcombine_u32(vcreate_u32(0x0000'0008'0000'0000ULL), vcreate_u32(0x0000'0018'0000'0010ULL));
    const auto zero = vdupq_n_u64(0);
    auto previous = vdupq_n_s64(prefix.previous);
    while (prefix.slots.size() >= kGroup * kSlotBytes<true>) {
        const auto bytes = vld1q_u8_x3(reinterpret_cast<const unsigned char*>(prefix.slots.data()));
        const auto words = vreinterpretq_u32_u8(vqtbl3q_u8(bytes, word_indices));
        const auto expected = vaddq_u32(vdupq_n_u32(kLengthWord | prefix.offset), steps);
        auto invalid = vreinterpretq_u64_u32(veorq_u32(words, expected));
        invalid =
            vorrq_u64(invalid, vceqq_u64(vreinterpretq_u64_u8(vqtbl3q_u8(bytes, first_id_indices)), zero));
        invalid =
            vorrq_u64(invalid, vceqq_u64(vreinterpretq_u64_u8(vqtbl3q_u8(bytes, next_id_indices)), zero));
        const auto first = load_keys(prefix.keys);
        const auto second = load_keys(prefix.keys.subspan(2 * kKeyBytes));
        invalid = vorrq_u64(invalid, vcleq_s64(first, vextq_s64(previous, first, 1)));
        invalid = vorrq_u64(invalid, vcleq_s64(second, vextq_s64(first, second, 1)));
        if (invalid_lanes(invalid)) {
            return false;
        }
        previous = second;
        advance<true>(prefix, kGroup);
    }
    prefix.previous = vgetq_lane_s64(previous, 1);
    return true;
}
#endif

template <bool Leaf, bool Native>
[[nodiscard]] bool validate_body(std::span<const std::byte> body, std::size_t count,
                                 paged::PageRef parent) noexcept {
    constexpr auto header = paged::kPrimaryIndexHeaderBytes;
    constexpr auto entry_bytes = kSlotBytes<Leaf> + kKeyBytes;
    if (count < (Leaf ? 1U : 2U) || count > (paged::kPagePayloadBytes - header) / entry_bytes ||
        body.size() != header + count * entry_bytes) {
        return false;
    }
    const auto key_offset = header + count * kSlotBytes<Leaf>;
    CheckedPrefix prefix{body.subspan(header, count * kSlotBytes<Leaf>), body.subspan(key_offset),
                         static_cast<std::uint32_t>(key_offset), signed_key(body.subspan(key_offset))};
    // The first key has no predecessor, so even INT64_MIN is admissible.
    if (!valid_slot<Leaf>(prefix.slots, prefix.offset, parent)) {
        return false;
    }
    advance<Leaf>(prefix, 1);
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    if constexpr (Native && Leaf) {
        if (!validate_leaf_groups(prefix)) {
            return false;
        }
    }
#endif
    while (!prefix.slots.empty()) {
        const auto key = signed_key(prefix.keys);
        if (!valid_slot<Leaf>(prefix.slots, prefix.offset, parent) || key <= prefix.previous) {
            return false;
        }
        prefix.previous = key;
        advance<Leaf>(prefix, 1);
    }
    return true;
}

} // namespace

bool validate_primary_bigint_slots(std::span<const std::byte> body, std::size_t count, bool leaf,
                                   paged::PageRef ref) noexcept {
    if (!leaf) {
        return validate_body<false, false>(body, count, ref);
    }
    return count >= 5 ? validate_body<true, true>(body, count, ref)
                      : validate_body<true, false>(body, count, ref);
}

bool validate_primary_bigint_slots_scalar(std::span<const std::byte> body, std::size_t count, bool leaf,
                                          paged::PageRef ref) noexcept {
    return leaf ? validate_body<true, false>(body, count, ref)
                : validate_body<false, false>(body, count, ref);
}

} // namespace glifistore::storage::detail
