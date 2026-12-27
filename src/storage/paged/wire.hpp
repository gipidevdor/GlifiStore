// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace glifistore::storage::paged {

/// Keep a selected page error when its optional diagnostic cannot allocate.
[[nodiscard]] std::unexpected<Error> page_error(ErrorCode code, std::string_view message) noexcept;

inline constexpr std::size_t kPageBytes = 16384;
inline constexpr std::size_t kPageHeaderBytes = 64;
inline constexpr std::size_t kPagePayloadBytes = kPageBytes - kPageHeaderBytes;
inline constexpr std::size_t kDataOffset = 2 * kPageBytes;
inline constexpr std::size_t kWalHeaderBytes = 128;
inline constexpr std::size_t kWalFramePrefixBytes = 24;
inline constexpr std::size_t kWalFrameBytes = kPageBytes + kWalFramePrefixBytes;
inline constexpr std::size_t kWalFooterBytes = 32;
inline constexpr std::size_t kCompactWalMaxFrames = 32;
inline constexpr std::size_t kCompactWalMinimumSaving = kPageBytes;
inline constexpr std::size_t kCompactWalFrameHeaderBytes = kWalFramePrefixBytes + kPageHeaderBytes;
inline constexpr std::size_t kRootCreditLimit = 256;
inline constexpr std::size_t kRetainedWalRecords = 8;
inline constexpr std::uint64_t kRetainedWalBytes = std::uint64_t{1} << 20;
inline constexpr std::uint64_t kTailIntentMinFrames = 4096;
inline constexpr std::size_t kTailIntentMetadataBytes = kWalHeaderBytes + kWalFooterBytes;
inline constexpr std::size_t kTailIntentPreparedBytes = kPageBytes;
inline constexpr std::size_t kTailCommitSealBytes = 48;
inline constexpr std::size_t kTailIntentSealedBytes = kTailIntentPreparedBytes + kTailCommitSealBytes;

/// Round an already bounded retained record extent to its canonical padded length.
[[nodiscard]] constexpr std::uint64_t retained_wal_extent(std::uint64_t bytes) noexcept {
    // The admitted prefix cap is a small multiple of the page size.
    return ((bytes + kPageBytes - 1) / kPageBytes) * kPageBytes;
}

inline constexpr auto kMaxFileOffset = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
inline constexpr auto kMaxPageId = (kMaxFileOffset - kDataOffset) / kPageBytes;
inline constexpr auto kMaxWalFrames = (kMaxFileOffset - kWalHeaderBytes - kWalFooterBytes) / kWalFrameBytes;

using PageImage = std::array<std::byte, kPageBytes>;
using WalHeaderImage = std::array<std::byte, kWalHeaderBytes>;
using WalFrameImage = std::array<std::byte, kWalFrameBytes>;
using WalFramePrefix = std::array<std::byte, kWalFramePrefixBytes>;
using WalFooterImage = std::array<std::byte, kWalFooterBytes>;
using TailCommitSealImage = std::array<std::byte, kTailCommitSealBytes>;

struct Identity {
    std::uint64_t low{};
    std::uint64_t high{};
    [[nodiscard]] bool operator==(const Identity&) const = default;
};

struct PageRef {
    std::uint64_t id{};
    std::uint64_t birth{};

    [[nodiscard]] bool operator==(const PageRef&) const = default;

    /// Recognize the canonical null reference only when both coordinates are zero.
    [[nodiscard]] constexpr bool is_null() const noexcept {
        return id == 0 && birth == 0;
    }
};

enum class AnchorMode : std::uint8_t { mirrored = 0, alternating = 1 };

[[nodiscard]] constexpr bool valid_anchor_mode(AnchorMode mode) noexcept {
    return mode == AnchorMode::mirrored || mode == AnchorMode::alternating;
}

struct Anchor {
    std::uint64_t generation{};
    std::uint64_t high_water{};
    Identity identity;
    PageRef root;
    AnchorMode mode = AnchorMode::mirrored;
    [[nodiscard]] bool operator==(const Anchor&) const = default;
};

