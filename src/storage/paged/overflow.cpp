// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/overflow.hpp"

#include "storage/paged/wire_fields.hpp"

#include <algorithm>
#include <array>
#include <type_traits>

namespace glifistore::storage::paged {
namespace {

constexpr std::size_t kBodyPrefixBytes = 40;
constexpr std::size_t kRefBytes = 16;
static_assert(kOverflowChunkBytes == kPagePayloadBytes - kBodyPrefixBytes);
static_assert(kMaxOverflowChunks == (kPagePayloadBytes - kBodyPrefixBytes) / kRefBytes);

using wire_fields::get;
using wire_fields::put;

/// Require a qualified page and nonempty value bound to a table and row.
bool valid_owner(PageRef ref, Identity identity, OverflowOwner owner) noexcept {
    return wire_fields::valid_table_owner(ref, identity, owner.table) && owner.row > 0 &&
           owner.logical_bytes > 0;
}

/// Round the admitted nonempty logical value up to whole chunks.
std::size_t chunk_count(OverflowOwner owner) noexcept {
    // The caller has admitted an extent that fits this leaf profile.
    return static_cast<std::size_t>((owner.logical_bytes - 1) / kOverflowChunkBytes + 1);
}

/// Return the full chunk size or the exact final remainder for an admitted ordinal.
std::size_t chunk_size(OverflowOwner owner, std::uint32_t ordinal) noexcept {
    if (ordinal >= chunk_count(owner)) {
        return 0;
    }
    const auto remaining = owner.logical_bytes - static_cast<std::uint64_t>(ordinal) * kOverflowChunkBytes;
    return static_cast<std::size_t>(std::min<std::uint64_t>(kOverflowChunkBytes, remaining));
}

/// Read the qualified chunk reference at its fixed directory position.
PageRef get_ref(std::span<const std::byte> body, std::size_t ordinal) noexcept {
    const auto offset = kBodyPrefixBytes + ordinal * kRefBytes;
    return wire_fields::get_ref(body, offset);
}

/// Reject out-of-epoch references and sort their IDs to detect aliases.
template <typename Accessor>
    requires std::is_nothrow_invocable_r_v<PageRef, Accessor&, std::size_t>
bool checked_references(PageRef index, std::size_t count, Accessor&& reference) noexcept {
    std::array<std::uint64_t, kMaxOverflowChunks> ids;
    const auto used = std::span(ids).first(count);
    bool increasing = true;
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        const auto ref = reference(ordinal);
        if (ref.id == 0 || ref.id > kMaxPageId || ref.id == index.id || ref.birth == 0 ||
            ref.birth > index.birth) {
            return false;
        }
        increasing = increasing && (ordinal == 0 || used[ordinal - 1] < ref.id);
        used[ordinal] = ref.id;
    }
    if (increasing) {
        return true;
    }
    std::ranges::sort(used);
    return std::ranges::adjacent_find(used) == used.end();
}

/// Write the common version, ordinal or count, and complete owner tuple.
void put_prefix(std::span<std::byte> body, OverflowOwner owner, std::uint32_t count_or_ordinal) noexcept {
    put(body, 0, std::uint16_t{1});
    put(body, 4, count_or_ordinal);
    put(body, 8, owner.table);
    put(body, 16, owner.row);
    put(body, 24, owner.column);
    put(body, 32, owner.logical_bytes);
}

/// Check the page envelope and bound the payload to the expected value coordinates.
[[nodiscard]] Result<std::span<const std::byte>> checked_body(std::span<const std::byte> page, PageRef ref,
                                                              Identity identity, PageKind kind) {
    const auto header = decode_page(page);
    if (!header) {
        return std::unexpected(header.error());
    }
    if (header->ref != ref || header->identity != identity || header->kind != kind ||
        header->payload_size < kBodyPrefixBytes) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged overflow page does not match expected envelope"});
    }
    return page.subspan(kPageHeaderBytes, header->payload_size);
}

/// Bind the complete body before reading its ordinal directory or value bytes.
[[nodiscard]] Result<void> check_body_owner(std::span<const std::byte> body, OverflowOwner owner) {
    if (body.size() < kBodyPrefixBytes) {
        return page_error(ErrorCode::corruption, "paged overflow page does not match expected envelope");
    }
    const OverflowOwner found{get<std::uint64_t>(body, 8), get<std::uint64_t>(body, 16),
                              get<std::uint32_t>(body, 24), get<std::uint64_t>(body, 32)};
    if (get<std::uint16_t>(body, 0) != 1 || get<std::uint16_t>(body, 2) != 0 ||
        get<std::uint32_t>(body, 28) != 0 || found != owner) {
        return std::unexpected(Error{ErrorCode::corruption, "paged overflow owner or prefix does not match"});
    }
    return {};
}

} // namespace

/// Encode the complete checked chunk directory for the given logical value.
[[nodiscard]] Result<PageImage> encode_overflow_index(PageRef ref, Identity identity, OverflowOwner owner,
                                                      std::span<const PageRef> chunks) {
    if (!valid_owner(ref, identity, owner)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged overflow index descriptor"});
    }
    if (owner.logical_bytes > kMaxOverflowBytes || chunks.size() > kMaxOverflowChunks) {
        return std::unexpected(Error{ErrorCode::limit, "paged overflow value exceeds leaf capacity"});
    }
    if (chunks.size() != chunk_count(owner) ||
        !checked_references(ref, chunks.size(), [&](std::size_t index) noexcept { return chunks[index]; })) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged overflow chunk references"});
    }

    std::array<std::byte, kPagePayloadBytes> buffer{};
    const auto body = std::span(buffer);
    put_prefix(body, owner, static_cast<std::uint32_t>(chunks.size()));
    auto offset = kBodyPrefixBytes;
    for (const auto chunk : chunks) {
        put(body, offset, chunk.id);
        put(body, offset + 8, chunk.birth);
        offset += kRefBytes;
    }
    return encode_page(PageKind::overflow_index, ref, identity, body.first(offset));
}

