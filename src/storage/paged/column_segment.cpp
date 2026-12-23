// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/column_segment.hpp"

#include "glifistore/concurrency/parallel_executor.hpp"
#include "storage/column/bigint_column_block.hpp"
#include "storage/paged/schema.hpp"
#include "storage/paged/segment_coordinate.hpp"
#include "storage/paged/wire_fields.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <limits>
#include <new>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

namespace glifistore::storage::paged {
namespace {

using wire_fields::get;
using wire_fields::get_ref;
using wire_fields::put;
using wire_fields::put_ref;

constexpr std::array kManifestTag{std::byte{'G'}, std::byte{'C'}, std::byte{'M'}, std::byte{'3'}};
constexpr std::array kDirectoryTag{std::byte{'G'}, std::byte{'C'}, std::byte{'D'}, std::byte{'3'}};
constexpr std::array kWitnessTag{std::byte{'G'}, std::byte{'C'}, std::byte{'W'}, std::byte{'3'}};
constexpr std::array kGroupTag{std::byte{'G'}, std::byte{'C'}, std::byte{'P'}, std::byte{'3'}};
constexpr std::array kCarrierTag{std::byte{'G'}, std::byte{'C'}, std::byte{'S'}, std::byte{'3'}};
constexpr std::size_t kManifestBytes = 64;
constexpr std::size_t kDirectoryPrefix = 40;
constexpr std::size_t kWitnessPrefix = 40;
constexpr std::size_t kGroupPrefix = 48;
constexpr std::size_t kCarrierPrefix = 48;
constexpr std::size_t kRefBytes = 16;
constexpr std::size_t kWitnessBytes = 16;
constexpr std::size_t kTileRows = detail::kBigintColumnBlockRows;
constexpr std::size_t kGroupTiles = 7;
constexpr std::size_t kGroupRows = kGroupTiles * kTileRows;
constexpr std::size_t kPackedWitnessTiles = 3;
constexpr std::size_t kPackedWitnessRows = kPackedWitnessTiles * kTileRows;
constexpr std::uint32_t kPackedWitnessMode = 1;
constexpr std::uint32_t kPackedGroupMode = 2;
constexpr std::uint32_t kTypedCoordinateMode = 3;
constexpr std::size_t kMinParallelColumns = 8;
constexpr std::size_t kMaxParallelColumns = 32;
constexpr std::size_t kRadix = (kPagePayloadBytes - kDirectoryPrefix) / kRefBytes;
constexpr std::size_t kDirectoryLevels = 5;
constexpr std::size_t kMaxRawCacheColumns = 256;
constexpr auto kUnreadOrdinal = std::numeric_limits<std::uint64_t>::max();
static_assert(kGroupPrefix + kGroupTiles * (2 + detail::kBigintColumnBlockBytes) <= kPagePayloadBytes);
constexpr auto kMaxGroupBytes = kGroupPrefix + kGroupTiles * (2 + detail::kBigintColumnBlockBytes);
static_assert(kCarrierPrefix + sizeof(std::uint16_t) + kMaxGroupBytes <= kPagePayloadBytes);

[[nodiscard]] constexpr std::uint64_t rounded_count(std::uint64_t count, std::uint64_t stride) noexcept {
    return (count - 1) / stride + 1;
}

[[nodiscard]] constexpr std::uint64_t child_slots(std::size_t level) noexcept {
    std::uint64_t result = 1;
    for (std::size_t depth = 0; depth < level; ++depth) {
        result *= kRadix;
    }
    return result;
}

static_assert(child_slots(kDirectoryLevels) >= kMaxPageId);
static_assert(kPackedWitnessRows <= (kPagePayloadBytes - kWitnessPrefix) / kWitnessBytes);

[[nodiscard]] constexpr std::size_t preferred_witness_tiles(std::uint64_t rows) noexcept {
    return rows > kTileRows ? kPackedWitnessTiles : 1;
}

struct SegmentShape {
    std::uint64_t rows;
    std::size_t columns;
    std::uint64_t slots;
    std::uint64_t pages;
    std::size_t root_level;
    std::size_t witness_page_rows;
    std::size_t full_group_witnesses;
    bool packed_groups;
    bool typed_coordinates;

    [[nodiscard]] std::size_t group_stride() const noexcept {
        return full_group_witnesses + columns;
    }

    [[nodiscard]] std::uint64_t group_slot(std::uint64_t first) const noexcept {
        return (first / kGroupRows) * group_stride();
    }

    [[nodiscard]] std::size_t group_rows(std::uint64_t first) const noexcept {
        return static_cast<std::size_t>(std::min<std::uint64_t>(kGroupRows, rows - first));
    }

    [[nodiscard]] std::size_t tile_rows(std::uint64_t first) const noexcept {
        return static_cast<std::size_t>(std::min<std::uint64_t>(kTileRows, rows - first));
    }

    [[nodiscard]] std::size_t group_witnesses(std::uint64_t first) const noexcept {
        return static_cast<std::size_t>(rounded_count(group_rows(first), witness_page_rows));
    }

    [[nodiscard]] std::uint64_t witness_first(std::uint64_t ordinal) const noexcept {
        const auto group = ordinal / kGroupRows * kGroupRows;
        return group + (ordinal - group) / witness_page_rows * witness_page_rows;
    }

    [[nodiscard]] std::size_t witness_rows(std::uint64_t first) const noexcept {
        const auto group = first / kGroupRows * kGroupRows;
        return std::min(witness_page_rows, group_rows(group) - static_cast<std::size_t>(first - group));
    }

