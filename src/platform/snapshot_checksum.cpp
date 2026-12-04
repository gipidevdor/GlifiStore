// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/snapshot_checksum.hpp"

#include "glifistore/core/codec.hpp"
#include "platform/target.hpp"

#include <algorithm>
#include <cassert>

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_FEATURE_CRC32) && defined(__AARCH64EL__)
#include <arm_acle.h>
#include <cstring>
#endif

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#endif

namespace glifistore::storage::detail {

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_FEATURE_CRC32) && defined(__AARCH64EL__)
namespace {

/// Load one unaligned word without changing the native byte representation.
template <core::UnsignedInteger Word> [[nodiscard]] inline Word read_word(const std::byte* ptr) noexcept {
    Word word = 0;
    std::memcpy(&word, ptr, sizeof(word));
    return word;
}

/// Load a word and optionally XOR its peer before the CRC step.
template <bool Difference, core::UnsignedInteger Word>
[[nodiscard]] inline Word crc_word(const std::byte* bytes, const std::byte* other,
                                   std::size_t offset = 0) noexcept {
    const auto word = read_word<Word>(bytes + offset);
    if constexpr (Difference) {
        return static_cast<Word>(word ^ read_word<Word>(other + offset));
    }
    return word;
}

#if defined(__ARM_FEATURE_AES) && defined(__ARM_NEON)
constexpr std::size_t kLargeLaneBytes = 256;
constexpr std::size_t kSmallLaneBytes = 64;

/// Precompute the reflected CRC factor for a lane's suffix distance.
[[nodiscard]] consteval std::uint32_t fold_factor(std::size_t suffix_bytes) noexcept {
    std::uint32_t state = 1;
    for (std::size_t i = sizeof(std::uint64_t); i < suffix_bytes; ++i) {
        state = core::detail::crc32c_step(state, 0);
    }
    return state;
}

/// Compute four independent remainders and reduce their shifted contributions once.
template <bool Difference, std::size_t LaneBytes>
[[nodiscard]] inline std::uint32_t crc_group(std::uint32_t first, const std::byte* data,
                                             const std::byte* other) noexcept {
    static_assert(LaneBytes >= sizeof(std::uint64_t) && LaneBytes % sizeof(std::uint64_t) == 0);
    std::uint32_t second = 0;
    std::uint32_t third = 0;
    std::uint32_t fourth = 0;
    for (std::size_t offset = 0; offset < LaneBytes; offset += sizeof(std::uint64_t)) {
        first = __crc32cd(first, crc_word<Difference, std::uint64_t>(data, other, offset));
        second = __crc32cd(second, crc_word<Difference, std::uint64_t>(data, other, LaneBytes + offset));
        third = __crc32cd(third, crc_word<Difference, std::uint64_t>(data, other, 2 * LaneBytes + offset));
        fourth = __crc32cd(fourth, crc_word<Difference, std::uint64_t>(data, other, 3 * LaneBytes + offset));
    }
    // Reduce once after shifting the three preceding raw remainders over the later lanes.
    const auto folded = vmull_p64(first, fold_factor(3 * LaneBytes)) ^
                        vmull_p64(second, fold_factor(2 * LaneBytes)) ^
                        vmull_p64(third, fold_factor(LaneBytes));
    return __crc32cd(0, static_cast<std::uint64_t>(folded)) ^ fourth;
}
#endif

/// Fuse optional XOR differences with folded groups, whole words and the exact tail.
template <bool Difference = false>
[[nodiscard]] inline std::uint32_t update_snapshot_crc(std::uint32_t state, std::span<const std::byte> bytes,
                                                       std::span<const std::byte> other = {}) noexcept {
    const auto advance = [&](std::size_t count) {
        bytes = bytes.subspan(count);
        if constexpr (Difference) {
            other = other.subspan(count);
        }
    };
#if defined(__ARM_FEATURE_AES) && defined(__ARM_NEON)
    while (bytes.size() >= 4 * kLargeLaneBytes) {
        state = crc_group<Difference, kLargeLaneBytes>(state, bytes.data(), other.data());
        advance(4 * kLargeLaneBytes);
    }
    while (bytes.size() >= 4 * kSmallLaneBytes) {
        state = crc_group<Difference, kSmallLaneBytes>(state, bytes.data(), other.data());
        advance(4 * kSmallLaneBytes);
    }
#endif
    while (bytes.size() >= sizeof(std::uint64_t)) {
        state = __crc32cd(state, crc_word<Difference, std::uint64_t>(bytes.data(), other.data()));
        advance(sizeof(std::uint64_t));
    }
    if ((bytes.size() & 4U) != 0) {
        state = __crc32cw(state, crc_word<Difference, std::uint32_t>(bytes.data(), other.data()));
        advance(sizeof(std::uint32_t));
    }
    if ((bytes.size() & 2U) != 0) {
        state = __crc32ch(state, crc_word<Difference, std::uint16_t>(bytes.data(), other.data()));
        advance(sizeof(std::uint16_t));
    }
    if (!bytes.empty()) {
        state = __crc32cb(state, crc_word<Difference, std::uint8_t>(bytes.data(), other.data()));
    }
    return state;
}

/// Advance the native remainder over virtual zero words and smaller tail units.
[[nodiscard]] inline std::uint32_t update_snapshot_crc_zeroes(std::uint32_t state,
                                                              std::size_t count) noexcept {
    while (count >= sizeof(std::uint64_t)) {
        state = __crc32cd(state, 0);
        count -= sizeof(std::uint64_t);
    }
    if ((count & 4U) != 0) {
        state = __crc32cw(state, 0);
    }
    if ((count & 2U) != 0) {
        state = __crc32ch(state, 0);
    }
    if ((count & 1U) != 0) {
        state = __crc32cb(state, 0);
    }
    return state;
}

} // namespace

