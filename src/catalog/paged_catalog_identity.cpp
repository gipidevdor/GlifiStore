// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_identity.hpp"

#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <array>
#include <limits>

namespace glifistore::detail {
namespace {

namespace paged = storage::paged;

constexpr std::array kMagic{std::byte{'G'}, std::byte{'V'}, std::byte{'I'}, std::byte{'3'}};
constexpr std::size_t kBodyBytes = 32;

/// Loads a fixed-width little-endian catalog field at its bound offset.
template <core::UnsignedInteger T> T get(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return core::read_le<T>(bytes.subspan(offset).first<sizeof(T)>());
}

/// Writes a fixed-width little-endian catalog field at its bound offset.
template <core::UnsignedInteger T>
void put(std::span<std::byte> bytes, std::size_t offset, T value) noexcept {
    core::write_le(bytes.subspan(offset).first<sizeof(T)>(), value);
}

/// Checks the page number and birth against the snapshot bounds.
bool addressable(paged::PageRef ref, std::uint64_t high_water, std::uint64_t generation) noexcept {
    return ref.id > 0 && ref.id <= high_water && ref.birth > 0 && ref.birth <= generation;
}

/// Requires a positive table identity high-water mark for a nonempty name tree.
bool valid_root_shape(const PagedCatalogIdentityRoot& root) noexcept {
    return root.names.is_null() ||
           (root.table_id_high_water > 0 && addressable(root.names, paged::kMaxPageId, root.names.birth));
}

/// Validates the name root without permitting an alias of the storage or catalog root.
bool valid_root(const PagedCatalogIdentityRoot& root, paged::PageRef ref, std::uint64_t high_water,
                std::uint64_t storage_root) noexcept {
    return valid_root_shape(root) &&
           (root.names.is_null() || (root.names.id != ref.id && root.names.id != storage_root &&
                                     addressable(root.names, high_water, ref.birth)));
}

} // namespace

/// Writes the canonical identity fields inside a checked catalog page envelope.
[[nodiscard]] Result<paged::PageImage> encode_catalog_identity_root(paged::PageRef ref,
                                                                    paged::Identity identity,
                                                                    const PagedCatalogIdentityRoot& root) {
    if (!addressable(ref, paged::kMaxPageId, ref.birth) || identity == paged::Identity{} ||
        !valid_root(root, ref, paged::kMaxPageId, 0)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged catalog identity root"});
    }
    std::array<std::byte, kBodyBytes> body{};
    std::ranges::copy(kMagic, body.begin());
    put(body, 4, std::uint16_t{1});
    put(body, 8, root.table_id_high_water);
    put(body, 16, root.names.id);
    put(body, 24, root.names.birth);
    return paged::encode_page(paged::PageKind::catalog, ref, identity, body);
}

/// Checks that the page has room for and contains the identity marker.
[[nodiscard]] bool is_catalog_identity_root(std::span<const std::byte> page) noexcept {
    return page.size() >= paged::kPageHeaderBytes + kMagic.size() &&
           std::ranges::equal(page.subspan(paged::kPageHeaderBytes, kMagic.size()), kMagic);
}

/// Checks the anchor, page envelope and canonical identity fields before decoding.
[[nodiscard]] Result<PagedCatalogIdentityRoot> decode_catalog_identity_root(std::span<const std::byte> page,
                                                                            paged::PageRef ref,
                                                                            const paged::Anchor& anchor) {
    if (anchor.identity == paged::Identity{} || anchor.high_water > paged::kMaxPageId ||
        !addressable(anchor.root, anchor.high_water, anchor.generation) ||
        anchor.root.birth != anchor.generation || !addressable(ref, anchor.high_water, anchor.generation) ||
        ref.id == anchor.root.id) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid expected paged catalog identity root"});
    }
    const auto header = paged::decode_page(page);
    if (!header) {
        return std::unexpected(header.error());
    }
    if (header->identity != anchor.identity || header->ref != ref ||
        header->kind != paged::PageKind::catalog || header->payload_size != kBodyBytes ||
        !is_catalog_identity_root(page)) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged catalog identity envelope does not match"});
    }
    const auto body = page.subspan(paged::kPageHeaderBytes, kBodyBytes);
    const PagedCatalogIdentityRoot root{get<std::uint64_t>(body, 8),
                                        {get<std::uint64_t>(body, 16), get<std::uint64_t>(body, 24)}};
    if (get<std::uint16_t>(body, 4) != 1 || get<std::uint16_t>(body, 6) != 0 ||
        !valid_root(root, ref, anchor.high_water, anchor.root.id)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog identity body"});
    }
    return root;
}

/// Reserves consecutive table identifiers without overflowing their counter.
[[nodiscard]] Result<TableIdRange> plan_table_ids(const PagedCatalogIdentityRoot& root, std::uint64_t count) {
    if (count == 0 || !valid_root_shape(root)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged TableId reservation"});
    }
    if (count > std::numeric_limits<std::uint64_t>::max() - root.table_id_high_water) {
        return std::unexpected(Error{ErrorCode::limit, "paged TableId counter exhausted"});
    }
    return TableIdRange{root.table_id_high_water + 1, root.table_id_high_water + count};
}

} // namespace glifistore::detail