    [[nodiscard]] std::size_t children(std::size_t level, std::uint64_t first_slot) const noexcept {
        return static_cast<std::size_t>(
            std::min<std::uint64_t>(kRadix, rounded_count(slots - first_slot, child_slots(level))));
    }
};

[[nodiscard]] Result<SegmentShape> segment_shape(std::uint64_t rows, std::size_t columns,
                                                 std::size_t witness_tiles, bool packed_groups = false,
                                                 bool typed_coordinates = false) {
    if (rows == 0 || columns == 0 || columns > kMaxSchemaColumns) {
        return page_error(ErrorCode::invalid_argument, "invalid paged column segment dimensions");
    }
    const auto tiles = rounded_count(rows, kTileRows);
    const auto groups = rounded_count(tiles, kGroupTiles);
    if (tiles >= kMaxPageId) {
        return page_error(ErrorCode::limit, "paged column segment address space exhausted");
    }
    // At most one witness page per logical tile; only the last group's count can differ.
    const auto full_witnesses = rounded_count(kGroupTiles, witness_tiles);
    const auto last_tiles = (tiles - 1) % kGroupTiles + 1;
    const auto witnesses = (groups - 1) * full_witnesses + rounded_count(last_tiles, witness_tiles);
    if (groups > (kMaxPageId - witnesses) / columns) {
        return page_error(ErrorCode::limit, "paged column segment address space exhausted");
    }
    const auto slots = witnesses + groups * columns;
    auto pages = slots;
    auto nodes = slots;
    std::size_t root_level = 0;
    for (;;) {
        nodes = rounded_count(nodes, kRadix);
        if (nodes >= kMaxPageId - pages) {
            return page_error(ErrorCode::limit, "paged column segment address space exhausted");
        }
        pages += nodes;
        if (nodes == 1) {
            return SegmentShape{rows,
                                columns,
                                slots,
                                pages + 1,
                                root_level,
                                witness_tiles * kTileRows,
                                static_cast<std::size_t>(full_witnesses),
                                packed_groups,
                                typed_coordinates};
        }
        ++root_level;
    }
}

[[nodiscard]] bool valid_owner(Identity identity, const ColumnSegmentBinding& owner) noexcept {
    return identity != Identity{} && owner.table != 0 && owner.schema_version != 0 && owner.segment != 0;
}

[[nodiscard]] bool bigint_schema(std::span<const Column> columns) noexcept {
    return std::ranges::all_of(columns, [](const Column& column) { return column.type == SqlType::bigint; });
}

[[nodiscard]] bool valid_edge(PageRef parent, PageRef child) noexcept {
    return child.id != parent.id && valid_ref(child, kMaxPageId, parent.birth);
}

void put_owner(std::span<std::byte> bytes, const ColumnSegmentBinding& owner) noexcept {
    put(bytes, 8, owner.table);
    put(bytes, 16, owner.schema_version);
    put(bytes, 24, owner.segment);
}

[[nodiscard]] ColumnSegmentBinding read_owner(std::span<const std::byte> bytes) noexcept {
    return {get<std::uint64_t>(bytes, 8), get<std::uint64_t>(bytes, 16), get<std::uint64_t>(bytes, 24)};
}

[[nodiscard]] Result<std::span<const std::byte>> checked_body(const PageImage& page, const Anchor& anchor,
                                                              PageRef ref, PageKind kind) {
    auto envelope = decode_page(page);
    if (!envelope) {
        return std::unexpected(std::move(envelope.error()));
    }
    if (envelope->identity != anchor.identity || envelope->ref != ref || envelope->kind != kind) {
        return page_error(ErrorCode::corruption, "paged column segment envelope differs");
    }
    return std::span{page}.subspan(kPageHeaderBytes, envelope->payload_size);
}

struct ColumnGroup {
    std::array<std::span<const std::byte>, kGroupTiles> blocks;
};

[[nodiscard]] Result<ColumnGroup> open_group_body(std::span<const std::byte> body,
                                                  const ColumnSegmentBinding& owner, std::uint64_t first,
                                                  std::size_t rows, std::size_t column,
                                                  std::uint32_t type_tag) {
    const auto count = static_cast<std::size_t>(rounded_count(rows, kTileRows));
    if (body.size() < kGroupPrefix + count * 2 || !std::ranges::equal(body.first(4), kGroupTag) ||
        get<std::uint16_t>(body, 4) != rows || get<std::uint16_t>(body, 6) != count ||
        read_owner(body) != owner || get<std::uint64_t>(body, 32) != first ||
        get<std::uint32_t>(body, 40) != column || get<std::uint32_t>(body, 44) != type_tag) {
        return page_error(ErrorCode::corruption, "paged BIGINT column group owner or extent differs");
    }
    ColumnGroup result{};
    auto offset = kGroupPrefix + count * 2;
    for (std::size_t index = 0; index < count; ++index) {
        const auto length = get<std::uint16_t>(body, kGroupPrefix + index * 2);
        if (length == 0 || length > detail::kBigintColumnBlockBytes || length > body.size() - offset) {
            return page_error(ErrorCode::corruption, "invalid paged BIGINT column group block length");
        }
        result.blocks[index] = body.subspan(offset, length);
        offset += length;
    }
    if (offset != body.size()) {
        return page_error(ErrorCode::corruption, "trailing bytes in paged BIGINT column group");
    }
    return result;
}

[[nodiscard]] Result<ColumnGroup> open_group(const PageImage& page, const Anchor& anchor, PageRef ref,
                                             const ColumnSegmentBinding& owner, std::uint64_t first,
                                             std::size_t rows, std::size_t column, std::uint32_t type_tag) {
    auto body = checked_body(page, anchor, ref, PageKind::column_block);
    if (!body) {
        return std::unexpected(std::move(body.error()));
    }
    return open_group_body(*body, owner, first, rows, column, type_tag);
}

/// A checked immutable physical carrier, or one ordinary payload in mode two.
struct CarrierView {
    std::uint64_t first;
    std::size_t first_column;
    std::size_t count;
    std::array<std::span<const std::byte>, kMaxParallelColumns> payloads;
};

[[nodiscard]] Result<CarrierView> open_carrier(const PageImage& page, const Anchor& anchor, PageRef ref,
                                               const ColumnSegmentBinding& owner, std::uint64_t first,
                                               std::size_t rows, std::size_t column, std::size_t columns) {
    auto body = checked_body(page, anchor, ref, PageKind::column_block);
    if (!body) {
        return std::unexpected(std::move(body.error()));
    }
    CarrierView result{first, column, 1, {}};
    if (body->size() < 4 || !std::ranges::equal(body->first(4), kCarrierTag)) {
        result.payloads[0] = *body;
        return result;
    }
    if (body->size() < kCarrierPrefix || read_owner(*body) != owner || get<std::uint16_t>(*body, 6) != rows ||
        get<std::uint64_t>(*body, 32) != first || get<std::uint32_t>(*body, 44) != 0) {
        return page_error(ErrorCode::corruption, "paged BIGINT column carrier owner or extent differs");
    }
    const auto count = static_cast<std::size_t>(get<std::uint16_t>(*body, 4));
    const auto begin = static_cast<std::size_t>(get<std::uint32_t>(*body, 40));
    if (count < 2 || count > kMaxParallelColumns || begin > column || column - begin >= count ||
        begin >= columns || count > columns - begin ||
        body->size() < kCarrierPrefix + count * sizeof(std::uint16_t)) {
        return page_error(ErrorCode::corruption, "paged BIGINT column carrier owner or extent differs");
    }
    result.first_column = begin;
    result.count = count;
    auto offset = kCarrierPrefix + count * sizeof(std::uint16_t);
    for (std::size_t index = 0; index < count; ++index) {
        const auto length = get<std::uint16_t>(*body, kCarrierPrefix + index * sizeof(std::uint16_t));
        if (length < kGroupPrefix || length > kMaxGroupBytes || length > body->size() - offset) {
            return page_error(ErrorCode::corruption, "invalid paged BIGINT column carrier group length");
        }
        result.payloads[index] = body->subspan(offset, length);
        offset += length;
    }
    if (offset != body->size()) {
        return page_error(ErrorCode::corruption, "trailing bytes in paged BIGINT column carrier");
    }
    return result;
}

using SegmentRetainedReader =
    std::function<Result<std::optional<PageRef>>(std::optional<std::size_t>, std::uint64_t, std::uint64_t)>;

class SegmentWriter {
  public:
    SegmentWriter(Identity file_identity, const ColumnSegmentBinding& binding, SegmentShape extent,
                  std::span<const Column> columns, const SegmentWitnessReader& witness,
                  const ColumnSegmentBlockSource& source, const SegmentPageAppender& append,
                  const BigintSegmentWorkers* workers,
                  const SegmentRetainedReader* retained = nullptr) noexcept
        : identity_(file_identity), owner_(binding), shape_(extent), columns_(columns), witness_(witness),
          source_(source), append_(append), workers_(workers), retained_(retained) {}

    [[nodiscard]] Result<PageRef> run() {
        auto root = directory(shape_.root_level, 0);
        if (!root) {
            return root;
        }
        return append_([&](PageRef ref) -> Result<PageImage> {
            if (!valid_edge(ref, *root)) {
                return page_error(ErrorCode::invalid_argument, "invalid private segment directory root");
            }
            std::array<std::byte, kManifestBytes> bytes{};
            std::ranges::copy(kManifestTag, bytes.begin());
            const auto mode = shape_.typed_coordinates                         ? kTypedCoordinateMode
                              : shape_.packed_groups                           ? kPackedGroupMode
                              : shape_.witness_page_rows == kPackedWitnessRows ? kPackedWitnessMode
                                                                               : 0U;
            put(bytes, 4, mode);
            put_owner(bytes, owner_);
            put(bytes, 32, shape_.rows);
            put(bytes, 40, static_cast<std::uint32_t>(shape_.columns));
            put_ref(bytes, 48, *root);
            return encode_page(PageKind::segment_manifest, ref, identity_, bytes);
        });
    }

  private:
    [[nodiscard]] Result<PageRef> directory(std::size_t level, std::uint64_t first) {
        if (retained_) {
            const auto count = std::min(shape_.slots - first, child_slots(level + 1));
            auto reused = (*retained_)(level, first, count);
            if (!reused) {
                return std::unexpected(std::move(reused.error()));
            }
            if (*reused) {
                return **reused;
            }
        }
        std::array<PageRef, kRadix> buffer;
        const auto children = std::span{buffer}.first(shape_.children(level, first));
        auto slot = first;
        for (auto& reference : children) {
            auto child = level == 0 ? terminal(slot) : directory(level - 1, slot);
            if (!child) {
                return child;
            }
            reference = *child;
            slot += child_slots(level);
        }
        return append_([&](PageRef ref) -> Result<PageImage> {
            std::array<std::byte, kPagePayloadBytes> encoded;
            const auto body = std::span{encoded}.first(kDirectoryPrefix + children.size() * kRefBytes);
            std::ranges::copy(kDirectoryTag, body.begin());
            put(body, 4, static_cast<std::uint16_t>(level));
            put(body, 6, static_cast<std::uint16_t>(children.size()));
            put_owner(body, owner_);
            put(body, 32, first);
            auto offset = kDirectoryPrefix;
            for (const auto child : children) {
                if (!valid_edge(ref, child)) {
                    return page_error(ErrorCode::invalid_argument, "invalid private segment directory edge");
                }
                put_ref(body, offset, child);
                offset += kRefBytes;
            }
            return encode_page(PageKind::column_directory, ref, identity_, body);
        });
    }

    [[nodiscard]] Result<PageRef> terminal(std::uint64_t slot) {
        if (retained_) {
            auto reused = (*retained_)(std::nullopt, slot, 1);
            if (!reused) {
                return std::unexpected(std::move(reused.error()));
            }
            if (*reused) {
                return **reused;
            }
        }
        const auto stride = shape_.group_stride();
        const auto first = (slot / stride) * kGroupRows;
        const auto local = static_cast<std::size_t>(slot % stride);
        const auto witnesses = shape_.group_witnesses(first);
        if (local < witnesses) {
            return write_witness(first + local * shape_.witness_page_rows);
        }
        if (slot < packed_end_) {
            return packed_ref_;
        }
        return write_group(first, local - witnesses, slot);
    }

    [[nodiscard]] Result<PageRef> write_witness(std::uint64_t first) {
        return append_([&](PageRef ref) -> Result<PageImage> {
            std::array<std::byte, kWitnessPrefix + kPackedWitnessRows * kWitnessBytes> buffer;
            const auto rows = shape_.witness_rows(first);
            const auto body = std::span{buffer}.first(kWitnessPrefix + rows * kWitnessBytes);
            std::ranges::copy(kWitnessTag, body.begin());
            put(body, 4, static_cast<std::uint16_t>(rows));
            put(body, 6, std::uint16_t{0});
            put_owner(body, owner_);
            put(body, 32, first);
            for (std::size_t lane = 0; lane < rows; ++lane) {
                auto row = witness_(first + lane);
                if (!row) {
                    return std::unexpected(std::move(row.error()));
                }
                if (row->row_id <= previous_row_ || row->version == 0 || row->version > ref.birth) {
                    return page_error(ErrorCode::invalid_argument,
                                      "invalid private column segment row witness");
                }
                put(body, kWitnessPrefix + lane * kWitnessBytes, row->row_id);
                put(body, kWitnessPrefix + lane * kWitnessBytes + 8, row->version);
                previous_row_ = row->row_id;
            }
            return encode_page(PageKind::column_directory, ref, identity_, body);
        });
    }

