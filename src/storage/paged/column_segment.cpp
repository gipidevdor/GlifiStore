// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/column_segment.hpp"

#include "glifistore/concurrency/parallel_executor.hpp"
#include "storage/column/bigint_column_block.hpp"
#include "storage/paged/schema.hpp"
#include "storage/paged/wire_fields.hpp"

#include <algorithm>
#include <array>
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
constexpr std::size_t kManifestBytes = 64;
constexpr std::size_t kDirectoryPrefix = 40;
constexpr std::size_t kWitnessPrefix = 40;
constexpr std::size_t kGroupPrefix = 48;
constexpr std::size_t kRefBytes = 16;
constexpr std::size_t kWitnessBytes = 16;
constexpr std::size_t kTileRows = detail::kBigintColumnBlockRows;
constexpr std::size_t kGroupTiles = 7;
constexpr std::size_t kGroupRows = kGroupTiles * kTileRows;
constexpr std::size_t kMinParallelColumns = 8;
constexpr std::size_t kMaxParallelColumns = 32;
constexpr std::size_t kRadix = (kPagePayloadBytes - kDirectoryPrefix) / kRefBytes;
constexpr std::size_t kDirectoryLevels = 5;
constexpr std::size_t kMaxRawCacheColumns = 256;
constexpr auto kUnreadOrdinal = std::numeric_limits<std::uint64_t>::max();
static_assert(kGroupPrefix + kGroupTiles * (2 + detail::kBigintColumnBlockBytes) <= kPagePayloadBytes);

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
static_assert(kTileRows <= (kPagePayloadBytes - kWitnessPrefix) / kWitnessBytes);

struct SegmentShape {
    std::uint64_t rows;
    std::size_t columns;
    std::uint64_t slots;
    std::uint64_t pages;
    std::size_t root_level;

    [[nodiscard]] std::uint64_t group_slot(std::uint64_t first) const noexcept {
        return (first / kGroupRows) * (kGroupTiles + columns);
    }

    [[nodiscard]] std::size_t group_rows(std::uint64_t first) const noexcept {
        return static_cast<std::size_t>(std::min<std::uint64_t>(kGroupRows, rows - first));
    }

    [[nodiscard]] std::size_t tile_rows(std::uint64_t first) const noexcept {
        return static_cast<std::size_t>(std::min<std::uint64_t>(kTileRows, rows - first));
    }

    [[nodiscard]] std::size_t children(std::size_t level, std::uint64_t first_slot) const noexcept {
        return static_cast<std::size_t>(
            std::min<std::uint64_t>(kRadix, rounded_count(slots - first_slot, child_slots(level))));
    }
};

