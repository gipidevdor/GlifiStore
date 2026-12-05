// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/native_bigint_block.hpp"
#include "catalog/row_record_codec.hpp"
#include "core/bounded_borrowed_keys.hpp"
#include "core/memory_primary_key.hpp"
#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "storage/scalar_codec.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore::detail {
namespace {
constexpr std::array<std::byte, 8> kMagic = {std::byte{'G'}, std::byte{'S'}, std::byte{'C'}, std::byte{'A'},
                                             std::byte{'T'}, std::byte{'0'}, std::byte{'0'}, std::byte{'1'}};
static_assert(kCatalogGenerationOffset == kMagic.size());
enum class CellTag : std::uint8_t {
    null = 0,
    bigint = 1,
    real = 2,
    text = 3,
    boolean = 4,
    date = 5,
    timestamp = 6,
    decimal = 7,
    time = 8,
    time_with_zone = 9,
    timestamp_with_zone = 10,
    year_month_interval = 11,
    day_time_interval = 12,
};

struct CodecFailure {
    Error error;
};

struct ExtentMismatch {};

/// Aborts traversal with its checked codec diagnostic.
[[noreturn]] void fail(std::string message, ErrorCode code = ErrorCode::corruption) {
    throw CodecFailure{Error{code, std::move(message)}};
}

template <bool Emit, bool Direct = false> class Writer {
    static_assert(!Direct || Emit);

  public:
    Writer() = default;

    /// Starts byte accounting at the known prefix extent.
    explicit Writer(std::size_t counted_bytes)
        requires(!Emit)
        : output_(counted_bytes) {}

    /// Allocates the tentative fixed-size output for direct encoding.
    explicit Writer(std::size_t candidate_bytes)
        requires Direct
        : output_(candidate_bytes) {}

    /// Reserves capacity without adding bytes to the growing output.
    void reserve(std::size_t capacity)
        requires(Emit && !Direct)
    {
        output_.reserve(capacity);
    }

    /// Accounts for and writes a little-endian integer of the requested width.
    void integer(std::uint64_t value, std::size_t width) {
        account(width);
        if constexpr (Direct) {
            for (auto& byte : direct_bytes(width)) {
                byte = static_cast<std::byte>(value & 0xffU);
                value >>= 8;
            }
        } else if constexpr (Emit) {
            for (std::size_t index = 0; index < width; ++index) {
                output_.push_back(static_cast<std::byte>((value >> (index * 8)) & 0xff));
            }
        }
    }

    /// Accounts for and copies raw bytes through the active writer mode.
    void bytes(std::span<const std::byte> value) {
        account(value.size());
        if constexpr (Direct) {
            const auto destination = direct_bytes(value.size());
            if (!value.empty()) {
                std::memcpy(destination.data(), value.data(), value.size());
            }
        } else if constexpr (Emit) {
            output_.insert(output_.end(), value.begin(), value.end());
        }
    }

    /// Writes a bounded length-prefixed text payload.
    void text(std::string_view value) {
        if (value.size() > kMaxTextBytes) {
            fail("catalog text exceeds 1 MiB limit", ErrorCode::limit);
        }
        if constexpr (Direct) {
            constexpr auto kLengthBytes = sizeof(std::uint32_t);
            const auto bytes = kLengthBytes + value.size();
            account(bytes);
            const auto destination = direct_bytes(bytes);
            core::write_le<std::uint32_t>(destination.template first<kLengthBytes>(),
                                          static_cast<std::uint32_t>(value.size()));
            if (!value.empty()) {
                std::memcpy(destination.data() + kLengthBytes, value.data(), value.size());
            }
        } else {
            integer(value.size(), 4);
            bytes(std::as_bytes(std::span(value)));
        }
    }

    /// Writes the BIGINT tag followed by the signed bit pattern.
    void bigint(std::int64_t value) {
        if constexpr (Direct) {
            account(kCatalogBigintCellBytes);
            write_bigint(direct_bytes(kCatalogBigintCellBytes).template first<kCatalogBigintCellBytes>(),
                         value);
        } else {
            tag(CellTag::bigint);
            integer(std::bit_cast<std::uint64_t>(value), kCatalogBigintBytes);
        }
    }

    /// Charges a checked run of fixed-width BIGINT cells without serializing them.
    void account_native_bigints(std::size_t cells)
        requires(!Emit)
    {
        static_assert(kMaxCells <= std::numeric_limits<std::size_t>::max() / kCatalogBigintCellBytes);
        account(cells * kCatalogBigintCellBytes);
    }

    /// Check whether whole-run admission preserves the per-cell output bounds.
    [[nodiscard]] bool fits_native_bigints(std::size_t cells) const {
        auto budget = kMaxSnapshotBytes - size();
        if constexpr (Direct) {
            budget = std::min(budget, output_.size() - size());
        }
        return cells <= budget / kCatalogBigintCellBytes;
    }

    /// Writes large integer runs into one contiguous destination span.
    void native_bigints(std::span<const std::int64_t> cells)
        requires Emit
    {
        constexpr std::size_t kMinimumSpanCells = 32;
        if (cells.size() < kMinimumSpanCells) {
            for (const auto cell : cells) {
                bigint(cell);
            }
            return;
        }
        static_assert(kMaxCells <= std::numeric_limits<std::size_t>::max() / kCatalogBigintCellBytes);
        const auto bytes = cells.size() * kCatalogBigintCellBytes;
        account(bytes);
        std::span<std::byte> output = [&] {
            if constexpr (Direct) {
                return direct_bytes(bytes);
            } else {
                const auto previous = output_.size();
                output_.resize(previous + bytes);
                return std::span{output_}.subspan(previous, bytes);
            }
        }();
        for (const auto cell : cells) {
            write_bigint(output.first<kCatalogBigintCellBytes>(), cell);
            output = output.subspan(kCatalogBigintCellBytes);
        }
    }

    /// Dispatches a scalar to its tagged catalog encoding.
    void value(const Value& value) {
        if (const auto* integer_value = std::get_if<std::int64_t>(&value)) {
            bigint(*integer_value);
        } else if (const auto* real = std::get_if<double>(&value)) {
            tag(CellTag::real);
            integer(std::bit_cast<std::uint64_t>(*real), 8);
        } else if (const auto* string = std::get_if<std::string>(&value)) {
            tag(CellTag::text);
            text(*string);
        } else if (const auto* boolean = std::get_if<bool>(&value)) {
            tag(CellTag::boolean);
            integer(*boolean ? 1 : 0, 1);
        } else if (const auto* date = std::get_if<Date>(&value)) {
            tag(CellTag::date);
            integer(std::bit_cast<std::uint32_t>(date->days_since_epoch()), 4);
        } else if (const auto* timestamp = std::get_if<Timestamp>(&value)) {
            tag(CellTag::timestamp);
            integer(std::bit_cast<std::uint64_t>(timestamp->microseconds_since_epoch()), 8);
        } else if (const auto* decimal = std::get_if<Decimal>(&value)) {
            tag(CellTag::decimal);
            integer(std::bit_cast<std::uint64_t>(decimal->coefficient()), 8);
            integer(decimal->scale(), 1);
        } else if (const auto* time = std::get_if<Time>(&value)) {
            coordinate(CellTag::time, time->coordinate());
        } else if (const auto* zoned_time = std::get_if<TimeWithZone>(&value)) {
            coordinate(CellTag::time_with_zone, zoned_time->coordinate());
        } else if (const auto* zoned_timestamp = std::get_if<TimestampWithZone>(&value)) {
            coordinate(CellTag::timestamp_with_zone, zoned_timestamp->coordinate());
        } else if (const auto* year_month = std::get_if<YearMonthInterval>(&value)) {
            coordinate(CellTag::year_month_interval, year_month->coordinate());
        } else if (const auto* day_time = std::get_if<DayTimeInterval>(&value)) {
            coordinate(CellTag::day_time_interval, day_time->coordinate());
        } else if (std::holds_alternative<std::monostate>(value)) {
            tag(CellTag::null);
        } else {
            fail("invalid catalog value");
        }
    }

    /// Checks the tentative extent before transferring the encoded output.
    std::vector<std::byte> take()
        requires Emit
    {
        if constexpr (Direct) {
            if (written_ != output_.size()) {
                throw ExtentMismatch{};
            }
        }
        return std::move(output_);
    }

    /// Reports bytes accounted for or written by the active mode.
    std::size_t size() const {
        if constexpr (Direct) {
            return written_;
        } else if constexpr (Emit) {
            return output_.size();
        } else {
            return output_;
        }
    }

  private:
    /// Stores one canonical tagged BIGINT cell into a fixed span.
    static void write_bigint(std::span<std::byte, kCatalogBigintCellBytes> cell,
                             std::int64_t value) noexcept {
        cell.front() = static_cast<std::byte>(CellTag::bigint);
        core::write_le<std::uint64_t>(cell.subspan<kCatalogValueTagBytes, kCatalogBigintBytes>(),
                                      std::bit_cast<std::uint64_t>(value));
    }

    /// Claims an output subspan after checking the tentative extent.
    [[nodiscard]] std::span<std::byte> direct_bytes(std::size_t bytes)
        requires Direct
    {
        if (bytes > output_.size() - written_) {
            throw ExtentMismatch{};
        }
        const auto destination = std::span{output_}.subspan(written_, bytes);
        written_ += bytes;
        return destination;
    }

    /// Writes a tagged signed coordinate without native layout dependencies.
    void coordinate(CellTag cell_tag, std::int64_t value) {
        tag(cell_tag);
        integer(std::bit_cast<std::uint64_t>(value), 8);
    }

    /// Writes a single cell tag at the configured width.
    void tag(CellTag value) {
        integer(static_cast<std::uint8_t>(value), kCatalogValueTagBytes);
    }

    /// Enforces the snapshot byte cap and advances counting mode.
    void account(std::size_t bytes) {
        if (bytes > kMaxSnapshotBytes - size()) {
            fail("catalog snapshot exceeds 320 MiB limit", ErrorCode::limit);
        }
        if constexpr (!Emit) {
            output_ += bytes;
        }
    }

    std::conditional_t<Emit, std::vector<std::byte>, std::size_t> output_{};
    std::size_t written_ = 0;
};

class Reader {
  public:
    /// Borrows the persisted byte span for checked traversal.
    explicit Reader(std::span<const std::byte> input) : input_(input) {}

