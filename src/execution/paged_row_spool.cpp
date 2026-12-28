// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/paged_row_spool.hpp"

#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "storage/crc32c.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <concepts>
#include <cstring>
#include <functional>
#include <limits>
#include <new>
#include <span>
#include <type_traits>
#include <utility>
#include <variant>

namespace glifistore::detail {
namespace {

enum class Tag : std::uint8_t {
    null,
    bigint,
    real,
    text,
    boolean,
    date,
    timestamp,
    decimal,
    time,
    time_with_zone,
    timestamp_with_zone,
    year_month_interval,
    day_time_interval
};

static_assert(std::same_as<Value, std::variant<std::monostate, std::int64_t, double, std::string, bool, Date,
                                               Timestamp, Decimal, Time, TimeWithZone, TimestampWithZone,
                                               YearMonthInterval, DayTimeInterval>>);

constexpr auto kTagBytes = sizeof(std::uint8_t);
constexpr auto kMetadataBytes = 2 * sizeof(std::uint32_t);
constexpr auto kMaxBodyBytes = kMaxCatalogBytes;
constexpr auto kMaxIdentifiedBodyBytes = kMaxCatalogBytes + kMaxStatementTextBytes + sizeof(std::uint64_t);
static_assert(kMaxIdentifiedBodyBytes < std::numeric_limits<std::uint32_t>::max());

[[nodiscard]] std::unexpected<Error> invalid_record() noexcept {
    return failure_with_optional_text(ErrorCode::corruption, "invalid private SQL row record");
}

[[nodiscard]] std::unexpected<Error> row_limit() noexcept {
    return failure_with_optional_text(ErrorCode::limit, "private SQL row extent exceeds limit");
}

/// Return the exact typed width, before deriving a destination span.
[[nodiscard]] std::size_t cell_size(const Value& cell) noexcept {
    return kTagBytes + std::visit(
                           []<typename Cell>(const Cell& value) -> std::size_t {
                               if constexpr (std::same_as<Cell, std::monostate>) {
                                   return 0;
                               } else if constexpr (std::same_as<Cell, std::string>) {
                                   return sizeof(std::uint32_t) + value.size();
                               } else if constexpr (std::same_as<Cell, bool>) {
                                   return sizeof(std::uint8_t);
                               } else if constexpr (std::same_as<Cell, Date>) {
                                   return sizeof(std::uint32_t);
                               } else if constexpr (std::same_as<Cell, Decimal>) {
                                   return sizeof(std::uint64_t) + sizeof(std::uint8_t);
                               } else {
                                   return sizeof(std::uint64_t);
                               }
                           },
                           cell);
}

template <core::UnsignedInteger Integer>
void take_write(std::span<std::byte>& bytes, Integer value) noexcept {
    core::write_le(bytes.first<sizeof(Integer)>(), value);
    bytes = bytes.subspan(sizeof(Integer));
}

/// Encode only admitted typed cells into their premeasured destination.
void encode_cell(std::span<std::byte>& bytes, const Value& cell) noexcept {
    take_write(bytes, static_cast<std::uint8_t>(cell.index()));
    std::visit(
        [&]<typename Cell>(const Cell& value) {
            if constexpr (std::same_as<Cell, std::string>) {
                take_write(bytes, static_cast<std::uint32_t>(value.size()));
                if (!value.empty()) {
                    std::memcpy(bytes.data(), value.data(), value.size());
                    bytes = bytes.subspan(value.size());
                }
            } else if constexpr (std::same_as<Cell, bool>) {
                take_write(bytes, static_cast<std::uint8_t>(value));
            } else if constexpr (std::same_as<Cell, Date>) {
                take_write(bytes, std::bit_cast<std::uint32_t>(value.days_since_epoch()));
            } else if constexpr (std::same_as<Cell, Decimal>) {
                take_write(bytes, std::bit_cast<std::uint64_t>(value.coefficient()));
                take_write(bytes, value.scale());
            } else if constexpr (std::same_as<Cell, Timestamp>) {
                take_write(bytes, std::bit_cast<std::uint64_t>(value.microseconds_since_epoch()));
            } else if constexpr (requires { value.coordinate(); }) {
                take_write(bytes, std::bit_cast<std::uint64_t>(value.coordinate()));
            } else if constexpr (!std::same_as<Cell, std::monostate>) {
                take_write(bytes, std::bit_cast<std::uint64_t>(value));
            }
        },
        cell);
}

template <core::UnsignedInteger Integer>
[[nodiscard]] Result<Integer> take_read(std::span<const std::byte>& bytes) noexcept {
    if (bytes.size() < sizeof(Integer)) {
        return invalid_record();
    }
    const auto value = core::read_le<Integer>(bytes.first<sizeof(Integer)>());
    bytes = bytes.subspan(sizeof(Integer));
    return value;
}

template <typename Scalar> [[nodiscard]] Result<Value> admitted_scalar(Result<Scalar> value) noexcept {
    if (!value) {
        return invalid_record();
    }
    return Value{*value};
}

/// Validate a fixed coordinate before constructing its typed scalar.
[[nodiscard]] Result<Value> decode_coordinate(Tag tag, std::span<const std::byte>& bytes) {
    const auto bits = take_read<std::uint64_t>(bytes);
    if (!bits) {
        return std::unexpected(bits.error());
    }
    const auto integer = std::bit_cast<std::int64_t>(*bits);
    switch (tag) {
    case Tag::bigint:
        return Value{integer};
    case Tag::real:
        return Value{std::bit_cast<double>(*bits)};
    case Tag::timestamp:
        return admitted_scalar(Timestamp::from_microseconds(integer));
    case Tag::decimal: {
        const auto scale = take_read<std::uint8_t>(bytes);
        return scale ? admitted_scalar(Decimal::from_parts(integer, *scale)) : invalid_record();
    }
    case Tag::time:
        return admitted_scalar(Time::from_coordinate(integer));
    case Tag::time_with_zone:
        return admitted_scalar(TimeWithZone::from_coordinate(integer));
    case Tag::timestamp_with_zone:
        return admitted_scalar(TimestampWithZone::from_coordinate(integer));
    case Tag::year_month_interval:
        return admitted_scalar(YearMonthInterval::from_coordinate(integer));
    case Tag::day_time_interval:
        return admitted_scalar(DayTimeInterval::from_coordinate(integer));
    default:
        return invalid_record();
    }
}

/// Consume one cell, preserving input bits and checked lengths.
[[nodiscard]] Result<Value> decode_cell(std::span<const std::byte>& bytes) {
    const auto code = take_read<std::uint8_t>(bytes);
    if (!code) {
        return std::unexpected(code.error());
    }
    const auto tag = static_cast<Tag>(*code);
    switch (tag) {
    case Tag::null:
        return Value{std::monostate{}};
    case Tag::text: {
        const auto length = take_read<std::uint32_t>(bytes);
        if (!length || *length > kMaxTextBytes || *length > bytes.size()) {
            return invalid_record();
        }
        std::string value(*length, '\0');
        std::ranges::copy(bytes.first(*length), std::as_writable_bytes(std::span{value}).begin());
        bytes = bytes.subspan(*length);
        return Value{std::move(value)};
    }
    case Tag::boolean: {
        const auto value = take_read<std::uint8_t>(bytes);
        if (!value || *value > 1) {
            return invalid_record();
        }
        return Value{*value == 1};
    }
    case Tag::date: {
        const auto bits = take_read<std::uint32_t>(bytes);
        return bits ? admitted_scalar(Date::from_days(std::bit_cast<std::int32_t>(*bits))) : invalid_record();
    }
    default:
        return decode_coordinate(tag, bytes);
    }
}

[[nodiscard]] std::uint32_t record_checksum(std::span<const std::byte> metadata,
                                            std::span<const std::byte> body) noexcept {
    storage::detail::StorageCrc32c checksum;
    checksum.update(metadata);
    checksum.update(body);
    return checksum.checksum();
}

} // namespace

struct PagedRowSpool::Windows {
    static constexpr std::size_t kBytes = 16 * 1024;
    std::array<std::byte, kBytes> tail;
    std::array<std::byte, kBytes> cache;
    std::uint64_t transferred = 0;
    std::uint64_t cached_at = 0;
    std::size_t pending = 0;
    std::size_t cached_bytes = 0;
};

PagedRowSpool::PagedRowSpool(std::unique_ptr<vfs::detail::NativeFile> file, std::uint64_t byte_limit,
                             IdentityMode identity, std::unique_ptr<Windows> windows) noexcept
    : file_(std::move(file)), windows_(std::move(windows)), byte_limit_(byte_limit), identity_(identity) {}

PagedRowSpool::~PagedRowSpool() = default;
PagedRowSpool::PagedRowSpool(PagedRowSpool&& other) noexcept = default;

Result<PagedRowSpool> PagedRowSpool::open(std::uint64_t byte_limit, IdentityMode identity,
                                          TransferMode transfer) try {
    const auto minimum = kRecordOverhead + (identity == IdentityMode::row_id ? kIdentityBytes : 0);
    if (byte_limit < minimum || byte_limit > platform::NativeFileBackend::maximum_offset()) {
        return row_limit();
    }
    auto file = vfs::detail::open_private_scratch_file();
    if (!file) {
        return std::unexpected(std::move(file.error()));
    }
    auto windows = identity == IdentityMode::row_id || transfer == TransferMode::windowed
                       ? std::make_unique<Windows>()
                       : nullptr;
    return PagedRowSpool{std::move(*file), byte_limit, identity, std::move(windows)};
} catch (const std::bad_alloc&) {

    return row_limit();
}

void PagedRowSpool::restore_extent(std::uint64_t extent) noexcept {
    assert(extent <= extent_);
    if (windows_) {
        auto& windows = *windows_;
        windows.transferred = std::min(windows.transferred, extent);
        windows.pending = static_cast<std::size_t>(extent - windows.transferred);
        windows.cached_bytes = 0;
    }
    extent_ = extent;
}

Result<void> PagedRowSpool::write_frame(std::span<const std::byte> bytes) {
    if (!windows_) {
        return file_->write(extent_, bytes);
    }
    auto& windows = *windows_;
    if (bytes.size() > Windows::kBytes - windows.pending && windows.pending != 0) {
        const auto sealed = std::span{windows.tail}.first(windows.pending);
        if (auto written = file_->write(windows.transferred, sealed); !written) {
            return written;
        }
        windows.transferred += std::exchange(windows.pending, 0);
    }
    if (bytes.size() > Windows::kBytes) {
        if (auto written = file_->write(windows.transferred, bytes); !written) {
            return written;
        }
        windows.transferred += bytes.size();
    } else {
        std::ranges::copy(bytes, std::span{windows.tail}.subspan(windows.pending).begin());
        windows.pending += bytes.size();
    }
    return {};
}

Result<void> PagedRowSpool::read_bytes(std::uint64_t offset, std::span<std::byte> destination) {
    assert(offset <= extent_ && destination.size() <= extent_ - offset);
    if (!windows_) {
        return file_->read(offset, destination);
    }
    auto& windows = *windows_;
    while (!destination.empty() && offset < windows.transferred) {
        if (offset < windows.cached_at || offset - windows.cached_at >= windows.cached_bytes) {
            const auto begin = offset - offset % Windows::kBytes;
            const auto size = static_cast<std::size_t>(
                std::min<std::uint64_t>(Windows::kBytes, windows.transferred - begin));
            windows.cached_bytes = 0;
            if (auto loaded = file_->read(begin, std::span{windows.cache}.first(size)); !loaded) {
                return loaded;
            }
            windows.cached_at = begin;
            windows.cached_bytes = size;
        }
        const auto within = static_cast<std::size_t>(offset - windows.cached_at);
        const auto count = std::min(destination.size(), windows.cached_bytes - within);
        std::ranges::copy(std::span{windows.cache}.subspan(within, count), destination.begin());
        destination = destination.subspan(count);
        offset += count;
    }
    if (!destination.empty()) {
        const auto within = static_cast<std::size_t>(offset - windows.transferred);
        assert(within <= windows.pending && destination.size() <= windows.pending - within);
        std::ranges::copy(std::span{windows.tail}.subspan(within, destination.size()), destination.begin());
    }
    return {};
}

Result<std::uint64_t> PagedRowSpool::append_body_limit(std::size_t degree, std::uint64_t row_id) const {
    if (!file_) {
        return failure_with_optional_text(ErrorCode::closed, "private SQL rows are closed");
    }
    if ((identity_ == IdentityMode::row_id) != (row_id != 0)) {
        return invalid_record();
    }
    const auto available = byte_limit_ - extent_;
    const auto identity_bytes = identity_ == IdentityMode::row_id ? kIdentityBytes : 0;
    if (degree > kMaxColumns || available < kRecordOverhead + identity_bytes) {
        return row_limit();
    }
    const auto max_body = identity_ == IdentityMode::row_id ? kMaxIdentifiedBodyBytes : kMaxBodyBytes;
    return std::min<std::uint64_t>(max_body, available - kRecordOverhead);
}

std::span<std::byte> PagedRowSpool::prepare_frame(std::size_t degree, std::size_t body_size,
                                                  std::uint64_t row_id) {
    bytes_.resize(kRecordOverhead + body_size);
    auto metadata = std::span{bytes_}.first<kMetadataBytes>();
    std::span<std::byte> header = metadata;
    take_write(header, static_cast<std::uint32_t>(body_size));
    take_write(header, static_cast<std::uint32_t>(degree));
    auto cells = std::span{bytes_}.subspan(kRecordOverhead);
    if (identity_ == IdentityMode::row_id) {
        take_write(cells, row_id);
    }
    return cells;
}

Result<std::uint64_t> PagedRowSpool::finish_frame() {
    auto checksum = std::span{bytes_}.subspan(kMetadataBytes, sizeof(std::uint32_t));
    take_write(checksum, record_checksum(std::span{bytes_}.first<kMetadataBytes>(),
                                         std::span{bytes_}.subspan(kRecordOverhead)));
    if (auto written = write_frame(bytes_); !written) {
        return std::unexpected(std::move(written.error()));
    }
    return std::exchange(extent_, extent_ + bytes_.size());
}

Result<std::uint64_t> PagedRowSpool::append(const Row& row, std::uint64_t row_id) try {
    auto body_limit = append_body_limit(row.values.size(), row_id);
    if (!body_limit) {
        return std::unexpected(std::move(body_limit.error()));
    }
    const auto identity_bytes = identity_ == IdentityMode::row_id ? kIdentityBytes : 0;
    std::size_t body_size = identity_bytes;
    for (const auto& cell : row.values) {
        const auto* string = std::get_if<std::string>(&cell);
        if (string && string->size() > kMaxTextBytes) {
            return row_limit();
        }
        const auto width = cell_size(cell);
        if (width > *body_limit - body_size) {
            return row_limit();
        }
        body_size += width;
    }

    auto remaining = prepare_frame(row.values.size(), body_size, row_id);
    for (const auto& cell : row.values) {
        encode_cell(remaining, cell);
    }
    assert(remaining.empty());
    return finish_frame();
} catch (const std::bad_alloc&) {

    return row_limit();
}

template <typename Cells>
    requires(std::same_as<Cells, std::span<const std::int64_t>> ||
             std::same_as<Cells, storage::paged::CheckedInlineBigintStream>)
Result<std::uint64_t> PagedRowSpool::append_bigint_cells(Cells values, std::uint64_t row_id) try {
    auto body_limit = append_body_limit(values.size(), row_id);
    if (!body_limit) {
        return std::unexpected(std::move(body_limit.error()));
    }
    constexpr auto stride = storage::paged::kInlineBigintCellBytes;
    static_assert(stride == kTagBytes + sizeof(std::uint64_t));
    static_assert(storage::paged::kInlineBigintCellTag == std::to_underlying(Tag::bigint));
    const auto identity_bytes = identity_ == IdentityMode::row_id ? kIdentityBytes : 0;
    if (storage::paged::inline_bigint_row_extent(values.size()) == 0 ||
        values.size() > (*body_limit - identity_bytes) / stride) {
        return row_limit();
    }
    if constexpr (std::same_as<Cells, storage::paged::CheckedInlineBigintStream>) {
        // A checked stream may borrow any of the three buffers invalidated by spool operations.
        const auto source = values.cells();
        const auto aliases = [source](std::span<const std::byte> live) {
            const std::less<const std::byte*> before;
            return !live.empty() && before(source.data(), live.data() + live.size()) &&
                   before(live.data(), source.data() + source.size());
        };
        if (aliases(bytes_) ||
            (windows_ && (aliases(std::span{windows_->cache}.first(windows_->cached_bytes)) ||
                          aliases(std::span{windows_->tail}.first(windows_->pending))))) {
            return failure_with_optional_text(ErrorCode::invalid_argument,
                                              "private BIGINT stream aliases its append buffer");
        }
    }
    auto cells = prepare_frame(values.size(), identity_bytes + values.size() * stride, row_id);
    if constexpr (std::same_as<Cells, storage::paged::CheckedInlineBigintStream>) {
        std::ranges::copy(values.cells(), cells.begin());
    } else if (auto encoded = storage::paged::encode_inline_bigint_cells(values, cells); !encoded) {
        return std::unexpected(std::move(encoded.error()));
    }
    return finish_frame();
} catch (const std::bad_alloc&) {

    return row_limit();
}

Result<std::uint64_t> PagedRowSpool::append_bigints(std::span<const std::int64_t> values,
                                                    std::uint64_t row_id) {
    return append_bigint_cells(values, row_id);
}

Result<std::uint64_t> PagedRowSpool::append_bigints(storage::paged::CheckedInlineBigintStream values,
                                                    std::uint64_t row_id) {
    return append_bigint_cells(values, row_id);
}

Result<PagedRowSpool::CheckedFrame> PagedRowSpool::read_frame(std::uint64_t offset) {
    if (!file_) {
        return failure_with_optional_text(ErrorCode::closed, "private SQL rows are closed");
    }
    if (offset > extent_ || extent_ - offset < kRecordOverhead) {
        return invalid_record();
    }
    std::array<std::byte, kRecordOverhead> header{};
    if (auto loaded = read_bytes(offset, header); !loaded) {
        return std::unexpected(std::move(loaded.error()));
    }
    const std::span metadata = std::span{header}.first<kMetadataBytes>();
    const auto body_size = core::read_le<std::uint32_t>(metadata.first<sizeof(std::uint32_t)>());
    const auto degree = core::read_le<std::uint32_t>(metadata.last<sizeof(std::uint32_t)>());
    const auto checksum = core::read_le<std::uint32_t>(std::span{header}.last<sizeof(std::uint32_t)>());
    const auto max_body = identity_ == IdentityMode::row_id ? kMaxIdentifiedBodyBytes : kMaxBodyBytes;
    if (degree > kMaxColumns || degree > body_size || body_size > max_body ||
        body_size > extent_ - offset - kRecordOverhead) {
        return invalid_record();
    }
    // The caller consumes this view synchronously before any further spool operation.
    const auto body_offset = offset + kRecordOverhead;
    std::span<const std::byte> body;
    if (windows_ && body_size != 0) {
        const auto& windows = *windows_;
        const bool pending = body_offset >= windows.transferred;
        const auto base = pending ? windows.transferred : windows.cached_at;
        const auto live = pending ? std::span{windows.tail}.first(windows.pending)
                                  : std::span{windows.cache}.first(windows.cached_bytes);
        if (body_offset >= base && body_offset - base <= live.size()) {
            const auto suffix = live.subspan(static_cast<std::size_t>(body_offset - base));
            if (body_size <= suffix.size()) {
                body = suffix.first(body_size);
            }
        }
    }
    if (body.size() != body_size) {
        bytes_.resize(body_size);
        if (auto loaded = read_bytes(body_offset, bytes_); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        body = bytes_;
    }
    if (record_checksum(metadata, body) != checksum) {
        return invalid_record();
    }
    return CheckedFrame{degree, body_size, body};
}

std::optional<std::uint64_t>
PagedRowSpool::decode_identity(std::span<const std::byte>& bytes) const noexcept {
    if (identity_ == IdentityMode::row_id) {
        if (bytes.size() < kIdentityBytes) {
            return std::nullopt;
        }
        const auto decoded = core::read_le<std::uint64_t>(bytes.first<kIdentityBytes>());
        if (decoded == 0) {
            return std::nullopt;
        }
        bytes = bytes.subspan(kIdentityBytes);
        return decoded;
    }
    return 0;
}

Result<Row> PagedRowSpool::decode_frame(CheckedFrame frame, std::uint64_t& id) const {
    Row row;
    row.values.reserve(frame.degree);
    auto remaining = frame.body;
    const auto identity = decode_identity(remaining);
    if (!identity) {
        return invalid_record();
    }
    for (std::uint32_t index = 0; index < frame.degree; ++index) {
        auto cell = decode_cell(remaining);
        if (!cell) {
            return std::unexpected(std::move(cell.error()));
        }
        row.values.push_back(std::move(*cell));
    }
    if (!remaining.empty()) {
        return invalid_record();
    }
    id = *identity;
    return row;
}

Result<Row> PagedRowSpool::read(std::uint64_t offset, std::uint64_t* successor, std::uint64_t* row_id) try {
    auto frame = read_frame(offset);
    if (!frame) {
        return std::unexpected(std::move(frame.error()));
    }
    std::uint64_t id = 0;
    auto row = decode_frame(*frame, id);
    if (!row) {
        return row;
    }
    if (successor) {
        // The frame extent was checked against the remaining file size before decoding.
        *successor = offset + kRecordOverhead + frame->body_size;
    }
    if (row_id) {
        *row_id = id;
    }
    return row;
} catch (const std::bad_alloc&) {

    return row_limit();
}

Result<PagedPrivateRow> PagedRowSpool::read_bigint_stream(std::uint64_t offset, std::size_t width) try {
    auto frame = read_frame(offset);
    if (!frame) {
        return std::unexpected(std::move(frame.error()));
    }
    static_assert(storage::paged::kInlineBigintCellBytes == kTagBytes + sizeof(std::uint64_t));
    static_assert(storage::paged::kInlineBigintCellTag == std::to_underlying(Tag::bigint));
    if (frame->degree == width) {
        auto cells = frame->body;
        if (const auto id = decode_identity(cells); id) {
            if (const auto stream = storage::paged::CheckedInlineBigintStream::bind(cells, width)) {
                return PagedPrivateRow{*id, *stream};
            }
        }
    }
    std::uint64_t id = 0;
    return decode_frame(*frame, id).transform([&](Row&& row) { return PagedPrivateRow{id, std::move(row)}; });
} catch (const std::bad_alloc&) {

    return row_limit();
}

} // namespace glifistore::detail
