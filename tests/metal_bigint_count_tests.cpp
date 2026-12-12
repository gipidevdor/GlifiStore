// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "platform/metal_bigint_count.hpp"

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

using glifistore::ColumnVector;
using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::platform::BigintCountThreshold;
using glifistore::platform::kMaxMetalBigintCountRows;
using glifistore::platform::kMaxMetalBigintCountThresholds;
using glifistore::platform::MetalBigintCount;
using glifistore::platform::MetalBigintCountPlacement;
using glifistore::platform::MetalBigintCountTiling;
using Bigints = ColumnVector<const std::int64_t>;

constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
constexpr auto kAllBits = std::numeric_limits<std::uint64_t>::max();
constexpr auto kSentinel = std::numeric_limits<std::uint32_t>::max();
constexpr std::array kThresholds{BigintCountThreshold{kMin, kMin}, BigintCountThreshold{0, 0},
                                 BigintCountThreshold{0, -1},      BigintCountThreshold{-1, 0},
                                 BigintCountThreshold{0, 0},       BigintCountThreshold{kMax, kMin},
                                 BigintCountThreshold{kMin, kMax}, BigintCountThreshold{kMax - 1, kMax - 1}};

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Converts an unexpected failure into a test diagnostic.
void require_success(const Result<void>& outcome) {
    if (!outcome) {
        throw std::runtime_error(outcome.error().message);
    }
}

/// Reads the packed validity bit for a nullable BIGINT operand.
bool valid(Bigints column, std::size_t row) {
    return column.validity.empty() || (column.validity[row / 64] & (std::uint64_t{1} << (row % 64))) != 0;
}

/// Scans values and validity bits to count the scalar matches.
std::uint32_t reference_count(Bigints left, Bigints right, BigintCountThreshold threshold) {
    std::uint32_t count = 0;
    for (std::size_t row = 0; row < left.values.size(); ++row) {
        if (valid(left, row) && valid(right, row) && left.values[row] > threshold.left_min &&
            right.values[row] > threshold.right_min) {
            ++count;
        }
    }
    return count;
}

/// Compares exact threshold counts with the CPU oracle and checks adjacent sentinels.
void verify_counts(MetalBigintCount& native, Bigints left, Bigints right,
                   std::span<const BigintCountThreshold> thresholds) {
    std::vector<std::uint32_t> actual(thresholds.size() + 2, kSentinel);
    const auto output = std::span(actual).subspan(1, thresholds.size());
    require_success(native.count(thresholds, output));
    require(actual.front() == kSentinel && actual.back() == kSentinel, "count must preserve sentinels");
    for (std::size_t index = 0; index < thresholds.size(); ++index) {
        require(output[index] == reference_count(left, right, thresholds[index]),
                "Metal count differs from the exact CPU predicate");
    }
}

/// Checks preparation and count admission, preserving prior prepared data and output sentinels.
void verify_transition_guards(MetalBigintCount& native) {
    std::array output{kSentinel, kSentinel};
    const auto thresholds = std::span(kThresholds).first(2);
    const auto before_prepare = native.count(thresholds, output);
    require(!before_prepare && before_prepare.error().code == ErrorCode::invalid_argument,
            "new owner must require explicit preparation");

    constexpr std::array<std::int64_t, 3> values{1, 2, 3};
    require_success(native.prepare({values, {}}, {values, {}}));
    const auto mismatched = native.prepare({values, {}}, {std::span(values).first(2), {}});
    constexpr std::array<std::uint64_t, 2> oversized_bitmap{};
    const auto bad_bitmap = native.prepare({values, {}}, {values, oversized_bitmap});
    std::vector<std::int64_t> large(kMaxMetalBigintCountRows + 1);
    const auto oversized_rows = native.prepare({values, {}}, {large, {}});
    require(!mismatched && mismatched.error().code == ErrorCode::invalid_argument && !bad_bitmap &&
                bad_bitmap.error().code == ErrorCode::invalid_argument && !oversized_rows &&
                oversized_rows.error().code == ErrorCode::limit,
            "prepare must check both column limits, lengths and bitmap extents");

    const auto short_result = native.count(thresholds, std::span(output).first(1));
    constexpr std::array<BigintCountThreshold, kMaxMetalBigintCountThresholds + 1> too_many{};
    const auto oversized_thresholds = native.count(too_many, output);
    require(!short_result && short_result.error().code == ErrorCode::invalid_argument &&
                !oversized_thresholds && oversized_thresholds.error().code == ErrorCode::limit &&
                output.front() == kSentinel && output.back() == kSentinel,
            "count rejection must preserve output and check the threshold limit");
    require_success(native.count(thresholds, output));
    require(output == std::array<std::uint32_t, 2>{3, 3}, "failed prepare must preserve the previous batch");

    constexpr std::array<std::uint64_t, 1> all_null{0};
    require_success(native.prepare({values, {}}, {values, all_null}));
    verify_counts(native, {values, {}}, {values, all_null}, kThresholds);

    require_success(native.prepare({}, {}));
    verify_counts(native, {}, {}, kThresholds);
    verify_counts(native, {}, {}, {});
}

