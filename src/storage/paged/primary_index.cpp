// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/primary_index.hpp"

#include "storage/paged/primary_bigint_slots.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/wire_fields.hpp"
#include "storage/scalar_codec.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <concepts>
#include <limits>
#include <string_view>
#include <type_traits>

namespace glifistore::storage::paged {
namespace {

constexpr std::uint16_t kInlineVersion = 1;
constexpr std::uint16_t kExternalVersion = 2;
constexpr std::uint16_t kPairVersion = 3;
constexpr std::uint8_t kPairTag = 13;
constexpr std::size_t kFixedKeyBytes = 9;
constexpr auto kExternalSlot = std::numeric_limits<std::uint16_t>::max();
static_assert(sizeof(double) == 8 && std::numeric_limits<double>::is_iec559);
static_assert(kPagePayloadBytes < kExternalSlot);
static_assert(kMaxPrimaryKeyBytes == kMaxRowValueTextBytes);
static_assert(kMaxPrimaryKeyBytes <= kMaxOverflowBytes);
static_assert(kMaxRowValueColumns <= kExternalSlot);

/// Binary-search the first ordinal outside a monotone prefix.
template <std::predicate<std::size_t> Before>
[[nodiscard]] constexpr std::size_t partition_ordinal(std::size_t count, Before before) {
    std::size_t first = 0;
    while (count != 0) {
        const auto half = count / 2;
        const auto middle = first + half;
        const auto discard_prefix = before(middle);
        first = discard_prefix ? middle + 1 : first;
        count = discard_prefix ? count - half - 1 : half;
    }
    return first;
}

using wire_fields::get;
using wire_fields::put;

/// Map each admitted SQL type to its stable primary-key wire tag.
std::uint8_t type_tag(SqlType type) noexcept {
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
    return 0;
}

/// Require a named table, schema, supported scalar and bounded key column.
bool valid_binding(PrimaryIndexBinding binding) noexcept {
    return binding.table_id != 0 && binding.schema_version != 0 && type_tag(binding.key_type) != 0 &&
           binding.key_column < kMaxRowValueColumns &&
           (!binding.second_key_column ||
            (binding.key_type == SqlType::bigint && *binding.second_key_column < kMaxRowValueColumns &&
             *binding.second_key_column != binding.key_column));
}

/// Forbid child self-links and births newer than their parent.
bool valid_child(PageRef parent, PageRef child) noexcept {
    return child.id > 0 && child.id <= kMaxPageId && child.id != parent.id && child.birth > 0 &&
           child.birth <= parent.birth;
}

/// Admit overflow only for long TEXT with a qualified owning row and index.
bool valid_external(PrimaryIndexExternalKey key, SqlType type) noexcept {
    return type == SqlType::text && key.logical_size > kMaxInlinePrimaryKeyBytes &&
           key.logical_size <= kMaxPrimaryKeyBytes && key.owner.row_id != 0 && key.owner.index.id != 0 &&
           key.owner.index.id <= kMaxPageId && key.owner.index.birth != 0;
}

/// Bind the overflow witness to its leaf row or disjoint branch child.
bool valid_external_slot(PrimaryIndexExternalKey key, SqlType type, PageRef ref,
                         std::optional<std::uint64_t> row, std::optional<PageRef> child) noexcept {
    return valid_external(key, type) && valid_child(ref, key.owner.index) &&
           (!row || key.owner.row_id == *row) && (!child || key.owner.index.id != child->id);
}

/// Decode the logical extent and the qualified row-owned overflow index.
PrimaryIndexExternalKey get_external(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return {get<std::uint32_t>(bytes, offset),
            {get<std::uint64_t>(bytes, offset + 4),
             {get<std::uint64_t>(bytes, offset + 12), get<std::uint64_t>(bytes, offset + 20)}}};
}

/// Write the overflow extent, owning row and qualified index reference.
void put_external(std::span<std::byte> bytes, PrimaryIndexExternalKey key) noexcept {
    put(bytes, 0, key.logical_size);
    put(bytes, 4, key.owner.row_id);
    put(bytes, 12, key.owner.index.id);
    put(bytes, 20, key.owner.index.birth);
}

/// Derive the exact overflow owner tuple from the key and schema binding.
OverflowOwner overflow_owner(PrimaryIndexExternalKey key, PrimaryIndexBinding binding) noexcept {
    return {binding.table_id, key.owner.row_id, binding.key_column, key.logical_size};
}

/// Read the overflow index and verify its owner before lending a view.
Result<OverflowIndexView> open_overflow(PrimaryIndexExternalKey key, Identity identity,
                                        PrimaryIndexBinding binding, PageImage& scratch,
                                        const PrimaryIndexPageReader& reader) {
    if (auto read = reader(key.owner.index, PageKind::overflow_index, scratch); !read) {
        return std::unexpected(std::move(read.error()));
    }
    return OverflowIndexView::open(scratch, key.owner.index, identity, overflow_owner(key, binding));
}

/// Borrow the encoded TEXT bytes as a length-delimited view.
std::string_view text_view(std::span<const std::byte> key) noexcept {
    if (key.empty()) {
        return {};
    }
    return {reinterpret_cast<const char*>(key.data()), key.size()};
}

struct DecimalKey {
    std::int64_t coefficient;
    std::uint8_t scale;
};

/// Recover the signed coefficient and scale from the canonical key bytes.
DecimalKey decimal_key_parts(std::span<const std::byte> bytes) noexcept {
    return {std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, 0)), get<std::uint8_t>(bytes, 8)};
}

/// Construct the decimal from parts whose range was already checked.
Decimal decimal_key(std::span<const std::byte> bytes) noexcept {
    const auto [coefficient, scale] = decimal_key_parts(bytes);
    // Both size and scalar range were checked before the key reaches comparison or decode.
    return *Decimal::from_parts(coefficient, scale);
}

