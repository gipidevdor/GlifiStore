// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace glifistore::vfs::detail {
class NativeFile;
}

namespace glifistore::storage::paged {

enum class WalState { empty, incomplete, complete, intent_prepared, intent_sealed, cow_prepared };

inline constexpr std::size_t kLargeStagedCommitFrames = 32;

struct WalFrameLocations {
    std::array<std::uint64_t, kRootCreditLimit> reused_ids{};
    std::size_t reused_count{};
    std::array<std::uint64_t, kRootCreditLimit> reserve_ids{};
    std::size_t reserve_count{};
    std::array<std::uint64_t, kRootCreditLimit> reclaimed_ids{};
    std::size_t reclaimed_count{};
    std::array<std::uint64_t, kCompactWalMaxFrames + 1> compact_offsets{};
    // Exact admitted record start. Compact offsets remain relative to this coordinate.
    std::uint64_t record_offset{};

    /// Borrow only the consumed credit IDs established by the WAL scan.
    [[nodiscard]] std::span<const std::uint64_t> reused() const noexcept {
        return std::span(reused_ids).first(reused_count);
    }

    /// Borrow only the fresh Reserve IDs observed in the appended tail.
    [[nodiscard]] std::span<const std::uint64_t> reserved() const noexcept {
        return std::span(reserve_ids).first(reserve_count);
    }

    [[nodiscard]] std::span<const std::uint64_t> reclaimed() const noexcept {
        return std::span(reclaimed_ids).first(reclaimed_count);
    }
};

struct DeferredWalRecord {
    WalHeader header;
    WalFrameLocations locations;
};

struct WalScan {
    WalState state;
    std::optional<WalHeader> header;
    WalFrameLocations locations{};
    std::optional<RootSet> retained_roots{};
    std::optional<RootSet> retained_base_roots{};
    std::optional<std::uint32_t> intent_crc{};
    // At most kRetainedWalRecords checked records; populated only for deferred home recovery.
    std::vector<DeferredWalRecord> deferred_records{};
};

/// Recover a checked positional ID from the reused prefix and complete fresh tail.
[[nodiscard]] inline std::uint64_t wal_frame_id(const WalHeader& header, const WalFrameLocations& locations,
                                                std::uint64_t ordinal) noexcept {
    const auto reused = locations.reused();
    return ordinal < reused.size() ? reused[ordinal] : header.base.high_water + (ordinal - reused.size()) + 1;
}

// The serialized owner keeps the WAL unchanged throughout admission and replay.
// Successful classification of a complete WAL checks every stored frame and its footer.
[[nodiscard]] Result<WalScan> inspect_wal(const vfs::detail::NativeFile& wal, std::uint64_t wal_quota,
                                          std::uint64_t file_quota);

/// The caller lends a scratch image. Success binds the bytes to the supplied anchor and birth.
[[nodiscard]] Result<PageHeader> read_main_page(const vfs::detail::NativeFile& main, const Anchor& anchor,
                                                PageRef ref, std::span<std::byte, kPageBytes> image);
/// Validate bytes read at an already admitted main reference. No file or allocation authority is conferred.
[[nodiscard]] Result<PageHeader> decode_main_page(const Anchor& anchor, PageRef ref,
                                                  std::span<const std::byte, kPageBytes> image);

// The locations describe a checked ordered frame set for this header.
// An empty result selects an unchanged old incarnation in the main file.
[[nodiscard]] Result<std::optional<std::uint64_t>>
wal_overlay_frame(const WalHeader& header, const WalFrameLocations& locations, PageRef ref);

// The caller has admitted a complete and unchanged WAL and its locations.
[[nodiscard]] Result<PageHeader> read_wal_overlay_page(const vfs::detail::NativeFile& main,
                                                       const vfs::detail::NativeFile& wal,
                                                       const WalHeader& header,
                                                       const WalFrameLocations& locations, PageRef ref,
                                                       std::span<std::byte, kPageBytes> image);

// Caller verifies anchor, allocator and target-boundary binding and synchronizes WAL before applying.
// This step writes data pages. The owner subsequently writes the publication anchors and retires WAL.
[[nodiscard]] Result<void> apply_wal_frames(vfs::detail::NativeFile& main, const vfs::detail::NativeFile& wal,
                                            const WalHeader& header, const WalFrameLocations& locations,
                                            std::span<std::byte> transport = {});

} // namespace glifistore::storage::paged