/// Bound both coordinates of a nonnull reference by an admitted owner.
[[nodiscard]] constexpr bool valid_ref(PageRef ref, std::uint64_t high_water,
                                       std::uint64_t generation) noexcept {
    return ref.id != 0 && ref.id <= high_water && ref.birth != 0 && ref.birth <= generation;
}

/// Check a qualified reference against a checkpoint's address and generation bounds.
[[nodiscard]] constexpr bool valid_ref(const Anchor& anchor, PageRef ref) noexcept {
    return valid_ref(ref, anchor.high_water, anchor.generation);
}

/// Admit the canonical empty anchor or the root witness for an initialized generation.
[[nodiscard]] constexpr bool valid_anchor(const Anchor& anchor) noexcept {
    if (anchor.identity == Identity{} || anchor.high_water > kMaxPageId || !valid_anchor_mode(anchor.mode)) {
        return false;
    }
    if (anchor.generation == 0) {
        return anchor.high_water == 0 && anchor.root.is_null() && anchor.mode == AnchorMode::mirrored;
    }
    return valid_ref(anchor, anchor.root) && anchor.root.birth == anchor.generation;
}

/// Admit a content reference distinct from the anchor's physical root-set address.
[[nodiscard]] constexpr bool valid_content_ref(const Anchor& anchor, PageRef ref) noexcept {
    return ref.id != anchor.root.id && valid_ref(anchor, ref);
}

/// Admit a fresh tail address after the previous reservation at the given generation.
[[nodiscard]] constexpr bool valid_tail_ref(PageRef ref, std::uint64_t previous,
                                            std::uint64_t generation) noexcept {
    return ref.id > previous && ref.id <= kMaxPageId && generation != 0 && ref.birth == generation;
}

enum class PageKind : std::uint16_t {
    root_set = 1,
    reserve = 2,
    catalog = 3,
    reusable = 4,
    retirement = 5,
    row_directory = 6,
    row = 7,
    index = 8,
    segment_manifest = 9,
    column_block = 10,
    overflow_index = 11,
    overflow_chunk = 12,
    column_directory = 13,
};

struct PageHeader {
    PageKind kind{};
    PageRef ref;
    Identity identity;
    std::uint32_t payload_size{};
    [[nodiscard]] bool operator==(const PageHeader&) const = default;
};

struct RootSet {
    std::uint64_t generation{};
    std::uint64_t high_water{};
    PageRef catalog{};
    PageRef reusable{};
    PageRef retirement{};
    std::array<std::uint64_t, kRootCreditLimit> credits{};
    std::size_t credit_count{};
    PageRef previous_root{};
    std::uint64_t previous_high_water{};
    AnchorMode previous_mode = AnchorMode::mirrored;
    [[nodiscard]] bool operator==(const RootSet&) const = default;
};

enum class WalPublication : std::uint8_t {
    ordinary = 0,
    retained = 1,
    tail_intent = 2,
    cow_intent = 3,
    deferred_home = 4,
};

struct WalHeader {
    Anchor base;
    Anchor target;
    std::uint64_t frame_count{};
    std::uint64_t compact_frame_bytes{};
    WalPublication publication = WalPublication::ordinary;

    [[nodiscard]] bool retained() const noexcept {
        return publication == WalPublication::retained;
    }

    [[nodiscard]] bool deferred_home() const noexcept {
        return publication == WalPublication::deferred_home;
    }

    [[nodiscard]] bool retained_prefix() const noexcept {
        return retained() || deferred_home();
    }

    [[nodiscard]] bool tail_intent() const noexcept {
        return publication == WalPublication::tail_intent;
    }

    [[nodiscard]] bool cow_intent() const noexcept {
        return publication == WalPublication::cow_intent;
    }

    [[nodiscard]] bool metadata_intent() const noexcept {
        return tail_intent() || cow_intent();
    }

    [[nodiscard]] bool operator==(const WalHeader&) const = default;
};

