// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/catalog_tree.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/paged/schema.hpp"

#include <algorithm>
#include <array>
#include <new>
#include <ranges>
#include <utility>

namespace glifistore::storage::paged {
namespace {

constexpr std::array kMagic{std::byte{'G'}, std::byte{'V'}, std::byte{'C'}, std::byte{'3'}};
constexpr auto kInlineVersion = std::byte{1};
constexpr auto kMixedVersion = std::byte{2};
constexpr std::size_t kHeaderBytes = kCatalogNameHeaderBytes;
constexpr std::size_t kBranchCellBytes = 20;
constexpr std::size_t kLeafCellBytes = 28;
constexpr std::size_t kSchemaWitnessBytes = 36;
constexpr std::size_t kOverflowCellBytes = kSchemaWitnessBytes + kCatalogNamePrefixBytes;
constexpr std::uint16_t kOverflowBit = 0x8000;
constexpr std::size_t kDefinitionPrefixBytes = 8;
constexpr std::size_t kMinColumnDefinitionBytes = 13;
constexpr std::size_t kMaxCells = (kPagePayloadBytes - kHeaderBytes) / (kBranchCellBytes + 1);
static_assert(kPagePayloadBytes < kOverflowBit);
static_assert(kMaxInlineCatalogNameBytes == kPagePayloadBytes - kHeaderBytes - kLeafCellBytes);
static_assert(kMaxCatalogNameBytes == kMaxSchemaNameBytes);
static_assert((kDefinitionPrefixBytes + kMaxCatalogNameBytes + kSchemaChunkBytes - 1) / kSchemaChunkBytes ==
              65);

template <core::UnsignedInteger T> T get(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return core::read_le<T>(bytes.subspan(offset).first<sizeof(T)>());
}

template <core::UnsignedInteger T>
void put(std::span<std::byte> bytes, std::size_t offset, T value) noexcept {
    core::write_le<T>(bytes.subspan(offset).first<sizeof(T)>(), value);
}

PageRef get_ref(std::span<const std::byte> cell, std::size_t offset) noexcept {
    return {get<std::uint64_t>(cell, offset), get<std::uint64_t>(cell, offset + 8)};
}

bool within(PageRef ref, std::uint64_t high_water, std::uint64_t generation) noexcept {
    return ref.id > 0 && ref.id <= high_water && ref.birth > 0 && ref.birth <= generation;
}

bool valid_link(PageRef parent, PageRef child, std::uint64_t high_water) noexcept {
    return child.id != parent.id && within(child, high_water, parent.birth);
}

std::string_view name_bytes(std::span<const std::byte> bytes) noexcept {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

std::size_t cell_size(std::uint8_t height) noexcept {
    return height == 0 ? kLeafCellBytes : kBranchCellBytes;
}

std::size_t reference_offset(std::uint8_t height) noexcept {
    return height == 0 ? 12 : 4;
}

bool is_schema_backed(std::uint16_t extent) noexcept {
    return (extent & kOverflowBit) != 0;
}

std::string_view decode_inline_key(std::span<const std::byte> body,
                                   std::span<const std::byte> cell) noexcept {
    return name_bytes(body.subspan(get<std::uint16_t>(cell, 0), get<std::uint16_t>(cell, 2)));
}

CatalogNameKey decode_key(std::span<const std::byte> body, std::span<const std::byte> cell) noexcept {
    const auto offset = get<std::uint16_t>(cell, 0);
    const auto extent = get<std::uint16_t>(cell, 2);
    if (!is_schema_backed(extent)) {
        return {name_bytes(body.subspan(offset, extent)), extent, {}};
    }
    const auto witness = body.subspan(offset, kOverflowCellBytes);
    return {name_bytes(witness.subspan(kSchemaWitnessBytes)), get<std::uint32_t>(witness, 32),
            CatalogNameOverflow{get_ref(witness, 0), get<std::uint64_t>(witness, 16),
                                get<std::uint64_t>(witness, 24)}};
}

std::optional<std::strong_ordering> prefix_order(CatalogNameKey left, CatalogNameKey right) noexcept {
    if (!left.overflow && !right.overflow) {
        return left.prefix <=> right.prefix;
    }
    const auto common = std::min(left.prefix.size(), right.prefix.size());
    const auto order = left.prefix.substr(0, common) <=> right.prefix.substr(0, common);
    if (order != 0) {
        return order;
    }
    if (common == std::min(left.byte_length, right.byte_length)) {
        return left.byte_length <=> right.byte_length;
    }
    if (left.overflow == right.overflow && left.byte_length == right.byte_length) {
        return std::strong_ordering::equal;
    }
    return std::nullopt;
}

bool valid_key(CatalogNameKey key, const Anchor& owner) noexcept {
    if (key.byte_length == 0 || key.byte_length > kMaxCatalogNameBytes) {
        return false;
    }
    if (!key.overflow) {
        return key.prefix.size() == key.byte_length;
    }
    return key.byte_length > kCatalogNamePrefixBytes && key.prefix.size() == kCatalogNamePrefixBytes &&
           key.overflow->table_id > 0 && key.overflow->schema_version > 0 &&
           valid_link(owner.root, key.overflow->schema_ref, owner.high_water);
}

bool unique_cell_field(std::span<const std::byte> body, std::size_t count, std::size_t cell_bytes,
                       std::size_t field) noexcept {
    std::array<std::uint64_t, kMaxCells> keys;
    const auto active = std::span{keys}.first(count);
    auto offset = kHeaderBytes + field;
    for (auto& value : active) {
        value = get<std::uint64_t>(body, offset);
        offset += cell_bytes;
    }
    std::ranges::sort(active);
    return std::ranges::adjacent_find(active) == active.end();
}

bool unique_bindings(std::span<const std::byte> body, std::size_t count, std::uint8_t height) noexcept {
    return unique_cell_field(body, count, cell_size(height), reference_offset(height)) &&
           (height != 0 || unique_cell_field(body, count, kLeafCellBytes, 4));
}

bool unique_schema_refs(std::span<const std::byte> body, std::size_t count, std::uint8_t height) noexcept {
    std::array<std::uint64_t, kMaxCells> keys;
    std::size_t used = 0;
    const auto cell_bytes = cell_size(height);
    for (std::size_t index = 0; index < count; ++index) {
        const auto cell = body.subspan(kHeaderBytes + index * cell_bytes, cell_bytes);
        if (is_schema_backed(get<std::uint16_t>(cell, 2))) {
            keys[used++] = get<std::uint64_t>(body, get<std::uint16_t>(cell, 0));
        }
    }
    const auto active = std::span{keys}.first(used);
    std::ranges::sort(active);
    return std::ranges::adjacent_find(active) == active.end();
}

template <typename Entry>
    requires std::same_as<Entry, CatalogNameEntry> || std::same_as<Entry, CatalogNameChild>
Result<PageImage> encode_node(PageRef page, Identity identity, std::uint8_t height,
                              std::span<const Entry> entries) {
    constexpr auto leaf = std::same_as<Entry, CatalogNameEntry>;
    constexpr auto cell_bytes = leaf ? kLeafCellBytes : kBranchCellBytes;
    if (!within(page, kMaxPageId, page.birth) || identity == Identity{} || height > kMaxCatalogNameHeight ||
        (height == 0) != leaf || entries.size() < (leaf ? 1U : 2U)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged catalog name node"});
    }
    if (entries.size() > (kPagePayloadBytes - kHeaderBytes) / (cell_bytes + 1)) {
        return std::unexpected(Error{ErrorCode::limit, "paged catalog name directory exceeds page capacity"});
    }

    std::array<std::byte, kPagePayloadBytes> buffer;
    const auto body = std::span{buffer};
    std::ranges::copy(kMagic, body.begin());
    bool has_overflow = false;
    put(body, 5, height);
    put(body, 6, static_cast<std::uint16_t>(entries.size()));
    auto cell_offset = kHeaderBytes;
    auto name_offset = kHeaderBytes + entries.size() * cell_bytes;
    std::string_view previous;

    for (const auto& entry : entries) {
        const auto cell = body.subspan(cell_offset, cell_bytes);
        std::string_view name;
        PageRef ref;
        if constexpr (leaf) {
            name = entry.name;
            ref = entry.descriptor;
            if (entry.table_id == 0) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged catalog table ID"});
            }
            put(cell, 4, entry.table_id);
        } else {
            name = entry.minimum;
            ref = entry.page;
        }
        if (name.empty() || name <= previous || !valid_link(page, ref, kMaxPageId)) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged catalog name cell"});
        }
        if (name.size() > kMaxCatalogNameBytes) {
            return std::unexpected(Error{ErrorCode::limit, "paged catalog name exceeds the legacy domain"});
        }
        const auto stored = entry.overflow ? kOverflowCellBytes : name.size();
        if (stored > body.size() - name_offset) {
            return std::unexpected(Error{ErrorCode::limit, "paged catalog names exceed page capacity"});
        }

        put(cell, 0, static_cast<std::uint16_t>(name_offset));
        const auto ref_offset = reference_offset(height);
        put(cell, ref_offset, ref.id);
        put(cell, ref_offset + 8, ref.birth);
        const auto key = body.subspan(name_offset, stored);
        if (entry.overflow) {
            const auto schema = *entry.overflow;
            if (name.size() <= kCatalogNamePrefixBytes || schema.table_id == 0 ||
                schema.schema_version == 0 || !valid_link(page, schema.schema_ref, kMaxPageId) ||
                schema.schema_ref.id == ref.id) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "invalid paged catalog name schema witness"});
            }
            if constexpr (leaf) {
                if (schema.table_id != entry.table_id) {
                    return std::unexpected(
                        Error{ErrorCode::invalid_argument, "paged catalog name schema table mismatch"});
                }
            }
            has_overflow = true;
            put(cell, 2, static_cast<std::uint16_t>(kOverflowBit | kOverflowCellBytes));
            put(key, 0, schema.schema_ref.id);
            put(key, 8, schema.schema_ref.birth);
            put(key, 16, schema.table_id);
            put(key, 24, schema.schema_version);
            put(key, 32, static_cast<std::uint32_t>(name.size()));
            const auto prefix = name.substr(0, kCatalogNamePrefixBytes);
            std::ranges::copy(std::as_bytes(std::span{prefix}), key.subspan(kSchemaWitnessBytes).begin());
        } else {
            put(cell, 2, static_cast<std::uint16_t>(stored));
            std::ranges::copy(std::as_bytes(std::span{name}), key.begin());
        }
        previous = name;
        cell_offset += cell_bytes;
        name_offset += stored;
    }

    body[4] = has_overflow ? kMixedVersion : kInlineVersion;
    const auto used = body.first(name_offset);
    if (!unique_bindings(used, entries.size(), height) ||
        (has_overflow && !unique_schema_refs(used, entries.size(), height))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "aliased paged catalog name binding"});
    }
    return encode_page(PageKind::catalog, page, identity, used);
}