/// Validate canonical scalar domains, widths and normalized zero or scale.
bool valid_key_bytes(SqlType type, std::span<const std::byte> bytes) noexcept {
    switch (type) {
    case SqlType::bigint:
        return bytes.size() == 8;
    case SqlType::real: {
        if (bytes.size() != 8) {
            return false;
        }
        const auto bits = get<std::uint64_t>(bytes, 0);
        return bits != 0x8000000000000000ULL && std::isfinite(std::bit_cast<double>(bits));
    }
    case SqlType::text:
        return bytes.size() <= kMaxPrimaryKeyBytes;
    case SqlType::boolean:
        return bytes.size() == 1 && bytes.front() <= std::byte{1};
    case SqlType::date:
        return bytes.size() == 4 &&
               Date::valid_days(std::bit_cast<std::int32_t>(get<std::uint32_t>(bytes, 0)));
    case SqlType::timestamp:
        return bytes.size() == 8 &&
               Timestamp::valid_microseconds(std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, 0)));
    case SqlType::decimal: {
        if (bytes.size() != kFixedKeyBytes) {
            return false;
        }
        const auto [coefficient, scale] = decimal_key_parts(bytes);
        return Decimal::valid_parts(coefficient, scale) && (scale == 0 || coefficient % 10 != 0);
    }
    case SqlType::time:
    case SqlType::time_with_zone:
    case SqlType::timestamp_with_zone:
    case SqlType::year_month_interval:
    case SqlType::day_time_interval:
        return bytes.size() == 8 && detail::valid_coordinate_value(
                                        type, std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, 0)));
    }
    return false;
}

/// Order finite doubles after the probe has normalized signed zero.
std::strong_ordering real_order(double left, double right) noexcept {
    if (left < right) {
        return std::strong_ordering::less;
    }
    if (left > right) {
        return std::strong_ordering::greater;
    }
    return std::strong_ordering::equal;
}

[[nodiscard]] Result<std::span<const std::byte>> encode_probe(SqlType type, const Value& value,
                                                              std::span<std::byte, kFixedKeyBytes> scratch);
[[nodiscard]] std::strong_ordering compare_keys(SqlType type, std::span<const std::byte> left,
                                                std::span<const std::byte> right) noexcept;

/// Admit the same node coordinates and slot extent for both encoder strategies.
template <bool Leaf>
Result<std::size_t> admit_node(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                               std::size_t count) {
    constexpr auto slot_bytes = Leaf ? kPrimaryIndexLeafSlotBytes : kPrimaryIndexBranchSlotBytes;
    if (!valid_binding(binding) || ref.id == 0 || ref.id > kMaxPageId || ref.birth == 0 ||
        identity == Identity{} || count < (Leaf ? 1U : 2U)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index node"});
    }
    if (count > (kPagePayloadBytes - kPrimaryIndexHeaderBytes) / slot_bytes) {
        return std::unexpected(Error{ErrorCode::limit, "paged primary index slot count exceeds page"});
    }
    return kPrimaryIndexHeaderBytes + count * slot_bytes;
}

void put_node_prefix(std::span<std::byte> body, PrimaryIndexBinding binding, std::uint8_t height,
                     std::size_t count) noexcept {
    put(body, 0, binding.table_id);
    put(body, 8, binding.schema_version);
    put(body, 16, static_cast<std::uint16_t>(count));
    put(body, 18, height);
    put(body, 19, binding.second_key_column ? kPairTag : type_tag(binding.key_type));
}

/// Validate typed entries and encode the packed key directory for the chosen level.
template <typename Entry>
Result<PageImage> encode_node(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                              std::uint8_t height, std::span<const Entry> entries) {
    constexpr bool leaf = std::same_as<Entry, PrimaryIndexEntry>;
    constexpr auto slot_bytes = leaf ? kPrimaryIndexLeafSlotBytes : kPrimaryIndexBranchSlotBytes;
    if (binding.second_key_column) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "scalar paged primary index binding required"});
    }
    auto admitted = admit_node<leaf>(ref, identity, binding, entries.size());
    if (!admitted) {
        return std::unexpected(std::move(admitted.error()));
    }

    std::array<std::byte, kPagePayloadBytes> body;
    put_node_prefix(body, binding, height, entries.size());
    auto key_offset = *admitted;
    std::span<const std::byte> previous;
    bool has_external{};
    for (std::size_t ordinal = 0; ordinal < entries.size(); ++ordinal) {
        const auto& entry = entries[ordinal];
        const auto slot = kPrimaryIndexHeaderBytes + ordinal * slot_bytes;
        const Value* key;
        std::optional<std::uint64_t> row;
        std::optional<PageRef> child;
        if constexpr (leaf) {
            if (entry.row_id == 0) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index row"});
            }
            put(body, slot + 4, entry.row_id);
            key = &entry.key.get();
            row = entry.row_id;
        } else {
            if (!valid_child(ref, entry.page)) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "invalid paged primary index child"});
            }
            put(body, slot + 4, entry.page.id);
            put(body, slot + 12, entry.page.birth);
            key = &entry.minimum.get();
            child = entry.page;
        }
        std::array<std::byte, kFixedKeyBytes> fixed_key;
        const auto encoded = encode_probe(binding.key_type, *key, fixed_key);
        if (!encoded) {
            return std::unexpected(encoded.error());
        }
        if (ordinal != 0) {
            const auto order = compare_keys(binding.key_type, previous, *encoded);
            if (leaf && order == 0) {
                return std::unexpected(Error{ErrorCode::constraint, "duplicate paged primary index key"});
            }
            if (order >= 0) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "unordered paged primary index node"});
            }
        }
        const auto external = encoded->size() > kMaxInlinePrimaryKeyBytes;
        const auto extent = external ? kPrimaryIndexOverflowKeyBytes : encoded->size();
        if (external != entry.overflow.has_value()) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "paged index key requires matching overflow placement"});
        }
        if (extent > body.size() - key_offset) {
            return std::unexpected(Error{ErrorCode::limit, "paged primary index keys exceed page"});
        }
        put(body, slot, static_cast<std::uint16_t>(key_offset));
        put(body, slot + 2, external ? kExternalSlot : static_cast<std::uint16_t>(extent));
        auto output = std::span(body).subspan(key_offset, extent);
        if (entry.overflow) {
            const PrimaryIndexExternalKey key_ref{static_cast<std::uint32_t>(encoded->size()),
                                                  *entry.overflow};
            if (!valid_external_slot(key_ref, binding.key_type, ref, row, child)) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "paged primary index overflow owner"});
            }
            put_external(output, key_ref);
            has_external = true;
        } else {
            std::ranges::copy(*encoded, output.begin());
        }
        previous = external ? *encoded : output;
        key_offset += extent;
    }
    put(body, 20, has_external ? kExternalVersion : kInlineVersion);
    put(body, 22, has_external ? static_cast<std::uint16_t>(binding.key_column) : std::uint16_t{0});
    return encode_page(PageKind::index, ref, identity, std::span(body).first(key_offset));
}