    /// Checks the available width and reconstructs a little-endian integer.
    std::uint64_t integer(std::size_t width) {
        require(width);
        std::uint64_t value = 0;
        for (std::size_t index = 0; index < width; ++index) {
            value |= static_cast<std::uint64_t>(std::to_integer<std::uint8_t>(input_[cursor_++]))
                     << (index * 8);
        }
        return value;
    }

    /// Validates the length and copies the encoded text into an owning string.
    std::string text(bool name = false) {
        const auto length = integer(4);
        if (length > kMaxTextBytes || (name && length == 0)) {
            fail("invalid catalog text length");
        }
        const auto count = static_cast<std::size_t>(length);
        require(count);
        const auto encoded = input_.subspan(cursor_, count);
        cursor_ += count;
        std::string value;
        value.resize_and_overwrite(count, [encoded](char* destination, std::size_t size) noexcept {
            if (size != 0) {
                std::memcpy(destination, encoded.data(), size);
            }
            return size;
        });
        return value;
    }

    /// Decodes a scalar from its tag and checks type-specific persisted fields.
    Value value() {
        switch (static_cast<CellTag>(integer(kCatalogValueTagBytes))) {
        case CellTag::null:
            return std::monostate{};
        case CellTag::bigint:
            return std::bit_cast<std::int64_t>(integer(kCatalogBigintBytes));
        case CellTag::real:
            return std::bit_cast<double>(integer(8));
        case CellTag::text:
            return text();
        case CellTag::boolean: {
            const auto boolean = integer(1);
            if (boolean > 1) {
                fail("invalid persisted BOOLEAN");
            }
            return boolean == 1;
        }
        case CellTag::date: {
            const auto date =
                Date::from_days(std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(integer(4))));
            if (!date) {
                fail("invalid persisted DATE");
            }
            return *date;
        }
        case CellTag::timestamp: {
            const auto timestamp = Timestamp::from_microseconds(std::bit_cast<std::int64_t>(integer(8)));
            if (!timestamp) {
                fail("invalid persisted TIMESTAMP");
            }
            return *timestamp;
        }
        case CellTag::decimal: {
            const auto coefficient = std::bit_cast<std::int64_t>(integer(8));
            const auto decimal = Decimal::from_parts(coefficient, static_cast<std::uint8_t>(integer(1)));
            if (!decimal) {
                fail("invalid persisted DECIMAL");
            }
            return *decimal;
        }
        case CellTag::time:
            return coordinate<Time>();
        case CellTag::time_with_zone:
            return coordinate<TimeWithZone>();
        case CellTag::timestamp_with_zone:
            return coordinate<TimestampWithZone>();
        case CellTag::year_month_interval:
            return coordinate<YearMonthInterval>();
        case CellTag::day_time_interval:
            return coordinate<DayTimeInterval>();
        default:
            fail("invalid persisted value tag");
        }
    }

