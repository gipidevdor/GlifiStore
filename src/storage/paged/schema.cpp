// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/schema.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/scalar_codec.hpp"

#include <array>
#include <optional>
#include <set>

namespace glifistore::storage::paged {
namespace {

constexpr std::array kMagic{std::byte{0x47}, std::byte{0x56}, std::byte{0x53}, std::byte{0x33}};
constexpr std::size_t kChunkPrefixBytes = 56;
constexpr std::size_t kDefinitionPrefixBytes = 8;
constexpr std::size_t kColumnPrefixBytes = 12;
constexpr std::size_t kMinDefinitionBytes = kDefinitionPrefixBytes + 1 + kColumnPrefixBytes + 1;
constexpr std::uint8_t kNullable = 1;
constexpr std::uint8_t kPrimaryKey = 2;
static_assert(kSchemaChunkBytes == kPagePayloadBytes - kChunkPrefixBytes);
static_assert(kMaxSchemaDefinitionBytes ==
              kDefinitionPrefixBytes + kMaxSchemaNameBytes +
                  std::uint64_t{kMaxSchemaColumns} * (kColumnPrefixBytes + kMaxSchemaNameBytes));

/// Decode a little-endian field within the admitted definition or chunk.
template <core::UnsignedInteger T> T get(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return core::read_le<T>(bytes.subspan(offset).first<sizeof(T)>());
}

/// Write the fixed-width field into a checked output span.
template <core::UnsignedInteger T>
void put(std::span<std::byte> bytes, std::size_t offset, T value) noexcept {
    core::write_le<T>(bytes.subspan(offset).first<sizeof(T)>(), value);
}

/// Map each admitted SQL type to a stable persisted type tag.
std::optional<std::uint8_t> type_tag(SqlType type) noexcept {
    switch (type) {
    case SqlType::bigint:
        return 1;
    case SqlType::real:
        return 2;
    case SqlType::text:
        return 3;
    case SqlType::boolean:
        return 4;
    case SqlType::date:
        return 5;
    case SqlType::timestamp:
        return 6;
    case SqlType::decimal:
        return 7;
    case SqlType::time:
        return 8;
    case SqlType::time_with_zone:
        return 9;
    case SqlType::timestamp_with_zone:
        return 10;
    case SqlType::year_month_interval:
        return 11;
    case SqlType::day_time_interval:
        return 12;
    }
    return std::nullopt;
}

/// Decode a supported wire tag before interpreting its attributes.
std::optional<SqlType> decode_type(std::uint8_t tag) noexcept {
    switch (tag) {
    case 1:
        return SqlType::bigint;
    case 2:
        return SqlType::real;
    case 3:
        return SqlType::text;
    case 4:
        return SqlType::boolean;
    case 5:
        return SqlType::date;
    case 6:
        return SqlType::timestamp;
    case 7:
        return SqlType::decimal;
    case 8:
        return SqlType::time;
    case 9:
        return SqlType::time_with_zone;
    case 10:
        return SqlType::timestamp_with_zone;
    case 11:
        return SqlType::year_month_interval;
    case 12:
        return SqlType::day_time_interval;
    default:
        return std::nullopt;
    }
}

/// Require qualified page, database and table schema identities.
bool valid_owner(PageRef page, Identity identity, SchemaOwner owner) noexcept {
    return page.id > 0 && page.id <= kMaxPageId && page.birth > 0 && identity != Identity{} &&
           owner.table_id > 0 && owner.schema_version > 0;
}

/// Check the chunk's exact length and continuation against its logical extent.
bool valid_extent(PageRef ref, std::uint64_t total, std::uint64_t offset, PageRef next,
                  std::size_t bytes) noexcept {
    if (total < kMinDefinitionBytes || total > kMaxSchemaDefinitionBytes || offset >= total ||
        offset % kSchemaChunkBytes != 0) {
        return false;
    }
    const auto remaining = total - offset;
    if (bytes != std::min<std::uint64_t>(remaining, kSchemaChunkBytes)) {
        return false;
    }
    if (bytes == remaining) {
        return next.is_null();
    }
    return next.id > 0 && next.id <= kMaxPageId && next.id != ref.id && next.birth > 0 &&
           next.birth <= ref.birth;
}

/// Validate modifiers and primary-key nullability before admitting a column.
bool valid_constraints(const Column& column, bool seen_primary_key) noexcept {
    return detail::valid_column_attribute(column) &&
           (!column.primary_key || (!column.nullable && !seen_primary_key));
}

class DefinitionInput {
  public:
    /// Borrow the exact-read callback to consume an admitted definition extent.
    DefinitionInput(std::uint64_t extent, void* context, schema_detail::ByteReader* reader) noexcept
        : remaining_(extent), context_(context), reader_(reader) {}

