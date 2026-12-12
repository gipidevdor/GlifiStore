// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "platform/metal_bigint_filter.hpp"

#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <random>
#include <span>
#include <vector>

namespace {

using glifistore::platform::bigint_greater_than_scalar;
using glifistore::platform::BigintFilterBackend;
using glifistore::platform::kMaxMetalBigintFilterRows;
using glifistore::platform::MetalBigintFilter;
using Clock = std::chrono::steady_clock;
using Nanoseconds = std::chrono::nanoseconds;
static_assert(Clock::is_steady);

/// Checks the GPU mask against the scalar oracle and times both routes in alternating order.
bool measure(MetalBigintFilter& filter, std::span<const std::int64_t> values,
             std::span<const std::uint8_t> validity) {
    constexpr std::int64_t threshold = -17;
    std::vector<std::uint8_t> expected(values.size());
    if (const auto result = bigint_greater_than_scalar(values, validity, threshold, expected); !result) {
        std::cerr << result.error().message << '\n';
        return false;
    }
    std::vector<std::uint8_t> output(values.size());
    if (const auto warm = filter.filter(values, validity, threshold, output);
        !warm || *warm != BigintFilterBackend::metal || output != expected) {
        std::cerr << "Metal warm-up did not produce the exact GPU mask\n";
        return false;
    }
    for (std::size_t pair = 0; pair < 21; ++pair) {
        const auto sample = [&](bool metal) {
            const auto start = Clock::now();
            const bool processed = [&] {
                if (metal) {
                    const auto result = filter.filter(values, validity, threshold, output);
                    return result && *result == BigintFilterBackend::metal;
                }
                return bigint_greater_than_scalar(values, validity, threshold, output).has_value();
            }();
            const auto elapsed = std::chrono::duration_cast<Nanoseconds>(Clock::now() - start);
            if (!processed || output != expected) {
                return false;
            }
            std::cout << "{\"backend\":\"" << (metal ? "metal" : "scalar") << "\",\"rows\":" << values.size()
                      << ",\"nullable\":" << (validity.empty() ? "false" : "true") << ",\"pair\":" << pair
                      << ",\"elapsed_ns\":" << elapsed.count() << "}\n";
            return true;
        };
        if (!(pair % 2 == 0 ? sample(false) && sample(true) : sample(true) && sample(false))) {
            std::cerr << "Metal or scalar sample disagreed with the exact reference mask\n";
            return false;
        }
    }
    return true;
}

/// Seeds signed columns and validity flags, then times setup and matching fixture sizes.
bool run() {
    std::mt19937_64 random{324059};
    std::vector<std::int64_t> values(kMaxMetalBigintFilterRows);
    std::vector<std::uint8_t> validity(kMaxMetalBigintFilterRows);
    for (std::size_t index = 0; index < values.size(); ++index) {
        values[index] = std::bit_cast<std::int64_t>(random());
        validity[index] = static_cast<std::uint8_t>(random() % 4 != 0);
    }
    const auto start = Clock::now();
    auto filter = MetalBigintFilter::open(values.size());
    const auto elapsed = std::chrono::duration_cast<Nanoseconds>(Clock::now() - start);
    if (!filter) {
        std::cerr << filter.error().message << '\n';
        return false;
    }
    std::cout << "{\"operation\":\"open\",\"capacity\":" << values.size()
              << ",\"elapsed_ns\":" << elapsed.count() << "}\n";
    for (const auto rows : {std::size_t{256}, std::size_t{4'096}, std::size_t{32'768}, values.size()}) {
        const auto input = std::span{values}.first(rows);
        if (!measure(*filter, input, {}) || !measure(*filter, input, std::span{validity}.first(rows))) {
            return false;
        }
    }
    return true;
}

} // namespace

/// Runs the filter campaign and reports setup or correctness failure.
int main() {
    try {
        return run() ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
