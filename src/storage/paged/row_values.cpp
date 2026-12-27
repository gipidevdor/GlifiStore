// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/row_values.hpp"

#include "storage/paged/inline_bigint_tags.hpp"
#include "storage/paged/wire_fields.hpp"
#include "storage/scalar_codec.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstring>
#include <limits>
#include <new>
#include <utility>

namespace glifistore::storage::paged {
namespace {

constexpr std::array kMagic{std::byte{'G'}, std::byte{'R'}, std::byte{'C'}, std::byte{'3'}};
constexpr std::size_t kRecordPrefixBytes = 8;
constexpr std::size_t kDescriptorBytes = 24;
constexpr std::size_t kTextPrefixBytes = 4;
static_assert(kMaxInlineRowValueStreamBytes + kRecordPrefixBytes == kMaxInlineRowBytes);

enum class Tag : std::uint8_t {
    null = 0,
    bigint = 1,
    real = 2,
    text = 3,
    boolean = 4,
    overflow = 5,
    date = 6,
    timestamp = 7,
    decimal = 8,
    time = 9,
    time_with_zone = 10,
    timestamp_with_zone = 11,
    year_month_interval = 12,
    day_time_interval = 13,
    contiguous_overflow = 14,
};

/// Return the tagged width and exclude only the variable inline TEXT bytes.
constexpr std::size_t fixed_cell_bytes(Tag tag) noexcept {
    constexpr std::array<std::size_t, 15> widths{
        1, 9, 9, 1 + kTextPrefixBytes, 2, 1 + kDescriptorBytes, 5, 9, 10, 9, 9,
        9, 9, 9, 1 + kDescriptorBytes};
    static_assert(widths.size() == std::to_underlying(Tag::contiguous_overflow) + 1U);
    return widths[std::to_underlying(tag)];
}

static_assert(fixed_cell_bytes(Tag::text) + kInlineTextBytes >= fixed_cell_bytes(Tag::overflow));
static_assert(kInlineBigintCellBytes == fixed_cell_bytes(Tag::bigint));
static_assert(kInlineBigintCellTag == std::to_underlying(Tag::bigint));
static_assert(inline_bigint_row_extent(1) == kRecordPrefixBytes + fixed_cell_bytes(Tag::bigint));

/// Only used after schema admission. Tag 5 remains reserved for overflow TEXT.
Tag scalar_tag(SqlType type) noexcept {
    switch (type) {
    case SqlType::bigint:
        return Tag::bigint;
    case SqlType::real:
        return Tag::real;
    case SqlType::text:
        return Tag::text;
    case SqlType::boolean:
        return Tag::boolean;
    case SqlType::date:
        return Tag::date;
    case SqlType::timestamp:
        return Tag::timestamp;
    case SqlType::decimal:
        return Tag::decimal;
    case SqlType::time:
        return Tag::time;
    case SqlType::time_with_zone:
        return Tag::time_with_zone;
    case SqlType::timestamp_with_zone:
        return Tag::timestamp_with_zone;
    case SqlType::year_month_interval:
        return Tag::year_month_interval;
    case SqlType::day_time_interval:
        return Tag::day_time_interval;
    }
    std::unreachable();
}

/// Select the null tag or canonical scalar tag for an admitted value.
Tag scalar_tag(const Value& value, SqlType type) noexcept {
    return std::holds_alternative<std::monostate>(value) ? Tag::null : scalar_tag(type);
}

struct Descriptor {
    std::uint64_t length;
    PageRef ref;
};

using wire_fields::get;
using wire_fields::put;

/// Write the canonical signed bits in the generic BIGINT field.
void put_bigint(std::span<std::byte> bytes, std::int64_t value) noexcept {
    put(bytes, std::bit_cast<std::uint64_t>(value));
}

/// Require a nonzero page address and birth within the wire domain.
bool valid_ref(PageRef ref) noexcept {
    return ref.id > 0 && ref.id <= kMaxPageId && ref.birth > 0;
}

/// Check the exact common record carrier before using any payload bytes.
bool valid_record_prefix(std::span<const std::byte> record) noexcept {
    if (record.size() <= kRecordPrefixBytes || record.size() > kMaxInlineRowBytes ||
        !std::ranges::equal(record.first(kMagic.size()), kMagic)) {
        return false;
    }
    if (record[4] == std::byte{3}) {
        return record[7] == std::byte{0};
    }
    return record[4] <= std::byte{2} &&
           std::ranges::all_of(record.subspan(5, 3), [](std::byte value) { return value == std::byte{0}; });
}

/// Compare the complete compact prefix as one unaligned little-endian field.
constexpr auto kCompactPrefix = [] {
    std::array<std::byte, kRecordPrefixBytes> bytes{};
    std::ranges::copy(kMagic, bytes.begin());
    bytes[4] = std::byte{2};
    return core::read_le<std::uint64_t>(bytes);
}();

/// The admitted caller has already checked the complete compact extent.
bool compact_prefix(std::span<const std::byte> record) noexcept {
    return get<std::uint64_t>(record, 0) == kCompactPrefix;
}

/// Check the logical tagged-stream allowance independently from the compact physical extent.
std::span<const std::byte> compact_bigint_stream(std::span<const std::byte> record, std::size_t columns,
                                                 std::size_t byte_budget) noexcept {
    const auto extent = compact_bigint_row_extent(columns);
    if (extent == 0 || record.size() != extent || columns * kInlineBigintCellBytes > byte_budget ||
        !compact_prefix(record)) {
        return {};
    }
    return record.subspan(kRecordPrefixBytes);
}

std::int64_t compact_bigint_at(std::span<const std::byte> cells, std::size_t column) noexcept {
    return std::bit_cast<std::int32_t>(get<std::uint32_t>(cells, column * sizeof(std::uint32_t)));
}

/// A checked narrow lane sequence and its optional full signed exception.
struct NarrowBigintStream {
    std::span<const std::byte> lanes;
    detail::ExceptionalBigintLane exceptional;

