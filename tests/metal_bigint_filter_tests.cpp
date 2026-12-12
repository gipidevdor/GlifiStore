// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "platform/metal_bigint_filter.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::platform::bigint_greater_than_scalar;
using glifistore::platform::BigintFilterBackend;
using glifistore::platform::kMaxMetalBigintFilterRows;
using glifistore::platform::MetalBigintFilter;

constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
constexpr std::array<std::int64_t, 5> kEdges{kMin, -1, 0, 1, kMax};
constexpr std::array<std::uint8_t, 5> kValidity{1, 0, 255, 0, 2};
constexpr std::array<std::uint8_t, 5> kSelected{0, 0, 0, 0, 1};

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Checks scalar owner must evaluate exact signed values and validity.
void verify_arguments_and_scalar() {
    const auto empty = MetalBigintFilter::open(0);
    const auto oversized = MetalBigintFilter::open(kMaxMetalBigintFilterRows + 1);
    require(!empty && empty.error().code == ErrorCode::invalid_argument, "zero capacity must be rejected");
    require(!oversized && oversized.error().code == ErrorCode::invalid_argument,
            "capacity above the global bound must be rejected");

    MetalBigintFilter scalar;
    std::array<std::uint8_t, 5> selection{9, 8, 7, 6, 5};
    const auto sentinel = selection;
    const auto mismatched = scalar.filter(kEdges, std::span(kValidity).first(4), 0, selection);
    const auto short_selection =
        bigint_greater_than_scalar(kEdges, kValidity, 0, std::span(selection).first(4));
    require(!mismatched && mismatched.error().code == ErrorCode::invalid_argument && selection == sentinel,
            "mismatched validity span must preserve output");
    require(!short_selection && short_selection.error().code == ErrorCode::invalid_argument &&
                selection == sentinel,
            "mismatched output span must preserve output");

    std::vector<std::int64_t> values(kMaxMetalBigintFilterRows + 1);
    std::vector<std::uint8_t> output(values.size(), 7);
    const auto excessive = scalar.filter(values, {}, 0, output);
    require(!excessive && excessive.error().code == ErrorCode::limit &&
                std::ranges::all_of(output, [](std::uint8_t byte) { return byte == 7; }),
            "oversized batch must preserve output");

    const auto used = scalar.filter(kEdges, kValidity, 0, selection);
    require(used && *used == BigintFilterBackend::scalar && selection == kSelected,
            "scalar owner must evaluate exact signed values and validity");
    const auto all_valid = bigint_greater_than_scalar(kEdges, {}, 0, selection);
    constexpr std::array<std::uint8_t, 5> all_valid_selected{0, 0, 0, 1, 1};
    require(all_valid && selection == all_valid_selected, "empty validity means all valid");
    const auto empty_batch = scalar.filter({}, {}, kMax, {});
    require(empty_batch && *empty_batch == BigintFilterBackend::scalar, "empty batch requires no device");
}

/// Checks equivalence case must execute on Metal.
void verify_native_equivalence(MetalBigintFilter& native) {
    constexpr std::array<std::size_t, 10> extents{1,   31,  32,  33,   127,
                                                  128, 129, 257, 8191, kMaxMetalBigintFilterRows};
    std::mt19937_64 bits(785100);
    for (const auto count : extents) {
        // Offset the source and destination and verify surrounding sentinels.
        std::vector<std::int64_t> value_storage(count + 1);
        auto values = std::span(value_storage).subspan(1);
        std::vector<std::uint8_t> validity(count);
        for (std::size_t row = 0; row < count; ++row) {
            values[row] = row < kEdges.size() ? kEdges[row] : std::bit_cast<std::int64_t>(bits());
            validity[row] = static_cast<std::uint8_t>(bits() & 3U);
        }
        std::vector<std::uint8_t> expected(count);
        std::vector<std::uint8_t> actual(count + 2, 7);
        const auto selection = std::span(actual).subspan(1, count);
        for (const auto threshold : kEdges) {
            for (const auto valid :
                 {std::span<const std::uint8_t>{}, std::span<const std::uint8_t>{validity}}) {
                const auto reference = bigint_greater_than_scalar(values, valid, threshold, expected);
                require(reference.has_value(), "admit reference batch");
                std::ranges::fill(selection, std::uint8_t{7});
                const auto used = native.filter(values, valid, threshold, selection);
                require(used && *used == BigintFilterBackend::metal,
                        "equivalence case must execute on Metal");
                require(std::ranges::equal(expected, selection) && actual.front() == 7 && actual.back() == 7,
                        "native output mismatch or out-of-range selection write");
            }
        }
    }
}

/// Checks over-capacity batch must recompute the whole mask with the scalar reference.
void verify_whole_batch_capacity_fallback() {
    auto small = MetalBigintFilter::open(2);
    require(small.has_value(), "open small Metal batch");
    std::array<std::uint8_t, 5> selection{7, 7, 7, 7, 7};
    const auto fallback = small->filter(kEdges, kValidity, 0, selection);
    require(fallback && *fallback == BigintFilterBackend::scalar && selection == kSelected,
            "over-capacity batch must recompute the whole mask with the scalar reference");
    const auto used = small->filter(std::span(kEdges).last(2), std::span(kValidity).last(2), 0,
                                    std::span(selection).last(2));
    require(used && *used == BigintFilterBackend::metal && selection == kSelected,
            "capacity fallback must leave the native context reusable");

    auto moved = std::move(*small);
    const auto source = small->filter(kEdges, kValidity, 0, selection);
    const auto destination = moved.filter(std::span(kEdges).last(2), {}, 0, std::span(selection).last(2));
    require(source && *source == BigintFilterBackend::scalar && destination &&
                *destination == BigintFilterBackend::metal && selection[3] == 1 && selection[4] == 1,
            "move transfers native context and leaves the source in scalar mode");
}

} // namespace

/// Runs argument, scalar fallback and signed nullable filter equivalence cases.
int main() {
    try {
        verify_arguments_and_scalar();
        auto native = MetalBigintFilter::open(kMaxMetalBigintFilterRows);
        if (!native && native.error().code == ErrorCode::unsupported) {
            std::cout << native.error().message << '\n';
            return 77;
        }
        if (!native) {
            std::cerr << native.error().message << '\n';
            return 1;
        }
        verify_native_equivalence(*native);
        verify_whole_batch_capacity_fallback();
        std::cout << "Metal BIGINT exact mask and scalar fallback checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
