// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace glifistore::storage::paged {

inline constexpr std::size_t kPageBytes = 16384;
inline constexpr std::size_t kPageHeaderBytes = 64;
inline constexpr std::size_t kPagePayloadBytes = kPageBytes - kPageHeaderBytes;
inline constexpr std::size_t kDataOffset = 2 * kPageBytes;
inline constexpr std::size_t kWalHeaderBytes = 128;
inline constexpr std::size_t kWalFramePrefixBytes = 24;
inline constexpr std::size_t kWalFrameBytes = kPageBytes + kWalFramePrefixBytes;
inline constexpr std::size_t kWalFooterBytes = 32;
inline constexpr std::size_t kRootCreditLimit = 256;
inline constexpr auto kMaxFileOffset = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
inline constexpr auto kMaxPageId = (kMaxFileOffset - kDataOffset) / kPageBytes;
inline constexpr auto kMaxWalFrames = (kMaxFileOffset - kWalHeaderBytes - kWalFooterBytes) / kWalFrameBytes;

using PageImage = std::array<std::byte, kPageBytes>;
using WalHeaderImage = std::array<std::byte, kWalHeaderBytes>;
using WalFrameImage = std::array<std::byte, kWalFrameBytes>;
using WalFooterImage = std::array<std::byte, kWalFooterBytes>;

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

struct Anchor {
    std::uint64_t generation{};
    std::uint64_t high_water{};
    Identity identity;
    PageRef root;
    [[nodiscard]] bool operator==(const Anchor&) const = default;
};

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
};

struct WalHeader {
    Anchor base;
    Anchor target;
    std::uint64_t frame_count{};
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
[[nodiscard]] Result<std::uint64_t> wal_frame_offset(std::uint64_t ordinal);

[[nodiscard]] Result<PageImage> encode_anchor(const Anchor& anchor);
[[nodiscard]] Result<Anchor> decode_anchor(std::span<const std::byte> bytes);
[[nodiscard]] Result<PageImage> encode_page(PageKind kind, PageRef ref, Identity identity,
                                            std::span<const std::byte> payload);
[[nodiscard]] Result<PageHeader> decode_page(std::span<const std::byte> bytes);
[[nodiscard]] Result<PageImage> encode_root_set(const Anchor& anchor, const RootSet& root);
[[nodiscard]] Result<RootSet> decode_root_set(std::span<const std::byte> bytes, const Anchor& anchor);

[[nodiscard]] Result<WalHeaderImage> encode_wal_header(const WalHeader& header);
[[nodiscard]] Result<WalHeader> decode_wal_header(std::span<const std::byte> bytes);
[[nodiscard]] Result<WalFrameImage> encode_wal_frame(std::span<const std::byte> image, const Anchor& target);
/// The synchronous writer already validated this immutable image and its target reference.
[[nodiscard]] WalFrameImage encode_prepared_wal_frame(std::span<const std::byte, kPageBytes> image,
                                                      PageRef ref) noexcept;
[[nodiscard]] Result<PageHeader> decode_wal_frame(std::span<const std::byte> bytes, const Anchor& target);
[[nodiscard]] Result<WalFooterImage> encode_wal_footer(const WalFooter& footer);
[[nodiscard]] Result<WalFooter> decode_wal_footer(std::span<const std::byte> bytes);

} // namespace glifistore::storage::paged
