// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"

#include "catalog/catalog_validation.hpp"
#include "catalog/paged_catalog_identity.hpp"
#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/rows.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <compare>
#include <functional>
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
    if (anchor.identity == paged::Identity{} || anchor.high_water > paged::kMaxPageId ||
        roots.generation != anchor.generation || roots.high_water != anchor.high_water) {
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

    /// Append the already validated signed cells without boxing or recounting tags.
    [[nodiscard]] Result<void> add_bigint_row(std::uint64_t id, std::span<const std::int64_t> row) {
        const auto width = row.size();
        if (auto admitted = check_shape(width); !admitted) {
            return admitted;
        }
        if (width > (kMaxCatalogBytes - bytes_) / kCatalogBigintCellBytes) {
            return limit("catalog resident data exceeds 320 MiB limit");
        }
        if (auto recorded = record_row(id, width, bytes_ + width * kCatalogBigintCellBytes); !recorded) {
            return recorded;
        }
        if (segment_ && row_count_ < segment_->row_count) {
            std::ranges::copy(row, native_tile_row(width).begin());
            settle_native_row(width);
        } else {
            table_->delta.append_bigints(row, width);
        }
        ++row_count_;
        return {};
    }

    [[nodiscard]] Result<void> finish_rows(const paged::TableDescriptor& descriptor) {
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
    std::size_t pending_rows_{};
    std::size_t row_count_{};
    std::size_t key_count_{};
    std::size_t cells_{};
    std::size_t bytes_{};
    bool ordered_base_key_ = true;
};

using RecordPageReader = std::function<Result<paged::RowPageView>(paged::PageRef, paged::PageImage&)>;

class TableScan {
  public:
    /// Binds a table scan to the admitted schema, page reader and visitor.
    TableScan(paged::Identity identity, const paged::TableDescriptor& table,
              const paged::SchemaDefinition& schema, const PagedCatalogReadLimits& limits,
              const PagedCatalogPageReader& reader, const RecordPageReader& record_reader,
              const PagedCatalogVisitor& visitor, CatalogRecovery* recovery) noexcept
        : identity_(identity), table_(table), schema_(schema), limits_(limits), read_(reader),
          read_record_page_(record_reader), visitor_(visitor), recovery_(recovery),
          inline_bigint_width_(recovery ? recovery->inline_bigint_width() : 0) {}

    [[nodiscard]] Result<PagedCatalogTableSummary> run();

  private:
    [[nodiscard]] Result<void> walk_directory(paged::PageRef ref, TreeEdge<std::uint64_t> edge,
                                              std::size_t depth,
                                              TreePages<paged::kMaxRowDirectoryHeight>& pages);
    [[nodiscard]] Result<void> verify_row(const paged::RowDirectoryEntry& entry);
    [[nodiscard]] Result<paged::RowRecordImage> record(const paged::RowDirectoryEntry& entry,
                                                       const paged::RowRecordLocation& location);
    [[nodiscard]] Result<void> read_overflow(paged::PageRef index, paged::OverflowOwner owner,
                                             std::span<std::byte> bytes) const;
    [[nodiscard]] Result<void> walk_index(paged::PageRef ref, TreeEdge<paged::PrimaryIndexKeyView> edge,
                                          std::size_t depth, TreePages<paged::kMaxPrimaryIndexHeight>& pages);
    [[nodiscard]] Result<void> check_index_node(const paged::PrimaryIndexView& node,
                                                const TreeEdge<paged::PrimaryIndexKeyView>& edge) const;

    paged::Identity identity_;
    const paged::TableDescriptor& table_;
    const paged::SchemaDefinition& schema_;
    const PagedCatalogReadLimits& limits_;
    const PagedCatalogPageReader& read_;
    const RecordPageReader& read_record_page_;
    const PagedCatalogVisitor& visitor_;
    CatalogRecovery* const recovery_;
    const std::size_t inline_bigint_width_;
    std::optional<std::size_t> key_column_;
    paged::PrimaryIndexBinding index_binding_{};
    PagedCatalogTableSummary counts_;
    std::uint64_t previous_row_{};
    paged::PageRef row_ref_;
    paged::PageImage row_image_;
    std::optional<paged::RowPageView> row_page_;
    std::array<std::int64_t, paged::kMaxInlineBigintRowColumns> bigint_row_;
};

/// Check key and index compatibility, scan any row directory and optionally verify the index count.
[[nodiscard]] Result<PagedCatalogTableSummary> TableScan::run() {
    if (!schema_.primary_key_columns.empty() && limits_.verify_primary_keys && !recovery_) {
        return std::unexpected(Error{ErrorCode::unsupported, "paged catalog reader needs a tuple index"});
    }
    const auto key = std::ranges::find(schema_.columns, true, &Column::primary_key);
    if (key != schema_.columns.end()) {
        key_column_ = static_cast<std::size_t>(key - schema_.columns.begin());
        index_binding_ = {table_.table_id, table_.schema_version, key->type,
                          static_cast<std::uint32_t>(*key_column_)};
    }
    if (!key_column_ && !table_.primary_index.is_null()) {
        return corrupt("paged table has a primary index without a key column");
    }
    if (!table_.segment_manifest.is_null()) {
        return std::unexpected(Error{ErrorCode::unsupported, "paged catalog reader needs a segment reader"});
    }
    if (!table_.row_directory.is_null()) {
        TreePages<paged::kMaxRowDirectoryHeight> pages;
        if (auto rows = walk_directory(table_.row_directory, {}, 0, pages); !rows) {
            return std::unexpected(std::move(rows.error()));
        }
    }
    if (key_column_ && table_.primary_index.is_null() != (counts_.live_rows == 0)) {
        return corrupt("paged table key index presence does not match its live rows");
    }
    if (recovery_) {
        if (auto done = recovery_->finish_rows(table_); !done) {
            return std::unexpected(std::move(done.error()));
        }
    }
    if (limits_.verify_primary_keys && !table_.primary_index.is_null()) {
        TreePages<paged::kMaxPrimaryIndexHeight> pages;
        if (auto index = walk_index(table_.primary_index, {}, 0, pages); !index) {
            return std::unexpected(std::move(index.error()));
        }
        if (counts_.primary_keys != counts_.live_rows) {
            return corrupt("paged table key count does not match its live rows");
        }
        if (recovery_) {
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
    if (node->height() == 0) {
        for (std::size_t index = 0; index < node->size(); ++index) {
            if (auto row = verify_row(*node->entry(index)); !row) {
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
        if (auto walked = walk_directory(child.page, child_edge, depth + 1, pages); !walked) {
            return walked;
        }
    }
    return {};
}

/// Checks the row locator, decodes its values and calls the visitor for a live row.
[[nodiscard]] Result<void> TableScan::verify_row(const paged::RowDirectoryEntry& entry) {
    if (entry.row_id <= previous_row_ || entry.row_id > table_.row_id_high_water ||
        entry.version > table_.revision) {
        return corrupt("paged directory row exceeds table identity or revision witnesses");
    }
    previous_row_ = entry.row_id;
    if (std::holds_alternative<paged::RowTombstone>(entry.location)) {
        ++counts_.tombstones;
        return {};
    }
    const auto* location = std::get_if<paged::RowRecordLocation>(&entry.location);
    if (!location) {
        return std::unexpected(Error{ErrorCode::unsupported, "paged catalog reader needs a segment reader"});
    }
    const auto image = record(entry, *location);
    if (!image) {
        return std::unexpected(image.error());
    }
    if (inline_bigint_width_ != 0) {
        const auto integers = std::span{bigint_row_}.first(inline_bigint_width_);
        if (paged::decode_inline_bigint_row(image->bytes, integers, limits_.row_bytes)) {
            ++counts_.live_rows;
            return recovery_->add_bigint_row(entry.row_id, integers);
        }
    }
    auto row = paged::decode_row_values(
        image->bytes, schema_.columns, location->page, table_.table_id, entry.row_id, limits_.row_bytes,
        [this](paged::PageRef index, paged::OverflowOwner owner, std::span<std::byte> output) {
            return read_overflow(index, owner, output);
        });
    if (!row) {
        return std::unexpected(row.error());
    }
    if (key_column_ && limits_.verify_primary_keys && !recovery_) {
        const auto found = paged::lookup_primary_index(table_.primary_index, identity_, index_binding_,
                                                       row->values[*key_column_], read_);
        if (!found) {
            return std::unexpected(found.error());
        }
        if (*found != entry.row_id) {
            return corrupt("paged primary key does not resolve to its live row");
        }
    }
    ++counts_.live_rows;
    if (recovery_) {
        return recovery_->add_row(entry.row_id, std::move(*row));
    }
    if (visitor_.row) {
        return visitor_.row(table_, entry.row_id, entry.version, *row);
    }
    return {};
}

/// Reads the owning record page and verifies the row identity at its slot.
[[nodiscard]] Result<paged::RowRecordImage> TableScan::record(const paged::RowDirectoryEntry& entry,
                                                              const paged::RowRecordLocation& location) {
    if (location.page != row_ref_) {
        row_page_.reset();
        auto page = read_record_page_(location.page, row_image_);
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        row_page_ = *page;
        row_ref_ = location.page;
    }
    const auto borrowed = row_page_->record(location.slot);
    if (!borrowed || borrowed->row_id != entry.row_id || borrowed->version != entry.version) {
        return corrupt("paged directory and row slot witnesses do not match");
    }
    return *borrowed;
}

/// Reads an overflow value through its checked owner and index.
[[nodiscard]] Result<void> TableScan::read_overflow(paged::PageRef index, paged::OverflowOwner owner,
                                                    std::span<std::byte> bytes) const {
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
        if (recovery_ && index_binding_.key_type == SqlType::bigint) {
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
                CatalogRecovery* recovery = nullptr, const paged::File* recovery_file = nullptr)
        : anchor_(anchor), limits_(limits), read_(std::move(reader)), visitor_(visitor), metadata_(metadata),
          recovery_(recovery), recovery_file_(recovery_file),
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
    [[nodiscard]] Result<void> read_checked(paged::PageRef ref, paged::PageKind kind,
                                            std::span<std::byte> bytes);

    const paged::Anchor anchor_;
    const PagedCatalogReadLimits limits_;
    const PagedCatalogPageReader read_;
    const PagedCatalogVisitor& visitor_;
    std::vector<PagedCatalogTableReference>* const metadata_;
    CatalogRecovery* const recovery_;
    const paged::File* const recovery_file_;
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
    if (counts_.page_reads == limits_.max_page_reads) {
        return limit("paged catalog page read budget exhausted");
    }
    ++counts_.page_reads;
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
        metadata_->push_back(
            {std::move(schema->table_name), table->table_id, slot.descriptor, slot.key.overflow, *table});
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
        return recovery_file_->read_row_page(ref, table->table_id, table->schema_version, scratch);
    };
    const auto ordinary = [&](paged::PageRef ref, paged::PageImage& scratch) -> Result<paged::RowPageView> {
        if (auto loaded = read_checked(ref, paged::PageKind::row, scratch); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return paged::RowPageView::open(scratch, ref, anchor_.identity, table->table_id,
                                        table->schema_version);
    };
    const auto record_reader =
        recovery_file_ ? RecordPageReader{std::cref(direct)} : RecordPageReader{std::cref(ordinary)};
    const auto summary = TableScan{anchor_.identity, *table,        *schema,  limits_,
                                   checked_reader_,  record_reader, visitor_, recovery_}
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

/// Verifies one file snapshot and rechecks the anchor after traversal.
[[nodiscard]] Result<PagedCatalogSummary>
scan_file(const paged::File& file, PagedCatalogReadLimits limits, const PagedCatalogVisitor& visitor,
          std::vector<PagedCatalogTableReference>* metadata = nullptr,
          CatalogRecovery* recovery = nullptr) try {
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
    const auto scan = std::make_unique<CatalogScan>(*anchor, limits, reader, visitor, metadata, recovery,
                                                    recovery ? &file : nullptr);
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

} // namespace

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

Result<CatalogState> recover_paged_catalog(const paged::File& file) try {
    CatalogRecovery recovery;
    PagedCatalogReadLimits limits{
        .max_tables = kMaxTables,
        .schema_bytes = kMaxCatalogBytes,
        .row_bytes = kMaxCatalogBytes + paged::kMaxRowValueStreamBytes,
    };
    auto scanned = scan_file(file, limits, {}, nullptr, &recovery);
    if (!scanned) {
        return std::unexpected(std::move(scanned.error()));
    }
    auto extent = validate_recovered_catalog(recovery.catalog);
    if (!extent) {
        return std::unexpected(std::move(extent.error()));
    }
    recovery.catalog.canonical_catalog_extent = *extent;
    return std::move(recovery.catalog);
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged SQL catalog recovery");
}

} // namespace glifistore::detail
