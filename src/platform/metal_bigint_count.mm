// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "metal_bigint_count.hpp"

#include "target.hpp"

#include <Metal/Metal.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <functional>
#include <limits>
#include <new>
#include <optional>
#include <string>
#include <utility>

namespace glifistore::platform {
namespace {

constexpr std::uint32_t kThreads = 128;
constexpr std::uint32_t kSimdWidth = 32;
constexpr std::uint32_t kTileRows = 8 * kThreads;
constexpr std::uint32_t kGroupedThresholds = 4;
constexpr std::size_t kBitsPerWord = 64;
constexpr auto kFullBitmapWord = std::numeric_limits<std::uint64_t>::max();
constexpr auto kBitmapWords = (kMaxMetalBigintCountRows + kBitsPerWord - 1) / kBitsPerWord;
constexpr auto kMaxTiles = (kMaxMetalBigintCountRows + kTileRows - 1) / kTileRows;
constexpr auto kPartialBytes = kMaxTiles * kMaxMetalBigintCountThresholds * sizeof(std::uint32_t);
constexpr auto kResultBytes = kMaxMetalBigintCountThresholds * sizeof(std::uint32_t);
constexpr auto kValueBytes = kMaxMetalBigintCountRows * sizeof(std::int64_t);
constexpr auto kBitmapBytes = kBitmapWords * sizeof(std::uint64_t);
constexpr auto kThresholdWords = 2 * kMaxMetalBigintCountThresholds;
constexpr auto kStorageBytes = 2 * kValueBytes + kBitmapBytes + kPartialBytes + kResultBytes;

static_assert(kOperatingSystem == OperatingSystem::macos);
static_assert(std::endian::native == std::endian::little);
static_assert(kThreads % kSimdWidth == 0 && kThreads / kSimdWidth <= kSimdWidth);
static_assert(kMaxTiles <= kThreads);
static_assert(kMaxMetalBigintCountRows <= std::numeric_limits<std::uint32_t>::max() - kTileRows);
static_assert(kMaxTiles * kMaxMetalBigintCountThresholds <= std::numeric_limits<std::uint32_t>::max());
static_assert(kMaxMetalBigintCountThresholds % kGroupedThresholds == 0);
static_assert(kThresholdWords * sizeof(std::int64_t) < 4096);
static_assert(kStorageBytes < 2 * 1024 * 1024);

constexpr char kShader[] = R"metal(
#include <metal_stdlib>
using namespace metal;

uint sum_threads(uint value, threadgroup uint* totals, uint simd_group, uint simd_lane) {
    const uint partial = simd_sum(value);
    if (simd_lane == 0) {
        totals[simd_group] = partial;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (simd_group == 0) {
        return simd_sum(simd_lane < THREADS_PER_GROUP / SIMD_WIDTH ? totals[simd_lane] : 0u);
    }
    return 0u;
}

#if THRESHOLDS_PER_GROUP == 1
kernel void count_tiles(device const long* left [[buffer(0)]],
                        device const long* right [[buffer(1)]],
                        device const ulong* validity [[buffer(2)]],
                        constant long* thresholds [[buffer(3)]],
                        constant uint& rows [[buffer(4)]],
                        constant uint& has_validity [[buffer(5)]],
                        constant uint& tiles [[buffer(6)]],
                        device uint* partials [[buffer(7)]],
                        device uint* results [[buffer(8)]],
                        uint2 group [[threadgroup_position_in_grid]],
                        uint lane [[thread_index_in_threadgroup]],
                        uint simd_group [[simdgroup_index_in_threadgroup]],
                        uint simd_lane [[thread_index_in_simdgroup]]) {
    const long left_min = thresholds[2 * group.y];
    const long right_min = thresholds[2 * group.y + 1];
    const uint start = group.x * TILE_ROWS;
    const uint end = min(start + TILE_ROWS, rows);
    uint matches = 0;
    for (uint row = start + lane; row < end; row += THREADS_PER_GROUP) {
        const bool valid = has_validity == 0 || ((validity[row / 64] >> (row % 64)) & 1ul) != 0;
        const bool greater_left = left[row] > left_min;
        const bool greater_right = right[row] > right_min;
        matches += uint(valid) & uint(greater_left) & uint(greater_right);
    }
    threadgroup uint totals[THREADS_PER_GROUP / SIMD_WIDTH];
    const uint count = sum_threads(matches, totals, simd_group, simd_lane);
    if (lane == 0) {
        device uint* output = tiles == 1 ? results : partials;
        output[group.y * tiles + group.x] = count;
    }
}
#else
uint4 sum_simd_components(uint4 value) {
    return uint4(simd_sum(value.x), simd_sum(value.y), simd_sum(value.z), simd_sum(value.w));
}

kernel void count_tiles_grouped(device const long* left [[buffer(0)]],
                                device const long* right [[buffer(1)]],
                                device const ulong* validity [[buffer(2)]],
                                constant long* thresholds [[buffer(3)]],
                                constant uint& rows [[buffer(4)]],
                                constant uint& has_validity [[buffer(5)]],
                                constant uint& tiles [[buffer(6)]],
                                device uint* partials [[buffer(7)]],
                                device uint* results [[buffer(8)]],
                                constant uint& threshold_count [[buffer(9)]],
                                uint2 group [[threadgroup_position_in_grid]],
                                uint lane [[thread_index_in_threadgroup]],
                                uint simd_group [[simdgroup_index_in_threadgroup]],
                                uint simd_lane [[thread_index_in_simdgroup]]) {
    const uint first_threshold = group.y * THRESHOLDS_PER_GROUP;
    constant long* bounds = thresholds + 2 * first_threshold;
    const long4 left_min(bounds[0], bounds[2], bounds[4], bounds[6]);
    const long4 right_min(bounds[1], bounds[3], bounds[5], bounds[7]);
    const uint start = group.x * TILE_ROWS;
    const uint end = min(start + TILE_ROWS, rows);
    uint4 matches(0u);
    for (uint row = start + lane; row < end; row += THREADS_PER_GROUP) {
        const bool valid = has_validity == 0 || ((validity[row / 64] >> (row % 64)) & 1ul) != 0;
        const long left_value = left[row];
        const long right_value = right[row];
        matches += uint4(valid) & uint4(long4(left_value) > left_min) &
                   uint4(long4(right_value) > right_min);
    }

    threadgroup uint4 totals[THREADS_PER_GROUP / SIMD_WIDTH];
    const uint4 partial = sum_simd_components(matches);
    if (simd_lane == 0) {
        totals[simd_group] = partial;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (simd_group == 0) {
        const uint4 count = sum_simd_components(
            simd_lane < THREADS_PER_GROUP / SIMD_WIDTH ? totals[simd_lane] : uint4(0u));
        if (simd_lane == 0) {
            device uint* output = tiles == 1 ? results : partials;
            for (uint component = 0; component < THRESHOLDS_PER_GROUP; ++component) {
                const uint threshold = first_threshold + component;
                if (threshold < threshold_count) {
                    output[threshold * tiles + group.x] = count[component];
                }
            }
        }
    }
}
#endif

kernel void finalize_counts(constant uint& tiles [[buffer(6)]],
                            device const uint* partials [[buffer(7)]],
                            device uint* results [[buffer(8)]],
                            uint threshold [[threadgroup_position_in_grid]],
                            uint lane [[thread_index_in_threadgroup]],
                            uint simd_group [[simdgroup_index_in_threadgroup]],
                            uint simd_lane [[thread_index_in_simdgroup]]) {
    const uint partial = lane < tiles ? partials[threshold * tiles + lane] : 0u;
    threadgroup uint totals[THREADS_PER_GROUP / SIMD_WIDTH];
    const uint count = sum_threads(partial, totals, simd_group, simd_lane);
    if (lane == 0) {
        results[threshold] = count;
    }
}
)metal";

/// Include a Metal diagnostic when native execution supplies one.
Error native_error(const char* operation, NSError* error) {
    std::string message(operation);
    if (const char* detail = error.localizedDescription.UTF8String) {
        message.append(": ").append(detail);
    }
    return {ErrorCode::execution, std::move(message)};
}

/// Intersect validity words, mask the final partial word and count the surviving rows.
[[nodiscard]] std::size_t combine_validity(std::span<const std::uint64_t> left,
                                           std::span<const std::uint64_t> right,
                                           std::span<std::uint64_t> combined, std::size_t rows) noexcept {
    if (left.empty() || right.empty()) {
        std::ranges::copy(left.empty() ? right : left, combined.begin());
    } else {
        std::ranges::transform(left, right, combined.begin(), std::bit_and<>{});
    }
    if (const auto tail = rows % kBitsPerWord; tail != 0) {
        combined.back() &= kFullBitmapWord >> (kBitsPerWord - tail);
    }
    std::size_t valid_rows = 0;
    for (const auto word : combined) {
        valid_rows += static_cast<std::size_t>(std::popcount(word));
    }
    return valid_rows;
}

/// Copy paired rows in set-bit order into dense device buffers.
void compact_columns(std::span<const std::int64_t> left, std::span<const std::int64_t> right,
                     std::span<const std::uint64_t> validity, std::byte* left_output,
                     std::byte* right_output) noexcept {
    for (std::size_t index = 0; index < validity.size(); ++index) {
        auto word = validity[index];
        const auto start = index * kBitsPerWord;
        while (word != 0) {
            const auto row = start + static_cast<std::size_t>(std::countr_zero(word));
            std::memcpy(left_output, &left[row], sizeof(std::int64_t));
            std::memcpy(right_output, &right[row], sizeof(std::int64_t));
            left_output += sizeof(std::int64_t);
            right_output += sizeof(std::int64_t);
            word &= word - 1;
        }
    }
}

/// Apply both signed thresholds to dense or bitmap-selected rows using the prepared buffers.
[[nodiscard]] std::uint32_t count_prepared_pair(const std::byte* left, const std::byte* right,
                                                const std::byte* validity, std::size_t rows,
                                                BigintCountThreshold threshold) noexcept {
    const auto match = [=](std::size_t row) {
        const auto offset = row * sizeof(std::int64_t);
        std::int64_t a = 0;
        std::int64_t b = 0;
        std::memcpy(&a, left + offset, sizeof(a));
        std::memcpy(&b, right + offset, sizeof(b));
        return static_cast<std::uint32_t>(a > threshold.left_min) &
               static_cast<std::uint32_t>(b > threshold.right_min);
    };
    std::uint32_t count = 0;
    if (!validity) {
        for (std::size_t row = 0; row < rows; ++row) {
            count += match(row);
        }
        return count;
    }
    for (std::size_t start = 0; start < rows; start += kBitsPerWord) {
        std::uint64_t word = 0;
        std::memcpy(&word, validity + (start / kBitsPerWord) * sizeof(word), sizeof(word));
        while (word != 0) {
            count += match(start + static_cast<std::size_t>(std::countr_zero(word)));
            word &= word - 1;
        }
    }
    return count;
}

} // namespace

struct MetalBigintCount::State {
    id<MTLComputePipelineState> count_tiles;
    id<MTLComputePipelineState> finalize_counts;
    id<MTLCommandQueue> queue;
    id<MTLBuffer> left;
    id<MTLBuffer> right;
    id<MTLBuffer> validity;
    id<MTLBuffer> partials;
    id<MTLBuffer> results;
    std::optional<std::uint32_t> rows;
    MetalBigintCountPlacement placement = MetalBigintCountPlacement::automatic;
    std::uint32_t thresholds_per_group = 1;
    std::uint32_t has_validity = 0;
};

MetalBigintCount::MetalBigintCount() noexcept = default;
MetalBigintCount::MetalBigintCount(MetalBigintCount&&) noexcept = default;
MetalBigintCount& MetalBigintCount::operator=(MetalBigintCount&&) noexcept = default;
MetalBigintCount::~MetalBigintCount() = default;

/// Report the bounded device footprint for an active count owner.
std::size_t MetalBigintCount::storage_bytes() const noexcept {
    return state_ ? kStorageBytes : 0;
}

/// Route the selected tiling through automatic placement.
[[nodiscard]] Result<MetalBigintCount> MetalBigintCount::open(MetalBigintCountTiling tiling) {
    return open(tiling, MetalBigintCountPlacement::automatic);
}

/// Admit the GPU family and group geometry before reserving count buffers.
[[nodiscard]] Result<MetalBigintCount> MetalBigintCount::open(MetalBigintCountTiling tiling,
                                                              MetalBigintCountPlacement placement) {
    if (tiling != MetalBigintCountTiling::single_threshold &&
        tiling != MetalBigintCountTiling::four_thresholds) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "unknown Metal BIGINT count tiling"});
    }
    if (placement != MetalBigintCountPlacement::automatic &&
        placement != MetalBigintCountPlacement::gpu_only) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "unknown Metal BIGINT count placement"});
    }
    const bool grouped = tiling == MetalBigintCountTiling::four_thresholds;
    const auto thresholds_per_group = grouped ? kGroupedThresholds : std::uint32_t{1};
    @autoreleasepool {
        if (@available(macOS 11.0, *)) {
            id<MTLDevice> device = MTLCreateSystemDefaultDevice();
            if (!device.hasUnifiedMemory || ![device supportsFamily:MTLGPUFamilyApple7]) {
                return std::unexpected(Error{ErrorCode::unsupported,
                                             "Metal BIGINT count requires unified Apple family 7 or later"});
            }
            MTLCompileOptions* options = [[MTLCompileOptions alloc] init];
            NSString* source = [NSString stringWithUTF8String:kShader];
            if (!options || !source) {
                return std::unexpected(Error{ErrorCode::limit, "prepare Metal BIGINT count source"});
            }
            options.languageVersion = MTLLanguageVersion2_3;
            options.preprocessorMacros = @{
                @"THREADS_PER_GROUP" : @(kThreads),
                @"SIMD_WIDTH" : @(kSimdWidth),
                @"TILE_ROWS" : @(kTileRows),
                @"THRESHOLDS_PER_GROUP" : @(thresholds_per_group),
            };
            NSError* error = nil;
            id<MTLLibrary> library = [device newLibraryWithSource:source options:options error:&error];
            if (!library) {
                return std::unexpected(native_error("compile Metal BIGINT count kernels", error));
            }
            id<MTLFunction> tiles_kernel =
                [library newFunctionWithName:grouped ? @"count_tiles_grouped" : @"count_tiles"];
            id<MTLFunction> finalize_kernel = [library newFunctionWithName:@"finalize_counts"];
            if (!tiles_kernel || !finalize_kernel) {
                return std::unexpected(Error{ErrorCode::execution, "find Metal BIGINT count kernels"});
            }
            error = nil;
            id<MTLComputePipelineState> tiles = [device newComputePipelineStateWithFunction:tiles_kernel
                                                                                      error:&error];
            if (!tiles) {
                return std::unexpected(native_error("create Metal BIGINT tile count pipeline", error));
            }
            error = nil;
            id<MTLComputePipelineState> finalize = [device newComputePipelineStateWithFunction:finalize_kernel
                                                                                         error:&error];
            if (!finalize) {
                return std::unexpected(native_error("create Metal BIGINT final count pipeline", error));
            }
            if (tiles.threadExecutionWidth != kSimdWidth || finalize.threadExecutionWidth != kSimdWidth ||
                tiles.maxTotalThreadsPerThreadgroup < kThreads ||
                finalize.maxTotalThreadsPerThreadgroup < kThreads) {
                return std::unexpected(Error{ErrorCode::unsupported,
                                             "Metal BIGINT count threadgroup shape exceeds device limits"});
            }

            try {
                MetalBigintCount owner;
                owner.state_ = std::make_unique<State>();
                auto& state = *owner.state_;
                state.count_tiles = tiles;
                state.finalize_counts = finalize;
                state.placement = placement;
                state.thresholds_per_group = thresholds_per_group;
                state.queue = [device newCommandQueue];
                state.left = [device newBufferWithLength:kValueBytes options:MTLResourceStorageModeShared];
                state.right = [device newBufferWithLength:kValueBytes options:MTLResourceStorageModeShared];
                state.validity = [device newBufferWithLength:kBitmapBytes
                                                     options:MTLResourceStorageModeShared];
                state.partials = [device newBufferWithLength:kPartialBytes
                                                     options:MTLResourceStorageModePrivate];
                state.results = [device newBufferWithLength:kResultBytes
                                                    options:MTLResourceStorageModeShared];
                if (!state.queue || !state.left || !state.right || !state.validity || !state.partials ||
                    !state.results) {
                    return std::unexpected(Error{ErrorCode::limit, "reserve Metal BIGINT count buffers"});
                }
                return owner;
            } catch (const std::bad_alloc&) {
                return glifistore::detail::failure_with_optional_text(ErrorCode::limit,
                                                                      "allocate Metal BIGINT count context");
            }
        }
        return std::unexpected(
            Error{ErrorCode::unsupported, "Metal BIGINT count requires macOS 11 or later"});
    }
}

