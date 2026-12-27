// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "platform/metal_bigint_order.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <span>
#include <string_view>
#include <vector>

namespace {

using glifistore::Value;
using glifistore::platform::BigintOrdering;
using glifistore::platform::BigintOrderKey;
using glifistore::platform::encode_bigint_order_key;
using glifistore::platform::kMaxMetalBigintOrderRows;
using glifistore::platform::MetalBigintOrder;
using glifistore::platform::MetalBigintOrderTiming;
using Clock = std::chrono::steady_clock;
using Nanoseconds = std::chrono::nanoseconds;
static_assert(Clock::is_steady);

enum class Mode { compare, radix, metal };
constexpr std::array kModes{Mode::compare, Mode::radix, Mode::metal};

/// Names the comparison, radix or Metal ordering route.
std::string_view mode_name(Mode mode) {
    switch (mode) {
    case Mode::compare:
        return "cpu_comparison";
    case Mode::radix:
        return "cpu_radix";
    case Mode::metal:
        return "metal";
    }
}

/// Builds the exact ordinal oracle with signed order, NULL placement and stable ties.
void comparison_order(std::span<const Value> values, BigintOrdering ordering,
                      std::span<std::uint32_t> ordinals) {
    std::iota(ordinals.begin(), ordinals.end(), std::uint32_t{0});
    std::ranges::sort(ordinals, [values, ordering](std::uint32_t left, std::uint32_t right) {
        const auto* left_key = std::get_if<std::int64_t>(&values[left]);
        const auto* right_key = std::get_if<std::int64_t>(&values[right]);
        if ((left_key == nullptr) != (right_key == nullptr)) {
            return (left_key == nullptr) == ordering.nulls_first;
        }
        if (left_key && *left_key != *right_key) {
            return ordering.descending ? *left_key > *right_key : *left_key < *right_key;
        }
        return left < right;
    });
}

constexpr std::size_t kPasses = 9;
constexpr std::uint32_t kDigitMask = 255;

/// Extracts the current radix digit, reserving the final pass for the NULL bucket.
std::uint32_t digit(const BigintOrderKey& key, std::size_t pass) {
    if (pass == kPasses - 1) {
        return key[0];
    }
    return (key[2 - pass / 4] >> ((pass % 4) * 8)) & kDigitMask;
}

/// Histograms encoded keys and applies stable scatter passes to produce their ordinals.
bool radix_order(std::span<const Value> values, BigintOrdering ordering, std::span<std::uint32_t> ordinals,
                 std::span<BigintOrderKey> entries, std::span<BigintOrderKey> scratch) {
    std::array<std::array<std::uint32_t, kDigitMask + 1>, kPasses> histogram{};
    for (std::uint32_t index = 0; index < values.size(); ++index) {
        const auto entry = encode_bigint_order_key(values[index], index, ordering);
        if (!entry) {
            return false;
        }
        entries[index] = *entry;
        for (std::size_t pass = 0; pass < kPasses; ++pass) {
            ++histogram[pass][digit(*entry, pass)];
        }
    }
    // Stable scatter keeps the input ordinal as the tie breaker without another radix pass.
    for (std::size_t pass = 0; pass < kPasses; ++pass) {
        auto& counts = histogram[pass];
        if (std::ranges::contains(counts, values.size())) {
            continue;
        }
        std::uint32_t offset = 0;
        for (auto& count : counts) {
            const auto length = count;
            count = offset;
            offset += length;
        }
        for (const auto& entry : entries) {
            scratch[counts[digit(entry, pass)]++] = entry;
        }
        std::swap(entries, scratch);
    }
    std::ranges::transform(entries, ordinals.begin(), [](const auto& entry) { return entry[3]; });
    return true;
}

/// Rotates sorting routes and checks every output against the comparison oracle.
bool measure(MetalBigintOrder& native, std::size_t rows, bool mixed) {
    constexpr int kWarmupSamples = 3;
    constexpr int kMeasuredSamples = 21;
    std::mt19937_64 random(72'350);
    std::vector<Value> values(rows);
    for (std::size_t index = 0; index < values.size(); ++index) {
        const auto key = std::bit_cast<std::int64_t>(random());
        if (!mixed || index % 10 != 0) {
            values[index] = mixed && index % 3 == 0 ? key % 9 : key;
        }
    }
    values[0] = std::numeric_limits<std::int64_t>::min();
    values[1] = std::numeric_limits<std::int64_t>::max();
    std::vector<BigintOrderKey> radix_entries(rows);
    std::vector<BigintOrderKey> radix_scratch(rows);
    std::vector<std::uint32_t> expected(rows);
    std::vector<std::uint32_t> ordinals(rows);
    for (int sample = -kWarmupSamples; sample < kMeasuredSamples; ++sample) {
        const auto sequence = static_cast<std::size_t>(sample + kWarmupSamples);
        const BigintOrdering ordering{sequence % 2 == 0, sequence % 4 < 2};
        comparison_order(values, ordering, expected);
        for (std::size_t slot = 0; slot < kModes.size(); ++slot) {
            const auto mode = kModes[(sequence + slot) % kModes.size()];
            MetalBigintOrderTiming timing;
            const auto start = Clock::now();
            if (mode == Mode::compare) {
                comparison_order(values, ordering, ordinals);
            } else if (mode == Mode::radix) {
                if (!radix_order(values, ordering, ordinals, radix_entries, radix_scratch)) {
                    return false;
                }
            } else {
                const auto result = native.order(values, ordering, ordinals);
                if (!result) {
                    std::cerr << result.error().message << '\n';
                    return false;
                }
                timing = *result;
            }
            const auto elapsed = std::chrono::duration_cast<Nanoseconds>(Clock::now() - start);
            if (ordinals != expected) {
                std::cerr << "BIGINT order mismatch for " << mode_name(mode) << '\n';
                return false;
            }
            if (sample >= 0) {
                std::cout << "{\"operation\":\"order\",\"backend\":\"" << mode_name(mode)
                          << "\",\"rows\":" << rows << ",\"mixed\":" << (mixed ? "true" : "false")
                          << ",\"sample\":" << sample
                          << ",\"descending\":" << (ordering.descending ? "true" : "false")
                          << ",\"nulls_first\":" << (ordering.nulls_first ? "true" : "false")
                          << ",\"elapsed_ns\":" << elapsed.count();
                if (mode == Mode::metal) {
                    std::cout << ",\"pack_ns\":" << timing.pack.count()
                              << ",\"submit_wait_ns\":" << timing.submit_and_wait.count()
                              << ",\"read_ordinals_ns\":" << timing.read_ordinals.count()
                              << ",\"gpu_ns\":" << timing.gpu.count();
                }
                std::cout << "}\n";
            }
        }
    }
    return true;
}

/// Measures pipeline setup separately from ordering dense and mixed fixtures.
bool run() {
    const auto start = Clock::now();
    auto native = MetalBigintOrder::open(glifistore::platform::MetalBigintOrderPlacement::gpu_only);
    const auto setup = std::chrono::duration_cast<Nanoseconds>(Clock::now() - start);
    if (!native) {
        std::cerr << native.error().message << '\n';
        return false;
    }
    std::cout << "{\"operation\":\"setup\",\"backend\":\"metal\",\"elapsed_ns\":" << setup.count() << "}\n";
    for (const auto rows :
         {std::size_t{4'096}, std::size_t{32'768}, std::size_t{65'536}, kMaxMetalBigintOrderRows}) {
        if (!measure(*native, rows, false) || !measure(*native, rows, true)) {
            return false;
        }
    }
    return true;
}

} // namespace

/// Runs the ordering campaign and reports setup or correctness failure.
int main() {
    try {
        return run() ? 0 : 1;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
