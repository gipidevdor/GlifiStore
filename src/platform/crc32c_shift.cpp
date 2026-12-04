// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/core/codec.hpp"
#include "platform/target.hpp"
#include "storage/snapshot_checksum.hpp"

#include <array>
#include <bit>
#include <limits>

#if defined(__APPLE__) && defined(__aarch64__) && defined(__AARCH64EL__) && defined(__ARM_FEATURE_CRC32)
#if defined(__ARM_FEATURE_AES) && defined(__ARM_NEON)
#define GLIFISTORE_NATIVE_CRC32C_SHIFT 1
#include <arm_acle.h>
#include <arm_neon.h>
#endif
#endif

namespace glifistore::storage::detail {
namespace {

constexpr auto kCountBits = std::numeric_limits<std::size_t>::digits;
constexpr auto kRemainderBits = std::numeric_limits<std::uint32_t>::digits;

#if defined(GLIFISTORE_NATIVE_CRC32C_SHIFT)

/// Repeatedly square and reduce the polynomial factor for each zero-byte power.
consteval auto make_crc_shift_factors() {
    // Index i holds the factor for advancing by 2^(i + 3) zero bytes.
    std::array<std::uint32_t, kCountBits - 3> factors{};
    factors.front() = 1;
    for (std::size_t i = 1; i < factors.size(); ++i) {
        const auto previous = factors[i - 1];
        std::uint64_t square = 0;
        // In characteristic two, cross terms in a polynomial square cancel.
        for (unsigned bit = 0; bit < kRemainderBits; ++bit) {
            square |= static_cast<std::uint64_t>((previous >> bit) & 1U) << (2 * bit);
        }
        std::uint32_t reduced = 0;
        for (unsigned byte = 0; byte < sizeof(square); ++byte) {
            reduced = core::detail::crc32c_step(reduced, static_cast<std::uint8_t>(square >> (8 * byte)));
        }
        factors[i] = reduced;
    }
    return factors;
}

constexpr auto kCrcShiftFactors = make_crc_shift_factors();

#else

using CrcTransform = std::array<std::uint32_t, kRemainderBits>;

/// XOR the transform columns selected by the remainder's set bits.
constexpr std::uint32_t apply_crc_transform(const CrcTransform& transform, std::uint32_t state) noexcept {
    std::uint32_t result = 0;
    while (state != 0) {
        result ^= transform[static_cast<std::size_t>(std::countr_zero(state))];
        state &= state - 1;
    }
    return result;
}

/// Square the one-byte linear transform to precompute successive powers.
consteval auto make_crc_transforms() {
    std::array<CrcTransform, kCountBits> powers{};
    for (std::size_t bit = 0; bit < powers.front().size(); ++bit) {
        powers.front()[bit] = core::detail::crc32c_step(std::uint32_t{1} << bit, 0);
    }
    for (std::size_t exponent = 1; exponent < powers.size(); ++exponent) {
        const auto& previous = powers[exponent - 1];
        for (std::size_t bit = 0; bit < previous.size(); ++bit) {
            powers[exponent][bit] = apply_crc_transform(previous, previous[bit]);
        }
    }
    return powers;
}

constexpr auto kCrcTransforms = make_crc_transforms();

#endif

} // namespace

/// Advance the raw remainder by decomposing the zero extent into powers of two.
std::uint32_t storage_crc32c_advance_zeroes(std::uint32_t state, std::size_t count) noexcept {
#if defined(GLIFISTORE_NATIVE_CRC32C_SHIFT)
    if ((count & 1U) != 0) {
        state = __crc32cb(state, 0);
    }
    if ((count & 2U) != 0) {
        state = __crc32ch(state, 0);
    }
    if ((count & 4U) != 0) {
        state = __crc32cw(state, 0);
    }
    for (auto powers = count >> 3; powers != 0; powers &= powers - 1) {
        const auto factor = kCrcShiftFactors[static_cast<std::size_t>(std::countr_zero(powers))];
        const auto product = vmull_p64(state, factor);
        state = __crc32cd(0, vgetq_lane_u64(vreinterpretq_u64_p128(product), 0));
    }
#else
    for (; count != 0; count &= count - 1) {
        state = apply_crc_transform(kCrcTransforms[static_cast<std::size_t>(std::countr_zero(count))], state);
    }
#endif
    return state;
}

} // namespace glifistore::storage::detail
