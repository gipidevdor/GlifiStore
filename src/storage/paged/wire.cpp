// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/wire.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/crc32c.hpp"

#include <algorithm>
#include <concepts>
#include <limits>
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
constexpr std::size_t kPreviousRootBytes = 16;
constexpr std::size_t kPreviousAnchorBytes = 32;
constexpr std::size_t kMaxRootBodyBytes =
    kRootBodyBytes + kRootCreditLimit * sizeof(std::uint64_t) + kPreviousAnchorBytes;
static_assert(kMaxRootBodyBytes <= kPagePayloadBytes);
static_assert(kPagePayloadBytes <= std::numeric_limits<std::uint32_t>::max());

using CrcBasis = std::array<std::uint32_t, 32>;
constexpr std::size_t kCrcNibbleBits = 4;
using CrcShift = std::array<std::array<std::uint32_t, 16>, sizeof(std::uint32_t) * 2>;

/// Evaluate a linear CRC step represented by its values on single-bit states.
[[nodiscard]] constexpr std::uint32_t apply_crc_basis(const CrcBasis& basis, std::uint32_t crc) noexcept {
    std::uint32_t result = 0;
    for (std::size_t column = 0; crc != 0; ++column, crc >>= 1U) {
        if ((crc & 1U) != 0) {
            result ^= basis[column];
        }
    }
    return result;
}

/// Precompute a zero suffix as a linear transform using repeated squaring.
[[nodiscard]] consteval CrcShift make_crc_shift(std::size_t bytes) noexcept {
    CrcBasis shift;
    CrcBasis power;
    for (std::size_t column = 0; column < shift.size(); ++column) {
        const auto bit = std::uint32_t{1} << column;
        shift[column] = bit;
        power[column] = core::detail::crc32c_step(bit, 0);
    }
    while (bytes != 0) {
        if ((bytes & 1U) != 0) {
            for (auto& bit : shift) {
                bit = apply_crc_basis(power, bit);
            }
        }
        bytes >>= 1U;
        if (bytes != 0) {
            auto next = power;
            for (auto& bit : next) {
                bit = apply_crc_basis(power, bit);
            }
            power = next;
        }
    }
    CrcShift result;
    for (std::size_t nibble = 0; nibble < result.size(); ++nibble) {
        for (std::uint32_t value = 0; value < result[nibble].size(); ++value) {
            result[nibble][value] = apply_crc_basis(shift, value << (kCrcNibbleBits * nibble));
        }
    }
    return result;
}

constexpr auto kWalFrameShift = make_crc_shift(kWalFrameBytes);
constexpr auto kWalFrameCrcShift = make_crc_shift(kWalFrameBytes - kWalFrameCrcOffset);
constexpr auto kEmbeddedPageShift = make_crc_shift(kPageBytes);
constexpr auto kPageCrcShift = make_crc_shift(kPageBytes - kPageCrcOffset);

/// Shift one CRC state by the fixed extent represented by the nibble tables.
[[nodiscard]] std::uint32_t shift_crc(const CrcShift& shift, std::uint32_t crc) noexcept {
    std::uint32_t result = 0;
    for (const auto& nibble : shift) {
        result ^= nibble[crc & 15U];
        crc >>= kCrcNibbleBits;
    }
    return result;
}

/// Decode a fixed-width field from admitted little-endian wire bytes.
template <core::UnsignedInteger T, std::size_t Offset, std::size_t Extent>
[[nodiscard]] T get(std::span<const std::byte, Extent> bytes) noexcept {
    static_assert(Extent != std::dynamic_extent && Offset + sizeof(T) <= Extent);
    return core::read_le<T>(bytes.template subspan<Offset, sizeof(T)>());
}

/// Substitute the stored little-endian checksum into its formerly zeroed field.
[[nodiscard]] std::uint32_t
page_crc_with_stored_field(std::span<const std::byte, kPageBytes> image) noexcept {
    const auto stored = get<std::uint32_t, kPageCrcOffset>(image);
    return stored ^ shift_crc(kPageCrcShift, stored);
}

