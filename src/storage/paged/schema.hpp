// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "storage/paged/wire.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <new>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace glifistore::storage::paged {

inline constexpr std::size_t kSchemaChunkBytes = kPagePayloadBytes - 56;
inline constexpr std::size_t kMaxSchemaColumns = 10000;
inline constexpr std::size_t kMaxSchemaNameBytes = 1024 * 1024;
inline constexpr std::uint64_t kMaxSchemaDefinitionBytes =
    8 + kMaxSchemaNameBytes + std::uint64_t{kMaxSchemaColumns} * (12 + kMaxSchemaNameBytes) +
    sizeof(std::uint16_t) * (1 + std::uint64_t{kMaxSchemaColumns});

struct SchemaOwner {
    std::uint64_t table_id;
    std::uint64_t schema_version;
    bool operator==(const SchemaOwner&) const = default;
};

struct SchemaDefinition {
    std::string table_name;
    std::vector<Column> columns;
    std::vector<std::size_t> primary_key_columns{};
};

struct SchemaChunkView {
    std::uint64_t total;
    std::uint64_t offset;
    PageRef next;
    std::span<const std::byte> bytes;
};

[[nodiscard]] Result<std::vector<std::byte>>
encode_schema_definition(std::string_view table, std::span<const Column> columns, std::size_t byte_budget,
                         std::span<const std::size_t> primary_key_columns = {});
[[nodiscard]] Result<PageImage> encode_schema_chunk(PageRef ref, Identity identity, SchemaOwner owner,
                                                    std::uint64_t total, std::uint64_t offset, PageRef next,
                                                    std::span<const std::byte> bytes);

/// A checked view borrowing the caller's immutable image.
[[nodiscard]] Result<SchemaChunkView> decode_schema_chunk(std::span<const std::byte> page, PageRef ref,
                                                          Identity identity, SchemaOwner owner);

namespace schema_detail {

using ByteReader = Result<void>(void*, std::span<std::byte>);

/// Internal synchronous decode entry point. The callback and any mutable state remain borrowed.
[[nodiscard]] Result<SchemaDefinition> decode_definition(std::uint64_t total, void* context,
                                                         ByteReader* read_bytes);

} // namespace schema_detail

/// The callback retains an admitted immutable snapshot and fills one complete scratch page.
template <typename Reader>
    requires requires(Reader& reader, PageRef ref, PageKind kind, std::span<std::byte> output) {
        { reader(ref, kind, output) } -> std::same_as<Result<void>>;
    }
[[nodiscard]] Result<SchemaDefinition> read_schema(PageRef root, Identity identity, SchemaOwner owner,
                                                   std::size_t byte_budget, Reader&& read_page) try {
    if (root.id == 0 || root.id > kMaxPageId || root.birth == 0 || identity == Identity{} ||
        owner.table_id == 0 || owner.schema_version == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged schema root binding"});
    }
    PageImage scratch;
    if (auto read = read_page(root, PageKind::catalog, scratch); !read) {
        return std::unexpected(std::move(read.error()));
    }
    auto head = decode_schema_chunk(scratch, root, identity, owner);
    if (!head) {
        return std::unexpected(std::move(head.error()));
    }
    if (head->offset != 0) {
        return std::unexpected(Error{ErrorCode::corruption, "paged schema head has a nonzero offset"});
    }
    const auto total = head->total;
    if (total > byte_budget) {
        return std::unexpected(Error{ErrorCode::limit, "paged schema exceeds its read byte budget"});
    }

    auto current = *head;
    std::uint64_t consumed = 0;
    auto pull = [&](std::span<std::byte> destination) -> Result<void> {
        while (!destination.empty()) {
            if (current.bytes.empty()) {
                const auto next = current.next;
                if (next.is_null()) {
                    return std::unexpected(Error{ErrorCode::corruption, "truncated paged schema stream"});
                }
                if (auto read = read_page(next, PageKind::catalog, scratch); !read) {
                    return std::unexpected(std::move(read.error()));
                }
                auto decoded = decode_schema_chunk(scratch, next, identity, owner);
                if (!decoded) {
                    return std::unexpected(std::move(decoded.error()));
                }
                if (decoded->total != total || decoded->offset != consumed) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "paged schema successor does not match"});
                }
                current = *decoded;
            }
            const auto count = std::min(destination.size(), current.bytes.size());
            std::ranges::copy(current.bytes.first(count), destination.begin());
            destination = destination.subspan(count);
            current.bytes = current.bytes.subspan(count);
            consumed += count;
        }
        return {};
    };
    return schema_detail::decode_definition(total, &pull,
                                            [](void* context, std::span<std::byte> output) -> Result<void> {
                                                return (*static_cast<decltype(pull)*>(context))(output);
                                            });
} catch (const std::bad_alloc&) {

    return glifistore::detail::failure_with_optional_text(ErrorCode::limit, "cannot allocate paged schema");
}

} // namespace glifistore::storage::paged
