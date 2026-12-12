// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "metal_bigint_filter.hpp"

#include "target.hpp"

#include <Metal/Metal.h>
#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <utility>

namespace glifistore::platform {
namespace {

static_assert(kOperatingSystem == OperatingSystem::macos);
static_assert(std::endian::native == std::endian::little);
static_assert(kMaxMetalBigintFilterRows <= std::numeric_limits<std::uint32_t>::max() - 128);
static_assert(kMaxMetalBigintFilterRows <= std::numeric_limits<std::size_t>::max() / sizeof(std::int64_t));

constexpr char kShader[] = R"metal(
#include <metal_stdlib>
using namespace metal;

kernel void bigint_greater_than(device const long* values [[buffer(0)]],
                               device const uchar* validity [[buffer(1)]],
                               device uchar* selection [[buffer(2)]],
                               constant long& threshold [[buffer(3)]],
                               constant uint& count [[buffer(4)]],
                               constant uint& has_validity [[buffer(5)]],
                               uint row [[thread_position_in_grid]]) {
    if (row < count) {
        selection[row] = (has_validity == 0 || validity[row] != 0) && values[row] > threshold;
    }
}
)metal";

/// Check the row bound and matching validity and selection extents before filtering.
[[nodiscard]] Result<void> check_batch(std::size_t values, std::size_t validity, std::size_t selection) {
    if (values > kMaxMetalBigintFilterRows) {
        return std::unexpected(Error{ErrorCode::limit, "BIGINT filter exceeds the batch row limit"});
    }
    if (selection != values || (validity != 0 && validity != values)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "BIGINT filter batch extents differ"});
    }
    return {};
}

/// Emit one Boolean byte per row and mask out invalid rows when validity is supplied.
void filter_scalar(std::span<const std::int64_t> values, std::span<const std::uint8_t> validity,
                   std::int64_t threshold, std::span<std::uint8_t> selection) noexcept {
    if (validity.empty()) {
        for (std::size_t row = 0; row < values.size(); ++row) {
            selection[row] = values[row] > threshold;
        }
    } else {
        for (std::size_t row = 0; row < values.size(); ++row) {
            const unsigned valid = validity[row] != 0;
            const unsigned greater = values[row] > threshold;
            selection[row] = static_cast<std::uint8_t>(valid & greater);
        }
    }
}

/// Attach the supplied native description to the caller's operation.
[[nodiscard]] Error compilation_error(const char* operation, NSError* error) {
    std::string message(operation);
    if (const char* detail = error.localizedDescription.UTF8String) {
        message.append(": ").append(detail);
    }
    return {ErrorCode::execution, std::move(message)};
}

} // namespace

struct MetalBigintFilter::State {
    id<MTLComputePipelineState> pipeline;
    id<MTLCommandQueue> queue;
    id<MTLBuffer> staged_values;
    id<MTLBuffer> staged_validity;
    id<MTLBuffer> native_selection;
    std::size_t capacity = 0;
    NSUInteger threadgroup_width = 0;

    /// Stage inputs, dispatch one comparison per row and copy the mask after successful completion.
    [[nodiscard]] bool dispatch(std::span<const std::int64_t> values, std::span<const std::uint8_t> validity,
                                std::int64_t threshold, std::span<std::uint8_t> selection) const {
        @autoreleasepool {
            std::memcpy(staged_values.contents, values.data(), values.size_bytes());
            if (!validity.empty()) {
                std::memcpy(staged_validity.contents, validity.data(), validity.size_bytes());
            }
            id<MTLCommandBuffer> command = [queue commandBuffer];
            id<MTLComputeCommandEncoder> encoder = [command computeCommandEncoder];
            if (!encoder) {
                return false;
            }

            const auto count = static_cast<std::uint32_t>(values.size());
            const std::uint32_t has_validity = !validity.empty();
            const auto groups = (values.size() + threadgroup_width - 1) / threadgroup_width;
            [encoder setComputePipelineState:pipeline];
            [encoder setBuffer:staged_values offset:0 atIndex:0];
            [encoder setBuffer:staged_validity offset:0 atIndex:1];
            [encoder setBuffer:native_selection offset:0 atIndex:2];
            [encoder setBytes:&threshold length:sizeof(threshold) atIndex:3];
            [encoder setBytes:&count length:sizeof(count) atIndex:4];
            [encoder setBytes:&has_validity length:sizeof(has_validity) atIndex:5];
            [encoder dispatchThreadgroups:MTLSizeMake(groups, 1, 1)
                    threadsPerThreadgroup:MTLSizeMake(threadgroup_width, 1, 1)];
            [encoder endEncoding];
            [command commit];
            [command waitUntilCompleted];
            if (command.status != MTLCommandBufferStatusCompleted) {
                return false;
            }

            std::memcpy(selection.data(), native_selection.contents, selection.size_bytes());
            return true;
        }
    }
};

