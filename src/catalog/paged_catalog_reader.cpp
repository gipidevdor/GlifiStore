// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"

#include "catalog/catalog_validation.hpp"
#include "catalog/paged_catalog_identity.hpp"
#include "catalog/paged_primary_read.hpp"
#include "core/composite_primary_key.hpp"
#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/column_segment.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/row_cursor.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/rows.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <compare>
#include <concepts>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <numeric>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace glifistore::detail {
namespace {

namespace paged = storage::paged;

/// Returns a checked corruption diagnostic for a malformed catalog graph.
[[nodiscard]] std::unexpected<Error> corrupt(std::string_view message) noexcept {
    return paged::page_error(ErrorCode::corruption, message);
}

/// Returns a checked resource limit diagnostic for traversal.
[[nodiscard]] std::unexpected<Error> limit(std::string_view message) noexcept {
    return paged::page_error(ErrorCode::limit, message);
}

/// Keeps ancestor bytes alive for borrowed fences and reuses pages across siblings.
template <std::size_t MaxHeight> class TreePages {
  public:
    /// Allocates and reuses a page image for each active tree depth.
    [[nodiscard]] paged::PageImage& at(std::size_t depth) {
        auto& page = pages_.at(depth);
        if (!page) {
            page = std::make_unique_for_overwrite<paged::PageImage>();
        }
        return *page;
    }

  private:
    std::array<std::unique_ptr<paged::PageImage>, MaxHeight + 1> pages_{};
};

template <typename Key> struct TreeEdge {
    std::optional<std::uint8_t> height;
    std::optional<Key> lower;
    std::optional<Key> upper;
};

/// Accumulates a scan count only if the total remains representable.
bool add_count(std::uint64_t& total, std::uint64_t added) noexcept {
    if (added > std::numeric_limits<std::uint64_t>::max() - total) {
        return false;
    }
    total += added;
    return true;
}

/// Checks that a page reference belongs to the retained snapshot extent.
bool reachable_ref(const paged::Anchor& anchor, paged::PageRef ref) noexcept {
    return ref.id > 0 && ref.id <= anchor.high_water && ref.id != anchor.root.id && ref.birth > 0 &&
           ref.birth <= anchor.generation;
}

/// Checks that the root set agrees with the retained anchor and generation.
bool valid_catalog_snapshot(const paged::Anchor& anchor, const paged::RootSet& roots) noexcept {
    if (!paged::valid_anchor(anchor) || roots.generation != anchor.generation ||
        roots.high_water != anchor.high_water) {
        return false;
    }
    if (anchor.generation == 0) {
        return anchor.high_water == 0 && anchor.root.is_null() && roots.catalog.is_null();
    }
    return anchor.root.id > 0 && anchor.root.id <= anchor.high_water &&
           anchor.root.birth == anchor.generation &&
           (roots.catalog.is_null() || reachable_ref(anchor, roots.catalog));
}

/// Owns the recovering logical catalog until every native graph and SQL check passes.
class CatalogRecovery {
  public:
    [[nodiscard]] Result<void> begin_table(const paged::TableDescriptor& descriptor,
                                           const paged::SchemaDefinition& schema) {
        bigint_tail_.reset();
        if (descriptor.consolidated_rows > kMaxRows ||
            descriptor.consolidated_rows > (kMaxCells - cells_) / schema.columns.size()) {
            return limit("paged consolidated prefix exceeds its row or cell budget");
        }
        if (auto charged = charge_schema_bytes(schema.table_name.size()); !charged) {
            return charged;
        }
        for (const auto& column : schema.columns) {
            if (auto charged = charge_schema_bytes(column.name.size()); !charged) {
                return charged;
            }
        }
        auto [position, inserted] = catalog.tables.try_emplace(schema.table_name);
        if (!inserted) {
            return corrupt("paged catalog repeats a SQL table name");
        }
        table_ = &position->second;
        table_->columns = schema.columns;
        table_->primary_key_columns = schema.primary_key_columns;
        table_->revision = descriptor.revision;
        table_->storage = descriptor.requested_layout;
        table_->delta = DeltaRows(DeltaRows::format_for_schema(schema.columns));
        inline_only_ = descriptor.segment_manifest.is_null() && inline_bigint_width() != 0;
        row_count_ = 0;
        order_.reset();
        key_count_ = 0;
        ordered_base_key_ = true;
        segment_.reset();
        pending_rows_ = 0;
        native_tile_.clear();
        if (descriptor.consolidated_rows != 0) {
            segment_ = std::make_shared<ColumnSegment>();
            segment_->row_count = static_cast<std::size_t>(descriptor.consolidated_rows);
            segment_->prepare_columns(schema.columns);
            const auto width = inline_bigint_width();
            if (width != 0) {
                constexpr std::size_t kMaxTileCells = 8192;
                constexpr std::size_t kMaxTileRows = 64;
                static_assert(paged::kMaxInlineBigintRowColumns <= kMaxTileCells);
                const auto rows = std::min({kMaxTileRows, kMaxTileCells / width, segment_->row_count});
                native_tile_.resize(rows * width);
            }
            if (segment_->bigint_column_slots() != 0) {
                for (std::size_t column = 0; column < schema.columns.size(); ++column) {
                    if (ColumnSegment::stores_dense_bigints(schema.columns[column])) {
                        segment_->build_bigint_column(column).reserve(segment_->row_count);
                    }
                }
            }
        }
        return {};
    }

    [[nodiscard]] std::size_t inline_bigint_width() const noexcept {
        const auto width = table_->columns.size();
        return table_->delta.stores_bigints() && width <= paged::kMaxInlineBigintRowColumns ? width : 0;
    }

    [[nodiscard]] Result<void> add_row(std::uint64_t id, Row&& row) {
        inline_only_ = false;
        const auto width = row.values.size();
        if (auto admitted = check_shape(width); !admitted) {
            return admitted;
        }
        const auto extent = measure_catalog_append(std::span<const Row>{&row, 1}, bytes_);
        if (!extent) {
            return std::unexpected(extent.error());
        }
        if (auto recorded = record_row(id, width, *extent); !recorded) {
            return recorded;
        }
        if (segment_ && row_count_ < segment_->row_count) {
            append_base(row.values);
        } else if (table_->delta.stores_bigints()) {
            table_->delta.append_checked_bigints(row.values, width);
        } else {
            table_->delta.append_checked_values(row.values, width);
        }
        ++row_count_;
        return {};
    }

    /// Decode into private storage and return whether the packed codec admitted the record.
    [[nodiscard]] Result<bool> try_add_bigint_record(std::uint64_t id, std::span<const std::byte> record,
                                                     std::span<std::int64_t> scratch,
                                                     std::size_t byte_budget) {
        const auto width = scratch.size();
        const bool in_base = segment_ && row_count_ < segment_->row_count;
        const auto destination = in_base ? native_tile_row(width) : bigint_tail_.next_row();
        const auto output = destination.empty() ? scratch : destination;
        if (!paged::decode_inline_bigint_row(record, output, byte_budget)) {
            bigint_tail_.reset();
            return false;
        }
        if (auto admitted = check_shape(width); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        if (width > (kMaxCatalogBytes - bytes_) / kCatalogBigintCellBytes) {
            return limit("catalog resident data exceeds 320 MiB limit");
        }
        if (auto recorded = record_row(id, width, bytes_ + width * kCatalogBigintCellBytes); !recorded) {
            return std::unexpected(std::move(recorded.error()));
        }
        if (in_base) {
            settle_native_row(width);
        } else {
            if (destination.empty()) {
                bigint_tail_.refill(table_->delta, width);
                std::ranges::copy(output, bigint_tail_.next_row().begin());
            }
            bigint_tail_.settle_row();
        }
        ++row_count_;
        return true;
    }

    [[nodiscard]] Result<void> finish_rows(const paged::TableDescriptor& descriptor) {
        bigint_tail_.reset();
        if (segment_ && row_count_ < segment_->row_count) {
            return corrupt("paged consolidated prefix exceeds its live rows");
        }
        if (native_tile_.empty() && segment_ && !segment_->bigint_bounds.empty()) {
            for (std::size_t column = 0; column < table_->columns.size(); ++column) {
                const auto dense = segment_->bigint_cells(column);
                if (!dense.empty()) {
                    segment_->bigint_bounds[column] = BigintColumnBounds::from_dense(dense);
                }
            }
        }
        table_->base = segment_;
        return table_->row_ids.finish_recovery(descriptor.row_id_high_water);
    }

    /// Certify an exact indexed key against the checked typed row and remember its rank.
    [[nodiscard]] Result<void> add_key(std::size_t column, std::uint64_t id, const Value& value) {
        const auto ordinal = table_->row_ids.ordinal_of(id);
        if (!ordinal) {
            return corrupt("paged primary key does not name a live row");
        }
        Value scratch;
        const auto base_count = table_->base ? table_->base->row_count : 0;
        const auto& cell = *ordinal < base_count
                               ? table_->base->read_cell(*ordinal, column, scratch)
                               : table_->delta.read_cell(*ordinal - base_count, column, scratch);
        const auto order = paged::compare_primary_keys(table_->columns[column].type, cell, value);
        if (!order) {
            return std::unexpected(order.error());
        }
        if (*order != 0) {
            return corrupt("paged primary key does not resolve to its live row");
        }
        observe_key_rank(*ordinal);
        return {};
    }

    /// Compare a checked signed key without boxing either side of the row witness.
    [[nodiscard]] Result<void> add_bigint_key(std::size_t column, std::uint64_t id, std::int64_t key) {
        const auto ordinal = table_->row_ids.ordinal_of(id);
        if (!ordinal) {
            return corrupt("paged primary key does not name a live row");
        }
        const auto base_count = table_->base ? table_->base->row_count : 0;
        const auto cell = *ordinal < base_count ? table_->base->bigint_cell_at(*ordinal, column)
                                                : table_->delta.bigint_cell_at(*ordinal - base_count, column);
        if (cell != key) {
            return corrupt("paged primary key does not resolve to its live row");
        }
        observe_key_rank(*ordinal);
        return {};
    }

    [[nodiscard]] Result<void> add_pair_key(paged::PrimaryIndexBinding binding, std::uint64_t id,
                                            paged::BigintPairKey key) {
        const auto ordinal = table_->row_ids.ordinal_of(id);
        if (!ordinal) {
            return corrupt("paged primary key does not name a live row");
        }
        const auto base_count = table_->base ? table_->base->row_count : 0;
        const std::array columns{binding.key_column, *binding.second_key_column};
        for (std::size_t part = 0; part < columns.size(); ++part) {
            Value scratch;
            const auto& cell = *ordinal < base_count
                                   ? table_->base->read_cell(*ordinal, columns[part], scratch)
                                   : table_->delta.read_cell(*ordinal - base_count, columns[part], scratch);
            if (cell != Value{key[part]}) {
                return corrupt("paged primary key does not resolve to its live row");
            }
        }
        return {};
    }

    /// Retain the proven key order, allocating a permutation only after an inversion.
    void observe_key_rank(std::size_t ordinal) {
        if (!table_->base) {
            if (!order_ && ordinal != key_count_) {
                order_ = std::make_shared<std::vector<std::uint32_t>>();
                order_->reserve(row_count_);
                order_->resize(key_count_);
                std::iota(order_->begin(), order_->end(), std::uint32_t{0});
            }
            if (order_) {
                order_->push_back(static_cast<std::uint32_t>(ordinal));
            }
        } else if (table_->delta.empty()) {
            ordered_base_key_ &= ordinal == key_count_;
        }
        ++key_count_;
    }

    void finish_index(std::size_t column) {
        if (!table_->base) {
            if (order_) {
                table_->memory_primary_key =
                    MemoryPrimaryKeyLookup{static_cast<std::uint32_t>(column),
                                           static_cast<std::uint32_t>(row_count_), std::move(order_)};
            } else {
                record_ordered_memory_primary_key(*table_);
            }
        } else if (table_->delta.empty() && ordered_base_key_ &&
                   table_->columns[column].type == SqlType::bigint) {
            segment_->ordered_bigint_primary = column;
        }
    }

    [[nodiscard]] std::size_t charged_bytes() const noexcept {
        return bytes_;
    }

    [[nodiscard]] std::size_t charged_cells() const noexcept {
        return cells_;
    }

    [[nodiscard]] bool only_inline_bigints() const noexcept {
        return inline_only_;
    }

    CatalogState catalog;

  private:
    [[nodiscard]] Result<void> check_shape(std::size_t width) const noexcept {
        if (row_count_ == kMaxRows || width > kMaxCells - cells_) {
            return limit("paged catalog exceeds its row or cell budget");
        }
        return {};
    }

    [[nodiscard]] Result<void> record_row(std::uint64_t id, std::size_t width, std::size_t extent) {
        if (auto recorded = table_->row_ids.append_recovered(id); !recorded) {
            return recorded;
        }
        bytes_ = extent;
        cells_ += width;
        return {};
    }

    [[nodiscard]] Result<void> charge_schema_bytes(std::size_t count) {
        if (count > kMaxCatalogBytes - bytes_) {
            return limit("paged catalog schema exceeds its byte budget");
        }
        bytes_ += count;
        return {};
    }

    /// Borrow the destination for one fully admitted row in the active tile.
    [[nodiscard]] std::span<std::int64_t> native_tile_row(std::size_t width) noexcept {
        return std::span{native_tile_}.subspan(pending_rows_ * width, width);
    }

    /// Flush complete tiles and the final short prefix before exposing the next owner.
    void settle_native_row(std::size_t width) {
        ++pending_rows_;
        if (pending_rows_ == native_tile_.size() / width || row_count_ + 1 == segment_->row_count) {
            flush_native_tile(width);
        }
    }

    /// Write one checked encounter-order tile per column and fold the newly written cells.
    void flush_native_tile(std::size_t width) {
        for (std::size_t column = 0; column < width; ++column) {
            auto& target = segment_->build_bigint_column(column);
            const auto offset = target.size();
            target.resize(offset + pending_rows_);
            const auto output = std::span{target}.subspan(offset);
            for (std::size_t row = 0; row < pending_rows_; ++row) {
                output[row] = native_tile_[row * width + column];
            }
            if (!segment_->bigint_bounds.empty()) {
                segment_->bigint_bounds[column].merge(BigintColumnBounds::from_dense(output));
            }
        }
        pending_rows_ = 0;
    }

    void append_base(std::span<Value> cells) {
        if (!native_tile_.empty()) {
            std::ranges::transform(cells, native_tile_row(cells.size()).begin(),
                                   [](const Value& value) { return std::get<std::int64_t>(value); });
            settle_native_row(cells.size());
            return;
        }
        for (std::size_t column = 0; column < cells.size(); ++column) {
            const auto& descriptor = table_->columns[column];
            if (ColumnSegment::stores_dense_bigints(descriptor)) {
                segment_->build_bigint_column(column).push_back(std::get<std::int64_t>(cells[column]));
            } else {
                if (auto* bounds = segment_->build_bounds(column, descriptor.type)) {
                    bounds->include(cells[column]);
                }
                segment_->columns[column].push_back(std::move(cells[column]));
            }
        }
    }

    Table* table_{};
    std::shared_ptr<ColumnSegment> segment_;
    std::shared_ptr<std::vector<std::uint32_t>> order_;
    std::vector<std::int64_t> native_tile_;
    DeltaRows::BigintRecoveryTail bigint_tail_;
    std::size_t pending_rows_{};
    std::size_t row_count_{};
    std::size_t key_count_{};
    std::size_t cells_{};
    std::size_t bytes_{};
    bool inline_only_{};
    bool ordered_base_key_ = true;
};

using RecordPageReader = std::function<Result<paged::RowPageView>(paged::PageRef, paged::PageImage&)>;

/// Keep one checked record page borrowed across consecutive locators in the same scan.
class TableRecordReader {
  public:
    TableRecordReader(paged::Identity identity, const PagedCatalogPageReader& reader,
                      const RecordPageReader& record_reader,
                      const paged::RowValueOverflowReader* native_overflow = nullptr,
                      const paged::RowValueOverflowReader* native_contiguous = nullptr) noexcept
        : identity_(identity), read_(reader), read_record_page_(record_reader),
          native_overflow_(native_overflow), native_contiguous_(native_contiguous) {}

    TableRecordReader(const TableRecordReader&) = delete;
    TableRecordReader& operator=(const TableRecordReader&) = delete;