    [[nodiscard]] std::int64_t at(std::size_t column) const noexcept {
        if (column + 1 == exceptional.ordinal) {
            return exceptional.value;
        }
        return std::bit_cast<std::int16_t>(get<std::uint16_t>(lanes, column * sizeof(std::uint16_t)));
    }
};

/// Validate the complete narrow carrier before exposing any fixed ordinal.
std::optional<NarrowBigintStream> narrow_bigint_stream(std::span<const std::byte> record, std::size_t columns,
                                                       std::size_t byte_budget) noexcept {
    if (record.size() <= kRecordPrefixBytes || record[4] != std::byte{3} ||
        narrow_bigint_row_extent(columns, false) == 0 || columns * kInlineBigintCellBytes > byte_budget ||
        !valid_record_prefix(record)) {
        return std::nullopt;
    }
    const auto ordinal = static_cast<std::size_t>(get<std::uint16_t>(record, 5));
    if (ordinal > columns || record.size() != narrow_bigint_row_extent(columns, ordinal != 0)) {
        return std::nullopt;
    }
    const auto lanes = record.subspan(kRecordPrefixBytes, columns * sizeof(std::uint16_t));
    detail::ExceptionalBigintLane exceptional;
    if (ordinal != 0) {
        const auto value =
            std::bit_cast<std::int64_t>(get<std::uint64_t>(record, kRecordPrefixBytes + lanes.size()));
        if (get<std::uint16_t>(lanes, (ordinal - 1) * sizeof(std::uint16_t)) != 0 ||
            std::in_range<std::int16_t>(value)) {
            return std::nullopt;
        }
        exceptional = {ordinal, value};
    }
    return NarrowBigintStream{lanes, exceptional};
}

bool compact_bigint_schema(std::span<const Column> schema) noexcept {
    return std::ranges::all_of(
        schema, [](const Column& column) { return column.type == SqlType::bigint && !column.nullable; });
}

/// Return an admitted fixed-width stream, whose nonempty extent carries at least one complete cell.
std::span<const std::byte> inline_bigint_stream(std::span<const std::byte> record, std::size_t columns,
                                                std::size_t byte_budget) noexcept {
    const auto extent = inline_bigint_row_extent(columns);
    if (extent == 0 || record.size() != extent || extent - kRecordPrefixBytes > byte_budget ||
        !valid_record_prefix(record) || record[4] != std::byte{0}) {
        return {};
    }
    return record.subspan(kRecordPrefixBytes);
}

/// Reject a self-link and require the child's birth to precede or match its carrier.
bool valid_child(PageRef child, PageRef parent) noexcept {
    return valid_ref(child) && child.id != parent.id && child.birth <= parent.birth;
}

/// Require a bounded schema with valid type modifiers and nonnullable keys.
bool valid_schema(std::span<const Column> schema) noexcept {
    return !schema.empty() && schema.size() <= kMaxRowValueColumns &&
           std::ranges::all_of(schema, [](const Column& column) {
               return detail::valid_column_attribute(column) && (!column.primary_key || !column.nullable);
           });
}

/// Check the global and declared TEXT size limits.
bool valid_text(std::uint64_t size, const Column& column) noexcept {
    return size <= kMaxRowValueTextBytes && (column.max_length == 0 || size <= column.max_length);
}

/// Derive the largest possible stream from the admitted column types and TEXT limits.
std::size_t maximum_stream_bytes(std::span<const Column> schema) noexcept {
    std::size_t total = 0;
    for (const auto& column : schema) {
        const auto tag = scalar_tag(column.type);
        total += fixed_cell_bytes(tag);
        if (tag == Tag::text) {
            // TEXT columns admitting overflow can also encode a longer inline representation.
            total += column.max_length == 0 ? kInlineTextBytes
                                            : std::min<std::size_t>(column.max_length, kInlineTextBytes);
        }
    }
    return total;
}

/// Check nullability, scalar representation and declared value constraints.
bool valid_value(const Value& value, const Column& column) noexcept {
    if (std::holds_alternative<std::monostate>(value)) {
        return column.nullable;
    }
    if (value.index() != static_cast<std::size_t>(column.type) + 1) {
        return false;
    }
    if (const auto* real = std::get_if<double>(&value)) {
        return std::isfinite(*real);
    }
    if (const auto* decimal = std::get_if<Decimal>(&value)) {
        return detail::decimal_matches_column(*decimal, column);
    }
    const auto* text = std::get_if<std::string>(&value);
    return text ? valid_text(text->size(), column)
                : glifistore::detail::matches_temporal_column_modifiers(value, column);
}

/// Write the logical byte extent and both parts of the overflow reference.
void put_descriptor(std::span<std::byte> bytes, const Descriptor& descriptor) noexcept {
    put(bytes, descriptor.length);
    put(bytes.subspan(8), descriptor.ref.id);
    put(bytes.subspan(16), descriptor.ref.birth);
}

/// Decode the checked extent and qualified overflow reference together.
Descriptor get_descriptor(std::span<const std::byte> bytes) noexcept {
    return {get<std::uint64_t>(bytes, 0), {get<std::uint64_t>(bytes, 8), get<std::uint64_t>(bytes, 16)}};
}

/// Report malformed record bytes as a schema corruption.
[[nodiscard]] Error invalid_cell() {
    return {ErrorCode::corruption, "invalid paged row value for schema"};
}

/// Report an extent that exceeds the admitted row byte budget.
[[nodiscard]] Error byte_limit() {
    return {ErrorCode::limit, "paged row values exceed byte budget"};
}

class StreamCursor {
  public:
    /// Borrow the one admitted stream for a forward-only decode.
    explicit StreamCursor(std::span<const std::byte> bytes) noexcept : bytes_(bytes) {}