/// Write a fixed-width field within an admitted wire image.
template <core::UnsignedInteger T, std::size_t Offset, std::size_t Extent>
void put(std::span<std::byte, Extent> bytes, T value) noexcept {
    static_assert(Extent != std::dynamic_extent && Offset + sizeof(T) <= Extent);
    core::write_le<T>(bytes.template subspan<Offset, sizeof(T)>(), value);
}

/// Decode the page ID and birth fields as a single reference.
template <std::size_t Offset, std::size_t Extent>
[[nodiscard]] PageRef get_ref(std::span<const std::byte, Extent> bytes) noexcept {
    return {get<std::uint64_t, Offset>(bytes), get<std::uint64_t, Offset + 8>(bytes)};
}

/// Emit the reference's page ID and birth at adjacent offsets.
template <std::size_t Offset, std::size_t Extent>
void put_ref(std::span<std::byte, Extent> bytes, PageRef ref) noexcept {
    put<std::uint64_t, Offset>(bytes, ref.id);
    put<std::uint64_t, Offset + 8>(bytes, ref.birth);
}

/// Convert the literal signature to an equally sized byte array.
[[nodiscard]] std::span<const std::byte> magic_bytes(std::string_view magic) noexcept {
    return std::as_bytes(std::span{magic.data(), magic.size()});
}

/// Compare the format prefix before interpreting structural fields.
[[nodiscard]] bool has_magic(std::span<const std::byte> bytes, std::string_view magic) noexcept {
    return bytes.size() >= magic.size() && std::ranges::equal(bytes.first(magic.size()), magic_bytes(magic));
}

/// Compute the image CRC with its stored checksum field treated as zero.
[[nodiscard]] bool checksum_valid(std::span<const std::byte> bytes, std::size_t offset) {
    const auto stored = core::read_le<std::uint32_t>(bytes, offset);
    const auto computed = detail::storage_crc32c_zeroed(bytes, offset, sizeof(std::uint32_t));
    return stored && computed && *stored == *computed;
}

/// Reject the reserved all-zero database identity.
[[nodiscard]] bool valid_identity(Identity identity) noexcept {
    return identity.low != 0 || identity.high != 0;
}

/// Check page identity, role, reference and payload extent before encoding.
[[nodiscard]] bool valid_page(const PageHeader& page) noexcept {
    return page.kind >= PageKind::root_set && page.kind <= PageKind::column_directory &&
           valid_ref(page.ref, kMaxPageId, std::numeric_limits<std::uint64_t>::max()) &&
           valid_identity(page.identity) && page.payload_size <= kPagePayloadBytes &&
           (page.kind != PageKind::reserve || page.payload_size == 0);
}

/// Preserve the page admission order while selecting the available checksum proof.
template <typename Checksum>
    requires std::predicate<const Checksum&, std::span<const std::byte, kPageBytes>>
[[nodiscard]] Result<PageHeader> decode_page_checked(std::span<const std::byte> bytes,
                                                     const Checksum& checksum) {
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
        !detail::padding_is_zero(in.subspan(kPageHeaderBytes + page.payload_size)) || !checksum(in)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged page header or checksum"});
    }
    return page;
}