/// Compact sparse validity or retain a combined bitmap and publish the prepared row extent.
[[nodiscard]] Result<void> MetalBigintCount::prepare(ColumnVector<const std::int64_t> left,
                                                     ColumnVector<const std::int64_t> right) {
    if (!state_) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "Metal BIGINT count owner is inactive"});
    }
    if (left.values.size() > kMaxMetalBigintCountRows || right.values.size() > kMaxMetalBigintCountRows) {
        return std::unexpected(Error{ErrorCode::limit, "Metal BIGINT count exceeds the row limit"});
    }
    const auto rows = left.values.size();
    const auto words = (rows + kBitsPerWord - 1) / kBitsPerWord;
    if (right.values.size() != rows || (!left.validity.empty() && left.validity.size() != words) ||
        (!right.validity.empty() && right.validity.size() != words)) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "Metal BIGINT count column extents differ"});
    }

    auto& state = *state_;
    state.has_validity = 0;
    if (!left.validity.empty() || !right.validity.empty()) {
        std::array<std::uint64_t, kBitmapWords> combined;
        const auto validity = std::span{combined}.first(words);
        const auto valid_rows = combine_validity(left.validity, right.validity, validity, rows);
        if (valid_rows <= rows / 3) {
            compact_columns(left.values, right.values, validity, static_cast<std::byte*>(state.left.contents),
                            static_cast<std::byte*>(state.right.contents));
            state.rows = static_cast<std::uint32_t>(valid_rows);
            return {};
        }
        if (valid_rows < rows) {
            std::memcpy(state.validity.contents, validity.data(), validity.size_bytes());
            state.has_validity = 1;
        }
    }
    if (rows != 0) {
        std::memcpy(state.left.contents, left.values.data(), left.values.size_bytes());
        std::memcpy(state.right.contents, right.values.data(), right.values.size_bytes());
    }
    state.rows = static_cast<std::uint32_t>(rows);
    return {};
}