    /// Measure unread bytes without changing the cursor.
    [[nodiscard]] std::size_t remaining() const noexcept {
        return bytes_.size();
    }

    /// Borrow and advance past an entire field only when it fits.
    [[nodiscard]] std::span<const std::byte> take(std::size_t length) noexcept {
        if (length > bytes_.size()) {
            return {};
        }
        const auto part = bytes_.first(length);
        bytes_ = bytes_.subspan(length);
        return part;
    }

  private:
    std::span<const std::byte> bytes_;
};

/// Bind the exact logical value extent to the delegated reader.
[[nodiscard]] Result<void> load_exact(const RowValueOverflowReader& reader, const Descriptor& descriptor,
                                      OverflowOwner owner, std::span<std::byte> output) {
    if (!reader) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "missing paged row overflow reader"});
    }
    owner.logical_bytes = descriptor.length;
    return reader(descriptor.ref, owner, output);
}

/// Check length and ownership before allocating and copying inline or overflow TEXT.
[[nodiscard]] Result<Value> read_text(StreamCursor& cursor, Tag tag, const Column& column, PageRef row_page,
                                      PageRef carrier, OverflowOwner owner, std::size_t& bytes_left,
                                      const RowValueOverflowReader& reader,
                                      const RowValueOverflowReader& contiguous_reader) {
    std::string result;
    if (tag == Tag::text) {
        const auto prefix = cursor.take(kTextPrefixBytes);
        if (prefix.empty()) {
            return std::unexpected(invalid_cell());
        }
        const auto length = get<std::uint32_t>(prefix, 0);
        if (length > kInlineTextBytes || !valid_text(length, column) || length > cursor.remaining()) {
            return std::unexpected(invalid_cell());
        }
        if (length > bytes_left) {
            return std::unexpected(byte_limit());
        }
        const auto text = cursor.take(length);
        result.resize_and_overwrite(length, [text](char* destination, std::size_t size) noexcept {
            if (size != 0) {
                std::memcpy(destination, text.data(), size);
            }
            return size;
        });
    } else {
        const auto encoded = cursor.take(kDescriptorBytes);
        if (encoded.empty()) {
            return std::unexpected(invalid_cell());
        }
        const auto descriptor = get_descriptor(encoded);
        const bool contiguous = tag == Tag::contiguous_overflow;
        if (descriptor.length <= kInlineTextBytes || !valid_text(descriptor.length, column) ||
            descriptor.ref.id == row_page.id || !valid_child(descriptor.ref, carrier) ||
            (contiguous && (column.primary_key || carrier != row_page ||
                            !valid_contiguous_overflow(descriptor.ref, row_page, descriptor.length)))) {
            return std::unexpected(invalid_cell());
        }
        if (descriptor.length > bytes_left) {
            return std::unexpected(byte_limit());
        }
        result.resize(static_cast<std::size_t>(descriptor.length));
        auto loaded = load_exact(contiguous ? contiguous_reader : reader, descriptor, owner,
                                 std::as_writable_bytes(std::span(result)));
        if (!loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
    }
    bytes_left -= result.size();
    return result;
}

/// Consume the tagged scalar field and check it against the column's type and modifiers.
[[nodiscard]] Result<Value> read_scalar(StreamCursor& cursor, Tag tag, const Column& column) {
    switch (tag) {
    case Tag::null:
        return std::monostate{};
    case Tag::bigint:
    case Tag::real:
    case Tag::timestamp: {
        const auto bytes = cursor.take(8);
        if (bytes.empty()) {
            break;
        }
        const auto bits = get<std::uint64_t>(bytes, 0);
        if (tag == Tag::bigint) {
            return std::bit_cast<std::int64_t>(bits);
        }
        if (tag == Tag::timestamp) {
            if (const auto timestamp = Timestamp::from_microseconds(std::bit_cast<std::int64_t>(bits))) {
                return *timestamp;
            }
            break;
        }
        const auto value = std::bit_cast<double>(bits);
        if (std::isfinite(value)) {
            return value;
        }
        break;
    }
    case Tag::boolean: {
        const auto bytes = cursor.take(1);
        if (!bytes.empty() && bytes.front() <= std::byte{1}) {
            return bytes.front() == std::byte{1};
        }
        break;
    }
    case Tag::date: {
        const auto bytes = cursor.take(4);
        if (!bytes.empty()) {
            if (const auto date =
                    Date::from_days(std::bit_cast<std::int32_t>(get<std::uint32_t>(bytes, 0)))) {
                return *date;
            }
        }
        break;
    }
    case Tag::decimal: {
        const auto bytes = cursor.take(9);
        if (!bytes.empty()) {
            const auto coefficient = std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, 0));
            const auto decimal = Decimal::from_parts(coefficient, get<std::uint8_t>(bytes, 8));
            if (decimal && detail::decimal_matches_column(*decimal, column)) {
                return *decimal;
            }
        }
        break;
    }
    case Tag::time:
    case Tag::time_with_zone:
    case Tag::timestamp_with_zone:
    case Tag::year_month_interval:
    case Tag::day_time_interval: {
        const auto bytes = cursor.take(8);
        if (!bytes.empty()) {
            return detail::decode_coordinate_value(column.type,
                                                   std::bit_cast<std::int64_t>(get<std::uint64_t>(bytes, 0)));
        }
        break;
    }
    case Tag::text:
    case Tag::overflow:
    case Tag::contiguous_overflow:
        break;
    }
    return std::unexpected(invalid_cell());
}