    struct PreparedColumn {
        std::array<std::byte, kPagePayloadBytes> body;
        Result<std::size_t> extent;
    };

    struct PreparedGroup {
        explicit PreparedGroup(std::size_t width) : lanes(kGroupRows * width), columns(width) {}

        std::vector<std::int64_t> lanes;
        std::vector<PreparedColumn> columns;
        std::uint64_t first = kUnreadOrdinal;
    };

    /// Encode the same canonical payload from either caller-owned tile storage or an immutable group.
    template <typename Read>
        requires std::same_as<std::invoke_result_t<const Read&, std::uint64_t, std::size_t>,
                              Result<ColumnVector<const std::int64_t>>>
    [[nodiscard]] Result<std::size_t> encode_group(std::uint64_t first, std::size_t column,
                                                   std::span<std::byte> body, const Read& read) const {
        const auto rows = shape_.group_rows(first);
        const auto tiles = static_cast<std::size_t>(rounded_count(rows, kTileRows));
        std::ranges::copy(kGroupTag, body.begin());
        put(body, 4, static_cast<std::uint16_t>(rows));
        put(body, 6, static_cast<std::uint16_t>(tiles));
        put_owner(body, owner_);
        put(body, 32, first);
        put(body, 40, static_cast<std::uint32_t>(column));
        const auto& schema = columns_[column];
        const auto type_tag =
            shape_.typed_coordinates ? std::uint32_t{*detail::sql_type_tag(schema.type)} : 0U;
        put(body, 44, type_tag);

        const auto nullable = schema.nullable;
        auto offset = kGroupPrefix + tiles * 2;
        for (std::size_t tile = 0; tile < tiles; ++tile) {
            const auto ordinal = first + tile * kTileRows;
            auto input = read(ordinal, shape_.tile_rows(ordinal));
            if (!input) {
                return std::unexpected(std::move(input.error()));
            }
            auto bytes = detail::encode_bigint_column_block(*input, nullable);
            if (!bytes) {
                return std::unexpected(std::move(bytes.error()));
            }
            // The common block encoder has admitted bitmap shape, nullability and lane count.
            if (shape_.typed_coordinates && schema.type != SqlType::bigint) {
                for (std::size_t lane = 0; lane < input->values.size(); ++lane) {
                    if ((input->validity.empty() ||
                         ((input->validity[lane / 64] >> (lane % 64)) & 1U) != 0) &&
                        !decode_segment_coordinate(schema, input->values[lane])) {
                        return page_error(ErrorCode::invalid_argument,
                                          "invalid private typed segment coordinate");
                    }
                }
            }
            put(body, kGroupPrefix + tile * 2, static_cast<std::uint16_t>(bytes->size()));
            std::ranges::copy(*bytes, body.subspan(offset).begin());
            offset += bytes->size();
        }
        return offset;
    }

    [[nodiscard]] Result<bool> prepare_group(std::uint64_t first) {
        if (!prepared_) {
            try {
                prepared_.emplace(columns_.size());
            } catch (const std::bad_alloc&) {
                workers_ = nullptr;
                return false;
            }
        }
        auto& group = *prepared_;
        if (group.first == first) {
            return true;
        }
        const auto rows = shape_.group_rows(first);
        const auto lanes = std::span{group.lanes}.first(rows * columns_.size());
        if (auto loaded = workers_->read(first, lanes); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        const std::span<const std::int64_t> input = lanes;
        const auto completed = workers_->executor.parallel_for(columns_.size(), [&](std::size_t column) {
            const auto cells = input.subspan(column * rows, rows);
            const auto read = [&](std::uint64_t ordinal,
                                  std::size_t count) -> Result<ColumnVector<const std::int64_t>> {
                return ColumnVector<const std::int64_t>{
                    cells.subspan(static_cast<std::size_t>(ordinal - first), count), {}};
            };
            auto& output = group.columns[column];
            output.extent = encode_group(first, column, output.body, read);
        });
        if (!completed) {
            prepared_.reset();
            workers_ = nullptr;
            return false;
        }
        group.first = first;
        return true;
    }

    [[nodiscard]] Result<std::size_t> encode_scalar_group(std::uint64_t first, std::size_t column,
                                                          std::span<std::byte> buffer) const {
        std::array<std::int64_t, kTileRows> values{};
        detail::BigintBlockSelection bitmap{};
        const auto read = [&](std::uint64_t ordinal,
                              std::size_t count) -> Result<ColumnVector<const std::int64_t>> {
            bitmap = {};
            auto lanes = std::span{values}.first(count);
            const auto validity = std::span{bitmap}.first(columns_[column].nullable ? (count + 63) / 64 : 0);
            if (auto loaded = source_(ordinal, static_cast<std::uint32_t>(column), lanes, validity);
                !loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
            return ColumnVector<const std::int64_t>{lanes, validity};
        };
        return encode_group(first, column, buffer, read);
    }

    /// Retain the single scalar lookahead across an overflow or deferred error boundary.
    [[nodiscard]] PreparedColumn& scalar_column(std::uint64_t first, std::size_t column, std::uint64_t slot) {
        if (scalar_slot_ != slot) {
            scalar_slot_ = slot;
            try {
                scalar_.extent = encode_scalar_group(first, column, scalar_.body);
            } catch (const std::bad_alloc&) {
                scalar_.extent = page_error(ErrorCode::limit, "cannot prepare paged BIGINT column segment");
            }
        }
        return scalar_;
    }

    /// Pack the maximal successful adjacent prefix and defer any later error to its own append.
    template <typename Read>
        requires std::same_as<std::invoke_result_t<const Read&, std::size_t, std::uint64_t>, PreparedColumn&>
    [[nodiscard]] Result<PageImage> seal_prefix(PageRef ref, std::uint64_t first, std::size_t column,
                                                std::uint64_t slot, std::size_t& packed_count,
                                                const Read& read) {
        const auto bound =
            std::min(columns_.size() - column, kRadix - static_cast<std::size_t>(slot % kRadix));
        std::array<std::byte, kPagePayloadBytes> buffer;
        std::array<std::uint16_t, kMaxParallelColumns> lengths;
        auto offset = kCarrierPrefix;
        packed_count = 0;
        for (std::size_t index = 0; index < bound; ++index) {
            auto& group = read(column + index, slot + index);
            if (!group.extent) {
                if (packed_count == 0) {
                    return std::unexpected(std::move(group.extent.error()));
                }
                break;
            }
            if (*group.extent + (index + 1) * sizeof(std::uint16_t) > kPagePayloadBytes - offset) {
                break;
            }
            lengths[index] = static_cast<std::uint16_t>(*group.extent);
            const auto payload = std::span{group.body}.first(*group.extent);
            std::ranges::copy(payload, std::span{buffer}.subspan(offset).begin());
            offset += payload.size();
            ++packed_count;
        }
        if (packed_count == 1) {
            return encode_page(PageKind::column_block, ref, identity_,
                               std::span{buffer}.subspan(kCarrierPrefix, lengths[0]));
        }
        // Every admissible individual group fits, and a failed initial encoder already returned.
        assert(packed_count > 1);
        const auto length_bytes = packed_count * sizeof(std::uint16_t);
        const auto body = std::span{buffer}.first(offset + length_bytes);
        std::ranges::copy_backward(body.subspan(kCarrierPrefix, offset - kCarrierPrefix), body.end());
        std::ranges::copy(kCarrierTag, body.begin());
        put(body, 4, static_cast<std::uint16_t>(packed_count));
        put(body, 6, static_cast<std::uint16_t>(shape_.group_rows(first)));
        put_owner(body, owner_);
        put(body, 32, first);
        put(body, 40, static_cast<std::uint32_t>(column));
        put(body, 44, std::uint32_t{0});
        for (std::size_t index = 0; index < packed_count; ++index) {
            put(body, kCarrierPrefix + index * sizeof(std::uint16_t), lengths[index]);
        }
        return encode_page(PageKind::column_block, ref, identity_, body);
    }

    [[nodiscard]] Result<PageRef> write_group(std::uint64_t first, std::size_t column, std::uint64_t slot) {
        std::size_t packed_count = 1;
        auto result = append_([&](PageRef ref) -> Result<PageImage> {
            if (workers_ && shape_.group_rows(first) >= 2 * kTileRows) {
                auto prepared = prepare_group(first);
                if (!prepared) {
                    return std::unexpected(std::move(prepared.error()));
                }
                if (*prepared) {
                    return seal_prefix(ref, first, column, slot, packed_count,
                                       [&](std::size_t index, std::uint64_t) -> PreparedColumn& {
                                           return prepared_->columns[index];
                                       });
                }
            }
            if (shape_.packed_groups) {
                return seal_prefix(ref, first, column, slot, packed_count,
                                   [&](std::size_t index, std::uint64_t coordinate) -> PreparedColumn& {
                                       return scalar_column(first, index, coordinate);
                                   });
            }
            std::array<std::byte, kPagePayloadBytes> buffer;
            auto extent = encode_scalar_group(first, column, buffer);
            if (!extent) {
                return std::unexpected(std::move(extent.error()));
            }
            return encode_page(PageKind::column_block, ref, identity_, std::span{buffer}.first(*extent));
        });
        if (result && packed_count > 1) {
            packed_ref_ = *result;
            packed_end_ = slot + packed_count;
        }
        return result;
    }

    const Identity identity_;
    const ColumnSegmentBinding owner_;
    const SegmentShape shape_;
    const std::span<const Column> columns_;
    const SegmentWitnessReader& witness_;
    const ColumnSegmentBlockSource& source_;
    const SegmentPageAppender& append_;
    const BigintSegmentWorkers* workers_;
    const SegmentRetainedReader* retained_;
    std::optional<PreparedGroup> prepared_;
    PreparedColumn scalar_;
    std::uint64_t scalar_slot_ = kUnreadOrdinal;
    std::uint64_t previous_row_ = 0;
    PageRef packed_ref_;
    std::uint64_t packed_end_ = 0;
};

} // namespace

bool supports_column_segment_schema(std::span<const Column> columns) noexcept {
    return !columns.empty() &&
           (bigint_schema(columns) ||
            (columns.size() <= kMaxParallelColumns && std::ranges::all_of(columns, [](const Column& column) {
                 return supports_segment_coordinate(column.type) && detail::valid_column_attribute(column) &&
                        (!column.primary_key || !column.nullable);
             })));
}

std::size_t column_segment_group_rows() noexcept {
    return kGroupRows;
}

std::uint64_t column_segment_unary_replay_page_bound(std::uint64_t rows) noexcept {
    constexpr auto requests_per_tile = 2 * (kDirectoryLevels + 1);
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    static_assert(rounded_count(maximum, kTileRows) <= (maximum - 1) / requests_per_tile);
    return rows == 0 ? 0 : 1 + rounded_count(rows, kTileRows) * requests_per_tile;
}

bool supports_parallel_bigint_segment(std::uint64_t row_count, std::size_t columns) noexcept {
    return row_count >= 4 * kGroupRows && columns >= kMinParallelColumns && columns <= kMaxParallelColumns;
}

Result<std::uint64_t> column_segment_page_count(std::uint64_t row_count, std::size_t columns) {
    return segment_shape(row_count, columns, preferred_witness_tiles(row_count))
        .transform([](const SegmentShape& shape) { return shape.pages; });
}

Result<PageRef> write_column_segment(Identity identity, const ColumnSegmentBinding& owner,
                                     std::uint64_t row_count, std::span<const Column> columns,
                                     const SegmentWitnessReader& witness,
                                     const ColumnSegmentBlockSource& source,
                                     const SegmentPageAppender& append,
                                     const BigintSegmentWorkers* workers) try {
    auto shape = segment_shape(row_count, columns.size(), preferred_witness_tiles(row_count));
    if (!shape) {
        return std::unexpected(std::move(shape.error()));
    }
    if (!valid_owner(identity, owner) || !supports_column_segment_schema(columns) || !witness || !source ||
        !append) {
        return page_error(ErrorCode::invalid_argument, "invalid private column segment owner");
    }
    shape->typed_coordinates = !bigint_schema(columns);
    if (workers && (!workers->read || workers->executor.worker_count() < 2 || shape->typed_coordinates ||
                    !supports_parallel_bigint_segment(row_count, columns.size()) ||
                    std::ranges::any_of(columns, &Column::nullable))) {
        workers = nullptr;
    }
    shape->packed_groups = supports_parallel_bigint_segment(row_count, columns.size()) &&
                           (shape->typed_coordinates || std::ranges::none_of(columns, &Column::nullable));
    return SegmentWriter{identity, owner, *shape, columns, witness, source, append, workers}.run();
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot prepare paged BIGINT column segment");
}

struct ColumnSegmentReader::Impl {
    struct DirectoryFrame {
        PageRef ref;
        PageImage page;
    };