    std::int64_t native_bigint(const Column& column);

    /// Decodes the leading valid BIGINT cells and stops at the first differing tag.
    [[nodiscard]] std::size_t native_bigint_prefix(std::span<std::int64_t> cells) noexcept {
        if (cells.size() > remaining() / kCatalogBigintCellBytes) {
            return 0;
        }
        const auto encoded = input_.subspan(cursor_, cells.size() * kCatalogBigintCellBytes);
        const auto valid =
            platform::decode_tagged_bigint_prefix(encoded, cells, static_cast<std::byte>(CellTag::bigint));
        cursor_ += valid * kCatalogBigintCellBytes;
        return valid;
    }

    /// Reports the unchecked suffix length from the current cursor.
    std::size_t remaining() const {
        return input_.size() - cursor_;
    }

    /// Reports the current cursor offset in the encoded payload.
    std::size_t position() const {
        return cursor_;
    }

  private:
    /// Decodes a signed coordinate through the scalar type's checked factory.
    template <typename Scalar>
        requires requires(std::int64_t value) { Scalar::from_coordinate(value); }
    Value coordinate() {
        auto value =
            storage::detail::decode_coordinate_value<Scalar>(std::bit_cast<std::int64_t>(integer(8)));
        if (!value) {
            fail(std::move(value.error().message), value.error().code);
        }
        return std::move(*value);
    }

    /// Rejects a read that crosses the input extent.
    void require(std::size_t bytes) const {
        if (bytes > remaining()) {
            fail("truncated catalog payload");
        }
    }

    std::span<const std::byte> input_;
    std::size_t cursor_ = 0;
};

/// Checks a decoded value against the bound column type and constraints.
void check_value(const Value& value, const Column& column) {
    if (std::holds_alternative<std::monostate>(value)) {
        if (!column.nullable || column.primary_key) {
            fail("persisted NULL violates schema");
        }
        return;
    }
    const auto expected = static_cast<std::size_t>(column.type) + 1;
    if (value.index() != expected) {
        fail("persisted value type does not match schema");
    }
    if (const auto* real = std::get_if<double>(&value); real && !std::isfinite(*real)) {
        fail("non-finite persisted DOUBLE");
    }
    if (const auto* text = std::get_if<std::string>(&value);
        text &&
        (text->size() > kMaxTextBytes || (column.max_length != 0 && text->size() > column.max_length))) {
        fail("persisted text violates size limit");
    }
    if (const auto* decimal = std::get_if<Decimal>(&value);
        decimal && !storage::detail::decimal_matches_column(*decimal, column)) {
        fail("persisted DECIMAL violates column precision or scale");
    }
    if (!matches_temporal_column_modifiers(value, column)) {
        fail("persisted temporal or interval value violates column modifiers");
    }
}

/// Reads one BIGINT cell and reports a schema error through the ordinary decoder.
std::int64_t Reader::native_bigint(const Column& column) {
    static_assert(kCatalogBigintBytes == sizeof(std::uint64_t) && kCatalogValueTagBytes == 1);
    if (remaining() >= kCatalogBigintCellBytes &&
        input_[cursor_] == static_cast<std::byte>(CellTag::bigint)) {
        const auto payload = input_.subspan(cursor_ + kCatalogValueTagBytes).first<kCatalogBigintBytes>();
        cursor_ += kCatalogBigintCellBytes;
        return std::bit_cast<std::int64_t>(core::read_le<std::uint64_t>(payload));
    }
    // The ordinary reader keeps the checked failure for a malformed or mismatched tag.
    const auto decoded = value();
    check_value(decoded, column);
    return std::get<std::int64_t>(decoded);
}

