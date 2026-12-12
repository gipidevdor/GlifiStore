// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/packed_bigint_match.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using namespace glifistore::platform;
using Clock = std::chrono::steady_clock;
using Matcher = std::uint64_t (*)(std::span<const std::int64_t>, std::int64_t) noexcept;

struct Workload {
    std::string_view name;
    std::size_t offset;
    std::size_t length;
    std::size_t periodicity;
};

constexpr std::array workloads{
    Workload{"aligned_sparse", 0, 64, 59},
    Workload{"aligned_dense", 0, 64, 2},
    Workload{"unaligned_tail", 1, 63, 23},
    Workload{"unaligned_short", 1, 7, 3},
};

struct alignas(16) Input {
    std::array<std::int64_t, kPackedBigintMatchRows + 1> values{};
    std::int64_t key = 0;
    std::uint64_t expected = 0;
};

constexpr std::array<std::int64_t, 4> key_choices{std::numeric_limits<std::int64_t>::min(), -1, 0,
                                                  std::numeric_limits<std::int64_t>::max()};

std::vector<Input> prepare(const Workload& workload, Matcher matcher) {
    constexpr std::size_t cases = 4096;
    std::vector<Input> inputs(cases);
    for (std::size_t ordinal = 0; ordinal < cases; ++ordinal) {
        auto& input = inputs[ordinal];
        input.key = key_choices[ordinal % key_choices.size()];
        const auto other = key_choices[(ordinal + 1) % key_choices.size()];
        for (std::size_t lane = 0; lane < workload.length; ++lane) {
            const bool match = (ordinal + lane) % workload.periodicity == 0;
            input.values[workload.offset + lane] = match ? input.key : other;
            input.expected |= static_cast<std::uint64_t>(match) << lane;
        }
        if (matcher(std::span(input.values).subspan(workload.offset, workload.length), input.key) !=
            input.expected) {
            throw std::runtime_error("kernel mask differs from independently enumerated lane bits");
        }
    }
    return inputs;
}

std::int64_t observe(std::span<const Input> inputs, const Workload& workload, Matcher matcher,
                     std::uint64_t expected) {
    std::uint64_t checksum = 0;
    const auto start = Clock::now();
    for (const auto& input : inputs) {
        checksum += matcher(std::span(input.values).subspan(workload.offset, workload.length), input.key);
    }
    const auto end = Clock::now();
    if (checksum != expected) {
        throw std::runtime_error("kernel timed checksum differs");
    }
    return std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) {
        throw std::runtime_error("usage: kernel MODE WORKLOAD");
    }
    const std::string_view mode = argv[1];
    if (mode != "scalar" && mode != "neon") {
        throw std::runtime_error("unknown kernel comparison mode");
    }
    if (mode == "neon" && !packed_bigint_match_neon_available()) {
        throw std::runtime_error("native NEON target was not admitted");
    }
    const auto found = std::ranges::find(workloads, std::string_view(argv[2]), &Workload::name);
    if (found == workloads.end()) {
        throw std::runtime_error("unknown kernel workload");
    }
    const Matcher match = mode == "neon" ? packed_bigint_equal_mask : packed_bigint_equal_mask_scalar;
    const auto inputs = prepare(*found, match);
    std::uint64_t expected = 0;
    for (const auto& input : inputs) {
        expected += input.expected;
    }
    static_cast<void>(observe(inputs, *found, match, expected));
    std::cout << mode << '\t' << found->name << '\t' << inputs.size();
    constexpr std::size_t samples = 65;
    for (std::size_t sample = 0; sample < samples; ++sample) {
        std::cout << '\t' << observe(inputs, *found, match, expected);
    }
    std::cout << '\n';
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