/// Validate values and count their canonical bytes while checking planned overflow references.
template <typename CheckOverflow>
[[nodiscard]] Result<std::size_t> measure_stream(std::span<const Value> values,
                                                 std::span<const Column> schema, std::size_t byte_budget,
                                                 CheckOverflow&& check_overflow) {
    std::size_t total = 0;
    for (std::size_t index = 0; index < values.size(); ++index) {
        const auto& value = values[index];
        if (!valid_value(value, schema[index])) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "paged row value violates schema"});
        }
        const auto tag = scalar_tag(value, schema[index].type);
        auto size = fixed_cell_bytes(tag);
        if (tag == Tag::text) {
            const auto length = std::get<std::string>(value).size();
            if (length <= kInlineTextBytes) {
                size += length;
            } else if (!check_overflow(index)) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row overflow plan"});
            } else {
                size = fixed_cell_bytes(Tag::overflow);
            }
        }
        if (size > byte_budget - total) {
            return std::unexpected(byte_limit());
        }
        total += size;
    }
    return total;
}

/// Stream shape and all references have already been checked by measure_stream.
std::size_t put_value(std::span<std::byte> bytes, const Value& value, SqlType type,
                      std::span<const RowValueOverflow>& refs) {
    const auto tag = scalar_tag(value, type);
    bytes.front() = static_cast<std::byte>(tag);
    const auto payload = bytes.subspan(1);
    switch (tag) {
    case Tag::null:
        return 1;
    case Tag::bigint:
        put_bigint(payload, std::get<std::int64_t>(value));
        return fixed_cell_bytes(Tag::bigint);
    case Tag::real:
        put(payload, std::bit_cast<std::uint64_t>(std::get<double>(value)));
        return 9;
    case Tag::boolean:
        payload.front() = std::byte{std::get<bool>(value)};
        return 2;
    case Tag::date:
        put(payload, std::bit_cast<std::uint32_t>(std::get<Date>(value).days_since_epoch()));
        return 5;
    case Tag::timestamp:
        put(payload, std::bit_cast<std::uint64_t>(std::get<Timestamp>(value).microseconds_since_epoch()));
        return 9;
    case Tag::decimal: {
        const auto& decimal = std::get<Decimal>(value);
        put(payload, std::bit_cast<std::uint64_t>(decimal.coefficient()));
        put(payload.subspan(8), decimal.scale());
        return 10;
    }
    case Tag::time:
    case Tag::time_with_zone:
    case Tag::timestamp_with_zone:
    case Tag::year_month_interval:
    case Tag::day_time_interval:
        put(payload, std::bit_cast<std::uint64_t>(detail::coordinate_value(type, value)));
        return 9;
    case Tag::text: {
        const auto& text = std::get<std::string>(value);
        if (text.size() > kInlineTextBytes) {
            const auto planned = refs.front();
            bytes.front() = static_cast<std::byte>(
                planned.layout == RowOverflowLayout::contiguous ? Tag::contiguous_overflow : Tag::overflow);
            put_descriptor(payload, {text.size(), planned.ref});
            refs = refs.subspan(1);
            return 1 + kDescriptorBytes;
        }
        put(payload, static_cast<std::uint32_t>(text.size()));
        std::ranges::copy(std::as_bytes(std::span(text)), payload.subspan(kTextPrefixBytes).begin());
        return 1 + kTextPrefixBytes + text.size();
    }
    case Tag::overflow:
    case Tag::contiguous_overflow:
        std::unreachable();
    }
    std::unreachable();
}

} // namespace

/// Check schema and arity before counting without constructing output.
[[nodiscard]] Result<std::size_t> measure_row_value_stream(std::span<const Value> values,
                                                           std::span<const Column> schema,
                                                           std::size_t byte_budget) try {
    if (!valid_schema(schema) || values.size() != schema.size()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row value descriptor"});
    }
    return measure_stream(values, schema, byte_budget, [](std::size_t) noexcept { return true; });
} catch (const std::bad_alloc&) {

    return std::unexpected(byte_limit());
}

/// Admit overflow references and placement before emitting the canonical record and stream.
[[nodiscard]] Result<EncodedRowValues> encode_row_values(std::span<const Value> values,
                                                         std::span<const Column> schema, PageRef row_page,
                                                         std::span<const RowValueOverflow> overflow,
                                                         std::optional<PageRef> stream_index,
                                                         std::size_t byte_budget) try {
    if (!valid_ref(row_page) || !valid_schema(schema) || values.size() != schema.size() ||
        overflow.size() > schema.size() || (stream_index && !valid_child(*stream_index, row_page))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row value descriptor"});
    }
    const auto carrier = stream_index.value_or(row_page);
    std::size_t used = 0;
    const auto extent = measure_stream(values, schema, byte_budget, [&](std::size_t index) {
        if (used == overflow.size() || overflow[used].column != index) {
            return false;
        }
        const auto planned = overflow[used++];
        if (planned.layout == RowOverflowLayout::contiguous) {
            return !stream_index && !schema[index].primary_key &&
                   valid_contiguous_overflow(planned.ref, row_page,
                                             std::get<std::string>(values[index]).size());
        }
        return planned.layout == RowOverflowLayout::indexed && planned.ref.id != row_page.id &&
               valid_child(planned.ref, carrier);
    });
    if (!extent) {
        return std::unexpected(extent.error());
    }
    if (used != overflow.size()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "unreferenced paged row overflow plan"});
    }
    const bool external = *extent > kMaxInlineRowValueStreamBytes;
    if (external != stream_index.has_value()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row record placement"});
    }

    EncodedRowValues result;
    result.record.resize(kRecordPrefixBytes + (external ? kDescriptorBytes : *extent));
    std::ranges::copy(kMagic, result.record.begin());
    auto tail = std::span(result.record).subspan(kRecordPrefixBytes);
    if (external) {
        result.record[4] = std::byte{1};
        put_descriptor(tail, {*extent, *stream_index});
        result.external_stream.resize(*extent);
        tail = result.external_stream;
    }
    for (std::size_t index = 0; index < values.size(); ++index) {
        const auto size = put_value(tail, values[index], schema[index].type, overflow);
        tail = tail.subspan(size);
    }
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(byte_limit());
}