/// Encode already typed private path entries without constructing SQL values or borrowed wrappers.
template <typename Entry>
    requires(std::same_as<Entry, BigintPrimaryIndexEntry> || std::same_as<Entry, BigintPrimaryIndexChild> ||
             std::same_as<Entry, BigintPairIndexEntry> || std::same_as<Entry, BigintPairIndexChild>)
Result<PageImage> encode_bigint_node(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                                     std::uint8_t height, std::span<const Entry> entries) {
    constexpr bool pair =
        std::same_as<Entry, BigintPairIndexEntry> || std::same_as<Entry, BigintPairIndexChild>;
    constexpr bool leaf =
        std::same_as<Entry, BigintPrimaryIndexEntry> || std::same_as<Entry, BigintPairIndexEntry>;
    constexpr auto slot_bytes = leaf ? kPrimaryIndexLeafSlotBytes : kPrimaryIndexBranchSlotBytes;
    constexpr auto key_bytes = pair ? kBigintPairKeyBytes : sizeof(std::int64_t);
    using Key = std::conditional_t<pair, BigintPairKey, std::int64_t>;
    if (binding.key_type != SqlType::bigint || binding.second_key_column.has_value() != pair) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index node"});
    }
    auto admitted = admit_node<leaf>(ref, identity, binding, entries.size());
    if (!admitted) {
        return std::unexpected(std::move(admitted.error()));
    }

    std::array<std::byte, kPagePayloadBytes> body;
    put_node_prefix(body, binding, height, entries.size());
    auto key_offset = *admitted;
    Key previous{};
    for (std::size_t ordinal = 0; ordinal < entries.size(); ++ordinal) {
        const auto& entry = entries[ordinal];
        const auto slot = kPrimaryIndexHeaderBytes + ordinal * slot_bytes;
        Key key;
        if constexpr (leaf) {
            if (entry.row_id == 0) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index row"});
            }
            put(body, slot + 4, entry.row_id);
            key = entry.key;
        } else {
            const auto child = [&] {
                if constexpr (pair) {
                    return entry.page;
                } else {
                    return entry.ref;
                }
            }();
            if (!valid_child(ref, child)) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "invalid paged primary index child"});
            }
            put(body, slot + 4, child.id);
            put(body, slot + 12, child.birth);
            key = entry.minimum;
        }
        if (ordinal != 0 && key <= previous) {
            if constexpr (leaf) {
                if (key == previous) {
                    return std::unexpected(Error{ErrorCode::constraint, "duplicate paged primary index key"});
                }
            }
            return std::unexpected(Error{ErrorCode::invalid_argument, "unordered paged primary index node"});
        }
        if (key_bytes > body.size() - key_offset) {
            return std::unexpected(Error{ErrorCode::limit, "paged primary index keys exceed page"});
        }
        put(body, slot, static_cast<std::uint16_t>(key_offset));
        put(body, slot + 2, static_cast<std::uint16_t>(key_bytes));
        if constexpr (pair) {
            put(body, key_offset, std::bit_cast<std::uint64_t>(key[0]));
            put(body, key_offset + sizeof(std::int64_t), std::bit_cast<std::uint64_t>(key[1]));
        } else {
            put(body, key_offset, std::bit_cast<std::uint64_t>(key));
        }
        previous = key;
        key_offset += key_bytes;
    }
    put(body, 20, pair ? kPairVersion : kInlineVersion);
    put(body, 22, pair ? std::uint16_t{2} : std::uint16_t{0});
    return encode_page(PageKind::index, ref, identity, std::span(body).first(key_offset));
}

} // namespace

/// Check the key type and value before counting its encoded extent.
Result<std::size_t> primary_key_size(SqlType type, const Value& value) {
    switch (type) {
    case SqlType::bigint:
        if (std::holds_alternative<std::int64_t>(value)) {
            return 8;
        }
        break;
    case SqlType::real:
        if (const auto* real = std::get_if<double>(&value); real && std::isfinite(*real)) {
            return 8;
        }
        break;
    case SqlType::text:
        if (const auto* text = std::get_if<std::string>(&value)) {
            if (text->size() > kMaxPrimaryKeyBytes) {
                return std::unexpected(Error{ErrorCode::limit, "paged TEXT primary key exceeds byte limit"});
            }
            return text->size();
        }
        break;
    case SqlType::boolean:
        if (std::holds_alternative<bool>(value)) {
            return 1;
        }
        break;
    case SqlType::date:
        if (std::holds_alternative<Date>(value)) {
            return 4;
        }
        break;
    case SqlType::timestamp:
        if (std::holds_alternative<Timestamp>(value)) {
            return 8;
        }
        break;
    case SqlType::decimal:
        if (std::holds_alternative<Decimal>(value)) {
            return kFixedKeyBytes;
        }
        break;
    case SqlType::time:
    case SqlType::time_with_zone:
    case SqlType::timestamp_with_zone:
    case SqlType::year_month_interval:
    case SqlType::day_time_interval:
        if (value.index() == static_cast<std::size_t>(type) + 1) {
            return 8;
        }
        break;
    }
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary key type or value"});
}

