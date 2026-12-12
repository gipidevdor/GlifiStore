// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "metal_bigint_order.hpp"

#include "target.hpp"

#include <Metal/Metal.h>
#include <algorithm>
#include <cstring>
#include <limits>
#include <new>
#include <numeric>
#include <string>
#include <utility>

namespace glifistore::platform {
namespace {

using Clock = std::chrono::steady_clock;
static_assert(Clock::is_steady);
static_assert(kOperatingSystem == OperatingSystem::macos);
static_assert(std::endian::native == std::endian::little);

constexpr std::uint32_t kTile = 512;
constexpr std::uint32_t kThreads = kTile / 2;
constexpr std::size_t kKeyBytes = 4 * sizeof(std::uint32_t);
constexpr std::size_t kOrdinalOffset = 3 * sizeof(std::uint32_t);
static_assert(sizeof(BigintOrderKey) == kKeyBytes);
constexpr auto kPaddedMax = std::bit_ceil(kMaxMetalBigintOrderRows);
static_assert(kPaddedMax <= std::numeric_limits<std::uint32_t>::max() / 2);
static_assert(kPaddedMax <= std::numeric_limits<std::size_t>::max() / kKeyBytes);
constexpr BigintOrderKey kPadding{2, 0, 0, 0};

constexpr char kShader[] = R"metal(
#include <metal_stdlib>
using namespace metal;

bool precedes(uint4 left, uint4 right) {
    const bool same_category = left.x == right.x;
    const bool same_high = left.y == right.y;
    const bool same_low = left.z == right.z;
    return (left.x < right.x) |
           (same_category & ((left.y < right.y) |
                             (same_high & ((left.z < right.z) | (same_low & (left.w < right.w))))));
}

void exchange(thread uint4& left, thread uint4& right, bool ascending) {
    // Equal padded entries are interchangeable, and every real key is distinct by ordinal.
    const bool swap = precedes(right, left) == ascending;
    const uint4 new_left = select(left, right, swap);
    right = select(right, left, swap);
    left = new_left;
}

kernel void order_tile(device uint4* entries [[buffer(0)]],
                       constant uint& stage [[buffer(1)]],
                       uint thread_id [[thread_position_in_threadgroup]],
                       uint group_id [[threadgroup_position_in_grid]]) {
    constexpr uint tile = 512;
    threadgroup uint4 scratch[tile];
    const uint base = group_id * tile;
    scratch[thread_id] = entries[base + thread_id];
    scratch[thread_id + tile / 2] = entries[base + thread_id + tile / 2];
    threadgroup_barrier(mem_flags::mem_threadgroup);

    const uint first_stage = stage == tile ? 2 : stage;
    for (uint length = first_stage; length <= stage; length *= 2) {
        for (uint stride = min(length / 2, tile / 2); stride != 0; stride /= 2) {
            const uint low = 2 * thread_id - (thread_id & (stride - 1));
            const uint high = low + stride;
            uint4 left = scratch[low];
            uint4 right = scratch[high];
            exchange(left, right, ((base + low) & length) == 0);
            scratch[low] = left;
            scratch[high] = right;
            threadgroup_barrier(mem_flags::mem_threadgroup);
        }
    }
    entries[base + thread_id] = scratch[thread_id];
    entries[base + thread_id + tile / 2] = scratch[thread_id + tile / 2];
}

kernel void order_cross_tile(device uint4* entries [[buffer(0)]],
                             constant uint& stage [[buffer(1)]],
                             constant uint& stride [[buffer(2)]],
                             uint thread_id [[thread_position_in_grid]]) {
    const uint low = 2 * thread_id - (thread_id & (stride - 1));
    const uint high = low + stride;
    uint4 left = entries[low];
    uint4 right = entries[high];
    exchange(left, right, (low & stage) == 0);
    entries[low] = left;
    entries[high] = right;
}
)metal";

/// Attach the available native error description to the failed ordering stage.
Error order_failure(const char* operation, NSError* error) {
    std::string message(operation);
    if (const auto* detail = error.localizedDescription.UTF8String) {
        message.append(": ").append(detail);
    }
    return {ErrorCode::execution, std::move(message)};
}

} // namespace

struct MetalBigintOrder::State {
    id<MTLComputePipelineState> tile_pipeline;
    id<MTLComputePipelineState> cross_tile_pipeline;
    id<MTLCommandQueue> queue;
    id<MTLBuffer> entries;
    MetalBigintOrderPlacement placement = MetalBigintOrderPlacement::automatic;
};

