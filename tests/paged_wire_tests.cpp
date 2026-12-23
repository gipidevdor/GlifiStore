// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/core/codec.hpp"
#include "storage/paged/wire.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {

namespace paged = glifistore::storage::paged;
namespace core = glifistore::core;
using glifistore::ErrorCode;
using glifistore::Result;

constexpr paged::Identity kIdentity{0x0102030405060708ULL, 0x1112131415161718ULL};
constexpr paged::Anchor kBase{8, 0x200, kIdentity, {0x100, 8}};
constexpr paged::Anchor kTarget{9, 0x203, kIdentity, {0x102, 9}};
constexpr paged::Anchor kEmpty{0, 0, kIdentity, {}};
constexpr paged::RootSet kRoot{9, 0x203, {4, 8}, {5, 7}, {6, 6}, {8, 0x201, 0x202, 0x203}, 4};

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Compares rejected wire input with the expected error category.
template <typename T> void error_is(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Writes one little-endian fixture field after checking its extent.
template <core::UnsignedInteger T> void rewrite(std::span<std::byte> bytes, std::size_t offset, T value) {
    require(core::write_le<T>(bytes, offset, value).has_value(), "test mutation fits its image");
}

/// Reseals wire bytes after a deliberate structural change.
void repair_crc(std::span<std::byte> bytes, std::size_t offset) {
    rewrite(bytes, offset, take(core::crc32c_zeroed(bytes, offset, sizeof(std::uint32_t))));
}

/// Checks that wire magic matches the stored bytes.
void require_magic(std::span<const std::byte> bytes, std::string_view expected) {
    require(std::ranges::equal(bytes.first(expected.size()),
                               std::as_bytes(std::span{expected.data(), expected.size()})),
            "wire magic matches the stored bytes");
}

/// Checks frame and footer offsets are independent of native object sizes.
void address_bounds() {
    require(take(paged::page_offset(1)) == 32768 && take(paged::page_offset(2)) == 49152 &&
                take(paged::main_extent(0)) == 32768,
            "page IDs are one-based after two anchor pages");
    require(take(paged::page_offset(paged::kMaxPageId)) + 16384 ==
                    take(paged::main_extent(paged::kMaxPageId)) &&
                take(paged::main_extent(paged::kMaxPageId)) <= paged::kMaxFileOffset,
            "the highest page fits through its final byte");
    error_is(paged::page_offset(0), ErrorCode::invalid_argument, "page zero is a null reference");
    error_is(paged::page_offset(paged::kMaxPageId + 1), ErrorCode::limit, "next page exceeds signed offsets");
    error_is(paged::main_extent(paged::kMaxPageId + 1), ErrorCode::limit, "excess main extent rejects");
    require(take(paged::wal_frame_offset(0)) == 128 && take(paged::wal_frame_offset(1)) == 16536 &&
                take(paged::wal_extent(1)) == 16568,
            "frame and footer offsets are independent of native object sizes");
    require(take(paged::wal_frame_offset(paged::kMaxWalFrames - 1)) + 16408 + 32 ==
                    take(paged::wal_extent(paged::kMaxWalFrames)) &&
                take(paged::wal_extent(paged::kMaxWalFrames)) <= paged::kMaxFileOffset,
            "the final admitted frame leaves space for its footer");
    error_is(paged::wal_extent(0), ErrorCode::invalid_argument, "a transaction requires frames");
    error_is(paged::wal_frame_offset(paged::kMaxWalFrames), ErrorCode::limit,
             "reject the first excess frame");
    error_is(paged::wal_extent(paged::kMaxWalFrames + 1), ErrorCode::limit,
             "reject the first excess WAL extent");
}

/// Checks anchor fields and independent golden checksum use the specified offsets.
void anchor_images() {
    const auto bytes = take(paged::encode_anchor(kTarget));
    require_magic(bytes, "GLIFR003");
    require(take(core::read_le<std::uint32_t>(bytes, 8)) == 3 &&
                take(core::read_le<std::uint32_t>(bytes, 12)) == 16384 &&
                take(core::read_le<std::uint64_t>(bytes, 16)) == 9 &&
                take(core::read_le<std::uint64_t>(bytes, 24)) == 0x203 && bytes[32] == std::byte{8} &&
                bytes[39] == std::byte{1} && bytes[40] == std::byte{24} && bytes[47] == std::byte{17} &&
                take(core::read_le<std::uint64_t>(bytes, 48)) == 0x102 &&
                take(core::read_le<std::uint64_t>(bytes, 56)) == 9 &&
                take(core::read_le<std::uint32_t>(bytes, 64)) == 0x61047148U,
            "anchor fields and independent golden checksum use the specified offsets");
    require(take(paged::decode_anchor(bytes)) == kTarget &&
                take(paged::decode_anchor(take(paged::encode_anchor(kEmpty)))) == kEmpty,
            "positive and generation-zero anchor round trips");
    error_is(paged::decode_anchor(std::span{bytes}.first(68)), ErrorCode::corruption,
             "a truncated full anchor rejects");
    auto invalid = kEmpty;
    invalid.high_water = 1;
    error_is(paged::encode_anchor(invalid), ErrorCode::invalid_argument, "generation zero has no pages");
    invalid = kTarget;
    invalid.root.birth = 8;
    error_is(paged::encode_anchor(invalid), ErrorCode::invalid_argument, "root birth equals generation");
    auto changed = bytes;
    changed.back() = std::byte{1};
    repair_crc(changed, 64);
    error_is(paged::decode_anchor(changed), ErrorCode::corruption,
             "checksummed nonzero anchor padding rejects");
    changed = bytes;
    rewrite(changed, 24, paged::kMaxPageId + 1);
    repair_crc(changed, 64);
    error_is(paged::decode_anchor(changed), ErrorCode::corruption, "checksummed oversized anchor rejects");
}

/// Checks that rootSet body, page header and independent checksum match the wire layout.
void page_and_root_images() {
    const auto bytes = take(paged::encode_root_set(kTarget, kRoot));
    require_magic(bytes, "GSP3");
    const auto header = take(paged::decode_page(bytes));
    require(header == paged::PageHeader{paged::PageKind::root_set, kTarget.root, kIdentity, 104} &&
                take(core::read_le<std::uint32_t>(bytes, 44)) == 0xd307f564U &&
                take(core::read_le<std::uint16_t>(bytes, 128)) == 4 &&
                take(core::read_le<std::uint64_t>(bytes, 160)) == 0x203,
            "RootSet body, page header and independent checksum match the wire layout");
    const auto matches_root = [](const paged::RootSet& root) {
        return root.generation == kRoot.generation && root.high_water == kRoot.high_water &&
               root.catalog == kRoot.catalog && root.reusable == kRoot.reusable &&
               root.retirement == kRoot.retirement && root.credit_count == kRoot.credit_count &&
               root.credits == kRoot.credits && root.previous_root.is_null();
    };
    require(matches_root(take(paged::decode_root_set(bytes, kTarget))) &&
                matches_root(take(paged::decode_checked_root_set(bytes, header, kTarget))),
            "raw and checked RootSet decoders preserve the descriptor");
    auto invalid = kRoot;
    invalid.reusable.id = invalid.catalog.id;
    error_is(paged::encode_root_set(kTarget, invalid), ErrorCode::invalid_argument,
             "physical root IDs are disjoint even if births differ");
    invalid = kRoot;
    invalid.credits[0] = invalid.retirement.id;
    error_is(paged::encode_root_set(kTarget, invalid), ErrorCode::invalid_argument,
             "allocator credits cannot alias reachable roots");
    auto changed = bytes;
    rewrite(changed, 144, std::uint64_t{8});
    repair_crc(changed, 44);
    const auto raw = paged::decode_root_set(changed, kTarget);
    const auto checked = paged::decode_checked_root_set(changed, take(paged::decode_page(changed)), kTarget);
    require(!raw && !checked && raw.error().code == ErrorCode::corruption &&
                checked.error().code == raw.error().code && checked.error().message == raw.error().message &&
                checked.error().message == "invalid paged RootSet references or credits",
            "both decoders reject checksummed duplicate credits with the same diagnostic");
    const auto wrong_anchor = paged::decode_checked_root_set(bytes, header, kEmpty);
    require(!wrong_anchor && wrong_anchor.error().code == ErrorCode::corruption &&
                wrong_anchor.error().message == "paged RootSet page does not match its anchor",
            "a checked page still binds to the requested anchor");
    changed = bytes;
    rewrite(changed, 4, std::uint16_t{14});
    repair_crc(changed, 44);
    error_is(paged::decode_page(changed), ErrorCode::corruption, "unassigned role rejects before use");
    changed = bytes;
    rewrite(changed, 40, std::uint32_t{16321});
    repair_crc(changed, 44);
    error_is(paged::decode_page(changed), ErrorCode::corruption,
             "oversized body rejects without an out-of-bounds read");
    changed = bytes;
    changed.back() ^= std::byte{0xff};
    repair_crc(changed, 44);
    error_is(paged::decode_page(changed), ErrorCode::corruption, "checksummed nonzero page padding rejects");
    const std::array reserve_data{std::byte{0}};
    error_is(paged::encode_page(paged::PageKind::reserve, {1, 9}, kIdentity, reserve_data),
             ErrorCode::invalid_argument, "a Reserve page has no payload");
}

/// Verify each new mode byte and the exact predecessor descriptor independently of the codecs.
void alternating_anchor_images() {
    auto target = kTarget;
    target.mode = paged::AnchorMode::alternating;
    auto expected_anchor = take(paged::encode_anchor(kTarget));
    expected_anchor[68] = std::byte{1};
    repair_crc(expected_anchor, 64);
    require(take(paged::encode_anchor(target)) == expected_anchor &&
                take(paged::decode_anchor(expected_anchor)) == target,
            "alternating anchor mode occupies its exact covered byte");
    auto malformed = expected_anchor;
    malformed[68] = std::byte{2};
    repair_crc(malformed, 64);
    error_is(paged::decode_anchor(malformed), ErrorCode::corruption, "unknown anchor mode rejects");
    malformed = expected_anchor;
    malformed[69] = std::byte{1};
    repair_crc(malformed, 64);
    error_is(paged::decode_anchor(malformed), ErrorCode::corruption, "anchor mode padding remains zero");
    auto initial = kEmpty;
    initial.mode = paged::AnchorMode::alternating;
    error_is(paged::encode_anchor(initial), ErrorCode::invalid_argument, "empty anchor remains mirrored");

    auto legacy_root = kRoot;
    legacy_root.previous_root = kBase.root;
    auto root = legacy_root;
    root.previous_high_water = kBase.high_water;
    auto expected_root = take(paged::encode_root_set(kTarget, legacy_root));
    expected_root[130] = std::byte{1};
    rewrite(expected_root, 40, std::uint32_t{136});
    rewrite(expected_root, 184, kBase.high_water);
    repair_crc(expected_root, 44);
    const auto decoded = take(paged::decode_root_set(expected_root, target));
    require(take(paged::encode_root_set(target, root)) == expected_root &&
                decoded.previous_root == kBase.root && decoded.previous_high_water == kBase.high_water &&
                decoded.previous_mode == kBase.mode,
            "alternating RootSet carries the exact preceding reference, extent and mode");
    error_is(paged::decode_root_set(expected_root, kTarget), ErrorCode::corruption,
             "RootSet mode must match its qualified anchor");
    malformed = expected_root;
    rewrite(malformed, 184, kBase.root.id - 1);
    repair_crc(malformed, 44);
    error_is(paged::decode_root_set(malformed, target), ErrorCode::corruption,
             "predecessor extent must contain its checked root");
    malformed = expected_root;
    malformed[192] = std::byte{2};
    repair_crc(malformed, 44);
    error_is(paged::decode_root_set(malformed, target), ErrorCode::corruption,
             "unknown predecessor mode rejects");
    malformed = expected_root;
    malformed[193] = std::byte{1};
    repair_crc(malformed, 44);
    error_is(paged::decode_root_set(malformed, target), ErrorCode::corruption,
             "predecessor padding must remain zero");
    error_is(paged::encode_root_set(target, kRoot), ErrorCode::invalid_argument,
             "alternating positive successor must name its predecessor");

    const paged::WalHeader migration{kBase, target, 4};
    auto expected_wal = take(paged::encode_wal_header({kBase, kTarget, 4}));
    expected_wal[109] = std::byte{1};
    repair_crc(expected_wal, 104);
    require(take(paged::encode_wal_header(migration)) == expected_wal &&
                take(paged::decode_wal_header(expected_wal)) == migration,
            "legacy-to-alternating migration binds both exact WAL modes");
    auto base = kBase;
    base.mode = paged::AnchorMode::alternating;
    expected_wal[108] = std::byte{1};
    repair_crc(expected_wal, 104);
    require(take(paged::encode_wal_header({base, target, 4})) == expected_wal &&
                take(paged::decode_wal_header(expected_wal)) == paged::WalHeader{base, target, 4},
            "subsequent alternating archives retain their exact base mode");
    auto compact_wire = expected_wal;
    constexpr std::uint64_t compact_bytes = 24'000;
    const paged::WalHeader compact{base, target, 4, compact_bytes};
    compact_wire[110] = std::byte{1};
    rewrite(compact_wire, 112, compact_bytes);
    repair_crc(compact_wire, 104);
    require(take(paged::encode_wal_header(compact)) == compact_wire &&
                take(paged::decode_wal_header(compact_wire)) == compact &&
                take(paged::wal_stored_extent(compact)) == compact_bytes + 160 &&
                take(paged::wal_extent(compact.frame_count)) == 4 * paged::kWalFrameBytes + 160,
            "compact archive distinguishes the exact stored extent from full logical quota");
    auto bad_compact = compact_wire;
    bad_compact[110] = std::byte{0};
    repair_crc(bad_compact, 104);
    error_is(paged::decode_wal_header(bad_compact), ErrorCode::corruption,
             "compact extent cannot be carried by the ordinary mode");
    auto retained_wire = compact_wire;
    retained_wire[111] = std::byte{1};
    repair_crc(retained_wire, 104);
    const paged::WalHeader retained{base, target, 4, compact_bytes, paged::WalPublication::retained};
    require(take(paged::encode_wal_header(retained)) == retained_wire &&
                take(paged::decode_wal_header(retained_wire)) == retained,
            "retained records bind their separate checked discriminator");
    for (std::size_t count = 0; count < retained_wire.size(); ++count) {
        require(paged::matches_retained_wal_prefix(std::span{retained_wire}.first(count), base),
                "every short canonical retained header prefix binds the exact base");
    }
    auto foreign_prefix = retained_wire;
    foreign_prefix[88] ^= std::byte{1};
    require(!paged::matches_retained_wal_prefix(std::span{foreign_prefix}.first(89), base),
            "short retained header cannot name another identity");
    foreign_prefix = retained_wire;
    foreign_prefix[72] ^= std::byte{1};
    require(!paged::matches_retained_wal_prefix(std::span{foreign_prefix}.first(73), base),
            "short retained header cannot name another target birth");
    auto invalid_compact_suffix = retained_wire;
    rewrite(invalid_compact_suffix, 112, static_cast<std::uint64_t>(4 * paged::kWalFrameBytes));
    require(!paged::matches_retained_wal_prefix(std::span{invalid_compact_suffix}.first(120), base),
            "short retained header must admit its fully reached compact geometry");
    bad_compact = compact_wire;
    bad_compact[111] = std::byte{5};
    repair_crc(bad_compact, 104);
    error_is(paged::decode_wal_header(bad_compact), ErrorCode::corruption,
             "unknown retained discriminator rejects");
    error_is(paged::encode_wal_header({kBase, kTarget, 4, 0, paged::WalPublication::retained}),
             ErrorCode::invalid_argument, "retained redo requires an alternating target");
    bad_compact = compact_wire;
    rewrite(bad_compact, 112, static_cast<std::uint64_t>(4 * paged::kWalFrameBytes));
    repair_crc(bad_compact, 104);
    error_is(paged::decode_wal_header(bad_compact), ErrorCode::corruption,
             "compact extent must satisfy the admitted saving");
    error_is(paged::encode_wal_header({kBase, kTarget, 4, compact_bytes}), ErrorCode::invalid_argument,
             "compact framing requires an alternating target");
    auto fresh_target = target;
    fresh_target.root.id = fresh_target.high_water;
    const auto fresh_count = fresh_target.high_water - base.high_water;
    const paged::WalHeader intent{base, fresh_target, fresh_count, 0, paged::WalPublication::tail_intent};
    auto intent_wire = expected_wal;
    rewrite(intent_wire, 64, fresh_target.root.id);
    rewrite(intent_wire, 80, fresh_count);
    intent_wire[111] = std::byte{2};
    repair_crc(intent_wire, 104);
    require(take(paged::encode_wal_header(intent)) == intent_wire &&
                take(paged::decode_wal_header(intent_wire)) == intent &&
                take(paged::wal_stored_extent(intent)) == paged::kTailIntentSealedBytes,
            "tail intent header admits only its complete fresh extent");
    error_is(paged::encode_wal_header({base, target, fresh_count, 0, paged::WalPublication::tail_intent}),
             ErrorCode::invalid_argument, "tail intent cannot reuse an old root destination");
    error_is(paged::encode_wal_header(
                 {base, fresh_target, fresh_count + 1, 0, paged::WalPublication::tail_intent}),
             ErrorCode::invalid_argument, "tail intent cannot carry old-address frames");
    error_is(paged::encode_wal_header(
                 {base, fresh_target, fresh_count, compact_bytes, paged::WalPublication::tail_intent}),
             ErrorCode::invalid_argument, "tail intent cannot select compact framing");
    const paged::WalHeader cow{base, fresh_target, fresh_count, 0, paged::WalPublication::cow_intent};
    auto cow_wire = intent_wire;
    cow_wire[111] = std::byte{3};
    repair_crc(cow_wire, 104);
    require(take(paged::encode_wal_header(cow)) == cow_wire &&
                take(paged::decode_wal_header(cow_wire)) == cow &&
                take(paged::wal_stored_extent(cow)) == paged::kWalHeaderBytes + paged::kWalFooterBytes,
            "COW intent has its own discriminator and exact metadata-only extent");
    error_is(paged::encode_wal_header({base, target, fresh_count, 0, paged::WalPublication::cow_intent}),
             ErrorCode::invalid_argument, "COW intent cannot overwrite an old address");
    error_is(
        paged::encode_wal_header({base, fresh_target, fresh_count + 1, 0, paged::WalPublication::cow_intent}),
        ErrorCode::invalid_argument, "COW intent requires complete fresh coverage");
    error_is(paged::encode_wal_header(
                 {base, fresh_target, fresh_count, compact_bytes, paged::WalPublication::cow_intent}),
             ErrorCode::invalid_argument, "COW metadata cannot select compact frames");
    auto deferred_wire = intent_wire;
    deferred_wire[111] = std::byte{4};
    repair_crc(deferred_wire, 104);
    const paged::WalHeader deferred{base, fresh_target, fresh_count, 0, paged::WalPublication::deferred_home};
    require(take(paged::encode_wal_header(deferred)) == deferred_wire &&
                take(paged::decode_wal_header(deferred_wire)) == deferred &&
                take(paged::wal_stored_extent(deferred)) == take(paged::wal_extent(fresh_count)),
            "deferred home records preserve the complete logical redo and bind their own mode");
    for (std::size_t count = 0; count < deferred_wire.size(); ++count) {
        require(paged::matches_retained_wal_prefix(std::span{deferred_wire}.first(count), base,
                                                   paged::WalPublication::deferred_home),
                "short deferred prefixes bind their own original mode");
    }
    require(!paged::matches_retained_wal_prefix(std::span{deferred_wire}.first(112), base),
            "a deferred suffix cannot extend an installed-redo chain");
    for (const auto offset : {64U, 72U, 80U}) {
        auto wrong = deferred_wire;
        wrong[offset] ^= std::byte{1};
        require(!paged::matches_retained_wal_prefix(std::span{wrong}.first(offset + 1), base,
                                                    paged::WalPublication::deferred_home),
                "short deferred header cannot contradict derived fresh coordinates");
    }
    auto invalid_tail = deferred_wire;
    rewrite(invalid_tail, 40, base.high_water);
    require(!paged::matches_retained_wal_prefix(std::span{invalid_tail}.first(48), base,
                                                paged::WalPublication::deferred_home) &&
                !paged::matches_retained_wal_prefix(std::span{deferred_wire}.first(48), base,
                                                    paged::WalPublication::deferred_home, fresh_count - 1),
            "short deferred header cannot name an empty tail or exceed remaining logical quota");
    error_is(paged::encode_wal_header({base, target, fresh_count, 0, paged::WalPublication::deferred_home}),
             ErrorCode::invalid_argument, "deferred home cannot reuse an old address");
    error_is(paged::encode_wal_header(
                 {base, fresh_target, fresh_count + 1, 0, paged::WalPublication::deferred_home}),
             ErrorCode::invalid_argument, "deferred home requires exact fresh coverage");
    auto one_target = target;
    one_target.high_water = base.high_water;
    one_target.root.id = base.root.id;
    require(paged::encode_wal_header({base, one_target, 1}).has_value(), "ordinary one-frame redo is valid");
    error_is(paged::encode_wal_header({base, one_target, 1, paged::kCompactWalFrameHeaderBytes}),
             ErrorCode::invalid_argument, "one-frame redo cannot select the compact mode");
    auto large_target = target;
    large_target.high_water = std::max<std::uint64_t>(target.high_water, 33);
    require(paged::encode_wal_header({base, large_target, 33}).has_value(),
            "ordinary 33-frame redo is valid");
    error_is(paged::encode_wal_header({base, large_target, 33, 33 * paged::kCompactWalFrameHeaderBytes}),
             ErrorCode::invalid_argument, "compact redo cannot exceed its bounded offset table");
    std::array<std::byte, paged::kPageHeaderBytes> page_header{};
    require(paged::compact_wal_frame_extent(page_header) == paged::kCompactWalFrameHeaderBytes,
            "zero payload has the exact compact prefix extent");
    rewrite(page_header, 40, static_cast<std::uint32_t>(paged::kPagePayloadBytes));
    require(paged::compact_wal_frame_extent(page_header) == paged::kWalFrameBytes,
            "full payload retains the complete frame extent");
    rewrite(page_header, 40, static_cast<std::uint32_t>(paged::kPagePayloadBytes + 1));
    require(!paged::compact_wal_frame_extent(page_header),
            "out-of-page payload length rejects before reading");
    expected_wal[109] = std::byte{0};
    repair_crc(expected_wal, 104);
    error_is(paged::decode_wal_header(expected_wal), ErrorCode::corruption,
             "alternating authority cannot downgrade to mirrored mode");
}

/// Checks the optional trailing predecessor separately from the original RootSet body.
void previous_root_images() {
    auto root = kRoot;
    root.previous_root = kBase.root;
    const auto bytes = take(paged::encode_root_set(kTarget, root));
    require(take(paged::decode_page(bytes)).payload_size == 120 &&
                take(core::read_le<std::uint64_t>(bytes, 168)) == kBase.root.id &&
                take(core::read_le<std::uint64_t>(bytes, 176)) == kBase.root.birth &&
                take(paged::decode_root_set(bytes, kTarget)).previous_root == kBase.root,
            "RootSet predecessor follows the last credit with checked little-endian coordinates");
    const std::array invalid{paged::PageRef{0, 8},
                             paged::PageRef{kBase.root.id, 7},
                             paged::PageRef{kTarget.high_water + 1, 8},
                             paged::PageRef{kTarget.root.id, 8},
                             paged::PageRef{kRoot.catalog.id, 8},
                             paged::PageRef{kRoot.credits[0], 8}};
    for (const auto ref : invalid) {
        root.previous_root = ref;
        error_is(paged::encode_root_set(kTarget, root), ErrorCode::invalid_argument,
                 "predecessor must be distinct, within high water and born in the preceding generation");
    }
    auto changed = bytes;
    rewrite(changed, 168, std::uint64_t{0});
    rewrite(changed, 176, std::uint64_t{0});
    repair_crc(changed, 44);
    error_is(paged::decode_root_set(changed, kTarget), ErrorCode::corruption,
             "an absent predecessor uses the original body length");
}

/// Compares empty, partial and full assembly with independently filled wire bytes.
void page_payload_extents() {
    std::array<std::byte, paged::kPagePayloadBytes> source;
    source.fill(std::byte{0xa5});
    source.front() = std::byte{0x61};
    source.back() = std::byte{0x42};
    constexpr std::array sizes{std::size_t{0}, std::size_t{1}, paged::kPagePayloadBytes - 1,
                               paged::kPagePayloadBytes};
    for (const auto size : sizes) {
        const auto kind = size == 0 ? paged::PageKind::reserve : paged::PageKind::row;
        paged::PageImage expected{};
        constexpr std::string_view magic = "GSP3";
        std::ranges::copy(std::as_bytes(std::span(magic)), expected.begin());
        rewrite(expected, 4, std::to_underlying(kind));
        rewrite(expected, 8, kTarget.root.id);
        rewrite(expected, 16, kTarget.root.birth);
        rewrite(expected, 24, kIdentity.low);
        rewrite(expected, 32, kIdentity.high);
        rewrite(expected, 40, static_cast<std::uint32_t>(size));
        const auto payload = std::span(source).first(size);
        std::ranges::copy(payload, expected.begin() + 64);
        repair_crc(expected, 44);

        const auto page = take(paged::encode_page(kind, kTarget.root, kIdentity, payload));
        require(page == expected, "page checksum, reserved fields and tail retain exact wire bytes");
        require(take(paged::decode_page(page)).payload_size == size, "exact payload extent decodes");

        const auto frame = take(paged::encode_wal_frame(page, kTarget));
        const auto ordinary_prefix = paged::encode_prepared_wal_prefix(page, kTarget.root);
        const auto checked_prefix = paged::encode_checked_wal_prefix(page, kTarget.root);
        require(ordinary_prefix == checked_prefix &&
                    std::ranges::equal(checked_prefix, std::span{frame}.first<paged::kWalFramePrefixBytes>()),
                "a verified resident page produces the exact complete-byte WAL prefix");
        std::array<std::byte, paged::kWalFrameBytes + 1> displaced;
        const auto unaligned = std::span{displaced}.last<paged::kWalFrameBytes>();
        std::ranges::copy(frame, unaligned.begin());
        require(take(paged::decode_wal_frame(unaligned, kTarget)) == take(paged::decode_page(page)),
                "WAL page verification matches the standalone checksum for every payload extent");

        // The frame CRC is checked first, even when the embedded page is malformed.
        constexpr std::array<std::size_t, 9> offsets{0, 4, 6, 40, 44, 48, 64, 128, paged::kPageBytes - 1};
        for (const auto offset : offsets) {
            auto changed = frame;
            changed[paged::kWalFramePrefixBytes + offset] ^= std::byte{1};
            const auto frame_error = paged::decode_wal_frame(changed, kTarget);
            require(!frame_error &&
                        frame_error.error().message == "invalid paged WAL frame prefix or checksum",
                    "the frame diagnostic precedes the malformed embedded page");

            repair_crc(changed, 16);
            const auto ordinary = paged::decode_page(std::span{changed}.last<paged::kPageBytes>());
            const auto embedded = paged::decode_wal_frame(changed, kTarget);
            require(!ordinary && !embedded && ordinary.error().code == embedded.error().code &&
                        ordinary.error().message == embedded.error().message,
                    "an independently resealed frame preserves the exact embedded page diagnostic");
        }
    }
}

/// Checks WAL header validates its complete independent golden vector.
void wal_images() {
    constexpr paged::WalHeader descriptor{kBase, kTarget, 4};
    const auto header = take(paged::encode_wal_header(descriptor));
    require_magic(header, "GLIFW003");
    require(take(paged::decode_wal_header(header)) == descriptor &&
                take(core::read_le<std::uint32_t>(header, 104)) == 0x348500eaU,
            "WAL header validates its complete independent golden vector");
    const auto root = take(paged::encode_root_set(kTarget, kRoot));
    const auto frame = take(paged::encode_wal_frame(root, kTarget));
    require(take(core::read_le<std::uint64_t>(frame, 0)) == 0x102 &&
                take(core::read_le<std::uint64_t>(frame, 8)) == 9 &&
                take(core::read_le<std::uint32_t>(frame, 16)) == 0x224a99ecU &&
                take(paged::decode_wal_frame(frame, kTarget)) == take(paged::decode_page(root)),
            "frame ID, birth and CRC bind a full page image to the target");
    const auto stored = take(core::read_le<std::uint32_t>(root, 44));
    for (unsigned bit = 0; bit < 32; ++bit) {
        auto wrong_checksum = frame;
        rewrite(wrong_checksum, paged::kWalFramePrefixBytes + 44, stored ^ (std::uint32_t{1} << bit));
        repair_crc(wrong_checksum, 16);
        const auto ordinary = paged::decode_page(std::span{wrong_checksum}.last<paged::kPageBytes>());
        const auto embedded = paged::decode_wal_frame(wrong_checksum, kTarget);
        require(!ordinary && !embedded && ordinary.error().code == embedded.error().code &&
                    ordinary.error().message == embedded.error().message,
                "all individual embedded checksum bit errors reject despite a valid frame CRC");
    }
    core::Crc32c ordered;
    ordered.update(header);
    ordered.update(frame);
    for (const std::uint64_t id : {0x201U, 0x202U, 0x203U}) {
        const auto reserve = take(paged::encode_page(paged::PageKind::reserve, {id, 9}, kIdentity, {}));
        ordered.update(take(paged::encode_wal_frame(reserve, kTarget)));
    }
    const paged::WalFooter footer{9, 4, ordered.checksum()};
    const auto footer_bytes = take(paged::encode_wal_footer(footer));
    require_magic(footer_bytes, "GLIFEND3");
    require(ordered.checksum() == 0x87ddc451U && take(paged::decode_wal_footer(footer_bytes)) == footer &&
                take(core::read_le<std::uint32_t>(footer_bytes, 28)) == 0xc549f2a8U,
            "footer and ordered checksum match an independent header plus four frames golden vector");
    auto changed_header = header;
    rewrite(changed_header, 80, std::uint64_t{2});
    repair_crc(changed_header, 104);
    error_is(paged::decode_wal_header(changed_header), ErrorCode::corruption,
             "frame count cannot cover fewer than all new page IDs");
    auto changed_frame = frame;
    rewrite(changed_frame, 0, std::uint64_t{0x103});
    repair_crc(changed_frame, 16);
    error_is(paged::decode_wal_frame(changed_frame, kTarget), ErrorCode::corruption,
             "checksummed frame prefix still has to match the page");
    error_is(paged::decode_wal_frame(frame, kBase), ErrorCode::corruption,
             "a wrong generation cannot apply the frame");
    error_is(paged::decode_wal_frame(std::span{frame}.first(frame.size() - 1), kTarget),
             ErrorCode::corruption, "a torn frame rejects");
    auto changed_footer = footer_bytes;
    changed_footer[24] ^= std::byte{1};
    error_is(paged::decode_wal_footer(changed_footer), ErrorCode::corruption,
             "footer CRC covers the ordered CRC field");
}

} // namespace

/// Runs byte-for-byte paged envelopes and WAL frame validation.
int main() {
    try {
        address_bounds();
        anchor_images();
        page_and_root_images();
        alternating_anchor_images();
        previous_root_images();
        page_payload_extents();
        wal_images();
        std::cout << "paged wire address, page, anchor, RootSet and WAL codec checks passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