/// Validate wire bytes and return the corresponding owning typed key.
Result<Value> decode_primary_key(SqlType type, std::span<const std::byte> bytes) {
    if (!valid_key_bytes(type, bytes)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid encoded paged primary key"});
    }
    switch (type) {
    case SqlType::bigint:
        return Value{std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, 0))};
    case SqlType::real:
        return Value{std::bit_cast<double>(get<std::uint64_t>(bytes, 0))};
    case SqlType::text:
        return Value{std::string(text_view(bytes))};
    case SqlType::boolean:
        return Value{bytes.front() == std::byte{1}};
    case SqlType::date:
        return Value{*Date::from_days(std::bit_cast<std::int32_t>(get<std::uint32_t>(bytes, 0)))};
    case SqlType::timestamp:
        return Value{
            *Timestamp::from_microseconds(std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, 0)))};
    case SqlType::decimal:
        return Value{decimal_key(bytes)};
    case SqlType::time:
    case SqlType::time_with_zone:
    case SqlType::timestamp_with_zone:
    case SqlType::year_month_interval:
    case SqlType::day_time_interval:
        return detail::decode_coordinate_value(type,
                                               std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, 0)));
    }
    std::unreachable();
}

/// Charge either the inline key bytes or the fixed overflow witness.
Result<std::size_t> primary_index_key_extent(SqlType type, const Value& value) {
    auto size = primary_key_size(type, value);
    if (!size) {
        return std::unexpected(std::move(size.error()));
    }
    return *size > kMaxInlinePrimaryKeyBytes ? kPrimaryIndexOverflowKeyBytes : *size;
}

/// Normalize both admitted probes and compare their typed key bytes.
Result<std::strong_ordering> compare_primary_keys(SqlType type, const Value& left, const Value& right) {
    std::array<std::byte, kFixedKeyBytes> left_scratch;
    const auto left_bytes = encode_probe(type, left, left_scratch);
    if (!left_bytes) {
        return std::unexpected(left_bytes.error());
    }
    std::array<std::byte, kFixedKeyBytes> right_scratch;
    const auto right_bytes = encode_probe(type, right, right_scratch);
    if (!right_bytes) {
        return std::unexpected(right_bytes.error());
    }
    return compare_keys(type, *left_bytes, *right_bytes);
}

namespace {

/// Borrow TEXT bytes and encode fixed scalars into caller scratch with canonical normalization.
Result<std::span<const std::byte>> encode_probe(SqlType type, const Value& value,
                                                std::span<std::byte, kFixedKeyBytes> scratch) {
    const auto size = primary_key_size(type, value);
    if (!size) {
        return std::unexpected(size.error());
    }
    switch (type) {
    case SqlType::bigint:
        put(scratch, 0, std::bit_cast<std::uint64_t>(std::get<std::int64_t>(value)));
        break;
    case SqlType::real: {
        const auto number = std::get<double>(value);
        put(scratch, 0, std::bit_cast<std::uint64_t>(number == 0.0 ? 0.0 : number));
        break;
    }
    case SqlType::text: {
        const auto& text = std::get<std::string>(value);
        return std::as_bytes(std::span(text));
    }
    case SqlType::boolean:
        scratch.front() = std::get<bool>(value) ? std::byte{1} : std::byte{0};
        break;
    case SqlType::date:
        put(scratch, 0, std::bit_cast<std::uint32_t>(std::get<Date>(value).days_since_epoch()));
        break;
    case SqlType::timestamp:
        put(scratch, 0, std::bit_cast<std::uint64_t>(std::get<Timestamp>(value).microseconds_since_epoch()));
        break;
    case SqlType::decimal: {
        const auto& decimal = std::get<Decimal>(value);
        auto coefficient = decimal.coefficient();
        auto scale = decimal.scale();
        while (scale != 0 && coefficient % 10 == 0) {
            coefficient /= 10;
            --scale;
        }
        put(scratch, 0, std::bit_cast<std::uint64_t>(coefficient));
        put(scratch, 8, scale);
        break;
    }
    case SqlType::time:
    case SqlType::time_with_zone:
    case SqlType::timestamp_with_zone:
    case SqlType::year_month_interval:
    case SqlType::day_time_interval:
        put(scratch, 0, std::bit_cast<std::uint64_t>(detail::coordinate_value(type, value)));
        break;
    }
    return scratch.first(*size);
}

/// Compare canonical keys through their signed, numeric or byte ordering.
std::strong_ordering compare_keys(SqlType type, std::span<const std::byte> left,
                                  std::span<const std::byte> right) noexcept {
    switch (type) {
    case SqlType::bigint:
        return std::bit_cast<std::int64_t>(get<std::uint64_t>(left, 0)) <=>
               std::bit_cast<std::int64_t>(get<std::uint64_t>(right, 0));
    case SqlType::real:
        return real_order(std::bit_cast<double>(get<std::uint64_t>(left, 0)),
                          std::bit_cast<double>(get<std::uint64_t>(right, 0)));
    case SqlType::text:
        return text_view(left) <=> text_view(right);
    case SqlType::boolean:
        return left.front() <=> right.front();
    case SqlType::date:
        return std::bit_cast<std::int32_t>(get<std::uint32_t>(left, 0)) <=>
               std::bit_cast<std::int32_t>(get<std::uint32_t>(right, 0));
    case SqlType::timestamp:
    case SqlType::time:
    case SqlType::time_with_zone:
    case SqlType::timestamp_with_zone:
    case SqlType::year_month_interval:
    case SqlType::day_time_interval:
        return std::bit_cast<std::int64_t>(get<std::uint64_t>(left, 0)) <=>
               std::bit_cast<std::int64_t>(get<std::uint64_t>(right, 0));
    case SqlType::decimal:
        return decimal_key(left) <=> decimal_key(right);
    }
    std::unreachable();
}

BigintPairKey decode_pair(std::span<const std::byte> bytes) noexcept {
    return {std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, 0)),
            std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, sizeof(std::int64_t)))};
}