/// Choose scalar for one automatic threshold or reduce GPU tiles and copy only completed counts.
[[nodiscard]] Result<void> MetalBigintCount::count(std::span<const BigintCountThreshold> thresholds,
                                                   std::span<std::uint32_t> results) {
    if (thresholds.size() > kMaxMetalBigintCountThresholds) {
        return std::unexpected(Error{ErrorCode::limit, "Metal BIGINT count exceeds the threshold limit"});
    }
    if (!state_ || !state_->rows.has_value() || results.size() != thresholds.size()) {
        return std::unexpected(Error{ErrorCode::invalid_argument,
                                     "Metal BIGINT count requires prepared columns and matching output"});
    }

    const auto& state = *state_;
    const auto rows = *state.rows;
    if (rows == 0 || thresholds.empty()) {
        std::ranges::fill(results, std::uint32_t{0});
        return {};
    }
    if (thresholds.size() == 1 && state.placement == MetalBigintCountPlacement::automatic) {
        const auto* validity =
            state.has_validity ? static_cast<const std::byte*>(state.validity.contents) : nullptr;
        results.front() = count_prepared_pair(static_cast<const std::byte*>(state.left.contents),
                                              static_cast<const std::byte*>(state.right.contents), validity,
                                              rows, thresholds.front());
        return {};
    }

    const auto threshold_count = static_cast<std::uint32_t>(thresholds.size());
    const auto threshold_groups =
        (threshold_count + state.thresholds_per_group - 1) / state.thresholds_per_group;
    const auto padded_threshold_count = threshold_groups * state.thresholds_per_group;
    std::array<std::int64_t, kThresholdWords> bounds;
    for (std::size_t index = 0; index < thresholds.size(); ++index) {
        bounds[2 * index] = thresholds[index].left_min;
        bounds[2 * index + 1] = thresholds[index].right_min;
    }
    std::ranges::fill(
        std::span{bounds}.subspan(2 * threshold_count, 2 * (padded_threshold_count - threshold_count)),
        std::int64_t{0});
    const auto tiles = (rows + kTileRows - 1) / kTileRows;

    @autoreleasepool {
        id<MTLCommandBuffer> command = [state.queue commandBuffer];
        id<MTLComputeCommandEncoder> encoder = [command computeCommandEncoder];
        if (!encoder) {
            return std::unexpected(Error{ErrorCode::execution, "create Metal BIGINT count command"});
        }
        [encoder setComputePipelineState:state.count_tiles];
        [encoder setBuffer:state.left offset:0 atIndex:0];
        [encoder setBuffer:state.right offset:0 atIndex:1];
        [encoder setBuffer:state.validity offset:0 atIndex:2];
        [encoder setBytes:bounds.data() length:2 * padded_threshold_count * sizeof(std::int64_t) atIndex:3];
        [encoder setBytes:&rows length:sizeof(rows) atIndex:4];
        [encoder setBytes:&state.has_validity length:sizeof(state.has_validity) atIndex:5];
        [encoder setBytes:&tiles length:sizeof(tiles) atIndex:6];
        [encoder setBuffer:state.partials offset:0 atIndex:7];
        [encoder setBuffer:state.results offset:0 atIndex:8];
        if (state.thresholds_per_group == kGroupedThresholds) {
            [encoder setBytes:&threshold_count length:sizeof(threshold_count) atIndex:9];
        }
        const auto group = MTLSizeMake(kThreads, 1, 1);
        [encoder dispatchThreadgroups:MTLSizeMake(tiles, threshold_groups, 1) threadsPerThreadgroup:group];
        if (tiles > 1) {
            [encoder memoryBarrierWithScope:MTLBarrierScopeBuffers];
            [encoder setComputePipelineState:state.finalize_counts];
            [encoder dispatchThreadgroups:MTLSizeMake(thresholds.size(), 1, 1) threadsPerThreadgroup:group];
        }
        [encoder endEncoding];
        [command commit];
        [command waitUntilCompleted];
        if (command.status != MTLCommandBufferStatusCompleted) {
            return std::unexpected(native_error("execute Metal BIGINT count", command.error));
        }
        std::memcpy(results.data(), state.results.contents, results.size_bytes());
    }
    return {};
}

} // namespace glifistore::platform