/// Compares native and portable count outputs across null and length boundaries.
void verify_native_equivalence(MetalBigintCount& native) {
    constexpr std::array<std::size_t, 13> extents{
        1, 31, 32, 33, 63, 64, 65, 128, 129, 1023, 1024, 1025, kMaxMetalBigintCountRows};
    std::mt19937_64 bits(184828);
    for (const auto rows : extents) {
        std::vector<std::int64_t> left_storage(rows + 1);
        std::vector<std::int64_t> right_storage(rows + 1);
        const auto left = std::span(left_storage).subspan(1);
        const auto right = std::span(right_storage).subspan(1);
        const auto validity_words = (rows + 63) / 64;
        std::vector<std::uint64_t> left_validity(validity_words, kAllBits);
        std::vector<std::uint64_t> right_validity(validity_words, kAllBits);
        constexpr std::array edges{kMax, kMin, std::int64_t{-1}, std::int64_t{0}, std::int64_t{1}};
        for (std::size_t row = 0; row < rows; ++row) {
            left[row] = row < edges.size() ? edges[row] : std::bit_cast<std::int64_t>(bits());
            right[row] = row < edges.size() ? edges[row] : std::bit_cast<std::int64_t>(bits());
            const std::uint64_t bit = std::uint64_t{1} << (row % 64);
            if (row % 3 == 0) {
                left_validity[row / 64] &= ~bit;
            }
            if (row % 5 == 0) {
                right_validity[row / 64] &= ~bit;
            }
        }
        for (const auto left_bitmap :
             {std::span<const std::uint64_t>{}, std::span<const std::uint64_t>{left_validity}}) {
            for (const auto right_bitmap :
                 {std::span<const std::uint64_t>{}, std::span<const std::uint64_t>{right_validity}}) {
                const Bigints a{left, left_bitmap};
                const Bigints b{right, right_bitmap};
                require_success(native.prepare(a, b));
                verify_counts(native, a, b, kThresholds);
                for (const std::size_t width : {1U, 2U, 3U, 4U, 5U}) {
                    verify_counts(native, a, b, std::span(kThresholds).first(width));
                }
                verify_counts(native, a, b, std::span(kThresholds).subspan(2, 1));
            }
        }

        if (rows == kMaxMetalBigintCountRows) {
            std::array<BigintCountThreshold, kMaxMetalBigintCountThresholds> batch;
            for (auto& threshold : batch) {
                threshold = {std::bit_cast<std::int64_t>(bits()), std::bit_cast<std::int64_t>(bits())};
            }
            verify_counts(native, {left, left_validity}, {right, right_validity}, batch);
            verify_counts(native, {left, left_validity}, {right, right_validity},
                          std::span(batch).last(batch.size() - 1));
            verify_counts(native, {left, left_validity}, {right, right_validity}, batch);
        }
    }
}

/// Compares sparse native counts across compacted tile boundaries.
void verify_compacted_tile_boundaries(MetalBigintCount& native) {
    constexpr std::size_t rows = 3601;
    constexpr std::size_t words = (rows + 63) / 64;
    std::array<std::int64_t, rows> left{};
    std::array<std::int64_t, rows> right{};
    for (std::size_t row = 0; row < rows; ++row) {
        left[row] = static_cast<std::int64_t>(row % 7) - 3;
        right[row] = static_cast<std::int64_t>(row % 13) - 6;
    }
    for (const std::size_t jointly_valid : {0U, 1023U, 1024U, 1025U, 1200U, 1201U, 3601U}) {
        std::array<std::uint64_t, words> left_bits{};
        std::array<std::uint64_t, words> right_bits{};
        left_bits.back() = kAllBits << (rows % 64);
        right_bits.back() = left_bits.back();
        for (std::size_t row = 0; row < rows; ++row) {
            const auto rank = (row * 17) % rows;
            const auto bit = std::uint64_t{1} << (row % 64);
            if (rank < jointly_valid || rank % 2 == 0) {
                left_bits[row / 64] |= bit;
            }
            if (rank < jointly_valid || rank % 2 != 0) {
                right_bits[row / 64] |= bit;
            }
        }
        const Bigints a{left, left_bits};
        const Bigints b{right, right_bits};
        require_success(native.prepare(a, b));
        verify_counts(native, a, b, kThresholds);
        verify_counts(native, a, b, std::span(kThresholds).subspan(2, 1));
    }
}