bool valid_catalog_name_root(const Anchor& owner, PageRef root) noexcept {
    if (owner.identity == Identity{} || owner.high_water > kMaxPageId) {
        return false;
    }
    if (owner.generation == 0) {
        return owner.high_water == 0 && owner.root.is_null() && root.is_null();
    }
    return within(owner.root, owner.high_water, owner.generation) && owner.root.birth == owner.generation &&
           (root.is_null() || valid_link(owner.root, root, owner.high_water));
}

Result<TableDescriptor> decode_catalog_name_target(std::span<const std::byte> page,
                                                   const CatalogNameBinding& entry,
                                                   const std::optional<CatalogNameOverflow>& overflow,
                                                   const Anchor& owner) {
    auto descriptor = decode_table_descriptor(page, entry.descriptor, owner.identity, entry.table_id);
    if (!descriptor) {
        return std::unexpected(std::move(descriptor.error()));
    }
    for (const auto& child : descriptor->children()) {
        if (!child.ref.is_null() && (child.ref.id > owner.high_water || child.ref.id == owner.root.id)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged catalog descriptor link outside owner"});
        }
    }
    if (overflow && (descriptor->schema != overflow->schema_ref ||
                     descriptor->schema_version != overflow->schema_version)) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged catalog key points at a different descriptor schema"});
    }
    return descriptor;
}