/// Check matching root generation, role references and the ordered bounded Reserve set.
[[nodiscard]] bool valid_root_set(const Anchor& anchor, const RootSet& root) noexcept {
    if (!valid_anchor(anchor) || anchor.generation == 0 || root.generation != anchor.generation ||
        root.high_water != anchor.high_water || root.credit_count > root.credits.size()) {
        return false;
    }
    if (!root.previous_root.is_null() &&
        (root.generation == 1 || root.previous_root.birth != root.generation - 1)) {
        return false;
    }
    if (anchor.mode == AnchorMode::alternating) {
        const Anchor predecessor{root.generation - 1, root.previous_high_water, anchor.identity,
                                 root.previous_root, root.previous_mode};
        if (!valid_anchor(predecessor) || predecessor.high_water > anchor.high_water) {
            return false;
        }
    } else if (root.previous_high_water != 0 || root.previous_mode != AnchorMode::mirrored) {
        return false;
    }
    const std::array refs{anchor.root, root.catalog, root.reusable, root.retirement, root.previous_root};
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

/// Reject a frame count outside the supported WAL capacity.
[[nodiscard]] bool valid_frame_count(std::uint64_t count) noexcept {
    return count != 0 && count <= kMaxWalFrames;
}

/// The compact form retains the full logical quota and admits only profitable bounded archives.
[[nodiscard]] bool valid_compact_geometry(const WalHeader& header) noexcept {
    if (header.compact_frame_bytes == 0) {
        return true;
    }
    return header.target.mode == AnchorMode::alternating && header.frame_count >= 2 &&
           header.frame_count <= kCompactWalMaxFrames &&
           header.compact_frame_bytes >= header.frame_count * kCompactWalFrameHeaderBytes &&
           header.compact_frame_bytes <= header.frame_count * kWalFrameBytes - kCompactWalMinimumSaving;
}

/// Validate both anchors, consecutive generations and bounded ordered-redo geometry.
[[nodiscard]] bool valid_wal_header(const WalHeader& header) noexcept {
    return valid_anchor(header.base) && valid_anchor(header.target) &&
           header.base.identity == header.target.identity &&
           (header.base.mode == AnchorMode::mirrored || header.target.mode == AnchorMode::alternating) &&
           header.base.generation < std::numeric_limits<std::uint64_t>::max() &&
           header.target.generation == header.base.generation + 1 &&
           header.target.high_water >= header.base.high_water && valid_frame_count(header.frame_count) &&
           header.frame_count <= header.target.high_water &&
           header.frame_count >= header.target.high_water - header.base.high_water &&
           valid_compact_geometry(header) &&
           (header.publication == WalPublication::ordinary || header.retained_prefix() ||
            header.metadata_intent()) &&
           (!header.retained_prefix() ||
            (header.target.mode == AnchorMode::alternating &&
             header.frame_count <=
                 (kRetainedWalBytes - kWalHeaderBytes - kWalFooterBytes) / kWalFrameBytes)) &&
           (!header.metadata_intent() || header.compact_frame_bytes == 0) &&
           (!(header.metadata_intent() || header.deferred_home()) ||
            (header.target.mode == AnchorMode::alternating &&
             header.frame_count == header.target.high_water - header.base.high_water &&
             header.target.root.id == header.target.high_water));
}

/// Bind each candidate frame to the successor identity, birth and high-water mark.
[[nodiscard]] bool frame_matches_target(const PageHeader& page, const Anchor& target) noexcept {
    return valid_anchor(target) && page.identity == target.identity && page.ref.birth == target.generation &&
           page.ref.id <= target.high_water;
}

} // namespace

/// Construct optional text for a checked paged failure.
std::unexpected<Error> page_error(ErrorCode code, std::string_view message) noexcept {
    return glifistore::detail::failure_with_optional_text(code, message);
}

/// Convert a bounded logical page ID into the checked main-file offset.
Result<std::uint64_t> page_offset(std::uint64_t id) {
    if (id == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged page ID"});
    }
    if (id > kMaxPageId) {
        return std::unexpected(Error{ErrorCode::limit, "paged page extent exceeds signed file offsets"});
    }
    return kDataOffset + (id - 1) * kPageBytes;
}

/// Derive the physical extent from the admitted highest page.
Result<std::uint64_t> main_extent(std::uint64_t high_water) {
    if (high_water > kMaxPageId) {
        return std::unexpected(Error{ErrorCode::limit, "paged main extent exceeds signed file offsets"});
    }
    return kDataOffset + high_water * kPageBytes;
}

/// Compute the complete WAL extent with checked frame and footer arithmetic.
Result<std::uint64_t> wal_extent(std::uint64_t frame_count) {
    if (frame_count == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "a paged WAL requires a frame"});
    }
    if (frame_count > kMaxWalFrames) {
        return std::unexpected(Error{ErrorCode::limit, "paged WAL extent exceeds signed file offsets"});
    }
    return kWalHeaderBytes + frame_count * kWalFrameBytes + kWalFooterBytes;
}