    struct CarrierMemo {
        PageRef ref;
        CarrierView view{};
    };

    struct CarrierFrame {
        PageImage page;
        CarrierMemo memo;
    };

    struct ColumnFrame {
        explicit ColumnFrame(std::size_t bytes) noexcept : cell_bytes(bytes) {
            assert(bytes != 0 && bytes <= 10);
        }

        std::uint64_t first_tile = kUnreadOrdinal;
        std::uint64_t first_group = kUnreadOrdinal;
        std::unique_ptr<PageImage> raw;
        std::shared_ptr<const CarrierFrame> carrier;
        ColumnGroup group{};
        std::optional<detail::BigintColumnBlockView> checked;
        std::array<std::int64_t, kTileRows> values{};
        detail::BigintBlockSelection validity{};
        const std::size_t cell_bytes;
        std::unique_ptr<std::array<Value, kTileRows>> typed_values;
        bool typed_cache_attempted = false;
    };

    Impl(Anchor pinned, TableDescriptor descriptor, ColumnSegmentBinding binding, SegmentShape extent,
         PageRef root, std::span<const Column> schema, const SegmentPageReader& reader)
        : anchor(pinned), table(descriptor), owner(binding), shape(extent), directory_root(root),
          columns(schema), read(reader), frames(schema.size()),
          raw_dense_range(!extent.typed_coordinates && schema.size() <= kMaxRawCacheColumns &&
                          std::ranges::none_of(schema, &Column::nullable)) {}

    [[nodiscard]] Result<void> load_directory(std::size_t level, std::uint64_t first, PageRef ref,
                                              DirectoryFrame& frame) {
        frame.ref = {};
        if (auto loaded = read(ref, PageKind::column_directory, frame.page); !loaded) {
            return loaded;
        }
        auto body = checked_body(frame.page, anchor, ref, PageKind::column_directory);
        if (!body) {
            return std::unexpected(std::move(body.error()));
        }
        const auto count = shape.children(level, first);
        if (body->size() != kDirectoryPrefix + count * kRefBytes ||
            !std::ranges::equal(body->first(4), kDirectoryTag) || get<std::uint16_t>(*body, 4) != level ||
            get<std::uint16_t>(*body, 6) != count || read_owner(*body) != owner ||
            get<std::uint64_t>(*body, 32) != first) {
            return page_error(ErrorCode::corruption, "paged segment directory coordinate differs");
        }
        for (std::size_t index = 0; index < count; ++index) {
            const auto child = get_ref(*body, kDirectoryPrefix + index * kRefBytes);
            if (!valid_edge(ref, child) || !valid_content_ref(anchor, child)) {
                return page_error(ErrorCode::corruption, "paged segment directory edge escapes its owner");
            }
        }
        frame.ref = ref;
        return {};
    }

    /// Resolve a checked existing subtree or terminal through its exact directory coordinate.
    [[nodiscard]] Result<PageRef> checked_reference(std::optional<std::size_t> target_level,
                                                    std::uint64_t slot) {
        if (slot >= shape.slots || (target_level && *target_level > shape.root_level)) {
            return page_error(ErrorCode::invalid_argument, "paged segment retained coordinate differs");
        }
        auto level = shape.root_level;
        auto ref = directory_root;
        std::uint64_t first = 0;
        for (;;) {
            auto& cache = directory_frames[level];
            if (!cache) {
                cache = std::make_unique<DirectoryFrame>();
            }
            const auto bytes = std::span{cache->page}.subspan(kPageHeaderBytes);
            if (cache->ref != ref || get<std::uint64_t>(bytes, 32) != first) {
                if (auto checked = load_directory(level, first, ref, *cache); !checked) {
                    return std::unexpected(std::move(checked.error()));
                }
            }
            if (target_level == level) {
                if (first != slot) {
                    return page_error(ErrorCode::invalid_argument, "paged segment retained subtree differs");
                }
                return ref;
            }
            const auto stride = child_slots(level);
            const auto child = (slot - first) / stride;
            ref = get_ref(bytes, kDirectoryPrefix + static_cast<std::size_t>(child) * kRefBytes);
            if (level == 0) {
                return ref;
            }
            first += child * stride;
            --level;
        }
    }

    [[nodiscard]] Result<PageRef> terminal(std::uint64_t slot) {
        return checked_reference(std::nullopt, slot);
    }

    [[nodiscard]] Result<void> load_witness(std::uint64_t first) {
        const auto group = first / kGroupRows * kGroupRows;
        auto ref = terminal(shape.group_slot(group) + (first - group) / shape.witness_page_rows);
        if (!ref) {
            return std::unexpected(std::move(ref.error()));
        }
        PageImage image;
        if (auto loaded = read(*ref, PageKind::column_directory, image); !loaded) {
            return loaded;
        }
        auto body = checked_body(image, anchor, *ref, PageKind::column_directory);
        if (!body) {
            return std::unexpected(std::move(body.error()));
        }
        const auto rows = shape.witness_rows(first);
        if (body->size() != kWitnessPrefix + rows * kWitnessBytes ||
            !std::ranges::equal(body->first(4), kWitnessTag) || get<std::uint16_t>(*body, 4) != rows ||
            get<std::uint16_t>(*body, 6) != 0 || read_owner(*body) != owner ||
            get<std::uint64_t>(*body, 32) != first) {
            return page_error(ErrorCode::corruption, "paged segment witness coordinate differs");
        }
        first_witness = kUnreadOrdinal;
        witness_size = 0;
        std::uint64_t previous = 0;
        for (std::size_t lane = 0; lane < rows; ++lane) {
            const auto offset = kWitnessPrefix + lane * kWitnessBytes;
            const SegmentRowWitness witness{get<std::uint64_t>(*body, offset),
                                            get<std::uint64_t>(*body, offset + 8)};
            if (witness.row_id <= previous || witness.row_id > table.row_id_high_water ||
                witness.version == 0 || witness.version > ref->birth || witness.version > table.revision) {
                return page_error(ErrorCode::corruption, "invalid paged column segment row witness");
            }
            witnesses[lane] = witness;
            previous = witness.row_id;
        }
        first_witness = first;
        witness_size = rows;
        return {};
    }

