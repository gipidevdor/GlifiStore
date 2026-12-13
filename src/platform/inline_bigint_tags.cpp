// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/inline_bigint_tags.hpp"

#include "storage/paged/row_values.hpp"

#include <cstdint>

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

} // namespace glifistore::storage::detail
