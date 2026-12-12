// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace glifistore::storage::detail {

/// Visit each frame in an admitted WAL extent. The strategy borrows one frame only for its call.
template <std::size_t FrameBytes, class Source, class InspectFrame>
    requires(FrameBytes > 0) &&
            requires(const Source& source, std::uint64_t offset, std::span<std::byte> bytes,
                     InspectFrame& inspect, std::span<const std::byte, FrameBytes> frame) {
                { source.read(offset, bytes) } -> std::same_as<Result<void>>;
                { inspect(frame) } -> std::same_as<Result<void>>;
            }
[[nodiscard]] Result<void> inspect_wal_frame_batches(const Source& source, std::uint64_t offset,
                                                     std::uint64_t remaining, InspectFrame&& inspect) {
    constexpr std::size_t kBatchFrames = 4;
    static_assert(FrameBytes <= std::numeric_limits<std::size_t>::max() / kBatchFrames);
    assert(remaining <= (std::numeric_limits<std::uint64_t>::max() - offset) / FrameBytes);
    std::array<std::byte, kBatchFrames * FrameBytes> scratch;
    while (remaining != 0) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, kBatchFrames));
        const auto batch = std::span{scratch}.first(count * FrameBytes);
        auto batch_read = source.read(offset, batch);
        if (!batch_read && count == 1) {
            return batch_read;
        }
        for (std::size_t position = 0; position < batch.size(); position += FrameBytes) {
            const auto frame = batch.subspan(position).template first<FrameBytes>();
            // After a failed batch, read each frame before inspecting it to recover error precedence.
            if (!batch_read) {
                if (auto read = source.read(offset + position, frame); !read) {
                    return read;
                }
            }
            if (auto inspected = inspect(frame); !inspected) {
                return inspected;
            }
        }
        if (!batch_read) {
            return batch_read;
        }
        offset += batch.size();
        remaining -= count;
    }
    return {};
}

} // namespace glifistore::storage::detail
