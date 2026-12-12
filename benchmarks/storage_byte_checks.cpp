// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/core/codec.hpp"
#include "storage/crc32c.hpp"
#include "storage/paged/wire.hpp"

#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

/// Throws when the observed storage bytes differ from the expected fixture.
void require(bool verified) {
    if (!verified) {
        throw std::runtime_error("storage byte-check fixture differs from expected result");
    }
}

/// Warms the operation and measures repeated calls with a monotonic clock.
template <std::invocable Operation>
void measure(std::string_view scenario, std::size_t extent, std::size_t iterations, Operation operation) {
    operation();
    const auto started = Clock::now();
    for (std::size_t index = 0; index < iterations; ++index) {
        operation();
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
    std::cout << scenario << ',' << extent << ',' << iterations << ',' << elapsed.count() << '\n';
}

using glifistore::storage::paged::kWalFrameBytes;
using glifistore::storage::paged::WalHeaderImage;

struct WalCrcFixture {
    static constexpr std::size_t kHeaderVariants = 8;
    std::array<WalHeaderImage, kHeaderVariants> headers{};
    std::vector<std::byte> frames;
    std::array<std::uint32_t, kHeaderVariants> expected{};

    /// Builds seeded WAL frames and portable checksum witnesses for each header.
    explicit WalCrcFixture(std::size_t frame_count) : frames(1 + frame_count * kWalFrameBytes) {
        std::uint64_t generator = 0x4753444243524333ULL;
        const auto fill = [&generator](std::span<std::byte> bytes) {
            for (auto& byte : bytes) {
                generator ^= generator << 13;
                generator ^= generator >> 7;
                generator ^= generator << 17;
                byte = static_cast<std::byte>(generator & 0xffU);
            }
        };
        fill(frames);
        for (std::size_t index = 0; index < headers.size(); ++index) {
            fill(headers[index]);
            glifistore::core::Crc32c reference;
            reference.update(headers[index]);
            reference.update(content());
            expected[index] = reference.checksum();
        }
    }

    /// Borrows the intentionally unaligned frame extent.
    [[nodiscard]] std::span<const std::byte> content() const noexcept {
        return std::span{frames}.subspan(1);
    }
};

/// Times repeated frame checksums with a rotating header and exact reference CRC.
template <typename Checksum>
void measure_wal_crc(std::string_view route, const WalCrcFixture& fixture, std::size_t sample,
                     std::size_t iterations) {
    const auto frames = fixture.content();
    measure(route, frames.size() / kWalFrameBytes, iterations,
            [&, header = sample % fixture.headers.size()]() mutable {
                Checksum checksum;
                checksum.update(fixture.headers[header]);
                for (std::size_t offset = 0; offset < frames.size(); offset += kWalFrameBytes) {
                    checksum.update(frames.subspan(offset, kWalFrameBytes));
                }
                require(checksum.checksum() == fixture.expected[header]);
                header = (header + 1) % fixture.headers.size();
            });
}

/// Alternates portable and selected checksum routes across frame counts.
void wal_crc() {
    using glifistore::core::Crc32c;
    using glifistore::storage::detail::StorageCrc32c;
    constexpr std::size_t kFramesPerSample = 1024;
    std::cout << "route,frames,iterations,elapsed_ns\n";
    for (const std::size_t frame_count : {1U, 32U, 256U}) {
        const WalCrcFixture fixture(frame_count);
        const auto iterations = kFramesPerSample / frame_count;
        for (std::size_t sample = 0; sample < 7; ++sample) {
            if (sample % 2 == 0) {
                measure_wal_crc<Crc32c>("portable", fixture, sample, iterations);
                measure_wal_crc<StorageCrc32c>("selected", fixture, sample, iterations);
            } else {
                measure_wal_crc<StorageCrc32c>("selected", fixture, sample, iterations);
                measure_wal_crc<Crc32c>("portable", fixture, sample, iterations);
            }
        }
    }
}

} // namespace

/// Run the V3 WAL checksum experiment with an independent CRC oracle.
int main(int argc, char* argv[]) {
    try {
        if (argc != 2 || std::string_view{argv[1]} != "--wal-crc") {
            std::cerr << "usage: glifistore_storage_byte_checks_benchmark --wal-crc\n";
            return 1;
        }
        wal_crc();
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
