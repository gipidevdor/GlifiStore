// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/wire.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/snapshot_checksum.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

namespace glifistore::storage::paged {
namespace {

constexpr std::string_view kMainMagic = "GLIFR003";
constexpr std::string_view kPageMagic = "GSP3";
constexpr std::string_view kWalMagic = "GLIFW003";
constexpr std::string_view kFooterMagic = "GLIFEND3";
constexpr std::uint32_t kFormatVersion = 3;
constexpr std::size_t kAnchorCrcOffset = 64;
constexpr std::size_t kPageCrcOffset = 44;
constexpr std::size_t kWalHeaderCrcOffset = 104;
constexpr std::size_t kWalFrameCrcOffset = 16;
constexpr std::size_t kWalFooterCrcOffset = 28;
constexpr std::size_t kRootBodyBytes = 72;
constexpr std::size_t kMaxRootBodyBytes = kRootBodyBytes + kRootCreditLimit * sizeof(std::uint64_t);
static_assert(kMaxRootBodyBytes <= kPagePayloadBytes);

template <core::UnsignedInteger T, std::size_t Offset, std::size_t Extent>
[[nodiscard]] T get(std::span<const std::byte, Extent> bytes) noexcept {
    static_assert(Extent != std::dynamic_extent && Offset + sizeof(T) <= Extent);
    return core::read_le<T>(bytes.template subspan<Offset, sizeof(T)>());
}

template <core::UnsignedInteger T, std::size_t Offset, std::size_t Extent>
void put(std::span<std::byte, Extent> bytes, T value) noexcept {
    static_assert(Extent != std::dynamic_extent && Offset + sizeof(T) <= Extent);
    core::write_le<T>(bytes.template subspan<Offset, sizeof(T)>(), value);
}

template <std::size_t Offset, std::size_t Extent>
[[nodiscard]] PageRef get_ref(std::span<const std::byte, Extent> bytes) noexcept {
    return {get<std::uint64_t, Offset>(bytes), get<std::uint64_t, Offset + 8>(bytes)};
}

template <std::size_t Offset, std::size_t Extent>
void put_ref(std::span<std::byte, Extent> bytes, PageRef ref) noexcept {
    put<std::uint64_t, Offset>(bytes, ref.id);
    put<std::uint64_t, Offset + 8>(bytes, ref.birth);
}

[[nodiscard]] std::span<const std::byte> magic_bytes(std::string_view magic) noexcept {
    return std::as_bytes(std::span{magic.data(), magic.size()});
}

[[nodiscard]] bool has_magic(std::span<const std::byte> bytes, std::string_view magic) noexcept {
    return bytes.size() >= magic.size() && std::ranges::equal(bytes.first(magic.size()), magic_bytes(magic));
}

[[nodiscard]] bool checksum_valid(std::span<const std::byte> bytes, std::size_t offset) {
    const auto stored = core::read_le<std::uint32_t>(bytes, offset);
    const auto computed = detail::storage_crc32c_zeroed(bytes, offset, sizeof(std::uint32_t));
    return stored && computed && *stored == *computed;
}

[[nodiscard]] bool valid_identity(Identity identity) noexcept {
    return identity.low != 0 || identity.high != 0;
}

[[nodiscard]] bool valid_ref(PageRef ref, std::uint64_t high_water, std::uint64_t generation) noexcept {
    return ref.id != 0 && ref.id <= high_water && ref.birth != 0 && ref.birth <= generation;
}

[[nodiscard]] bool valid_anchor(const Anchor& anchor) noexcept {
    if (!valid_identity(anchor.identity) || anchor.high_water > kMaxPageId) {
        return false;
    }
    if (anchor.generation == 0) {
        return anchor.high_water == 0 && anchor.root.is_null();
    }
    return valid_ref(anchor.root, anchor.high_water, anchor.generation) &&
           anchor.root.birth == anchor.generation;
}

[[nodiscard]] bool valid_page(const PageHeader& page) noexcept {
    return page.kind >= PageKind::root_set && page.kind <= PageKind::column_directory &&
           valid_ref(page.ref, kMaxPageId, std::numeric_limits<std::uint64_t>::max()) &&
           valid_identity(page.identity) && page.payload_size <= kPagePayloadBytes &&
           (page.kind != PageKind::reserve || page.payload_size == 0);
}

[[nodiscard]] bool valid_root_set(const Anchor& anchor, const RootSet& root) noexcept {
    if (!valid_anchor(anchor) || anchor.generation == 0 || root.generation != anchor.generation ||
        root.high_water != anchor.high_water || root.credit_count > root.credits.size()) {
        return false;
    }
    const std::array refs{anchor.root, root.catalog, root.reusable, root.retirement};
    for (std::size_t index = 1; index < refs.size(); ++index) {
        const auto ref = refs[index];
        if (!ref.is_null() && (!valid_ref(ref, root.high_water, root.generation) ||
                               std::ranges::find(std::span{refs}.first(index), ref.id, &PageRef::id) !=
                                   std::span{refs}.first(index).end())) {
            return false;
        }
    }
    std::uint64_t previous{};
    for (const auto credit : std::span{root.credits}.first(root.credit_count)) {
        if (credit <= previous || credit > root.high_water ||
            std::ranges::find(refs, credit, &PageRef::id) != refs.end()) {
            return false;
        }
        previous = credit;
    }
    return true;
}

[[nodiscard]] bool valid_frame_count(std::uint64_t count) noexcept {
    return count != 0 && count <= kMaxWalFrames;
}

[[nodiscard]] bool valid_wal_header(const WalHeader& header) noexcept {
    return valid_anchor(header.base) && valid_anchor(header.target) &&
           header.base.identity == header.target.identity &&
           header.base.generation < std::numeric_limits<std::uint64_t>::max() &&
           header.target.generation == header.base.generation + 1 &&
           header.target.high_water >= header.base.high_water && valid_frame_count(header.frame_count) &&
           header.frame_count <= header.target.high_water &&
           header.frame_count >= header.target.high_water - header.base.high_water;
}

[[nodiscard]] bool frame_matches_target(const PageHeader& page, const Anchor& target) noexcept {
    return valid_anchor(target) && page.identity == target.identity && page.ref.birth == target.generation &&
           page.ref.id <= target.high_water;
}

} // namespace

Result<std::uint64_t> page_offset(std::uint64_t id) {
    if (id == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged page ID"});
    }
    if (id > kMaxPageId) {
        return std::unexpected(Error{ErrorCode::limit, "paged page extent exceeds signed file offsets"});
    }
    return kDataOffset + (id - 1) * kPageBytes;
}

Result<std::uint64_t> main_extent(std::uint64_t high_water) {
    if (high_water > kMaxPageId) {
        return std::unexpected(Error{ErrorCode::limit, "paged main extent exceeds signed file offsets"});
    }
    return kDataOffset + high_water * kPageBytes;
}

Result<std::uint64_t> wal_extent(std::uint64_t frame_count) {
    if (frame_count == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "a paged WAL requires a frame"});
    }
    if (frame_count > kMaxWalFrames) {
        return std::unexpected(Error{ErrorCode::limit, "paged WAL extent exceeds signed file offsets"});
    }
    return kWalHeaderBytes + frame_count * kWalFrameBytes + kWalFooterBytes;
}