    /// Borrow one checked incarnation until this reader selects another page.
    [[nodiscard]] Result<const paged::RowPageView*> page(paged::PageRef ref) {
        if (!row_page_ || ref != row_ref_) {
            if (auto loaded = switch_page(ref); !loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
        }
        return &*row_page_;
    }

    /// Retain the scalar slot witness for every record, including inside directory runs.
    [[nodiscard]] static Result<paged::RowRecordImage> checked_slot(const paged::RowPageView& view,
                                                                    std::uint16_t slot, std::uint64_t id,
                                                                    std::uint64_t version) {
        const auto borrowed = view.record(slot);
        if (!borrowed || borrowed->row_id != id || borrowed->version != version) {
            return corrupt("paged directory and row slot witnesses do not match");
        }
        return *borrowed;
    }

    [[nodiscard]] Result<paged::RowRecordImage> record(const paged::RowDirectoryEntry& entry,
                                                       const paged::RowRecordLocation& location) {
        const auto loaded = page(location.page);
        if (!loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return checked_slot(**loaded, location.slot, entry.row_id, entry.version);
    }

    [[nodiscard]] Result<Row> decode(const paged::RowRecordImage& image, paged::PageRef page,
                                     std::uint64_t table, std::span<const Column> columns,
                                     std::size_t byte_budget) const;

  private:
    [[nodiscard]] Result<void> switch_page(paged::PageRef ref);

    [[nodiscard]] Result<void> read_overflow(paged::PageRef index, paged::OverflowOwner owner,
                                             std::span<std::byte> bytes) const;
    [[nodiscard]] Result<void> read_contiguous(paged::PageRef first, paged::OverflowOwner owner,
                                               std::span<std::byte> bytes) const;

    paged::Identity identity_;
    const PagedCatalogPageReader& read_;
    const RecordPageReader& read_record_page_;
    const paged::RowValueOverflowReader* native_overflow_;
    const paged::RowValueOverflowReader* native_contiguous_;
    paged::PageRef row_ref_;
    paged::PageImage row_image_;
    std::optional<paged::RowPageView> row_page_;
};

/// Apply the same typed payload bound to rows owned by a column segment.
[[nodiscard]] Result<Row> read_segment_row(paged::ColumnSegmentReader& segment,
                                           const paged::RowDirectoryEntry& entry, std::size_t byte_budget) {
    auto row = segment.row(entry);
    if (!row) {
        return row;
    }
    const auto bytes = measure_catalog_append(std::span<const Row>{&*row, 1}, 0);
    if (!bytes) {
        return std::unexpected(bytes.error());
    }
    if (*bytes > byte_budget) {
        return limit("paged column row exceeds its byte budget");
    }
    return row;
}

struct FixedBigintVisitor {
    std::function<Result<void>()> row;
    std::function<std::size_t(std::size_t)> settle_prefix;
};

/// Native measurement or private consolidation only. Every omitted repeated node read retains its ordinary logical charge.
struct NativeCatalogCensus {
    const FixedBigintVisitor* fixed_bigint_row;
    std::function<Result<void>(paged::PageRef)> admit_cached;
    std::function<Result<void>(std::uint64_t)> charge_reads;
    const std::uint64_t& reads;
    std::uint64_t allowance;
};

/// Own checked inline nodes and a consecutive leaf-slot witness for one serialized catalog table.
class CheckedPrimaryPath {
  public:
    CheckedPrimaryPath(paged::Identity identity, paged::PrimaryIndexBinding binding,
                       const NativeCatalogCensus& census) noexcept
        : identity_(identity), binding_(binding), census_(census) {}

    template <typename Key>
        requires(std::same_as<Key, Value> || std::same_as<Key, paged::BigintPairKey>)
    [[nodiscard]] Result<std::optional<std::uint64_t>> lookup(paged::PageRef root, const Key& key,
                                                              const PagedCatalogPageReader& read) {
        if (successor_available_ && root == previous_.slots.front().ref) {
            const auto leaf_depth = previous_.size - 1;
            const auto& slot = previous_.slots[leaf_depth];
            const auto& leaf = *frames_[leaf_depth].node;
            const auto next = slot.ordinal + 1;
            if (next < slot.count && matches_inline_key(leaf.key(next), key)) {
                // Every frame on this unchanged path would be a checked cache hit.
                // This exact next key selects the same inherited branch fences.
                if (auto charged = census_.charge_reads(previous_.size); !charged) {
                    return std::unexpected(std::move(charged.error()));
                }
                successor_pending_ = true;
                return leaf.row_id(next);
            }
        }
        successor_available_ = false;
        successor_pending_ = false;
        std::size_t depth = 0;
        const auto open = [&](paged::PageRef ref, paged::PageImage& scratch,
                              const paged::PrimaryIndexPageReader& reader) {
            return read_node(ref, frames_.at(depth++), scratch, reader);
        };
        const paged::PrimaryIndexNodeReader reader = std::cref(open);
        if constexpr (std::same_as<Key, paged::BigintPairKey>) {
            return paged::lookup_bigint_pair_index(root, identity_, binding_, key, read, &reader, &current_);
        } else {
            return paged::lookup_primary_index(root, identity_, binding_, key, read, &reader, &current_);
        }
    }

    /// Advance only an exact checked prefix in the same leaf. A decline leaves every counter untouched.
    template <typename Read>
        requires std::same_as<std::invoke_result_t<const Read&, std::size_t, std::size_t>, std::int64_t>
    [[nodiscard]] Result<std::size_t> accept_successors(std::uint64_t first_id, std::size_t remaining,
                                                        const Read& read) {
        if (!successor_available_) {
            return 0;
        }
        const auto depth = previous_.size - 1;
        auto& slot = previous_.slots[depth];
        const auto& leaf = *frames_[depth].node;
        const auto first = slot.ordinal + 1;
        const auto affordable = (census_.allowance - census_.reads) / previous_.size;
        const auto count = std::min<std::uint64_t>({remaining, slot.count - first, affordable});
        auto prefix = leaf.matching_pair_prefix(first, first_id, count, read);
        if (prefix == 0) {
            return 0;
        }
        prefix = census_.fixed_bigint_row->settle_prefix(prefix);
        if (prefix == 0) {
            return 0;
        }
        if (auto charged = census_.charge_reads(prefix * previous_.size); !charged) {
            return std::unexpected(std::move(charged.error()));
        }
        slot.ordinal += prefix;
        return prefix;
    }

    /// Only a complete exact-hit row lookup participates in a coverage proof.
    void observe() noexcept {
        if (successor_pending_) {
            ++previous_.slots[previous_.size - 1].ordinal;
            successor_pending_ = false;
            return;
        }
        const auto now = std::span{current_.slots}.first(current_.size);
        if (ordered_) {
            const auto prior = std::span{previous_.slots}.first(previous_.size);
            if (prior.empty()) {
                ordered_ = !now.empty() && std::ranges::all_of(now, first_slot);
                pages_ = now.size();
            } else {
                ordered_ = consecutive(prior, now);
            }
        }
        // A fresh exact descent can restart a local run at any ordinal. It can never
        // repair a gap in the independent whole-index coverage proof.
        previous_.size = now.size();
        std::ranges::copy(now, previous_.slots.begin());
        successor_available_ = !now.empty();
        for (std::size_t depth = 0; depth < now.size(); ++depth) {
            const auto& node = frames_[depth].node;
            const auto& slot = now[depth];
            if (!node || !node->matches(slot.ref, identity_, binding_) || node->size() != slot.count) {
                successor_available_ = false;
                break;
            }
        }
    }

    [[nodiscard]] std::optional<std::uint64_t> complete_pages() const noexcept {
        const auto path = std::span{previous_.slots}.first(previous_.size);
        return ordered_ && !path.empty() && std::ranges::all_of(path, last_slot) ? std::optional{pages_}
                                                                                 : std::nullopt;
    }

  private:
    using Slot = paged::PrimaryIndexPathObservation::Slot;

    struct Frame {
        std::unique_ptr<paged::PageImage> image;
        std::optional<paged::PrimaryIndexView> node;
    };

    [[nodiscard]] static bool matches_inline_key(paged::PrimaryIndexKeyView actual,
                                                 const Value& expected) noexcept {
        const auto* integer = std::get_if<std::int64_t>(&expected);
        return integer && !actual.external && actual.inline_bytes.size() == sizeof(std::uint64_t) &&
               std::bit_cast<std::int64_t>(core::read_le<std::uint64_t>(
                   actual.inline_bytes.first<sizeof(std::uint64_t)>())) == *integer;
    }

    [[nodiscard]] static bool matches_inline_key(paged::PrimaryIndexKeyView actual,
                                                 paged::BigintPairKey expected) {
        const auto decoded = paged::read_bigint_pair_key(actual);
        return decoded && *decoded == expected;
    }

    [[nodiscard]] static bool first_slot(const Slot& slot) noexcept {
        return slot.ordinal == 0;
    }

    [[nodiscard]] static bool last_slot(const Slot& slot) noexcept {
        return slot.ordinal + 1 == slot.count;
    }

    [[nodiscard]] bool consecutive(std::span<const Slot> before, std::span<const Slot> now) noexcept {
        if (before.size() != now.size()) {
            return false;
        }
        const auto difference = std::ranges::mismatch(before, now, [](const Slot& a, const Slot& b) {
            return a.ref == b.ref && a.ordinal == b.ordinal && a.count == b.count;
        });
        if (difference.in1 == before.end() || difference.in1->ref != difference.in2->ref ||
            difference.in1->count != difference.in2->count ||
            difference.in1->ordinal + 1 != difference.in2->ordinal) {
            return false;
        }
        const auto descendants = static_cast<std::size_t>(before.end() - difference.in1 - 1);
        return std::ranges::all_of(before.last(descendants), last_slot) &&
               std::ranges::all_of(now.last(descendants), first_slot) && add_count(pages_, descendants);
    }

    [[nodiscard]] Result<paged::PrimaryIndexView> read_node(paged::PageRef ref, Frame& frame,
                                                            paged::PageImage& scratch,
                                                            const paged::PrimaryIndexPageReader& reader) {
        if (frame.node && frame.node->matches(ref, identity_, binding_)) {
            if (auto charged = census_.admit_cached(ref); !charged) {
                return std::unexpected(std::move(charged.error()));
            }
            return *frame.node;
        }
        frame.node.reset();
        if (!frame.image) {
            try {
                frame.image = std::make_unique_for_overwrite<paged::PageImage>();
            } catch (const std::bad_alloc&) {
                // Retain the ordinary single-page scratch route on optional allocation failure.
            }
        }
        auto& image = frame.image ? *frame.image : scratch;
        if (auto loaded = reader(ref, paged::PageKind::index, image); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        auto checked = paged::PrimaryIndexView::open(image, ref, identity_, binding_, reader);
        if (checked && frame.image && !checked->has_external_keys()) {
            frame.node.emplace(*checked);
        }
        return checked;
    }

    paged::Identity identity_;
    paged::PrimaryIndexBinding binding_;
    const NativeCatalogCensus& census_;
    std::array<Frame, paged::kMaxPrimaryIndexHeight + 1U> frames_;
    paged::PrimaryIndexPathObservation previous_;
    paged::PrimaryIndexPathObservation current_;
    std::uint64_t pages_{};
    bool ordered_ = true;
    bool successor_available_ = false;
    bool successor_pending_ = false;
};

class TableScan {
  public:
    /// Binds a table scan to the admitted schema, page reader and visitor.
    TableScan(const paged::Anchor& anchor, const paged::TableDescriptor& table,
              const paged::SchemaDefinition& schema, const PagedCatalogReadLimits& limits,
              const PagedCatalogPageReader& reader, const RecordPageReader& record_reader,
              const PagedCatalogVisitor& visitor, CatalogRecovery* recovery,
              const NativeCatalogCensus* census) noexcept
        : anchor_(anchor), identity_(anchor.identity), table_(table), schema_(schema), limits_(limits),
          read_(reader), records_(identity_, reader, record_reader), visitor_(visitor), recovery_(recovery),
          inline_bigint_width_(recovery ? recovery->inline_bigint_width() : 0), census_(census) {}

    [[nodiscard]] Result<PagedCatalogTableSummary> run();

  private:
    [[nodiscard]] Result<void> walk_directory(paged::PageRef ref, TreeEdge<std::uint64_t> edge,
                                              std::size_t depth,
                                              TreePages<paged::kMaxRowDirectoryHeight>& pages);
    [[nodiscard]] Result<void> verify_pair_leaf(const paged::RowDirectoryView& leaf);
    [[nodiscard]] Result<void> verify_row(const paged::RowDirectoryEntry& entry, bool checked_bounds);
    template <typename Key>
        requires(std::same_as<Key, Value> || std::same_as<Key, paged::BigintPairKey>)
    [[nodiscard]] Result<void> verify_key(std::uint64_t row_id, const Key& key);
    [[nodiscard]] Result<void> accept_fixed_row(const paged::RowDirectoryEntry& entry, std::int64_t key);
    [[nodiscard]] Result<void> accept_fixed_pair(std::uint64_t row_id, paged::BigintPairKey key);
    void observe_pair_order(paged::BigintPairKey key) noexcept;
    [[nodiscard]] Result<void> accept_row(const paged::RowDirectoryEntry& entry, Row&& row);
    [[nodiscard]] Result<void> walk_index(paged::PageRef ref, TreeEdge<paged::PrimaryIndexKeyView> edge,
                                          std::size_t depth, TreePages<paged::kMaxPrimaryIndexHeight>& pages);
    [[nodiscard]] Result<void> check_index_node(const paged::PrimaryIndexView& node,
                                                const TreeEdge<paged::PrimaryIndexKeyView>& edge) const;

    const paged::Anchor& anchor_;
    paged::Identity identity_;
    const paged::TableDescriptor& table_;
    const paged::SchemaDefinition& schema_;
    const PagedCatalogReadLimits& limits_;
    const PagedCatalogPageReader& read_;
    TableRecordReader records_;
    const PagedCatalogVisitor& visitor_;
    CatalogRecovery* const recovery_;
    const std::size_t inline_bigint_width_;
    const NativeCatalogCensus* const census_;
    std::size_t fixed_bigint_width_{};
    std::optional<paged::ColumnSegmentReader> segment_;
    std::optional<std::size_t> key_column_;
    std::optional<CheckedPrimaryPath> index_path_;
    std::vector<Value> previous_composite_key_;
    std::optional<paged::BigintPairKey> previous_pair_key_;
    paged::PrimaryIndexBinding index_binding_{};
    PagedCatalogTableSummary counts_;
    std::uint64_t previous_row_{};
    std::array<std::int64_t, paged::kMaxInlineBigintRowColumns> bigint_row_;
};

/// Check key and index compatibility, scan any row directory and optionally verify the index count.
[[nodiscard]] Result<PagedCatalogTableSummary> TableScan::run() {
    const auto pair = paged::bigint_pair_index_binding(table_.table_id, table_.schema_version,
                                                       schema_.columns, schema_.primary_key_columns);
    const bool indexed_pair = pair && !table_.primary_index.is_null();
    if (!indexed_pair && !schema_.primary_key_columns.empty() && limits_.verify_primary_keys &&
        !limits_.defer_composite_keys && !recovery_ && !limits_.verify_ordered_composite_keys) {
        return std::unexpected(Error{ErrorCode::unsupported, "paged catalog reader needs a tuple index"});
    }
    counts_.ordered_composite_keys =
        !recovery_ && limits_.verify_primary_keys && !schema_.primary_key_columns.empty();
    const auto key = std::ranges::find(schema_.columns, true, &Column::primary_key);
    if (key != schema_.columns.end()) {
        key_column_ = static_cast<std::size_t>(key - schema_.columns.begin());
        index_binding_ = {table_.table_id, table_.schema_version, key->type,
                          static_cast<std::uint32_t>(*key_column_)};
    }
    if (indexed_pair) {
        index_binding_ = *pair;
    }
    if (census_ && (key_column_ || indexed_pair) && limits_.verify_primary_keys &&
        index_binding_.key_type == SqlType::bigint) {
        index_path_.emplace(identity_, index_binding_, *census_);
    }
    const bool fixed_pair = indexed_pair && limits_.verify_primary_keys && table_.segment_manifest.is_null();
    if (census_ && census_->fixed_bigint_row && (schema_.primary_key_columns.empty() || fixed_pair) &&
        paged::inline_bigint_row_extent(schema_.columns.size()) != 0 &&
        std::ranges::all_of(schema_.columns, ColumnSegment::stores_dense_bigints)) {
        fixed_bigint_width_ = schema_.columns.size();
    }
    if (!key_column_ && !indexed_pair && !table_.primary_index.is_null()) {
        return corrupt("paged table has a primary index without a key column");
    }
    if (!table_.segment_manifest.is_null()) {
        auto segment = paged::ColumnSegmentReader::open(anchor_, table_, schema_.columns, read_);
        if (!segment) {
            return std::unexpected(std::move(segment.error()));
        }
        segment_.emplace(std::move(*segment));
    }
    if (!table_.row_directory.is_null()) {
        TreePages<paged::kMaxRowDirectoryHeight> pages;
        if (auto rows = walk_directory(table_.row_directory, {}, 0, pages); !rows) {
            return std::unexpected(std::move(rows.error()));
        }
    }
    if ((key_column_ && table_.primary_index.is_null() != (counts_.live_rows == 0)) ||
        (indexed_pair && counts_.live_rows == 0)) {
        return corrupt("paged table key index presence does not match its live rows");
    }
    if (segment_ && counts_.live_rows < table_.consolidated_rows) {
        return corrupt("paged consolidated prefix exceeds its live rows");
    }
    if (recovery_) {
        if (auto done = recovery_->finish_rows(table_); !done) {
            return std::unexpected(std::move(done.error()));
        }
    }
    if (limits_.verify_primary_keys && !table_.primary_index.is_null()) {
        const auto covered = index_path_ ? index_path_->complete_pages() : std::nullopt;
        if (covered) {
            if (auto charged = census_->charge_reads(*covered); !charged) {
                return std::unexpected(std::move(charged.error()));
            }
            counts_.primary_keys = counts_.live_rows;
        } else {
            TreePages<paged::kMaxPrimaryIndexHeight> pages;
            if (auto index = walk_index(table_.primary_index, {}, 0, pages); !index) {
                return std::unexpected(std::move(index.error()));
            }
        }
        if (counts_.primary_keys != counts_.live_rows) {
            return corrupt("paged table key count does not match its live rows");
        }
        if (recovery_ && key_column_) {
            recovery_->finish_index(*key_column_);
        }
    }
    return counts_;
}

/// Walks row-directory nodes with height and key-fence checks.
[[nodiscard]] Result<void> TableScan::walk_directory(paged::PageRef ref, TreeEdge<std::uint64_t> edge,
                                                     std::size_t depth,
                                                     TreePages<paged::kMaxRowDirectoryHeight>& pages) {
    auto& image = pages.at(depth);
    if (auto loaded = read_(ref, paged::PageKind::row_directory, image); !loaded) {
        return loaded;
    }
    const auto node = paged::RowDirectoryView::open(image, ref, identity_, table_.table_id);
    if (!node) {
        return std::unexpected(node.error());
    }
    if ((edge.height && node->height() != *edge.height) || (edge.lower && node->minimum() != *edge.lower) ||
        (edge.upper && node->maximum_fence() >= *edge.upper)) {
        return corrupt("paged row-directory edge does not match");
    }
    if (depth == 0) {
        counts_.counted_directory = node->live_rows().has_value();
    } else if (!node->live_rows()) {
        counts_.counted_directory = false;
    }
    if (node->height() == 0) {
        const auto checked_bounds =
            node->covers_table_bounds(previous_row_, table_.row_id_high_water, table_.revision);
        if (checked_bounds && fixed_bigint_width_ != 0 && index_binding_.second_key_column && index_path_) {
            return verify_pair_leaf(*node);
        }
        for (std::size_t index = 0; index < node->size(); ++index) {
            if (auto row = verify_row(*node->entry(index), checked_bounds); !row) {
                return row;
            }
        }
        return {};
    }
    for (std::size_t index = 0; index < node->size(); ++index) {
        const auto child = *node->child(index);
        auto upper = edge.upper;
        if (const auto next = node->child(index + 1)) {
            upper = next->minimum;
        }
        const TreeEdge<std::uint64_t> child_edge{static_cast<std::uint8_t>(node->height() - 1), child.minimum,
                                                 upper};
        const auto before = counts_.live_rows;
        if (auto walked = walk_directory(child.page, child_edge, depth + 1, pages); !walked) {
            return walked;
        }
        if (child.live_rows && *child.live_rows != counts_.live_rows - before) {
            return corrupt("paged row-directory child count differs");
        }
    }
    return {};
}

/// Project a checked page-local run once, then settle each authoritative key in encounter order.
Result<void> TableScan::verify_pair_leaf(const paged::RowDirectoryView& leaf) {
    const std::array<std::size_t, 2> ordinals{index_binding_.key_column, *index_binding_.second_key_column};
    std::array<std::int64_t, 2 * paged::kMaxRowDirectoryLeafEntries> keys;
    for (std::size_t first = 0; first < leaf.size();) {
        const auto run = leaf.record_run(first);
        if (run) {
            auto page = records_.page(run->first.page);
            if (!page) {
                return std::unexpected(std::move(page.error()));
            }
            const auto checked = paged::CheckedBigintRun::bind(**page, *run, fixed_bigint_width_, ordinals,
                                                               keys, limits_.row_bytes);
            if (checked) {
                std::optional<Error> failure;
                const auto consumed = checked->visit([&](const auto& read, std::size_t count) {
                    std::size_t lane = 0;
                    while (lane < count) {
                        const auto relative = [&](std::size_t offset, std::size_t component) {
                            return read(lane + offset, component);
                        };
                        auto matched =
                            index_path_->accept_successors(run->row_id + lane, count - lane, relative);
                        if (!matched) {
                            failure.emplace(std::move(matched.error()));
                            break;
                        }
                        if (*matched != 0) {
                            // The immutable checked leaf is strictly increasing from the previous hit.
                            // Only the last tuple is needed to compare against the following observation.
                            lane += *matched;
                            previous_row_ = run->row_id + (lane - 1);
                            counts_.live_rows += *matched;
                            observe_pair_order({read(lane - 1, 0), read(lane - 1, 1)});
                            continue;
                        }
                        previous_row_ = run->row_id + lane;
                        if (auto row = accept_fixed_pair(previous_row_, {read(lane, 0), read(lane, 1)});
                            !row) {
                            failure.emplace(std::move(row.error()));
                            break;
                        }
                        ++lane;
                    }
                    return lane;
                });
                if (failure) {
                    return std::unexpected(std::move(*failure));
                }
                assert(consumed == run->count);
                first += consumed;
                continue;
            }
        }
        // A later exceptional slot cannot precede an earlier key, work or payload rejection.
        const auto end = first + (run ? run->count : 1);
        for (; first < end; ++first) {
            if (auto row = verify_row(*leaf.entry(first), true); !row) {
                return row;
            }
        }
    }
    return {};
}

/// Checks the row locator, decodes its values and calls the visitor for a live row.
[[nodiscard]] Result<void> TableScan::verify_row(const paged::RowDirectoryEntry& entry, bool checked_bounds) {
    if (!checked_bounds && (entry.row_id <= previous_row_ || entry.row_id > table_.row_id_high_water ||
                            entry.version > table_.revision)) {
        return corrupt("paged directory row exceeds table identity or revision witnesses");
    }
    previous_row_ = entry.row_id;
    if (std::holds_alternative<paged::RowTombstone>(entry.location)) {
        ++counts_.tombstones;
        return {};
    }
    const auto* location = std::get_if<paged::RowRecordLocation>(&entry.location);
    if (!location) {
        const auto& position = std::get<paged::SegmentRowLocation>(entry.location);
        if (!segment_ || position.ordinal != counts_.live_rows ||
            position.ordinal >= table_.consolidated_rows) {
            return corrupt("paged column locator differs from its consolidated prefix");
        }
        if (fixed_bigint_width_ != 0) {
            const auto integers = std::span{bigint_row_}.first(fixed_bigint_width_);
            if (auto copied = segment_->copy_dense_row(entry, integers, nullptr); !copied) {
                return std::unexpected(std::move(copied.error()));
            }
            return accept_fixed_row(entry, key_column_ ? integers[*key_column_] : 0);
        }
        auto row = read_segment_row(*segment_, entry, limits_.row_bytes);
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        return accept_row(entry, std::move(*row));
    }
    if (segment_ && counts_.live_rows < table_.consolidated_rows &&
        entry.version <= table_.segment_manifest.birth) {
        return corrupt("paged record locator interrupts its consolidated prefix");
    }
    const auto image = records_.record(entry, *location);
    if (!image) {
        return std::unexpected(image.error());
    }
    if (fixed_bigint_width_ != 0) {
        if (index_binding_.second_key_column) {
            const std::array<std::size_t, 2> ordinals{index_binding_.key_column,
                                                      *index_binding_.second_key_column};
            paged::BigintPairKey key{};
            if (paged::decode_inline_bigint_projection(image->bytes, fixed_bigint_width_, ordinals, key,
                                                       limits_.row_bytes)) {
                return accept_fixed_pair(entry.row_id, key);
            }
        } else {
            std::int64_t key = 0;
            const auto ordinals =
                key_column_ ? std::span<const std::size_t>{&*key_column_, 1} : std::span<const std::size_t>{};
            const auto values = std::span{&key, ordinals.size()};
            if (paged::decode_inline_bigint_projection(image->bytes, fixed_bigint_width_, ordinals, values,
                                                       limits_.row_bytes)) {
                return accept_fixed_row(entry, key);
            }
        }
    }
    if (inline_bigint_width_ != 0) {
        const auto integers = std::span{bigint_row_}.first(inline_bigint_width_);
        auto recovered =
            recovery_->try_add_bigint_record(entry.row_id, image->bytes, integers, limits_.row_bytes);
        if (!recovered) {
            return std::unexpected(std::move(recovered.error()));
        }
        if (*recovered) {
            ++counts_.live_rows;
            return {};
        }
    }
    auto row = records_.decode(*image, location->page, table_.table_id, schema_.columns, limits_.row_bytes);
    if (!row) {
        return std::unexpected(row.error());
    }
    return accept_row(entry, std::move(*row));
}

template <typename Key>
    requires(std::same_as<Key, Value> || std::same_as<Key, paged::BigintPairKey>)
Result<void> TableScan::verify_key(std::uint64_t row_id, const Key& key) {
    const auto lookup = [&] {
        if (index_path_) {
            return index_path_->lookup(table_.primary_index, key, read_);
        }
        if constexpr (std::same_as<Key, paged::BigintPairKey>) {
            return paged::lookup_bigint_pair_index(table_.primary_index, identity_, index_binding_, key,
                                                   read_);
        } else {
            return paged::lookup_primary_index(table_.primary_index, identity_, index_binding_, key, read_);
        }
    };
    const auto found = lookup();
    if (!found) {
        return std::unexpected(found.error());
    }
    if (*found != row_id) {
        return corrupt("paged primary key does not resolve to its live row");
    }
    if (index_path_) {
        index_path_->observe();
    }
    return {};
}

Result<void> TableScan::accept_fixed_row(const paged::RowDirectoryEntry& entry, std::int64_t key) {
    if (key_column_ && limits_.verify_primary_keys) {
        if (auto verified = verify_key(entry.row_id, Value{key}); !verified) {
            return verified;
        }
    }
    ++counts_.live_rows;
    return census_->fixed_bigint_row->row();
}

void TableScan::observe_pair_order(paged::BigintPairKey key) noexcept {
    if (!counts_.ordered_composite_keys) {
        return;
    }
    if (previous_pair_key_ && !(*previous_pair_key_ < key)) {
        counts_.ordered_composite_keys = false;
        previous_pair_key_.reset();
    } else {
        previous_pair_key_ = key;
    }
}

Result<void> TableScan::accept_fixed_pair(std::uint64_t row_id, paged::BigintPairKey key) {
    if (auto verified = verify_key(row_id, key); !verified) {
        return verified;
    }
    observe_pair_order(key);
    ++counts_.live_rows;
    return census_->fixed_bigint_row->row();
}

Result<void> TableScan::accept_row(const paged::RowDirectoryEntry& entry, Row&& row) {
    if (key_column_ && limits_.verify_primary_keys && !recovery_) {
        if (auto verified = verify_key(entry.row_id, row.values[*key_column_]); !verified) {
            return verified;
        }
    }
    if (index_binding_.second_key_column && limits_.verify_primary_keys && !recovery_) {
        const auto* first = std::get_if<std::int64_t>(&row.values[index_binding_.key_column]);
        const auto* second = std::get_if<std::int64_t>(&row.values[*index_binding_.second_key_column]);
        if (!first || !second) {
            return corrupt("paged primary tuple differs from schema");
        }
        const paged::BigintPairKey key{*first, *second};
        if (auto verified = verify_key(entry.row_id, key); !verified) {
            return verified;
        }
        if (census_) {
            observe_pair_order(key);
        }
    }
    ++counts_.live_rows;
    if (recovery_) {
        return recovery_->add_row(entry.row_id, std::move(row));
    }
    const auto key = std::span{schema_.primary_key_columns};
    if (!previous_composite_key_.empty()) {
        std::size_t component = 0;
        const auto order = compare_composite_key_members(key, [&](std::size_t column) {
            return previous_composite_key_[component++] <=> row.values[column];
        });
        if (limits_.defer_composite_keys || index_binding_.second_key_column) {
            if (!(order < 0)) {
                counts_.ordered_composite_keys = false;
                previous_composite_key_.clear();
            }
        } else if (order == 0) {
            return corrupt("duplicate persisted PRIMARY KEY");
        } else if (!(order < 0)) {
            return paged::page_error(ErrorCode::unsupported,
                                     "paged compound PRIMARY KEY order needs recovery");
        }
    }
    if (visitor_.row) {
        if (auto visited = visitor_.row(table_, entry.row_id, entry.version, row); !visited) {
            return visited;
        }
    }
    if (counts_.ordered_composite_keys && (!census_ || !index_binding_.second_key_column)) {
        previous_composite_key_.clear();
        previous_composite_key_.reserve(key.size());
        for (const auto column : key) {
            previous_composite_key_.push_back(std::move(row.values[column]));
        }
    }
    return {};
}

/// Replacing scratch ends the preceding borrow even when the new page is rejected.
Result<void> TableRecordReader::switch_page(paged::PageRef ref) {
    row_ref_ = {};
    row_page_.reset();
    auto page = read_record_page_(ref, row_image_);
    if (!page) {
        return std::unexpected(std::move(page.error()));
    }
    row_page_ = *page;
    row_ref_ = ref;
    return {};
}

/// Decode the qualified slot using the same overflow ownership checks in each scan mode.
[[nodiscard]] Result<Row> TableRecordReader::decode(const paged::RowRecordImage& image, paged::PageRef page,
                                                    std::uint64_t table, std::span<const Column> columns,
                                                    std::size_t byte_budget) const {
    return paged::decode_row_values(
        image.bytes, columns, page, table, image.row_id, byte_budget,
        [this](paged::PageRef index, paged::OverflowOwner owner, std::span<std::byte> bytes) {
            return read_overflow(index, owner, bytes);
        },
        [this](paged::PageRef first, paged::OverflowOwner owner, std::span<std::byte> bytes) {
            return read_contiguous(first, owner, bytes);
        });
}

/// Reads an overflow value through its checked owner and index.
[[nodiscard]] Result<void> TableRecordReader::read_overflow(paged::PageRef index, paged::OverflowOwner owner,
                                                            std::span<std::byte> bytes) const {
    if (native_overflow_) {
        return (*native_overflow_)(index, owner, bytes);
    }
    paged::PageImage page;
    if (auto loaded = read_(index, paged::PageKind::overflow_index, page); !loaded) {
        return loaded;
    }
    const auto view = paged::OverflowIndexView::open(page, index, identity_, owner);
    if (!view) {
        return std::unexpected(view.error());
    }
    return paged::read_overflow_into(*view, 0, bytes, read_);
}

Result<void> TableRecordReader::read_contiguous(paged::PageRef first, paged::OverflowOwner owner,
                                                std::span<std::byte> bytes) const {
    if (native_contiguous_) {
        return (*native_contiguous_)(first, owner, bytes);
    }
    return paged::read_contiguous_overflow_into(first, identity_, owner, bytes, read_);
}

/// Checks primary-node binding, height and separator fences.
[[nodiscard]] Result<void>
TableScan::check_index_node(const paged::PrimaryIndexView& node,
                            const TreeEdge<paged::PrimaryIndexKeyView>& edge) const {
    if (edge.height && node.height() != *edge.height) {
        return corrupt("paged primary index height does not match");
    }
    if (edge.lower) {
        const auto order =
            paged::compare_primary_index_keys(node.key(0), *edge.lower, identity_, index_binding_, read_);
        if (!order) {
            return std::unexpected(order.error());
        }
        if (*order != 0) {
            return corrupt("paged primary index lower fence does not match");
        }
    }
    if (edge.upper) {
        const auto order = paged::compare_primary_index_keys(node.key(node.size() - 1), *edge.upper,
                                                             identity_, index_binding_, read_);
        if (!order) {
            return std::unexpected(order.error());
        }
        if (*order >= 0) {
            return corrupt("paged primary index crosses its upper fence");
        }
    }
    // The checked node admits external slots only for TEXT.
    if (index_binding_.key_type != SqlType::text) {
        return {};
    }
    for (std::size_t position = 0; position < node.size(); ++position) {
        const auto key = node.key(position);
        if (key.external) {
            if (key.external->logical_size > limits_.row_bytes) {
                return limit("paged primary index key exceeds row byte budget");
            }
            // A comparator can finish before reading every byte of an external key.
            if (!recovery_ || node.height() != 0) {
                if (auto resolved = paged::read_primary_index_key(key, identity_, index_binding_, read_);
                    !resolved) {
                    return std::unexpected(std::move(resolved.error()));
                }
            }
        }
    }
    return {};
}

/// Check index edges and count leaf entries. Per-row lookups run in verify_row().
[[nodiscard]] Result<void> TableScan::walk_index(paged::PageRef ref,
                                                 TreeEdge<paged::PrimaryIndexKeyView> edge, std::size_t depth,
                                                 TreePages<paged::kMaxPrimaryIndexHeight>& pages) {
    auto& image = pages.at(depth);
    if (auto loaded = read_(ref, paged::PageKind::index, image); !loaded) {
        return loaded;
    }
    const auto node = paged::PrimaryIndexView::open(image, ref, identity_, index_binding_, read_);
    if (!node) {
        return std::unexpected(node.error());
    }
    if (auto checked = check_index_node(*node, edge); !checked) {
        return checked;
    }
    if (node->height() == 0) {
        if (node->size() > counts_.live_rows - counts_.primary_keys) {
            return corrupt("paged primary index has extra entries");
        }
        if (recovery_ && index_binding_.second_key_column) {
            for (std::size_t slot = 0; slot < node->size(); ++slot) {
                const auto key = paged::read_bigint_pair_key(node->key(slot));
                if (!key) {
                    return std::unexpected(key.error());
                }
                if (auto admitted = recovery_->add_pair_key(index_binding_, *node->row_id(slot), *key);
                    !admitted) {
                    return admitted;
                }
            }
        } else if (recovery_ && index_binding_.key_type == SqlType::bigint) {
            for (std::size_t slot = 0; slot < node->size(); ++slot) {
                // The node opener has checked exactly eight inline bytes for every BIGINT key.
                const auto bytes = node->key(slot).inline_bytes.first<sizeof(std::uint64_t)>();
                const auto key = std::bit_cast<std::int64_t>(core::read_le<std::uint64_t>(bytes));
                if (auto admitted = recovery_->add_bigint_key(*key_column_, *node->row_id(slot), key);
                    !admitted) {
                    return admitted;
                }
            }
        } else if (recovery_) {
            for (std::size_t slot = 0; slot < node->size(); ++slot) {
                const auto key =
                    paged::read_primary_index_key(node->key(slot), identity_, index_binding_, read_);
                if (!key) {
                    return std::unexpected(key.error());
                }
                if (auto admitted = recovery_->add_key(*key_column_, *node->row_id(slot), *key); !admitted) {
                    return admitted;
                }
            }
        }
        counts_.primary_keys += node->size();
        return {};
    }
    for (std::size_t index = 0; index < node->size(); ++index) {
        auto upper = edge.upper;
        if (index + 1 < node->size()) {
            upper = node->key(index + 1);
        }
        const TreeEdge<paged::PrimaryIndexKeyView> child_edge{static_cast<std::uint8_t>(node->height() - 1),
                                                              node->key(index), upper};
        if (auto walked = walk_index(*node->child(index), child_edge, depth + 1, pages); !walked) {
            return walked;
        }
    }
    return {};
}

class CatalogScan {
  public:
    /// Binds traversal to an anchor and routes page reads through snapshot checks.
    CatalogScan(const paged::Anchor& anchor, PagedCatalogReadLimits limits, PagedCatalogPageReader reader,
                const PagedCatalogVisitor& visitor,
                std::vector<PagedCatalogTableReference>* metadata = nullptr,
                CatalogRecovery* recovery = nullptr, const paged::File* native_file = nullptr,
                const paged::RootEpoch* native_epoch = nullptr,
                const FixedBigintVisitor* fixed_bigint_row = nullptr)
        : anchor_(anchor), limits_(limits), read_(std::move(reader)), visitor_(visitor), metadata_(metadata),
          recovery_(recovery), native_file_(native_file), native_epoch_(native_epoch),
          fixed_bigint_row_(fixed_bigint_row),
          checked_reader_([this](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
              return read_checked(ref, kind, bytes);
          }) {}

    [[nodiscard]] Result<void> run(const paged::RootSet& roots);

    /// Returns the accumulated catalog and page counts.
    [[nodiscard]] PagedCatalogSummary summary() const noexcept {
        return counts_;
    }

  private:
    [[nodiscard]] Result<void> walk_names(paged::PageRef ref, TreeEdge<paged::CatalogNameKey> edge,
                                          std::size_t depth);
    [[nodiscard]] Result<void> check_name_node(const paged::CatalogNameView& node,
                                               const TreeEdge<paged::CatalogNameKey>& edge) const;
    [[nodiscard]] Result<void> read_table(const paged::CatalogNameSlot& slot);
    [[nodiscard]] Result<void> admit_read(paged::PageRef ref, std::size_t extent);
    [[nodiscard]] Result<void> charge_reads(std::uint64_t count);
    [[nodiscard]] Result<void> read_checked(paged::PageRef ref, paged::PageKind kind,
                                            std::span<std::byte> bytes);

    const paged::Anchor anchor_;
    const PagedCatalogReadLimits limits_;
    const PagedCatalogPageReader read_;
    const PagedCatalogVisitor& visitor_;
    std::vector<PagedCatalogTableReference>* const metadata_;
    CatalogRecovery* const recovery_;
    const paged::File* const native_file_;
    const paged::RootEpoch* const native_epoch_;
    const FixedBigintVisitor* const fixed_bigint_row_;
    PagedCatalogPageReader checked_reader_;
    std::set<std::uint64_t> table_ids_;
    PagedCatalogSummary counts_;
    TreePages<paged::kMaxCatalogNameHeight> pages_;
};

/// Validates the catalog root and walks its retained name tree.
[[nodiscard]] Result<void> CatalogScan::run(const paged::RootSet& roots) {
    if (!read_ || !valid_catalog_snapshot(anchor_, roots)) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid paged catalog snapshot admission"});
    }
    const auto root = roots.catalog;
    if (root.is_null()) {
        return {};
    }
    auto& image = pages_.at(0);
    if (auto loaded = read_checked(root, paged::PageKind::catalog, image); !loaded) {
        return std::unexpected(std::move(loaded.error()));
    }
    const auto checkpoint = decode_catalog_identity_root(image, root, anchor_);
    if (!checkpoint) {
        return std::unexpected(checkpoint.error());
    }
    counts_.table_id_high_water = checkpoint->table_id_high_water;
    if (!checkpoint->names.is_null()) {
        return walk_names(checkpoint->names, {}, 0);
    }
    return {};
}

/// Check reference coordinates against the anchor, then charge one read before calling the reader.
Result<void> CatalogScan::admit_read(paged::PageRef ref, std::size_t extent) {
    if (!reachable_ref(anchor_, ref) || extent != paged::kPageBytes) {
        return corrupt("paged catalog page reference escapes the admitted anchor");
    }
    return charge_reads(1);
}

Result<void> CatalogScan::charge_reads(std::uint64_t count) {
    if (count > limits_.max_page_reads - counts_.page_reads) {
        return limit("paged catalog page read budget exhausted");
    }
    counts_.page_reads += count;
    return {};
}

Result<void> CatalogScan::read_checked(paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
    if (auto admitted = admit_read(ref, bytes.size()); !admitted) {
        return admitted;
    }
    return read_(ref, kind, bytes);
}

/// Checks name-node height, inherited fences and exact overflow-backed keys.
[[nodiscard]] Result<void> CatalogScan::check_name_node(const paged::CatalogNameView& node,
                                                        const TreeEdge<paged::CatalogNameKey>& edge) const {
    if (edge.height && node.height() != *edge.height) {
        return corrupt("paged catalog name height does not match");
    }
    if (edge.lower) {
        const auto order =
            paged::compare_catalog_names(anchor_, *node.key_at(0), *edge.lower, checked_reader_);
        if (!order) {
            return std::unexpected(order.error());
        }
        if (*order != 0) {
            return corrupt("paged catalog name lower fence does not match");
        }
    }
    if (edge.upper) {
        const auto order = paged::compare_catalog_names(anchor_, *node.key_at(node.size() - 1), *edge.upper,
                                                        checked_reader_);
        if (!order) {
            return std::unexpected(order.error());
        }
        if (*order >= 0) {
            return corrupt("paged catalog name crosses its upper fence");
        }
    }
    if (!node.has_overflow()) {
        return {};
    }

    // Consecutive overflow keys can have identical stored prefixes. Avoid reading
    // an entire schema or retaining resolved ancestor names while checking them.
    std::string previous_owned;
    std::string_view previous;
    for (std::size_t position = 0; position < node.size(); ++position) {
        const auto key = *node.key_at(position);
        if (key.overflow) {
            auto name = paged::read_catalog_name(anchor_, key, limits_.schema_bytes, checked_reader_);
            if (!name) {
                return std::unexpected(std::move(name.error()));
            }
            if (*name <= previous) {
                return corrupt("unordered paged catalog names");
            }
            previous_owned = std::move(*name);
            previous = previous_owned;
        } else {
            if (key.prefix <= previous) {
                return corrupt("unordered paged catalog names");
            }
            previous = key.prefix;
        }
    }
    return {};
}

/// Reads a name node into depth-local scratch and visits its checked slots in order.
[[nodiscard]] Result<void> CatalogScan::walk_names(paged::PageRef ref, TreeEdge<paged::CatalogNameKey> edge,
                                                   std::size_t depth) {
    auto& image = pages_.at(depth);
    if (auto loaded = read_checked(ref, paged::PageKind::catalog, image); !loaded) {
        return loaded;
    }
    const auto node = paged::CatalogNameView::open(image, ref, anchor_);
    if (!node) {
        return std::unexpected(node.error());
    }
    if (auto checked = check_name_node(*node, edge); !checked) {
        return checked;
    }
    if (node->height() == 0) {
        for (std::size_t index = 0; index < node->size(); ++index) {
            if (auto table = read_table(*node->entry(index)); !table) {
                return table;
            }
        }
        return {};
    }
    for (std::size_t index = 0; index < node->size(); ++index) {
        const auto child = *node->child(index);
        auto upper = edge.upper;
        if (const auto next = node->key_at(index + 1)) {
            upper = *next;
        }
        const TreeEdge<paged::CatalogNameKey> child_edge{static_cast<std::uint8_t>(node->height() - 1),
                                                         child.key, upper};
        if (auto walked = walk_names(child.page, child_edge, depth + 1); !walked) {
            return walked;
        }
    }
    return {};
}

/// Checks each table descriptor and schema before visiting its rows and updating counts.
[[nodiscard]] Result<void> CatalogScan::read_table(const paged::CatalogNameSlot& slot) {
    if (slot.table_id > counts_.table_id_high_water) {
        return corrupt("paged table ID exceeds its catalog counter");
    }
    if (table_ids_.size() == limits_.max_tables) {
        return limit("paged catalog table budget exhausted");
    }
    if (!table_ids_.insert(slot.table_id).second) {
        return corrupt("paged catalog repeats a table identity");
    }
    paged::PageImage descriptor_image;
    if (auto loaded = read_checked(slot.descriptor, paged::PageKind::catalog, descriptor_image); !loaded) {
        return loaded;
    }
    const auto table =
        paged::decode_table_descriptor(descriptor_image, slot.descriptor, anchor_.identity, slot.table_id);
    if (!table) {
        return std::unexpected(table.error());
    }
    if (std::ranges::any_of(table->children(), [this](const paged::TableChildRef& child) {
            return !child.ref.is_null() && !reachable_ref(anchor_, child.ref);
        })) {
        return corrupt("paged table descriptor child escapes the admitted anchor");
    }
    if (slot.key.overflow &&
        (slot.key.overflow->schema_ref != table->schema || slot.key.overflow->table_id != table->table_id ||
         slot.key.overflow->schema_version != table->schema_version)) {
        return corrupt("paged catalog overflow name does not bind its table schema");
    }
    auto schema =
        paged::read_schema(table->schema, anchor_.identity, {table->table_id, table->schema_version},
                           limits_.schema_bytes, checked_reader_);
    if (!schema) {
        return std::unexpected(schema.error());
    }
    if (schema->table_name.size() != slot.key.byte_length ||
        !schema->table_name.starts_with(slot.key.prefix)) {
        return corrupt("paged schema table name differs from the catalog key");
    }
    if (metadata_) {
        metadata_->push_back({std::move(schema->table_name), table->table_id, slot.descriptor,
                              slot.key.overflow, *table, !schema->primary_key_columns.empty()});
        ++counts_.tables;
        return {};
    }
    if (recovery_) {
        if (auto begun = recovery_->begin_table(*table, *schema); !begun) {
            return begun;
        }
    }
    if (visitor_.table) {
        if (auto visited = visitor_.table(*table, *schema); !visited) {
            return visited;
        }
    }
    const auto direct = [&](paged::PageRef ref, paged::PageImage& scratch) -> Result<paged::RowPageView> {
        if (auto admitted = admit_read(ref, scratch.size()); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        return native_epoch_
                   ? native_file_->read_snapshot_row_page(*native_epoch_, ref, table->table_id,
                                                          table->schema_version, scratch)
                   : native_file_->read_row_page(ref, table->table_id, table->schema_version, scratch);
    };
    const auto ordinary = [&](paged::PageRef ref, paged::PageImage& scratch) -> Result<paged::RowPageView> {
        if (auto loaded = read_checked(ref, paged::PageKind::row, scratch); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return paged::RowPageView::open(scratch, ref, anchor_.identity, table->table_id,
                                        table->schema_version);
    };
    const auto record_reader =
        native_file_ ? RecordPageReader{std::cref(direct)} : RecordPageReader{std::cref(ordinary)};
    const auto admit_cached = [this](paged::PageRef ref) { return admit_read(ref, paged::kPageBytes); };
    const auto charge = [this](std::uint64_t count) { return charge_reads(count); };
    const NativeCatalogCensus census{fixed_bigint_row_, std::cref(admit_cached), std::cref(charge),
                                     counts_.page_reads, limits_.max_page_reads};
    const auto summary = TableScan{anchor_,  *table,          *schema,
                                   limits_,  checked_reader_, record_reader,
                                   visitor_, recovery_,       native_file_ && !recovery_ ? &census : nullptr}
                             .run();
    if (!summary) {
        return std::unexpected(summary.error());
    }
    if (!add_count(counts_.tables, 1) || !add_count(counts_.live_rows, summary->live_rows) ||
        !add_count(counts_.tombstones, summary->tombstones) ||
        !add_count(counts_.primary_keys, summary->primary_keys)) {
        return limit("paged catalog count exceeds its representable range");
    }
    if (visitor_.finish_table) {
        return visitor_.finish_table(*table, *summary);
    }
    return {};
}

enum class NativeVisit { ordinary, consolidation };

/// Verifies one file snapshot and rechecks the anchor after traversal.
[[nodiscard]] Result<PagedCatalogSummary>
scan_file(const paged::File& file, PagedCatalogReadLimits limits, const PagedCatalogVisitor& visitor,
          std::vector<PagedCatalogTableReference>* metadata = nullptr, CatalogRecovery* recovery = nullptr,
          const FixedBigintVisitor* fixed_bigint_row = nullptr,
          NativeVisit visit = NativeVisit::ordinary) try {
    const auto anchor = file.anchor();
    if (!anchor) {
        return std::unexpected(anchor.error());
    }
    const auto roots = file.root_set();
    if (!roots) {
        return std::unexpected(roots.error());
    }
    auto reader = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> out) {
        return file.read_page(ref, kind, out);
    };
    const auto scan = std::make_unique<CatalogScan>(
        *anchor, limits, reader, visitor, metadata, recovery,
        recovery || fixed_bigint_row || visit == NativeVisit::consolidation ? &file : nullptr, nullptr,
        fixed_bigint_row);
    if (auto scanned = scan->run(*roots); !scanned) {
        return std::unexpected(std::move(scanned.error()));
    }
    const auto retained = file.anchor();
    if (!retained) {
        return std::unexpected(retained.error());
    }
    if (*retained != *anchor) {
        return std::unexpected(
            Error{ErrorCode::conflict, "paged catalog snapshot changed during verification"});
    }
    if (recovery) {
        recovery->catalog.generation = retained->generation;
    }
    return scan->summary();
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged catalog file reader");
}

/// Verify an explicitly retained logical root even after an unrelated commit advances the file.
[[nodiscard]] Result<PagedCatalogSummary>
scan_retained(const paged::File& file, const paged::RootEpoch& snapshot, PagedCatalogReadLimits limits,
              const PagedCatalogVisitor& visitor, std::vector<PagedCatalogTableReference>* metadata = nullptr,
              const FixedBigintVisitor* fixed_bigint_row = nullptr) try {
    if (!file.owns_epoch(snapshot)) {
        return paged::page_error(ErrorCode::invalid_argument, "invalid paged catalog snapshot authority");
    }
    auto reader = [&file, &snapshot](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> out) {
        return file.read_snapshot_page(snapshot, ref, kind, out);
    };
    const auto scan = std::make_unique<CatalogScan>(snapshot.anchor(), limits, reader, visitor, metadata,
                                                    nullptr, fixed_bigint_row ? &file : nullptr,
                                                    fixed_bigint_row ? &snapshot : nullptr, fixed_bigint_row);
    if (auto scanned = scan->run(snapshot.roots()); !scanned) {
        return std::unexpected(std::move(scanned.error()));
    }
    return scan->summary();
} catch (const std::bad_alloc&) {

    return limit("cannot allocate retained paged catalog reader");
}

} // namespace

bool PagedTextPrimaryGap::tighten(std::string_view key, int order) noexcept {
    assert(order != 0);
    auto& endpoint = order < 0 ? lower_ : upper_;
    if (endpoint && (order < 0 ? key <= endpoint->view() : key >= endpoint->view())) {
        return true;
    }
    if (key.size() > kMaxKeyBytes) {
        return false;
    }
    auto& stored = endpoint.emplace();
    stored.size = key.size();
    std::ranges::copy(key, stored.bytes.begin());
    return true;
}

bool PagedTextPrimaryGap::contains(std::string_view key) const noexcept {
    return (!lower_ || lower_->view() < key) && (!upper_ || key < upper_->view());
}

struct PagedTableBindingCache::Entry {
    struct RangeExtent {
        std::size_t rows{};
        std::uint64_t first_row_id{};
        std::int64_t first_key{};
        std::int64_t last_key{};
    };

    struct ObservedRange {
        RangeExtent extent;
        std::uint64_t page_reads;
        std::uint64_t visit_allowance;
        std::size_t row_budget;
        std::uint64_t lanes;
    };

    struct SmallDenseSource {
        static constexpr std::size_t kMaxRows = 128;
        static constexpr std::size_t kMaxColumns = 16;
        std::vector<std::int64_t> cells;
        std::vector<std::uint64_t> row_ids;
        std::uint64_t page_reads{};
        std::uint64_t visit_allowance{};
        std::size_t row_budget{};
        std::size_t resident_bytes{};
        bool last_is_segment{};
    };

    struct ObservedTextRange {
        static constexpr std::size_t kKeyBytes = 64;

        struct Key {
            std::array<char, kKeyBytes> bytes{};
            std::size_t size = 0;

            [[nodiscard]] std::string_view view() const noexcept {
                return {bytes.data(), size};
            }

            void assign(std::string_view text) noexcept {
                assert(text.size() < bytes.size());
                std::ranges::copy(text, bytes.begin());
                size = text.size();
            }
        };

        std::size_t rows = 0;
        std::uint64_t first_row_id = 0;
        Key first;
        Key last;
        std::uint64_t page_reads = 0;
        std::uint64_t visit_allowance = 0;
        std::size_t row_budget = 0;
    };

    struct Point {
        static constexpr std::size_t kMaxColumns = 32;
        std::int64_t key;
        std::uint64_t page_reads;
        PagedPrimaryLocation location;
        std::array<std::int64_t, kMaxColumns> values{};
        std::size_t width;
        std::optional<std::int64_t> second_key{};

        [[nodiscard]] bool matches(std::int64_t first,
                                   std::optional<std::int64_t> second = {}) const noexcept {
            return key == first && second_key == second;
        }

        [[nodiscard]] Row copy_row() const {
            Row row;
            row.values.reserve(width);
            for (const auto value : std::span{values}.first(width)) {
                row.values.emplace_back(value);
            }
            return row;
        }
    };

    /// A complete negative census certifies the open tuple gap and bounded coordinate boxes.
    struct PairGap {
        struct Bounds {
            std::int64_t min_first = std::numeric_limits<std::int64_t>::max();
            std::int64_t max_first = std::numeric_limits<std::int64_t>::min();
            std::int64_t min_second = std::numeric_limits<std::int64_t>::max();
            std::int64_t max_second = std::numeric_limits<std::int64_t>::min();

            [[nodiscard]] bool excludes(paged::BigintPairKey query) const noexcept {
                return query[0] < min_first || query[0] > max_first || query[1] < min_second ||
                       query[1] > max_second;
            }
        };

        static constexpr std::size_t kStripes = 8;

        /// A collision can only widen a box. The unsigned conversion covers both signed extremes.
        [[nodiscard]] static constexpr std::size_t stripe(std::int64_t first) noexcept {
            return static_cast<std::uint64_t>(first) % kStripes;
        }

        std::optional<paged::BigintPairKey> lower;
        std::optional<paged::BigintPairKey> upper;
        std::array<Bounds, kStripes> bounds{};
        std::uint64_t page_reads{};
        std::uint64_t visit_allowance{};
        std::size_t row_budget{};

        /// A group on one strict side can tighten only the endpoint nearest the query.
        void observe(std::int64_t first, std::int64_t least, std::int64_t greatest,
                     paged::BigintPairKey query) noexcept {
            assert(least <= greatest && (first != query[0] || greatest < query[1] || least > query[1]));
            auto& box = bounds[stripe(first)];
            box.min_first = std::min(box.min_first, first);
            box.max_first = std::max(box.max_first, first);
            box.min_second = std::min(box.min_second, least);
            box.max_second = std::max(box.max_second, greatest);
            const paged::BigintPairKey last{first, greatest};
            if (last < query) {
                if (!lower || last > *lower) {
                    lower = last;
                }
            } else {
                const paged::BigintPairKey initial{first, least};
                if (!upper || initial < *upper) {
                    upper = initial;
                }
            }
        }

        /// Return the number of absent pairs before the first matching record in this projection.
        template <typename Reader>
            requires std::is_invocable_r_v<std::int64_t, const Reader&, std::size_t, std::size_t>
        [[nodiscard]] std::size_t prefix(const Reader& read, std::size_t count, paged::BigintPairKey query,
                                         bool retain) noexcept {
            std::size_t offset = 0;
            if (!retain) {
                // Carrier validation already covered all cells. Equality needs the second word only on a tie.
                while (offset < count && (read(offset, 0) != query[0] || read(offset, 1) != query[1])) {
                    ++offset;
                }
                return offset;
            }
            if (count == 0) {
                return 0;
            }
            auto leading = read(0, 0);
            while (offset < count) {
                const auto first = leading;
                if (first == query[0]) {
                    // A matching lead can straddle the probe. Fold its two strict sides independently
                    // while retaining encounter order for any omitted key.
                    auto below = std::numeric_limits<std::int64_t>::min();
                    auto above = std::numeric_limits<std::int64_t>::max();
                    auto minimum = above;
                    auto maximum = below;
                    while (offset < count && leading == first) {
                        const auto second = read(offset, 1);
                        if (second == query[1]) {
                            return offset;
                        }
                        if (second < query[1]) {
                            minimum = std::min(minimum, second);
                            below = std::max(below, second);
                        } else {
                            maximum = std::max(maximum, second);
                            above = std::min(above, second);
                        }
                        ++offset;
                        if (offset < count) {
                            leading = read(offset, 0);
                        }
                    }
                    if (minimum < query[1]) {
                        observe(first, minimum, below, query);
                    }
                    if (maximum > query[1]) {
                        observe(first, above, maximum, query);
                    }
                    continue;
                }
                auto least = read(offset, 1);
                auto greatest = least;
                ++offset;
                // Retain the checked next lead when it terminates this group. Its trailing key is still due.
                const auto difference = [&](std::size_t lane) {
                    return static_cast<std::uint64_t>(read(lane, 0)) ^ static_cast<std::uint64_t>(first);
                };
                while (offset < count) {
                    leading = read(offset, 0);
                    if (leading != first) {
                        break;
                    }
                    if (count - offset >= 4 &&
                        (difference(offset + 1) | difference(offset + 2) | difference(offset + 3)) == 0) {
                        // Only a completely checked equal-leading group can suppress tuple comparisons.
                        const auto a = read(offset, 1);
                        const auto b = read(offset + 1, 1);
                        const auto c = read(offset + 2, 1);
                        const auto d = read(offset + 3, 1);
                        least = std::min(least, std::min(std::min(a, b), std::min(c, d)));
                        greatest = std::max(greatest, std::max(std::max(a, b), std::max(c, d)));
                        offset += 4;
                    } else {
                        const auto second = read(offset, 1);
                        least = std::min(least, second);
                        greatest = std::max(greatest, second);
                        ++offset;
                    }
                }
                observe(first, least, greatest, query);
            }
            return offset;
        }

        [[nodiscard]] bool admits(paged::BigintPairKey query, const PagedTableReadLimits& limits,
                                  std::size_t budget) const noexcept {
            if (page_reads > limits.max_page_reads || visit_allowance != limits.max_row_visits ||
                row_budget != budget) {
                return false;
            }
            return bounds[stripe(query[0])].excludes(query) ||
                   ((!lower || *lower < query) && (!upper || query < *upper));
        }
    };

    std::weak_ptr<const paged::RootEpoch> epoch;
    std::uint64_t generation{};
    paged::TableDescriptor table;
    paged::SchemaDefinition schema;
    TableColumns columns;
    std::uint64_t page_reads{};
    std::size_t schema_budget{};
    std::size_t schema_extent{};
    std::optional<std::size_t> primary_column;
    std::optional<paged::InlineTextRowShape> inline_text;
    bool projected_bigints{};
    // Cursor lookup and mutation of this entry are confined to its lane or exclusive file authority.
    mutable std::array<std::optional<Point>, 2> points{};
    mutable std::size_t next_point{};
    mutable std::array<std::optional<PairGap>, 4> pair_gaps{};
    mutable std::size_t next_pair_gap{};
    mutable std::optional<ObservedRange> observed_range;
    mutable std::optional<ObservedTextRange> observed_text_range;
    mutable std::optional<SmallDenseSource> small_dense_source;

    /// Two occupied slots necessarily represent distinct completed point hits.
    [[nodiscard]] bool has_distinct_points() const noexcept {
        return points[0] && points[1];
    }

    /// A known key with a tighter allowance still follows its original physical read.
    [[nodiscard]] bool admits_point_memo(std::int64_t key,
                                         std::optional<std::int64_t> second = {}) const noexcept {
        return (points[0] || points[1]) && std::ranges::none_of(points, [&](const auto& point) {
                   return point && point->matches(key, second);
               });
    }

    void touch_point(std::size_t slot) const noexcept {
        assert(slot < points.size());
        next_point = (slot + 1) % points.size();
    }

    /// Replace the less recently reached slot, preserving a previously checked key's identity.
    void retain_point(Point value) const noexcept {
        static_assert(std::is_nothrow_move_constructible_v<Point>);
        const auto existing = std::ranges::find_if(
            points, [&](const auto& point) { return point && point->matches(value.key, value.second_key); });
        const auto slot =
            existing == points.end() ? next_point : static_cast<std::size_t>(existing - points.begin());
        points[slot].emplace(std::move(value));
        touch_point(slot);
    }
};

/// Only completed directory proofs cross lanes. No entry, scratch or snapshot owner is retained.
struct PagedTableBindingCache::PairCensus {
    struct Witness {
        std::weak_ptr<const paged::RootEpoch> epoch;
        std::uint64_t generation;
        paged::TableDescriptor table;
        std::size_t schema_budget;
        Entry::PairGap gap;
    };

    [[nodiscard]] std::optional<std::uint64_t> debit(const std::shared_ptr<const paged::RootEpoch>& epoch,
                                                     const Entry& binding, paged::BigintPairKey key,
                                                     const PagedTableReadLimits& limits,
                                                     std::size_t budget) const {
        const std::unique_lock lock(mutex, std::try_to_lock);
        if (!lock) {
            return std::nullopt;
        }
        for (const auto& proof : proofs) {
            if (proof && proof->generation == binding.generation &&
                proof->schema_budget == binding.schema_budget && proof->table == binding.table &&
                !proof->epoch.owner_before(epoch) && !epoch.owner_before(proof->epoch) &&
                proof->epoch.lock().get() == epoch.get() && proof->gap.admits(key, limits, budget)) {
                return proof->gap.page_reads;
            }
        }
        return std::nullopt;
    }

    void publish(const Entry& binding, const Entry::PairGap& gap) {
        const std::unique_lock lock(mutex, std::try_to_lock);
        if (lock) {
            proofs[next] =
                Witness{binding.epoch, binding.generation, binding.table, binding.schema_budget, gap};
            next = (next + 1) % proofs.size();
        }
    }

    using CheckedRelation = CurrentAudit::CheckedRelation;
    using Relations = std::vector<CheckedRelation>;

    [[nodiscard]] static std::uint64_t identity(const CheckedRelation& proof) noexcept {
        return proof.descriptor.table_id;
    }

    /// Exclusive verification only. Private edits still require accounting and predecessor checks.
    void publish_audit(const std::shared_ptr<const paged::RootEpoch>& owner, Relations&& checked) noexcept {
        audit_epoch = owner;
        relations = std::move(checked);
    }

    [[nodiscard]] std::size_t audited_rows(const std::shared_ptr<const paged::RootEpoch>& owner,
                                           const paged::TableDescriptor& expected,
                                           std::size_t width) const noexcept {
        if (audit_epoch.owner_before(owner) || owner.owner_before(audit_epoch) ||
            audit_epoch.lock().get() != owner.get()) {
            return 0;
        }
        const auto proof = std::ranges::lower_bound(relations, expected.table_id, {}, identity);
        if (proof == relations.end() || proof->descriptor != expected || proof->width != width) {
            return 0;
        }
        return proof->rows;
    }

    std::weak_ptr<const paged::RootEpoch> audit_epoch;
    Relations relations{};
    mutable std::mutex mutex;
    std::array<std::optional<Witness>, 4> proofs{};
    std::size_t next{};
};

void PagedTableBindingCache::link_pair_census(PagedTableBindingCache& first_cache) noexcept {
    if (!first_cache.pair_census_) {
        try {
            first_cache.pair_census_ = std::make_shared<PairCensus>();
        } catch (const std::bad_alloc&) {
            // A private binding still retains its own completed intervals.
            return;
        }
    }
    pair_census_ = first_cache.pair_census_;
}

void PagedTableBindingCache::transfer_reclaimed_census(
    const std::shared_ptr<const paged::RootEpoch>& before,
    const std::shared_ptr<const paged::RootEpoch>& after) noexcept {
    if (!pair_census_ || !before || !after || before->anchor().identity != after->anchor().identity ||
        after->anchor().generation <= before->anchor().generation ||
        after->anchor().generation - before->anchor().generation != 1 ||
        after->roots().previous_root != before->anchor().root ||
        after->roots().catalog != before->roots().catalog) {
        return;
    }
    if (!pair_census_->audit_epoch.owner_before(before) && !before.owner_before(pair_census_->audit_epoch) &&
        pair_census_->audit_epoch.lock().get() == before.get()) {
        pair_census_->audit_epoch = after;
    }
    retain_unmodified_gaps(before, after, 0);
}

void PagedTableBindingCache::retain_unmodified_gaps(const std::shared_ptr<const paged::RootEpoch>& before,
                                                    const std::shared_ptr<const paged::RootEpoch>& after,
                                                    std::uint64_t modified_table) noexcept {
    if (!pair_census_ || !before || !after || before->anchor().identity != after->anchor().identity ||
        after->anchor().generation <= before->anchor().generation ||
        after->anchor().generation - before->anchor().generation != 1 ||
        after->roots().previous_root != before->anchor().root) {
        return;
    }
    // Exclusive file authority has drained all readers. No cache mutex can fail after commit.
    for (auto& proof : pair_census_->proofs) {
        if (proof && proof->table.table_id != modified_table &&
            proof->generation == before->anchor().generation && !proof->epoch.owner_before(before) &&
            !before.owner_before(proof->epoch) && proof->epoch.lock().get() == before.get()) {
            proof->generation = after->anchor().generation;
            proof->epoch = after;
        }
    }
}

/// A lane's optional envelope-checked point pages. The ordinary consumers still validate their bodies.
struct PagedTableBindingCache::PointPages {
    struct Frame {
        paged::PageRef ref{};
        paged::PageKind kind{};
        std::unique_ptr<paged::PageImage> image;
        bool provisional{};
    };

    struct IndexFrame {
        paged::PageRef ref{};
        std::unique_ptr<paged::PageImage> image;
        std::optional<paged::PrimaryIndexView> node;
        bool provisional{};
    };

    void begin(const std::shared_ptr<const Entry>& binding,
               const std::shared_ptr<const paged::RootEpoch>& owner) noexcept {
        const auto width = binding->schema.columns.size();
        if (binding_owner.lock().get() == binding.get() && !binding_owner.owner_before(binding) &&
            !binding.owner_before(binding_owner) && epoch.lock().get() == owner.get() &&
            !epoch.owner_before(owner) && !owner.owner_before(epoch) && table == binding->table &&
            columns == width) {
            return;
        }
        binding_owner = binding;
        epoch = owner;
        table = binding->table;
        columns = width;
        for (auto& frame : frames) {
            frame.ref = {};
            frame.provisional = false;
        }
        for (auto& frame : index_frames) {
            frame.ref = {};
            frame.node.reset();
            frame.provisional = false;
        }
    }

    /// Borrow an exact checked inline index view from stable lane-owned storage.
    [[nodiscard]] Result<paged::PrimaryIndexView>
    read_index(const paged::File& file, const paged::RootEpoch& owner, paged::PageRef ref,
               paged::PrimaryIndexBinding binding, paged::PageImage& scratch,
               const paged::PrimaryIndexPageReader& reader) {
        const auto all = std::span{index_frames};
        const auto slots = ref == table.primary_index ? all.first(1) : all.subspan(1);
        const auto matching = std::ranges::find_if(
            slots, [&](const IndexFrame& frame) { return frame.ref == ref && frame.node; });
        if (matching != slots.end()) {
            const auto checked = *matching->node;
            std::rotate(slots.begin(), matching, matching + 1);
            return checked;
        }
        auto& frame = slots.back();
        try {
            if (!frame.image) {
                frame.image = std::make_unique_for_overwrite<paged::PageImage>();
            }
        } catch (const std::bad_alloc&) {
            return file.read_snapshot_primary_index(owner, ref, binding, scratch, reader);
        }
        frame.ref = {};
        frame.node.reset();
        frame.provisional = false;
        auto checked = file.read_snapshot_primary_index(owner, ref, binding, *frame.image, reader);
        if (checked && !checked->has_external_keys()) {
            frame.ref = ref;
            frame.node.emplace(*checked);
            frame.provisional = true;
            std::rotate(slots.begin(), slots.end() - 1, slots.end());
        }
        return checked;
    }

    /// Complete a bounded inline-node observation only after the encompassing read settles.
    class IndexObservation {
      public:
        IndexObservation(PointPages* memo, const std::shared_ptr<const Entry>& binding,
                         const std::shared_ptr<const paged::RootEpoch>& owner) noexcept
            : memo_(memo) {
            if (memo_) {
                memo_->begin(binding, owner);
            }
        }

        IndexObservation(const IndexObservation&) = delete;
        IndexObservation& operator=(const IndexObservation&) = delete;

        ~IndexObservation() {
            if (memo_) {
                for (auto& frame : memo_->index_frames) {
                    if (frame.provisional) {
                        if (!accepted_) {
                            frame.ref = {};
                            frame.node.reset();
                        }
                        frame.provisional = false;
                    }
                }
            }
        }

        void accept() noexcept {
            accepted_ = true;
        }

      private:
        PointPages* memo_;
        bool accepted_ = false;
    };

    [[nodiscard]] Result<void> read(const paged::File& file, const paged::RootEpoch& owner,
                                    paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        assert(bytes.size() == paged::kPageBytes);
        const auto slots = partition(ref, kind);
        if (slots.empty()) {
            return file.read_snapshot_page(owner, ref, kind, bytes);
        }
        const auto matching = std::ranges::find_if(
            slots, [&](const Frame& frame) { return frame.ref == ref && frame.kind == kind && frame.image; });
        if (matching != slots.end()) {
            std::ranges::copy(*matching->image, bytes.begin());
            std::rotate(slots.begin(), matching, matching + 1);
            return {};
        }
        if (auto loaded = file.read_snapshot_page(owner, ref, kind, bytes); !loaded) {
            return loaded;
        }
        try {
            auto& frame = slots.back();
            if (!frame.image) {
                frame.image = std::make_unique_for_overwrite<paged::PageImage>();
            }
            std::ranges::copy(bytes, frame.image->begin());
            frame.ref = ref;
            frame.kind = kind;
            frame.provisional = true;
            std::rotate(slots.begin(), slots.end() - 1, slots.end());
        } catch (const std::bad_alloc&) {
            // Optional retention cannot change a successful checked page transfer.
        }
        return {};
    }

    /// Only a complete checked indexed hit admits newly retained envelopes for another operation.
    void complete(bool accepted) noexcept {
        for (auto& frame : frames) {
            if (frame.provisional) {
                if (!accepted) {
                    frame.ref = {};
                }
                frame.provisional = false;
            }
        }
    }

  private:
    /// Keep independent root slots and short recent segment-directory and data partitions.
    [[nodiscard]] std::span<Frame> partition(paged::PageRef ref, paged::PageKind kind) noexcept {
        const auto slots = std::span{frames};
        switch (kind) {
        case paged::PageKind::row_directory:
            if (ref == table.row_directory) {
                return slots.first<1>();
            }
            break;
        case paged::PageKind::segment_manifest:
            if (ref == table.segment_manifest) {
                return slots.subspan<1, 1>();
            }
            break;
        case paged::PageKind::column_directory:
            return slots.subspan<2, 2>();
        case paged::PageKind::column_block:
            if (columns <= 3) {
                return slots.subspan<4, 3>();
            }
            break;
        default:
            break;
        }
        return {};
    }

    std::weak_ptr<const Entry> binding_owner;
    std::weak_ptr<const paged::RootEpoch> epoch;
    paged::TableDescriptor table{};
    std::size_t columns{};
    std::array<Frame, 7> frames{};
    std::array<IndexFrame, 4> index_frames{};
};

struct PagedTableCursor::Impl {
    enum class State { active, ended, rejected };
    using RangeExtent = PagedTableBindingCache::Entry::RangeExtent;
    static constexpr std::size_t kMaxRangeColumns = PagedTableCursor::kMaxDenseRangeColumns;
    static constexpr std::size_t kMaxRangeRows = 128;
    static_assert(kMaxRangeColumns <= std::numeric_limits<std::uint64_t>::digits);

    struct RangeLanes {
        std::array<std::size_t, kMaxRangeColumns> ordinals{};
        std::size_t width = 0;
        std::size_t key = 0;
        std::uint64_t mask = 0;

        [[nodiscard]] std::span<const std::size_t> values() const& noexcept {
            return std::span{ordinals}.first(width);
        }

        std::span<const std::size_t> values() const&& = delete;
    };

    struct RangeObservation {
        RangeExtent extent;
        std::uint64_t lanes;
        std::size_t key_slot;
    };

    struct LocatedRecord {
        std::optional<paged::RowRecordImage> image;
        paged::PageRef page;
        paged::RowDirectoryEntry entry;
    };

    Impl(std::shared_ptr<const paged::RootEpoch> retained, PagedCatalogPageReader reader,
         PagedTableReadLimits admitted, const paged::File* native)
        : epoch(std::move(retained)), read(std::move(reader)), file(native), limits(admitted),
          initial_page_reads(admitted.max_page_reads),
          page_admission([this](paged::PageRef ref, std::size_t extent) { return admit_read(ref, extent); }),
          checked_reader([this](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
              return read_checked(ref, kind, bytes);
          }),
          record_reader([this](paged::PageRef ref, paged::PageImage& image) -> Result<paged::RowPageView> {
              if (file) {
                  if (auto admitted = admit_read(ref, image.size()); !admitted) {
                      return std::unexpected(std::move(admitted.error()));
                  }
                  return file->read_snapshot_row_page(*epoch, ref, table.table_id, table.schema_version,
                                                      image);
              }
              if (auto loaded = read_checked(ref, paged::PageKind::row, image); !loaded) {
                  return std::unexpected(std::move(loaded.error()));
              }
              return paged::RowPageView::open(image, ref, epoch->anchor().identity, table.table_id,
                                              table.schema_version);
          }),
          overflow_reader([this](paged::PageRef ref, paged::OverflowOwner owner, std::span<std::byte> bytes) {
              return read_native_overflow(ref, owner, bytes);
          }),
          contiguous_reader([this](paged::PageRef first, paged::OverflowOwner owner,
                                   std::span<std::byte> bytes) -> Result<void> {
              assert(file);
              const auto run = paged::OverflowIndexView::contiguous(first, epoch->anchor().identity, owner);
              if (!run) {
                  return std::unexpected(run.error());
              }
              return file->read_snapshot_overflow_into(*epoch, *run, bytes, limits.max_page_reads,
                                                       page_admission);
          }) {}

    [[nodiscard]] bool content_page(paged::PageRef ref) const noexcept {
        const auto& roots = epoch->roots();
        return paged::valid_content_ref(epoch->anchor(), ref) &&
               !std::ranges::binary_search(std::span(roots.credits).first(roots.credit_count), ref.id);
    }

    [[nodiscard]] Result<void> admit_read(paged::PageRef ref, std::size_t extent) {
        if (!content_page(ref) || extent != paged::kPageBytes) {
            return corrupt("paged catalog page reference escapes the admitted anchor");
        }
        if (limits.max_page_reads == 0) {
            return limit("paged catalog page read budget exhausted");
        }
        --limits.max_page_reads;
        return {};
    }

    [[nodiscard]] Result<void> read_checked(paged::PageRef ref, paged::PageKind kind,
                                            std::span<std::byte> bytes) {
        if (auto admitted = admit_read(ref, bytes.size()); !admitted) {
            return admitted;
        }
        return file ? file->read_snapshot_page(*epoch, ref, kind, bytes) : read(ref, kind, bytes);
    }

    [[nodiscard]] Result<void> memo_point_read(paged::PageRef ref, paged::PageKind kind,
                                               std::span<std::byte> bytes) {
        if (auto admitted = admit_read(ref, bytes.size()); !admitted) {
            return admitted;
        }
        assert(file && point_pages);
        return point_pages->read(*file, *epoch, ref, kind, bytes);
    }

    /// Debit each reached page before its typed file read into private scratch.
    [[nodiscard]] Result<void> read_native_overflow(paged::PageRef ref, paged::OverflowOwner owner,
                                                    std::span<std::byte> bytes) {
        assert(file);
        paged::PageImage index_image;
        if (auto admitted = admit_read(ref, index_image.size()); !admitted) {
            return admitted;
        }
        auto index = file->read_snapshot_overflow_index(*epoch, ref, owner, index_image);
        if (!index) {
            return std::unexpected(std::move(index.error()));
        }
        return file->read_snapshot_overflow_into(*epoch, *index, bytes, limits.max_page_reads,
                                                 page_admission);
    }

    [[nodiscard]] std::size_t schema_budget() const noexcept {
        return std::min(limits.schema_bytes, kMaxCatalogBytes);
    }

    [[nodiscard]] const paged::SchemaDefinition& schema() const noexcept {
        return *schema_view;
    }

    /// Qualify the exact table definition without consulting its data pages.
    [[nodiscard]] Result<void> bind(std::string_view name) {
        const auto& anchor = epoch->anchor();
        const auto& roots = epoch->roots();
        const auto initial_reads = limits.max_page_reads;
        const auto unknown = [name] {
            return std::unexpected(Error{ErrorCode::invalid_argument, "unknown table: " + std::string(name)});
        };
        if (roots.catalog.is_null()) {
            return unknown();
        }
        paged::PageImage scratch;
        if (auto loaded = read_checked(roots.catalog, paged::PageKind::catalog, scratch); !loaded) {
            return loaded;
        }
        auto identity = decode_catalog_identity_root(scratch, roots.catalog, anchor);
        if (!identity) {
            return std::unexpected(std::move(identity.error()));
        }
        auto descriptor = paged::lookup_catalog_table(anchor, identity->names, name, checked_reader);
        if (!descriptor) {
            return std::unexpected(std::move(descriptor.error()));
        }
        if (!*descriptor) {
            return unknown();
        }
        table = **descriptor;
        if (table.table_id > identity->table_id_high_water) {
            return corrupt("paged table ID exceeds its catalog counter");
        }
        if (std::ranges::any_of(table.children(), [this](const paged::TableChildRef& child) {
                return !child.ref.is_null() && !content_page(child.ref);
            })) {
            return corrupt("paged table descriptor child escapes the admitted anchor");
        }
        auto definition =
            paged::read_schema(table.schema, anchor.identity, {table.table_id, table.schema_version},
                               schema_budget(), checked_reader);
        if (!definition) {
            return std::unexpected(std::move(definition.error()));
        }
        if (definition->table_name != name) {
            return corrupt("paged schema table name differs from the catalog key");
        }
        owned_schema = std::move(*definition);
        const auto& columns = owned_schema.columns;
        if (table.consolidated_rows > kMaxRows || table.consolidated_rows > kMaxCells / columns.size()) {
            return limit("paged consolidated prefix exceeds its row or cell budget");
        }
        const auto primary = std::ranges::find(columns, true, &Column::primary_key);
        if (primary != columns.end()) {
            primary_column = static_cast<std::size_t>(primary - columns.begin());
        } else if (!table.primary_index.is_null() &&
                   !paged::bigint_pair_index_binding(table.table_id, table.schema_version, columns,
                                                     owned_schema.primary_key_columns)) {
            return corrupt("paged table has a primary index without a key column");
        }
        // The entire decoded schema stream already fits the catalog byte ceiling.
        schema_extent = owned_schema.table_name.size();
        for (const auto& column : columns) {
            schema_extent += column.name.size();
        }
        projected_bigints = std::ranges::all_of(columns, ColumnSegment::stores_dense_bigints);
        if (!projected_bigints && table.segment_manifest.is_null()) {
            inline_text = paged::InlineTextRowShape::bind(columns);
        }
        binding_page_reads = initial_reads - limits.max_page_reads;
        return rewind();
    }

    [[nodiscard]] Result<void>
    reuse_binding(const std::shared_ptr<const PagedTableBindingCache::Entry>& entry) {
        // The recorded nonzero charge has already fit. The first page would check file health.
        if (auto healthy = file->anchor(); !healthy) {
            return std::unexpected(std::move(healthy.error()));
        }
        table = entry->table;
        binding_page_reads = entry->page_reads;
        limits.max_page_reads -= binding_page_reads;
        schema_extent = entry->schema_extent;
        primary_column = entry->primary_column;
        inline_text = entry->inline_text;
        projected_bigints = entry->projected_bigints;
        retained_binding = entry;
        schema_view = &entry->schema;
        return rewind();
    }

    void remember_binding(PagedTableBindingCache& cache) try {
        constexpr std::size_t kMaxColumnsInBinding = 128;
        constexpr std::size_t kMaxNameBytesInBinding = 16 * 1024;
        if (owned_schema.columns.size() > kMaxColumnsInBinding || schema_extent > kMaxNameBytesInBinding ||
            !file->owns_epoch_owner(epoch)) {
            return;
        }
        auto entry = std::make_shared<PagedTableBindingCache::Entry>();
        entry->columns = owned_schema.columns;
        static_assert(std::is_nothrow_move_assignable_v<paged::SchemaDefinition>);
        entry->schema = std::move(owned_schema);
        entry->epoch = epoch;
        entry->generation = epoch->anchor().generation;
        entry->table = table;
        entry->page_reads = binding_page_reads;
        entry->schema_budget = schema_budget();
        entry->schema_extent = schema_extent;
        entry->primary_column = primary_column;
        entry->inline_text = inline_text;
        entry->projected_bigints = projected_bigints;
        schema_view = &entry->schema;
        retained_binding = entry;
        cache.entries_[cache.next_] = std::move(entry);
        cache.next_ = (cache.next_ + 1) % cache.entries_.size();
    } catch (const std::bad_alloc&) {

        // Optional retention allocates before moving the ordinary cursor's schema.
    }

    [[nodiscard]] Result<void> rewind() {
        text_order_observation.reset();
        range_observation.reset();
        small_dense_capture.reset();
        if (projected_range) {
            // A new projection may be prepared on the rewound cursor.
            segment.reset();
            projected_range.reset();
        }
        const paged::RowCursorLimits directory_limits{.max_row_visits = limits.max_row_visits};
        auto cursor = file ? paged::RowDirectoryCursor::open_native(epoch, table, *file, page_admission,
                                                                    directory_limits)
                           : paged::RowDirectoryCursor::open(epoch, table, checked_reader, directory_limits);
        if (!cursor) {
            return std::unexpected(std::move(cursor.error()));
        }
        directory.emplace(std::move(*cursor));
        rows = 0;
        cells = 0;
        projected_scan_rows = 0;
        projected_scan_completed = false;
        last_row_id = 0;
        resident_bytes = schema_extent;
        state = State::active;
        return {};
    }

    /// Validate the table placement before exposing each live locator.
    [[nodiscard]] Result<void> admit_locator(const paged::RowDirectoryEntry& entry) {
        if (const auto* position = std::get_if<paged::SegmentRowLocation>(&entry.location)) {
            if (table.segment_manifest.is_null() || position->ordinal != rows ||
                position->ordinal >= table.consolidated_rows ||
                entry.version > table.segment_manifest.birth) {
                return corrupt("paged column locator differs from its consolidated prefix");
            }
            if (auto bound = bind_segment(); !bound) {
                return bound;
            }
            if (position->segment != segment->segment_id()) {
                return corrupt("paged column locator differs from its manifest");
            }
        } else if (!table.segment_manifest.is_null() && rows < table.consolidated_rows &&
                   entry.version <= table.segment_manifest.birth) {
            return corrupt("paged record locator interrupts its consolidated prefix");
        }
        return {};
    }

    [[nodiscard]] Result<void> complete_locators() const {
        if ((primary_column && table.primary_index.is_null() != (rows == 0)) ||
            (!primary_column && !table.primary_index.is_null() && rows == 0)) {
            return corrupt("paged table key index presence does not match its live rows");
        }
        if (rows < table.consolidated_rows) {
            return corrupt("paged consolidated prefix exceeds its live rows");
        }
        return {};
    }

    /// Get the next live locator and apply the table witnesses on reaching the end.
    [[nodiscard]] Result<std::optional<paged::RowDirectoryEntry>> next_locator() {
        auto entry = directory->next();
        if (!entry) {
            return entry;
        }
        if (auto admitted = *entry ? admit_locator(**entry) : complete_locators(); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        return entry;
    }

    [[nodiscard]] Result<void> admit_shape() const {
        if (rows == kMaxRows || schema().columns.size() > kMaxCells - cells) {
            return limit("paged catalog exceeds its row or cell budget");
        }
        return {};
    }

    /// Open record scratch only on the first reached row-backed locator.
    [[nodiscard]] TableRecordReader& record_source() {
        if (!records) {
            records = std::make_unique<TableRecordReader>(epoch->anchor().identity, checked_reader,
                                                          record_reader, file ? &overflow_reader : nullptr,
                                                          file ? &contiguous_reader : nullptr);
        }
        return *records;
    }

    [[nodiscard]] Result<paged::RowRecordImage> read_record(const paged::RowDirectoryEntry& entry,
                                                            const paged::RowRecordLocation& location) {
        return record_source().record(entry, location);
    }

    /// Borrow the checked record until the next cursor step.
    [[nodiscard]] Result<std::optional<LocatedRecord>> next_record() {
        auto entry = next_locator();
        if (!entry) {
            return std::unexpected(std::move(entry.error()));
        }
        if (!*entry) {
            return std::nullopt;
        }
        const auto* location = std::get_if<paged::RowRecordLocation>(&(**entry).location);
        if (!location) {
            return LocatedRecord{std::nullopt, {}, **entry};
        }
        auto image = read_record(**entry, *location);
        if (!image) {
            return std::unexpected(std::move(image.error()));
        }
        return LocatedRecord{*image, location->page, **entry};
    }

    [[nodiscard]] std::size_t row_budget() const noexcept {
        return std::min(limits.row_bytes, kMaxCatalogBytes + paged::kMaxRowValueStreamBytes);
    }

    [[nodiscard]] Result<void> bind_segment() {
        if (!segment) {
            auto opened =
                paged::ColumnSegmentReader::open(epoch->anchor(), table, schema().columns, checked_reader);
            if (!opened) {
                return std::unexpected(std::move(opened.error()));
            }
            segment.emplace(std::move(*opened));
        }
        return {};
    }

    void remember_location(const LocatedRecord& record) noexcept {
        last_row_id = record.entry.row_id;
        last_row_is_segment = !record.image;
    }

    /// Observe only a complete checked short-key sequence under the current binding.
    void begin_text_order_observation(std::size_t column) noexcept {
        if (!fresh() || rewound || projection || !file || !retained_binding ||
            retained_binding->observed_text_range || !file->owns_epoch_owner(epoch) ||
            primary_column != column || !schema().primary_key_columns.empty() ||
            schema().columns[column].type != SqlType::text || schema().columns[column].nullable ||
            !table.segment_manifest.is_null()) {
            return;
        }
        text_order_observation.emplace();
        // Until completion this holds the starting physical allowance.
        text_order_observation->page_reads = limits.max_page_reads;
        text_order_observation->visit_allowance = limits.max_row_visits;
        text_order_observation->row_budget = row_budget();
    }

    void observe_text_key(std::uint64_t row_id, std::string_view key) noexcept {
        if (!text_order_observation) {
            return;
        }
        assert(rows != 0 && row_id != 0);
        auto& proof = *text_order_observation;
        if (key.size() >= PagedTableBindingCache::Entry::ObservedTextRange::kKeyBytes ||
            proof.rows != rows - 1 ||
            (proof.rows != 0 && (row_id <= proof.first_row_id || row_id - proof.first_row_id != proof.rows ||
                                 key <= proof.last.view()))) {
            text_order_observation.reset();
            return;
        }
        if (proof.rows == 0) {
            proof.first_row_id = row_id;
            proof.first.assign(key);
        }
        proof.last.assign(key);
        ++proof.rows;
    }

    void finish_text_order_observation() noexcept {
        if (text_order_observation && text_order_observation->rows != 0 &&
            text_order_observation->rows == rows && retained_binding && file &&
            file->owns_epoch_owner(epoch)) {
            auto& proof = *text_order_observation;
            assert(limits.max_page_reads <= proof.page_reads);
            proof.page_reads -= limits.max_page_reads;
            retained_binding->observed_text_range = proof;
        }
        text_order_observation.reset();
    }

    /// Decode and admit one borrowed record before handing out its values.
    [[nodiscard]] Result<Row> decode_record(const LocatedRecord& record) {
        auto row = record.image ? records->decode(*record.image, record.page, table.table_id,
                                                  schema().columns, row_budget())
                                : read_segment_row(*segment, record.entry, row_budget());
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        if (auto admitted = admit_shape(); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        auto extent = measure_catalog_append(std::span<const Row>{&*row, 1}, resident_bytes);
        if (!extent) {
            return std::unexpected(std::move(extent.error()));
        }
        resident_bytes = *extent;
        cells += schema().columns.size();
        remember_location(record);
        ++rows;
        if (text_order_observation) {
            const auto* key = std::get_if<std::string>(&row->values[*primary_column]);
            if (key) {
                observe_text_key(record.entry.row_id, *key);
            } else {
                text_order_observation.reset();
            }
        }
        return std::move(*row);
    }

    [[nodiscard]] Result<bool> advance_into(Row& result, paged::RowDirectoryEntry* entry, bool materialize) {
        auto record = next_record();
        if (!record) {
            return std::unexpected(std::move(record.error()));
        }
        if (!*record) {
            return false;
        }
        const auto& located = **record;
        if (entry) {
            *entry = located.entry;
        }
        if (!located.image) {
            // The complete checked segment row establishes its canonical tagged extent during projection.
            auto bytes = materialize ? segment->row_into(located.entry, result)
                                     : segment->verify_coordinate_row_storage(located.entry);
            if (!bytes) {
                return std::unexpected(std::move(bytes.error()));
            }
            if (*bytes > row_budget()) {
                return limit("paged column row exceeds its byte budget");
            }
            if (auto admitted = admit_checked_extent(*bytes); !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
            remember_location(located);
            // Segment schemas cannot supply the ordinary row-backed TEXT observation.
            text_order_observation.reset();
            return true;
        }
        if (!materialize) {
            return corrupt("paged consolidation retained locator differs");
        }
        // A row-backed record has its own checked owning decoder, including overflow and TEXT.
        result = Row{};
        auto row = decode_record(located);
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        result = std::move(*row);
        return true;
    }

    /// Settle the ordinary catalog charges after verifying the complete record.
    [[nodiscard]] Result<void> admit_checked_extent(std::size_t bytes) {
        if (auto admitted = admit_shape(); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        if (bytes > kMaxCatalogBytes - resident_bytes) {
            return limit("catalog resident data exceeds 320 MiB limit");
        }
        resident_bytes += bytes;
        cells += schema().columns.size();
        ++rows;
        return {};
    }

    /// Settle the original complete record width after a checked selective read.
    [[nodiscard]] Result<void> admit_projected_record() {
        static_assert(paged::kMaxSchemaColumns <=
                      std::numeric_limits<std::size_t>::max() / kCatalogBigintCellBytes);
        const auto bytes = schema().columns.size() * kCatalogBigintCellBytes;
        if (bytes > row_budget()) {
            return limit("paged column row exceeds its byte budget");
        }
        return admit_checked_extent(bytes);
    }

    [[nodiscard]] Result<void> admit_inline_text(const LocatedRecord& record, std::size_t bytes) {
        static_assert(paged::kInlineBigintCellBytes == kCatalogBigintCellBytes);
        if (auto admitted = admit_checked_extent(bytes); !admitted) {
            return admitted;
        }
        remember_location(record);
        return {};
    }

    /// Decline optional borrowing before the ordinary owning decoder's capacity/error order changes.
    [[nodiscard]] bool fits_inline_text(std::size_t bytes) const noexcept {
        return rows < kMaxRows && schema().columns.size() <= kMaxCells - cells &&
               bytes <= kMaxCatalogBytes - resident_bytes;
    }

    [[nodiscard]] std::optional<paged::BorrowedInlineText>
    read_inline_text(const LocatedRecord& record, std::size_t column) const noexcept {
        if (!record.image || !inline_text || (text_order_observation && primary_column != column)) {
            return std::nullopt;
        }
        return inline_text->read(record.image->bytes, column, row_budget());
    }

    [[nodiscard]] Result<std::optional<TextSelection>> advance_inline_text(std::size_t column,
                                                                           const TextMatcher& matches) {
        auto next = next_record();
        if (!next) {
            return std::unexpected(std::move(next.error()));
        }
        if (!*next) {
            return std::nullopt;
        }
        const auto& record = **next;
        if (const auto text = read_inline_text(record, column);
            text && fits_inline_text(text->stream_bytes)) {
            const auto length = text->text.size();
            if (auto admitted = admit_inline_text(record, text->stream_bytes); !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
            if (text_order_observation) {
                observe_text_key(record.entry.row_id, text->text);
            }
            auto matched = matches(text->text);
            if (matched && !*matched) {
                return TextSelection{std::nullopt, length};
            }
            // The checked inline carrier needs no further page reads. For a selected row or a
            // matcher error, the ordinary owning decode retains its allocation failure ordering.
            auto row =
                records->decode(*record.image, record.page, table.table_id, schema().columns, row_budget());
            if (!row) {
                return std::unexpected(std::move(row.error()));
            }
            if (!matched) {
                return std::unexpected(std::move(matched.error()));
            }
            return TextSelection{std::move(*row), length};
        }
        auto row = decode_record(record);
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        const auto& text = std::get<std::string>(row->values[column]);
        const auto length = text.size();
        auto matched = matches(text);
        if (!matched) {
            return std::unexpected(std::move(matched.error()));
        }
        if (!*matched) {
            return TextSelection{std::nullopt, length};
        }
        return TextSelection{std::move(*row), length};
    }

    template <typename Output>
        requires(std::same_as<Output, Row> || std::same_as<Output, std::int64_t>)
    [[nodiscard]] Result<void> decode_projected_record(const LocatedRecord& record, Output& result) {
        if (record.image) {
            if (projected_inline_values) {
                const std::span values{*projected_inline_values};
                if (paged::decode_inline_bigint_projection(record.image->bytes, schema().columns.size(),
                                                           *projection, values, row_budget())) {
                    if (auto admitted = admit_projected_record(); !admitted) {
                        return std::unexpected(std::move(admitted.error()));
                    }
                    if constexpr (std::same_as<Output, std::int64_t>) {
                        result = values.front();
                    } else {
                        result.values.clear();
                        result.values.reserve(projection->size());
                        for (const auto value : values) {
                            result.values.emplace_back(value);
                        }
                    }
                    return {};
                }
            }
            auto row = decode_record(record);
            if (!row) {
                return std::unexpected(std::move(row.error()));
            }
            if constexpr (std::same_as<Output, std::int64_t>) {
                result = std::get<std::int64_t>(row->values[projection->front()]);
            } else {
                // Select in place before transferring the ordinary decoder's allocation.
                std::size_t output = 0;
                for (const auto column : *projection) {
                    if (output != column) {
                        row->values[output] = std::move(row->values[column]);
                    }
                    ++output;
                }
                row->values.resize(output);
                result = std::move(*row);
            }
            return {};
        }

        if constexpr (std::same_as<Output, std::int64_t>) {
            auto decoded = segment->project_bigint(record.entry, projection->front());
            if (!decoded) {
                return std::unexpected(std::move(decoded.error()));
            }
            return admit_projected_record().transform([&] { result = *decoded; });
        } else {
            if (auto decoded = segment->project_row_into(record.entry, *projection, result); !decoded) {
                return decoded;
            }
            return admit_projected_record();
        }
    }

    template <typename Output>
        requires(std::same_as<Output, Row> || std::same_as<Output, std::int64_t>)
    [[nodiscard]] Result<bool> advance_projected(Output& result) {
        auto record = next_record();
        if (!record) {
            return std::unexpected(std::move(record.error()));
        }
        if (!*record) {
            return false;
        }
        if (auto decoded = decode_projected_record(**record, result); !decoded) {
            return std::unexpected(std::move(decoded.error()));
        }
        if (range_observation) {
            if constexpr (std::same_as<Output, std::int64_t>) {
                observe_range(**record, result);
            } else {
                const auto slot = range_observation->key_slot;
                if (slot >= result.values.size()) {
                    return corrupt("projected range key differs from the checked row extent");
                }
                const auto* key = std::get_if<std::int64_t>(&result.values[slot]);
                if (!key) {
                    return corrupt("projected range key differs from the checked BIGINT binding");
                }
                observe_range(**record, *key);
            }
        }
        return true;
    }

    [[nodiscard]] Result<void> admit_dense_record(const LocatedRecord& record) {
        if (auto admitted = admit_projected_record(); !admitted) {
            return admitted;
        }
        remember_location(record);
        return {};
    }

    /// Settle the ordinary projected row debit while retaining only native selected cells.
    [[nodiscard]] Result<DenseBigintStep> advance_projected_dense_range(std::span<std::int64_t> output) {
        auto next = next_record();
        if (!next) {
            return std::unexpected(std::move(next.error()));
        }
        if (!*next) {
            return DenseBigintStep::end;
        }
        const auto& record = **next;
        auto& bound = *projected_range;
        if (record.image) {
            if (projected_inline_values &&
                paged::decode_inline_bigint_projection(record.image->bytes, schema().columns.size(),
                                                       *projection, output, row_budget())) {
                if (auto admitted = admit_dense_record(record); !admitted) {
                    return std::unexpected(std::move(admitted.error()));
                }
            } else {
                auto row = decode_record(record);
                if (!row) {
                    return std::unexpected(std::move(row.error()));
                }
                for (std::size_t lane = 0; lane < output.size(); ++lane) {
                    output[lane] = std::get<std::int64_t>(row->values[(*projection)[lane]]);
                }
            }
        } else {
            if (!bound.segment_prepared) {
                if (auto prepared = segment->prepare_dense_range_projection(*projection, bound.range.column);
                    !prepared) {
                    return std::unexpected(std::move(prepared.error()));
                }
                bound.segment_prepared = true;
            }
            if (auto copied = segment->copy_projected_dense_range_row(record.entry, output, bound.range);
                !copied) {
                return std::unexpected(std::move(copied.error()));
            }
            if (auto admitted = admit_dense_record(record); !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
        }
        const auto key = output[bound.key_slot];
        if (range_observation) {
            observe_range(record, key);
        }
        return bound.range.contains(key) ? DenseBigintStep::selected : DenseBigintStep::outside;
    }

    [[nodiscard]] std::optional<RangeLanes>
    range_lanes(std::size_t key, std::span<const std::size_t> requested = {}) const noexcept {
        const auto width = schema().columns.size();
        if (width == 0 || width > kMaxRangeColumns || key >= width) {
            return std::nullopt;
        }
        if (projection) {
            if (projection->empty() || (!requested.empty() && !std::ranges::equal(requested, *projection))) {
                return std::nullopt;
            }
            requested = *projection;
        }
        RangeLanes lanes;
        if (requested.empty()) {
            lanes.width = width;
            const auto ordinals = std::span{lanes.ordinals}.first(width);
            std::iota(ordinals.begin(), ordinals.end(), std::size_t{0});
        } else {
            if (requested.size() > width || requested.back() >= width ||
                std::ranges::adjacent_find(requested, std::ranges::greater_equal{}) != requested.end()) {
                return std::nullopt;
            }
            lanes.width = requested.size();
            std::ranges::copy(requested, lanes.ordinals.begin());
        }
        const auto ordinals = lanes.values();
        const auto primary = std::ranges::lower_bound(ordinals, key);
        if (primary == ordinals.end() || *primary != key) {
            return std::nullopt;
        }
        lanes.key = static_cast<std::size_t>(primary - ordinals.begin());
        for (const auto lane : ordinals) {
            lanes.mask |= std::uint64_t{1} << lane;
        }
        return lanes;
    }

    void begin_range_observation(std::size_t primary) noexcept {
        if (!fresh() || construction || !retained_binding || rewound || !file ||
            !file->owns_epoch_owner(epoch) || primary_column != primary ||
            !schema().primary_key_columns.empty() || !projected_bigints || segment ||
            limits.max_page_reads != initial_page_reads - binding_page_reads) {
            return;
        }
        if (const auto lanes = range_lanes(primary)) {
            range_observation.emplace(RangeObservation{{}, lanes->mask, lanes->key});
        }
    }

    /// Observe only a successfully admitted complete fixed-width row.
    void observe_range(const LocatedRecord& record, std::int64_t key) noexcept {
        auto& extent = range_observation->extent;
        if (extent.rows != rows - 1 || record.image.has_value() != (table.consolidated_rows == 0)) {
            range_observation.reset();
            return;
        }
        if (!record.image) {
            const auto* location = std::get_if<paged::SegmentRowLocation>(&record.entry.location);
            if (!location || location->ordinal != extent.rows) {
                range_observation.reset();
                return;
            }
        }
        if (extent.rows == 0) {
            extent.first_row_id = record.entry.row_id;
            extent.first_key = key;
        } else if (record.entry.row_id <= extent.first_row_id ||
                   record.entry.row_id - extent.first_row_id != extent.rows ||
                   extent.last_key == std::numeric_limits<std::int64_t>::max() ||
                   key != extent.last_key + 1) {
            range_observation.reset();
            return;
        }
        extent.last_key = key;
        ++extent.rows;
    }

    [[nodiscard]] Result<DenseBigintStep> settle_dense_record(const LocatedRecord& record,
                                                              const DenseBigintRange* range,
                                                              std::span<const std::int64_t> output,
                                                              DenseBigintStep step) {
        if (auto admitted = admit_dense_record(record); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        if (range_observation && range) {
            if (primary_column != range->column) {
                range_observation.reset();
            } else {
                observe_range(record, output[range->column]);
            }
        }
        return step;
    }

    void finish_range_observation() noexcept {
        if (range_observation && range_observation->extent.rows != 0 &&
            range_observation->extent.rows == rows &&
            (table.consolidated_rows == 0 || table.consolidated_rows == rows) && !rewound && file &&
            retained_binding && file->owns_epoch_owner(epoch)) {
            const PagedTableBindingCache::Entry::ObservedRange observed{
                range_observation->extent, initial_page_reads - limits.max_page_reads - binding_page_reads,
                limits.max_row_visits, row_budget(), range_observation->lanes};
            const auto& prior = retained_binding->observed_range;
            // A complete earlier superset with no tighter incumbent debit remains more reusable.
            if (!prior || (prior->lanes & observed.lanes) != observed.lanes ||
                prior->page_reads > observed.page_reads ||
                prior->visit_allowance > observed.visit_allowance ||
                prior->row_budget > observed.row_budget) {
                retained_binding->observed_range = observed;
            }
        }
        range_observation.reset();
    }

    [[nodiscard]] std::optional<RangeExtent> dense_range_extent(std::uint64_t lanes) const noexcept {
        if (construction) {
            if (construction->table != table || construction->width != schema().columns.size() ||
                primary_column != construction->primary) {
                return std::nullopt;
            }
            return RangeExtent{construction->rows, construction->first_row_id, construction->first_key,
                               construction->last_key};
        }
        if (retained_binding && retained_binding->table == table && retained_binding->observed_range) {
            const auto& observed = *retained_binding->observed_range;
            if ((observed.lanes & lanes) == lanes && observed.page_reads <= limits.max_page_reads &&
                observed.visit_allowance <= limits.max_row_visits && observed.row_budget <= row_budget()) {
                return observed.extent;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] Result<DenseBigintStep>
    advance_dense_bigints(std::span<std::int64_t> output, const DenseBigintRange* range,
                          std::optional<paged::CheckedInlineBigintStream>* borrowed,
                          paged::RowDirectoryEntry* entry, bool validate_only) {
        auto record = next_record();
        if (!record) {
            return std::unexpected(std::move(record.error()));
        }
        if (!*record) {
            return DenseBigintStep::end;
        }
        const auto& located = **record;
        if (entry) {
            *entry = located.entry;
        }
        if (validate_only) {
            if (located.image) {
                return corrupt("paged consolidation retained locator differs");
            }
            if (auto validated = segment->verify_dense_row_storage(located.entry); !validated) {
                return std::unexpected(std::move(validated.error()));
            }
            return settle_dense_record(located, nullptr, output, DenseBigintStep::selected);
        }
        if (borrowed && located.image) {
            if (const auto stream = paged::CheckedInlineBigintStream::bind_record(
                    located.image->bytes, output.size(), row_budget())) {
                if (auto admitted = admit_dense_record(located); !admitted) {
                    return std::unexpected(std::move(admitted.error()));
                }
                borrowed->emplace(*stream);
                return DenseBigintStep::selected;
            }
        }
        if (range && located.image) {
            const std::array ordinal{range->column};
            std::array<std::int64_t, 1> key;
            if (paged::decode_inline_bigint_projection(located.image->bytes, output.size(), ordinal, key,
                                                       row_budget()) &&
                !range->contains(key.front())) {
                output[range->column] = key.front();
                return settle_dense_record(located, range, output, DenseBigintStep::outside);
            }
        }
        const auto selected = [&] {
            return !range || range->contains(output[range->column]) ? DenseBigintStep::selected
                                                                    : DenseBigintStep::outside;
        };
        if (!located.image) {
            const auto copied = segment->copy_dense_row(located.entry, output, range);
            if (!copied) {
                return std::unexpected(std::move(copied.error()));
            }
            return settle_dense_record(located, range, output,
                                       *copied ? DenseBigintStep::selected : DenseBigintStep::outside);
        }
        if (!paged::decode_inline_bigint_row(located.image->bytes, output, row_budget())) {
            range_observation.reset();
            auto row = decode_record(located);
            if (!row) {
                return std::unexpected(std::move(row.error()));
            }
            std::ranges::transform(row->values, output.begin(),
                                   [](const Value& cell) { return std::get<std::int64_t>(cell); });
            return selected();
        }
        return settle_dense_record(located, range, output, selected());
    }

    /// Walk checked locators and count live rows using only directory pages.
    [[nodiscard]] Result<std::size_t> count_live_rows() {
        auto visited = directory->visit_all([&](const paged::RowDirectoryEntry& entry) -> Result<void> {
            if (auto admitted = admit_locator(entry); !admitted) {
                return admitted;
            }
            if (auto admitted = admit_shape(); !admitted) {
                return admitted;
            }
            cells += schema().columns.size();
            ++rows;
            return {};
        });
        if (!visited) {
            return std::unexpected(std::move(visited.error()));
        }
        return complete_locators().transform([&] { return rows; });
    }

    [[nodiscard]] bool fresh() const noexcept {
        return state == State::active && rows == 0;
    }

    [[nodiscard]] std::optional<std::size_t> row_only_primary_column() const noexcept {
        if (table.consolidated_rows != 0 || !schema().primary_key_columns.empty() || !primary_column ||
            schema().columns[*primary_column].nullable) {
            return std::nullopt;
        }
        return primary_column;
    }

    [[nodiscard]] Result<std::optional<std::uint64_t>> find_staged_primary_identity(const Value& key) {
        const auto column = row_only_primary_column();
        if (state != State::ended || !column || projection || (rows != 0 && last_row_id == 0)) {
            return paged::page_error(ErrorCode::invalid_argument, "invalid staged V3 primary probe");
        }
        if (table.primary_index.is_null()) {
            if (rows != 0) {
                return corrupt("paged primary index omits staged live rows");
            }
            return std::nullopt;
        }
        static_assert(paged::kMaxSchemaColumns <= std::numeric_limits<std::uint32_t>::max());
        const paged::PrimaryIndexBinding binding{table.table_id, table.schema_version,
                                                 schema().columns[*column].type,
                                                 static_cast<std::uint32_t>(*column)};
        return paged::lookup_primary_index(table.primary_index, epoch->anchor().identity, binding, key,
                                           checked_reader);
    }

    [[nodiscard]] std::optional<std::size_t> indexed_primary_column() const noexcept {
        if (!fresh() || !primary_column || table.primary_index.is_null()) {
            return std::nullopt;
        }
        const auto type = schema().columns[*primary_column].type;
        return type == SqlType::bigint || type == SqlType::text ? primary_column : std::nullopt;
    }

    [[nodiscard]] std::optional<paged::PrimaryIndexBinding> indexed_pair() const noexcept {
        if (!fresh() || table.primary_index.is_null()) {
            return std::nullopt;
        }
        return paged::bigint_pair_index_binding(table.table_id, table.schema_version, schema().columns,
                                                schema().primary_key_columns);
    }

    /// Settle the reached row's diagnostic before any later locator can be charged.
    [[nodiscard]] static Result<void> require_absence(Result<bool> matches) {
        if (!matches) {
            return std::unexpected(std::move(matches.error()));
        }
        if (*matches) {
            return corrupt("paged index omits a matching live row");
        }
        return {};
    }

    /// Visit the authoritative directory after a checked index miss. The callback settles each full row.
    template <std::invocable<const LocatedRecord&> Match>
        requires std::same_as<std::invoke_result_t<const Match&, const LocatedRecord&>, Result<bool>>
    [[nodiscard]] Result<void> walk_absent(const Match& match) {
        for (;;) {
            auto record = next_record();
            if (!record) {
                return std::unexpected(std::move(record.error()));
            }
            if (!*record) {
                finish_text_order_observation();
                return {};
            }
            if (auto absent = require_absence(match(**record)); !absent) {
                return absent;
            }
        }
    }

    /// The native matcher returns the number of absent keys before the first match, or the full run.
    template <std::size_t Keys, typename OwningMatch, typename NativeMatch>
        requires(Keys == 1 || Keys == 2) &&
                std::same_as<std::invoke_result_t<const OwningMatch&, const Row&>, bool> &&
                std::same_as<std::invoke_result_t<const NativeMatch&,
                                                  std::int64_t (*)(std::size_t, std::size_t), std::size_t>,
                             std::size_t>
    [[nodiscard]] Result<void> verify_absent_bigints(const OwningMatch& owning, const NativeMatch& native,
                                                     const std::array<std::size_t, Keys>& ordinals) {
        const auto decode = [&](const LocatedRecord& record) {
            return decode_record(record).transform([&](Row&& row) { return owning(row); });
        };
        const auto width = schema().columns.size();
        if (width > paged::kMaxInlineBigintRowColumns || !projected_bigints) {
            return walk_absent(decode);
        }
        static_assert(paged::kMaxInlineBigintRowColumns <=
                      std::numeric_limits<std::size_t>::max() / kCatalogBigintCellBytes);
        const auto bytes = width * kCatalogBigintCellBytes;
        const auto budget = row_budget();
        std::array<std::int64_t, Keys> values{};
        const auto inspect = [&](const paged::RowDirectoryEntry& entry, paged::PageRef page,
                                 const paged::RowRecordImage& image) -> Result<bool> {
            if (!paged::decode_inline_bigint_projection(image.bytes, width, ordinals, values, budget)) {
                return decode(LocatedRecord{image, page, entry});
            }
            if (auto admitted = admit_checked_extent(bytes); !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
            const auto one = [&](std::size_t, std::size_t key) { return values[key]; };
            return native(one, 1) == 0;
        };
        if (!file || !table.segment_manifest.is_null()) {
            return walk_absent([&](const LocatedRecord& record) {
                return record.image ? inspect(record.entry, record.page, *record.image) : decode(record);
            });
        }
        // Only a fully checked projection can borrow this fixed-width allowance. Flush the exact
        // logical prefix before any scalar admission, including a replay that may fail in its first slot.
        std::size_t pending = 0;
        std::size_t allowance = 0;
        const auto settle = [&] {
            rows += pending;
            cells += pending * width;
            resident_bytes += pending * bytes;
            pending = 0;
        };
        const auto visit = [&](const paged::RowDirectoryEntry& entry) -> Result<void> {
            settle();
            // The checked directory skips tombstones and rejects segment references without a manifest.
            const auto& location = std::get<paged::RowRecordLocation>(entry.location);
            try {
                auto image = read_record(entry, location);
                if (!image) {
                    return std::unexpected(std::move(image.error()));
                }
                return require_absence(inspect(entry, location.page, *image));
            } catch (const std::bad_alloc&) {
                // Keep the point operation's diagnostic at the synchronous visitor boundary.
                return limit("cannot allocate paged table point lookup");
            }
        };
        std::array<std::int64_t, Keys * paged::kMaxRowDirectoryLeafEntries> projected;
        const auto visit_run = [&](const paged::RowRecordRun& run) -> Result<void> {
            try {
                const auto page = record_source().page(run.first.page);
                if (!page) {
                    return std::unexpected(std::move(page.error()));
                }
                // The checked packed suffix cannot carry a slot into the next page or wrap a RowId.
                if (pending == 0 && width != 0) {
                    allowance = std::min({kMaxRows - rows, (kMaxCells - cells) / width,
                                          (kMaxCatalogBytes - resident_bytes) / bytes});
                }
                if (run.count <= allowance - pending) {
                    if (const auto admitted =
                            paged::CheckedBigintRun::bind(**page, run, width, ordinals, projected, budget)) {
                        const auto prefix = admitted->visit(native);
                        assert(prefix <= run.count);
                        const bool found = prefix < run.count;
                        pending += prefix + static_cast<std::size_t>(found);
                        return require_absence(found);
                    }
                }
                settle();
                for (std::size_t lane = 0; lane < run.count; ++lane) {
                    const auto slot = static_cast<std::uint16_t>(run.first.slot + lane);
                    const auto id = run.row_id + lane;
                    const auto image = TableRecordReader::checked_slot(**page, slot, id, run.version);
                    if (!image) {
                        return std::unexpected(std::move(image.error()));
                    }
                    const paged::RowDirectoryEntry entry{id, run.version,
                                                         paged::RowRecordLocation{run.first.page, slot}};
                    if (auto absent = require_absence(inspect(entry, run.first.page, *image)); !absent) {
                        return absent;
                    }
                }
                return {};
            } catch (const std::bad_alloc&) {
                return limit("cannot allocate paged table point lookup");
            }
        };
        auto visited = directory->visit_all(std::cref(visit), std::cref(visit_run));
        settle();
        if (!visited) {
            return visited;
        }
        return complete_locators();
    }

    [[nodiscard]] bool has_checked_pair_construction(const paged::TableDescriptor& expected,
                                                     std::size_t count) const noexcept {
        return pair_construction && file && pair_construction->table == expected && expected == table &&
               pair_construction->rows == count && pair_construction->width == schema().columns.size() &&
               file->owns_epoch_owner(epoch);
    }

    /// A recovered relation can settle a terminal miss within the complete private walk allowance.
    [[nodiscard]] bool admits_pair_absence(std::size_t count) const noexcept {
        const auto width = schema().columns.size();
        static_assert(paged::kMaxSchemaColumns <=
                      std::numeric_limits<std::size_t>::max() / kCatalogBigintCellBytes);
        const auto bytes = width * kCatalogBigintCellBytes;
        // Canonical nonempty leaves and at least two children per branch imply at most 2N-1
        // directory pages. An inline, row-backed record costs at most one more page per locator.
        return count != 0 && width != 0 && count <= kMaxRows && count <= kMaxCells / width &&
               count <= limits.max_row_visits && count <= limits.max_page_reads / 3 &&
               bytes <= row_budget() && resident_bytes <= kMaxCatalogBytes &&
               count <= (kMaxCatalogBytes - resident_bytes) / bytes;
    }

    [[nodiscard]] Result<std::optional<Row>> find_pair(paged::PrimaryIndexBinding binding,
                                                       paged::BigintPairKey key, bool terminal) {
        const bool retain = file && retained_binding && !rewound && file->owns_epoch_owner(epoch);
        const auto available = limits.max_page_reads;
        using Entry = PagedTableBindingCache::Entry;
        const bool can_retain_hit =
            retain && projected_bigints && schema().columns.size() <= Entry::Point::kMaxColumns;
        if (can_retain_hit) {
            for (std::size_t slot = 0; slot < retained_binding->points.size(); ++slot) {
                const auto& point = retained_binding->points[slot];
                if (point && point->matches(key[0], key[1]) && point->page_reads <= available &&
                    point->width * kCatalogBigintCellBytes <= row_budget()) {
                    if (auto healthy = file->anchor(); !healthy) {
                        return std::unexpected(std::move(healthy.error()));
                    }
                    limits.max_page_reads -= point->page_reads;
                    auto row = point->copy_row();
                    auto extent = measure_catalog_append(std::span<const Row>{&row, 1}, resident_bytes);
                    if (!extent) {
                        return std::unexpected(std::move(extent.error()));
                    }
                    retained_binding->touch_point(slot);
                    return std::optional{std::move(row)};
                }
            }
        }
        auto* memo = can_retain_hit && point_pages && retained_binding->admits_point_memo(key[0], key[1])
                         ? point_pages.get()
                         : nullptr;
        PagedTableBindingCache::PointPages::IndexObservation observation(memo, retained_binding, epoch);
        if (memo && available != 0) {
            if (auto healthy = file->anchor(); !healthy) {
                return std::unexpected(std::move(healthy.error()));
            }
        }
        const auto open =
            [&](paged::PageRef ref, paged::PageImage& scratch,
                const paged::PrimaryIndexPageReader& reader) -> Result<paged::PrimaryIndexView> {
            if (auto admitted = admit_read(ref, scratch.size()); !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
            return memo ? memo->read_index(*file, *epoch, ref, binding, scratch, reader)
                        : file->read_snapshot_primary_index(*epoch, ref, binding, scratch, reader);
        };
        const paged::PrimaryIndexNodeReader open_index = std::cref(open);
        PagedPrimaryLocation location;
        auto row =
            read_bound_paged_pair_row(epoch->anchor(), table, schema(), key, checked_reader, row_budget(),
                                      can_retain_hit ? &location : nullptr, file ? &open_index : nullptr);
        if (!row) {
            return row;
        }
        if (*row) {
            auto extent = measure_catalog_append(std::span<const Row>{&**row, 1}, resident_bytes);
            if (!extent) {
                return std::unexpected(std::move(extent.error()));
            }
            if (can_retain_hit && (**row).values.size() == schema().columns.size()) {
                Entry::Point point{
                    key[0], available - limits.max_page_reads, location, {}, (**row).values.size(), key[1]};
                std::ranges::transform((**row).values, point.values.begin(),
                                       [](const Value& value) { return std::get<std::int64_t>(value); });
                retained_binding->retain_point(std::move(point));
            }
            observation.accept();
            return row;
        }
        std::size_t certified = 0;
        if (terminal && !rewound && !projection && file && file->owns_epoch_owner(epoch)) {
            if (pair_construction && pair_construction->inline_bigints &&
                has_checked_pair_construction(table, pair_construction->rows)) {
                certified = pair_construction->rows;
            } else if (pair_census) {
                certified = pair_census->audited_rows(epoch, table, schema().columns.size());
            }
        }
        if (certified != 0 && admits_pair_absence(certified)) {
            if (auto healthy = file->anchor(); !healthy) {
                return std::unexpected(std::move(healthy.error()));
            }
            // No later cursor operation can observe this conservative debit. The terminal owner is consumed.
            limits.max_page_reads -= 3 * certified;
            observation.accept();
            return std::nullopt;
        }
        if (retain) {
            for (const auto& proof : retained_binding->pair_gaps) {
                if (proof && proof->admits(key, limits, row_budget())) {
                    limits.max_page_reads -= proof->page_reads;
                    observation.accept();
                    return std::nullopt;
                }
            }
            if (pair_census) {
                if (const auto debit =
                        pair_census->debit(epoch, *retained_binding, key, limits, row_budget())) {
                    limits.max_page_reads -= *debit;
                    observation.accept();
                    return std::nullopt;
                }
            }
        }
        Entry::PairGap learned;
        const auto start = limits.max_page_reads;
        const auto prefix = [&](const auto& read, std::size_t count) {
            return learned.prefix(read, count, key, retain);
        };
        const std::array<std::size_t, 2> ordinals{binding.key_column, *binding.second_key_column};
        auto absent = verify_absent_bigints(
            [&](const Row& row) {
                const paged::BigintPairKey actual{std::get<std::int64_t>(row.values[ordinals[0]]),
                                                  std::get<std::int64_t>(row.values[ordinals[1]])};
                const auto one = [&](std::size_t, std::size_t coordinate) { return actual[coordinate]; };
                return prefix(one, 1) == 0;
            },
            prefix, ordinals);
        if (!absent) {
            return std::unexpected(std::move(absent.error()));
        }
        if (retain) {
            learned.page_reads = start - limits.max_page_reads;
            learned.visit_allowance = limits.max_row_visits;
            learned.row_budget = row_budget();
            retained_binding->pair_gaps[retained_binding->next_pair_gap] = learned;
            retained_binding->next_pair_gap =
                (retained_binding->next_pair_gap + 1) % retained_binding->pair_gaps.size();
            if (pair_census) {
                pair_census->publish(*retained_binding, learned);
            }
        }
        observation.accept();
        return std::nullopt;
    }

    /// Prove absence using the directory, reusing native scratch for exact inline BIGINT records.
    [[nodiscard]] Result<void> verify_absent_primary(const Value& key,
                                                     std::optional<PagedTextPrimaryGap>& gap) {
        if (const auto* text = std::get_if<std::string>(&key)) {
            begin_text_order_observation(*primary_column);
            const auto matches = [&](std::string_view value) {
                if (!gap) {
                    return value == *text;
                }
                const auto order = value.compare(*text);
                if (order != 0 && !gap->tighten(value, order)) {
                    gap.reset();
                }
                return order == 0;
            };
            const bool can_borrow = inline_text && inline_text->supports(*primary_column);
            return walk_absent([&](const LocatedRecord& record) -> Result<bool> {
                if (can_borrow) {
                    if (const auto value = read_inline_text(record, *primary_column);
                        value && fits_inline_text(value->stream_bytes)) {
                        if (auto admitted = admit_inline_text(record, value->stream_bytes); !admitted) {
                            return std::unexpected(std::move(admitted.error()));
                        }
                        if (text_order_observation) {
                            observe_text_key(record.entry.row_id, value->text);
                        }
                        return matches(value->text);
                    }
                }
                return decode_record(record).transform([&](Row&& row) {
                    const auto* value = std::get_if<std::string>(&row.values[*primary_column]);
                    return value && matches(*value);
                });
            });
        }
        const auto* integer = std::get_if<std::int64_t>(&key);
        const auto owning = [&](const Row& row) { return row.values[*primary_column] == key; };
        if (!integer) {
            return walk_absent([&](const LocatedRecord& record) {
                return decode_record(record).transform([&](Row&& row) { return owning(row); });
            });
        }
        return verify_absent_bigints(
            owning,
            [&](const auto& read, std::size_t count) {
                std::size_t lane = 0;
                while (lane < count && read(lane, 0) != *integer) {
                    ++lane;
                }
                return lane;
            },
            std::array{*primary_column});
    }

    /// Borrow an exact checked hit only when both applicable physical allowances cover its read.
    [[nodiscard]] std::optional<std::size_t> checked_bigint_point(const Value& key, std::uint64_t page_reads,
                                                                  std::size_t byte_budget) const noexcept {
        const auto* integer = std::get_if<std::int64_t>(&key);
        if (!retained_binding || !integer) {
            return std::nullopt;
        }
        const auto& points = retained_binding->points;
        for (std::size_t slot = 0; slot < points.size(); ++slot) {
            const auto& point = points[slot];
            if (point && point->matches(*integer) && point->page_reads <= page_reads &&
                point->width * kCatalogBigintCellBytes <= byte_budget) {
                return slot;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] PagedTableBindingCache::PointPages* index_memo(const Value& key) const noexcept {
        if (!point_pages || !retained_binding || !file || !file->owns_epoch_owner(epoch)) {
            return nullptr;
        }
        if (std::holds_alternative<std::string>(key)) {
            return point_pages.get();
        }
        const auto* integer = std::get_if<std::int64_t>(&key);
        return integer && projected_bigints && retained_binding->admits_point_memo(*integer)
                   ? point_pages.get()
                   : nullptr;
    }

    /// Settle the ordinary binding charge before borrowing retained metadata from the file cursor.
    [[nodiscard]] Result<std::optional<Row>> read_primary(std::size_t column, const Value& key,
                                                          PagedTableBindingCache::PointPages* memo) {
        if (!file) {
            return read_paged_primary_row(epoch->anchor(), epoch->roots(), schema().table_name, key,
                                          checked_reader,
                                          {.max_page_reads = std::numeric_limits<std::uint64_t>::max(),
                                           .schema_bytes = schema_budget(),
                                           .row_bytes = row_budget()});
        }
        // The first charged metadata read would check file health before the second charge.
        if (limits.max_page_reads != 0) {
            if (auto current = file->anchor(); !current) {
                return std::unexpected(std::move(current.error()));
            }
        }
        if (limits.max_page_reads < binding_page_reads) {
            limits.max_page_reads = 0;
            return limit("paged catalog page read budget exhausted");
        }
        limits.max_page_reads -= binding_page_reads;
        if (const auto slot = checked_bigint_point(key, limits.max_page_reads, row_budget())) {
            const auto& point = *retained_binding->points[*slot];
            limits.max_page_reads -= point.page_reads;
            auto row = point.copy_row();
            retained_binding->touch_point(*slot);
            return std::optional{std::move(row)};
        }
        using Point = PagedTableBindingCache::Entry::Point;
        static_assert(Point::kMaxColumns <= paged::kMaxInlineBigintRowColumns);
        const auto* integer = std::get_if<std::int64_t>(&key);
        const bool may_retain = retained_binding && integer && projected_bigints &&
                                schema().primary_key_columns.empty() &&
                                schema().columns.size() <= Point::kMaxColumns;
        const auto available = limits.max_page_reads;
        PagedPrimaryLocation location;
        std::optional<PagedCatalogPageReader> memo_reader;
        if (may_retain && memo) {
            try {
                memo_reader.emplace(
                    [this](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
                        return memo_point_read(ref, kind, bytes);
                    });
            } catch (const std::bad_alloc&) {
                // Retain the ordinary reader when optional memo admission fails.
            }
        }
        const auto& point_reader = memo_reader ? *memo_reader : checked_reader;
        const paged::PrimaryIndexBinding binding{table.table_id, table.schema_version,
                                                 schema().columns[column].type,
                                                 static_cast<std::uint32_t>(column)};
        const auto open =
            [&](paged::PageRef ref, paged::PageImage& scratch,
                const paged::PrimaryIndexPageReader& reader) -> Result<paged::PrimaryIndexView> {
            if (auto admitted = admit_read(ref, scratch.size()); !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
            return memo ? memo->read_index(*file, *epoch, ref, binding, scratch, reader)
                        : file->read_snapshot_primary_index(*epoch, ref, binding, scratch, reader);
        };
        const paged::PrimaryIndexNodeReader open_index = std::cref(open);
        auto row = read_bound_paged_primary_row(epoch->anchor(), table, schema(), column, key, point_reader,
                                                row_budget(), std::numeric_limits<std::uint64_t>::max(),
                                                may_retain ? &location : nullptr, &open_index);
        if (memo_reader) {
            point_pages->complete(row && *row);
        }
        if (may_retain && row && *row && (**row).values.size() == schema().columns.size()) {
            Point point{*integer, available - limits.max_page_reads, location, {}, (**row).values.size()};
            std::ranges::transform((**row).values, point.values.begin(),
                                   [](const Value& value) { return std::get<std::int64_t>(value); });
            retained_binding->retain_point(std::move(point));
        }
        return row;
    }

    /// Resolve a checked hit or confirm absence against the authoritative row directory.
    [[nodiscard]] Result<std::optional<Row>> find_primary(std::size_t column, const Value& key,
                                                          const PagedTextPrimaryGaps* gaps,
                                                          std::optional<PagedTextPrimaryGap>* learned) {
        auto* memo = index_memo(key);
        PagedTableBindingCache::PointPages::IndexObservation observation(memo, retained_binding, epoch);
        auto row = read_primary(column, key, memo);
        if (!row) {
            return row;
        }
        if (!*row) {
            std::optional<PagedTextPrimaryGap> candidate;
            const auto* text = file && !rewound && gaps ? std::get_if<std::string>(&key) : nullptr;
            if (text && text->size() <= PagedTextPrimaryGap::kMaxKeyBytes) {
                const auto hit = std::ranges::find_if(gaps->gaps, [&](const auto& proof) {
                    return proof && !proof->epoch_.owner_before(epoch) &&
                           !epoch.owner_before(proof->epoch_) && proof->table_ == table.table_id &&
                           proof->row_visits_ == limits.max_row_visits && proof->row_bytes_ == row_budget() &&
                           proof->directory_reads_ <= limits.max_page_reads && proof->contains(*text);
                });
                if (hit != gaps->gaps.end()) {
                    limits.max_page_reads -= (*hit)->directory_reads_;
                    observation.accept();
                    return std::nullopt;
                }
                if (learned) {
                    candidate.emplace(PagedTextPrimaryGap{});
                }
            }
            const auto directory_allowance = limits.max_page_reads;
            if (auto absent = verify_absent_primary(key, candidate); !absent) {
                return std::unexpected(std::move(absent.error()));
            }
            if (candidate) {
                candidate->epoch_ = epoch;
                candidate->table_ = table.table_id;
                candidate->directory_reads_ = directory_allowance - limits.max_page_reads;
                candidate->row_visits_ = limits.max_row_visits;
                candidate->row_bytes_ = row_budget();
                learned->emplace(std::move(*candidate));
            }
            observation.accept();
            return std::nullopt;
        }
        auto extent = measure_catalog_append(std::span<const Row>{&**row, 1}, resident_bytes);
        if (!extent) {
            return std::unexpected(std::move(extent.error()));
        }
        observation.accept();
        return row;
    }

    void finish(State terminal) noexcept {
        text_order_observation.reset();
        range_observation.reset();
        if (terminal == State::rejected) {
            small_dense_capture.reset();
        }
        directory.reset();
        state = terminal;
    }

    const std::shared_ptr<const paged::RootEpoch> epoch;
    const PagedCatalogPageReader read;
    const paged::File* const file;
    PagedTableReadLimits limits;
    const std::uint64_t initial_page_reads;
    paged::TableDescriptor table{};
    paged::SchemaDefinition owned_schema;
    const paged::SchemaDefinition* schema_view = &owned_schema;
    std::shared_ptr<const PagedTableBindingCache::Entry> retained_binding;
    std::shared_ptr<PagedTableBindingCache::PointPages> point_pages;
    std::shared_ptr<PagedTableBindingCache::PairCensus> pair_census;
    std::optional<PagedDenseTableConstruction> construction;
    std::optional<PagedPairTableConstruction> pair_construction;
    std::optional<RangeObservation> range_observation;
    paged::RowDirectoryCursor::PageAdmission page_admission;
    PagedCatalogPageReader checked_reader;
    RecordPageReader record_reader;
    paged::RowValueOverflowReader overflow_reader;
    paged::RowValueOverflowReader contiguous_reader;
    std::unique_ptr<TableRecordReader> records;
    std::optional<paged::ColumnSegmentReader> segment;
    std::optional<paged::RowDirectoryCursor> directory;
    std::optional<std::vector<std::size_t>> projection;
    std::optional<std::vector<std::int64_t>> projected_inline_values;

    struct ProjectedRange {
        DenseBigintRange range;
        std::size_t key_slot;
        bool segment_prepared = false;
    };

    std::optional<ProjectedRange> projected_range;
    std::size_t rows{};
    std::size_t cells{};
    std::size_t projected_scan_rows{};
    std::size_t schema_extent{};
    std::size_t resident_bytes{};
    std::uint64_t binding_page_reads{};
    std::uint64_t last_row_id{};
    bool last_row_is_segment{};
    std::optional<std::size_t> primary_column;
    std::optional<paged::InlineTextRowShape> inline_text;
    std::optional<PagedTableBindingCache::Entry::ObservedTextRange> text_order_observation;
    std::optional<PagedTableBindingCache::Entry::SmallDenseSource> small_dense_capture;
    std::optional<bool> coordinate_consolidation;
    bool projected_bigints = false;
    bool projected_scan_completed = false;
    bool rewound = false;
    State state = State::active;
};

PagedTableCursor::PagedTableCursor(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

PagedTableCursor::PagedTableCursor(PagedTableCursor&&) noexcept = default;
PagedTableCursor& PagedTableCursor::operator=(PagedTableCursor&&) noexcept = default;
PagedTableCursor::~PagedTableCursor() = default;

Result<PagedTableCursor> PagedTableCursor::open(std::shared_ptr<const paged::RootEpoch> epoch,
                                                std::string_view table, PagedCatalogPageReader reader,
                                                PagedTableReadLimits limits) {
    return bind_source(std::move(epoch), table, std::move(reader), limits, nullptr, nullptr);
}

Result<PagedTableCursor> PagedTableCursor::open(std::shared_ptr<const paged::RootEpoch> epoch,
                                                std::string_view table, const paged::File& file,
                                                PagedTableReadLimits limits,
                                                PagedTableBindingCache* bindings) {
    return bind_source(std::move(epoch), table, {}, limits, &file, bindings);
}

Result<PagedTableCursor> PagedTableCursor::bind_source(std::shared_ptr<const paged::RootEpoch> epoch,
                                                       std::string_view table, PagedCatalogPageReader reader,
                                                       PagedTableReadLimits limits, const paged::File* native,
                                                       PagedTableBindingCache* bindings) try {
    if (!epoch || (!reader && !native) || table.empty() ||
        !valid_catalog_snapshot(epoch->anchor(), epoch->roots())) {
        return paged::page_error(ErrorCode::invalid_argument, "invalid paged table cursor binding");
    }
    if (table.size() > paged::kMaxCatalogNameBytes) {
        return limit("paged catalog name exceeds its lookup limit");
    }
    if (!epoch->roots().reusable.is_null() || !epoch->roots().retirement.is_null()) {
        return paged::page_error(ErrorCode::unsupported, "paged table cursor needs an append-only epoch");
    }
    auto impl = std::make_unique<Impl>(std::move(epoch), std::move(reader), limits, native);
    const bool may_retain = bindings && native && native->owns_epoch(*impl->epoch);
    const auto* witness = [&]() -> const std::shared_ptr<const PagedTableBindingCache::Entry>* {
        if (!may_retain) {
            return nullptr;
        }
        const auto matching = std::ranges::find_if(bindings->entries_, [&](const auto& entry) {
            return entry && entry->page_reads <= limits.max_page_reads &&
                   entry->schema_budget == impl->schema_budget() &&
                   entry->generation == impl->epoch->anchor().generation &&
                   !entry->epoch.owner_before(impl->epoch) && !impl->epoch.owner_before(entry->epoch) &&
                   entry->schema.table_name == table && entry->epoch.lock().get() == impl->epoch.get();
        });
        return matching != bindings->entries_.end() ? &*matching : nullptr;
    }();
    if (auto bound = witness ? impl->reuse_binding(*witness) : impl->bind(table); !bound) {
        return std::unexpected(std::move(bound.error()));
    }
    if (may_retain && !witness) {
        impl->remember_binding(*bindings);
    }
    if (impl->retained_binding) {
        assert(bindings);
        impl->pair_census = bindings->pair_census_;
    }
    const bool text_index =
        impl->primary_column && impl->schema().columns[*impl->primary_column].type == SqlType::text;
    const bool bigint_memo = impl->projected_bigints && impl->schema().columns.size() <=
                                                            PagedTableBindingCache::Entry::Point::kMaxColumns;
    const bool pair_memo = bigint_memo && impl->indexed_pair().has_value();
    if (impl->retained_binding && ((impl->primary_column && impl->schema().primary_key_columns.empty() &&
                                    (text_index || bigint_memo)) ||
                                   pair_memo)) {
        assert(bindings);
        try {
            if (!bindings->point_pages_ && (text_index || impl->retained_binding->has_distinct_points())) {
                bindings->point_pages_ = std::make_shared<PagedTableBindingCache::PointPages>();
            }
            impl->point_pages = bindings->point_pages_;
        } catch (const std::bad_alloc&) {
            // Optional retention does not change ordinary binding admission.
        }
    }
    if (may_retain && native->owns_epoch_owner(impl->epoch) &&
        bindings->construction_epoch_.lock().get() == impl->epoch.get() &&
        !bindings->construction_epoch_.owner_before(impl->epoch) &&
        !impl->epoch.owner_before(bindings->construction_epoch_)) {
        const auto construction = std::ranges::find_if(bindings->constructions_, [&](const auto& entry) {
            return entry && entry->table == impl->table;
        });
        if (construction != bindings->constructions_.end()) {
            impl->construction = *construction;
        }
        const auto pair = std::ranges::find_if(bindings->pair_constructions_, [&](const auto& entry) {
            return entry && entry->table == impl->table;
        });
        if (pair != bindings->pair_constructions_.end()) {
            impl->pair_construction = *pair;
        }
    }
    return PagedTableCursor(std::move(impl));
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged table cursor");
}

const paged::SchemaDefinition& PagedTableCursor::schema() const& noexcept {
    assert(impl_);
    return impl_->schema();
}

TableColumns PagedTableCursor::sql_columns() const {
    assert(impl_);
    if (impl_->retained_binding) {
        return impl_->retained_binding->columns;
    }
    TableColumns columns;
    columns = impl_->schema().columns;
    return columns;
}

std::size_t PagedTableCursor::consolidated_rows() const noexcept {
    assert(impl_);
    return static_cast<std::size_t>(impl_->table.consolidated_rows);
}

std::uint64_t PagedTableCursor::table_id() const noexcept {
    assert(impl_);
    return impl_->table.table_id;
}

std::uint64_t PagedTableCursor::row_id_high_water() const noexcept {
    assert(impl_);
    return impl_->table.row_id_high_water;
}

std::weak_ptr<const paged::RootEpoch> PagedTableCursor::registered_epoch() const noexcept {
    if (!impl_ || !impl_->file || !impl_->file->owns_epoch_owner(impl_->epoch)) {
        return {};
    }
    return impl_->epoch;
}

Result<std::optional<PagedTableCursor::MutationPoint>>
PagedTableCursor::probe_mutation_point(const paged::TableDescriptor& expected, const Value& key) const try {
    if (!impl_ || !impl_->file || !impl_->primary_column || !impl_->fresh()) {
        return paged::page_error(ErrorCode::invalid_argument, "invalid paged mutation point binding");
    }
    if (auto healthy = impl_->file->anchor(); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    const auto limits = kSqlMutationPointReadLimits;
    if (impl_->binding_page_reads > limits.max_page_reads) {
        return limit("paged point read budget exhausted");
    }
    const auto& epoch = *impl_->epoch;
    const PagedCatalogPageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                            std::span<std::byte> bytes) {
        return impl_->file->read_snapshot_page(epoch, ref, kind, bytes);
    };
    const auto available = limits.max_page_reads - impl_->binding_page_reads;
    PagedPrimaryLocation location;
    const auto slot = impl_->checked_bigint_point(key, available, limits.row_bytes);
    auto* memo = impl_->index_memo(key);
    PagedTableBindingCache::PointPages::IndexObservation observation(memo, impl_->retained_binding,
                                                                     impl_->epoch);
    const paged::PrimaryIndexBinding binding{impl_->table.table_id, impl_->table.schema_version,
                                             impl_->schema().columns[*impl_->primary_column].type,
                                             static_cast<std::uint32_t>(*impl_->primary_column)};
    const auto open = [&](paged::PageRef ref, paged::PageImage& scratch,
                          const paged::PrimaryIndexPageReader& reader) {
        return memo ? memo->read_index(*impl_->file, epoch, ref, binding, scratch, reader)
                    : impl_->file->read_snapshot_primary_index(epoch, ref, binding, scratch, reader);
    };
    const paged::PrimaryIndexNodeReader open_index = std::cref(open);
    auto row = [&]() -> Result<std::optional<Row>> {
        if (slot) {
            const auto& point = *impl_->retained_binding->points[*slot];
            location = point.location;
            return std::optional{point.copy_row()};
        }
        return read_bound_paged_primary_row(epoch.anchor(), impl_->table, impl_->schema(),
                                            *impl_->primary_column, key, read, limits.row_bytes, available,
                                            &location, &open_index);
    }();
    if (!row) {
        return std::unexpected(std::move(row.error()));
    }
    if (!*row) {
        return std::nullopt;
    }
    if (impl_->table != expected || location.row_id == 0 ||
        (location.segment && location.segment->ordinal != location.row_id - 1)) {
        return paged::page_error(ErrorCode::corruption, "paged transaction geometry differs");
    }
    if (slot) {
        impl_->retained_binding->touch_point(*slot);
    }
    observation.accept();
    return MutationPoint{location.row_id, std::move(**row)};
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged primary row");
}

std::optional<std::size_t> PagedTableCursor::row_only_primary_column() const noexcept {
    assert(impl_);
    return impl_->row_only_primary_column();
}

std::uint64_t PagedTableCursor::last_row_id() const noexcept {
    assert(impl_ && impl_->last_row_id != 0);
    return impl_->last_row_id;
}

bool PagedTableCursor::last_row_is_segment() const noexcept {
    assert(impl_ && impl_->last_row_id != 0);
    return impl_->last_row_is_segment;
}

Result<std::optional<std::uint64_t>> PagedTableCursor::find_staged_primary_identity(const Value& key) {
    assert(impl_);
    return impl_->find_staged_primary_identity(key);
}

Result<std::optional<Row>> PagedTableCursor::next() {
    Row result;
    return next_into(result).transform([&](bool found) -> std::optional<Row> {
        return found ? std::optional{std::move(result)} : std::nullopt;
    });
}

Result<bool> PagedTableCursor::next_into(Row& result) {
    return read_row_into(result, nullptr, true);
}

Result<bool> PagedTableCursor::read_row_into(Row& result, paged::RowDirectoryEntry* entry,
                                             bool materialize) try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    if (impl_->state == Impl::State::ended) {
        return false;
    }
    if (entry) {
        // The bound schema belongs to this immutable epoch for the cursor's entire lifetime.
        if (!impl_->coordinate_consolidation) {
            impl_->coordinate_consolidation = paged::supports_column_segment_schema(impl_->schema().columns);
        }
        if (impl_->projection || !*impl_->coordinate_consolidation) {
            return paged::page_error(ErrorCode::invalid_argument,
                                     "paged coordinate consolidation differs from the cursor schema");
        }
    }
    auto next = impl_->advance_into(result, entry, materialize);
    if (!next) {
        impl_->finish(Impl::State::rejected);
    } else if (!*next) {
        impl_->finish_text_order_observation();
        impl_->finish(Impl::State::ended);
    }
    return next;
} catch (const std::bad_alloc&) {

    if (impl_) {
        impl_->finish(Impl::State::rejected);
    }
    return limit("cannot allocate paged table row");
}

bool PagedTableCursor::supports_projected_bigints(BigintProjection mode) const noexcept {
    return impl_ && impl_->projected_bigints &&
           (mode == BigintProjection::include_row_records || !impl_->table.segment_manifest.is_null());
}

Result<bool> PagedTableCursor::next_dense_bigints(std::span<std::int64_t> output) {
    return read_dense_bigints(output, nullptr).transform([](auto row) {
        return row != DenseBigintStep::end;
    });
}

Result<std::optional<paged::RowDirectoryEntry>>
PagedTableCursor::next_dense_consolidation(std::span<std::int64_t> output, bool materialize) {
    paged::RowDirectoryEntry entry{};
    return read_dense_bigints(output, nullptr, nullptr, &entry, !materialize)
        .transform([&](DenseBigintStep step) -> std::optional<paged::RowDirectoryEntry> {
            return step == DenseBigintStep::end ? std::nullopt : std::optional{entry};
        });
}

Result<std::optional<paged::RowDirectoryEntry>>
PagedTableCursor::next_coordinate_consolidation(Row& result, bool materialize) {
    paged::RowDirectoryEntry entry{};
    return read_row_into(result, &entry, materialize)
        .transform([&](bool found) -> std::optional<paged::RowDirectoryEntry> {
            return found ? std::optional{entry} : std::nullopt;
        });
}

Result<std::optional<PagedTableCursor::DenseBigintSource>>
PagedTableCursor::next_dense_bigint_source(std::span<std::int64_t> output) {
    std::optional<paged::CheckedInlineBigintStream> stream;
    auto next = read_dense_bigints(output, nullptr, &stream);
    if (!next) {
        return std::unexpected(std::move(next.error()));
    }
    if (*next == DenseBigintStep::end) {
        if (auto& capture = impl_->small_dense_capture) {
            if (capture->row_ids.size() == impl_->rows && capture->cells.size() == impl_->cells &&
                impl_->retained_binding && !impl_->retained_binding->small_dense_source &&
                impl_->file->owns_epoch_owner(impl_->epoch)) {
                capture->page_reads =
                    impl_->initial_page_reads - impl_->binding_page_reads - impl_->limits.max_page_reads;
                capture->visit_allowance = impl_->limits.max_row_visits;
                capture->row_budget = impl_->row_budget();
                capture->resident_bytes = impl_->resident_bytes;
                capture->last_is_segment = impl_->last_row_is_segment;
                impl_->retained_binding->small_dense_source.emplace(std::move(*capture));
            }
            capture.reset();
        }
        return std::nullopt;
    }
    if (auto& capture = impl_->small_dense_capture) {
        if (capture->row_ids.size() + 1 != impl_->rows ||
            capture->row_ids.size() == capture->row_ids.capacity() ||
            output.size() > capture->cells.capacity() - capture->cells.size()) {
            capture.reset();
        } else {
            capture->row_ids.push_back(impl_->last_row_id);
            for (std::size_t column = 0; column < output.size(); ++column) {
                if (stream) {
                    const auto cell = stream->at(column);
                    if (!cell) {
                        capture.reset();
                        break;
                    }
                    capture->cells.push_back(*cell);
                } else {
                    capture->cells.push_back(output[column]);
                }
            }
        }
    }
    if (stream) {
        return std::optional<DenseBigintSource>{*stream};
    }
    return std::optional<DenseBigintSource>{std::span<const std::int64_t>{output}};
}

std::optional<PagedTableCursor::SmallDenseSource>
PagedTableCursor::reuse_or_observe_small_dense_source() try {
    using Proof = PagedTableBindingCache::Entry::SmallDenseSource;
    if (!impl_ || !impl_->retained_binding || !impl_->projected_bigints ||
        impl_->retained_binding->table != impl_->table || impl_->table.row_id_high_water > Proof::kMaxRows ||
        impl_->schema().columns.size() > Proof::kMaxColumns || impl_->text_order_observation) {
        return std::nullopt;
    }
    const auto admission = terminal_count_admission();
    if (!admission) {
        return std::nullopt;
    }
    const auto width = impl_->schema().columns.size();
    const auto& retained = impl_->retained_binding->small_dense_source;
    if (retained) {
        const auto count = retained->row_ids.size();
        if (retained->page_reads > admission->page_reads ||
            retained->visit_allowance > admission->row_visits || retained->row_budget > impl_->row_budget() ||
            count > impl_->table.row_id_high_water || retained->cells.size() != count * width ||
            impl_->schema_extent > kMaxCatalogBytes ||
            retained->cells.size() * kCatalogBigintCellBytes > kMaxCatalogBytes - impl_->schema_extent ||
            retained->resident_bytes !=
                impl_->schema_extent + retained->cells.size() * kCatalogBigintCellBytes) {
            return std::nullopt;
        }
        impl_->limits.max_page_reads -= retained->page_reads;
        impl_->rows = count;
        impl_->cells = retained->cells.size();
        impl_->resident_bytes = retained->resident_bytes;
        impl_->last_row_id = count == 0 ? 0 : retained->row_ids.back();
        impl_->last_row_is_segment = retained->last_is_segment;
        impl_->finish(Impl::State::ended);
        return SmallDenseSource{retained->cells, retained->row_ids};
    }
    Proof capture;
    const auto capacity = static_cast<std::size_t>(impl_->table.row_id_high_water);
    capture.cells.reserve(capacity * width);
    capture.row_ids.reserve(capacity);
    impl_->small_dense_capture.emplace(std::move(capture));
    return std::nullopt;
} catch (const std::bad_alloc&) {

    return std::nullopt;
}

Result<PagedTableCursor::DenseBigintStep>
PagedTableCursor::next_dense_bigints(std::span<std::int64_t> output, const DenseBigintRange& range) {
    return read_dense_bigints(output, &range);
}

std::optional<PagedTableCursor::ConstructedRange>
PagedTableCursor::constructed_range(const DenseBigintRange& range,
                                    std::span<const std::size_t> requested) const noexcept {
    if (!impl_ || !impl_->fresh() || impl_->rewound || !impl_->file ||
        !impl_->file->owns_epoch_owner(impl_->epoch)) {
        return std::nullopt;
    }
    const auto lanes = impl_->range_lanes(range.column, requested);
    if (!lanes) {
        return std::nullopt;
    }
    const auto extent = impl_->dense_range_extent(lanes->mask);
    if (!extent) {
        return std::nullopt;
    }
    const auto& proof = *extent;
    const auto& table = impl_->table;
    const auto width = impl_->schema().columns.size();
    const auto rows = proof.rows;
    // Signed increasing keys have the same distance in the unsigned modular domain.
    const auto distance = [](std::int64_t lower, std::int64_t upper) {
        return static_cast<std::uint64_t>(upper) - static_cast<std::uint64_t>(lower);
    };
    if (!impl_->projected_bigints || !impl_->schema().primary_key_columns.empty() ||
        impl_->primary_column != range.column || width == 0 || width > Impl::kMaxRangeColumns || rows == 0 ||
        rows > kMaxRows || rows > kMaxCells / width || rows > impl_->limits.max_row_visits ||
        table.primary_index.is_null() || table.row_directory.is_null() ||
        (table.consolidated_rows != 0 && table.consolidated_rows != rows) ||
        table.segment_manifest.is_null() != (table.consolidated_rows == 0) || proof.first_row_id == 0 ||
        proof.first_row_id > table.row_id_high_water ||
        rows - 1 > table.row_id_high_water - proof.first_row_id || proof.first_key > proof.last_key ||
        distance(proof.first_key, proof.last_key) != rows - 1 || range.lower > range.upper ||
        distance(range.lower, range.upper) >= Impl::kMaxRangeRows) {
        return std::nullopt;
    }
    const auto row_bytes = width * kCatalogBigintCellBytes;
    if (row_bytes > impl_->row_budget() || impl_->schema_extent > kMaxCatalogBytes ||
        rows > (kMaxCatalogBytes - impl_->schema_extent) / row_bytes) {
        return std::nullopt;
    }
    if (impl_->construction) {
        // A canonical full directory has at most N nonempty leaves and fewer than N branches.
        // Record pages number at most N; segment requests are bounded per lane by the ordinary
        // tile replay allowance, conservatively counting the witness and manifest for each lane.
        const auto directory_reads = std::uint64_t{2} * rows;
        const auto available = impl_->limits.max_page_reads;
        if (directory_reads > available) {
            return std::nullopt;
        }
        const auto data_reads = table.consolidated_rows == 0
                                    ? std::uint64_t{rows}
                                    : paged::column_segment_unary_replay_page_bound(rows) * width;
        if (data_reads > available - directory_reads) {
            return std::nullopt;
        }
    }
    if (range.upper < proof.first_key || range.lower > proof.last_key) {
        return ConstructedRange{rows, 0, 0};
    }
    const auto first = distance(proof.first_key, std::max(range.lower, proof.first_key));
    const auto last = distance(proof.first_key, std::min(range.upper, proof.last_key));
    constexpr std::size_t kMinSourceRows = 256;
    constexpr std::size_t kMinRowsPerSelected = 4;
    if (rows < kMinSourceRows || last - first + 1 > rows / kMinRowsPerSelected) {
        return std::nullopt;
    }
    return ConstructedRange{rows, static_cast<std::size_t>(first), static_cast<std::size_t>(last + 1)};
}

std::optional<PagedTableCursor::DenseRangeRows>
PagedTableCursor::read_constructed_range(const DenseBigintRange& range, ConstructedRange selected,
                                         std::span<const std::size_t> requested) const try {
    if (constructed_range(range, requested) != selected || !impl_->file->anchor()) {
        return std::nullopt;
    }
    const auto lanes = *impl_->range_lanes(range.column, requested);
    const auto proof = *impl_->dense_range_extent(lanes.mask);
    const auto& table = impl_->table;
    const auto width = impl_->schema().columns.size();
    const auto& epoch = *impl_->epoch;
    constexpr std::uint64_t kMaxSpeculativeReads = std::uint64_t{1} << 16;
    auto allowance = std::min(impl_->limits.max_page_reads, kMaxSpeculativeReads);
    const auto admit = [&](paged::PageRef ref, std::size_t bytes) -> Result<void> {
        if (!impl_->content_page(ref) || bytes != paged::kPageBytes) {
            return corrupt("paged constructed range page escapes its owner");
        }
        if (allowance == 0) {
            return limit("paged constructed range exceeds its read allowance");
        }
        --allowance;
        return {};
    };
    const PagedCatalogPageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                            std::span<std::byte> bytes) -> Result<void> {
        if (auto admitted = admit(ref, bytes.size()); !admitted) {
            return admitted;
        }
        return impl_->file->read_snapshot_page(epoch, ref, kind, bytes);
    };
    const RecordPageReader record_page = [&](paged::PageRef ref,
                                             paged::PageImage& bytes) -> Result<paged::RowPageView> {
        if (auto admitted = admit(ref, bytes.size()); !admitted) {
            return std::unexpected(admitted.error());
        }
        return impl_->file->read_snapshot_row_page(epoch, ref, table.table_id, table.schema_version, bytes);
    };
    DenseRangeRows rows{lanes.width, {}};
    rows.cells.reserve((selected.end - selected.begin) * lanes.width);
    if (selected.begin == selected.end) {
        return rows;
    }
    TableRecordReader records(epoch.anchor().identity, read, record_page);
    std::optional<paged::ColumnSegmentReader> segment;
    if (table.consolidated_rows != 0) {
        auto opened = paged::ColumnSegmentReader::open(epoch.anchor(), table, impl_->schema().columns, read);
        if (!opened) {
            return std::nullopt;
        }
        segment.emplace(std::move(*opened));
        if (lanes.width != width && !segment->prepare_dense_range_projection(lanes.values(), range.column)) {
            return std::nullopt;
        }
    }
    auto directory = paged::RowDirectoryCursor::open_native(impl_->epoch, table, *impl_->file, admit,
                                                            {allowance, selected.end - selected.begin});
    if (!directory) {
        return std::nullopt;
    }
    const auto positioned = directory->seek_exact(proof.first_row_id + selected.begin);
    if (!positioned || !*positioned) {
        return std::nullopt;
    }
    std::array<std::int64_t, Impl::kMaxRangeColumns> scratch{};
    const auto values = std::span{scratch}.first(lanes.width);
    for (auto ordinal = selected.begin; ordinal < selected.end; ++ordinal) {
        const auto id = proof.first_row_id + ordinal;
        const auto entry = directory->next();
        if (!entry || !*entry || (**entry).row_id != id ||
            (impl_->construction && (**entry).version != table.revision)) {
            return std::nullopt;
        }
        if (segment) {
            const auto* location = std::get_if<paged::SegmentRowLocation>(&(**entry).location);
            if (!location || location->ordinal != ordinal || location->segment != segment->segment_id()) {
                return std::nullopt;
            }
            if (lanes.width == width) {
                const auto copied = segment->copy_dense_row(**entry, values, nullptr);
                if (!copied || !*copied) {
                    return std::nullopt;
                }
            } else {
                if (auto copied = segment->copy_projected_dense_range_row(**entry, values, range);
                    !copied || !*copied) {
                    return std::nullopt;
                }
            }
        } else {
            const auto* location = std::get_if<paged::RowRecordLocation>(&(**entry).location);
            if (!location) {
                return std::nullopt;
            }
            const auto record = records.record(**entry, *location);
            if (!record) {
                return std::nullopt;
            }
            const auto inline_values =
                lanes.width == width
                    ? paged::decode_inline_bigint_row(record->bytes, values, impl_->row_budget())
                    : paged::decode_inline_bigint_projection(record->bytes, width, lanes.values(), values,
                                                             impl_->row_budget());
            if (!inline_values) {
                auto row = records.decode(*record, location->page, table.table_id, impl_->schema().columns,
                                          impl_->row_budget());
                if (!row || row->values.size() != width ||
                    !std::ranges::all_of(row->values, [](const Value& value) {
                        return std::holds_alternative<std::int64_t>(value);
                    })) {
                    return std::nullopt;
                }
                for (std::size_t lane = 0; lane < lanes.width; ++lane) {
                    values[lane] = std::get<std::int64_t>(row->values[lanes.ordinals[lane]]);
                }
            }
        }
        if (values[lanes.key] != proof.first_key + static_cast<std::int64_t>(ordinal)) {
            return std::nullopt;
        }
        rows.cells.insert(rows.cells.end(), values.begin(), values.end());
    }
    return rows;
} catch (const std::bad_alloc&) {

    return std::nullopt;
}

Result<PagedTableCursor::DenseBigintStep>
PagedTableCursor::read_dense_bigints(std::span<std::int64_t> output, const DenseBigintRange* range,
                                     std::optional<paged::CheckedInlineBigintStream>* borrowed,
                                     paged::RowDirectoryEntry* entry, bool validate_only) try {
    assert(!range || !borrowed);
    assert(!validate_only || (entry && !range && !borrowed));
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    if (impl_->state == Impl::State::ended) {
        return DenseBigintStep::end;
    }
    if (!impl_->projected_bigints || impl_->projection || output.size() != impl_->schema().columns.size() ||
        (range && range->column >= output.size())) {
        return paged::page_error(ErrorCode::invalid_argument,
                                 "paged dense BIGINT row differs from the cursor schema");
    }
    if (!range) {
        impl_->range_observation.reset();
    } else if (impl_->fresh()) {
        impl_->begin_range_observation(range->column);
    }
    auto next = impl_->advance_dense_bigints(output, range, borrowed, entry, validate_only);
    if (!next) {
        impl_->finish(Impl::State::rejected);
    } else if (*next == DenseBigintStep::end) {
        impl_->finish_range_observation();
        impl_->finish(Impl::State::ended);
    }
    return next;
} catch (const std::bad_alloc&) {

    impl_->finish(Impl::State::rejected);
    return limit("cannot allocate paged table row");
}

void PagedTableCursor::observe_text_order(std::size_t column) noexcept {
    if (impl_) {
        impl_->begin_text_order_observation(column);
    }
}

std::optional<PagedTableCursor::CheckedTextRange>
PagedTableCursor::read_observed_text_range(std::size_t column, const TextRange& range) const try {
    using Proof = PagedTableBindingCache::Entry::ObservedTextRange;
    constexpr std::size_t kMaxSelected = 128;
    constexpr std::size_t kMaxCandidateBytes = 1024 * 1024;
    constexpr std::size_t kMinSourceRows = 256;
    constexpr std::size_t kMinRowsPerSelected = 4;
    if (!impl_ || !impl_->fresh() || impl_->rewound || impl_->projection || !impl_->file ||
        !impl_->file->owns_epoch_owner(impl_->epoch) || !impl_->retained_binding ||
        impl_->primary_column != column || range.lower.size() > Proof::kKeyBytes ||
        range.upper.size() > Proof::kKeyBytes) {
        return std::nullopt;
    }
    const auto& binding = *impl_->retained_binding;
    const auto& observed = binding.observed_text_range;
    const auto& table = impl_->table;
    if (!observed || binding.table != table || binding.epoch.owner_before(impl_->epoch) ||
        impl_->epoch.owner_before(binding.epoch) || binding.epoch.lock().get() != impl_->epoch.get() ||
        !impl_->file->anchor() || observed->rows < kMinSourceRows || observed->rows > kMaxRows ||
        observed->rows < table.consolidated_rows || observed->page_reads > impl_->limits.max_page_reads ||
        observed->visit_allowance > impl_->limits.max_row_visits ||
        observed->row_budget > impl_->row_budget() || observed->first_row_id == 0 ||
        observed->first_row_id > table.row_id_high_water ||
        observed->rows - 1 > table.row_id_high_water - observed->first_row_id ||
        !table.segment_manifest.is_null() || table.primary_index.is_null()) {
        return std::nullopt;
    }
    const auto& proof = *observed;
    const auto& schema = impl_->schema();
    const auto& epoch = *impl_->epoch;
    constexpr std::uint64_t kMaxSpeculativeReads = std::uint64_t{1} << 12;
    auto allowance = std::min(impl_->limits.max_page_reads, kMaxSpeculativeReads);
    const auto admit = [&](paged::PageRef ref, std::size_t bytes) -> Result<void> {
        if (!impl_->content_page(ref) || bytes != paged::kPageBytes) {
            return corrupt("paged observed TEXT range page escapes its owner");
        }
        if (allowance == 0) {
            return limit("paged observed TEXT range exceeds its read allowance");
        }
        --allowance;
        return {};
    };
    const PagedCatalogPageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                            std::span<std::byte> bytes) -> Result<void> {
        if (auto admitted = admit(ref, bytes.size()); !admitted) {
            return admitted;
        }
        return impl_->file->read_snapshot_page(epoch, ref, kind, bytes);
    };
    auto* memo = impl_->point_pages.get();
    PagedTableBindingCache::PointPages::IndexObservation observation(memo, impl_->retained_binding,
                                                                     impl_->epoch);
    const paged::PrimaryIndexBinding index_binding{table.table_id, table.schema_version, SqlType::text,
                                                   static_cast<std::uint32_t>(column)};
    const auto open = [&](paged::PageRef ref, paged::PageImage& scratch,
                          const paged::PrimaryIndexPageReader& reader) -> Result<paged::PrimaryIndexView> {
        if (auto admitted = admit(ref, scratch.size()); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        return memo ? memo->read_index(*impl_->file, epoch, ref, index_binding, scratch, reader)
                    : impl_->file->read_snapshot_primary_index(epoch, ref, index_binding, scratch, reader);
    };
    const paged::PrimaryIndexNodeReader open_index = std::cref(open);
    const RecordPageReader record_page = [&](paged::PageRef ref,
                                             paged::PageImage& bytes) -> Result<paged::RowPageView> {
        if (auto admitted = admit(ref, bytes.size()); !admitted) {
            return std::unexpected(admitted.error());
        }
        return impl_->file->read_snapshot_row_page(epoch, ref, table.table_id, table.schema_version, bytes);
    };
    TableRecordReader records(epoch.anchor().identity, read, record_page);
    const auto read_row = [&](const paged::RowDirectoryEntry& entry, std::uint64_t id,
                              std::size_t byte_budget) -> std::optional<Row> {
        const auto* location = std::get_if<paged::RowRecordLocation>(&entry.location);
        if (!location || entry.row_id != id) {
            return std::nullopt;
        }
        const auto record = records.record(entry, *location);
        if (!record) {
            return std::nullopt;
        }
        auto row = records.decode(*record, location->page, table.table_id, schema.columns,
                                  std::min(impl_->row_budget(), byte_budget));
        if (!row || row->values.size() != schema.columns.size()) {
            return std::nullopt;
        }
        const auto* key = std::get_if<std::string>(&row->values[column]);
        if (!key || key->size() >= Proof::kKeyBytes) {
            return std::nullopt;
        }
        return std::move(*row);
    };
    const auto key_at = [&](std::size_t ordinal) -> std::optional<Row> {
        assert(ordinal < proof.rows);
        const auto id = proof.first_row_id + ordinal;
        const auto entry = paged::lookup_row_directory(table.row_directory, epoch.anchor().identity,
                                                       table.table_id, id, read);
        return entry && *entry ? read_row(**entry, id, kMaxCandidateBytes) : std::nullopt;
    };
    // An exact index endpoint is only a hint until the authoritative checked row confirms it.
    const auto bound = [&](std::string_view endpoint, bool after_equal) -> std::optional<std::size_t> {
        if (endpoint <= proof.first.view()) {
            return static_cast<std::size_t>(after_equal && endpoint == proof.first.view());
        }
        if (endpoint >= proof.last.view()) {
            return proof.rows - static_cast<std::size_t>(!after_equal && endpoint == proof.last.view());
        }
        const auto indexed =
            paged::lookup_primary_index(table.primary_index, epoch.anchor().identity, index_binding,
                                        Value{std::string{endpoint}}, read, &open_index);
        if (!indexed) {
            return std::nullopt;
        }
        if (*indexed) {
            const auto id = **indexed;
            if (id < proof.first_row_id || id - proof.first_row_id >= proof.rows) {
                return std::nullopt;
            }
            const auto ordinal = static_cast<std::size_t>(id - proof.first_row_id);
            const auto row = key_at(ordinal);
            if (!row || std::get<std::string>(row->values[column]) != endpoint) {
                return std::nullopt;
            }
            return ordinal + static_cast<std::size_t>(after_equal);
        }
        std::size_t begin = 0;
        auto end = proof.rows;
        while (begin != end) {
            const auto middle = begin + (end - begin) / 2;
            const auto row = key_at(middle);
            if (!row) {
                return std::nullopt;
            }
            const auto order = std::string_view{std::get<std::string>(row->values[column])}.compare(endpoint);
            if (order < 0 || (after_equal && order == 0)) {
                begin = middle + 1;
            } else {
                end = middle;
            }
        }
        return begin;
    };
    CheckedTextRange result{proof.rows, {}};
    const auto begin = bound(range.lower, !range.lower_inclusive);
    const auto end = bound(range.upper, range.upper_inclusive);
    if (!begin || !end) {
        return std::nullopt;
    }
    if (*end <= *begin) {
        observation.accept();
        return result;
    }
    const auto count = *end - *begin;
    if (count > kMaxSelected || count > proof.rows / kMinRowsPerSelected) {
        return std::nullopt;
    }
    auto directory =
        paged::RowDirectoryCursor::open_native(impl_->epoch, table, *impl_->file, admit, {allowance, count});
    if (!directory) {
        return std::nullopt;
    }
    const auto positioned = directory->seek_exact(proof.first_row_id + *begin);
    if (!positioned || !*positioned) {
        return std::nullopt;
    }
    result.rows.reserve(count);
    std::size_t bytes = 0;
    for (auto ordinal = *begin; ordinal < *end; ++ordinal) {
        const auto id = proof.first_row_id + ordinal;
        const auto entry = directory->next();
        auto row = entry && *entry ? read_row(**entry, id, kMaxCandidateBytes - bytes) : std::nullopt;
        if (!row) {
            return std::nullopt;
        }
        const std::string_view key = std::get<std::string>(row->values[column]);
        if (key < range.lower || (!range.lower_inclusive && key == range.lower) || key > range.upper ||
            (!range.upper_inclusive && key == range.upper) ||
            (!result.rows.empty() &&
             std::string_view{std::get<std::string>(result.rows.back().values[column])} >= key)) {
            return std::nullopt;
        }
        const auto extent = measure_catalog_append(std::span<const Row>{&*row, 1}, bytes);
        if (!extent || *extent > kMaxCandidateBytes) {
            return std::nullopt;
        }
        bytes = *extent;
        result.rows.push_back(std::move(*row));
    }
    observation.accept();
    return result;
} catch (const std::bad_alloc&) {

    return std::nullopt;
}

bool PagedTableCursor::supports_inline_text(std::size_t column) const noexcept {
    return impl_ && impl_->inline_text && !impl_->projection && impl_->inline_text->supports(column);
}

Result<std::optional<PagedTableCursor::TextSelection>>
PagedTableCursor::next_inline_text(std::size_t column, const TextMatcher& matches) try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    if (impl_->state == Impl::State::ended) {
        return std::nullopt;
    }
    if (!supports_inline_text(column) || !matches) {
        return paged::page_error(ErrorCode::invalid_argument,
                                 "paged TEXT match requires a bound inline shape");
    }
    auto next = impl_->advance_inline_text(column, matches);
    if (!next) {
        impl_->finish(Impl::State::rejected);
    } else if (!*next) {
        impl_->finish_text_order_observation();
        impl_->finish(Impl::State::ended);
    }
    return next;
} catch (const std::bad_alloc&) {

    impl_->finish(Impl::State::rejected);
    return limit("cannot allocate paged table row");
}

Result<void> PagedTableCursor::prepare_projected_bigints(std::span<const std::size_t> ordinals,
                                                         BigintProjection mode) try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    if (!impl_->fresh() || impl_->projected_range || !supports_projected_bigints(mode)) {
        return paged::page_error(ErrorCode::invalid_argument,
                                 "paged BIGINT projection requires a fresh fixed-width cursor");
    }
    const auto width = impl_->schema().columns.size();
    if (ordinals.size() > width || (!ordinals.empty() && ordinals.back() >= width) ||
        std::ranges::adjacent_find(ordinals, std::ranges::greater_equal{}) != ordinals.end()) {
        return paged::page_error(ErrorCode::invalid_argument, "invalid paged BIGINT projection ordinals");
    }
    auto projection = std::vector<std::size_t>(ordinals.begin(), ordinals.end());
    std::optional<std::vector<std::int64_t>> inline_values;
    if (mode == BigintProjection::include_row_records && width <= paged::kMaxInlineBigintRowColumns) {
        inline_values.emplace(ordinals.size());
    }
    impl_->projection.emplace(std::move(projection));
    impl_->projected_inline_values = std::move(inline_values);
    return {};
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged BIGINT projection");
}

void PagedTableCursor::observe_projected_bigint_order(std::size_t column) noexcept {
    if (impl_ && impl_->projection) {
        impl_->begin_range_observation(column);
    }
}

Result<std::optional<Row>> PagedTableCursor::next_projected_bigints() {
    Row row;
    return next_projected_bigints_into(row).transform(
        [&](bool next) { return next ? std::optional{std::move(row)} : std::nullopt; });
}

Result<bool> PagedTableCursor::next_projected_bigints_into(Row& result) {
    return read_projected(result);
}

Result<bool> PagedTableCursor::next_projected_bigint_into(std::int64_t& result) {
    return read_projected(result);
}

Result<void> PagedTableCursor::prepare_projected_dense_range(const DenseBigintRange& range) {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    // Sequential visitation never sizes an allocation or skips a locator from the key span.
    if (!impl_->fresh() || !impl_->projection || impl_->projected_range || range.lower > range.upper) {
        return paged::page_error(ErrorCode::invalid_argument,
                                 "paged dense range requires a fresh projection");
    }
    const auto lanes = impl_->range_lanes(range.column);
    if (!lanes || impl_->primary_column != range.column || !impl_->schema().primary_key_columns.empty()) {
        return paged::page_error(ErrorCode::invalid_argument,
                                 "paged dense range differs from its primary binding");
    }
    impl_->projected_range.emplace(Impl::ProjectedRange{range, lanes->key});
    impl_->begin_range_observation(range.column);
    return {};
}

Result<PagedTableCursor::DenseBigintStep>
PagedTableCursor::next_projected_dense_range(std::span<std::int64_t> output) try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    if (impl_->state == Impl::State::ended) {
        return DenseBigintStep::end;
    }
    if (!impl_->projected_range || output.size() != impl_->projection->size()) {
        return paged::page_error(ErrorCode::invalid_argument,
                                 "paged dense range differs from its prepared projection");
    }
    auto next = impl_->advance_projected_dense_range(output);
    if (!next) {
        impl_->finish(Impl::State::rejected);
    } else if (*next == DenseBigintStep::end) {
        impl_->finish_range_observation();
        impl_->finish(Impl::State::ended);
    }
    return next;
} catch (const std::bad_alloc&) {

    impl_->finish(Impl::State::rejected);
    return limit("cannot allocate paged table row");
}

template <typename Output>
    requires(std::same_as<Output, Row> || std::same_as<Output, std::int64_t>)
Result<bool> PagedTableCursor::read_projected(Output& result) try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    if (impl_->state == Impl::State::ended) {
        return false;
    }
    if (!impl_->projection || impl_->projected_range) {
        return paged::page_error(ErrorCode::invalid_argument, "paged BIGINT projection was not prepared");
    }
    if constexpr (std::same_as<Output, std::int64_t>) {
        if (impl_->projection->size() != 1) {
            return paged::page_error(ErrorCode::invalid_argument,
                                     "paged BIGINT unary projection requires one lane");
        }
    }
    auto next = impl_->advance_projected(result);
    if (!next) {
        impl_->finish(Impl::State::rejected);
    } else if (!*next) {
        impl_->projected_scan_completed = impl_->projected_scan_rows == impl_->rows;
        impl_->finish_range_observation();
        impl_->finish(Impl::State::ended);
    } else {
        ++impl_->projected_scan_rows;
    }
    return next;
} catch (const std::bad_alloc&) {

    impl_->finish(Impl::State::rejected);
    return limit("cannot allocate paged BIGINT projected row");
}

bool PagedTableCursor::completed_projected_replay_fits() const noexcept {
    if (!impl_ || !impl_->projected_scan_completed || impl_->state != Impl::State::ended || impl_->rewound ||
        !impl_->projection || impl_->projection->size() != 1 || !impl_->file ||
        !impl_->file->owns_epoch_owner(impl_->epoch)) {
        return false;
    }
    const auto remaining = impl_->limits.max_page_reads;
    assert(remaining <= impl_->initial_page_reads);
    const auto reached = impl_->initial_page_reads - remaining;
    // The full first pass bounds directory and record reads. Bound segment requests separately
    // because the retained nested frames can have a different miss sequence on replay.
    return reached <= remaining && paged::column_segment_unary_replay_page_bound(
                                       impl_->table.consolidated_rows) <= remaining - reached;
}

Result<std::size_t> PagedTableCursor::count() try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    if (!impl_->fresh()) {
        return paged::page_error(ErrorCode::invalid_argument, "paged table count requires a fresh cursor");
    }
    auto count = impl_->count_live_rows();
    impl_->finish(count ? Impl::State::ended : Impl::State::rejected);
    return count;
} catch (const std::bad_alloc&) {

    impl_->finish(Impl::State::rejected);
    return limit("cannot allocate paged table count");
}

std::optional<PagedTableCursor::CountAdmission> PagedTableCursor::terminal_count_admission() const {
    if (!impl_ || !impl_->fresh() || impl_->rewound || impl_->projection || !impl_->file ||
        !impl_->file->owns_epoch_owner(impl_->epoch) || !impl_->file->anchor()) {
        return std::nullopt;
    }
    return CountAdmission{impl_->epoch, impl_->limits.max_page_reads, impl_->limits.max_row_visits};
}

std::optional<std::size_t> PagedTableCursor::terminal_constructed_count() const {
    const auto admission = terminal_count_admission();
    if (!admission || !impl_->construction) {
        return std::nullopt;
    }
    const auto& proof = *impl_->construction;
    const auto width = impl_->schema().columns.size();
    if (proof.table != impl_->table || proof.width != width || width == 0 || proof.rows == 0 ||
        proof.rows > kMaxRows || proof.rows > kMaxCells / width ||
        proof.rows > impl_->limits.max_row_visits) {
        return std::nullopt;
    }
    // At most N nonempty leaves, fewer than N branches and one segment manifest.
    // The full canonical construction has no tombstones and checks each locator's placement.
    static_assert(kMaxRows <= std::numeric_limits<std::uint64_t>::max() / 2);
    if (2 * static_cast<std::uint64_t>(proof.rows) > admission->page_reads) {
        return std::nullopt;
    }
    return proof.rows;
}

Result<void> PagedTableCursor::rewind() {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    impl_->rewound = true;
    auto restarted = impl_->rewind();
    if (!restarted) {
        impl_->finish(Impl::State::rejected);
    }
    return restarted;
}

std::optional<std::size_t> PagedTableCursor::indexed_primary_column() const noexcept {
    return impl_ ? impl_->indexed_primary_column() : std::nullopt;
}

bool PagedTableCursor::has_checked_pair_construction(const paged::TableDescriptor& expected,
                                                     std::size_t rows) const noexcept {
    return impl_ && impl_->has_checked_pair_construction(expected, rows);
}

bool PagedTableCursor::has_checked_pair_relation(const paged::TableDescriptor& expected,
                                                 std::size_t rows) const noexcept {
    if (has_checked_pair_construction(expected, rows)) {
        return true;
    }
    return impl_ && rows != 0 && impl_->file && impl_->file->owns_epoch_owner(impl_->epoch) &&
           impl_->table == expected && impl_->pair_census &&
           impl_->pair_census->audited_rows(impl_->epoch, expected, impl_->schema().columns.size()) == rows;
}

bool PagedTableCursor::has_bigint_pair_index() const noexcept {
    return impl_ && impl_->indexed_pair().has_value();
}

Result<std::optional<Row>> PagedTableCursor::find_bigint_pair(std::array<std::int64_t, 2> key) {
    return seek_bigint_pair(key, false);
}

Result<std::optional<Row>> PagedTableCursor::find_bigint_pair_terminal(std::array<std::int64_t, 2> key) && {
    auto source = std::move(*this);
    return source.seek_bigint_pair(key, true);
}

Result<std::optional<Row>> PagedTableCursor::seek_bigint_pair(std::array<std::int64_t, 2> key,
                                                              bool terminal) try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    const auto binding = impl_->indexed_pair();
    if (!binding) {
        return paged::page_error(ErrorCode::invalid_argument, "paged tuple lookup requires a fresh index");
    }
    auto row = impl_->find_pair(*binding, key, terminal);
    impl_->finish(row ? Impl::State::ended : Impl::State::rejected);
    return row;
} catch (const std::bad_alloc&) {

    impl_->finish(Impl::State::rejected);
    return limit("cannot allocate paged table point lookup");
}

Result<std::optional<Row>> PagedTableCursor::find_primary(const Value& key) {
    return seek_primary(key, nullptr, nullptr);
}

Result<std::optional<Row>> PagedTableCursor::find_primary(const Value& key, const PagedTextPrimaryGaps& gaps,
                                                          std::optional<PagedTextPrimaryGap>& learned) && {
    auto source = std::move(*this);
    learned.reset();
    return source.seek_primary(key, &gaps, &learned);
}

Result<std::optional<Row>> PagedTableCursor::seek_primary(const Value& key, const PagedTextPrimaryGaps* gaps,
                                                          std::optional<PagedTextPrimaryGap>* learned) try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return paged::page_error(ErrorCode::closed, "paged table cursor is closed");
    }
    const auto column = impl_->indexed_primary_column();
    if (!column || (impl_->schema().columns[*column].type == SqlType::bigint
                        ? !std::holds_alternative<std::int64_t>(key)
                        : !std::holds_alternative<std::string>(key))) {
        return paged::page_error(ErrorCode::invalid_argument,
                                 "paged table point lookup requires a fresh index and a matching key type");
    }
    auto row = impl_->find_primary(*column, key, gaps, learned);
    impl_->finish(row ? Impl::State::ended : Impl::State::rejected);
    return row;
} catch (const std::bad_alloc&) {

    impl_->finish(Impl::State::rejected);
    return limit("cannot allocate paged table point lookup");
}

/// Verifies a retained catalog through the caller's page reader and visitor.
[[nodiscard]] Result<PagedCatalogSummary>
read_paged_catalog(const paged::Anchor& anchor, const paged::RootSet& roots, PagedCatalogReadLimits limits,
                   const PagedCatalogPageReader& reader, const PagedCatalogVisitor& visitor) try {
    if (!reader) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "missing paged catalog page reader"});
    }
    const auto scan = std::make_unique<CatalogScan>(anchor, limits, std::cref(reader), visitor);
    if (auto scanned = scan->run(roots); !scanned) {
        return std::unexpected(std::move(scanned.error()));
    }
    return scan->summary();
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged catalog verification state");
}

[[nodiscard]] Result<PagedCatalogSummary> read_paged_catalog(const paged::File& file,
                                                             PagedCatalogReadLimits limits,
                                                             const PagedCatalogVisitor& visitor) {
    return scan_file(file, limits, visitor);
}

[[nodiscard]] Result<PagedCatalogSummary> read_paged_consolidation_rows(const storage::paged::File& file,
                                                                        PagedCatalogReadLimits limits,
                                                                        const PagedCatalogVisitor& visitor) {
    return scan_file(file, limits, visitor, nullptr, nullptr, nullptr, NativeVisit::consolidation);
}

[[nodiscard]] Result<PagedCatalogMetadata> read_paged_catalog_metadata(const paged::File& file,
                                                                       PagedCatalogReadLimits limits) {
    PagedCatalogMetadata metadata;
    const auto summary = scan_file(file, limits, {}, &metadata.tables);
    if (!summary) {
        return std::unexpected(summary.error());
    }
    metadata.table_id_high_water = summary->table_id_high_water;
    return metadata;
}

[[nodiscard]] Result<PagedCatalogMetadata> read_paged_catalog_metadata(const paged::File& file,
                                                                       const paged::RootEpoch& snapshot,
                                                                       PagedCatalogReadLimits limits) {
    PagedCatalogMetadata metadata;
    const auto summary = scan_retained(file, snapshot, limits, {}, &metadata.tables);
    if (!summary) {
        return std::unexpected(summary.error());
    }
    metadata.table_id_high_water = summary->table_id_high_water;
    return metadata;
}

namespace {

constexpr PagedCatalogReadLimits kSqlRecoveryReadLimits{
    .max_tables = kMaxTables,
    .schema_bytes = kMaxCatalogBytes,
    .row_bytes = kMaxCatalogBytes + paged::kMaxRowValueStreamBytes,
};

[[nodiscard]] Result<CatalogState> finish_recovery(CatalogRecovery& recovery) {
    auto extent = validate_recovered_catalog(recovery.catalog);
    if (!extent) {
        return std::unexpected(std::move(extent.error()));
    }
    recovery.catalog.canonical_catalog_extent = *extent;
    return std::move(recovery.catalog);
}

template <typename Scan>
    requires std::invocable<const Scan&, const PagedCatalogVisitor&, const FixedBigintVisitor&>
[[nodiscard]] Result<PagedCatalogExtent> measure_catalog_stream(const paged::Anchor& anchor, const Scan& scan,
                                                                std::uint64_t* measured_pages = nullptr) try {
    PagedCatalogExtent extent{.anchor = anchor, .bytes = kCatalogEnvelopeBytes, .cells = 0, .tables = {}};
    std::size_t width = 0;
    std::size_t rows = 0;
    const auto admit_row = [&]() -> Result<void> {
        if (rows == kMaxRows || width > kMaxCells - extent.cells) {
            return limit("paged catalog exceeds its row or cell budget");
        }
        return {};
    };
    const auto settle_row = [&](std::size_t bytes) {
        extent.bytes = bytes;
        extent.cells += width;
        ++rows;
    };
    const auto fixed_row = [&]() -> Result<void> {
        if (auto admitted = admit_row(); !admitted) {
            return admitted;
        }
        if (width > (kMaxCatalogBytes - extent.bytes) / kCatalogBigintCellBytes) {
            return limit("catalog resident data exceeds 320 MiB limit");
        }
        settle_row(extent.bytes + width * kCatalogBigintCellBytes);
        return {};
    };
    const auto fixed_batch = [&](std::size_t count) noexcept {
        assert(width != 0 && width <= kMaxColumns);
        static_assert(kMaxColumns <= std::numeric_limits<std::size_t>::max() / kCatalogBigintCellBytes);
        const auto bytes = width * kCatalogBigintCellBytes;
        count = std::min({count, kMaxRows - rows, (kMaxCells - extent.cells) / width,
                          (kMaxCatalogBytes - extent.bytes) / bytes});
        extent.bytes += count * bytes;
        extent.cells += count * width;
        rows += count;
        return count;
    };
    const FixedBigintVisitor fixed_bigint_row{std::cref(fixed_row), std::cref(fixed_batch)};
    const PagedCatalogVisitor visitor{
        .table = [&](const paged::TableDescriptor& table,
                     const paged::SchemaDefinition& schema) -> Result<void> {
            width = schema.columns.size();
            rows = 0;
            if (width == 0 || width > kMaxColumns) {
                return corrupt("paged catalog row width differs from its schema");
            }
            if (table.consolidated_rows > kMaxRows ||
                table.consolidated_rows > (kMaxCells - extent.cells) / width) {
                return limit("paged consolidated prefix exceeds its row or cell budget");
            }
            const auto header =
                measure_catalog_table_header(schema.table_name, schema.columns, schema.primary_key_columns);
            if (!header) {
                return std::unexpected(header.error());
            }
            if (*header > kMaxCatalogBytes - extent.bytes) {
                return limit("catalog resident data exceeds 320 MiB limit");
            }
            extent.bytes += *header;
            return {};
        },
        .row = [&](const paged::TableDescriptor&, std::uint64_t, std::uint64_t,
                   const Row& row) -> Result<void> {
            if (row.values.size() != width) {
                return corrupt("paged catalog row width differs from its schema");
            }
            if (auto admitted = admit_row(); !admitted) {
                return admitted;
            }
            const auto bytes = measure_catalog_append(std::span<const Row>{&row, 1}, extent.bytes);
            if (!bytes) {
                return std::unexpected(bytes.error());
            }
            settle_row(*bytes);
            return {};
        },
        .finish_table = [&](const paged::TableDescriptor& table,
                            const PagedCatalogTableSummary& summary) -> Result<void> {
            if (rows != summary.live_rows || rows < table.consolidated_rows) {
                return corrupt("paged consolidated prefix exceeds its live rows");
            }
            extent.tables.push_back({table.table_id, rows, extent.cells, extent.bytes,
                                     summary.ordered_composite_keys,
                                     summary.counted_directory ? table.row_directory : paged::PageRef{}});
            return {};
        }};
    auto scanned = scan(visitor, fixed_bigint_row);
    if (!scanned) {
        return std::unexpected(std::move(scanned.error()));
    }
    if (measured_pages) {
        *measured_pages = scanned->page_reads;
    }
    return extent;
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged catalog measurement");
}

} // namespace

Result<PagedCatalogExtent> measure_paged_catalog(const paged::File& file, std::uint64_t page_read_limit) {
    const auto anchor = file.anchor();
    if (!anchor) {
        return std::unexpected(anchor.error());
    }
    auto limits = kSqlRecoveryReadLimits;
    limits.max_page_reads = std::min(page_read_limit, kCurrentCatalogPageLimit);
    limits.verify_ordered_composite_keys = true;
    auto result = measure_catalog_stream(
        *anchor, [&](const PagedCatalogVisitor& visitor, const FixedBigintVisitor& fixed) {
            return scan_file(file, limits, visitor, nullptr, nullptr, &fixed);
        });
    if (!result) {
        return result;
    }
    const auto retained = file.anchor();
    if (!retained) {
        return std::unexpected(retained.error());
    }
    if (*retained != result->anchor) {
        return paged::page_error(ErrorCode::conflict, "paged catalog snapshot changed during verification");
    }
    return result;
}

Result<PagedCatalogExtent> measure_paged_catalog(const paged::File& file, const paged::RootEpoch& snapshot,
                                                 std::uint64_t page_read_limit,
                                                 std::uint64_t* measured_pages) {
    auto limits = kSqlRecoveryReadLimits;
    limits.max_page_reads = page_read_limit;
    limits.defer_composite_keys = true;
    return measure_catalog_stream(
        snapshot.anchor(),
        [&](const PagedCatalogVisitor& visitor, const FixedBigintVisitor& fixed) {
            return scan_retained(file, snapshot, limits, visitor, nullptr, &fixed);
        },
        measured_pages);
}

Result<void> PagedTableBindingCache::CurrentAudit::inspect(const paged::File& file) try {
    checked_.reset();
    const auto owner = file.published_epoch_for_writer();
    if (!owner || !file.owns_epoch_owner(owner)) {
        return paged::page_error(ErrorCode::invalid_argument,
                                 "catalog audit needs the exact published owner");
    }
    CatalogRecovery recovery;
    PairCensus::Relations relations{};
    bool collect_relations = static_cast<bool>(census_);
    std::size_t prior_bytes = 0;
    std::size_t width = 0;
    bool indexed_pair = false;
    std::optional<PagedCatalogExtent> extent{PagedCatalogExtent{
        .anchor = owner->anchor(), .bytes = kCatalogEnvelopeBytes, .cells = 0, .tables = {}}};
    const PagedCatalogVisitor visitor{
        .table = [&](const paged::TableDescriptor& table,
                     const paged::SchemaDefinition& schema) -> Result<void> {
            width = schema.columns.size();
            indexed_pair = !table.primary_index.is_null() &&
                           paged::bigint_pair_index_binding(table.table_id, table.schema_version,
                                                            schema.columns, schema.primary_key_columns)
                               .has_value();
            prior_bytes = recovery.charged_bytes();
            // The ordinary SQL admission rejects unindexed compound keys before direct accounting.
            if (extent && !schema.primary_key_columns.empty() && !indexed_pair) {
                extent.reset();
            }
            if (extent) {
                const auto header = measure_catalog_table_header(schema.table_name, schema.columns,
                                                                 schema.primary_key_columns);
                if (header && *header <= kMaxCatalogBytes - extent->bytes) {
                    extent->bytes += *header;
                } else {
                    extent.reset();
                }
            }
            return {};
        },
        .row = {},
        .finish_table = [&](const paged::TableDescriptor& table,
                            const PagedCatalogTableSummary& summary) -> Result<void> {
            const auto count = static_cast<std::size_t>(summary.live_rows);
            if (collect_relations && indexed_pair && relations.size() < kMaxTables &&
                recovery.only_inline_bigints() && summary.live_rows != 0 &&
                summary.primary_keys == summary.live_rows && summary.tombstones == 0 &&
                table.row_id_high_water == summary.live_rows) {
                try {
                    relations.push_back({table, count, width});
                } catch (const std::bad_alloc&) {
                    // A missing hint cannot change the mandatory audit or its first failure.
                    collect_relations = false;
                }
            }
            if (extent) {
                const auto row_bytes = recovery.charged_bytes() - prior_bytes;
                if (row_bytes > kMaxCatalogBytes - extent->bytes) {
                    extent.reset();
                } else {
                    extent->bytes += row_bytes;
                    extent->cells = recovery.charged_cells();
                    extent->tables.push_back(
                        {table.table_id, count, extent->cells, extent->bytes, false,
                         summary.counted_directory ? table.row_directory : paged::PageRef{}});
                }
            }
            return {};
        }};
    const auto scanned = scan_file(file, kSqlRecoveryReadLimits, visitor, nullptr, &recovery);
    if (!scanned) {
        return std::unexpected(scanned.error());
    }
    const auto canonical = validate_recovered_catalog(recovery.catalog);
    if (!canonical) {
        return std::unexpected(canonical.error());
    }
    if (recovery.catalog.generation != owner->anchor().generation ||
        owner.get() != file.published_epoch_for_writer().get()) {
        return paged::page_error(ErrorCode::conflict, "catalog owner changed during audit");
    }
    if (collect_relations) {
        std::ranges::sort(relations, {}, PairCensus::identity);
        relations_ = std::move(relations);
    } else {
        census_.reset();
    }
    if (extent && (extent->bytes != *canonical || scanned->page_reads > kCurrentCatalogPageLimit ||
                   extent->tables.size() != scanned->tables)) {
        extent.reset();
    }
    extent_ = std::move(extent);
    checked_ = owner;
    return {};
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged catalog audit");
}

Result<std::optional<PagedCatalogExtent>>
PagedTableBindingCache::CurrentAudit::publish(const paged::File& file) && {
    const auto owner = std::move(checked_);
    if (!owner || owner.get() != file.published_epoch_for_writer().get() || !file.owns_epoch_owner(owner)) {
        return paged::page_error(ErrorCode::conflict, "catalog owner changed before audit publication");
    }
    if (census_) {
        census_->publish_audit(owner, std::move(relations_));
    }
    return std::move(extent_);
}

Result<CatalogState> recover_paged_catalog(const paged::File& file) try {
    CatalogRecovery recovery;
    auto scanned = scan_file(file, kSqlRecoveryReadLimits, {}, nullptr, &recovery);
    if (!scanned) {
        return std::unexpected(std::move(scanned.error()));
    }
    return finish_recovery(recovery);
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged SQL catalog recovery");
}

Result<CatalogState> recover_paged_catalog(const paged::File& file, const paged::RootEpoch& snapshot) try {
    const auto reader = [&file, &snapshot](paged::PageRef ref, paged::PageKind kind,
                                           std::span<std::byte> bytes) {
        return file.read_snapshot_page(snapshot, ref, kind, bytes);
    };
    CatalogRecovery recovery;
    recovery.catalog.generation = snapshot.anchor().generation;
    const PagedCatalogVisitor visitor;
    const auto scan = std::make_unique<CatalogScan>(snapshot.anchor(), kSqlRecoveryReadLimits, reader,
                                                    visitor, nullptr, &recovery, &file, &snapshot);
    if (auto scanned = scan->run(snapshot.roots()); !scanned) {
        return std::unexpected(std::move(scanned.error()));
    }
    return finish_recovery(recovery);
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged SQL catalog recovery");
}

} // namespace glifistore::detail