Result<std::uint64_t> wal_stored_extent(const WalHeader& header) {
    if (!valid_compact_geometry(header)) {
        return page_error(ErrorCode::invalid_argument, "invalid compact paged WAL extent");
    }
    if (header.metadata_intent()) {
        if (!valid_wal_header(header)) {
            return page_error(ErrorCode::invalid_argument, "invalid paged tail intent extent");
        }
        return header.cow_intent() ? kTailIntentMetadataBytes : kTailIntentSealedBytes;
    }
    if (header.compact_frame_bytes == 0) {
        return wal_extent(header.frame_count);
    }
    return kWalHeaderBytes + header.compact_frame_bytes + kWalFooterBytes;
}

std::optional<std::size_t>
compact_wal_frame_extent(std::span<const std::byte, kPageHeaderBytes> page_header) noexcept {
    const auto payload = get<std::uint32_t, 40>(page_header);
    if (payload > kPagePayloadBytes) {
        return std::nullopt;
    }
    return kCompactWalFrameHeaderBytes + payload;
}

/// Map an admitted WAL frame ordinal to its checked byte position.
Result<std::uint64_t> wal_frame_offset(std::uint64_t ordinal) {
    if (ordinal >= kMaxWalFrames) {
        return std::unexpected(Error{ErrorCode::limit, "paged WAL frame exceeds signed file offsets"});
    }
    return kWalHeaderBytes + ordinal * kWalFrameBytes;
}

/// Write the canonical anchor fields and checksum directly into the zeroed result.
Result<PageImage> encode_anchor(const Anchor& anchor) {
    if (!valid_anchor(anchor)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged anchor descriptor"});
    }
    Result<PageImage> image{std::in_place};
    const auto out = std::span{*image};
    std::ranges::copy(magic_bytes(kMainMagic), out.begin());
    put<std::uint32_t, 8>(out, kFormatVersion);
    put<std::uint32_t, 12>(out, static_cast<std::uint32_t>(kPageBytes));
    put<std::uint64_t, 16>(out, anchor.generation);
    put<std::uint64_t, 24>(out, anchor.high_water);
    put<std::uint64_t, 32>(out, anchor.identity.low);
    put<std::uint64_t, 40>(out, anchor.identity.high);
    put_ref<48>(out, anchor.root);
    put<std::uint8_t, 68>(out, std::to_underlying(anchor.mode));
    put<std::uint32_t, kAnchorCrcOffset>(out, detail::storage_crc32c(out));
    return image;
}

/// Check signature, version, checksum and reserved bytes before accepting an anchor.
Result<Anchor> decode_anchor(std::span<const std::byte> bytes) {
    if (bytes.size() != kPageBytes || !has_magic(bytes, kMainMagic)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged anchor extent or magic"});
    }
    const auto in = bytes.first<kPageBytes>();
    const Anchor anchor{get<std::uint64_t, 16>(in),
                        get<std::uint64_t, 24>(in),
                        {get<std::uint64_t, 32>(in), get<std::uint64_t, 40>(in)},
                        get_ref<48>(in),
                        static_cast<AnchorMode>(get<std::uint8_t, 68>(in))};
    if (get<std::uint32_t, 8>(in) != kFormatVersion || get<std::uint32_t, 12>(in) != kPageBytes ||
        !valid_anchor(anchor) || !detail::padding_is_zero(in.subspan<69>()) ||
        !checksum_valid(in, kAnchorCrcOffset)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged anchor descriptor"});
    }
    return anchor;
}