MetalBigintOrder::MetalBigintOrder() noexcept = default;
MetalBigintOrder::MetalBigintOrder(MetalBigintOrder&&) noexcept = default;
MetalBigintOrder& MetalBigintOrder::operator=(MetalBigintOrder&&) noexcept = default;
MetalBigintOrder::~MetalBigintOrder() = default;

/// Choose automatic placement through the checked ordering factory.
[[nodiscard]] Result<MetalBigintOrder> MetalBigintOrder::open() {
    return open(MetalBigintOrderPlacement::automatic);
}

/// Compile the local and cross-tile stages and admit their limits before allocating scratch.
[[nodiscard]] Result<MetalBigintOrder> MetalBigintOrder::open(MetalBigintOrderPlacement placement) {
    if (placement != MetalBigintOrderPlacement::automatic &&
        placement != MetalBigintOrderPlacement::gpu_only) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "unknown Metal BIGINT order placement"});
    }
    @autoreleasepool {
        if (@available(macOS 11.0, *)) {
            id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
            if (!gpu.hasUnifiedMemory || ![gpu supportsFamily:MTLGPUFamilyApple7]) {
                return std::unexpected(
                    Error{ErrorCode::unsupported,
                          "Metal BIGINT ordering requires unified Apple family 7 or later"});
            }
            MTLCompileOptions* options = [[MTLCompileOptions alloc] init];
            NSString* source = [NSString stringWithUTF8String:kShader];
            if (!options || !source) {
                return std::unexpected(Error{ErrorCode::limit, "prepare Metal BIGINT order shaders"});
            }
            options.languageVersion = MTLLanguageVersion2_3;
            NSError* error = nil;
            id<MTLLibrary> library = [gpu newLibraryWithSource:source options:options error:&error];
            if (!library) {
                return std::unexpected(order_failure("compile Metal BIGINT order shaders", error));
            }
            id<MTLFunction> tile = [library newFunctionWithName:@"order_tile"];
            id<MTLFunction> cross_tile = [library newFunctionWithName:@"order_cross_tile"];
            if (!tile || !cross_tile) {
                return std::unexpected(Error{ErrorCode::execution, "find Metal BIGINT order shaders"});
            }
            error = nil;
            id<MTLComputePipelineState> local = [gpu newComputePipelineStateWithFunction:tile error:&error];
            if (!local) {
                return std::unexpected(order_failure("create Metal BIGINT tile pipeline", error));
            }
            error = nil;
            id<MTLComputePipelineState> global = [gpu newComputePipelineStateWithFunction:cross_tile
                                                                                    error:&error];
            if (!global) {
                return std::unexpected(order_failure("create Metal BIGINT cross-tile pipeline", error));
            }
            if (local.maxTotalThreadsPerThreadgroup < kThreads ||
                global.maxTotalThreadsPerThreadgroup < kThreads ||
                gpu.maxThreadgroupMemoryLength < kTile * kKeyBytes) {
                return std::unexpected(
                    Error{ErrorCode::unsupported, "Metal BIGINT order tile exceeds device limits"});
            }

            try {
                MetalBigintOrder handle;
                handle.state_ = std::make_unique<State>();
                handle.state_->placement = placement;
                handle.state_->tile_pipeline = local;
                handle.state_->cross_tile_pipeline = global;
                handle.state_->queue = [gpu newCommandQueue];
                handle.state_->entries = [gpu newBufferWithLength:kPaddedMax * kKeyBytes
                                                          options:MTLResourceStorageModeShared];
                if (!handle.state_->queue || !handle.state_->entries) {
                    return std::unexpected(Error{ErrorCode::limit, "reserve Metal BIGINT order resources"});
                }
                return handle;
            } catch (const std::bad_alloc&) {
                return glifistore::detail::failure_with_optional_text(ErrorCode::limit,
                                                                      "allocate Metal BIGINT order context");
            }
        }
        return std::unexpected(
            Error{ErrorCode::unsupported, "Metal BIGINT ordering requires macOS 11 or later"});
    }
}