/// Validates column definitions and returns the primary column when present.
std::optional<std::size_t> check_schema(const Table& table) {
    if (table.columns.empty() || table.columns.size() > kMaxColumns ||
        static_cast<std::uint8_t>(table.storage) > static_cast<std::uint8_t>(StorageMode::hybrid)) {
        fail("invalid catalog schema or storage mode");
    }
    std::set<std::string_view> names;
    std::optional<std::size_t> primary;
    for (std::size_t index = 0; index < table.columns.size(); ++index) {
        const auto& column = table.columns[index];
        if (column.name.empty() || column.name.size() > kMaxTextBytes || !names.insert(column.name).second ||
            !storage::detail::valid_column_attribute(column)) {
            fail("invalid persisted column definition");
        }
        if (column.primary_key) {
            if (primary || column.nullable) {
                fail("invalid persisted PRIMARY KEY");
            }
            primary = index;
        }
    }
    return primary;
}

/// Bounds the minimum bytes needed for one row of the schema.
std::size_t minimum_row_bytes(std::span<const Column> columns) {
    // Schema admission has bounded the column count and validated each type index.
    constexpr std::array<std::size_t, 12> minimum_non_null_bytes{9, 9, 5, 2, 5, 9, 10, 9, 9, 9, 9, 9};
    std::size_t bytes = 0;
    for (const auto& column : columns) {
        bytes += column.nullable ? 1 : minimum_non_null_bytes[static_cast<std::size_t>(column.type)];
    }
    return bytes;
}

/// Checks the supported record width and admitted column definitions.
bool valid_row_record_schema(std::span<const Column> columns) noexcept {
    return !columns.empty() && columns.size() <= kMaxColumns &&
           std::ranges::all_of(columns, [](const Column& column) noexcept {
               return storage::detail::valid_column_attribute(column) &&
                      !(column.primary_key && column.nullable);
           });
}

/// Adds a row set to the catalog cell count after checking the remaining capacity.
void account_cells(std::size_t rows, std::size_t columns, std::size_t& total_cells,
                   ErrorCode excess = ErrorCode::corruption) {
    if (rows > kMaxRows || columns == 0 || rows > (kMaxCells - total_cells) / columns) {
        fail("catalog row or cell limit exceeded", excess);
    }
    total_cells += rows * columns;
}

class PrimaryKeys {
  public:
    /// Selects ordered integer or scalar admission for the bound key column.
    PrimaryKeys(const Table& table, std::optional<std::size_t> primary)
        : bigint_column_(primary && table.columns[*primary].type == SqlType::bigint ? primary : std::nullopt),
          ordered_scalar_column_(bigint_column_ ? std::nullopt : primary) {}

    // The current cell has passed schema admission. All admitted cells retain stable owners.
    void check(const Value& value, const Table& table) {
        if (bigint_column_) {
            check_bigint(std::get<std::int64_t>(value), table);
            return;
        }
        if (ordered_scalar_column_) {
            const auto order = last_scalar_ ? *last_scalar_ <=> value : std::partial_ordering::less;
            if (order < 0) {
                last_scalar_ = std::addressof(value);
                ++prefix_size_;
                return;
            }
            if (order == 0) {
                fail("duplicate persisted PRIMARY KEY");
            }
            replay(table, *ordered_scalar_column_, scalar_keys_);
            ordered_scalar_column_.reset();
        }
        if (!scalar_keys_.insert(value)) {
            fail("duplicate persisted PRIMARY KEY");
        }
    }

    /// Check a BIGINT in its stable native slot or boxed cell.
    void check_bigint(const std::int64_t& key, const Table& table) {
        assert(bigint_column_.has_value());
        if (bigint_ordered_) {
            if (!last_integer_ || key > *last_integer_) {
                last_integer_ = key;
                ++prefix_size_;
                return;
            }
            if (key == *last_integer_) {
                fail("duplicate persisted PRIMARY KEY");
            }
            replay(table, *bigint_column_, bigint_keys_);
            bigint_ordered_ = false;
        }
        if (!bigint_keys_.insert(key)) {
            fail("duplicate persisted PRIMARY KEY");
        }
    }

    /// Reports whether strict physical BIGINT key order still holds.
    [[nodiscard]] bool ordered_bigint() const noexcept {
        return bigint_column_.has_value() && bigint_ordered_;
    }

  private:
    /// Replays the validated base and delta prefix into the bounded membership check.
    template <typename Hash, typename Key>
    void replay(const Table& table, std::size_t column, BoundedBorrowedKeys<Hash, Key>& keys) {
        const auto base_prefix = std::min(table.base ? table.base->row_count : 0, prefix_size_);
        keys.start(prefix_size_ + 1);
        // The admitted prefix is strictly increasing across both segments.
        if constexpr (std::is_same_v<Key, std::int64_t>) {
            for (std::size_t row = 0; row < base_prefix; ++row) {
                static_cast<void>(keys.insert(table.base->bigint_cell_at(row, column)));
            }
            for (std::size_t row = 0; row < prefix_size_ - base_prefix; ++row) {
                static_cast<void>(keys.insert(table.delta.bigint_cell_at(row, column)));
            }
        } else {
            for (std::size_t row = 0; row < base_prefix; ++row) {
                static_cast<void>(keys.insert(table.base->columns[column][row]));
            }
            for (std::size_t row = 0; row < prefix_size_ - base_prefix; ++row) {
                static_cast<void>(keys.insert(table.delta[row][column]));
            }
        }
    }

