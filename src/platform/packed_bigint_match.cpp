// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/packed_bigint_match.hpp"

#include "platform/target.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
#include <arm_neon.h>
#endif

namespace glifistore::platform {

bool packed_bigint_match_neon_available() noexcept {
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    return true;
#else
    return false;
#endif
}

/// Bit i identifies equality at row i. The caller bounds the complete span to one mask.
std::uint64_t packed_bigint_equal_mask_scalar(std::span<const std::int64_t> rows, std::int64_t key) noexcept {
    assert(rows.size() <= kPackedBigintMatchRows);
    std::uint64_t mask = 0;
    for (std::size_t row = 0; row < rows.size(); ++row) {
        mask |= std::uint64_t{rows[row] == key} << row;
    }
    return mask;
}

/// Collapse eight ordered equality lanes at a time and read the tail at its exact extent.
std::uint64_t packed_bigint_equal_mask(std::span<const std::int64_t> rows, std::int64_t key) noexcept {
    assert(rows.size() <= kPackedBigintMatchRows);
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    constexpr std::size_t lanes = 8;
    const uint8x8_t weights{1, 2, 4, 8, 16, 32, 64, 128};
    const auto needle = vdupq_n_s64(key);
    const auto compare_pair = [needle](const std::int64_t* pair) noexcept {
        return vmovn_u64(vceqq_s64(vld1q_s64(pair), needle));
    };
    std::uint64_t mask = 0;
    std::size_t offset = 0;
    for (; rows.size() - offset >= lanes; offset += lanes) {
        const auto* data = rows.data() + offset;
        const auto low = vmovn_u32(vcombine_u32(compare_pair(data), compare_pair(data + 2)));
        const auto high = vmovn_u32(vcombine_u32(compare_pair(data + 4), compare_pair(data + 6)));
        const auto bytes = vmovn_u16(vcombine_u16(low, high));
        // Distinct lane weights sum to at most 255, so reduction preserves every bit.
        mask |= static_cast<std::uint64_t>(vaddv_u8(vand_u8(bytes, weights))) << offset;
    }
    if (offset != rows.size()) {
        mask |= packed_bigint_equal_mask_scalar(rows.subspan(offset), key) << offset;
    }
    return mask;
#else
    return packed_bigint_equal_mask_scalar(rows, key);
#endif
}

} // namespace glifistore::platform
