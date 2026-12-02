#include "storage/snapshot_checksum.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using glifistore::storage::detail::storage_crc32c;
using glifistore::storage::detail::storage_crc32c_difference;
using Clock = std::chrono::steady_clock;

struct Workload {
    std::size_t bytes;
    std::size_t iterations;
};

constexpr std::array workloads{Workload{8, 2'097'152}, Workload{64, 1'048'576}, Workload{256, 262'144},
                               Workload{4096, 16'384}, Workload{16384, 4096}};

constexpr std::size_t kSources = 16;

void fill(std::span<std::byte> bytes, std::uint64_t& state) {
    for (auto& byte : bytes) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        byte = static_cast<std::byte>(state & 255U);
    }
}

std::uint32_t reference(std::span<const std::byte> before, std::span<const std::byte> after) noexcept {
    return storage_crc32c(before) ^ storage_crc32c(after);
}

template <bool Fused> void measure(Workload workload) {
    // The asymmetric offsets force independent unaligned loads.
    const auto stride = workload.bytes + 16;
    std::vector<std::byte> older(kSources * stride);
    std::vector<std::byte> newer(kSources * stride);
    std::uint64_t state = 0x568b6ea3481fe59cULL;
    fill(older, state);
    fill(newer, state);
    std::array<std::span<const std::byte>, kSources> before;
    std::array<std::span<const std::byte>, kSources> after;
    std::uint64_t expected = 0;
    for (std::size_t index = 0; index < kSources; ++index) {
        before[index] = std::span{older}.subspan(index * stride + 1, workload.bytes);
        after[index] = std::span{newer}.subspan(index * stride + 7, workload.bytes);
        const auto control = reference(before[index], after[index]);
        if (storage_crc32c_difference(before[index], after[index]) != control) {
            throw std::runtime_error("CRC difference does not match the two-checksum reference");
        }
        expected += control;
    }
    std::uint64_t witness = 0;
    const auto begin = Clock::now();
    for (std::size_t index = 0; index < workload.iterations; ++index) {
        const auto source = index % kSources;
        if constexpr (Fused) {
            witness += storage_crc32c_difference(before[source], after[source]);
        } else {
            witness += reference(before[source], after[source]);
        }
    }
    const auto elapsed = Clock::now() - begin;
    if (witness != expected * (workload.iterations / kSources)) {
        throw std::runtime_error("CRC benchmark witness does not match the full reference");
    }
    std::cout << workload.bytes << ',' << workload.iterations << ','
              << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << ',' << witness
              << '\n';
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) {
            throw std::runtime_error("usage: crc32c_difference reference|fused");
        }
        const std::string_view mode = argv[1];
        if (mode != "reference" && mode != "fused") {
            throw std::runtime_error("unknown CRC benchmark mode");
        }
        std::cout << "bytes,iterations,elapsed_ns,witness\n";
        for (const auto workload : workloads) {
            if (mode == "fused") {
                measure<true>(workload);
            } else {
                measure<false>(workload);
            }
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
