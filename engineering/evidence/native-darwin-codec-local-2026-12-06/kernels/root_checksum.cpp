// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/core/codec.hpp"
#include "storage/snapshot_checksum.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>

#ifndef GLIFISTORE_ROOT_PROBE_REPETITIONS
#define GLIFISTORE_ROOT_PROBE_REPETITIONS 40'000
#endif

namespace {
namespace core = glifistore::core;
namespace checksum = glifistore::storage::detail;
constexpr std::size_t kPageBytes = 16384;
constexpr std::size_t kRootPrefixBytes = 64;
constexpr std::size_t kChecksumOffset = 44;
using Root = std::span<const std::byte, kPageBytes>;

/// Reference full-page checksum plus the independent reserved tail check.
[[nodiscard]] bool reference(Root bytes) {
    const auto stored = core::read_le<std::uint32_t>(bytes.subspan<kChecksumOffset, sizeof(std::uint32_t)>());
    const auto actual = checksum::storage_crc32c_zeroed(bytes, kChecksumOffset, sizeof(stored));
    return actual && *actual == stored && checksum::padding_is_zero(bytes.subspan<kRootPrefixBytes>());
}

/// Check the reserved extent once and derive its exact checksum contribution.
[[nodiscard]] bool candidate(Root bytes) {
    const auto tail = bytes.subspan<kRootPrefixBytes>();
    if (!checksum::padding_is_zero(tail)) {
        return false;
    }
    const auto stored = core::read_le<std::uint32_t>(bytes.subspan<kChecksumOffset, sizeof(std::uint32_t)>());
    const auto prefix =
        checksum::storage_crc32c_zeroed(bytes.first<kRootPrefixBytes>(), kChecksumOffset, sizeof(stored));
    return prefix && ~checksum::storage_crc32c_advance_zeroes(~*prefix, tail.size()) == stored;
}

/// Apply the independent portable checksum, even to a corrupt reserved tail.
void seal(std::span<std::byte, kPageBytes> page) {
    const auto crc = core::crc32c_zeroed(page, kChecksumOffset, sizeof(std::uint32_t));
    if (!crc) {
        throw std::runtime_error("invalid reference frame");
    }
    core::write_le<std::uint32_t>(page.subspan<kChecksumOffset, sizeof(std::uint32_t)>(), *crc);
}

} // namespace

int main() try {
    constexpr std::array routines{reference, candidate};
    std::cout << "offset,kind,variant,pair,ns\n";
    for (const std::size_t offset : {0U, 7U, 13U}) {
        for (const std::size_t kind : {0U, 1U, 2U, 3U, 4U}) {
            std::array<std::byte, kPageBytes + 16> bytes{};
            auto page = std::span(bytes).subspan(offset).first<kPageBytes>();
            for (std::size_t index = 0; index < kRootPrefixBytes; ++index) {
                page[index] = static_cast<std::byte>(index + 1U);
            }
            if (kind == 2) {
                page[kRootPrefixBytes] = std::byte{1};
            } else if (kind == 3) {
                page.back() = std::byte{1};
            }
            seal(page);
            if (kind == 1) {
                page[0] ^= std::byte{1};
            } else if (kind == 4) {
                page.back() ^= std::byte{1};
            }
            for (std::size_t pair = 0; pair < 9; ++pair) {
                for (std::size_t side = 0; side < routines.size(); ++side) {
                    const auto variant = (pair + side) % routines.size();
                    const auto verify = routines[variant];
                    constexpr std::size_t repeats = GLIFISTORE_ROOT_PROBE_REPETITIONS;
                    std::size_t valid = 0;
                    const auto start = std::chrono::steady_clock::now();
                    for (std::size_t run = 0; run < repeats; ++run) {
                        valid += verify(page);
                    }
                    const auto elapsed = std::chrono::steady_clock::now() - start;
                    if (valid != (kind == 0 ? repeats : 0)) {
                        throw std::runtime_error("root validation");
                    }
                    std::cout << offset << ',' << kind << ',' << variant << ',' << pair << ','
                              << std::chrono::duration<double, std::nano>(elapsed).count() / repeats << '\n';
                }
            }
        }
    }
} catch (const std::exception& e) {

    std::cerr << e.what() << '\n';
    return 1;
}