Result<std::uint64_t> wal_frame_offset(std::uint64_t ordinal) {
    if (ordinal >= kMaxWalFrames) {
        return std::unexpected(Error{ErrorCode::limit, "paged WAL frame exceeds signed file offsets"});
    }
    return kWalHeaderBytes + ordinal * kWalFrameBytes;
}

Result<PageImage> encode_anchor(const Anchor& anchor) {
    if (!valid_anchor(anchor)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged anchor descriptor"});
    }
    PageImage bytes{};
    const auto out = std::span{bytes};
    std::ranges::copy(magic_bytes(kMainMagic), out.begin());
    put<std::uint32_t, 8>(out, kFormatVersion);
    put<std::uint32_t, 12>(out, static_cast<std::uint32_t>(kPageBytes));
    put<std::uint64_t, 16>(out, anchor.generation);
    put<std::uint64_t, 24>(out, anchor.high_water);
    put<std::uint64_t, 32>(out, anchor.identity.low);
    put<std::uint64_t, 40>(out, anchor.identity.high);
    put_ref<48>(out, anchor.root);
    put<std::uint32_t, kAnchorCrcOffset>(out, detail::storage_crc32c(out));
    return bytes;
}

Result<Anchor> decode_anchor(std::span<const std::byte> bytes) {
    if (bytes.size() != kPageBytes || !has_magic(bytes, kMainMagic)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged anchor extent or magic"});
    }
    const auto in = bytes.first<kPageBytes>();
    const Anchor anchor{get<std::uint64_t, 16>(in),
                        get<std::uint64_t, 24>(in),
                        {get<std::uint64_t, 32>(in), get<std::uint64_t, 40>(in)},
                        get_ref<48>(in)};
    if (get<std::uint32_t, 8>(in) != kFormatVersion || get<std::uint32_t, 12>(in) != kPageBytes ||
        !valid_anchor(anchor) || !detail::padding_is_zero(in.subspan<68>()) ||
        !checksum_valid(in, kAnchorCrcOffset)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged anchor descriptor"});
    }
    return anchor;
}

