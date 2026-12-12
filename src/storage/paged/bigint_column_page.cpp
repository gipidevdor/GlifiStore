// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/bigint_column_page.hpp"

#include "storage/paged/schema.hpp"
#include "storage/paged/wire_fields.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace glifistore::storage::paged {
namespace {

using wire_fields::get;
using wire_fields::put;

constexpr std::size_t kTableOffset = 0;
constexpr std::size_t kSchemaOffset = 8;
constexpr std::size_t kSegmentOffset = 16;
constexpr std::size_t kFirstOrdinalOffset = 24;
constexpr std::size_t kColumnOffset = 32;
constexpr std::size_t kCountOffset = 36;
constexpr std::size_t kCodecOffset = 38;
constexpr std::size_t kHeaderBytes = 40;
constexpr std::uint16_t kBigintCodec = 1;

static_assert(kHeaderBytes + detail::kBigintColumnBlockBytes <= kPagePayloadBytes);

/// Bound the extent before encoding or decoding an immutable frame.
[[nodiscard]] bool valid_binding(const BigintColumnPageBinding& binding) noexcept {
    return binding.table != 0 && binding.schema_version != 0 && binding.segment != 0 &&
           binding.column < kMaxSchemaColumns && binding.rows != 0 &&
           binding.rows <= detail::kBigintColumnBlockRows &&
           binding.first_ordinal % detail::kBigintColumnBlockRows == 0 &&
           binding.first_ordinal <= std::numeric_limits<std::uint64_t>::max() - (binding.rows - 1U);
}

/// Compare all coordinates before consulting the nested codec.
[[nodiscard]] bool matches_binding(std::span<const std::byte> body,
                                   const BigintColumnPageBinding& binding) noexcept {
    return get<std::uint64_t>(body, kTableOffset) == binding.table &&
           get<std::uint64_t>(body, kSchemaOffset) == binding.schema_version &&
           get<std::uint64_t>(body, kSegmentOffset) == binding.segment &&
           get<std::uint64_t>(body, kFirstOrdinalOffset) == binding.first_ordinal &&
           get<std::uint32_t>(body, kColumnOffset) == binding.column &&
           get<std::uint16_t>(body, kCountOffset) == binding.rows &&
           get<std::uint16_t>(body, kCodecOffset) == kBigintCodec;
}

} // namespace

Result<PageImage> encode_bigint_column_page(PageRef ref, Identity identity,
                                            const BigintColumnPageBinding& binding,
                                            ColumnVector<const std::int64_t> input) {
    if (!wire_fields::valid_table_owner(ref, identity, binding.table) || !valid_binding(binding) ||
        input.values.size() != binding.rows) {
        return page_error(ErrorCode::invalid_argument, "invalid paged BIGINT column binding");
    }
    auto block = detail::encode_bigint_column_block(input, binding.nullable);
    if (!block) {
        return std::unexpected(std::move(block.error()));
    }
    std::array<std::byte, kHeaderBytes + detail::kBigintColumnBlockBytes> payload;
    const auto body = std::span{payload}.first(kHeaderBytes + block->size());
    put(body, kTableOffset, binding.table);
    put(body, kSchemaOffset, binding.schema_version);
    put(body, kSegmentOffset, binding.segment);
    put(body, kFirstOrdinalOffset, binding.first_ordinal);
    put(body, kColumnOffset, binding.column);
    put(body, kCountOffset, binding.rows);
    put(body, kCodecOffset, kBigintCodec);
    std::ranges::copy(*block, body.subspan(kHeaderBytes).begin());
    return encode_page(PageKind::column_block, ref, identity, body);
}

Result<detail::BigintColumnBlockView> open_bigint_column_page(std::span<const std::byte> page,
                                                              const Anchor& anchor, PageRef ref,
                                                              const BigintColumnPageBinding& binding) {
    if (!valid_anchor(anchor) || !valid_content_ref(anchor, ref) || !valid_binding(binding)) {
        return page_error(ErrorCode::invalid_argument, "invalid paged BIGINT column binding");
    }
    const auto header = decode_page(page);
    if (!header) {
        return std::unexpected(header.error());
    }
    if (header->identity != anchor.identity || header->ref != ref || header->kind != PageKind::column_block ||
        header->payload_size <= kHeaderBytes) {
        return page_error(ErrorCode::corruption, "paged BIGINT column envelope differs");
    }
    const auto body = page.subspan(kPageHeaderBytes, header->payload_size);
    if (!matches_binding(body, binding)) {
        return page_error(ErrorCode::corruption, "paged BIGINT column owner differs");
    }
    auto block = detail::BigintColumnBlockView::open(body.subspan(kHeaderBytes));
    if (!block) {
        return std::unexpected(std::move(block.error()));
    }
    if (block->size() != binding.rows || (!binding.nullable && block->has_nulls())) {
        return page_error(ErrorCode::corruption, "paged BIGINT column block shape differs");
    }
    return block;
}

} // namespace glifistore::storage::paged
