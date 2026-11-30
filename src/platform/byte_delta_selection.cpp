#include "storage/column/byte_delta_selection.hpp"

#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <utility>

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
#include <arm_neon.h>
#endif

namespace glifistore::storage::detail {

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
namespace {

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

} // namespace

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
#else
std::optional<BigintBlockSelection> select_byte_deltas(std::span<const std::byte>, unsigned, std::uint64_t,
                                                       std::uint64_t) noexcept {
    return std::nullopt;
}
#endif

} // namespace glifistore::storage::detail