std::size_t key_extent(std::string_view name, bool overflow) noexcept {
    if (name.size() > kMaxCatalogNameBytes) {
        return kPagePayloadBytes + 1;
    }
    return overflow ? kOverflowCellBytes : name.size();
}

} // namespace

std::size_t catalog_name_leaf_entry_bytes(const CatalogNameEntry& entry) noexcept {
    return kLeafCellBytes + key_extent(entry.name, entry.overflow.has_value());
}

std::size_t catalog_name_branch_entry_bytes(const CatalogNameChild& child) noexcept {
    return kBranchCellBytes + key_extent(child.minimum, child.overflow.has_value());
}

[[nodiscard]] Result<PageImage> encode_catalog_name_leaf(PageRef ref, Identity identity,
                                                         std::span<const CatalogNameEntry> entries) {
    return encode_node(ref, identity, 0, entries);
}

[[nodiscard]] Result<PageImage> encode_catalog_name_branch(PageRef ref, Identity identity,
                                                           std::uint8_t height,
                                                           std::span<const CatalogNameChild> children) {
    return encode_node(ref, identity, height, children);
}

[[nodiscard]] Result<CatalogNameView> CatalogNameView::open(std::span<const std::byte> page, PageRef ref,
                                                            const Anchor& owner) {
    if (ref.is_null() || !valid_catalog_name_root(owner, ref)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid expected paged name node owner"});
    }
    auto header = decode_page(page);
    if (!header) {
        return std::unexpected(std::move(header.error()));
    }
    if (header->identity != owner.identity || header->ref != ref || header->kind != PageKind::catalog) {
        return std::unexpected(Error{ErrorCode::corruption, "paged catalog name envelope does not match"});
    }
    const auto body = page.subspan(kPageHeaderBytes, header->payload_size);
    if (body.size() < kHeaderBytes || !std::ranges::equal(body.first(4), kMagic) ||
        (body[4] != kInlineVersion && body[4] != kMixedVersion)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog name header"});
    }
    const auto height = get<std::uint8_t>(body, 5);
    const auto count = static_cast<std::size_t>(get<std::uint16_t>(body, 6));
    const auto cell_bytes = cell_size(height);
    if (height > kMaxCatalogNameHeight || count < (height == 0 ? 1U : 2U) ||
        count > (body.size() - kHeaderBytes) / (cell_bytes + 1)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog name directory extent"});
    }

    const auto mixed = body[4] == kMixedVersion;
    const CatalogNameView result{body, count, height, mixed};
    auto name_offset = kHeaderBytes + count * cell_bytes;
    CatalogNameKey previous{};
    bool has_overflow = false;
    for (std::size_t index = 0; index < count; ++index) {
        const auto cell = result.cell(index);
        const auto extent = get<std::uint16_t>(cell, 2);
        const auto overflow = is_schema_backed(extent);
        const auto size = static_cast<std::size_t>(extent & (kOverflowBit - 1));
        const auto child = get_ref(cell, reference_offset(height));
        if (get<std::uint16_t>(cell, 0) != name_offset || size == 0 || size > body.size() - name_offset ||
            (overflow && (!mixed || size != kOverflowCellBytes)) ||
            !valid_link(ref, child, owner.high_water) || child.id == owner.root.id ||
            (height == 0 && get<std::uint64_t>(cell, 4) == 0)) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog name cell"});
        }
        const auto key = decode_key(body, cell);
        if (overflow) {
            if (!valid_key(key, owner) || !valid_link(ref, key.overflow->schema_ref, owner.high_water) ||
                key.overflow->schema_ref.id == child.id ||
                (height == 0 && key.overflow->table_id != get<std::uint64_t>(cell, 4))) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "invalid paged catalog name schema witness"});
            }
            has_overflow = true;
        }
        if (index != 0) {
            const auto order = prefix_order(previous, key);
            if (order && *order >= 0) {
                return std::unexpected(Error{ErrorCode::corruption, "unordered paged catalog names"});
            }
        }
        previous = key;
        name_offset += size;
    }
    if (name_offset != body.size() || mixed != has_overflow || !unique_bindings(body, count, height) ||
        (has_overflow && !unique_schema_refs(body, count, height))) {
        return std::unexpected(Error{ErrorCode::corruption, "noncanonical paged catalog name page"});
    }
    return result;
}