/// Write the same canonical record without constructing temporary boxed cells.
[[nodiscard]] Result<std::vector<std::byte>>
encode_inline_bigint_row(std::span<const std::int64_t> values) try {
    const auto extent = inline_bigint_row_extent(values.size());
    if (extent == 0) {
        return page_error(ErrorCode::invalid_argument, "invalid inline BIGINT row extent");
    }
    std::vector<std::byte> record(extent);
    if (auto encoded = encode_inline_bigint_row(values, record); !encoded) {
        return std::unexpected(std::move(encoded.error()));
    }
    return record;
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot allocate inline BIGINT row");
}

/// Initialize the common inline framing before writing the canonical cells.
static std::span<std::byte> inline_bigint_target(std::span<std::byte> record) noexcept {
    std::ranges::copy(kMagic, record.begin());
    std::ranges::fill(record.subspan(kMagic.size(), kRecordPrefixBytes - kMagic.size()), std::byte{0});
    return record.subspan(kRecordPrefixBytes);
}

/// The caller has admitted the exact complete stream extent.
static void write_bigint_cells(std::span<const std::int64_t> values, std::span<std::byte> bytes) noexcept {
    constexpr auto width = fixed_cell_bytes(Tag::bigint);
    for (const auto value : values) {
        bytes.front() = static_cast<std::byte>(Tag::bigint);
        put_bigint(bytes.subspan(1), value);
        bytes = bytes.subspan(width);
    }
}

Result<void> encode_inline_bigint_cells(std::span<const std::int64_t> values,
                                        std::span<std::byte> cells) noexcept {
    if (inline_bigint_row_extent(values.size()) == 0 ||
        cells.size() != values.size() * kInlineBigintCellBytes) {
        return page_error(ErrorCode::invalid_argument, "invalid inline BIGINT cell extent");
    }
    write_bigint_cells(values, cells);
    return {};
}

Result<void> encode_inline_bigint_row(std::span<const std::int64_t> values,
                                      std::span<std::byte> record) noexcept {
    const auto extent = inline_bigint_row_extent(values.size());
    if (extent == 0 || record.size() != extent) {
        return page_error(ErrorCode::invalid_argument, "invalid inline BIGINT row extent");
    }
    write_bigint_cells(values, inline_bigint_target(record));
    return {};
}

std::optional<CheckedInlineBigintStream> CheckedInlineBigintStream::bind(std::span<const std::byte> cells,
                                                                         std::size_t columns) noexcept {
    if (inline_bigint_row_extent(columns) == 0 || cells.size() != columns * kInlineBigintCellBytes ||
        !detail::matches_inline_bigint_tags(cells, static_cast<std::byte>(Tag::bigint))) {
        return std::nullopt;
    }
    return CheckedInlineBigintStream{cells};
}

std::optional<CheckedInlineBigintStream>
CheckedInlineBigintStream::bind_record(std::span<const std::byte> record, std::size_t columns,
                                       std::size_t byte_budget) noexcept {
    return bind(inline_bigint_stream(record, columns, byte_budget), columns);
}

Result<std::int64_t> CheckedInlineBigintStream::at(std::size_t column) const noexcept {
    if (column >= size()) {
        return page_error(ErrorCode::corruption, "inline BIGINT coordinate exceeds its stream");
    }
    return std::bit_cast<std::int64_t>(get<std::uint64_t>(cells_, column * kInlineBigintCellBytes + 1));
}

Result<void> CheckedInlineBigintStream::copy_strided(std::span<std::int64_t> output,
                                                     std::size_t stride) const noexcept {
    if (output.empty() || stride == 0 || (output.size() - 1) / stride != size() - 1 ||
        (output.size() - 1) % stride != 0) {
        return page_error(ErrorCode::invalid_argument, "invalid inline BIGINT strided extent");
    }
    for (std::size_t column = 0; column < size(); ++column) {
        output[column * stride] =
            std::bit_cast<std::int64_t>(get<std::uint64_t>(cells_, column * kInlineBigintCellBytes + 1));
    }
    return {};
}

Result<void> encode_inline_bigint_row(CheckedInlineBigintStream stream,
                                      std::span<std::byte> record) noexcept {
    if (record.size() != inline_bigint_row_extent(stream.size())) {
        return page_error(ErrorCode::invalid_argument, "invalid inline BIGINT row extent");
    }
    std::ranges::copy(stream.cells(), inline_bigint_target(record).begin());
    return {};
}

bool try_encode_compact_bigint_row(std::span<const std::int64_t> values,
                                   std::span<std::byte> record) noexcept {
    const auto extent = compact_bigint_row_extent(values.size());
    if (extent == 0 || record.size() != extent ||
        !detail::encode_compact_bigint_lanes(values, record.subspan(kRecordPrefixBytes))) {
        return false;
    }
    static_cast<void>(inline_bigint_target(record));
    record[4] = std::byte{2};
    return true;
}

bool try_encode_compact_bigint_row(CheckedInlineBigintStream values, std::span<std::byte> record) noexcept {
    const auto extent = compact_bigint_row_extent(values.size());
    if (extent == 0 || record.size() != extent) {
        return false;
    }
    auto output = record.subspan(kRecordPrefixBytes);
    // The source is already checked, with exactly one tagged signed word per column.
    auto cells = values.cells();
    while (!cells.empty()) {
        const auto value = std::bit_cast<std::int64_t>(get<std::uint64_t>(cells, 1));
        if (!std::in_range<std::int32_t>(value)) {
            return false;
        }
        put(output, std::bit_cast<std::uint32_t>(static_cast<std::int32_t>(value)));
        cells = cells.subspan(kInlineBigintCellBytes);
        output = output.subspan(sizeof(std::uint32_t));
    }
    static_cast<void>(inline_bigint_target(record));
    record[4] = std::byte{2};
    return true;
}