/// Fill the admitted fields of the result, then seal the whole zero-padded page.
Result<PageImage> encode_page(PageKind kind, PageRef ref, Identity identity,
                              std::span<const std::byte> payload) {
    if (payload.size() > kPagePayloadBytes) {
        return std::unexpected(Error{ErrorCode::limit, "paged page payload exceeds its extent"});
    }
    const auto payload_size = static_cast<std::uint32_t>(payload.size());
    if (!valid_page({kind, ref, identity, payload_size})) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged page descriptor"});
    }
    Result<PageImage> image{std::in_place};
    const auto out = std::span{*image};
    std::ranges::copy(magic_bytes(kPageMagic), out.begin());
    put<std::uint16_t, 4>(out, std::to_underlying(kind));
    put_ref<8>(out, ref);
    put<std::uint64_t, 24>(out, identity.low);
    put<std::uint64_t, 32>(out, identity.high);
    put<std::uint32_t, 40>(out, payload_size);
    std::ranges::copy(payload, out.subspan<kPageHeaderBytes>().begin());
    put<std::uint32_t, kPageCrcOffset>(out, detail::storage_crc32c(out));
    return image;
}

/// Check the page checksum and reject noncanonical payload extent or padding.
Result<PageHeader> decode_page(std::span<const std::byte> bytes) {
    return decode_page_checked(bytes, [](auto image) { return checksum_valid(image, kPageCrcOffset); });
}

/// Encode the root graph boundary and its sorted credit witness.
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
    put<std::uint8_t, 66>(out, std::to_underlying(anchor.mode));
    auto credits = out.subspan(kRootBodyBytes);
    for (const auto credit : std::span{root.credits}.first(root.credit_count)) {
        core::write_le<std::uint64_t>(credits.first<sizeof(credit)>(), credit);
        credits = credits.subspan(sizeof(credit));
    }
    auto body_size = kRootBodyBytes + root.credit_count * sizeof(std::uint64_t);
    if (!root.previous_root.is_null()) {
        put_ref<0>(credits.first<kPreviousRootBytes>(), root.previous_root);
        if (anchor.mode == AnchorMode::alternating) {
            const auto previous = credits.first<kPreviousAnchorBytes>();
            put<std::uint64_t, 16>(previous, root.previous_high_water);
            put<std::uint8_t, 24>(previous, std::to_underlying(root.previous_mode));
            body_size += kPreviousAnchorBytes;
        } else {
            body_size += kPreviousRootBytes;
        }
    }
    return encode_page(PageKind::root_set, anchor.root, anchor.identity, out.first(body_size));
}

/// Decode the root graph boundary and bind it to the supplied anchor.
Result<RootSet> decode_root_set(std::span<const std::byte> bytes, const Anchor& anchor) {
    auto page = decode_page(bytes);
    if (!page) {
        return std::unexpected(std::move(page.error()));
    }
    return decode_checked_root_set(bytes.first<kPageBytes>(), *page, anchor);
}

/// Bind the checked envelope before interpreting the root payload.
Result<RootSet> decode_checked_root_set(std::span<const std::byte, kPageBytes> bytes, const PageHeader& page,
                                        const Anchor& anchor) {
    if (page.kind != PageKind::root_set || page.ref != anchor.root || page.identity != anchor.identity ||
        page.payload_size < kRootBodyBytes || page.payload_size > kPagePayloadBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "paged RootSet page does not match its anchor"});
    }
    const auto body = bytes.subspan(kPageHeaderBytes, page.payload_size);
    const auto fields = body.first<kRootBodyBytes>();
    RootSet root{get<std::uint64_t, 0>(fields), get<std::uint64_t, 8>(fields), get_ref<16>(fields),
                 get_ref<32>(fields),           get_ref<48>(fields),           {},
                 get<std::uint16_t, 64>(fields)};
    const auto body_size = kRootBodyBytes + root.credit_count * sizeof(std::uint64_t);
    const auto mode = static_cast<AnchorMode>(get<std::uint8_t, 66>(fields));
    const auto previous_bytes = mode == AnchorMode::alternating ? kPreviousAnchorBytes : kPreviousRootBytes;
    const auto has_previous_root = body.size() == body_size + previous_bytes;
    if (root.credit_count > kRootCreditLimit || (!has_previous_root && body.size() != body_size) ||
        !valid_anchor_mode(mode) || mode != anchor.mode || !detail::padding_is_zero(fields.subspan<67>())) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged RootSet body"});
    }
    auto credits = body.subspan(kRootBodyBytes);
    for (auto& credit : std::span{root.credits}.first(root.credit_count)) {
        credit = core::read_le<std::uint64_t>(credits.first<sizeof(credit)>());
        credits = credits.subspan(sizeof(credit));
    }
    if (has_previous_root) {
        root.previous_root = get_ref<0>(credits.first<kPreviousRootBytes>());
        if (root.previous_root.is_null()) {
            return std::unexpected(Error{ErrorCode::corruption, "null paged RootSet predecessor suffix"});
        }
        if (mode == AnchorMode::alternating) {
            const auto previous = credits.first<kPreviousAnchorBytes>();
            root.previous_high_water = get<std::uint64_t, 16>(previous);
            root.previous_mode = static_cast<AnchorMode>(get<std::uint8_t, 24>(previous));
            if (!valid_anchor_mode(root.previous_mode) || !detail::padding_is_zero(previous.subspan<25>())) {
                return page_error(ErrorCode::corruption, "invalid paged RootSet predecessor descriptor");
            }
        }
    }
    if (!valid_root_set(anchor, root)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged RootSet references or credits"});
    }
    return root;
}

