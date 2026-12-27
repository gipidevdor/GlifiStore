// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "platform/metal_bigint_order.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::Value;
using glifistore::platform::BigintOrdering;
using glifistore::platform::kMaxMetalBigintOrderRows;
using glifistore::platform::MetalBigintOrder;
using glifistore::platform::MetalBigintOrderPlacement;

constexpr auto kSentinel = std::numeric_limits<std::uint32_t>::max();
constexpr auto kMinimum = std::numeric_limits<std::int64_t>::min();
constexpr auto kMaximum = std::numeric_limits<std::int64_t>::max();

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

/// Checks that row bound is checked before native allocation or dispatch.
void errors_and_moves(MetalBigintOrder& native) {
    const std::array<Value, 3> invalid{kMinimum, true, kMaximum};
    std::array output{kSentinel, kSentinel, kSentinel};
    const auto invalid_tag = native.order(invalid, {}, output);
    require(!invalid_tag && invalid_tag.error().code == ErrorCode::invalid_argument &&
                invalid_tag.error().offset == 1 &&
                std::ranges::all_of(output, [](auto x) { return x == kSentinel; }),
            "unsupported tag preserves output even after a key has been staged");

    const auto wrong_size = native.order(invalid, {}, std::span{output}.first(1));
    require(!wrong_size && wrong_size.error().code == ErrorCode::invalid_argument && output[0] == kSentinel,
            "invalid extent preserves output");
    std::vector<Value> oversized(kMaxMetalBigintOrderRows + 1);
    const auto exceeded = native.order(oversized, {}, output);
    require(!exceeded && exceeded.error().code == ErrorCode::limit && output[0] == kSentinel,
            "row bound is checked before native allocation or dispatch");

    auto moved = std::move(native);
    // C.64: moving the context leaves the source inactive, with order() returning invalid_argument.
    // NOLINTNEXTLINE(bugprone-use-after-move)
    const auto inactive = native.order(invalid, {}, output);
    require(!inactive && inactive.error().code == ErrorCode::invalid_argument && output[0] == kSentinel,
            "moved-from owner rejects use");
    const auto empty = moved.order({}, {}, {});
    require(empty && empty->pack.count() == 0 && empty->submit_and_wait.count() == 0,
            "empty ordering reuses the native owner without dispatch");
    native = std::move(moved);
}

/// Checks descending with nulls first and stable duplicate order.
void exact_orders(MetalBigintOrder& native) {
    const std::array<Value, 7> values{kMinimum,         std::int64_t{-1}, Value{},        kMaximum,
                                      std::int64_t{-1}, Value{},          std::int64_t{0}};
    constexpr std::array<std::uint32_t, values.size()> ascending{0, 1, 4, 6, 3, 2, 5};
    constexpr std::array<std::uint32_t, values.size()> descending{2, 5, 3, 6, 1, 4, 0};
    std::array<std::uint32_t, values.size()> output{};
    const auto asc = native.order(values, {}, output);
    require(asc && output == ascending, "ascending with nulls last and stable duplicate order");
    const auto desc = native.order(values, {true, true}, output);
    require(desc && output == descending, "descending with nulls first and stable duplicate order");
}

/// Checks that an invalid late tag preserves automatic output.
void automatic_orders() {
    auto native = MetalBigintOrder::open();
    require(native.has_value(), "automatic control opens on an admitted device");
    const std::array<Value, 5> numbers{kMinimum, std::int64_t{-1}, std::int64_t{-1}, std::int64_t{0},
                                       kMaximum};
    constexpr std::array<std::uint32_t, 7> identity{0, 1, 2, 3, 4, 5, 6};
    for (const bool descending : {false, true}) {
        for (const bool nulls_first : {false, true}) {
            std::array<Value, 7> input{};
            auto non_null = std::span{input}.subspan(nulls_first ? 2U : 0U, numbers.size());
            std::ranges::copy(numbers, non_null.begin());
            if (descending) {
                std::ranges::reverse(non_null);
            }
            std::array<std::uint32_t, 7> output{};
            const auto result = native->order(input, {descending, nulls_first}, output);
            require(result && output == identity && result->submit_and_wait.count() == 0 &&
                        result->gpu.count() == 0,
                    "already ordered rows keep stable ordinals and skip submission");
            input.back() = true;
            output.fill(kSentinel);
            const auto invalid = native->order(input, {descending, nulls_first}, output);
            require(!invalid && invalid.error().offset == input.size() - 1 &&
                        std::ranges::all_of(output, [](auto value) { return value == kSentinel; }),
                    "an invalid late tag preserves automatic output");
        }
    }
    const std::array<Value, 5> late_inversion{kMinimum, std::int64_t{0}, std::int64_t{2}, kMaximum,
                                              std::int64_t{-1}};
    constexpr std::array<std::uint32_t, 5> sorted{0, 4, 1, 2, 3};
    std::array<std::uint32_t, 5> output{};
    const auto result = native->order(late_inversion, {}, output);
    require(result && output == sorted && result->submit_and_wait.count() > 0,
            "an inversion at the last row dispatches with all keys present");
}

/// Checks that native ordering matches signed stable oracle.
void sizes_and_distributions(MetalBigintOrder& native) {
    constexpr std::array<std::size_t, 10> sizes{1,    31,   511,  512,    513,
                                                1023, 1024, 1025, 65'537, kMaxMetalBigintOrderRows};
    std::mt19937_64 random(4'294'967'311);
    for (const auto size : sizes) {
        std::vector<Value> values(size);
        std::vector<std::uint32_t> expected(size);
        std::vector<std::uint32_t> output(size, kSentinel);
        for (std::size_t index = 0; index < size; ++index) {
            if (index % 7 != 0) {
                const auto value = std::bit_cast<std::int64_t>(random());
                values[index] = index % 2 == 0 ? value % 5 : value;
            }
        }
        // Include a reverse-order range spanning two local tiles.
        if (size == 1025) {
            for (std::size_t index = 0; index < size; ++index) {
                values[index] = static_cast<std::int64_t>(size - index);
            }
        }
        for (const bool descending : {false, true}) {
            for (const bool nulls_first : {false, true}) {
                const BigintOrdering ordering{descending, nulls_first};
                std::iota(expected.begin(), expected.end(), std::uint32_t{0});
                std::stable_sort(expected.begin(), expected.end(),
                                 [&](std::uint32_t left, std::uint32_t right) {
                                     const auto* a = std::get_if<std::int64_t>(&values[left]);
                                     const auto* b = std::get_if<std::int64_t>(&values[right]);
                                     if (a && b) {
                                         return descending ? *b < *a : *a < *b;
                                     }
                                     return nulls_first ? !a && b : a && !b;
                                 });
                const auto result = native.order(values, ordering, output);
                require(result.has_value() && output == expected,
                        "native ordering matches signed stable oracle");
            }
        }
    }
}

} // namespace

/// Runs supported placement and reference ordering cases on native inputs.
int main() {
    try {
        const auto unknown = MetalBigintOrder::open(static_cast<MetalBigintOrderPlacement>(-1));
        require(!unknown && unknown.error().code == ErrorCode::invalid_argument, "unknown placement rejects");
        auto native = MetalBigintOrder::open(MetalBigintOrderPlacement::gpu_only);
        if (!native) {
            std::cerr << native.error().message << '\n';
            return native.error().code == ErrorCode::unsupported ? 77 : 1;
        }
        errors_and_moves(*native);
        exact_orders(*native);
        sizes_and_distributions(*native);
        automatic_orders();
        std::cout << "Metal BIGINT order passed 42 GPU cases and automatic identity/rejection checks\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