/// Checks each single threshold on a five-row nullable fixture with the requested GPU-only tiling.
void verify_gpu_only_single_pair(MetalBigintCountTiling tiling) {
    auto native = MetalBigintCount::open(tiling, MetalBigintCountPlacement::gpu_only);
    require(native.has_value(), "GPU-only control opens on the admitted device");
    const std::array values{kMin, std::int64_t{-1}, std::int64_t{0}, std::int64_t{1}, kMax};
    const std::array bitmap{kAllBits ^ std::uint64_t{0b10010}};
    require_success(native->prepare({values, bitmap}, {values, {}}));
    for (const auto& bounds : kThresholds) {
        verify_counts(*native, {values, bitmap}, {values, {}}, std::span{&bounds, std::size_t{1}});
    }
}

/// Checks prepared batch owns values and combined validity.
void verify_owned_batch_and_movement(MetalBigintCount& native) {
    {
        std::array<std::int64_t, 3> left{10, 11, 12};
        std::array<std::int64_t, 3> right{20, 21, 22};
        std::array<std::uint64_t, 1> left_bits{0b101};
        std::array<std::uint64_t, 1> right_bits{0b011};
        require_success(native.prepare({left, left_bits}, {right, right_bits}));
        left.fill(kMin);
        right.fill(kMin);
        left_bits.fill(0);
        right_bits.fill(0);
    }

    const auto storage_bytes = native.storage_bytes();
    auto moved = std::move(native);
    std::array output{kSentinel, kSentinel};
    constexpr std::array thresholds{BigintCountThreshold{0, 0}, BigintCountThreshold{10, 0}};
    // C.64: moving the context leaves its source inactive and releases its reported capacity.
    // NOLINTBEGIN(bugprone-use-after-move)
    const auto inactive = native.count(thresholds, output);
    const auto inactive_prepare = native.prepare({}, {});
    const auto inactive_bytes = native.storage_bytes();
    // NOLINTEND(bugprone-use-after-move)
    require(!inactive && inactive.error().code == ErrorCode::invalid_argument && !inactive_prepare &&
                inactive_prepare.error().code == ErrorCode::invalid_argument && output.front() == kSentinel &&
                output.back() == kSentinel && inactive_bytes == 0 && moved.storage_bytes() == storage_bytes,
            "moving transfers buffers and deactivates the source");
    require_success(moved.count(thresholds, output));
    require(output == std::array<std::uint32_t, 2>{1, 0}, "prepared batch owns values and combined validity");
    native = std::move(moved);
    require_success(native.count(thresholds, output));
    require(output == std::array<std::uint32_t, 2>{1, 0} && native.storage_bytes() == storage_bytes,
            "move assignment must transfer the prepared batch");
}

} // namespace

/// Compares native and portable nullable BIGINT counts at boundary shapes.
int main() {
    try {
        const auto invalid = MetalBigintCount::open(static_cast<MetalBigintCountTiling>(-1));
        require(!invalid && invalid.error().code == ErrorCode::invalid_argument,
                "opening must reject an unknown tiling mode");
        const auto invalid_placement = MetalBigintCount::open(MetalBigintCountTiling::single_threshold,
                                                              static_cast<MetalBigintCountPlacement>(-1));
        require(!invalid_placement && invalid_placement.error().code == ErrorCode::invalid_argument,
                "opening must reject an unknown placement mode");
        for (const auto tiling :
             {MetalBigintCountTiling::single_threshold, MetalBigintCountTiling::four_thresholds}) {
            auto native = tiling == MetalBigintCountTiling::single_threshold ? MetalBigintCount::open()
                                                                             : MetalBigintCount::open(tiling);
            if (!native) {
                if (native.error().code == ErrorCode::unsupported) {
                    std::cout << native.error().message << '\n';
                    return 77;
                }
                throw std::runtime_error(native.error().message);
            }
            require(native->storage_bytes() > 0 && native->storage_bytes() < 2 * 1024 * 1024,
                    "Metal numerical buffers must remain bounded");
            verify_transition_guards(*native);
            verify_native_equivalence(*native);
            verify_compacted_tile_boundaries(*native);
            verify_owned_batch_and_movement(*native);
            verify_gpu_only_single_pair(tiling);
        }
        std::cout << "Metal one- and four-threshold BIGINT exact count and ownership checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