/// Share framing and extent settlement across the native and checked tagged strategies.
template <typename Cells>
    requires(std::same_as<Cells, std::span<const std::int64_t>> ||
             std::same_as<Cells, CheckedInlineBigintStream>)
static std::size_t prepare_narrow_bigint_row(Cells values, std::span<std::byte> scratch) noexcept {
    const auto capacity = narrow_bigint_row_extent(values.size(), true);
    if (capacity == 0 || scratch.size() != capacity) {
        return 0;
    }
    const auto lanes = scratch.subspan(kRecordPrefixBytes, values.size() * sizeof(std::uint16_t));
    std::optional<detail::ExceptionalBigintLane> exceptional;
    if constexpr (std::same_as<Cells, std::span<const std::int64_t>>) {
        exceptional = detail::encode_narrow_bigint_lanes(values, lanes);
    } else {
        exceptional = detail::encode_narrow_bigint_tagged_lanes(values.cells(), lanes);
    }
    if (!exceptional) {
        return 0;
    }
    static_assert(kMaxInlineBigintRowColumns <= std::numeric_limits<std::uint16_t>::max());
    static_cast<void>(inline_bigint_target(scratch));
    scratch[4] = std::byte{3};
    put(scratch, 5, static_cast<std::uint16_t>(exceptional->ordinal));
    if (exceptional->ordinal != 0) {
        put(scratch, kRecordPrefixBytes + lanes.size(), std::bit_cast<std::uint64_t>(exceptional->value));
    }
    return narrow_bigint_row_extent(values.size(), exceptional->ordinal != 0);
}

std::size_t try_encode_narrow_bigint_row(std::span<const std::int64_t> values,
                                         std::span<std::byte> scratch) noexcept {
    return prepare_narrow_bigint_row(values, scratch);
}

std::size_t try_encode_narrow_bigint_row(CheckedInlineBigintStream values,
                                         std::span<std::byte> scratch) noexcept {
    return prepare_narrow_bigint_row(values, scratch);
}

bool matches_expected_row_record(std::span<const std::byte> record, std::span<const std::byte> expected,
                                 std::span<const Column> schema) noexcept {
    if (std::ranges::equal(record, expected)) {
        return true;
    }
    constexpr auto budget = kMaxInlineRowValueStreamBytes;
    const auto columns = schema.size();
    const auto compact = compact_bigint_stream(record, columns, budget);
    const auto narrow = narrow_bigint_stream(record, columns, budget);
    const auto tagged = CheckedInlineBigintStream::bind_record(expected, columns, budget);
    if ((compact.empty() && !narrow) || !tagged || !compact_bigint_schema(schema)) {
        return false;
    }
    for (std::size_t column = 0; column < columns; ++column) {
        const auto actual = narrow ? narrow->at(column) : compact_bigint_at(compact, column);
        if (actual != std::bit_cast<std::int64_t>(
                          get<std::uint64_t>(tagged->cells(), column * kInlineBigintCellBytes + 1))) {
            return false;
        }
    }
    return true;
}

bool decode_inline_bigint_row(std::span<const std::byte> record, std::span<std::int64_t> values,
                              std::size_t byte_budget) noexcept {
    if (const auto compact = compact_bigint_stream(record, values.size(), byte_budget); !compact.empty()) {
        return detail::decode_compact_bigint_lanes(compact, values);
    }
    if (const auto narrow = narrow_bigint_stream(record, values.size(), byte_budget)) {
        if (!detail::decode_narrow_bigint_lanes(narrow->lanes, values)) {
            return false;
        }
        if (narrow->exceptional.ordinal != 0) {
            values[narrow->exceptional.ordinal - 1] = narrow->exceptional.value;
        }
        return true;
    }
    auto encoded = inline_bigint_stream(record, values.size(), byte_budget);
    if (encoded.empty()) {
        return false;
    }
    for (auto& value : values) {
        if (encoded.front() != static_cast<std::byte>(Tag::bigint)) {
            return false;
        }
        value = std::bit_cast<std::int64_t>(get<std::uint64_t>(encoded, 1));
        encoded = encoded.subspan(kInlineBigintCellBytes);
    }
    return true;
}

namespace {

/// Both callers admit shape and ordinals before reaching the physical carrier.
template <std::size_t Keys>
bool project_checked_ordinals(std::span<const std::byte> record, std::size_t columns,
                              std::span<const std::size_t, Keys> ordinals,
                              std::span<std::int64_t, Keys> values, std::size_t byte_budget) noexcept {
    if (const auto compact = compact_bigint_stream(record, columns, byte_budget); !compact.empty()) {
        for (std::size_t index = 0; index < ordinals.size(); ++index) {
            values[index] = compact_bigint_at(compact, ordinals[index]);
        }
        return true;
    }
    if (const auto narrow = narrow_bigint_stream(record, columns, byte_budget)) {
        for (std::size_t index = 0; index < ordinals.size(); ++index) {
            values[index] = narrow->at(ordinals[index]);
        }
        return true;
    }
    const auto encoded = inline_bigint_stream(record, columns, byte_budget);
    if (encoded.empty() ||
        !detail::matches_inline_bigint_tags(encoded, static_cast<std::byte>(Tag::bigint))) {
        return false;
    }
    for (std::size_t i = 0; i < ordinals.size(); ++i) {
        const auto offset = ordinals[i] * kInlineBigintCellBytes + 1;
        values[i] = std::bit_cast<std::int64_t>(get<std::uint64_t>(encoded, offset));
    }
    return true;
}

bool projection_fits(std::size_t columns, std::span<const std::size_t> ordinals,
                     std::size_t values) noexcept {
    return ordinals.size() == values && values <= columns &&
           std::ranges::all_of(ordinals, [columns](std::size_t column) { return column < columns; });
}

/// Bind the number of coordinates once per run and reuse the ordinary carrier checks.
template <std::size_t Keys>
bool project_slots(const RowPageView& page, const RowRecordRun& run, std::size_t columns,
                   std::span<const std::size_t, Keys> ordinals, std::span<std::int64_t> output,
                   std::size_t byte_budget) noexcept {
    for (std::size_t lane = 0; lane < run.count; ++lane) {
        const auto image = page.record(static_cast<std::uint16_t>(run.first.slot + lane));
        if (!image ||
            !project_checked_ordinals(image->bytes, columns, ordinals, output.first<Keys>(), byte_budget)) {
            return false;
        }
        output = output.subspan(Keys);
    }
    return true;
}

} // namespace