/// Validate and pack stable keys, then use an ordered witness or run the bounded bitonic network.
[[nodiscard]] Result<MetalBigintOrderTiming> MetalBigintOrder::order(std::span<const Value> values,
                                                                     BigintOrdering ordering,
                                                                     std::span<std::uint32_t> ordinals) {
    if (values.size() > kMaxMetalBigintOrderRows) {
        return std::unexpected(Error{ErrorCode::limit, "Metal BIGINT order exceeds the row limit"});
    }
    if (!state_ || ordinals.size() != values.size()) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "Metal BIGINT order owner or output extent is invalid"});
    }
    if (values.empty()) {
        return MetalBigintOrderTiming{};
    }

    @autoreleasepool {
        const auto start = Clock::now();
        auto* memory = static_cast<std::byte*>(state_->entries.contents);
        const auto count = static_cast<std::uint32_t>(values.size());
        const auto pack = [&](std::uint32_t index) {
            const auto key = encode_bigint_order_key(values[index], index, ordering);
            if (key) {
                std::memcpy(memory + index * kKeyBytes, key->data(), kKeyBytes);
            }
            return key;
        };
        const auto invalid_tag = [](std::uint32_t index) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "Metal order accepts BIGINT and NULL cells", index});
        };
        const auto tail_may_be_ordered = [&] {
            if (count == 1) {
                return true;
            }
            const auto before = encode_bigint_order_key(values[count - 2], count - 2, ordering);
            const auto last = encode_bigint_order_key(values.back(), count - 1, ordering);
            return before && last && *before <= *last;
        };

        std::uint32_t index = 0;
        if (state_->placement == MetalBigintOrderPlacement::automatic && tail_may_be_ordered()) {
            BigintOrderKey previous{};
            for (; index < count; ++index) {
                const auto key = pack(index);
                if (!key) {
                    return invalid_tag(index);
                }
                if (*key < previous) {
                    break;
                }
                previous = *key;
            }
            if (index == count) {
                const auto packed = Clock::now();
                std::iota(ordinals.begin(), ordinals.end(), std::uint32_t{0});
                return MetalBigintOrderTiming{packed - start, {}, Clock::now() - packed, {}};
            }
            // The first inverted key has already been validated and packed.
            ++index;
        }
        for (; index < count; ++index) {
            if (!pack(index)) {
                return invalid_tag(index);
            }
        }
        const auto padded = std::max(kTile, std::bit_ceil(count));
        for (; index < padded; ++index) {
            std::memcpy(memory + index * kKeyBytes, kPadding.data(), kKeyBytes);
        }

        const auto packed = Clock::now();
        id<MTLCommandBuffer> command = [state_->queue commandBuffer];
        id<MTLComputeCommandEncoder> encoder = [command computeCommandEncoder];
        if (!encoder) {
            return std::unexpected(Error{ErrorCode::execution, "create Metal BIGINT order command"});
        }
        const auto groups = MTLSizeMake(padded / kTile, 1, 1);
        const auto threads = MTLSizeMake(kThreads, 1, 1);
        [encoder setBuffer:state_->entries offset:0 atIndex:0];
        [encoder setComputePipelineState:state_->tile_pipeline];
        [encoder setBytes:&kTile length:sizeof(kTile) atIndex:1];
        [encoder dispatchThreadgroups:groups threadsPerThreadgroup:threads];

        for (std::uint32_t stage = kTile * 2; stage <= padded; stage *= 2) {
            [encoder setBytes:&stage length:sizeof(stage) atIndex:1];
            [encoder setComputePipelineState:state_->cross_tile_pipeline];
            for (std::uint32_t stride = stage / 2; stride >= kTile; stride /= 2) {
                [encoder memoryBarrierWithScope:MTLBarrierScopeBuffers];
                [encoder setBytes:&stride length:sizeof(stride) atIndex:2];
                [encoder dispatchThreadgroups:groups threadsPerThreadgroup:threads];
            }
            [encoder memoryBarrierWithScope:MTLBarrierScopeBuffers];
            [encoder setComputePipelineState:state_->tile_pipeline];
            [encoder dispatchThreadgroups:groups threadsPerThreadgroup:threads];
        }
        [encoder endEncoding];
        [command commit];
        [command waitUntilCompleted];
        if (command.status != MTLCommandBufferStatusCompleted) {
            return std::unexpected(order_failure("execute Metal BIGINT ordering", command.error));
        }
        const auto completed = Clock::now();
        for (index = 0; index < count; ++index) {
            std::memcpy(&ordinals[index], memory + index * kKeyBytes + kOrdinalOffset, sizeof(std::uint32_t));
        }
        return MetalBigintOrderTiming{
            packed - start, completed - packed, Clock::now() - completed,
            std::chrono::duration<double>(command.GPUEndTime - command.GPUStartTime)};
    }
}

} // namespace glifistore::platform