bool valid_bound_key(PrimaryIndexBinding binding, std::span<const std::byte> bytes) noexcept {
    return binding.second_key_column ? bytes.size() == kBigintPairKeyBytes
                                     : valid_key_bytes(binding.key_type, bytes);
}

std::strong_ordering compare_bound_keys(PrimaryIndexBinding binding, std::span<const std::byte> left,
                                        std::span<const std::byte> right) noexcept {
    return binding.second_key_column ? decode_pair(left) <=> decode_pair(right)
                                     : compare_keys(binding.key_type, left, right);
}

/// Validate inline bytes or the external key witness while keeping the modes disjoint.
bool valid_key_view(PrimaryIndexKeyView key, PrimaryIndexBinding binding) noexcept {
    if (key.external) {
        return key.inline_bytes.empty() && !binding.second_key_column &&
               valid_external(*key.external, binding.key_type);
    }
    return valid_bound_key(binding, key.inline_bytes);
}

class TextKeyReader {
  public:
    /// Retain the key and snapshot reader, loading overflow pages only when needed.
    TextKeyReader(PrimaryIndexKeyView key, Identity identity, PrimaryIndexBinding binding,
                  const PrimaryIndexPageReader& reader) noexcept
        : key_(key), identity_(identity), binding_(binding), reader_(reader) {}

    TextKeyReader(const TextKeyReader&) = delete;
    TextKeyReader& operator=(const TextKeyReader&) = delete;

    /// Report the logical length without fetching an external key.
    [[nodiscard]] std::size_t size() const noexcept {
        return key_.external ? key_.external->logical_size : key_.inline_bytes.size();
    }

    /// Borrow inline bytes or open the overflow index and load the requested chunk.
    [[nodiscard]] Result<std::span<const std::byte>> part_at(std::size_t offset) {
        if (!key_.external) {
            return key_.inline_bytes.subspan(offset);
        }
        if (!index_) {
            auto opened = open_overflow(*key_.external, identity_, binding_, index_image_, reader_);
            if (!opened) {
                return std::unexpected(std::move(opened.error()));
            }
            index_ = *opened;
        }
        const auto ordinal = static_cast<std::uint32_t>(offset / kOverflowChunkBytes);
        const auto ref = index_->chunk(ordinal);
        if (!ref) {
            return std::unexpected(Error{ErrorCode::corruption, "missing paged primary index key chunk"});
        }
        if (auto read = reader_(*ref, PageKind::overflow_chunk, chunk_image_); !read) {
            return std::unexpected(std::move(read.error()));
        }
        auto bytes = decode_overflow_chunk(chunk_image_, *ref, identity_, index_->owner(), ordinal);
        if (!bytes) {
            return std::unexpected(std::move(bytes.error()));
        }
        return bytes->subspan(offset % kOverflowChunkBytes);
    }

  private:
    PrimaryIndexKeyView key_;
    Identity identity_;
    PrimaryIndexBinding binding_;
    const PrimaryIndexPageReader& reader_;
    PageImage index_image_;
    PageImage chunk_image_;
    std::optional<OverflowIndexView> index_;
};

/// Compare admitted TEXT fragments incrementally, breaking equal prefixes by logical length.
Result<std::strong_ordering> compare_external(PrimaryIndexKeyView left, PrimaryIndexKeyView right,
                                              Identity identity, PrimaryIndexBinding binding,
                                              const PrimaryIndexPageReader& reader) {
    if (!reader || identity == Identity{}) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "paged index key requires a snapshot reader"});
    }
    if (left.external && left.external == right.external) {
        return std::strong_ordering::equal;
    }
    TextKeyReader left_reader(left, identity, binding, reader);
    TextKeyReader right_reader(right, identity, binding, reader);
    const auto shared = std::min(left_reader.size(), right_reader.size());
    for (std::size_t offset = 0; offset < shared;) {
        const auto lhs = left_reader.part_at(offset);
        if (!lhs) {
            return std::unexpected(lhs.error());
        }
        const auto rhs = right_reader.part_at(offset);
        if (!rhs) {
            return std::unexpected(rhs.error());
        }
        const auto bytes = std::min(lhs->size(), rhs->size());
        const auto order = text_view(lhs->first(bytes)) <=> text_view(rhs->first(bytes));
        if (order != 0) {
            return order;
        }
        offset += bytes;
    }
    return left_reader.size() <=> right_reader.size();
}

} // namespace

/// Materialize a checked key into bounded owning storage for the caller.
Result<Value> read_primary_index_key(PrimaryIndexKeyView key, Identity identity, PrimaryIndexBinding binding,
                                     const PrimaryIndexPageReader& reader) try {
    if (!valid_binding(binding) || binding.second_key_column || !valid_key_view(key, binding)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged primary index key descriptor"});
    }
    if (!key.external) {
        return decode_primary_key(binding.key_type, key.inline_bytes);
    }
    if (!reader || identity == Identity{}) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "paged index key requires a snapshot reader"});
    }
    PageImage scratch;
    const auto index = open_overflow(*key.external, identity, binding, scratch, reader);
    if (!index) {
        return std::unexpected(index.error());
    }
    std::string text(key.external->logical_size, '\0');
    if (auto read = read_overflow_into(*index, 0, std::as_writable_bytes(std::span(text)), reader); !read) {
        return std::unexpected(std::move(read.error()));
    }
    return Value{std::move(text)};
} catch (const std::bad_alloc&) {

    return glifistore::detail::failure_with_optional_text(ErrorCode::limit,
                                                          "cannot allocate paged primary index key");
}

/// Admit both key shapes and choose inline comparison or streamed overflow.
Result<std::strong_ordering> compare_primary_index_keys(PrimaryIndexKeyView left, PrimaryIndexKeyView right,
                                                        Identity identity, PrimaryIndexBinding binding,
                                                        const PrimaryIndexPageReader& reader) {
    if (!valid_binding(binding) || !valid_key_view(left, binding) || !valid_key_view(right, binding)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged primary index key descriptor"});
    }
    if (!left.external && !right.external) {
        return compare_bound_keys(binding, left.inline_bytes, right.inline_bytes);
    }
    return compare_external(left, right, identity, binding, reader);
}