/// Encode the WAL's base and target anchor descriptors with a protected frame count.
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
    put<std::uint8_t, 108>(out, std::to_underlying(header.base.mode));
    put<std::uint8_t, 109>(out, std::to_underlying(header.target.mode));
    if (header.compact_frame_bytes != 0) {
        put<std::uint8_t, 110>(out, 1);
        put<std::uint64_t, 112>(out, header.compact_frame_bytes);
    }
    put<std::uint8_t, 111>(out, std::to_underlying(header.publication));
    put<std::uint32_t, kWalHeaderCrcOffset>(out, detail::storage_crc32c(out));
    return bytes;
}

/// Check the WAL header's CRC and admit only consistent consecutive anchors.
Result<WalHeader> decode_wal_header(std::span<const std::byte> bytes) {
    if (bytes.size() != kWalHeaderBytes || !has_magic(bytes, kWalMagic)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged WAL header extent or magic"});
    }
    const auto in = bytes.first<kWalHeaderBytes>();
    const Identity identity{get<std::uint64_t, 88>(in), get<std::uint64_t, 96>(in)};
    const WalHeader header{{get<std::uint64_t, 16>(in), get<std::uint64_t, 32>(in), identity, get_ref<48>(in),
                            static_cast<AnchorMode>(get<std::uint8_t, 108>(in))},
                           {get<std::uint64_t, 24>(in), get<std::uint64_t, 40>(in), identity, get_ref<64>(in),
                            static_cast<AnchorMode>(get<std::uint8_t, 109>(in))},
                           get<std::uint64_t, 80>(in),
                           get<std::uint64_t, 112>(in),
                           static_cast<WalPublication>(get<std::uint8_t, 111>(in))};
    const auto mode = get<std::uint8_t, 110>(in);
    if (get<std::uint32_t, 8>(in) != kFormatVersion || get<std::uint32_t, 12>(in) != kPageBytes ||
        !valid_wal_header(header) || mode != static_cast<std::uint8_t>(header.compact_frame_bytes != 0) ||
        !detail::padding_is_zero(in.subspan<120>()) || !checksum_valid(in, kWalHeaderCrcOffset)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged WAL descriptor"});
    }
    return header;
}