    BoundedBorrowedKeys<> scalar_keys_;
    BoundedBorrowedKeys<std::hash<std::int64_t>, std::int64_t> bigint_keys_;
    std::optional<std::size_t> bigint_column_;
    bool bigint_ordered_ = true;
    std::optional<std::size_t> ordered_scalar_column_;
    std::optional<std::int64_t> last_integer_;
    const Value* last_scalar_ = nullptr;
    std::size_t prefix_size_ = 0;
};

/// Derives fixed-width row offsets for an eligible durable point layout.
std::optional<FixedPointLayout> point_layout(const Table& table, std::optional<std::size_t> primary,
                                             std::size_t row_begin) {
    if (!primary || table.base ||
        (table.storage != StorageMode::row && table.storage != StorageMode::hybrid) ||
        DeltaRows::format_for_schema(table.columns) != DeltaRows::Format::bigints) {
        return std::nullopt;
    }
    const auto stride = core::checked_multiply(table.columns.size(), kCatalogBigintCellBytes);
    if (!stride) {
        return std::nullopt;
    }
    return FixedPointLayout{row_begin, *stride, *primary};
}

/// Rebuilds base and delta rows while checking widths, tags and key uniqueness.
void decode_table_rows(Reader& reader, Table& table, std::optional<std::size_t> primary,
                       std::size_t& total_cells) {
    const auto row_bytes = minimum_row_bytes(table.columns);
    if (row_bytes == 0) {
        fail("invalid minimum catalog row width");
    }
    // The private table outlives every reference in the key set.
    PrimaryKeys keys(table, primary);
    const auto base_rows = reader.integer(8);
    if (base_rows > kMaxRows || (base_rows != 0 && table.storage == StorageMode::row)) {
        fail("invalid base column segment size");
    }
    account_cells(static_cast<std::size_t>(base_rows), table.columns.size(), total_cells);
    constexpr std::size_t delta_count_bytes = 8;
    if (base_rows != 0) {
        if (reader.remaining() < delta_count_bytes ||
            base_rows > (reader.remaining() - delta_count_bytes) / row_bytes) {
            fail("truncated base column segment");
        }
        auto segment = std::make_shared<ColumnSegment>();
        segment->row_count = static_cast<std::size_t>(base_rows);
        segment->prepare_columns(table.columns);
        table.base = segment;
        for (std::size_t column = 0; column < table.columns.size(); ++column) {
            const auto& descriptor = table.columns[column];
            auto* bounds = segment->build_bounds(column, descriptor.type);
            const bool key_column = primary == column;
            if (ColumnSegment::stores_dense_bigints(descriptor)) {
                auto& cells = segment->dense_bigints[column];
                cells.reserve(segment->row_count);
                for (std::size_t row = 0; row < segment->row_count; ++row) {
                    const auto value = reader.native_bigint(descriptor);
                    cells.push_back(value);
                    if (key_column) {
                        keys.check_bigint(cells.back(), table);
                    }
                    if (bounds) {
                        bounds->include(value);
                    }
                }
                if (key_column && keys.ordered_bigint()) {
                    segment->ordered_bigint_primary = column;
                }
                continue;
            }
            auto& cells = segment->columns[column];
            cells.reserve(segment->row_count);
            for (std::size_t row = 0; row < segment->row_count; ++row) {
                auto value = reader.value();
                check_value(value, descriptor);
                cells.push_back(std::move(value));
                if (key_column) {
                    keys.check(cells.back(), table);
                }
                if (bounds) {
                    bounds->include(cells.back());
                }
            }
        }
    }
    const auto delta_rows = reader.integer(delta_count_bytes);
    if (delta_rows > kMaxRows - base_rows) {
        fail("invalid delta record count");
    }
    account_cells(static_cast<std::size_t>(delta_rows), table.columns.size(), total_cells);
    if (delta_rows > reader.remaining() / row_bytes) {
        fail("truncated delta records");
    }
    const auto row_begin = reader.position();
    const auto width = table.columns.size();
    table.delta.reserve(static_cast<std::size_t>(delta_rows), width);
    constexpr std::size_t kMinimumBlockDecodeRows = 64;
    const bool block_decode = delta_rows >= kMinimumBlockDecodeRows;
    if (table.delta.stores_bigints()) {
        for (auto remaining = static_cast<std::size_t>(delta_rows); remaining != 0;) {
            const auto cells = block_decode ? table.delta.append_bigints_block(remaining, width)
                                            : table.delta.append_bigints_row(width);
            const auto valid = block_decode ? reader.native_bigint_prefix(cells) : 0;
            if (primary) {
                for (auto cell = *primary; cell < valid; cell += width) {
                    keys.check_bigint(cells[cell], table);
                }
            }
            // Report the earlier admitted key even when a later tag leaves a partial row.
            for (auto cell = valid; cell < cells.size(); ++cell) {
                const auto column = cell % width;
                cells[cell] = reader.native_bigint(table.columns[column]);
                if (primary == column) {
                    keys.check_bigint(cells[cell], table);
                }
            }
            remaining -= cells.size() / width;
        }
    } else {
        for (auto remaining = static_cast<std::size_t>(delta_rows); remaining != 0;) {
            auto cells = block_decode ? table.delta.append_empty_block(remaining, width)
                                      : table.delta.append_empty_row(width);
            remaining -= cells.size() / width;
            while (!cells.empty()) {
                for (std::size_t column = 0; column < width; ++column) {
                    auto value = reader.value();
                    check_value(value, table.columns[column]);
                    cells[column] = std::move(value);
                    if (primary == column) {
                        keys.check(cells[column], table);
                    }
                }
                cells = cells.subspan(width);
            }
        }
    }
    if (keys.ordered_bigint()) {
        table.fixed_point_layout = point_layout(table, primary, row_begin);
        if (!table.base) {
            record_ordered_memory_primary_key(table);
        }
    }
}