bool decode_inline_bigint_projection(std::span<const std::byte> record, std::size_t columns,
                                     std::span<const std::size_t> ordinals, std::span<std::int64_t> values,
                                     std::size_t byte_budget) noexcept {
    return projection_fits(columns, ordinals, values.size()) &&
           project_checked_ordinals(record, columns, ordinals, values, byte_budget);
}

std::optional<CheckedBigintRun> CheckedBigintRun::bind(const RowPageView& page, const RowRecordRun& run,
                                                       std::size_t columns,
                                                       std::span<const std::size_t> ordinals,
                                                       std::span<std::int64_t> output,
                                                       std::size_t byte_budget) noexcept {
    const auto keys = ordinals.size();
    if ((keys != 1 && keys != 2) || !projection_fits(columns, ordinals, keys) ||
        run.count > output.size() / keys ||
        !page.covers_dense_birth(run.first.slot, run.count, run.row_id, run.version)) {
        return std::nullopt;
    }
    CheckedBigintRun result{run.count, keys};
    const auto width = compact_bigint_row_extent(columns);
    if (width != 0 && columns * kInlineBigintCellBytes <= byte_budget) {
        auto records = page.uniform_records(run.first.slot, run.count, width);
        if (!records.empty()) {
            // The slot proof supplies exact widths. Each row still owns its carrier tag.
            result.records_ = records;
            std::uint64_t mismatch = 0;
            for (std::size_t offset = 0; offset < records.size(); offset += width) {
                mismatch |= get<std::uint64_t>(records, offset) ^ kCompactPrefix;
            }
            if (mismatch != 0) {
                return std::nullopt;
            }
            result.stride_ = width;
            for (std::size_t key = 0; key < keys; ++key) {
                result.offsets_[key] = kRecordPrefixBytes + ordinals[key] * sizeof(std::uint32_t);
            }
            return result;
        }
    }
    const bool ready = keys == 1
                           ? project_slots(page, run, columns, ordinals.first<1>(), output, byte_budget)
                           : project_slots(page, run, columns, ordinals.first<2>(), output, byte_budget);
    if (!ready) {
        return std::nullopt;
    }
    result.scratch_ = output.first(run.count * keys);
    return result;
}

bool project_bigint_run(const RowPageView& page, const RowRecordRun& run, std::size_t columns,
                        std::span<const std::size_t> ordinals, std::span<std::int64_t> output,
                        std::size_t byte_budget) noexcept {
    const auto checked = CheckedBigintRun::bind(page, run, columns, ordinals, output, byte_budget);
    if (!checked) {
        return false;
    }
    if (checked->borrowed_records()) {
        const auto copied = checked->visit([&](const auto& read, std::size_t count) {
            for (std::size_t lane = 0; lane < count; ++lane) {
                for (std::size_t key = 0; key < ordinals.size(); ++key) {
                    output[lane * ordinals.size() + key] = read(lane, key);
                }
            }
            return count;
        });
        return copied == run.count;
    }
    return true;
}

std::optional<InlineTextRowShape> InlineTextRowShape::bind(std::span<const Column> schema) noexcept {
    if (!valid_schema(schema)) {
        return std::nullopt;
    }
    constexpr auto text_header_bytes = fixed_cell_bytes(Tag::text);
    static_assert(kMaxRowValueColumns <= std::numeric_limits<std::uint16_t>::max() &&
                  kMaxInlineRowValueStreamBytes <= std::numeric_limits<std::uint16_t>::max() &&
                  kInlineTextBytes <= std::numeric_limits<std::uint16_t>::max());
    InlineTextRowShape shape;
    std::size_t minimum_bytes = 0;
    std::size_t prefix = 0;
    for (std::size_t ordinal = 0; ordinal < schema.size(); ++ordinal) {
        const auto& column = schema[ordinal];
        if (column.nullable) {
            return std::nullopt;
        }
        if (column.type == SqlType::text && shape.count_ < kMaxTextColumns) {
            const auto maximum = column.max_length == 0
                                     ? kInlineTextBytes
                                     : std::min<std::size_t>(column.max_length, kInlineTextBytes);
            shape.fields_[shape.count_++] = {static_cast<std::uint16_t>(ordinal),
                                             static_cast<std::uint16_t>(prefix),
                                             static_cast<std::uint16_t>(maximum)};
            minimum_bytes += text_header_bytes;
            prefix = 0;
        } else if (column.type == SqlType::bigint) {
            minimum_bytes += kInlineBigintCellBytes;
            prefix += kInlineBigintCellBytes;
        } else {
            return std::nullopt;
        }
        if (minimum_bytes > kMaxInlineRowValueStreamBytes) {
            return std::nullopt;
        }
    }
    if (shape.count_ == 0) {
        return std::nullopt;
    }
    shape.suffix_bytes_ = static_cast<std::uint16_t>(prefix);
    return shape;
}

bool InlineTextRowShape::supports(std::size_t column) const noexcept {
    return std::ranges::any_of(std::span{fields_}.first(count_),
                               [column](const TextField& field) { return field.column == column; });
}