Result<PageImage> encode_page(PageKind kind, PageRef ref, Identity identity,
                              std::span<const std::byte> payload) {
    if (payload.size() > kPagePayloadBytes) {
        return std::unexpected(Error{ErrorCode::limit, "paged page payload exceeds its extent"});
    }
    if (!valid_page({kind, ref, identity, static_cast<std::uint32_t>(payload.size())})) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged page descriptor"});
    }
    PageImage bytes{};
    const auto out = std::span{bytes};
    std::ranges::copy(magic_bytes(kPageMagic), out.begin());
    put<std::uint16_t, 4>(out, std::to_underlying(kind));
    put_ref<8>(out, ref);
    put<std::uint64_t, 24>(out, identity.low);
    put<std::uint64_t, 32>(out, identity.high);
    put<std::uint32_t, 40>(out, static_cast<std::uint32_t>(payload.size()));
    std::ranges::copy(payload, out.subspan<kPageHeaderBytes>().begin());
    put<std::uint32_t, kPageCrcOffset>(out, detail::storage_crc32c(out));
    return bytes;
}

Result<PageHeader> decode_page(std::span<const std::byte> bytes) {
    if (bytes.size() != kPageBytes || !has_magic(bytes, kPageMagic)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged page extent or magic"});
    }
    const auto in = bytes.first<kPageBytes>();
    const PageHeader page{static_cast<PageKind>(get<std::uint16_t, 4>(in)),
                          get_ref<8>(in),
                          {get<std::uint64_t, 24>(in), get<std::uint64_t, 32>(in)},
                          get<std::uint32_t, 40>(in)};
    if (!valid_page(page) || get<std::uint16_t, 6>(in) != 0 ||
        !detail::padding_is_zero(in.subspan<48, 16>()) ||
        !detail::padding_is_zero(in.subspan(kPageHeaderBytes + page.payload_size)) ||
        !checksum_valid(in, kPageCrcOffset)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged page header or checksum"});
    }
    return page;
}

Result<PageImage> encode_root_set(const Anchor& anchor, const RootSet& root) {
    if (!valid_root_set(anchor, root)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged RootSet descriptor"});
    }
    std::array<std::byte, kMaxRootBodyBytes> body{};
    const auto out = std::span{body};
    put<std::uint64_t, 0>(out, root.generation);
    put<std::uint64_t, 8>(out, root.high_water);
    put_ref<16>(out, root.catalog);
    put_ref<32>(out, root.reusable);
    put_ref<48>(out, root.retirement);
    put<std::uint16_t, 64>(out, static_cast<std::uint16_t>(root.credit_count));
    auto credits = out.subspan(kRootBodyBytes);
    for (const auto credit : std::span{root.credits}.first(root.credit_count)) {
        core::write_le<std::uint64_t>(credits.first<sizeof(credit)>(), credit);
        credits = credits.subspan(sizeof(credit));
    }
    return encode_page(PageKind::root_set, anchor.root, anchor.identity,
                       out.first(kRootBodyBytes + root.credit_count * sizeof(std::uint64_t)));
}

Result<RootSet> decode_root_set(std::span<const std::byte> bytes, const Anchor& anchor) {
    const auto page = decode_page(bytes);
    if (!page) {
        return std::unexpected(page.error());
    }
    if (page->kind != PageKind::root_set || page->ref != anchor.root || page->identity != anchor.identity ||
        page->payload_size < kRootBodyBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "paged RootSet page does not match its anchor"});
    }
    const auto body = bytes.subspan(kPageHeaderBytes, page->payload_size);
    const auto fields = body.first<kRootBodyBytes>();
    RootSet root{get<std::uint64_t, 0>(fields), get<std::uint64_t, 8>(fields), get_ref<16>(fields),
                 get_ref<32>(fields),           get_ref<48>(fields),           {},
                 get<std::uint16_t, 64>(fields)};
    if (root.credit_count > kRootCreditLimit ||
        body.size() != kRootBodyBytes + root.credit_count * sizeof(std::uint64_t) ||
        !detail::padding_is_zero(fields.subspan<66>())) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged RootSet body"});
    }
    auto credits = body.subspan(kRootBodyBytes);
    for (auto& credit : std::span{root.credits}.first(root.credit_count)) {
        credit = core::read_le<std::uint64_t>(credits.first<sizeof(credit)>());
        credits = credits.subspan(sizeof(credit));
    }
    if (!valid_root_set(anchor, root)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged RootSet references or credits"});
    }
    return root;
}