struct EncodedTableWitness {
    std::optional<FixedPointLayout> fixed_point_layout;
    bool ordered_delta_key = false;
};

struct MemoryKeyValidation {
    const Table* table;
    std::optional<MemoryPrimaryKeyLookup> successor{};
};

/// Traverses catalog entries in canonical order for encoding or validation.
template <bool Emit, bool PrepareMemory = false, bool Direct = false>
[[nodiscard]] Result<void> traverse_catalog(const CatalogState& state, Writer<Emit, Direct>& writer,
                                            std::span<EncodedTableWitness> witnesses = {},
                                            MemoryKeyValidation* memory_keys = nullptr) {
    try {
        if (state.tables.size() > kMaxTables) {
            fail("catalog table limit exceeded", ErrorCode::limit);
        }
        writer.bytes(kMagic);
        writer.integer(state.generation, 8);
        writer.integer(state.tables.size(), 4);
        std::size_t total_cells = 0;
        std::size_t table_index = 0;
        for (const auto& [name, table] : state.tables) {
            if (name.empty()) {
                fail("empty table name");
            }
            const auto primary = check_schema(table);
            const bool stores_bigints = table.delta.stores_bigints();
            if (stores_bigints && DeltaRows::format_for_schema(table.columns) != DeltaRows::Format::bigints) {
                fail("invalid schema for BIGINT delta");
            }
            const auto base_rows = table.base ? table.base->row_count : 0;
            if (base_rows > kMaxRows || table.delta.size() > kMaxRows - base_rows ||
                (table.base &&
                 (table.base->columns.size() != table.columns.size() || table.storage == StorageMode::row ||
                  (!table.base->dense_bigints.empty() &&
                   table.base->dense_bigints.size() != table.columns.size())))) {
                fail("invalid column segment dimensions");
            }
            account_cells(base_rows + table.delta.size(), table.columns.size(), total_cells,
                          ErrorCode::limit);
            writer.text(name);
            writer.integer(static_cast<std::uint8_t>(table.storage), 1);
            writer.integer(table.columns.size(), 4);
            for (const auto& column : table.columns) {
                writer.text(column.name);
                writer.integer(static_cast<std::uint8_t>(column.type), 1);
                writer.integer((column.primary_key ? 1 : 0) | (column.nullable ? 2 : 0), 1);
                writer.integer(storage::detail::encoded_column_attribute(column), 4);
            }
            // Any fallback membership borrows from the stable catalog for this traversal.
            PrimaryKeys keys(table, primary);
            const auto checked_memory = PrepareMemory && memory_keys &&
                                        memory_keys->table == std::addressof(table) && primary.has_value() &&
                                        !table.base;
            const Value* previous_key = nullptr;
            bool ordered_memory_keys = true;
            writer.integer(base_rows, 8);
            if (table.base) {
                for (std::size_t column_index = 0; column_index < table.columns.size(); ++column_index) {
                    const auto& column = table.base->columns[column_index];
                    const auto& descriptor = table.columns[column_index];
                    const bool key_column = primary == column_index;
                    if (!table.base->dense_bigints.empty()) {
                        const auto dense = table.base->bigint_cells(column_index);
                        // Keep the checked boxed key route for legacy in-memory column layouts.
                        if (ColumnSegment::stores_dense_bigints(descriptor) &&
                            (!key_column || !dense.empty())) {
                            if (!column.empty() || dense.size() != base_rows) {
                                fail("invalid dense BIGINT column segment");
                            }
                            if (key_column) {
                                if (!writer.fits_native_bigints(dense.size())) {
                                    // Keep the original key/byte admission order at the first failing cell.
                                    for (const auto& key : dense) {
                                        keys.check_bigint(key, table);
                                        writer.bigint(key);
                                    }
                                    continue;
                                }
                                for (const auto& key : dense) {
                                    keys.check_bigint(key, table);
                                }
                            }
                            if constexpr (Emit) {
                                writer.native_bigints(dense);
                            } else {
                                writer.account_native_bigints(dense.size());
                            }
                            continue;
                        }
                        if (!dense.empty()) {
                            fail("invalid dense BIGINT column segment");
                        }
                    }
                    if (column.size() != base_rows) {
                        fail("ragged column segment");
                    }
                    for (const auto& value : column) {
                        check_value(value, descriptor);
                        if (key_column) {
                            keys.check(value, table);
                        }
                        writer.value(value);
                    }
                }
            }
            writer.integer(table.delta.size(), 8);
            const auto row_begin = writer.size();
            if (stores_bigints) {
                const auto width = table.columns.size();
                if (!table.delta.empty() && table.delta.bigints_at(0).size() != width) {
                    fail("invalid delta record dimensions");
                }
                if constexpr (!Emit) {
                    if (!primary) {
                        writer.account_native_bigints(table.delta.size() * width);
                    }
                }
                if (primary || Emit) {
                    const std::int64_t* previous_native_key = nullptr;
                    const auto admit_key = [&](const std::int64_t& key) {
                        if (!checked_memory) {
                            keys.check_bigint(key, table);
                        } else if (ordered_memory_keys) {
                            if (previous_native_key) {
                                if (key == *previous_native_key) {
                                    fail("duplicate persisted PRIMARY KEY");
                                }
                                ordered_memory_keys = *previous_native_key < key;
                            }
                            previous_native_key = std::addressof(key);
                        }
                    };
                    for (std::size_t ordinal = 0; ordinal < table.delta.size();) {
                        const auto block = table.delta.bigint_block_at(ordinal);
                        ordinal += block.size() / width;
                        if (primary && !writer.fits_native_bigints(block.size())) {
                            // Preserve the key versus byte-bound order on the first nonfitting cell.
                            for (std::size_t column = 0; column < block.size(); ++column) {
                                if (column % width == *primary) {
                                    admit_key(block[column]);
                                }
                                writer.bigint(block[column]);
                            }
                            continue;
                        }
                        if (primary) {
                            for (auto cell = *primary; cell < block.size(); cell += width) {
                                admit_key(block[cell]);
                            }
                        }
                        if constexpr (Emit) {
                            writer.native_bigints(block);
                        } else {
                            writer.account_native_bigints(block.size());
                        }
                    }
                }
            } else {
                for (const auto row : table.delta.view()) {
                    if (row.size() != table.columns.size()) {
                        fail("invalid delta record dimensions");
                    }
                    for (std::size_t index = 0; index < row.size(); ++index) {
                        check_value(row[index], table.columns[index]);
                        if (primary && *primary == index) {
                            if (!checked_memory) {
                                keys.check(row[index], table);
                            } else if (ordered_memory_keys) {
                                const auto& key = row[index];
                                if (previous_key) {
                                    if (key == *previous_key) {
                                        fail("duplicate persisted PRIMARY KEY");
                                    }
                                    ordered_memory_keys = *previous_key < key;
                                }
                                previous_key = std::addressof(key);
                            }
                        }
                        writer.value(row[index]);
                    }
                }
            }
            if (checked_memory) {
                auto lookup = build_memory_primary_key(table, *primary, ordered_memory_keys);
                if (!lookup) {
                    return std::unexpected(std::move(lookup.error()));
                }
                memory_keys->successor = std::move(*lookup);
            }
            if (!witnesses.empty()) {
                auto& witness = witnesses[table_index++];
                if (!table.base && keys.ordered_bigint()) {
                    witness = {point_layout(table, primary, row_begin), true};
                }
            }
        }
        return {};
    } catch (CodecFailure& failure) {
        return std::unexpected(std::move(failure.error));
    }
}

