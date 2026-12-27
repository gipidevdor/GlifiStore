// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <arm_neon.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using Read = std::span<const std::uint32_t>;
using Write = std::span<std::uint32_t>;
using Remap = void (*)(Read, Write, std::uint32_t) noexcept;

/// Use scalar lanes as the independent oracle.
[[gnu::noinline]] void remap_scalar(Read source, Write destination, std::uint32_t removed) noexcept {
#pragma clang loop vectorize(disable) interleave(disable)
    for (std::size_t index = 0; index < source.size(); ++index) {
        const auto row = source[index];
        destination[index] = row - static_cast<std::uint32_t>(row > removed);
    }
}

/// Replicate the C++ transfer selected by the checked lookup planner.
[[gnu::noinline]] void remap_ranges(Read source, Write destination, std::uint32_t removed) noexcept {
    std::ranges::transform(source, destination.begin(), [removed](std::uint32_t row) noexcept {
        return row - static_cast<std::uint32_t>(row > removed);
    });
}

/// Shift sixteen ordinals at a time and finish the incomplete vector as scalar.
[[gnu::noinline]] void remap_neon(Read source, Write destination, std::uint32_t removed) noexcept {
    const auto limit = vdupq_n_u32(removed);
    std::size_t cursor = 0;
    for (; source.size() - cursor >= 16; cursor += 16) {
        const auto input = vld1q_u32_x4(source.data() + cursor);
        const uint32x4x4_t output{{vaddq_u32(input.val[0], vcgtq_u32(input.val[0], limit)),
                                   vaddq_u32(input.val[1], vcgtq_u32(input.val[1], limit)),
                                   vaddq_u32(input.val[2], vcgtq_u32(input.val[2], limit)),
                                   vaddq_u32(input.val[3], vcgtq_u32(input.val[3], limit))}};
        vst1q_u32_x4(destination.data() + cursor, output);
    }
    for (; source.size() - cursor >= 4; cursor += 4) {
        const auto lanes = vld1q_u32(source.data() + cursor);
        vst1q_u32(destination.data() + cursor, vaddq_u32(lanes, vcgtq_u32(lanes, limit)));
    }
    for (; cursor < source.size(); ++cursor) {
        const auto row = source[cursor];
        destination[cursor] = row - static_cast<std::uint32_t>(row > removed);
    }
}

/// Check full unsigned arithmetic, disjoint unaligned spans and untouched output guards.
void verify() {
    constexpr auto maximum = std::numeric_limits<std::uint32_t>::max();
    constexpr std::array values{0U, 1U, 5U, 32768U, 0x7fff'ffffU, 0x8000'0000U, maximum - 1, maximum};
    std::array<std::uint32_t, 82> source{};
    std::mt19937 generator(11734);
    for (auto& value : source) {
        value = values[generator() % values.size()];
    }
    for (std::size_t size = 0; size <= 79; ++size) {
        for (std::size_t offset = 0; offset < 4; ++offset) {
            std::array<std::uint32_t, 83> expected;
            std::array<std::uint32_t, 83> actual;
            for (const auto removed : values) {
                const auto input = Read(source).subspan(offset, size);
                expected.fill(maximum);
                remap_scalar(input, Write(expected).subspan(1, size), removed);
                for (auto kernel : {remap_ranges, remap_neon}) {
                    actual.fill(maximum);
                    kernel(input, Write(actual).subspan(1, size), removed);
                    if (actual != expected) {
                        throw std::runtime_error("ordinal output differs from scalar reference");
                    }
                }
            }
        }
    }
}

struct Kernel {
    std::string_view name;
    Remap run;
};

/// Time both runs on the same permutation and alternate kernel order between samples.
void measure(std::size_t rows, std::size_t rank) {
    const std::array kernels{Kernel{"scalar", remap_scalar}, Kernel{"ranges", remap_ranges},
                             Kernel{"neon", remap_neon}};
    std::vector<std::uint32_t> order(rows);
    std::iota(order.begin(), order.end(), 0U);
    std::mt19937 generator(42);
    std::ranges::shuffle(order, generator);
    std::vector<std::uint32_t> destination(rows + 1);
    const auto removed = order[rank];
    const auto prefix = Read(order).first(rank);
    const auto suffix = Read(order).subspan(rank + 1);
    const auto left = Write(destination).subspan(1, prefix.size());
    const auto right = Write(destination).subspan(1 + rank, suffix.size());
    const auto iterations = std::max(std::size_t{16}, std::size_t{1100000} / rows);
    const auto run = [&](const Kernel& kernel) {
        const auto begin = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < iterations; ++i) {
            kernel.run(prefix, left, removed);
            kernel.run(suffix, right, removed);
            std::atomic_signal_fence(std::memory_order_seq_cst);
        }
        return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - begin).count() /
               static_cast<double>(iterations);
    };
    for (const auto& kernel : kernels) {
        static_cast<void>(run(kernel));
    }
    std::uint64_t checksum = 0;
    for (std::size_t sample = 0; sample < 21; ++sample) {
        for (std::size_t position = 0; position < kernels.size(); ++position) {
            const auto& kernel = kernels[(sample + position) % kernels.size()];
            const auto elapsed = run(kernel);
            checksum += destination[1 + sample % (rows - 1)];
            std::cout << rows << ',' << rank << ',' << sample << ',' << kernel.name << ',' << elapsed << '\n';
        }
    }
    std::cerr << "ordinal checksum " << rows << ' ' << checksum << '\n';
}

} // namespace

/// Verify every kernel before collecting paired timing samples.
int main(int argc, char**) {
    verify();
    if (argc != 1) {
        return 0;
    }
    std::cout << "rows,rank,sample,kernel,ns_per_remap\n";
    measure(3, 1);
    measure(17, 1);
    measure(35, 16);
    measure(257, 255);
    measure(100000, 50001);
    return 0;
}