struct WalFooter {
    std::uint64_t generation{};
    std::uint64_t frame_count{};
    std::uint32_t ordered_crc{};
    [[nodiscard]] bool operator==(const WalFooter&) const = default;
};

[[nodiscard]] Result<std::uint64_t> page_offset(std::uint64_t id);
[[nodiscard]] Result<std::uint64_t> main_extent(std::uint64_t high_water);
[[nodiscard]] Result<std::uint64_t> wal_extent(std::uint64_t frame_count);
/// Checked stored extent. The ordinary full-frame extent remains the logical quota.
[[nodiscard]] Result<std::uint64_t> wal_stored_extent(const WalHeader& header);
[[nodiscard]] Result<std::uint64_t> wal_frame_offset(std::uint64_t ordinal);
/// Derive a bounded stored-frame length from the reached page header's payload coordinate.
[[nodiscard]] std::optional<std::size_t>
compact_wal_frame_extent(std::span<const std::byte, kPageHeaderBytes> page_header) noexcept;

[[nodiscard]] Result<PageImage> encode_anchor(const Anchor& anchor);
[[nodiscard]] Result<Anchor> decode_anchor(std::span<const std::byte> bytes);
[[nodiscard]] Result<PageImage> encode_page(PageKind kind, PageRef ref, Identity identity,
                                            std::span<const std::byte> payload);
[[nodiscard]] Result<PageHeader> decode_page(std::span<const std::byte> bytes);
[[nodiscard]] Result<PageImage> encode_root_set(const Anchor& anchor, const RootSet& root);
[[nodiscard]] Result<RootSet> decode_root_set(std::span<const std::byte> bytes, const Anchor& anchor);
/// Decode the RootSet after validating the header on these same unchanged page bytes.
[[nodiscard]] Result<RootSet> decode_checked_root_set(std::span<const std::byte, kPageBytes> bytes,
                                                      const PageHeader& page, const Anchor& anchor);

[[nodiscard]] Result<WalHeaderImage> encode_wal_header(const WalHeader& header);
[[nodiscard]] Result<WalHeader> decode_wal_header(std::span<const std::byte> bytes);
/// Verify the reached fixed bytes of an interrupted next retained header against its exact base.
[[nodiscard]] bool matches_retained_wal_prefix(std::span<const std::byte> bytes, const Anchor& base,
                                               WalPublication publication = WalPublication::retained,
                                               std::uint64_t maximum_frames = kMaxWalFrames) noexcept;
[[nodiscard]] Result<WalFrameImage> encode_wal_frame(std::span<const std::byte> image, const Anchor& target);
/// Encode the checksum over the current image after admitting its target reference.
[[nodiscard]] WalFramePrefix encode_prepared_wal_prefix(std::span<const std::byte, kPageBytes> image,
                                                        PageRef ref) noexcept;
/// The synchronous caller verified the page checksum on these exact unchanged resident bytes.
[[nodiscard]] WalFramePrefix encode_checked_wal_prefix(std::span<const std::byte, kPageBytes> image,
                                                       PageRef ref) noexcept;
/// Append the canonical complete frame to the finalized ordered checksum.
/// The caller has computed or verified the stored CRC against the actual frame.
[[nodiscard]] std::uint32_t
append_checked_wal_frame_crc(std::uint32_t ordered_crc,
                             std::span<const std::byte, kWalFramePrefixBytes> prefix) noexcept;
[[nodiscard]] Result<PageHeader> decode_wal_frame(std::span<const std::byte> bytes, const Anchor& target);
[[nodiscard]] Result<WalFooterImage> encode_wal_footer(const WalFooter& footer);
[[nodiscard]] Result<WalFooter> decode_wal_footer(std::span<const std::byte> bytes);
/// Canonical seal for these exact checked prepared intent bytes. Compare its entire reached prefix.
[[nodiscard]] TailCommitSealImage encode_tail_commit_seal(const WalHeader& header,
                                                          const WalHeaderImage& prepared_header,
                                                          const WalFooterImage& prepared_footer,
                                                          std::uint32_t image_crc) noexcept;

} // namespace glifistore::storage::paged