/// Match all known coordinates, discriminators and fixed bytes of a short retained successor header.
bool matches_retained_wal_prefix(std::span<const std::byte> bytes, const Anchor& base,
                                 WalPublication publication, std::uint64_t maximum_frames) noexcept {
    if (bytes.size() >= kWalHeaderBytes || !valid_anchor(base) ||
        base.generation == std::numeric_limits<std::uint64_t>::max() ||
        (publication != WalPublication::retained && publication != WalPublication::deferred_home)) {
        return false;
    }
    WalHeaderImage expected{};
    const auto out = std::span{expected};
    std::ranges::copy(magic_bytes(kWalMagic), out.begin());
    put<std::uint32_t, 8>(out, kFormatVersion);
    put<std::uint32_t, 12>(out, static_cast<std::uint32_t>(kPageBytes));
    put<std::uint64_t, 16>(out, base.generation);
    put<std::uint64_t, 24>(out, base.generation + 1);
    put<std::uint64_t, 32>(out, base.high_water);
    put_ref<48>(out, base.root);
    put<std::uint64_t, 72>(out, base.generation + 1);
    put<std::uint64_t, 88>(out, base.identity.low);
    put<std::uint64_t, 96>(out, base.identity.high);
    put<std::uint8_t, 108>(out, std::to_underlying(base.mode));
    put<std::uint8_t, 109>(out, std::to_underlying(AnchorMode::alternating));
    put<std::uint8_t, 111>(out, std::to_underlying(publication));
    const auto matches = [&](std::size_t first, std::size_t last) {
        if (bytes.size() <= first) {
            return true;
        }
        const auto count = std::min(bytes.size(), last) - first;
        return std::ranges::equal(bytes.subspan(first, count), out.subspan(first, count));
    };
    if (bytes.size() >= 48) {
        const auto high_water = core::read_le<std::uint64_t>(bytes.subspan<40, 8>());
        if (high_water < base.high_water || high_water > kMaxPageId) {
            return false;
        }
        constexpr auto retained_frames =
            (kRetainedWalBytes - kWalHeaderBytes - kWalFooterBytes) / kWalFrameBytes;
        const auto bound = std::min(maximum_frames, retained_frames);
        const auto fresh = high_water - base.high_water;
        if (fresh > bound) {
            return false;
        }
        if (publication == WalPublication::deferred_home) {
            put<std::uint64_t, 64>(out, high_water);
            put<std::uint64_t, 80>(out, fresh);
            if (fresh == 0 || !matches(64, 72) || !matches(80, 88)) {
                return false;
            }
        }
        if (bytes.size() >= 72) {
            const auto root_id = core::read_le<std::uint64_t>(bytes.subspan<64, 8>());
            if (root_id == 0 || root_id > high_water) {
                return false;
            }
        }
        if (bytes.size() >= 88) {
            const auto frames = core::read_le<std::uint64_t>(bytes.subspan<80, 8>());
            if (frames == 0 || frames < fresh || frames > bound || frames > high_water) {
                return false;
            }
            if (bytes.size() > 110 && bytes[110] == std::byte{1}) {
                if (frames < 2 || frames > kCompactWalMaxFrames) {
                    return false;
                }
                if (bytes.size() >= 120) {
                    const auto extent = core::read_le<std::uint64_t>(bytes.subspan<112, 8>());
                    if (extent < frames * kCompactWalFrameHeaderBytes ||
                        extent > frames * kWalFrameBytes - kCompactWalMinimumSaving) {
                        return false;
                    }
                }
            }
        }
    }
    return matches(0, 40) && matches(48, 64) && matches(72, 80) && matches(88, 104) && matches(108, 110) &&
           matches(111, 112) && matches(120, 128) &&
           (bytes.size() <= 110 ||
            (bytes[110] == std::byte{} ? matches(112, 120) : bytes[110] == std::byte{1}));
}

/// Validate and embed the target page image as one canonical redo frame.
Result<WalFrameImage> encode_wal_frame(std::span<const std::byte> image, const Anchor& target) {
    const auto page = decode_page(image);
    if (!page) {
        return std::unexpected(page.error());
    }
    if (!frame_matches_target(*page, target)) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "paged WAL image does not match the target"});
    }
    auto result = Result<WalFrameImage>{std::in_place};
    const auto prefix = encode_checked_wal_prefix(image.first<kPageBytes>(), page->ref);
    const auto out = std::span{*result};
    std::ranges::copy(prefix, out.begin());
    std::ranges::copy(image, out.subspan<kWalFramePrefixBytes>().begin());
    return result;
}