/// Verify index identity, ownership, packing and key order before exposing slots.
Result<PrimaryIndexView> PrimaryIndexView::open(std::span<const std::byte> page, PageRef ref,
                                                Identity identity, PrimaryIndexBinding binding,
                                                const PrimaryIndexPageReader& reader) {
    if (!valid_binding(binding)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index binding"});
    }
    const auto header = decode_page(page);
    if (!header) {
        return std::unexpected(header.error());
    }
    if (header->kind != PageKind::index || header->ref != ref || header->identity != identity ||
        header->payload_size < kPrimaryIndexHeaderBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "paged primary index envelope does not match"});
    }
    return open_body(page.subspan(kPageHeaderBytes, header->payload_size), ref, identity, binding, reader);
}

Result<PrimaryIndexView> PrimaryIndexView::open_body(std::span<const std::byte> body, PageRef ref,
                                                     Identity identity, PrimaryIndexBinding binding,
                                                     const PrimaryIndexPageReader& reader) {
    if (!valid_binding(binding)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index binding"});
    }
    if (body.size() < kPrimaryIndexHeaderBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "paged primary index envelope does not match"});
    }
    const auto count = get<std::uint16_t>(body, 16);
    const auto height = get<std::uint8_t>(body, 18);
    const auto version = get<std::uint16_t>(body, 20);
    const auto column = get<std::uint16_t>(body, 22);
    const auto external_keys = version == kExternalVersion;
    const auto pair = binding.second_key_column.has_value();
    const auto valid_mode =
        pair ? version == kPairVersion && column == 2
             : (version == kInlineVersion && column == 0) ||
                   (external_keys && binding.key_type == SqlType::text && column == binding.key_column);
    const auto slot_bytes = height == 0 ? kPrimaryIndexLeafSlotBytes : kPrimaryIndexBranchSlotBytes;
    if (get<std::uint64_t>(body, 0) != binding.table_id ||
        get<std::uint64_t>(body, 8) != binding.schema_version ||
        get<std::uint8_t>(body, 19) != (pair ? kPairTag : type_tag(binding.key_type)) || !valid_mode ||
        height > kMaxPrimaryIndexHeight || count < (height == 0 ? 1U : 2U) ||
        count > (body.size() - kPrimaryIndexHeaderBytes) / slot_bytes) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged primary index header"});
    }
    const PrimaryIndexView view{body, count, height, ref, identity, binding, external_keys};
    if (!pair && binding.key_type == SqlType::bigint && !external_keys &&
        detail::validate_primary_bigint_slots(body, count, height == 0, ref)) {
        return view;
    }
    auto key_offset = kPrimaryIndexHeaderBytes + count * slot_bytes;
    PrimaryIndexKeyView previous;
    bool found_external{};
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        const auto offset = view.slot(ordinal);
        const auto length = get<std::uint16_t>(body, offset + 2);
        const auto extent = length == kExternalSlot ? kPrimaryIndexOverflowKeyBytes : length;
        if (get<std::uint16_t>(body, offset) != key_offset || extent > body.size() - key_offset) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged primary index slot extent"});
        }
        const auto row = view.row_id(ordinal);
        const auto child_ref = view.child(ordinal);
        if ((row && *row == 0) || (child_ref && !valid_child(ref, *child_ref))) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged primary index slot target"});
        }
        const auto key = length == kExternalSlot ? PrimaryIndexKeyView{{}, get_external(body, key_offset)}
                                                 : PrimaryIndexKeyView{body.subspan(key_offset, length)};
        if (key.external) {
            if (!external_keys ||
                !valid_external_slot(*key.external, binding.key_type, ref, row, child_ref)) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "invalid paged primary index external slot"});
            }
            if (!reader) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "paged index node requires a reader"});
            }
            found_external = true;
        } else if (length > kMaxInlinePrimaryKeyBytes || !valid_bound_key(binding, key.inline_bytes)) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged primary index key value"});
        }
        if (ordinal != 0) {
            Result<std::strong_ordering> order =
                previous.external || key.external ? compare_external(previous, key, identity, binding, reader)
                                                  : Result<std::strong_ordering>{compare_bound_keys(
                                                        binding, previous.inline_bytes, key.inline_bytes)};
            if (!order) {
                return std::unexpected(std::move(order.error()));
            }
            if (*order >= 0) {
                return std::unexpected(Error{ErrorCode::corruption, "invalid paged primary index key order"});
            }
        }
        previous = key;
        key_offset += extent;
    }
    if (key_offset != body.size() || external_keys != found_external) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged primary index trailing bytes"});
    }
    return view;
}

/// Borrow the fixed directory cell at an admitted position.
std::size_t PrimaryIndexView::slot(std::size_t ordinal) const noexcept {
    const auto slot_bytes = height_ == 0 ? kPrimaryIndexLeafSlotBytes : kPrimaryIndexBranchSlotBytes;
    return kPrimaryIndexHeaderBytes + ordinal * slot_bytes;
}

/// Return an inline span or a qualified external key witness.
PrimaryIndexKeyView PrimaryIndexView::key(std::size_t ordinal) const noexcept {
    if (binding_.key_type == SqlType::bigint && !binding_.second_key_column) {
        const auto key_offset = slot(count_) + ordinal * sizeof(std::int64_t);
        return {body_.subspan(key_offset, sizeof(std::int64_t))};
    }
    const auto offset = slot(ordinal);
    const auto key_offset = get<std::uint16_t>(body_, offset);
    const auto length = get<std::uint16_t>(body_, offset + 2);
    if (length == kExternalSlot) {
        return {{}, get_external(body_, key_offset)};
    }
    return {body_.subspan(key_offset, length)};
}

/// Read the row identifier only for an admitted leaf slot.
std::optional<std::uint64_t> PrimaryIndexView::row_id(std::size_t ordinal) const noexcept {
    if (height_ != 0 || ordinal >= count_) {
        return std::nullopt;
    }
    return get<std::uint64_t>(body_, slot(ordinal) + 4);
}