/// Encodes into a growing buffer using an optional capacity hint.
[[nodiscard]] Result<std::vector<std::byte>>
encode_catalog_bytes(const CatalogState& state, std::optional<std::size_t> capacity_hint,
                     std::span<EncodedTableWitness> witnesses = {}) {
    Writer<true> writer;
    if (capacity_hint && *capacity_hint <= kMaxSnapshotBytes) {
        writer.reserve(*capacity_hint);
    }
    if (auto encoded = traverse_catalog(state, writer, witnesses); !encoded) {
        return std::unexpected(std::move(encoded.error()));
    }
    return writer.take();
}

/// Tries the tentative direct extent before retrying with a growing writer.
[[nodiscard]] Result<std::vector<std::byte>> encode_indexed_bytes(const CatalogState& state,
                                                                  std::optional<std::size_t> capacity_hint,
                                                                  std::span<EncodedTableWitness> witnesses) {
    constexpr std::size_t kMinimumDirectExtent = 64 * 1024;
    if (capacity_hint && *capacity_hint >= kMinimumDirectExtent && *capacity_hint <= kMaxSnapshotBytes) {
        try {
            Writer<true, true> writer(*capacity_hint);
            if (auto encoded = traverse_catalog(state, writer, witnesses); !encoded) {
                return std::unexpected(std::move(encoded.error()));
            }
            return writer.take();
        } catch (const ExtentMismatch&) {
            // Restart from the original owner after discarding the private output.
            std::ranges::fill(witnesses, EncodedTableWitness{});
        }
    }
    return encode_catalog_bytes(state, capacity_hint, witnesses);
}
} // namespace

/// Encodes a catalog with its canonical growing-buffer writer.
[[nodiscard]] Result<std::vector<std::byte>> encode_catalog(const CatalogState& state,
                                                            std::optional<std::size_t> capacity_hint) try {
    return encode_catalog_bytes(state, capacity_hint);
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Refresh file offsets and ordered-key witnesses only after encoding succeeds.
[[nodiscard]] Result<std::vector<std::byte>>
encode_indexed_catalog(CatalogState& state, std::optional<std::size_t> capacity_hint) try {
    std::array<EncodedTableWitness, kMaxTables> witnesses{};
    auto payload = encode_indexed_bytes(state, capacity_hint, witnesses);
    if (payload) {
        std::size_t table_index = 0;
        for (auto& [name, table] : state.tables) {
            const auto& witness = witnesses[table_index++];
            table.fixed_point_layout = witness.fixed_point_layout;
            if (witness.ordered_delta_key) {
                record_ordered_memory_primary_key(table);
            } else {
                table.memory_primary_key.reset();
            }
        }
    }
    return payload;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Checks catalog shape and counts bytes without producing a payload.
[[nodiscard]] Result<std::size_t> validate_catalog(const CatalogState& state) try {
    Writer<false> writer;
    if (auto validated = traverse_catalog(state, writer); !validated) {
        return std::unexpected(std::move(validated.error()));
    }
    return writer.size();
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Checks a private catalog and installs the changed table's key witness.
[[nodiscard]] Result<std::size_t> validate_memory_catalog(CatalogState& state,
                                                          std::string_view changed_table) try {
    const auto changed = std::ranges::find(state.tables, changed_table,
                                           [](const auto& entry) { return std::string_view(entry.first); });
    if (changed == state.tables.end()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "missing memory validation table"});
    }
    Writer<false> writer;
    auto& table = changed->second;
    MemoryKeyValidation keys{std::addressof(table)};
    if (auto validated = traverse_catalog<false, true>(state, writer, {}, &keys); !validated) {
        return std::unexpected(std::move(validated.error()));
    }
    table.memory_primary_key = std::move(keys.successor);
    return writer.size();
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Counts only appended rows starting from the previous validated extent.
[[nodiscard]] Result<std::size_t> measure_catalog_append(std::span<const Row> rows, std::size_t prior_bytes) {
    try {
        if (prior_bytes > kMaxSnapshotBytes) {
            fail("catalog snapshot exceeds 320 MiB limit", ErrorCode::limit);
        }
        Writer<false> writer(prior_bytes);
        for (const auto& row : rows) {
            for (const auto& value : row.values) {
                writer.value(value);
            }
        }
        return writer.size();
    } catch (CodecFailure& failure) {
        return std::unexpected(std::move(failure.error));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, {}});
    }
}