    [[nodiscard]] Result<std::uint64_t> checked_ordinal(const RowDirectoryEntry& entry) {
        const auto* location = std::get_if<SegmentRowLocation>(&entry.location);
        if (!location || location->segment != owner.segment || location->ordinal >= shape.rows) {
            return page_error(ErrorCode::corruption, "paged segment locator is outside its owner");
        }
        const auto ordinal = location->ordinal;
        if (first_witness == kUnreadOrdinal || ordinal < first_witness ||
            ordinal - first_witness >= witness_size) {
            if (auto loaded = load_witness(shape.witness_first(ordinal)); !loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
        }
        if (witnesses[static_cast<std::size_t>(ordinal - first_witness)] !=
            SegmentRowWitness{entry.row_id, entry.version}) {
            return page_error(ErrorCode::corruption, "paged directory and column segment witness differ");
        }
        return ordinal;
    }

    [[nodiscard]] Result<PageRef> group_ref(std::uint64_t first, std::size_t column) {
        return terminal(shape.group_slot(first) + shape.group_witnesses(first) + column);
    }

    /// The reached leaf already admits all qualified references in this logical carrier span.
    [[nodiscard]] Result<void> verify_carrier_mapping(const CarrierView& view, PageRef ref) const {
        const auto first_slot =
            shape.group_slot(view.first) + shape.group_witnesses(view.first) + view.first_column;
        const auto leaf_first = first_slot / kRadix * kRadix;
        const auto local = static_cast<std::size_t>(first_slot - leaf_first);
        const auto count = shape.children(0, leaf_first);
        const auto body = std::span{directory_frames[0]->page}.subspan(kPageHeaderBytes);
        if (get<std::uint64_t>(body, 32) != leaf_first || local >= count || view.count > count - local) {
            return page_error(ErrorCode::corruption,
                              "paged BIGINT column carrier escapes its directory leaf");
        }
        for (std::size_t index = 0; index < view.count; ++index) {
            if (get_ref(body, kDirectoryPrefix + (local + index) * kRefBytes) != ref) {
                return page_error(ErrorCode::corruption, "paged BIGINT column carrier directory differs");
            }
        }
        return {};
    }

    [[nodiscard]] std::uint32_t group_type_tag(std::size_t column) const noexcept {
        return shape.typed_coordinates ? std::uint32_t{*detail::sql_type_tag(columns[column].type)} : 0U;
    }

    [[nodiscard]] Result<ColumnGroup> carrier_group(const CarrierView& view, std::uint64_t first,
                                                    std::size_t column) const {
        if (view.first != first || column < view.first_column || column - view.first_column >= view.count) {
            return page_error(ErrorCode::corruption, "paged BIGINT column carrier coordinate differs");
        }
        return open_group_body(view.payloads[column - view.first_column], owner, first,
                               shape.group_rows(first), column, group_type_tag(column));
    }

    /// A memo's borrowed spans expire before reusing its exact scratch image.
    [[nodiscard]] Result<ColumnGroup> load_carrier(std::uint64_t first, std::size_t column, PageRef ref,
                                                   PageImage& page, CarrierMemo& memo) {
        if (memo.ref == ref) {
            return carrier_group(memo.view, first, column);
        }
        memo = {};
        if (auto loaded = read(ref, PageKind::column_block, page); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        auto view =
            open_carrier(page, anchor, ref, owner, first, shape.group_rows(first), column, shape.columns);
        if (!view) {
            return std::unexpected(std::move(view.error()));
        }
        if (auto mapped = verify_carrier_mapping(*view, ref); !mapped) {
            return std::unexpected(std::move(mapped.error()));
        }
        auto group = carrier_group(*view, first, column);
        if (!group) {
            return group;
        }
        memo = {ref, *view};
        return group;
    }

    [[nodiscard]] Result<ColumnGroup> load_group(std::uint64_t first, std::size_t column, PageImage& page,
                                                 CarrierMemo* memo = nullptr) {
        auto ref = group_ref(first, column);
        if (!ref) {
            return std::unexpected(std::move(ref.error()));
        }
        if (shape.packed_groups) {
            if (memo) {
                return load_carrier(first, column, *ref, page, *memo);
            }
            CarrierMemo local;
            return load_carrier(first, column, *ref, page, local);
        }
        if (auto loaded = read(*ref, PageKind::column_block, page); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return open_group(page, anchor, *ref, owner, first, shape.group_rows(first), column,
                          group_type_tag(column));
    }

    /// Share the immutable carrier only after following this column's own qualified edge.
    [[nodiscard]] Result<ColumnGroup> load_carrier_frame(std::uint64_t first, std::size_t column,
                                                         ColumnFrame& frame) {
        frame.group = {};
        frame.carrier.reset();
        const auto ref = group_ref(first, column);
        if (!ref) {
            return std::unexpected(std::move(ref.error()));
        }
        auto retained = last_carrier.lock();
        if (retained && retained->memo.ref == *ref) {
            auto group = carrier_group(retained->memo.view, first, column);
            if (group) {
                frame.carrier = std::move(retained);
            }
            return group;
        }
        auto created = std::make_shared_for_overwrite<CarrierFrame>();
        auto group = load_carrier(first, column, *ref, created->page, created->memo);
        if (group) {
            last_carrier = created;
            frame.carrier = std::move(created);
        }
        return group;
    }

    [[nodiscard]] Result<detail::BigintColumnBlockView>
    checked_block(std::span<const std::byte> bytes, std::uint64_t first, bool nullable) const {
        auto block = detail::BigintColumnBlockView::open(bytes);
        if (!block) {
            return std::unexpected(block.error());
        }
        const auto rows = shape.tile_rows(first);
        if (block->size() != rows || (!nullable && block->has_nulls())) {
            return page_error(ErrorCode::corruption, "paged column segment BIGINT tile shape differs");
        }
        return block;
    }

    /// A reached typed tile certifies every present lane before point access.
    [[nodiscard]] Result<detail::BigintColumnBlockView>
    checked_coordinate_block(std::span<const std::byte> bytes, std::uint64_t first,
                             std::size_t column) const {
        auto block = checked_block(bytes, first, columns[column].nullable);
        if (!block) {
            return std::unexpected(std::move(block.error()));
        }
        if (columns[column].type != SqlType::bigint) {
            for (std::size_t lane = 0; lane < block->size(); ++lane) {
                const auto cell = block->value_at(lane);
                if (!cell) {
                    return std::unexpected(std::move(cell.error()));
                }
                if (*cell) {
                    auto value = decode_segment_coordinate(columns[column], **cell);
                    if (!value) {
                        return std::unexpected(std::move(value.error()));
                    }
                }
            }
        }
        return block;
    }

    [[nodiscard]] Result<void> unpack_tile(ColumnFrame& frame, std::span<const std::byte> bytes,
                                           std::uint64_t first, std::size_t column) {
        const auto& schema = columns[column];
        frame.first_tile = kUnreadOrdinal;
        const auto block = checked_block(bytes, first, schema.nullable);
        if (!block) {
            return std::unexpected(block.error());
        }
        if (schema.type != SqlType::bigint && !frame.typed_cache_attempted) {
            frame.typed_cache_attempted = true;
            try {
                frame.typed_values = std::make_unique<std::array<Value, kTileRows>>();
            } catch (const std::bad_alloc&) {
                // Optional typed retention declines once; the complete coordinate check still owns the tile.
            }
        }
        const auto admit_coordinate = [&](std::size_t lane, std::int64_t coordinate) -> Result<void> {
            auto value = decode_segment_coordinate(schema, coordinate);
            if (!value) {
                return std::unexpected(std::move(value.error()));
            }
            if (frame.typed_values) {
                (*frame.typed_values)[lane] = std::move(*value);
            }
            return {};
        };
        frame.validity = {};
        if (!block->has_nulls()) {
            if (auto copied = block->copy_dense_values(std::span{frame.values}.first(block->size()));
                !copied) {
                return copied;
            }
            if (schema.type != SqlType::bigint) {
                for (std::size_t lane = 0; lane < block->size(); ++lane) {
                    if (auto admitted = admit_coordinate(lane, frame.values[lane]); !admitted) {
                        return admitted;
                    }
                }
            }
            frame.validity = block->select_inclusive(std::numeric_limits<std::int64_t>::min(),
                                                     std::numeric_limits<std::int64_t>::max());
            frame.first_tile = first;
            return {};
        }
        for (std::size_t lane = 0; lane < block->size(); ++lane) {
            auto cell = block->value_at(lane);
            if (!cell) {
                return std::unexpected(std::move(cell.error()));
            }
            if (*cell) {
                if (schema.type != SqlType::bigint) {
                    if (auto admitted = admit_coordinate(lane, **cell); !admitted) {
                        return admitted;
                    }
                }
                frame.values[lane] = **cell;
                frame.validity[lane / 64] |= std::uint64_t{1} << (lane % 64);
            }
        }
        frame.first_tile = first;
        return {};
    }

    /// Lend the reached encoded tile only from its existing raw group owner.
    [[nodiscard]] Result<std::span<const std::byte>> raw_tile(ColumnFrame& frame, std::uint64_t first,
                                                              std::size_t column) {
        const auto group_first = first / kGroupRows * kGroupRows;
        const auto index = static_cast<std::size_t>((first - group_first) / kTileRows);
        if (frame.first_group != group_first) {
            frame.checked.reset();
            frame.first_group = kUnreadOrdinal;
            auto group = [&]() -> Result<ColumnGroup> {
                if (shape.packed_groups) {
                    return load_carrier_frame(group_first, column, frame);
                }
                if (!frame.raw) {
                    frame.raw = std::make_unique_for_overwrite<PageImage>();
                }
                return load_group(group_first, column, *frame.raw);
            }();
            if (!group) {
                return std::unexpected(std::move(group.error()));
            }
            frame.group = *group;
            frame.first_group = group_first;
        }
        return frame.group.blocks[index];
    }

    [[nodiscard]] Result<void> get_tile(ColumnFrame& frame, std::uint64_t first, std::size_t column) {
        first_dense_tile = kUnreadOrdinal;
        first_range_tile = kUnreadOrdinal;
        if (columns.size() <= kMaxRawCacheColumns) {
            const auto tile = raw_tile(frame, first, column);
            if (!tile) {
                return std::unexpected(tile.error());
            }
            return unpack_tile(frame, *tile, first, column);
        }
        const auto group_first = first / kGroupRows * kGroupRows;
        const auto index = static_cast<std::size_t>((first - group_first) / kTileRows);
        PageImage scratch;
        auto group = load_group(group_first, column, scratch);
        if (!group) {
            return std::unexpected(std::move(group.error()));
        }
        return unpack_tile(frame, group->blocks[index], first, column);
    }

    /// Certify every demanded block in schema order while borrowing its checked raw bytes.
    template <std::ranges::sized_range Ordinals>
    [[nodiscard]] Result<void> bind_range_tile(std::uint64_t first, const Ordinals& ordinals,
                                               bool projected) {
        first_dense_tile = kUnreadOrdinal;
        first_range_tile = kUnreadOrdinal;
        for (const auto column : ordinals) {
            auto& frame = frames[column];
            if (!frame) {
                frame = std::make_unique<ColumnFrame>(coordinate_cell_bytes(columns[column].type));
            }
            frame->first_tile = kUnreadOrdinal;
            frame->checked.reset();
            const auto bytes = raw_tile(*frame, first, column);
            if (!bytes) {
                return std::unexpected(bytes.error());
            }
            auto block = checked_block(*bytes, first, false);
            if (!block) {
                return std::unexpected(std::move(block.error()));
            }
            frame->checked.emplace(*block);
        }
        first_range_tile = first;
        range_tile_projected = projected;
        return {};
    }

    [[nodiscard]] Result<void> bind_range_tile(std::uint64_t first) {
        return bind_range_tile(first, std::views::iota(std::size_t{0}, frames.size()), false);
    }

    template <std::ranges::sized_range Ordinals>
    [[nodiscard]] Result<bool> copy_range_row(std::uint64_t first, std::size_t lane,
                                              std::span<std::int64_t> output, const DenseBigintRange& range,
                                              const Ordinals& ordinals, std::size_t key_slot,
                                              bool projected) {
        if (first_range_tile != first || range_tile_projected != projected) {
            if (auto bound = bind_range_tile(first, ordinals, projected); !bound) {
                return std::unexpected(std::move(bound.error()));
            }
        }
        const auto cell = [&](std::size_t column) -> Result<std::int64_t> {
            const auto value = frames[column]->checked->value_at(lane);
            if (!value) {
                return std::unexpected(value.error());
            }
            if (!*value) {
                return page_error(ErrorCode::corruption, "paged dense BIGINT row contains NULL");
            }
            return **value;
        };
        const auto key = cell(range.column);
        if (!key) {
            return std::unexpected(key.error());
        }
        output[key_slot] = *key;
        if (!range.contains(*key)) {
            return false;
        }
        std::size_t slot = 0;
        for (const auto column : ordinals) {
            if (slot == key_slot) {
                ++slot;
                continue;
            }
            const auto value = cell(column);
            if (!value) {
                return std::unexpected(value.error());
            }
            output[slot++] = *value;
        }
        return true;
    }

    /// Borrow the checked reached tile only until its column frame is reused.
    [[nodiscard]] Result<ColumnFrame*> value_tile(std::uint64_t ordinal, std::size_t column) {
        auto& frame = frames[column];
        if (!frame) {
            frame = std::make_unique<ColumnFrame>(coordinate_cell_bytes(columns[column].type));
        }
        const auto first = ordinal / kTileRows * kTileRows;
        if (frame->first_tile != first) {
            if (auto loaded = get_tile(*frame, first, column); !loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
        }
        return frame.get();
    }

    [[nodiscard]] Result<std::optional<std::int64_t>> load_value(std::uint64_t ordinal, std::size_t column) {
        auto frame = value_tile(ordinal, column);
        if (!frame) {
            return std::unexpected(std::move(frame.error()));
        }
        const auto lane = static_cast<std::size_t>(ordinal % kTileRows);
        if ((((*frame)->validity[lane / 64] >> (lane % 64)) & 1U) == 0) {
            return std::nullopt;
        }
        return (*frame)->values[lane];
    }

    /// Resolve checked lanes directly from their owning frames and debit their canonical tagged widths.
    template <bool Materialize = true, std::ranges::sized_range Ordinals>
    [[nodiscard]] Result<std::size_t> project_cached(const RowDirectoryEntry& entry, const Ordinals& ordinals,
                                                     Row& result) {
        static_assert(kMaxSchemaColumns <= std::numeric_limits<std::size_t>::max() / 10);
        auto ordinal = checked_ordinal(entry);
        if (!ordinal) {
            return std::unexpected(std::move(ordinal.error()));
        }
        if constexpr (Materialize) {
            result.values.clear();
            result.values.reserve(std::ranges::size(ordinals));
        }
        const auto lane = static_cast<std::size_t>(*ordinal % kTileRows);
        std::size_t bytes = 0;
        for (const auto column : ordinals) {
            const auto checked = value_tile(*ordinal, column);
            if (!checked) {
                return std::unexpected(std::move(checked.error()));
            }
            const auto& frame = **checked;
            if (((frame.validity[lane / 64] >> (lane % 64)) & 1U) == 0) {
                if constexpr (Materialize) {
                    result.values.emplace_back(std::monostate{});
                }
                bytes += sizeof(std::uint8_t);
                continue;
            }
            bytes += frame.cell_bytes;
            if constexpr (Materialize) {
                if (columns[column].type == SqlType::bigint) {
                    result.values.emplace_back(frame.values[lane]);
                } else if (frame.typed_values) {
                    result.values.push_back((*frame.typed_values)[lane]);
                } else {
                    auto typed = decode_segment_coordinate(columns[column], frame.values[lane]);
                    if (!typed) {
                        return std::unexpected(std::move(typed.error()));
                    }
                    result.values.push_back(std::move(*typed));
                }
            }
        }
        return bytes;
    }

    /// Check the entire reached tile before reconstructing its single requested lane.
    [[nodiscard]] Result<std::optional<std::int64_t>> point_value(std::uint64_t ordinal, std::size_t column,
                                                                  PageImage& scratch, CarrierMemo& memo) {
        const auto first = ordinal / kTileRows * kTileRows;
        const auto group_first = first / kGroupRows * kGroupRows;
        const auto group = load_group(group_first, column, scratch, &memo);
        if (!group) {
            return std::unexpected(group.error());
        }
        const auto block =
            checked_coordinate_block(group->blocks[(first - group_first) / kTileRows], first, column);
        if (!block) {
            return std::unexpected(block.error());
        }
        return block->value_at(ordinal % kTileRows);
    }

    /// Resolve one immutable locator before borrowing any reached column blocks.
    template <std::ranges::sized_range Ordinals>
    [[nodiscard]] Result<void> project(const RowDirectoryEntry& entry, const Ordinals& ordinals, Row& result,
                                       std::invocable<std::uint64_t, std::size_t> auto&& read_cell) {
        auto ordinal = checked_ordinal(entry);
        if (!ordinal) {
            return std::unexpected(std::move(ordinal.error()));
        }
        result.values.clear();
        result.values.reserve(std::ranges::size(ordinals));
        for (const auto column : ordinals) {
            auto value = read_cell(*ordinal, column);
            if (!value) {
                return std::unexpected(std::move(value.error()));
            }
            if (!*value) {
                result.values.emplace_back(std::monostate{});
            } else if (columns[column].type == SqlType::bigint) {
                result.values.emplace_back(**value);
            } else {
                auto typed = decode_segment_coordinate(columns[column], **value);
                if (!typed) {
                    return std::unexpected(std::move(typed.error()));
                }
                result.values.push_back(std::move(*typed));
            }
        }
        return {};
    }

    template <std::ranges::sized_range Ordinals>
    [[nodiscard]] Result<void> project(const RowDirectoryEntry& entry, const Ordinals& ordinals,
                                       Row& result) {
        return project(entry, ordinals, result, [this](std::uint64_t ordinal, std::size_t column) {
            return load_value(ordinal, column);
        });
    }

    const Anchor anchor;
    const TableDescriptor table;
    const ColumnSegmentBinding owner;
    const SegmentShape shape;
    const PageRef directory_root;
    const std::span<const Column> columns;
    const SegmentPageReader& read;
    std::array<std::unique_ptr<DirectoryFrame>, kDirectoryLevels> directory_frames;
    std::vector<std::unique_ptr<ColumnFrame>> frames;
    std::weak_ptr<const CarrierFrame> last_carrier;
    // Only the initialized prefix of a completely checked witness page is used.
    std::array<SegmentRowWitness, kPackedWitnessRows> witnesses;
    std::uint64_t first_witness = kUnreadOrdinal;
    std::size_t witness_size = 0;
    std::uint64_t first_dense_tile = kUnreadOrdinal;
    std::uint64_t first_range_tile = kUnreadOrdinal;

    struct RangeProjection {
        std::array<std::size_t, kMaxParallelColumns> ordinals;
        std::size_t width;
        std::size_t key;
        std::size_t key_slot;

        [[nodiscard]] std::span<const std::size_t> lanes() const noexcept {
            return std::span{ordinals}.first(width);
        }
    };

    std::optional<RangeProjection> range_projection;
    bool range_tile_projected = false;
    const bool raw_dense_range;
};

ColumnSegmentReader::ColumnSegmentReader(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

ColumnSegmentReader::ColumnSegmentReader(ColumnSegmentReader&&) noexcept = default;
ColumnSegmentReader& ColumnSegmentReader::operator=(ColumnSegmentReader&&) noexcept = default;
ColumnSegmentReader::~ColumnSegmentReader() = default;

Result<ColumnSegmentReader> ColumnSegmentReader::open(const Anchor& anchor, const TableDescriptor& table,
                                                      std::span<const Column> columns,
                                                      const SegmentPageReader& reader) try {
    const auto ref = table.segment_manifest;
    if (!reader || !valid_anchor(anchor) || !valid_content_ref(anchor, ref) || table.table_id == 0 ||
        table.schema_version == 0 || table.revision == 0 || table.revision > anchor.generation ||
        columns.empty() || columns.size() > kMaxSchemaColumns) {
        return page_error(ErrorCode::invalid_argument, "invalid paged column segment binding");
    }
    PageImage page;
    if (auto loaded = reader(ref, PageKind::segment_manifest, page); !loaded) {
        return std::unexpected(std::move(loaded.error()));
    }
    auto body = checked_body(page, anchor, ref, PageKind::segment_manifest);
    if (!body) {
        return std::unexpected(std::move(body.error()));
    }
    if (body->size() != kManifestBytes || !std::ranges::equal(body->first(4), kManifestTag) ||
        get<std::uint32_t>(*body, 4) > kTypedCoordinateMode || get<std::uint32_t>(*body, 44) != 0 ||
        get<std::uint32_t>(*body, 40) != columns.size()) {
        return page_error(ErrorCode::corruption, "invalid paged column segment manifest");
    }
    const auto owner = read_owner(*body);
    const auto mode = get<std::uint32_t>(*body, 4);
    const auto typed = mode == kTypedCoordinateMode;
    const auto rows = get<std::uint64_t>(*body, 32);
    const auto directory = get_ref(*body, 48);
    if (owner.table != table.table_id || owner.schema_version != table.schema_version || owner.segment == 0 ||
        rows != table.consolidated_rows || rows > table.row_id_high_water || !valid_edge(ref, directory) ||
        !valid_content_ref(anchor, directory) ||
        (typed ? bigint_schema(columns) || !supports_column_segment_schema(columns)
               : !bigint_schema(columns))) {
        return page_error(ErrorCode::corruption, "paged column segment owner or schema differs");
    }
    if ((mode == kPackedWitnessMode && rows <= kTileRows) ||
        (mode == kPackedGroupMode && (!supports_parallel_bigint_segment(rows, columns.size()) ||
                                      std::ranges::any_of(columns, &Column::nullable)))) {
        return page_error(ErrorCode::corruption, "invalid paged column segment manifest");
    }
    const auto packed =
        typed ? supports_parallel_bigint_segment(rows, columns.size()) : mode == kPackedGroupMode;
    const auto witnesses = typed ? preferred_witness_tiles(rows) : mode == 0 ? 1 : kPackedWitnessTiles;
    const auto shape = segment_shape(rows, columns.size(), witnesses, packed, typed);
    if (!shape) {
        return page_error(ErrorCode::corruption, "invalid paged column segment extent");
    }
    return ColumnSegmentReader{
        std::make_unique<Impl>(anchor, table, owner, *shape, directory, columns, reader)};
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot bind paged BIGINT column segment");
}

std::uint64_t ColumnSegmentReader::segment_id() const noexcept {
    return impl_ ? impl_->owner.segment : 0;
}

std::uint64_t ColumnSegmentReader::row_count() const noexcept {
    return impl_ ? impl_->shape.rows : 0;
}

bool ColumnSegmentReader::supports_group_rewrite(std::uint64_t rows) const noexcept {
    if (!impl_ || (!impl_->raw_dense_range && impl_->shape.columns > kMaxParallelColumns)) {
        return false;
    }
    const bool packed =
        supports_parallel_bigint_segment(rows, impl_->shape.columns) &&
        (impl_->shape.typed_coordinates || std::ranges::none_of(impl_->columns, &Column::nullable));
    return rows >= impl_->shape.rows &&
           impl_->shape.witness_page_rows == preferred_witness_tiles(rows) * kTileRows &&
           impl_->shape.packed_groups == packed;
}

namespace {

/// A bounded sorted set covers every new or extended group, with identical old geometry.
[[nodiscard]] Result<SegmentShape> rewrite_extent(const SegmentShape& base, std::uint64_t rows,
                                                  std::span<const std::uint64_t> dirty) {
    if (dirty.empty() || dirty.size() > kMaxIncrementalColumnGroups || !std::ranges::is_sorted(dirty) ||
        std::ranges::adjacent_find(dirty) != dirty.end() ||
        !std::ranges::all_of(dirty, [rows](auto first) { return first < rows && first % kGroupRows == 0; })) {
        return page_error(ErrorCode::invalid_argument, "paged segment dirty groups differ");
    }
    if (rows > base.rows) {
        const auto first_extended = base.rows / kGroupRows * kGroupRows;
        const auto tail = std::ranges::lower_bound(dirty, first_extended);
        if (static_cast<std::uint64_t>(dirty.end() - tail) !=
            rounded_count(rows - first_extended, kGroupRows)) {
            return page_error(ErrorCode::invalid_argument, "paged segment dirty groups omit extension");
        }
    }
    return segment_shape(rows, base.columns, base.witness_page_rows / kTileRows, base.packed_groups,
                         base.typed_coordinates);
}

[[nodiscard]] std::uint64_t dirty_group_slots(const SegmentShape& shape, std::uint64_t first) noexcept {
    return shape.group_witnesses(first) + shape.columns;
}

} // namespace

Result<std::uint64_t>
ColumnSegmentReader::group_rewrite_page_count(std::uint64_t rows,
                                              std::span<const std::uint64_t> dirty) const {
    if (!supports_group_rewrite(rows)) {
        return page_error(ErrorCode::unsupported, "paged segment rewrite geometry differs");
    }
    const auto shape = rewrite_extent(impl_->shape, rows, dirty);
    if (!shape) {
        return std::unexpected(shape.error());
    }
    std::uint64_t pages = 1;
    for (const auto first : dirty) {
        pages += dirty_group_slots(*shape, first);
    }
    // At each level, charge the union of complete affected directory coordinates once.
    for (std::size_t level = 0; level <= shape->root_level; ++level) {
        const auto width = child_slots(level + 1);
        std::optional<std::uint64_t> previous;
        for (const auto first : dirty) {
            const auto first_slot = shape->group_slot(first);
            const auto last_slot = first_slot + dirty_group_slots(*shape, first) - 1;
            const auto begin = first_slot / width;
            const auto end = last_slot / width;
            const auto first_new = previous ? std::max(begin, *previous + 1) : begin;
            if (first_new <= end) {
                pages += end - first_new + 1;
            }
            previous = end;
        }
    }
    return pages;
}

Result<PageRef> ColumnSegmentReader::rewrite_groups(std::uint64_t rows, std::span<const std::uint64_t> dirty,
                                                    const SegmentWitnessReader& witness,
                                                    const ColumnSegmentBlockSource& source,
                                                    const SegmentPageAppender& append,
                                                    const BigintSegmentWorkers* workers) try {
    if (!supports_group_rewrite(rows) || !witness || !source || !append) {
        return page_error(ErrorCode::invalid_argument, "paged segment rewrite owner differs");
    }
    const auto shape = rewrite_extent(impl_->shape, rows, dirty);
    if (!shape) {
        return std::unexpected(shape.error());
    }
    if (workers && (!workers->read || workers->executor.worker_count() < 2 || !shape->packed_groups ||
                    shape->typed_coordinates || std::ranges::any_of(impl_->columns, &Column::nullable))) {
        workers = nullptr;
    }
    const auto stride = shape->group_stride();
    const SegmentRetainedReader retained = [&](std::optional<std::size_t> level, std::uint64_t first,
                                               std::uint64_t count) -> Result<std::optional<PageRef>> {
        const auto begin = first / stride * kGroupRows;
        const auto end = (first + count - 1) / stride * kGroupRows;
        const auto changed = std::ranges::lower_bound(dirty, begin);
        if (changed != dirty.end() && *changed <= end) {
            return std::nullopt;
        }
        if (first >= impl_->shape.slots || count > impl_->shape.slots - first ||
            (level && (*level > impl_->shape.root_level ||
                       impl_->shape.children(*level, first) != shape->children(*level, first)))) {
            return page_error(ErrorCode::corruption, "paged segment retained extent differs");
        }
        return impl_->checked_reference(level, first).transform([](PageRef ref) {
            return std::optional{ref};
        });
    };
    const SegmentWitnessReader checked_witness = [&](std::uint64_t ordinal) -> Result<SegmentRowWitness> {
        auto row = witness(ordinal);
        if (!row) {
            return row;
        }
        if (row->row_id != ordinal + 1) {
            return page_error(ErrorCode::corruption, "paged segment rewrite witness identity differs");
        }
        return row;
    };
    return SegmentWriter{impl_->anchor.identity,
                         impl_->owner,
                         *shape,
                         impl_->columns,
                         checked_witness,
                         source,
                         append,
                         workers,
                         &retained}
        .run();
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot prepare paged segment group rewrite");
}

Result<void> ColumnSegmentReader::verify_storage() try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged column segment reader is closed");
    }
    auto& owner = *impl_;
    PageImage scratch;
    Impl::CarrierMemo memo;
    for (std::uint64_t first = 0; first < owner.shape.rows; first += owner.shape.group_rows(first)) {
        const auto rows = owner.shape.group_rows(first);
        for (std::uint64_t offset = 0; offset < rows; offset += owner.shape.witness_page_rows) {
            if (auto witness = owner.load_witness(first + offset); !witness) {
                return witness;
            }
        }
        for (std::size_t column = 0; column < owner.columns.size(); ++column) {
            const auto group = owner.load_group(first, column, scratch, &memo);
            if (!group) {
                return std::unexpected(group.error());
            }
            for (std::uint64_t offset = 0; offset < rows; offset += kTileRows) {
                const auto block =
                    owner.checked_coordinate_block(group->blocks[offset / kTileRows], first + offset, column);
                if (!block) {
                    return std::unexpected(block.error());
                }
            }
        }
    }
    return {};
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot inspect paged column segment storage");
}

Result<void> ColumnSegmentReader::verify_locator(const RowDirectoryEntry& entry) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged column segment reader is closed");
    }
    if (auto ordinal = impl_->checked_ordinal(entry); !ordinal) {
        return std::unexpected(ordinal.error());
    }
    return {};
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot inspect paged column segment locator");
}

Result<void> ColumnSegmentReader::verify_dense_row_storage(const RowDirectoryEntry& entry) try {
    if (!impl_ || !impl_->raw_dense_range) {
        return page_error(ErrorCode::invalid_argument, "paged dense segment verification schema differs");
    }
    const auto ordinal = impl_->checked_ordinal(entry);
    if (!ordinal) {
        return std::unexpected(ordinal.error());
    }
    const auto first = *ordinal / kTileRows * kTileRows;
    return impl_->first_range_tile == first && !impl_->range_tile_projected ? Result<void>{}
                                                                            : impl_->bind_range_tile(first);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot inspect paged dense segment row");
}

Result<std::size_t> ColumnSegmentReader::verify_coordinate_row_storage(const RowDirectoryEntry& entry) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged column segment reader is closed");
    }
    Row unused;
    return impl_->project_cached<false>(entry, std::views::iota(std::size_t{0}, impl_->shape.columns),
                                        unused);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot inspect paged coordinate segment row");
}

Result<std::optional<std::int64_t>> ColumnSegmentReader::value(const RowDirectoryEntry& entry,
                                                               std::size_t column) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    if (column >= impl_->shape.columns || impl_->columns[column].type != SqlType::bigint) {
        return page_error(ErrorCode::invalid_argument, "paged BIGINT column differs from the segment schema");
    }
    auto ordinal = impl_->checked_ordinal(entry);
    if (!ordinal) {
        return std::unexpected(std::move(ordinal.error()));
    }
    return impl_->load_value(*ordinal, column);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment value");
}

Result<Row> ColumnSegmentReader::row(const RowDirectoryEntry& entry) try {
    Row result;
    if (auto projected = row_into(entry, result); !projected) {
        return std::unexpected(std::move(projected.error()));
    }
    return result;
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment row");
}

Result<std::size_t> ColumnSegmentReader::row_into(const RowDirectoryEntry& entry, Row& result) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    return impl_->project_cached(entry, std::views::iota(std::size_t{0}, impl_->shape.columns), result);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment row");
}