    /// Read one bounded fragment and advance the remaining definition count.
    [[nodiscard]] Result<void> read(std::span<std::byte> bytes) {
        if (bytes.size() > remaining_) {
            return std::unexpected(Error{ErrorCode::corruption, "truncated paged schema definition"});
        }
        if (auto result = reader_(context_, bytes); !result) {
            return std::unexpected(std::move(result.error()));
        }
        remaining_ -= bytes.size();
        return {};
    }

    /// Return the unread definition extent without making another read.
    [[nodiscard]] std::uint64_t remaining() const noexcept {
        return remaining_;
    }

  private:
    std::uint64_t remaining_;
    void* context_;
    schema_detail::ByteReader* reader_;
};

/// Admit the length and copy exactly one nonempty identifier.
[[nodiscard]] Result<std::string> read_name(DefinitionInput& input, std::uint32_t bytes) {
    if (bytes == 0 || bytes > kMaxSchemaNameBytes || bytes > input.remaining()) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged schema name length"});
    }
    std::string name(bytes, '\0');
    if (auto result = input.read(std::as_writable_bytes(std::span(name))); !result) {
        return std::unexpected(std::move(result.error()));
    }
    return name;
}

} // namespace

/// Validate column metadata and key constraints before writing the owning schema bytes.
[[nodiscard]] Result<std::vector<std::byte>> encode_schema_definition(std::string_view table,
                                                                      std::span<const Column> columns,
                                                                      std::size_t byte_budget) try {
    if (table.empty() || columns.empty()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "empty paged schema name or columns"});
    }
    if (table.size() > kMaxSchemaNameBytes || columns.size() > kMaxSchemaColumns ||
        kDefinitionPrefixBytes + table.size() > byte_budget) {
        return std::unexpected(Error{ErrorCode::limit, "paged schema definition exceeds its bound"});
    }

    std::set<std::string_view> names;
    auto extent = std::uint64_t{kDefinitionPrefixBytes} + table.size();
    bool seen_primary_key = false;
    for (const auto& column : columns) {
        if (column.name.size() > kMaxSchemaNameBytes) {
            return std::unexpected(Error{ErrorCode::limit, "paged schema column name exceeds its bound"});
        }
        if (column.name.empty() || !valid_constraints(column, seen_primary_key) ||
            !names.insert(column.name).second) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged column definition"});
        }
        seen_primary_key |= column.primary_key;
        extent += kColumnPrefixBytes + column.name.size();
        if (extent > byte_budget) {
            return std::unexpected(Error{ErrorCode::limit, "paged schema exceeds its write byte budget"});
        }
    }

    // The column and name bounds give the sum a fixed upper bound below uint64_t.
    std::vector<std::byte> result(static_cast<std::size_t>(extent));
    const auto output = std::span(result);
    put(output, 0, static_cast<std::uint32_t>(table.size()));
    put(output, 4, static_cast<std::uint32_t>(columns.size()));
    std::ranges::copy(std::as_bytes(std::span(table)), output.subspan(kDefinitionPrefixBytes).begin());
    auto offset = kDefinitionPrefixBytes + table.size();
    for (const auto& column : columns) {
        const auto flags = static_cast<std::uint8_t>((column.nullable ? kNullable : 0U) |
                                                     (column.primary_key ? kPrimaryKey : 0U));
        put(output, offset, static_cast<std::uint32_t>(column.name.size()));
        put(output, offset + 4, detail::encoded_column_attribute(column));
        put(output, offset + 8, *type_tag(column.type));
        put(output, offset + 9, flags);
        offset += kColumnPrefixBytes;
        std::ranges::copy(std::as_bytes(std::span(column.name)), output.subspan(offset).begin());
        offset += column.name.size();
    }
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "cannot allocate paged schema definition"});
}

/// Encode an admitted definition fragment with its logical offset and continuation.
[[nodiscard]] Result<PageImage> encode_schema_chunk(PageRef ref, Identity identity, SchemaOwner owner,
                                                    std::uint64_t total, std::uint64_t offset, PageRef next,
                                                    std::span<const std::byte> bytes) {
    if (!valid_owner(ref, identity, owner)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged schema chunk binding"});
    }
    if (bytes.size() > kSchemaChunkBytes || total > kMaxSchemaDefinitionBytes) {
        return std::unexpected(Error{ErrorCode::limit, "paged schema chunk exceeds its extent"});
    }
    if (!valid_extent(ref, total, offset, next, bytes.size())) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged schema chunk extent"});
    }

    std::array<std::byte, kPagePayloadBytes> buffer{};
    const auto output = std::span(buffer);
    std::ranges::copy(kMagic, output.begin());
    put(output, 4, std::uint16_t{1});
    put(output, 8, owner.table_id);
    put(output, 16, owner.schema_version);
    put(output, 24, total);
    put(output, 32, offset);
    put(output, 40, next.id);
    put(output, 48, next.birth);
    std::ranges::copy(bytes, output.subspan(kChunkPrefixBytes).begin());
    return encode_page(PageKind::catalog, ref, identity, output.first(kChunkPrefixBytes + bytes.size()));
}