Result<WalHeaderImage> encode_wal_header(const WalHeader& header) {
    if (!valid_wal_header(header)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged WAL descriptor"});
    }
    WalHeaderImage bytes{};
    const auto out = std::span{bytes};
    std::ranges::copy(magic_bytes(kWalMagic), out.begin());
    put<std::uint32_t, 8>(out, kFormatVersion);
    put<std::uint32_t, 12>(out, static_cast<std::uint32_t>(kPageBytes));
    put<std::uint64_t, 16>(out, header.base.generation);
    put<std::uint64_t, 24>(out, header.target.generation);
    put<std::uint64_t, 32>(out, header.base.high_water);
    put<std::uint64_t, 40>(out, header.target.high_water);
    put_ref<48>(out, header.base.root);
    put_ref<64>(out, header.target.root);
    put<std::uint64_t, 80>(out, header.frame_count);
    put<std::uint64_t, 88>(out, header.base.identity.low);
    put<std::uint64_t, 96>(out, header.base.identity.high);
    put<std::uint32_t, kWalHeaderCrcOffset>(out, detail::storage_crc32c(out));
    return bytes;
}

Result<WalHeader> decode_wal_header(std::span<const std::byte> bytes) {
    if (bytes.size() != kWalHeaderBytes || !has_magic(bytes, kWalMagic)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged WAL header extent or magic"});
    }
    const auto in = bytes.first<kWalHeaderBytes>();
    const Identity identity{get<std::uint64_t, 88>(in), get<std::uint64_t, 96>(in)};
    const WalHeader header{
        {get<std::uint64_t, 16>(in), get<std::uint64_t, 32>(in), identity, get_ref<48>(in)},
        {get<std::uint64_t, 24>(in), get<std::uint64_t, 40>(in), identity, get_ref<64>(in)},
        get<std::uint64_t, 80>(in)};
    if (get<std::uint32_t, 8>(in) != kFormatVersion || get<std::uint32_t, 12>(in) != kPageBytes ||
        !valid_wal_header(header) || !detail::padding_is_zero(in.subspan<108>()) ||
        !checksum_valid(in, kWalHeaderCrcOffset)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged WAL descriptor"});
    }
    return header;
}

Result<WalFrameImage> encode_wal_frame(std::span<const std::byte> image, const Anchor& target) {
    const auto page = decode_page(image);
    if (!page) {
        return std::unexpected(page.error());
    }
    if (!frame_matches_target(*page, target)) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "paged WAL image does not match the target"});
    }
    return encode_prepared_wal_frame(image.first<kPageBytes>(), page->ref);
}

WalFrameImage encode_prepared_wal_frame(std::span<const std::byte, kPageBytes> image, PageRef ref) noexcept {
    WalFrameImage bytes;
    const auto out = std::span{bytes};
    put_ref<0>(out, ref);
    std::ranges::fill(out.subspan<kWalFrameCrcOffset, kWalFramePrefixBytes - kWalFrameCrcOffset>(),
                      std::byte{});
    std::ranges::copy(image, out.subspan<kWalFramePrefixBytes>().begin());
    put<std::uint32_t, kWalFrameCrcOffset>(out, detail::storage_crc32c(out));
    return bytes;
}

Result<PageHeader> decode_wal_frame(std::span<const std::byte> bytes, const Anchor& target) {
    if (bytes.size() != kWalFrameBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged WAL frame extent"});
    }
    const auto in = bytes.first<kWalFrameBytes>();
    if (get<std::uint32_t, 20>(in) != 0 || !checksum_valid(in, kWalFrameCrcOffset)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged WAL frame prefix or checksum"});
    }
    auto page = decode_page(in.subspan<kWalFramePrefixBytes>());
    if (!page) {
        return std::unexpected(std::move(page.error()));
    }
    if (get_ref<0>(in) != page->ref || !frame_matches_target(*page, target)) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged WAL frame does not match its after-image or target"});
    }
    return page;
}

Result<WalFooterImage> encode_wal_footer(const WalFooter& footer) {
    if (footer.generation == 0 || !valid_frame_count(footer.frame_count)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged WAL footer"});
    }
    WalFooterImage bytes{};
    const auto out = std::span{bytes};
    std::ranges::copy(magic_bytes(kFooterMagic), out.begin());
    put<std::uint64_t, 8>(out, footer.generation);
    put<std::uint64_t, 16>(out, footer.frame_count);
    put<std::uint32_t, 24>(out, footer.ordered_crc);
    put<std::uint32_t, kWalFooterCrcOffset>(out, detail::storage_crc32c(out));
    return bytes;
}

Result<WalFooter> decode_wal_footer(std::span<const std::byte> bytes) {
    if (bytes.size() != kWalFooterBytes || !has_magic(bytes, kFooterMagic)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged WAL footer extent or magic"});
    }
    const auto in = bytes.first<kWalFooterBytes>();
    const WalFooter footer{get<std::uint64_t, 8>(in), get<std::uint64_t, 16>(in), get<std::uint32_t, 24>(in)};
    if (footer.generation == 0 || !valid_frame_count(footer.frame_count) ||
        !checksum_valid(in, kWalFooterCrcOffset)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged WAL footer"});
    }
    return footer;
}

} // namespace glifistore::storage::paged
