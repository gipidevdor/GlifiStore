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

inline constexpr std::size_t kWalReadBatchFrames = 4;

/// Lend each successful read window, or single-frame reads after a failed window.
template <std::size_t FrameBytes, class Source, class VisitBatch>
    requires(FrameBytes > 0) &&
            requires(const Source& source, std::uint64_t offset, std::span<std::byte> bytes,
                     VisitBatch& visit, std::span<const std::byte> frames) {
                { source.read(offset, bytes) } -> std::same_as<Result<void>>;
                { visit(frames) } -> std::same_as<Result<void>>;
            }
[[nodiscard]] Result<void> visit_wal_frame_batches(const Source& source, std::uint64_t offset,
                                                   std::uint64_t remaining, VisitBatch&& visit) {
    static_assert(FrameBytes <= std::numeric_limits<std::size_t>::max() / kWalReadBatchFrames);
    assert(remaining <= (std::numeric_limits<std::uint64_t>::max() - offset) / FrameBytes);
    std::array<std::byte, kWalReadBatchFrames * FrameBytes> scratch;
    while (remaining != 0) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, kWalReadBatchFrames));
        const auto batch = std::span{scratch}.first(count * FrameBytes);
        auto batch_read = source.read(offset, batch);
        if (batch_read) {
            if (auto visited = visit(batch); !visited) {
                return visited;
            }
        } else {
            if (count == 1) {
                return batch_read;
            }
            // Recover scalar read and visitor order before reporting the original failed transfer.
            for (std::size_t position = 0; position < batch.size(); position += FrameBytes) {
                const auto frame = batch.subspan(position, FrameBytes);
                if (auto read = source.read(offset + position, frame); !read) {
                    return read;
                }
                if (auto visited = visit(frame); !visited) {
                    return visited;
                }
            }
            return batch_read;
        }
        offset += batch.size();
        remaining -= count;
    }
    return {};
}

/// Visit each frame in order, borrowing it only for the inspection call.
template <std::size_t FrameBytes, class Source, class InspectFrame>
    requires(FrameBytes > 0) &&
            requires(const Source& source, std::uint64_t offset, std::span<std::byte> bytes,
                     InspectFrame& inspect, std::span<const std::byte, FrameBytes> frame) {
                { source.read(offset, bytes) } -> std::same_as<Result<void>>;
                { inspect(frame) } -> std::same_as<Result<void>>;
            }
[[nodiscard]] Result<void> inspect_wal_frame_batches(const Source& source, std::uint64_t offset,
                                                     std::uint64_t remaining, InspectFrame&& inspect) {
    return visit_wal_frame_batches<FrameBytes>(
        source, offset, remaining, [&](std::span<const std::byte> frames) -> Result<void> {
            for (std::size_t position = 0; position < frames.size(); position += FrameBytes) {
                const auto frame = frames.subspan(position).template first<FrameBytes>();
                if (auto inspected = inspect(frame); !inspected) {
                    return inspected;
                }
            }
            return {};
        });
}

} // namespace glifistore::storage::detail