std::optional<BorrowedInlineText> InlineTextRowShape::read(std::span<const std::byte> record,
                                                           std::size_t column,
                                                           std::size_t byte_budget) const noexcept {
    if (!valid_record_prefix(record) || record[4] != std::byte{0}) {
        return std::nullopt;
    }
    constexpr auto text_header_bytes = fixed_cell_bytes(Tag::text);
    constexpr auto bigint_tag = static_cast<std::byte>(Tag::bigint);
    const auto stream = record.subspan(kRecordPrefixBytes);
    if (stream.size() > byte_budget) {
        return std::nullopt;
    }
    auto remaining = stream;
    auto decoded_budget = byte_budget - stream.size();
    std::optional<std::string_view> selected;
    for (const auto& field : std::span{fields_}.first(count_)) {
        if (remaining.size() < field.prefix_bytes + text_header_bytes ||
            (field.prefix_bytes != 0 &&
             !detail::matches_inline_bigint_tags(remaining.first(field.prefix_bytes), bigint_tag))) {
            return std::nullopt;
        }
        const auto header = remaining.subspan(field.prefix_bytes, text_header_bytes);
        remaining = remaining.subspan(field.prefix_bytes + text_header_bytes);
        const auto length = get<std::uint32_t>(header, 1);
        if (header.front() != static_cast<std::byte>(Tag::text) || length > remaining.size() ||
            length > field.max_text_bytes || length > decoded_budget) {
            return std::nullopt;
        }
        if (field.column == column) {
            // The complete checked value remains borrowed from the current record owner.
            selected = std::string_view{reinterpret_cast<const char*>(remaining.data()), length};
        }
        decoded_budget -= length;
        remaining = remaining.subspan(length);
    }
    if (!selected || remaining.size() != suffix_bytes_ ||
        (suffix_bytes_ != 0 && !detail::matches_inline_bigint_tags(remaining, bigint_tag))) {
        return std::nullopt;
    }
    return BorrowedInlineText{*selected, stream.size()};
}

/// Resolve the record's carrier, then decode checked cells in schema order within budget.
[[nodiscard]] Result<Row> decode_row_values(std::span<const std::byte> record, std::span<const Column> schema,
                                            PageRef row_page, std::uint64_t table, std::uint64_t row,
                                            std::size_t byte_budget, const RowValueOverflowReader& reader,
                                            const RowValueOverflowReader& contiguous_reader) try {
    if (!valid_ref(row_page) || table == 0 || row == 0 || !valid_schema(schema)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row value witness"});
    }
    if (!valid_record_prefix(record)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged row value record"});
    }
    if (record[4] == std::byte{2} || record[4] == std::byte{3}) {
        const auto compact = compact_bigint_stream(record, schema.size(), kMaxInlineRowValueStreamBytes);
        const auto narrow = narrow_bigint_stream(record, schema.size(), kMaxInlineRowValueStreamBytes);
        if ((compact.empty() && !narrow) || !compact_bigint_schema(schema)) {
            return std::unexpected(invalid_cell());
        }
        if (schema.size() * kInlineBigintCellBytes > byte_budget) {
            return std::unexpected(byte_limit());
        }
        Row result;
        result.values.reserve(schema.size());
        for (std::size_t column = 0; column < schema.size(); ++column) {
            result.values.emplace_back(narrow ? narrow->at(column) : compact_bigint_at(compact, column));
        }
        return result;
    }
    auto stream = record.subspan(kRecordPrefixBytes);
    auto carrier = row_page;
    std::vector<std::byte> owned_stream;
    if (record[4] == std::byte{1}) {
        if (stream.size() != kDescriptorBytes) {
            return std::unexpected(invalid_cell());
        }
        const auto descriptor = get_descriptor(stream);
        if (descriptor.length <= kMaxInlineRowValueStreamBytes ||
            descriptor.length > kMaxRowValueStreamBytes || !valid_child(descriptor.ref, row_page)) {
            return std::unexpected(invalid_cell());
        }
        if (descriptor.length > byte_budget) {
            return std::unexpected(byte_limit());
        }
        if (descriptor.length > maximum_stream_bytes(schema)) {
            return std::unexpected(invalid_cell());
        }
        const OverflowOwner owner{table, row, kRowValueStreamOwnerColumn, 0};
        owned_stream.resize(static_cast<std::size_t>(descriptor.length));
        auto loaded = load_exact(reader, descriptor, owner, owned_stream);
        if (!loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        carrier = descriptor.ref;
        stream = owned_stream;
    }
    if (stream.size() > byte_budget) {
        return std::unexpected(byte_limit());
    }
    auto bytes_left = byte_budget - stream.size();
    StreamCursor cursor(stream);
    Row result;
    result.values.reserve(schema.size());
    for (std::size_t index = 0; index < schema.size(); ++index) {
        const auto encoded_tag = cursor.take(1);
        if (encoded_tag.empty()) {
            return std::unexpected(invalid_cell());
        }
        const auto tag = static_cast<Tag>(encoded_tag.front());
        const auto& column = schema[index];
        const bool outside = tag == Tag::overflow || tag == Tag::contiguous_overflow;
        const bool text = tag == Tag::text || outside;
        if (tag == Tag::null
                ? !column.nullable
                : (tag != scalar_tag(column.type) && !(outside && column.type == SqlType::text))) {
            return std::unexpected(invalid_cell());
        }
        const OverflowOwner owner{table, row, static_cast<std::uint32_t>(index), 0};
        auto value = text ? read_text(cursor, tag, column, row_page, carrier, owner, bytes_left, reader,
                                      contiguous_reader)
                          : read_scalar(cursor, tag, column);
        if (!value) {
            return std::unexpected(std::move(value.error()));
        }
        if (!glifistore::detail::matches_temporal_column_modifiers(*value, column)) {
            return std::unexpected(invalid_cell());
        }
        result.values.push_back(std::move(*value));
    }
    if (cursor.remaining() != 0) {
        return std::unexpected(Error{ErrorCode::corruption, "trailing paged row value stream bytes"});
    }
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(byte_limit());
}

} // namespace glifistore::storage::paged