std::span<const std::byte> CatalogNameView::cell(std::size_t position) const noexcept {
    const auto bytes = cell_size(height_);
    return body_.subspan(kHeaderBytes + position * bytes, bytes);
}

CatalogNameKey CatalogNameView::key(std::size_t position) const noexcept {
    return decode_key(body_, cell(position));
}

std::optional<CatalogNameKey> CatalogNameView::key_at(std::size_t position) const noexcept {
    if (position >= count_) {
        return std::nullopt;
    }
    return key(position);
}

std::optional<CatalogNameSlot> CatalogNameView::entry(std::size_t position) const noexcept {
    if (height_ != 0 || position >= count_) {
        return std::nullopt;
    }
    const auto bytes = cell(position);
    return CatalogNameSlot{decode_key(body_, bytes), get<std::uint64_t>(bytes, 4), get_ref(bytes, 12)};
}

std::optional<CatalogNameEdge> CatalogNameView::child(std::size_t position) const noexcept {
    if (height_ == 0 || position >= count_) {
        return std::nullopt;
    }
    const auto bytes = cell(position);
    return CatalogNameEdge{decode_key(body_, bytes), get_ref(bytes, 4)};
}

std::string_view CatalogNameView::minimum() const noexcept {
    return has_overflow_ ? std::string_view{} : decode_inline_key(body_, cell(0));
}