/// Verify ordinal and exact chunk extent before encoding the owned fragment.
[[nodiscard]] Result<PageImage> encode_overflow_chunk(PageRef ref, Identity identity, OverflowOwner owner,
                                                      std::uint32_t ordinal,
                                                      std::span<const std::byte> bytes) {
    if (!valid_owner(ref, identity, owner)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged overflow chunk descriptor"});
    }
    if (owner.logical_bytes > kMaxOverflowBytes || bytes.size() > kOverflowChunkBytes) {
        return std::unexpected(Error{ErrorCode::limit, "paged overflow chunk exceeds its extent"});
    }
    const auto required = chunk_size(owner, ordinal);
    if (required == 0 || bytes.size() != required) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged overflow chunk length or ordinal"});
    }

    std::array<std::byte, kPagePayloadBytes> buffer{};
    const auto body = std::span(buffer);
    put_prefix(body, owner, ordinal);
    std::ranges::copy(bytes, body.subspan(kBodyPrefixBytes).begin());
    return encode_page(PageKind::overflow_chunk, ref, identity, body.first(kBodyPrefixBytes + bytes.size()));
}

/// Check owner, count, geometry and unique child references before exposing an index.
[[nodiscard]] Result<OverflowIndexView> OverflowIndexView::open(std::span<const std::byte> page, PageRef ref,
                                                                Identity identity, OverflowOwner owner) {
    if (!valid_owner(ref, identity, owner) || owner.logical_bytes > kMaxOverflowBytes) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid expected paged overflow index owner"});
    }
    const auto body = checked_body(page, ref, identity, PageKind::overflow_index);
    if (!body) {
        return std::unexpected(body.error());
    }
    return open_body(*body, ref, identity, owner);
}

Result<OverflowIndexView> OverflowIndexView::open_body(std::span<const std::byte> body, PageRef ref,
                                                       Identity identity, OverflowOwner owner) {
    if (!valid_owner(ref, identity, owner) || owner.logical_bytes > kMaxOverflowBytes) {
        return page_error(ErrorCode::invalid_argument, "invalid expected paged overflow index owner");
    }
    if (auto bound = check_body_owner(body, owner); !bound) {
        return std::unexpected(std::move(bound.error()));
    }
    const auto count = chunk_count(owner);
    if (get<std::uint32_t>(body, 4) != count || body.size() - kBodyPrefixBytes != count * kRefBytes ||
        !checked_references(ref, count, [&](std::size_t index) noexcept { return get_ref(body, index); })) {
        return std::unexpected(
            Error{ErrorCode::corruption, "invalid paged overflow index extent or references"});
    }
    return OverflowIndexView{body, owner, identity, count};
}

Result<OverflowIndexView> OverflowIndexView::contiguous(PageRef first, Identity identity,
                                                        OverflowOwner owner) {
    if (!valid_owner(first, identity, owner) || owner.logical_bytes > kMaxOverflowBytes) {
        return page_error(ErrorCode::invalid_argument, "invalid expected paged contiguous overflow owner");
    }
    const auto count = chunk_count(owner);
    if (count - 1 > kMaxPageId - first.id) {
        return page_error(ErrorCode::invalid_argument, "invalid paged contiguous overflow extent");
    }
    return OverflowIndexView{{}, owner, identity, count, first};
}

/// Return the qualified chunk location only for an admitted ordinal.
std::optional<PageRef> OverflowIndexView::chunk(std::size_t ordinal) const noexcept {
    if (ordinal >= count_) {
        return std::nullopt;
    }
    return first_.is_null() ? get_ref(body_, ordinal) : PageRef{first_.id + ordinal, first_.birth};
}

/// Verify page ownership and exact ordinal geometry before borrowing the fragment.
[[nodiscard]] Result<std::span<const std::byte>> decode_overflow_chunk(std::span<const std::byte> page,
                                                                       PageRef ref, Identity identity,
                                                                       OverflowOwner owner,
                                                                       std::uint32_t ordinal) {
    if (!valid_owner(ref, identity, owner) || owner.logical_bytes > kMaxOverflowBytes) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid expected paged overflow chunk owner"});
    }
    const auto required = chunk_size(owner, ordinal);
    if (required == 0) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid expected paged overflow chunk ordinal"});
    }
    const auto body = checked_body(page, ref, identity, PageKind::overflow_chunk);
    if (!body) {
        return std::unexpected(body.error());
    }
    return OverflowIndexView::open_chunk_body(*body, ref, identity, owner, ordinal);
}

Result<std::span<const std::byte>> OverflowIndexView::open_chunk_body(std::span<const std::byte> body,
                                                                      PageRef ref, Identity identity,
                                                                      OverflowOwner owner,
                                                                      std::uint32_t ordinal) {
    if (!valid_owner(ref, identity, owner) || owner.logical_bytes > kMaxOverflowBytes) {
        return page_error(ErrorCode::invalid_argument, "invalid expected paged overflow chunk owner");
    }
    const auto required = chunk_size(owner, ordinal);
    if (required == 0) {
        return page_error(ErrorCode::invalid_argument, "invalid expected paged overflow chunk ordinal");
    }
    if (auto bound = check_body_owner(body, owner); !bound) {
        return std::unexpected(std::move(bound.error()));
    }
    if (get<std::uint32_t>(body, 4) != ordinal || body.size() - kBodyPrefixBytes != required) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged overflow chunk ordinal or extent does not match"});
    }
    return body.subspan(kBodyPrefixBytes);
}

} // namespace glifistore::storage::paged