/// Read the qualified child reference only from a branch slot.
std::optional<PageRef> PrimaryIndexView::child(std::size_t ordinal) const noexcept {
    if (height_ == 0 || ordinal >= count_) {
        return std::nullopt;
    }
    const auto offset = slot(ordinal);
    return PageRef{get<std::uint64_t>(body_, offset + 4), get<std::uint64_t>(body_, offset + 12)};
}

/// Binary-search typed keys and distinguish exact leaf matches from branch routing.
Result<std::optional<std::size_t>> PrimaryIndexView::locate(std::span<const std::byte> probe,
                                                            const PrimaryIndexPageReader& reader) const {
    if (!valid_bound_key(binding_, probe)) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged primary index encoded probe"});
    }
    const auto leaf = height_ == 0;
    if (binding_.key_type == SqlType::bigint && !binding_.second_key_column) {
        // Every checked BIGINT node has exactly eight contiguous bytes per key.
        // The fixed geometry avoids rereading slot offsets or dispatching a type
        // comparison at each step of the search.
        const auto key_offset = kPrimaryIndexHeaderBytes +
                                count_ * (leaf ? kPrimaryIndexLeafSlotBytes : kPrimaryIndexBranchSlotBytes);
        const auto value = std::bit_cast<std::int64_t>(get<std::uint64_t>(probe, 0));
        const auto key_at = [&](std::size_t ordinal) {
            return std::bit_cast<std::int64_t>(
                get<std::uint64_t>(body_, key_offset + ordinal * sizeof(value)));
        };
        const auto boundary = partition_ordinal(count_, [&](std::size_t ordinal) {
            return leaf ? key_at(ordinal) < value : key_at(ordinal) <= value;
        });
        if (!leaf) {
            return boundary == 0 ? std::nullopt : std::optional{boundary - 1};
        }
        return boundary != count_ && key_at(boundary) == value ? std::optional{boundary} : std::nullopt;
    }
    if (!external_keys_) {
        const auto boundary = partition_ordinal(count_, [&](std::size_t ordinal) {
            const auto order = compare_bound_keys(binding_, key(ordinal).inline_bytes, probe);
            return leaf ? order < 0 : order <= 0;
        });
        if (!leaf) {
            return boundary == 0 ? std::nullopt : std::optional{boundary - 1};
        }
        if (boundary == count_ || compare_bound_keys(binding_, key(boundary).inline_bytes, probe) != 0) {
            return std::nullopt;
        }
        return boundary;
    }
    if (!reader) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "paged index node requires a reader"});
    }

    std::size_t first = 0;
    auto end = count_;
    while (first < end) {
        const auto middle = first + (end - first) / 2;
        const auto order = compare_primary_index_keys(key(middle), {probe}, identity_, binding_, reader);
        if (!order) {
            return std::unexpected(order.error());
        }
        if (leaf && *order == 0) {
            return middle;
        }
        if (*order <= 0) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return leaf || first == 0 ? std::nullopt : std::optional{first - 1};
}

namespace {

/// Copy inline fence bytes that would otherwise expire after the next page read.
PrimaryIndexKeyView retain_key(PrimaryIndexKeyView key, std::span<std::byte> scratch) noexcept {
    if (!key.external) {
        std::ranges::copy(key.inline_bytes, scratch.begin());
        key.inline_bytes = scratch.first(key.inline_bytes.size());
    }
    return key;
}

/// Check the child minimum and last key against its inherited fences.
Result<bool> matches_edge(const PrimaryIndexView& node, Identity identity, PrimaryIndexBinding binding,
                          const std::optional<PrimaryIndexKeyView>& lower,
                          const std::optional<PrimaryIndexKeyView>& upper,
                          const PrimaryIndexPageReader& reader) {
    if (lower) {
        auto order = compare_primary_index_keys(node.key(0), *lower, identity, binding, reader);
        if (!order) {
            return std::unexpected(std::move(order.error()));
        }
        if (*order != 0) {
            return false;
        }
    }
    if (upper) {
        auto order = compare_primary_index_keys(node.key(node.size() - 1), *upper, identity, binding, reader);
        if (!order) {
            return std::unexpected(std::move(order.error()));
        }
        return *order < 0;
    }
    return true;
}

} // namespace

/// Follow checked branch links and heights, returning the exact leaf match if present.
namespace {

Result<std::optional<std::uint64_t>>
lookup_encoded(PageRef root, Identity identity, PrimaryIndexBinding binding, std::span<const std::byte> probe,
               const PrimaryIndexPageReader& reader, const PrimaryIndexNodeReader* open,
               PrimaryIndexPathObservation* path) {
    if (root.is_null()) {
        return std::nullopt;
    }

    const auto walk = [&]<typename Open>(const Open& open_node) -> Result<std::optional<std::uint64_t>>
        requires std::same_as<
            std::invoke_result_t<const Open&, PageRef, PageImage&, const PrimaryIndexPageReader&>,
            Result<PrimaryIndexView>>
    {
        PageImage scratch;
        std::array<std::byte, kMaxInlinePrimaryKeyBytes> lower_storage;
        std::array<std::byte, kMaxInlinePrimaryKeyBytes> upper_storage;
        std::optional<PrimaryIndexKeyView> lower;
        std::optional<PrimaryIndexKeyView> upper;
        std::optional<std::uint8_t> expected_height;
        auto current = root;
        for (std::size_t depth = 0; depth <= kMaxPrimaryIndexHeight; ++depth) {
            const auto node = open_node(current, scratch, reader);
            if (!node) {
                return std::unexpected(node.error());
            }
            if (!node->matches(current, identity, binding)) {
                return page_error(ErrorCode::corruption, "paged primary index envelope does not match");
            }
            if (expected_height && node->height() != *expected_height) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged primary index height does not match"});
            }
            if (auto matches = matches_edge(*node, identity, binding, lower, upper, reader); !matches) {
                return std::unexpected(std::move(matches.error()));
            } else if (!*matches) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged primary index edge does not match"});
            }
            const auto position = node->locate(probe, reader);
            if (!position) {
                return std::unexpected(position.error());
            }
            if (!*position) {
                return std::nullopt;
            }
            const auto ordinal = **position;
            if (path) {
                path->slots[depth] = {current, ordinal, node->size()};
                path->size = depth + 1;
            }
            if (node->height() == 0) {
                return node->row_id(ordinal);
            }

            current = *node->child(ordinal);
            lower = retain_key(node->key(ordinal), lower_storage);
            if (ordinal + 1 < node->size()) {
                upper = retain_key(node->key(ordinal + 1), upper_storage);
            }
            expected_height = static_cast<std::uint8_t>(node->height() - 1);
        }
        return std::unexpected(Error{ErrorCode::corruption, "paged primary index height exceeded"});
    };
    if (open) {
        return walk(*open);
    }
    return walk([&](PageRef ref, PageImage& scratch,
                    const PrimaryIndexPageReader& page_reader) -> Result<PrimaryIndexView> {
        if (auto loaded = page_reader(ref, PageKind::index, scratch); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return PrimaryIndexView::open(scratch, ref, identity, binding, page_reader);
    });
}

} // namespace

