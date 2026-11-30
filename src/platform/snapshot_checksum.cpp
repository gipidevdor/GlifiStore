#include "storage/snapshot_checksum.hpp"

#include "glifistore/core/codec.hpp"
#include "platform/target.hpp"

#include <algorithm>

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

[[nodiscard]] inline std::uint32_t update_snapshot_crc(std::uint32_t state,
                                                       std::span<const std::byte> bytes) noexcept {
    while (bytes.size() >= sizeof(std::uint64_t)) {
        std::uint64_t word = 0;
        std::memcpy(&word, bytes.data(), sizeof(word));
        state = __crc32cd(state, word);
        bytes = bytes.subspan(sizeof(word));
    }
    for (const auto byte : bytes) {
        state = __crc32cb(state, std::to_integer<std::uint8_t>(byte));
    }
    return state;
}

[[nodiscard]] inline std::uint32_t update_snapshot_crc_zeroes(std::uint32_t state,
                                                              std::size_t count) noexcept {
    while (count >= sizeof(std::uint64_t)) {
        state = __crc32cd(state, 0);
        count -= sizeof(std::uint64_t);
    }
    for (std::size_t index = 0; index < count; ++index) {
        state = __crc32cb(state, 0);
    }
    return state;
}

} // namespace

void StorageCrc32c::update(std::span<const std::byte> bytes) noexcept {
    state_ = update_snapshot_crc(state_, bytes);
}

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
void StorageCrc32c::update(std::span<const std::byte> bytes) noexcept {
    state_ = core::detail::crc32c_update(state_, bytes);
}

[[nodiscard]] Result<std::uint32_t> storage_crc32c_zeroed(std::span<const std::byte> bytes,
                                                          std::size_t offset, std::size_t count) {
    return core::crc32c_zeroed(bytes, offset, count);
}
#endif

[[nodiscard]] std::uint32_t storage_crc32c(std::span<const std::byte> bytes) noexcept {
    StorageCrc32c crc;
    crc.update(bytes);
    return crc.checksum();
}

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