std::string_view CatalogNameView::maximum_fence() const noexcept {
    return has_overflow_ ? std::string_view{} : decode_inline_key(body_, cell(count_ - 1));
}

std::optional<CatalogNameBinding> CatalogNameView::find(std::string_view name) const noexcept {
    if (height_ != 0 || has_overflow_) {
        return std::nullopt;
    }
    const auto positions = std::views::iota(std::size_t{0}, count_);
    const auto key_at = [this](std::size_t position) { return decode_inline_key(body_, cell(position)); };
    const auto match = std::ranges::lower_bound(positions, name, {}, key_at);
    if (match == positions.end() || key_at(*match) != name) {
        return std::nullopt;
    }
    const auto bytes = cell(*match);
    return CatalogNameBinding{get<std::uint64_t>(bytes, 4), get_ref(bytes, 12)};
}

std::optional<CatalogNameRoute> CatalogNameView::route(std::string_view name) const noexcept {
    if (height_ == 0 || has_overflow_) {
        return std::nullopt;
    }
    const auto positions = std::views::iota(std::size_t{0}, count_);
    const auto key_at = [this](std::size_t position) { return decode_inline_key(body_, cell(position)); };
    const auto upper = std::ranges::upper_bound(positions, name, {}, key_at);
    if (upper == positions.begin()) {
        return std::nullopt;
    }
    const auto selected = *(upper - 1);
    return CatalogNameRoute{{key_at(selected), get_ref(cell(selected), 4), {}},
                            upper == positions.end() ? std::string_view{} : key_at(*upper)};
}