Result<std::optional<std::uint64_t>>
primary_index_detail::lookup(PageRef root, Identity identity, PrimaryIndexBinding binding, const Value& key,
                             const PrimaryIndexPageReader& reader, const PrimaryIndexNodeReader* open,
                             PrimaryIndexPathObservation* path) {
    if (path) {
        path->size = 0;
    }
    if (identity == Identity{} || !valid_binding(binding) || binding.second_key_column || !reader ||
        root.id > kMaxPageId || (root.id == 0) != (root.birth == 0)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index lookup"});
    }
    std::array<std::byte, kFixedKeyBytes> fixed_key;
    const auto probe = encode_probe(binding.key_type, key, fixed_key);
    if (!probe) {
        return std::unexpected(probe.error());
    }
    return lookup_encoded(root, identity, binding, *probe, reader, open, path);
}

Result<std::optional<std::uint64_t>>
primary_index_detail::lookup_pair(PageRef root, Identity identity, PrimaryIndexBinding binding,
                                  BigintPairKey key, const PrimaryIndexPageReader& reader,
                                  const PrimaryIndexNodeReader* open, PrimaryIndexPathObservation* path) {
    if (path) {
        path->size = 0;
    }
    if (identity == Identity{} || !valid_binding(binding) || !binding.second_key_column || !reader ||
        root.id > kMaxPageId || (root.id == 0) != (root.birth == 0)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged primary index lookup"});
    }
    std::array<std::byte, kBigintPairKeyBytes> probe;
    put(probe, 0, std::bit_cast<std::uint64_t>(key[0]));
    put(probe, sizeof(std::int64_t), std::bit_cast<std::uint64_t>(key[1]));
    return lookup_encoded(root, identity, binding, probe, reader, open, path);
}

std::optional<PrimaryIndexBinding> bigint_pair_index_binding(std::uint64_t table, std::uint64_t schema,
                                                             std::span<const Column> columns,
                                                             std::span<const std::size_t> key) noexcept {
    if (key.size() != 2 || key[0] == key[1] || !std::ranges::all_of(key, [&](std::size_t column) {
            return column < columns.size() && column < kMaxRowValueColumns &&
                   columns[column].type == SqlType::bigint && !columns[column].nullable;
        })) {
        return std::nullopt;
    }
    PrimaryIndexBinding binding{table, schema, SqlType::bigint, static_cast<std::uint32_t>(key[0]),
                                static_cast<std::uint32_t>(key[1])};
    return valid_binding(binding) ? std::optional{binding} : std::nullopt;
}

Result<BigintPairKey> read_bigint_pair_key(PrimaryIndexKeyView key) {
    if (key.external || key.inline_bytes.size() != kBigintPairKeyBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged primary pair key"});
    }
    return decode_pair(key.inline_bytes);
}

/// Encode sorted typed entries at leaf height with row references.
Result<PageImage> encode_primary_index_leaf(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                                            std::span<const PrimaryIndexEntry> entries) {
    return encode_node(ref, identity, binding, 0, entries);
}

/// Encode branch minima and qualified child links at the supplied height.
Result<PageImage> encode_primary_index_branch(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                                              std::uint8_t height,
                                              std::span<const PrimaryIndexChild> children) {
    if (height == 0 || height > kMaxPrimaryIndexHeight) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged primary index branch height"});
    }
    return encode_node(ref, identity, binding, height, children);
}

Result<PageImage> encode_bigint_primary_index_leaf(PageRef ref, Identity identity,
                                                   PrimaryIndexBinding binding,
                                                   std::span<const BigintPrimaryIndexEntry> entries) {
    return encode_bigint_node(ref, identity, binding, 0, entries);
}

Result<PageImage> encode_bigint_primary_index_branch(PageRef ref, Identity identity,
                                                     PrimaryIndexBinding binding, std::uint8_t height,
                                                     std::span<const BigintPrimaryIndexChild> children) {
    if (height == 0 || height > kMaxPrimaryIndexHeight) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged primary index branch height"});
    }
    return encode_bigint_node(ref, identity, binding, height, children);
}

Result<PageImage> encode_bigint_pair_index_leaf(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                                                std::span<const BigintPairIndexEntry> entries) {
    return encode_bigint_node(ref, identity, binding, 0, entries);
}

Result<PageImage> encode_bigint_pair_index_branch(PageRef ref, Identity identity, PrimaryIndexBinding binding,
                                                  std::uint8_t height,
                                                  std::span<const BigintPairIndexChild> children) {
    if (height == 0 || height > kMaxPrimaryIndexHeight) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged primary index branch height"});
    }
    return encode_bigint_node(ref, identity, binding, height, children);
}

} // namespace glifistore::storage::paged