Result<Row> ColumnSegmentReader::read_point(const Anchor& anchor, const TableDescriptor& table,
                                            std::span<const Column> columns, const SegmentPageReader& reader,
                                            const RowDirectoryEntry& entry) try {
    auto segment = open(anchor, table, columns, reader);
    if (!segment) {
        return std::unexpected(std::move(segment.error()));
    }
    auto& owner = *segment->impl_;
    PageImage scratch;
    Impl::CarrierMemo memo;
    Row result;
    const auto read_cell = [&](std::uint64_t ordinal, std::size_t column) {
        return owner.point_value(ordinal, column, scratch, memo);
    };
    if (auto projected =
            owner.project(entry, std::views::iota(std::size_t{0}, columns.size()), result, read_cell);
        !projected) {
        return std::unexpected(std::move(projected.error()));
    }
    return result;
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment row");
}

Result<bool> ColumnSegmentReader::copy_dense_row(const RowDirectoryEntry& entry,
                                                 std::span<std::int64_t> output,
                                                 const DenseBigintRange* range) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    if (impl_->shape.typed_coordinates || output.size() != impl_->shape.columns ||
        (range && range->column >= output.size())) {
        return page_error(ErrorCode::invalid_argument,
                          "paged dense BIGINT row differs from the segment schema");
    }
    auto ordinal = impl_->checked_ordinal(entry);
    if (!ordinal) {
        return std::unexpected(std::move(ordinal.error()));
    }
    const auto lane = static_cast<std::size_t>(*ordinal % kTileRows);
    const auto first = *ordinal - lane;
    if (range && impl_->raw_dense_range) {
        return impl_->copy_range_row(first, lane, output, *range,
                                     std::views::iota(std::size_t{0}, output.size()), range->column, false);
    }
    if (impl_->first_dense_tile == first) {
        if (range) {
            const auto key = impl_->frames[range->column]->values[lane];
            if (!range->contains(key)) {
                output[range->column] = key;
                return false;
            }
        }
        std::ranges::transform(impl_->frames, output.begin(),
                               [lane](const auto& frame) { return frame->values[lane]; });
        return true;
    }
    for (std::size_t column = 0; column < output.size(); ++column) {
        auto value = impl_->load_value(*ordinal, column);
        if (!value) {
            return std::unexpected(std::move(value.error()));
        }
        if (!*value) {
            return page_error(ErrorCode::corruption, "paged dense BIGINT row contains NULL");
        }
        output[column] = **value;
    }
    if (std::ranges::none_of(impl_->columns, &Column::nullable)) {
        impl_->first_dense_tile = first;
    }
    return !range || range->contains(output[range->column]);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment row");
}