namespace {

using catalog_tree_detail::PageReader;

CatalogNameKey inline_key(std::string_view name) noexcept {
    return {name, name.size(), {}};
}

class NameCursor {
  public:
    explicit NameCursor(CatalogNameKey key) noexcept
        : key_(key), remaining_(key.byte_length), next_(key.overflow ? key.overflow->schema_ref : PageRef{}),
          bytes_(key.overflow ? std::string_view{} : key.prefix) {}

    [[nodiscard]] std::size_t remaining() const noexcept {
        return remaining_;
    }

    [[nodiscard]] std::string_view bytes() const noexcept {
        return bytes_;
    }

    void consume(std::size_t size) noexcept {
        remaining_ -= size;
        bytes_.remove_prefix(size);
    }

    [[nodiscard]] Result<void> ensure(const Anchor& owner, PageReader reader) {
        if (!bytes_.empty() || remaining_ == 0) {
            return {};
        }
        if (!key_.overflow || !valid_link(owner.root, next_, owner.high_water)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged catalog name schema link outside owner"});
        }
        if (auto read = reader(next_, PageKind::catalog, scratch_); !read) {
            return std::unexpected(std::move(read.error()));
        }
        const auto schema_owner = SchemaOwner{key_.overflow->table_id, key_.overflow->schema_version};
        auto chunk = decode_schema_chunk(scratch_, next_, owner.identity, schema_owner);
        if (!chunk) {
            return std::unexpected(std::move(chunk.error()));
        }
        if (chunk->offset != extent_ || (extent_ != 0 && chunk->total != total_) ||
            (!chunk->next.is_null() && !valid_link(owner.root, chunk->next, owner.high_water))) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged catalog name schema chunk does not match"});
        }
        auto bytes = chunk->bytes;
        if (extent_ == 0) {
            total_ = chunk->total;
            if (bytes.size() < kDefinitionPrefixBytes + kCatalogNamePrefixBytes ||
                get<std::uint32_t>(bytes, 0) != key_.byte_length ||
                total_ < kDefinitionPrefixBytes + key_.byte_length) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged catalog name extent differs from schema"});
            }
            const auto columns = get<std::uint32_t>(bytes, 4);
            const auto available = total_ - kDefinitionPrefixBytes - key_.byte_length;
            if (columns == 0 || columns > kMaxSchemaColumns ||
                columns > available / kMinColumnDefinitionBytes) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged catalog name has an invalid schema header"});
            }
            bytes = bytes.subspan(kDefinitionPrefixBytes);
            if (name_bytes(bytes.first(kCatalogNamePrefixBytes)) != key_.prefix) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged catalog name prefix differs from schema"});
            }
        }

        extent_ += chunk->bytes.size();
        next_ = chunk->next;
        bytes_ = name_bytes(bytes.first(std::min(bytes.size(), remaining_)));
        return {};
    }

  private:
    CatalogNameKey key_;
    std::size_t remaining_;
    PageRef next_;
    std::string_view bytes_;
    std::uint64_t total_{};
    std::uint64_t extent_{};
    PageImage scratch_{};
};

[[nodiscard]] Result<std::strong_ordering> compare_streams(const Anchor& owner, CatalogNameKey left,
                                                           CatalogNameKey right, PageReader reader) {
    NameCursor lhs{left};
    NameCursor rhs{right};
    while (lhs.remaining() != 0 && rhs.remaining() != 0) {
        if (auto read = lhs.ensure(owner, reader); !read) {
            return std::unexpected(std::move(read.error()));
        }
        if (auto read = rhs.ensure(owner, reader); !read) {
            return std::unexpected(std::move(read.error()));
        }
        const auto count = std::min(lhs.bytes().size(), rhs.bytes().size());
        const auto order = lhs.bytes().substr(0, count) <=> rhs.bytes().substr(0, count);
        if (order != 0) {
            return order;
        }
        lhs.consume(count);
        rhs.consume(count);
    }
    return left.byte_length <=> right.byte_length;
}

