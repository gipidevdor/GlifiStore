#include "storage/snapshot_checksum.hpp"

#include "glifistore/core/codec.hpp"
#include "platform/target.hpp"

#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_FEATURE_CRC32) && defined(__AARCH64EL__)
#include <arm_acle.h>
#include <cstring>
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

[[nodiscard]] std::uint32_t snapshot_crc32c(std::span<const std::byte> bytes) noexcept {
    return ~update_snapshot_crc(~std::uint32_t{0}, bytes);
}

[[nodiscard]] Result<std::uint32_t> snapshot_crc32c_zeroed(std::span<const std::byte> bytes,
                                                           std::size_t offset, std::size_t count) {
    if (offset > bytes.size() || count > bytes.size() - offset) {
        return core::crc32c_zeroed(bytes, offset, count);
    }
    auto state = update_snapshot_crc(~std::uint32_t{0}, bytes.first(offset));
    state = update_snapshot_crc_zeroes(state, count);
    return ~update_snapshot_crc(state, bytes.subspan(offset + count));
}
#else
[[nodiscard]] std::uint32_t snapshot_crc32c(std::span<const std::byte> bytes) noexcept {
    return core::crc32c(bytes);
}

[[nodiscard]] Result<std::uint32_t> snapshot_crc32c_zeroed(std::span<const std::byte> bytes,
                                                           std::size_t offset, std::size_t count) {
    return core::crc32c_zeroed(bytes, offset, count);
}
#endif

} // namespace glifistore::storage::detail