Result<void> ColumnSegmentReader::prepare_dense_range_projection(std::span<const std::size_t> ordinals,
                                                                 std::size_t key) {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    if (impl_->range_projection || !impl_->raw_dense_range || ordinals.empty() ||
        ordinals.size() > kMaxParallelColumns || ordinals.back() >= impl_->shape.columns ||
        std::ranges::adjacent_find(ordinals, std::ranges::greater_equal{}) != ordinals.end()) {
        return page_error(ErrorCode::invalid_argument, "invalid paged dense range projection");
    }
    const auto position = std::ranges::lower_bound(ordinals, key);
    if (position == ordinals.end() || *position != key) {
        return page_error(ErrorCode::invalid_argument, "paged dense range projection omits its key");
    }
    Impl::RangeProjection projection{
        {}, ordinals.size(), key, static_cast<std::size_t>(position - ordinals.begin())};
    std::ranges::copy(ordinals, projection.ordinals.begin());
    impl_->range_projection.emplace(std::move(projection));
    return {};
}

Result<bool> ColumnSegmentReader::copy_projected_dense_range_row(const RowDirectoryEntry& entry,
                                                                 std::span<std::int64_t> output,
                                                                 const DenseBigintRange& range) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    const auto& projection = impl_->range_projection;
    if (!projection || output.size() != projection->width || range.column != projection->key) {
        return page_error(ErrorCode::invalid_argument, "paged dense range differs from its bound projection");
    }
    const auto ordinal = impl_->checked_ordinal(entry);
    if (!ordinal) {
        return std::unexpected(ordinal.error());
    }
    const auto lane = static_cast<std::size_t>(*ordinal % kTileRows);
    return impl_->copy_range_row(*ordinal - lane, lane, output, range, projection->lanes(),
                                 projection->key_slot, true);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment row");
}