[[nodiscard]] Result<std::strong_ordering> compare_keys(const Anchor& owner, CatalogNameKey left,
                                                        CatalogNameKey right, PageReader reader) {
    if (const auto order = prefix_order(left, right)) {
        return *order;
    }
    return compare_streams(owner, left, right, reader);
}

[[nodiscard]] Result<void> check_node_edges(const Anchor& owner, const CatalogNameView& node,
                                            CatalogNameKey lower, CatalogNameKey upper, PageReader reader) {
    if (lower.byte_length != 0) {
        auto order = compare_keys(owner, *node.key_at(0), lower, reader);
        if (!order) {
            return std::unexpected(std::move(order.error()));
        }
        if (*order != 0) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged catalog child changed its lower fence"});
        }
    }
    if (upper.byte_length != 0) {
        auto order = compare_keys(owner, *node.key_at(node.size() - 1), upper, reader);
        if (!order) {
            return std::unexpected(std::move(order.error()));
        }
        if (*order >= 0) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged catalog child crosses its upper fence"});
        }
    }
    return {};
}

[[nodiscard]] Result<void> check_mixed_order(const Anchor& owner, const CatalogNameView& node,
                                             PageReader reader) {
    auto previous = *node.key_at(0);
    for (std::size_t position = 1; position < node.size(); ++position) {
        const auto key = *node.key_at(position);
        auto order = compare_keys(owner, previous, key, reader);
        if (!order) {
            return std::unexpected(std::move(order.error()));
        }
        if (*order >= 0) {
            return std::unexpected(Error{ErrorCode::corruption, "unordered paged catalog name suffixes"});
        }
        previous = key;
    }
    return {};
}

[[nodiscard]] Result<std::optional<std::size_t>> seek_mixed(const Anchor& owner, const CatalogNameView& node,
                                                            CatalogNameKey query, PageReader reader) {
    std::size_t low = 0;
    auto high = node.size();
    while (low < high) {
        const auto middle = low + (high - low) / 2;
        auto order = compare_keys(owner, *node.key_at(middle), query, reader);
        if (!order) {
            return std::unexpected(std::move(order.error()));
        }
        if (*order == 0) {
            return middle;
        }
        if (*order < 0) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    if (node.height() == 0 || low == 0) {
        return std::nullopt;
    }
    return low - 1;
}

struct SavedFence {
    CatalogNameKey key{};
    std::array<char, kMaxInlineCatalogNameBytes> bytes;

    void save(CatalogNameKey next) noexcept {
        std::ranges::copy(next.prefix, bytes.begin());
        next.prefix = {bytes.data(), next.prefix.size()};
        key = next;
    }
};

[[nodiscard]] Result<std::optional<TableDescriptor>>
resolve_binding(const Anchor& owner, CatalogNameBinding binding, std::optional<CatalogNameOverflow> overflow,
                PageImage& scratch, PageReader reader) {
    if (auto read = reader(binding.descriptor, PageKind::catalog, scratch); !read) {
        return std::unexpected(std::move(read.error()));
    }
    return decode_catalog_name_target(scratch, binding, overflow, owner);
}

} // namespace

Result<std::strong_ordering> catalog_tree_detail::compare(const Anchor& owner, CatalogNameKey left,
                                                          CatalogNameKey right, PageReader reader) {
    if (!valid_catalog_name_root(owner, {}) || !valid_key(left, owner) || !valid_key(right, owner)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged catalog name comparison"});
    }
    return compare_keys(owner, left, right, reader);
}