/// Check chunk owner, geometry and continuation before lending the fragment.
[[nodiscard]] Result<SchemaChunkView> decode_schema_chunk(std::span<const std::byte> page, PageRef ref,
                                                          Identity identity, SchemaOwner owner) {
    if (!valid_owner(ref, identity, owner)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid expected paged schema chunk"});
    }
    const auto header = decode_page(page);
    if (!header) {
        return std::unexpected(header.error());
    }
    if (header->ref != ref || header->identity != identity || header->kind != PageKind::catalog ||
        header->payload_size < kChunkPrefixBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "unexpected paged schema chunk envelope"});
    }
    const auto body = page.subspan(kPageHeaderBytes, header->payload_size);
    const SchemaOwner found{get<std::uint64_t>(body, 8), get<std::uint64_t>(body, 16)};
    const SchemaChunkView chunk{get<std::uint64_t>(body, 24),
                                get<std::uint64_t>(body, 32),
                                {get<std::uint64_t>(body, 40), get<std::uint64_t>(body, 48)},
                                body.subspan(kChunkPrefixBytes)};
    if (!std::ranges::equal(body.first(kMagic.size()), kMagic) || get<std::uint16_t>(body, 4) != 1 ||
        get<std::uint16_t>(body, 6) != 0 || found != owner ||
        !valid_extent(ref, chunk.total, chunk.offset, chunk.next, chunk.bytes.size())) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged schema chunk body"});
    }
    return chunk;
}

/// Read the bounded definition in order and validate all columns and trailing bytes.
[[nodiscard]] Result<SchemaDefinition> schema_detail::decode_definition(std::uint64_t total, void* context,
                                                                        ByteReader* read_bytes) try {
    if (total < kMinDefinitionBytes || total > kMaxSchemaDefinitionBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged schema definition extent"});
    }
    DefinitionInput input(total, context, read_bytes);
    std::array<std::byte, kDefinitionPrefixBytes> prefix;
    if (auto result = input.read(prefix); !result) {
        return std::unexpected(std::move(result.error()));
    }
    const auto name_bytes = get<std::uint32_t>(prefix, 0);
    const auto count = get<std::uint32_t>(prefix, 4);
    if (count == 0 || count > kMaxSchemaColumns || name_bytes > input.remaining() ||
        count > (input.remaining() - name_bytes) / (kColumnPrefixBytes + 1)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged schema column count"});
    }
    auto name = read_name(input, name_bytes);
    if (!name) {
        return std::unexpected(std::move(name.error()));
    }
    SchemaDefinition definition{std::move(*name), {}};
    definition.columns.reserve(count);
    std::set<std::string_view> names;
    bool seen_primary_key = false;
    for (std::uint32_t index = 0; index < count; ++index) {
        std::array<std::byte, kColumnPrefixBytes> column;
        if (auto result = input.read(column); !result) {
            return std::unexpected(std::move(result.error()));
        }
        const auto attribute = get<std::uint32_t>(column, 4);
        const auto type = decode_type(get<std::uint8_t>(column, 8));
        const auto flags = get<std::uint8_t>(column, 9);
        const bool nullable = (flags & kNullable) != 0;
        const bool primary_key = (flags & kPrimaryKey) != 0;
        if (!type || flags > (kNullable | kPrimaryKey) || get<std::uint16_t>(column, 10) != 0) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged column flags or type"});
        }
        Column decoded{{}, *type, primary_key, nullable};
        if (!detail::decode_column_attribute(decoded, attribute) ||
            !valid_constraints(decoded, seen_primary_key)) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged column flags or type"});
        }
        auto column_name = read_name(input, get<std::uint32_t>(column, 0));
        if (!column_name) {
            return std::unexpected(std::move(column_name.error()));
        }
        decoded.name = std::move(*column_name);
        definition.columns.push_back(std::move(decoded));
        // The reserved column vector keeps each borrowed name valid through validation.
        if (!names.insert(definition.columns.back().name).second) {
            return std::unexpected(Error{ErrorCode::corruption, "duplicate paged column name"});
        }
        seen_primary_key |= primary_key;
    }
    if (input.remaining() != 0) {
        return std::unexpected(Error{ErrorCode::corruption, "trailing bytes in a paged schema definition"});
    }
    return definition;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "cannot allocate paged schema definition"});
}

} // namespace glifistore::storage::paged