Result<void> ColumnSegmentReader::project_row_into(const RowDirectoryEntry& entry,
                                                   std::span<const std::size_t> ordinals, Row& result) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    if (ordinals.size() > impl_->shape.columns ||
        std::ranges::any_of(ordinals, [&](std::size_t column) { return column >= impl_->shape.columns; })) {
        return page_error(ErrorCode::invalid_argument, "paged BIGINT column exceeds the segment schema");
    }
    if (impl_->shape.typed_coordinates) {
        return impl_->project_cached(entry, ordinals, result).transform([](std::size_t) {});
    }
    return impl_->project(entry, ordinals, result);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment row");
}

Result<std::int64_t> ColumnSegmentReader::project_bigint(const RowDirectoryEntry& entry,
                                                         std::size_t column) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    if (column >= impl_->shape.columns || impl_->columns[column].nullable ||
        impl_->columns[column].type != SqlType::bigint) {
        return page_error(ErrorCode::invalid_argument, "paged dense BIGINT lane differs from the schema");
    }
    auto ordinal = impl_->checked_ordinal(entry);
    if (!ordinal) {
        return std::unexpected(std::move(ordinal.error()));
    }
    auto frame = impl_->value_tile(*ordinal, column);
    if (!frame) {
        return std::unexpected(std::move(frame.error()));
    }
    // The complete checked nonnullable tile excludes NULL before this lane can be borrowed.
    return (*frame)->values[*ordinal % kTileRows];
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment row");
}

} // namespace glifistore::storage::paged