Result<std::string> catalog_tree_detail::read_name(const Anchor& owner, CatalogNameKey key,
                                                   std::size_t byte_budget, PageReader reader) try {
    if (!valid_catalog_name_root(owner, {}) || !valid_key(key, owner)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged catalog name read"});
    }
    if (key.byte_length > byte_budget) {
        return std::unexpected(Error{ErrorCode::limit, "paged catalog name exceeds read budget"});
    }
    if (!key.overflow) {
        return std::string{key.prefix};
    }
    std::string result(key.byte_length, '\0');
    NameCursor cursor{key};
    while (cursor.remaining() != 0) {
        if (auto read = cursor.ensure(owner, reader); !read) {
            return std::unexpected(std::move(read.error()));
        }
        const auto bytes = cursor.bytes();
        const auto offset = key.byte_length - cursor.remaining();
        std::ranges::copy(bytes, std::span{result}.subspan(offset).begin());
        cursor.consume(bytes.size());
    }
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "cannot allocate paged catalog name"});
}

Result<std::optional<TableDescriptor>> catalog_tree_detail::lookup(const Anchor& owner, PageRef root,
                                                                   std::string_view canonical_name,
                                                                   PageReader reader) {
    if (canonical_name.empty() || !valid_catalog_name_root(owner, root)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged catalog name lookup"});
    }
    if (canonical_name.size() > kMaxCatalogNameBytes) {
        return std::unexpected(Error{ErrorCode::limit, "paged catalog name exceeds the legacy domain"});
    }
    if (root.is_null()) {
        return std::nullopt;
    }

    PageImage scratch{};
    SavedFence lower;
    SavedFence upper;
    auto current = root;
    std::optional<std::uint8_t> expected_height;
    const auto query = inline_key(canonical_name);
    for (std::size_t depth = 0; depth <= kMaxCatalogNameHeight; ++depth) {
        if (auto read = reader(current, PageKind::catalog, scratch); !read) {
            return std::unexpected(std::move(read.error()));
        }
        auto node = CatalogNameView::open(scratch, current, owner);
        if (!node) {
            return std::unexpected(std::move(node.error()));
        }
        if (expected_height && node->height() != *expected_height) {
            return std::unexpected(Error{ErrorCode::corruption, "paged catalog name height does not match"});
        }
        if (auto checked = check_node_edges(owner, *node, lower.key, upper.key, reader); !checked) {
            return std::unexpected(std::move(checked.error()));
        }
        if (node->has_overflow()) {
            if (auto checked = check_mixed_order(owner, *node, reader); !checked) {
                return std::unexpected(std::move(checked.error()));
            }
            auto position = seek_mixed(owner, *node, query, reader);
            if (!position) {
                return std::unexpected(std::move(position.error()));
            }
            if (!*position) {
                return std::nullopt;
            }
            const auto selected = **position;
            if (node->height() == 0) {
                const auto entry = *node->entry(selected);
                return resolve_binding(owner, {entry.table_id, entry.descriptor}, entry.key.overflow, scratch,
                                       reader);
            }
            const auto child = *node->child(selected);
            current = child.page;
            lower.save(child.key);
            if (const auto fence = node->key_at(selected + 1)) {
                upper.save(*fence);
            }
        } else if (node->height() == 0) {
            const auto entry = node->find(canonical_name);
            if (!entry) {
                return std::nullopt;
            }
            return resolve_binding(owner, *entry, {}, scratch, reader);
        } else {
            const auto next = node->route(canonical_name);
            if (!next) {
                return std::nullopt;
            }
            current = next->child.page;
            lower.save(inline_key(next->child.minimum));
            if (!next->upper.empty()) {
                upper.save(inline_key(next->upper));
            }
        }
        expected_height = static_cast<std::uint8_t>(node->height() - 1);
    }
    return std::unexpected(Error{ErrorCode::corruption, "paged catalog name height exceeded"});
}

} // namespace glifistore::storage::paged