[[nodiscard]] Result<SegmentShape> segment_shape(std::uint64_t rows, std::size_t columns) {
    if (rows == 0 || columns == 0 || columns > kMaxSchemaColumns) {
        return page_error(ErrorCode::invalid_argument, "invalid paged column segment dimensions");
    }
    const auto tiles = rounded_count(rows, kTileRows);
    const auto groups = rounded_count(tiles, kGroupTiles);
    if (tiles >= kMaxPageId || groups > (kMaxPageId - tiles) / columns) {
        return page_error(ErrorCode::limit, "paged column segment address space exhausted");
    }
    const auto slots = tiles + groups * columns;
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
            return SegmentShape{rows, columns, slots, pages + 1, root_level};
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

[[nodiscard]] Result<ColumnGroup> open_group(const PageImage& page, const Anchor& anchor, PageRef ref,
                                             const ColumnSegmentBinding& owner, std::uint64_t first,
                                             std::size_t rows, std::size_t column) {
    auto body = checked_body(page, anchor, ref, PageKind::column_block);
    if (!body) {
        return std::unexpected(std::move(body.error()));
    }
    const auto count = static_cast<std::size_t>(rounded_count(rows, kTileRows));
    if (body->size() < kGroupPrefix + count * 2 || !std::ranges::equal(body->first(4), kGroupTag) ||
        get<std::uint16_t>(*body, 4) != rows || get<std::uint16_t>(*body, 6) != count ||
        read_owner(*body) != owner || get<std::uint64_t>(*body, 32) != first ||
        get<std::uint32_t>(*body, 40) != column || get<std::uint32_t>(*body, 44) != 0) {
        return page_error(ErrorCode::corruption, "paged BIGINT column group owner or extent differs");
    }
    ColumnGroup result{};
    auto offset = kGroupPrefix + count * 2;
    for (std::size_t index = 0; index < count; ++index) {
        const auto length = get<std::uint16_t>(*body, kGroupPrefix + index * 2);
        if (length == 0 || length > detail::kBigintColumnBlockBytes || length > body->size() - offset) {
            return page_error(ErrorCode::corruption, "invalid paged BIGINT column group block length");
        }
        result.blocks[index] = body->subspan(offset, length);
        offset += length;
    }
    if (offset != body->size()) {
        return page_error(ErrorCode::corruption, "trailing bytes in paged BIGINT column group");
    }
    return result;
}

class SegmentWriter {
  public:
    SegmentWriter(Identity file_identity, const ColumnSegmentBinding& binding, SegmentShape extent,
                  std::span<const Column> columns, const SegmentWitnessReader& witness,
                  const BigintSegmentBlockSource& source, const SegmentPageAppender& append,
                  const BigintSegmentWorkers* workers) noexcept
        : identity_(file_identity), owner_(binding), shape_(extent), columns_(columns), witness_(witness),
          source_(source), append_(append), workers_(workers) {}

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
            put_owner(bytes, owner_);
            put(bytes, 32, shape_.rows);
            put(bytes, 40, static_cast<std::uint32_t>(shape_.columns));
            put_ref(bytes, 48, *root);
            return encode_page(PageKind::segment_manifest, ref, identity_, bytes);
        });
    }

  private:
    [[nodiscard]] Result<PageRef> directory(std::size_t level, std::uint64_t first) {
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
        const auto stride = kGroupTiles + shape_.columns;
        const auto first = (slot / stride) * kGroupRows;
        const auto local = static_cast<std::size_t>(slot % stride);
        const auto tiles = static_cast<std::size_t>(rounded_count(shape_.group_rows(first), kTileRows));
        if (local < tiles) {
            return write_witness(first + local * kTileRows);
        }
        return write_group(first, local - tiles);
    }

    [[nodiscard]] Result<PageRef> write_witness(std::uint64_t first) {
        return append_([&](PageRef ref) -> Result<PageImage> {
            std::array<std::byte, kWitnessPrefix + kTileRows * kWitnessBytes> buffer;
            const auto rows = shape_.tile_rows(first);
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
        put(body, 44, std::uint32_t{0});

        const auto nullable = columns_[column].nullable;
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

    [[nodiscard]] Result<PageRef> write_group(std::uint64_t first, std::size_t column) {
        return append_([&](PageRef ref) -> Result<PageImage> {
            if (workers_ && shape_.group_rows(first) >= 2 * kTileRows) {
                auto prepared = prepare_group(first);
                if (!prepared) {
                    return std::unexpected(std::move(prepared.error()));
                }
                if (*prepared) {
                    auto& output = prepared_->columns[column];
                    if (!output.extent) {
                        return std::unexpected(std::move(output.extent.error()));
                    }
                    return encode_page(PageKind::column_block, ref, identity_,
                                       std::span<const std::byte>{output.body}.first(*output.extent));
                }
            }
            std::array<std::byte, kPagePayloadBytes> buffer;
            std::array<std::int64_t, kTileRows> values{};
            detail::BigintBlockSelection bitmap{};
            const auto read = [&](std::uint64_t ordinal,
                                  std::size_t count) -> Result<ColumnVector<const std::int64_t>> {
                bitmap = {};
                auto lanes = std::span{values}.first(count);
                const auto validity =
                    std::span{bitmap}.first(columns_[column].nullable ? (count + 63) / 64 : 0);
                if (auto loaded = source_(ordinal, static_cast<std::uint32_t>(column), lanes, validity);
                    !loaded) {
                    return std::unexpected(std::move(loaded.error()));
                }
                return ColumnVector<const std::int64_t>{lanes, validity};
            };
            auto extent = encode_group(first, column, buffer, read);
            if (!extent) {
                return std::unexpected(std::move(extent.error()));
            }
            return encode_page(PageKind::column_block, ref, identity_, std::span{buffer}.first(*extent));
        });
    }

    const Identity identity_;
    const ColumnSegmentBinding owner_;
    const SegmentShape shape_;
    const std::span<const Column> columns_;
    const SegmentWitnessReader& witness_;
    const BigintSegmentBlockSource& source_;
    const SegmentPageAppender& append_;
    const BigintSegmentWorkers* workers_;
    std::optional<PreparedGroup> prepared_;
    std::uint64_t previous_row_ = 0;
};

} // namespace

std::size_t bigint_segment_group_rows() noexcept {
    return kGroupRows;
}

std::uint64_t bigint_segment_unary_replay_page_bound(std::uint64_t rows) noexcept {
    constexpr auto requests_per_tile = 2 * (kDirectoryLevels + 1);
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    static_assert(rounded_count(maximum, kTileRows) <= (maximum - 1) / requests_per_tile);
    return rows == 0 ? 0 : 1 + rounded_count(rows, kTileRows) * requests_per_tile;
}

bool supports_parallel_bigint_segment(std::uint64_t row_count, std::size_t columns) noexcept {
    return row_count >= 4 * kGroupRows && columns >= kMinParallelColumns && columns <= kMaxParallelColumns;
}

Result<std::uint64_t> bigint_segment_page_count(std::uint64_t row_count, std::size_t columns) {
    return segment_shape(row_count, columns).transform([](const SegmentShape& shape) { return shape.pages; });
}

Result<PageRef> write_bigint_segment(Identity identity, const ColumnSegmentBinding& owner,
                                     std::uint64_t row_count, std::span<const Column> columns,
                                     const SegmentWitnessReader& witness,
                                     const BigintSegmentBlockSource& source,
                                     const SegmentPageAppender& append,
                                     const BigintSegmentWorkers* workers) try {
    auto shape = segment_shape(row_count, columns.size());
    if (!shape) {
        return std::unexpected(std::move(shape.error()));
    }
    if (!valid_owner(identity, owner) || !bigint_schema(columns) || !witness || !source || !append) {
        return page_error(ErrorCode::invalid_argument, "invalid private BIGINT column segment owner");
    }
    if (workers && (!workers->read || workers->executor.worker_count() < 2 ||
                    !supports_parallel_bigint_segment(row_count, columns.size()) ||
                    std::ranges::any_of(columns, &Column::nullable))) {
        workers = nullptr;
    }
    return SegmentWriter{identity, owner, *shape, columns, witness, source, append, workers}.run();
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot prepare paged BIGINT column segment");
}

struct BigintSegmentReader::Impl {
    struct DirectoryFrame {
        PageRef ref;
        PageImage page;
    };

    struct ColumnFrame {
        std::uint64_t first_tile = kUnreadOrdinal;
        std::uint64_t first_group = kUnreadOrdinal;
        std::unique_ptr<PageImage> raw;
        ColumnGroup group{};
        std::optional<detail::BigintColumnBlockView> checked;
        std::array<std::int64_t, kTileRows> values{};
        detail::BigintBlockSelection validity{};
    };

    Impl(Anchor pinned, TableDescriptor descriptor, ColumnSegmentBinding binding, SegmentShape extent,
         PageRef root, std::span<const Column> schema, const SegmentPageReader& reader)
        : anchor(pinned), table(descriptor), owner(binding), shape(extent), directory_root(root),
          columns(schema), read(reader), frames(schema.size()),
          raw_dense_range(schema.size() <= kMaxRawCacheColumns &&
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

    [[nodiscard]] Result<PageRef> terminal(std::uint64_t slot) {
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

    [[nodiscard]] Result<void> load_witness(std::uint64_t first) {
        const auto group = first / kGroupRows * kGroupRows;
        auto ref = terminal(shape.group_slot(group) + (first - group) / kTileRows);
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
        const auto rows = shape.tile_rows(first);
        if (body->size() != kWitnessPrefix + rows * kWitnessBytes ||
            !std::ranges::equal(body->first(4), kWitnessTag) || get<std::uint16_t>(*body, 4) != rows ||
            get<std::uint16_t>(*body, 6) != 0 || read_owner(*body) != owner ||
            get<std::uint64_t>(*body, 32) != first) {
            return page_error(ErrorCode::corruption, "paged segment witness coordinate differs");
        }
        first_witness = kUnreadOrdinal;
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
        return {};
    }

    [[nodiscard]] Result<std::uint64_t> checked_ordinal(const RowDirectoryEntry& entry) {
        const auto* location = std::get_if<SegmentRowLocation>(&entry.location);
        if (!location || location->segment != owner.segment || location->ordinal >= shape.rows) {
            return page_error(ErrorCode::corruption, "paged segment locator is outside its owner");
        }
        const auto ordinal = location->ordinal;
        const auto first = ordinal / kTileRows * kTileRows;
        if (first_witness != first) {
            if (auto loaded = load_witness(first); !loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
        }
        if (witnesses[ordinal % kTileRows] != SegmentRowWitness{entry.row_id, entry.version}) {
            return page_error(ErrorCode::corruption, "paged directory and column segment witness differ");
        }
        return ordinal;
    }

    [[nodiscard]] Result<ColumnGroup> load_group(std::uint64_t first, std::size_t column, PageImage& page) {
        const auto rows = shape.group_rows(first);
        auto ref = terminal(shape.group_slot(first) + rounded_count(rows, kTileRows) + column);
        if (!ref) {
            return std::unexpected(std::move(ref.error()));
        }
        if (auto loaded = read(*ref, PageKind::column_block, page); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return open_group(page, anchor, *ref, owner, first, rows, column);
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

    [[nodiscard]] Result<void> unpack_tile(ColumnFrame& frame, std::span<const std::byte> bytes,
                                           std::uint64_t first, bool nullable) {
        const auto block = checked_block(bytes, first, nullable);
        if (!block) {
            return std::unexpected(block.error());
        }
        frame.first_tile = kUnreadOrdinal;
        frame.validity = {};
        if (!block->has_nulls()) {
            if (auto copied = block->copy_dense_values(std::span{frame.values}.first(block->size()));
                !copied) {
                return copied;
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
            if (!frame.raw) {
                frame.raw = std::make_unique_for_overwrite<PageImage>();
            }
            frame.first_group = kUnreadOrdinal;
            auto group = load_group(group_first, column, *frame.raw);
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
            return unpack_tile(frame, *tile, first, columns[column].nullable);
        }
        const auto group_first = first / kGroupRows * kGroupRows;
        const auto index = static_cast<std::size_t>((first - group_first) / kTileRows);
        PageImage scratch;
        auto group = load_group(group_first, column, scratch);
        if (!group) {
            return std::unexpected(std::move(group.error()));
        }
        return unpack_tile(frame, group->blocks[index], first, columns[column].nullable);
    }

    /// Certify every block in schema order while keeping its checked raw bytes borrowed.
    [[nodiscard]] Result<void> bind_range_tile(std::uint64_t first) {
        first_dense_tile = kUnreadOrdinal;
        first_range_tile = kUnreadOrdinal;
        for (std::size_t column = 0; column < frames.size(); ++column) {
            auto& frame = frames[column];
            if (!frame) {
                frame = std::make_unique<ColumnFrame>();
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
        return {};
    }

    [[nodiscard]] Result<bool> copy_range_row(std::uint64_t first, std::size_t lane,
                                              std::span<std::int64_t> output, const DenseBigintRange& range) {
        if (first_range_tile != first) {
            if (auto bound = bind_range_tile(first); !bound) {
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
        output[range.column] = *key;
        if (!range.contains(*key)) {
            return false;
        }
        for (std::size_t column = 0; column < output.size(); ++column) {
            const auto value = cell(column);
            if (!value) {
                return std::unexpected(value.error());
            }
            output[column] = *value;
        }
        return true;
    }

    /// Borrow the checked reached tile only until its column frame is reused.
    [[nodiscard]] Result<ColumnFrame*> value_tile(std::uint64_t ordinal, std::size_t column) {
        auto& frame = frames[column];
        if (!frame) {
            frame = std::make_unique<ColumnFrame>();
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

    /// Check the entire reached tile before reconstructing its single requested lane.
    [[nodiscard]] Result<std::optional<std::int64_t>> point_value(std::uint64_t ordinal, std::size_t column,
                                                                  PageImage& scratch) {
        const auto first = ordinal / kTileRows * kTileRows;
        const auto group_first = first / kGroupRows * kGroupRows;
        const auto group = load_group(group_first, column, scratch);
        if (!group) {
            return std::unexpected(group.error());
        }
        const auto block =
            checked_block(group->blocks[(first - group_first) / kTileRows], first, columns[column].nullable);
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
            if (*value) {
                result.values.emplace_back(**value);
            } else {
                result.values.emplace_back(std::monostate{});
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
    std::array<SegmentRowWitness, kTileRows> witnesses{};
    std::uint64_t first_witness = kUnreadOrdinal;
    std::uint64_t first_dense_tile = kUnreadOrdinal;
    std::uint64_t first_range_tile = kUnreadOrdinal;
    const bool raw_dense_range;
};

BigintSegmentReader::BigintSegmentReader(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

BigintSegmentReader::BigintSegmentReader(BigintSegmentReader&&) noexcept = default;
BigintSegmentReader& BigintSegmentReader::operator=(BigintSegmentReader&&) noexcept = default;
BigintSegmentReader::~BigintSegmentReader() = default;

Result<BigintSegmentReader> BigintSegmentReader::open(const Anchor& anchor, const TableDescriptor& table,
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
        get<std::uint32_t>(*body, 4) != 0 || get<std::uint32_t>(*body, 44) != 0 ||
        get<std::uint32_t>(*body, 40) != columns.size()) {
        return page_error(ErrorCode::corruption, "invalid paged column segment manifest");
    }
    const auto owner = read_owner(*body);
    const auto rows = get<std::uint64_t>(*body, 32);
    const auto directory = get_ref(*body, 48);
    if (owner.table != table.table_id || owner.schema_version != table.schema_version || owner.segment == 0 ||
        rows != table.consolidated_rows || rows > table.row_id_high_water || !valid_edge(ref, directory) ||
        !valid_content_ref(anchor, directory) || !bigint_schema(columns)) {
        return page_error(ErrorCode::corruption, "paged column segment owner or schema differs");
    }
    const auto shape = segment_shape(rows, columns.size());
    if (!shape) {
        return page_error(ErrorCode::corruption, "invalid paged column segment extent");
    }
    return BigintSegmentReader{
        std::make_unique<Impl>(anchor, table, owner, *shape, directory, columns, reader)};
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot bind paged BIGINT column segment");
}

std::uint64_t BigintSegmentReader::segment_id() const noexcept {
    return impl_ ? impl_->owner.segment : 0;
}

std::uint64_t BigintSegmentReader::row_count() const noexcept {
    return impl_ ? impl_->shape.rows : 0;
}

Result<void> BigintSegmentReader::verify_storage() try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged column segment reader is closed");
    }
    auto& owner = *impl_;
    PageImage scratch;
    for (std::uint64_t first = 0; first < owner.shape.rows; first += owner.shape.group_rows(first)) {
        const auto rows = owner.shape.group_rows(first);
        for (std::uint64_t offset = 0; offset < rows; offset += kTileRows) {
            if (auto witness = owner.load_witness(first + offset); !witness) {
                return witness;
            }
        }
        for (std::size_t column = 0; column < owner.columns.size(); ++column) {
            const auto group = owner.load_group(first, column, scratch);
            if (!group) {
                return std::unexpected(group.error());
            }
            for (std::uint64_t offset = 0; offset < rows; offset += kTileRows) {
                const auto block = detail::BigintColumnBlockView::open(group->blocks[offset / kTileRows]);
                if (!block) {
                    return std::unexpected(block.error());
                }
                if (block->size() != owner.shape.tile_rows(first + offset) ||
                    (!owner.columns[column].nullable && block->has_nulls())) {
                    return page_error(ErrorCode::corruption,
                                      "paged column segment BIGINT tile shape differs");
                }
            }
        }
    }
    return {};
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot inspect paged column segment storage");
}

Result<void> BigintSegmentReader::verify_locator(const RowDirectoryEntry& entry) try {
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

Result<std::optional<std::int64_t>> BigintSegmentReader::value(const RowDirectoryEntry& entry,
                                                               std::size_t column) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    if (column >= impl_->shape.columns) {
        return page_error(ErrorCode::invalid_argument, "paged BIGINT column exceeds the segment schema");
    }
    auto ordinal = impl_->checked_ordinal(entry);
    if (!ordinal) {
        return std::unexpected(std::move(ordinal.error()));
    }
    return impl_->load_value(*ordinal, column);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment value");
}

Result<Row> BigintSegmentReader::row(const RowDirectoryEntry& entry) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    Row result;
    if (auto projected =
            impl_->project(entry, std::views::iota(std::size_t{0}, impl_->shape.columns), result);
        !projected) {
        return std::unexpected(std::move(projected.error()));
    }
    return result;
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment row");
}

Result<Row> BigintSegmentReader::read_point(const Anchor& anchor, const TableDescriptor& table,
                                            std::span<const Column> columns, const SegmentPageReader& reader,
                                            const RowDirectoryEntry& entry) try {
    auto segment = open(anchor, table, columns, reader);
    if (!segment) {
        return std::unexpected(std::move(segment.error()));
    }
    auto& owner = *segment->impl_;
    PageImage scratch;
    Row result;
    const auto read_cell = [&](std::uint64_t ordinal, std::size_t column) {
        return owner.point_value(ordinal, column, scratch);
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

Result<bool> BigintSegmentReader::copy_dense_row(const RowDirectoryEntry& entry,
                                                 std::span<std::int64_t> output,
                                                 const DenseBigintRange* range) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    if (output.size() != impl_->shape.columns || (range && range->column >= output.size())) {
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
        return impl_->copy_range_row(first, lane, output, *range);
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

Result<void> BigintSegmentReader::project_row_into(const RowDirectoryEntry& entry,
                                                   std::span<const std::size_t> ordinals, Row& result) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    if (ordinals.size() > impl_->shape.columns ||
        std::ranges::any_of(ordinals, [&](std::size_t column) { return column >= impl_->shape.columns; })) {
        return page_error(ErrorCode::invalid_argument, "paged BIGINT column exceeds the segment schema");
    }
    return impl_->project(entry, ordinals, result);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot read paged BIGINT column segment row");
}

Result<std::int64_t> BigintSegmentReader::project_bigint(const RowDirectoryEntry& entry,
                                                         std::size_t column) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "paged BIGINT column segment is closed");
    }
    if (column >= impl_->shape.columns || impl_->columns[column].nullable) {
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