std::span<const Value> borrow_catalog_row(const DeltaRows& rows, std::size_t ordinal,
                                          std::vector<Value>& scratch) {
    if (!rows.stores_bigints()) {
        return rows[ordinal];
    }
    rows.copy_row(ordinal, scratch);
    return scratch;
}

/// Validates one row and encodes its bounded record image.
[[nodiscard]] Result<std::vector<std::byte>>
encode_row_record(std::span<const Value> values, std::span<const Column> columns, std::size_t max_bytes) try {
    if (!valid_row_record_schema(columns) || values.size() != columns.size() ||
        max_bytes > kMaxEncodedRowRecordBytes) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid row-record schema or extent"});
    }
    Writer<false> counted;
    for (std::size_t index = 0; index < values.size(); ++index) {
        check_value(values[index], columns[index]);
        counted.value(values[index]);
        if (counted.size() > max_bytes) {
            return std::unexpected(Error{ErrorCode::limit, "row record exceeds its byte allowance"});
        }
    }
    Writer<true> writer;
    writer.reserve(counted.size());
    for (const auto& value : values) {
        writer.value(value);
    }
    return writer.take();
} catch (CodecFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {
    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Decodes all row cells and rejects a trailing record suffix.
[[nodiscard]] Result<Row> decode_row_record(std::span<const std::byte> encoded,
                                            std::span<const Column> columns) try {
    if (!valid_row_record_schema(columns)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid row-record schema"});
    }
    if (encoded.size() < minimum_row_bytes(columns) || encoded.size() > kMaxEncodedRowRecordBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid encoded row-record extent"});
    }
    Reader reader(encoded);
    Row row;
    row.values.reserve(columns.size());
    for (const auto& column : columns) {
        auto value = reader.value();
        check_value(value, column);
        row.values.push_back(std::move(value));
    }
    if (reader.remaining() != 0) {
        return std::unexpected(Error{ErrorCode::corruption, "trailing row-record bytes"});
    }
    return row;
} catch (CodecFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {
    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Decode owned schema and rows, rejecting duplicate table names and trailing bytes.
[[nodiscard]] Result<CatalogState> decode_catalog(std::span<const std::byte> payload) {
    try {
        if (payload.size() > kMaxSnapshotBytes) {
            fail("catalog payload exceeds 320 MiB limit");
        }
        Reader reader(payload);
        for (const auto byte : kMagic) {
            if (reader.integer(1) != std::to_integer<std::uint8_t>(byte)) {
                fail("unsupported catalog payload format");
            }
        }
        CatalogState state;
        state.generation = reader.integer(8);
        const auto tables = reader.integer(4);
        if (tables > kMaxTables) {
            fail("catalog table limit exceeded");
        }
        std::size_t total_cells = 0;
        for (std::size_t table_index = 0; table_index < tables; ++table_index) {
            auto name = reader.text(true);
            Table table;
            table.storage = static_cast<StorageMode>(reader.integer(1));
            const auto column_count = reader.integer(4);
            if (column_count == 0 || column_count > kMaxColumns) {
                fail("catalog column limit exceeded");
            }
            std::vector<Column> columns;
            constexpr std::size_t minimum_column_bytes = 4 + 1 + 1 + 1 + 4;
            if (column_count <= reader.remaining() / minimum_column_bytes) {
                columns.reserve(static_cast<std::size_t>(column_count));
            }
            for (std::size_t index = 0; index < column_count; ++index) {
                Column column;
                column.name = reader.text(true);
                column.type = static_cast<SqlType>(reader.integer(1));
                const auto flags = reader.integer(1);
                if (flags > 3) {
                    fail("invalid persisted column flags");
                }
                column.primary_key = (flags & 1) != 0;
                column.nullable = (flags & 2) != 0;
                if (!storage::detail::decode_column_attribute(
                        column, static_cast<std::uint32_t>(reader.integer(4)))) {
                    fail("invalid persisted column definition");
                }
                columns.push_back(std::move(column));
            }
            table.columns = std::move(columns);
            const auto primary = check_schema(table);
            table.delta = DeltaRows(DeltaRows::format_for_schema(table.columns));
            decode_table_rows(reader, table, primary, total_cells);
            if (!state.tables.emplace(std::move(name), std::move(table)).second) {
                fail("duplicate persisted table name");
            }
        }
        if (reader.remaining() != 0) {
            fail("trailing catalog payload bytes");
        }
        return state;
    } catch (CodecFailure& failure) {
        return std::unexpected(std::move(failure.error));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, {}});
    }
}

} // namespace glifistore::detail