/// Continue the running raw checksum through the native word recurrence.
void StorageCrc32c::update(std::span<const std::byte> bytes) noexcept {
    state_ = update_snapshot_crc(state_, bytes);
}

/// Settle the prefix, virtual zero region and suffix in canonical byte order.
[[nodiscard]] Result<std::uint32_t> storage_crc32c_zeroed(std::span<const std::byte> bytes,
                                                          std::size_t offset, std::size_t count) {
    if (offset > bytes.size() || count > bytes.size() - offset) {
        return core::crc32c_zeroed(bytes, offset, count);
    }
    auto state = update_snapshot_crc(~std::uint32_t{0}, bytes.first(offset));
    state = update_snapshot_crc_zeroes(state, count);
    return ~update_snapshot_crc(state, bytes.subspan(offset + count));
}
#else
/// Continue the running raw checksum with the portable byte recurrence.
void StorageCrc32c::update(std::span<const std::byte> bytes) noexcept {
    state_ = core::detail::crc32c_update(state_, bytes);
}

/// Apply the checked zero-region contract using the portable codec.
[[nodiscard]] Result<std::uint32_t> storage_crc32c_zeroed(std::span<const std::byte> bytes,
                                                          std::size_t offset, std::size_t count) {
    return core::crc32c_zeroed(bytes, offset, count);
}
#endif

/// Initialize the storage recurrence, consume the span and finalize the complement.
[[nodiscard]] std::uint32_t storage_crc32c(std::span<const std::byte> bytes) noexcept {
    StorageCrc32c crc;
    crc.update(bytes);
    return crc.checksum();
}

/// Compute the linear raw remainder over the bytewise difference of equal extents.
[[nodiscard]] std::uint32_t storage_crc32c_difference(std::span<const std::byte> before,
                                                      std::span<const std::byte> after) noexcept {
    assert(before.size() == after.size());
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_FEATURE_CRC32) && defined(__AARCH64EL__)
    return update_snapshot_crc<true>(0, before, after);
#else
    std::uint32_t state = 0;
    for (std::size_t index = 0; index < before.size(); ++index) {
        const auto difference = std::to_integer<std::uint8_t>(before[index] ^ after[index]);
        state = core::detail::crc32c_step(state, difference);
    }
    return state;
#endif
}

/// Reduce padding vectors where available and check remaining bytes individually.
[[nodiscard]] bool padding_is_zero(std::span<const std::byte> bytes) noexcept {
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON)
    constexpr std::size_t kVectorBytes = 16;
    constexpr auto kBlockBytes = 4 * kVectorBytes;
    while (bytes.size() >= kBlockBytes) {
        const auto* chunk = reinterpret_cast<const unsigned char*>(bytes.data());
        const auto lower = vorrq_u8(vld1q_u8(chunk), vld1q_u8(chunk + kVectorBytes));
        const auto upper = vorrq_u8(vld1q_u8(chunk + 2 * kVectorBytes), vld1q_u8(chunk + 3 * kVectorBytes));
        if (vmaxvq_u8(vorrq_u8(lower, upper)) != 0) {
            return false;
        }
        bytes = bytes.subspan(kBlockBytes);
    }
    while (bytes.size() >= kVectorBytes) {
        const auto* chunk = reinterpret_cast<const unsigned char*>(bytes.data());
        if (vmaxvq_u8(vld1q_u8(chunk)) != 0) {
            return false;
        }
        bytes = bytes.subspan(kVectorBytes);
    }
#endif
    return std::ranges::all_of(bytes, [](std::byte byte) { return byte == std::byte{}; });
}

} // namespace glifistore::storage::detail
