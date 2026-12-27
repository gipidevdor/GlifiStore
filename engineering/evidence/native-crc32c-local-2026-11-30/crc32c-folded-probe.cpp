#include "glifistore/core/codec.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "storage/snapshot_checksum.hpp"
#include "storage/v3/wire.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

using glifistore::storage::detail::storage_crc32c;
using glifistore::storage::detail::storage_crc32c_zeroed;
using glifistore::storage::detail::StorageCrc32c;

namespace {

namespace wire = glifistore::storage::v3;
constexpr auto kSnapshotPage = glifistore::storage::kSnapshotPageBytes;
constexpr auto kSnapshotFrame = kSnapshotPage + 16;
constexpr std::array<std::size_t, 28> kSizes{7,
                                             15,
                                             32,
                                             40,
                                             44,
                                             63,
                                             128,
                                             255,
                                             256,
                                             257,
                                             511,
                                             512,
                                             513,
                                             1023,
                                             1024,
                                             1025,
                                             2047,
                                             2048,
                                             2049,
                                             4096,
                                             kSnapshotPage - 1,
                                             kSnapshotPage,
                                             kSnapshotFrame,
                                             wire::kWalFrameBytes,
                                             65536,
                                             1U << 20,
                                             2U << 20,
                                             8U << 20};

template <typename F>
bool run(std::string_view kind, std::size_t size, std::size_t offset, std::uint32_t expected, F func) {
    constexpr std::size_t kBytesPerSample = 16U << 20;
    const auto iterations = std::clamp(kBytesPerSample / size, std::size_t{5}, std::size_t{500000});
    if (func() != expected) {
        std::cerr << "wrong checksum at " << kind << " " << size << " " << offset << '\n';
        return false;
    }
    std::uint64_t total = 0;
    const auto start = std::chrono::steady_clock::now();
    for (std::size_t index = 0; index < iterations; ++index) {
        total += func();
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    if (total != static_cast<std::uint64_t>(expected) * iterations) {
        return false;
    }
    std::cout << kind << ',' << size << ',' << offset << ',' << iterations << ','
              << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << ',' << expected
              << '\n';
    return true;
}

} // namespace

int main() {
    std::vector<std::byte> bytes(kSizes.back() + 16);
    std::uint32_t state = 0x4ea098f6U;
    for (auto& byte : bytes) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        byte = static_cast<std::byte>(state >> 24);
    }
    for (const auto size : kSizes) {
        for (const std::size_t offset : {0, 3}) {
            const auto part = std::span{bytes}.subspan(offset, size);
            const auto expected = glifistore::core::crc32c(part);
            if (!run("direct", size, offset, expected, [&] { return storage_crc32c(part); })) {
                return 1;
            }
        }
    }
    constexpr std::array<std::pair<std::size_t, std::size_t>, 7> kZeroed{{{32, 28},
                                                                          {128, 80},
                                                                          {128, 104},
                                                                          {4096, 28},
                                                                          {kSnapshotPage, 44},
                                                                          {kSnapshotFrame, 8},
                                                                          {wire::kWalFrameBytes, 16}}};
    for (const auto& [size, field] : kZeroed) {
        const auto part = std::span{bytes}.subspan(3, size);
        const auto expected = *glifistore::core::crc32c_zeroed(part, field, 4);
        if (!run("zeroed", size, field, expected, [&] { return *storage_crc32c_zeroed(part, field, 4); })) {
            return 1;
        }
    }
    constexpr std::size_t kWalFrames = 128;
    constexpr auto kWalBytes = kWalFrames * wire::kWalFrameBytes + wire::kWalHeaderBytes;
    const auto wal = std::span{bytes}.subspan(3, kWalBytes);
    const auto expected = glifistore::core::crc32c(wal);
    if (!run("wal", kWalBytes, 3, expected, [&] {
            StorageCrc32c crc;
            crc.update(wal.first(wire::kWalHeaderBytes));
            for (std::size_t i = wire::kWalHeaderBytes; i < wal.size(); i += wire::kWalFrameBytes) {
                crc.update(wal.subspan(i, wire::kWalFrameBytes));
            }
            return crc.checksum();
        })) {
        return 1;
    }
}