/// Admit the extents before filling the disjoint scalar selection span.
[[nodiscard]] Result<void> bigint_greater_than_scalar(std::span<const std::int64_t> values,
                                                      std::span<const std::uint8_t> validity,
                                                      std::int64_t threshold,
                                                      std::span<std::uint8_t> selection) {
    if (auto checked = check_batch(values.size(), validity.size(), selection.size()); !checked) {
        return checked;
    }
    filter_scalar(values, validity, threshold, selection);
    return {};
}

MetalBigintFilter::MetalBigintFilter() noexcept = default;
MetalBigintFilter::MetalBigintFilter(MetalBigintFilter&&) noexcept = default;
MetalBigintFilter& MetalBigintFilter::operator=(MetalBigintFilter&&) noexcept = default;
MetalBigintFilter::~MetalBigintFilter() = default;

/// Check capacity and supported unified memory before preparing the pipeline and buffers.
[[nodiscard]] Result<MetalBigintFilter> MetalBigintFilter::open(std::size_t capacity) {
    if (capacity == 0 || capacity > kMaxMetalBigintFilterRows) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "Metal BIGINT filter capacity is out of range"});
    }
    @autoreleasepool {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (@available(macOS 11.0, *)) {
            if (!device.hasUnifiedMemory) {
                return std::unexpected(
                    Error{ErrorCode::unsupported, "Metal BIGINT filter requires unified GPU memory"});
            }
            NSError* error = nil;
            MTLCompileOptions* options = [[MTLCompileOptions alloc] init];
            NSString* source = [NSString stringWithUTF8String:kShader];
            if (!options || !source) {
                return std::unexpected(Error{ErrorCode::limit, "prepare Metal BIGINT shader source"});
            }
            // Signed 64-bit buffer elements require Metal Shading Language 2.3.
            options.languageVersion = MTLLanguageVersion2_3;
            id<MTLLibrary> library = [device newLibraryWithSource:source options:options error:&error];
            if (!library) {
                return std::unexpected(compilation_error("compile Metal BIGINT filter", error));
            }
            id<MTLFunction> function = [library newFunctionWithName:@"bigint_greater_than"];
            if (!function) {
                return std::unexpected(Error{ErrorCode::execution, "find Metal BIGINT filter function"});
            }
            error = nil;
            id<MTLComputePipelineState> pipeline = [device newComputePipelineStateWithFunction:function
                                                                                         error:&error];
            const auto width = std::min(NSUInteger{128}, pipeline.maxTotalThreadsPerThreadgroup);
            if (width == 0) {
                return std::unexpected(compilation_error("create Metal BIGINT filter pipeline", error));
            }

            try {
                MetalBigintFilter filter;
                filter.state_ = std::make_unique<State>();
                auto& state = *filter.state_;
                state.pipeline = pipeline;
                state.capacity = capacity;
                state.threadgroup_width = width;
                state.queue = [device newCommandQueue];
                state.staged_values = [device newBufferWithLength:capacity * sizeof(std::int64_t)
                                                          options:MTLResourceStorageModeShared];
                state.staged_validity = [device newBufferWithLength:capacity
                                                            options:MTLResourceStorageModeShared];
                state.native_selection = [device newBufferWithLength:capacity
                                                             options:MTLResourceStorageModeShared];
                if (!state.queue || !state.staged_values || !state.staged_validity ||
                    !state.native_selection) {
                    return std::unexpected(Error{ErrorCode::limit, "reserve Metal BIGINT filter resources"});
                }
                return filter;
            } catch (const std::bad_alloc&) {
                return glifistore::detail::failure_with_optional_text(ErrorCode::limit,
                                                                      "allocate Metal BIGINT filter context");
            }
        }
        return std::unexpected(
            Error{ErrorCode::unsupported, "Metal BIGINT filter requires macOS 11 or later"});
    }
}

/// Dispatch an eligible batch and retire a failed GPU context before scalar replay.
[[nodiscard]] Result<BigintFilterBackend> MetalBigintFilter::filter(std::span<const std::int64_t> values,
                                                                    std::span<const std::uint8_t> validity,
                                                                    std::int64_t threshold,
                                                                    std::span<std::uint8_t> selection) {
    if (auto checked = check_batch(values.size(), validity.size(), selection.size()); !checked) {
        return std::unexpected(std::move(checked.error()));
    }
    if (state_ && !values.empty() && values.size() <= state_->capacity) {
        if (state_->dispatch(values, validity, threshold, selection)) {
            return BigintFilterBackend::metal;
        }
        state_.reset();
    }
    filter_scalar(values, validity, threshold, selection);
    return BigintFilterBackend::scalar;
}

} // namespace glifistore::platform