/// Seal the same concatenation as the full frame without copying its page.
WalFramePrefix encode_prepared_wal_prefix(std::span<const std::byte, kPageBytes> image,
                                          PageRef ref) noexcept {
    WalFramePrefix bytes{};
    const auto out = std::span{bytes};
    put_ref<0>(out, ref);
    detail::StorageCrc32c crc;
    crc.update(out);
    crc.update(image);
    put<std::uint32_t, kWalFrameCrcOffset>(out, crc.checksum());
    return bytes;
}

WalFramePrefix encode_checked_wal_prefix(std::span<const std::byte, kPageBytes> image, PageRef ref) noexcept {
    WalFramePrefix bytes{};
    const auto out = std::span{bytes};
    put_ref<0>(out, ref);
    const auto prefix_crc = detail::storage_crc32c(out);
    const auto frame_crc = shift_crc(kEmbeddedPageShift, prefix_crc) ^ page_crc_with_stored_field(image);
    put<std::uint32_t, kWalFrameCrcOffset>(out, frame_crc);
    return bytes;
}

std::uint32_t append_checked_wal_frame_crc(std::uint32_t ordered_crc,
                                           std::span<const std::byte, kWalFramePrefixBytes> prefix) noexcept {
    const auto frame_crc = get<std::uint32_t, kWalFrameCrcOffset>(prefix);
    // A little-endian replacement at the zeroed CRC field contributes its
    // reflected zero-suffix shift. Combine finalized CRCs by XOR after shifting
    // the preceding stream over the complete frame.
    return shift_crc(kWalFrameShift, ordered_crc) ^ frame_crc ^ shift_crc(kWalFrameCrcShift, frame_crc);
}

/// Validate frame CRC and prove its embedded page belongs to the target.
Result<PageHeader> decode_wal_frame(std::span<const std::byte> bytes, const Anchor& target) {
    if (bytes.size() != kWalFrameBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged WAL frame extent"});
    }
    const auto in = bytes.first<kWalFrameBytes>();
    if (get<std::uint32_t, 20>(in) != 0 || !checksum_valid(in, kWalFrameCrcOffset)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged WAL frame prefix or checksum"});
    }
    auto page = decode_page_checked(in.last<kPageBytes>(), [&](auto image) {
        const auto prefix_crc = detail::storage_crc32c_zeroed(in.first<kWalFramePrefixBytes>(),
                                                              kWalFrameCrcOffset, sizeof(std::uint32_t));
        if (!prefix_crc) {
            return false;
        }
        // The current frame CRC binds these exact bytes. Remove its zeroed prefix contribution
        // and compare the resulting page CRC with the stored field's canonical substitution.
        const auto embedded =
            get<std::uint32_t, kWalFrameCrcOffset>(in) ^ shift_crc(kEmbeddedPageShift, *prefix_crc);
        return embedded == page_crc_with_stored_field(image);
    });
    if (!page) {
        return std::unexpected(std::move(page.error()));
    }
    if (get_ref<0>(in) != page->ref || !frame_matches_target(*page, target)) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged WAL frame does not match its after-image or target"});
    }
    return page;
}

/// Seal the ordered frame count and successor generation in the footer.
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

/// Validate footer geometry, checksum and reserved bytes before returning its witness.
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

TailCommitSealImage encode_tail_commit_seal(const WalHeader& header, const WalHeaderImage& prepared_header,
                                            const WalFooterImage& prepared_footer,
                                            std::uint32_t image_crc) noexcept {
    TailCommitSealImage bytes{};
    const auto out = std::span{bytes};
    constexpr std::string_view magic = "GLIFCOM3";
    std::ranges::copy(magic_bytes(magic), out.begin());
    put<std::uint64_t, 8>(out, header.target.generation);
    put<std::uint64_t, 16>(out, header.frame_count);
    put<std::uint64_t, 24>(out, header.target.high_water);
    put<std::uint32_t, 32>(out, image_crc);
    detail::StorageCrc32c prepared_crc;
    prepared_crc.update(prepared_header);
    prepared_crc.update(prepared_footer);
    put<std::uint32_t, 36>(out, prepared_crc.checksum());
    put<std::uint32_t, 40>(out, detail::storage_crc32c(out));
    return bytes;
}

} // namespace glifistore::storage::paged
