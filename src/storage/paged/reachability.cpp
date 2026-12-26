// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/reachability.hpp"

#include "catalog/paged_catalog_identity.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/column_segment.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/rows.hpp"
#include "storage/paged/schema.hpp"
#include "storage/paged/table_descriptor.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <utility>

namespace glifistore::storage::paged {
namespace {

constexpr std::size_t kMaxMaintenanceTables = 128;
constexpr std::size_t kMaxSchemaBytes = 321U * 1024U * 1024U;
constexpr std::size_t kMaxRecordBytes = 320U * 1024U * 1024U;
constexpr std::uint64_t kTableWitnessMinimumRows = 4'096;

/// Keep borrowed tree views stable on small caller stacks.
template <std::size_t Height> class TreeScratch {
  public:
    PageImage& page(std::size_t depth) {
        auto& image = images_.at(depth);
        if (!image) {
            image = std::make_unique_for_overwrite<PageImage>();
        }
        return *image;
    }

  private:
    std::array<std::unique_ptr<PageImage>, Height + 1> images_;
};

/// An external row value owns its entire overflow stream and all chunk references.
[[nodiscard]] Result<void> read_overflow(Identity identity, const ReachablePageReader& read, PageRef ref,
                                         OverflowOwner owner, std::span<std::byte> bytes) {
    PageImage page;
    if (auto loaded = read(ref, PageKind::overflow_index, page); !loaded) {
        return loaded;
    }
    const auto index = OverflowIndexView::open(page, ref, identity, owner);
    if (!index) {
        return std::unexpected(index.error());
    }
    return read_overflow_into(*index, 0, bytes, read);
}

class TableGraph {
  public:
    TableGraph(const Anchor& anchor, const TableDescriptor& table, const SchemaDefinition& schema,
               const ReachablePageReader& reader, TableReachabilityCache* cache,
               const ReachableContentReplay& replay) noexcept
        : anchor_(anchor), table_(table), schema_(schema), read_(reader), cache_(cache), replay_(replay),
          bigint_columns_(std::ranges::all_of(schema.columns,
                                              [](const Column& column) {
                                                  return column.type == SqlType::bigint && !column.nullable;
                                              })
                              ? schema.columns.size()
                              : 0) {}

    [[nodiscard]] Result<void> walk() {
        if (!table_.segment_manifest.is_null()) {
            auto segment = ColumnSegmentReader::open(anchor_, table_, schema_.columns, read_);
            if (!segment) {
                return std::unexpected(std::move(segment.error()));
            }
            if (auto checked = segment->verify_storage(); !checked) {
                return checked;
            }
            segment_.emplace(std::move(*segment));
        }
        if (!table_.row_directory.is_null()) {
            if (auto rows = walk_rows(table_.row_directory, std::nullopt, 0); !rows) {
                return rows;
            }
        }
        if (table_.primary_index.is_null()) {
            return {};
        }
        const auto key = std::ranges::find(schema_.columns, true, &Column::primary_key);
        if (key == schema_.columns.end()) {
            const auto pair = bigint_pair_index_binding(table_.table_id, table_.schema_version,
                                                        schema_.columns, schema_.primary_key_columns);
            if (!pair) {
                return page_error(ErrorCode::corruption, "paged table index has no owning key");
            }
            return walk_index(table_.primary_index, *pair, std::nullopt, 0);
        }
        const PrimaryIndexBinding binding{table_.table_id, table_.schema_version, key->type,
                                          static_cast<std::uint32_t>(key - schema_.columns.begin())};
        return walk_index(table_.primary_index, binding, std::nullopt, 0);
    }

  private:
    [[nodiscard]] Result<void> walk_rows(PageRef ref, std::optional<std::uint8_t> height, std::size_t depth,
                                         std::optional<std::uint64_t> expected_live = std::nullopt) {
        auto& page = row_nodes_.page(depth);
        if (auto loaded = read_(ref, PageKind::row_directory, page); !loaded) {
            return loaded;
        }
        const auto node = RowDirectoryView::open(page, ref, anchor_.identity, table_.table_id);
        if (!node) {
            return std::unexpected(node.error());
        }
        if (height && node->height() != *height) {
            return page_error(ErrorCode::corruption, "paged row graph child height differs");
        }
        const auto before = live_rows_;
        if (node->height() == 0) {
            for (std::size_t slot = 0; slot < node->size(); ++slot) {
                if (auto visited = walk_row(*node->entry(slot)); !visited) {
                    return visited;
                }
            }
        } else {
            const auto child_height = static_cast<std::uint8_t>(node->height() - 1);
            for (std::size_t slot = 0; slot < node->size(); ++slot) {
                const auto child = *node->child(slot);
                if (auto visited = walk_rows(child.page, child_height, depth + 1, child.live_rows);
                    !visited) {
                    return visited;
                }
            }
        }
        const auto reached = live_rows_ - before;
        if ((expected_live && *expected_live != reached) ||
            (node->live_rows() && *node->live_rows() != reached)) {
            return page_error(ErrorCode::corruption, "paged row graph live count differs");
        }
        return {};
    }

    [[nodiscard]] Result<void> walk_row(const RowDirectoryEntry& entry) {
        if (entry.row_id <= previous_row_ || entry.row_id > table_.row_id_high_water ||
            entry.version > table_.revision) {
            return page_error(ErrorCode::corruption, "paged row graph directory coordinates differ");
        }
        previous_row_ = entry.row_id;
        if (std::holds_alternative<RowTombstone>(entry.location)) {
            return {};
        }
        // Strictly ordered unique RowIds bound the live count by the admitted high water.
        ++live_rows_;
        const auto* location = std::get_if<RowRecordLocation>(&entry.location);
        if (!location) {
            if (!segment_) {
                return page_error(ErrorCode::corruption, "paged row graph lacks its column segment");
            }
            return segment_->verify_locator(entry);
        }
        if (location->page != record_ref_) {
            if (auto loaded = select_record_page(location->page); !loaded) {
                return loaded;
            }
        }
        if (record_proof_) {
            if (!record_proof_->matches(location->slot, entry.row_id, entry.version)) {
                return page_error(ErrorCode::corruption, "paged row graph locator differs from its record");
            }
            return {};
        }
        const auto record = records_->record(location->slot);
        if (!record || record->row_id != entry.row_id || record->version != entry.version) {
            return page_error(ErrorCode::corruption, "paged row graph locator differs from its record");
        }
        // The freshly checked schema and locator already discharge the ordinary decoder's owner
        // guards. An empty projection validates the complete admitted carrier without owning cells.
        if (bigint_columns_ != 0 &&
            decode_inline_bigint_projection(record->bytes, bigint_columns_, {}, {}, kMaxRecordBytes)) {
            capture_dense_slot(entry, *location);
            return {};
        }
        capture_.reset();
        if (auto decoded = decode_row_values(
                record->bytes, schema_.columns, location->page, table_.table_id, entry.row_id,
                kMaxRecordBytes,
                [&](PageRef ref, OverflowOwner owner, std::span<std::byte> bytes) {
                    return read_overflow(anchor_.identity, read_, ref, owner, bytes);
                },
                [&](PageRef first, OverflowOwner owner, std::span<std::byte> bytes) {
                    return read_contiguous_overflow_into(first, anchor_.identity, owner, bytes, read_);
                });
            !decoded) {
            return std::unexpected(decoded.error());
        }
        return {};
    }

    /// Re-admit the actual read before consulting the already verified dense relation.
    [[nodiscard]] Result<void> select_record_page(PageRef ref) {
        record_proof_.reset();
        capture_.reset();
        records_.reset();
        if (cache_ && replay_ && bigint_columns_ != 0) {
            const auto* proof = cache_->find_row_page(anchor_, ref, table_.schema, table_.table_id,
                                                      table_.schema_version, bigint_columns_);
            if (proof) {
                const std::array ids{static_cast<std::uint32_t>(ref.id)};
                auto reused = replay_(ids, 1);
                if (!reused) {
                    return std::unexpected(std::move(reused.error()));
                }
                if (*reused) {
                    record_proof_ = *proof;
                    record_ref_ = ref;
                    return {};
                }
            }
        }
        if (auto loaded = read_(ref, PageKind::row, record_page_); !loaded) {
            return loaded;
        }
        const auto records =
            RowPageView::open(record_page_, ref, anchor_.identity, table_.table_id, table_.schema_version);
        if (!records) {
            return std::unexpected(records.error());
        }
        records_ = *records;
        record_ref_ = ref;
        return {};
    }

    /// A page proof is complete only after every actual slot has passed in order.
    void capture_dense_slot(const RowDirectoryEntry& entry, const RowRecordLocation& location) noexcept {
        if (!cache_ || !replay_ || table_.row_id_high_water < kTableWitnessMinimumRows) {
            return;
        }
        if (location.slot == 1) {
            capture_ = TableReachabilityCache::RowPageWitness{
                anchor_,      location.page, table_.schema,   table_.table_id, table_.schema_version,
                entry.row_id, entry.version, bigint_columns_, records_->size()};
            captured_slots_ = 0;
        }
        if (!capture_ || location.slot != captured_slots_ + 1 ||
            !capture_->matches(location.slot, entry.row_id, entry.version)) {
            capture_.reset();
            return;
        }
        ++captured_slots_;
        if (captured_slots_ == capture_->slots) {
            cache_->remember_row_page(*capture_);
            capture_.reset();
        }
    }

    [[nodiscard]] Result<void> walk_index(PageRef ref, PrimaryIndexBinding binding,
                                          std::optional<std::uint8_t> height, std::size_t depth) {
        auto& page = index_nodes_.page(depth);
        if (auto loaded = read_(ref, PageKind::index, page); !loaded) {
            return loaded;
        }
        const auto node = PrimaryIndexView::open(page, ref, anchor_.identity, binding, read_);
        if (!node) {
            return std::unexpected(node.error());
        }
        if (height && node->height() != *height) {
            return page_error(ErrorCode::corruption, "paged index graph child height differs");
        }
        for (std::size_t slot = 0; slot < node->size(); ++slot) {
            const auto key = node->key(slot);
            if (key.external) {
                if (auto decoded = read_primary_index_key(key, anchor_.identity, binding, read_); !decoded) {
                    return std::unexpected(decoded.error());
                }
            }
            if (node->height() != 0) {
                const auto child_height = static_cast<std::uint8_t>(node->height() - 1);
                if (auto visited = walk_index(*node->child(slot), binding, child_height, depth + 1);
                    !visited) {
                    return visited;
                }
            }
        }
        return {};
    }

    const Anchor& anchor_;
    const TableDescriptor& table_;
    const SchemaDefinition& schema_;
    const ReachablePageReader& read_;
    TableReachabilityCache* cache_;
    const ReachableContentReplay& replay_;
    std::size_t bigint_columns_;
    TreeScratch<kMaxRowDirectoryHeight> row_nodes_;
    TreeScratch<kMaxPrimaryIndexHeight> index_nodes_;
    PageImage record_page_;
    PageRef record_ref_;
    std::optional<RowPageView> records_;
    std::optional<TableReachabilityCache::RowPageWitness> record_proof_;
    std::optional<TableReachabilityCache::RowPageWitness> capture_;
    std::size_t captured_slots_{};
    std::optional<ColumnSegmentReader> segment_;
    std::uint64_t previous_row_{};
    std::uint64_t live_rows_{};
};

class CatalogGraph {
  public:
    CatalogGraph(const Anchor& anchor, const ReachablePageReader& reader, TableReachabilityCache* cache,
                 const ReachableContentReplay& replay) noexcept
        : anchor_(anchor), read_(reader), cache_(cache), replay_(replay) {}

    [[nodiscard]] Result<void> walk(PageRef catalog) {
        if (catalog.is_null()) {
            return {};
        }
        PageImage page;
        if (auto loaded = read_(catalog, PageKind::catalog, page); !loaded) {
            return loaded;
        }
        const auto root = glifistore::detail::decode_catalog_identity_root(page, catalog, anchor_);
        if (!root) {
            return std::unexpected(root.error());
        }
        high_water_ = root->table_id_high_water;
        return root->names.is_null() ? Result<void>{} : walk_names(root->names, std::nullopt, 0);
    }

  private:
    [[nodiscard]] Result<void> walk_names(PageRef ref, std::optional<std::uint8_t> height,
                                          std::size_t depth) {
        auto& page = names_.page(depth);
        if (auto loaded = read_(ref, PageKind::catalog, page); !loaded) {
            return loaded;
        }
        const auto node = CatalogNameView::open(page, ref, anchor_);
        if (!node) {
            return std::unexpected(node.error());
        }
        if (height && node->height() != *height) {
            return page_error(ErrorCode::corruption, "paged name graph child height differs");
        }
        for (std::size_t slot = 0; slot < node->size(); ++slot) {
            const auto key = *node->key_at(slot);
            if (key.overflow) {
                if (auto name = read_catalog_name(anchor_, key, kMaxCatalogNameBytes, read_); !name) {
                    return std::unexpected(name.error());
                }
            }
            if (node->height() == 0) {
                if (auto visited = walk_table(*node->entry(slot)); !visited) {
                    return visited;
                }
            } else {
                const auto child_height = static_cast<std::uint8_t>(node->height() - 1);
                if (auto visited = walk_names(node->child(slot)->page, child_height, depth + 1); !visited) {
                    return visited;
                }
            }
        }
        return {};
    }

    [[nodiscard]] Result<void> walk_table(const CatalogNameSlot& slot) {
        if (table_count_ == kMaxMaintenanceTables) {
            return page_error(ErrorCode::limit, "paged graph exceeds the table traversal limit");
        }
        ++table_count_;
        if (slot.table_id == 0 || slot.table_id > high_water_) {
            return page_error(ErrorCode::corruption, "paged graph table exceeds its identity counter");
        }
        PageImage page;
        if (auto loaded = read_(slot.descriptor, PageKind::catalog, page); !loaded) {
            return loaded;
        }
        const auto table = decode_table_descriptor(page, slot.descriptor, anchor_.identity, slot.table_id);
        if (!table) {
            return std::unexpected(table.error());
        }
        if (cache_ && replay_) {
            if (const auto* witness = cache_->find(anchor_, slot.descriptor, slot.table_id)) {
                auto reused = replay_(witness->ids(), witness->read_count);
                if (!reused) {
                    return std::unexpected(std::move(reused.error()));
                }
                if (*reused) {
                    return {};
                }
            }
            if (table->row_id_high_water >= kTableWitnessMinimumRows) {
                return capture_table(slot.descriptor, *table);
            }
        }
        return walk_table_content(*table, read_, replay_);
    }

    [[nodiscard]] Result<void> walk_table_content(const TableDescriptor& table,
                                                  const ReachablePageReader& reader,
                                                  const ReachableContentReplay& replay) const {
        const SchemaOwner owner{table.table_id, table.schema_version};
        const auto schema = read_schema(table.schema, anchor_.identity, owner, kMaxSchemaBytes, reader);
        if (!schema) {
            return std::unexpected(schema.error());
        }
        return TableGraph(anchor_, table, *schema, reader, cache_, replay).walk();
    }

    [[nodiscard]] Result<void> capture_table(PageRef descriptor, const TableDescriptor& table) {
        TableReachabilityCache::Witness witness{anchor_, descriptor, table.table_id, nullptr, 0, 0};
        ReachablePageReader capture;
        ReachableContentReplay replay_capture;
        const auto mark = [&](std::uint64_t id) noexcept {
            if (witness.marks) {
                if (witness.read_count == witness.marks->size() ||
                    id > std::numeric_limits<std::uint32_t>::max()) {
                    witness.marks.reset();
                } else {
                    (*witness.marks)[witness.read_count++] = static_cast<std::uint32_t>(id);
                }
            }
        };
        try {
            witness.marks = std::make_unique_for_overwrite<TableReachabilityCache::Marks>();
            capture = [&](PageRef ref, PageKind kind, std::span<std::byte> bytes) -> Result<void> {
                if (auto loaded = read_(ref, kind, bytes); !loaded) {
                    return loaded;
                }
                mark(ref.id);
                return {};
            };
            replay_capture = [&](std::span<const std::uint32_t> ids, std::size_t reads) -> Result<bool> {
                // This containing capture only admits complete one-page record proofs.
                if (ids.size() != 1 || reads != 1) {
                    return false;
                }
                auto reused = replay_(ids, reads);
                if (reused && *reused) {
                    mark(ids.front());
                }
                return reused;
            };
        } catch (const std::bad_alloc&) {
            // Optional witness allocation has no authority over the ordinary checked walk.
            return walk_table_content(table, read_, replay_);
        }
        if (auto checked = walk_table_content(table, capture, replay_capture); !checked) {
            return checked;
        }
        if (witness.marks) {
            auto ids = std::span{*witness.marks}.first(witness.read_count);
            std::ranges::sort(ids);
            witness.unique_count = static_cast<std::size_t>(std::ranges::unique(ids).begin() - ids.begin());
            cache_->remember(std::move(witness));
        }
        return {};
    }

    const Anchor& anchor_;
    const ReachablePageReader& read_;
    TableReachabilityCache* cache_;
    const ReachableContentReplay& replay_;
    TreeScratch<kMaxCatalogNameHeight> names_;
    std::size_t table_count_{};
    std::uint64_t high_water_{};
};

} // namespace

const TableReachabilityCache::Witness* TableReachabilityCache::find(const Anchor& owner, PageRef descriptor,
                                                                    std::uint64_t table_id) const noexcept {
    const auto found = std::ranges::find_if(witnesses_, [&](const auto& entry) {
        return entry.marks && entry.descriptor == descriptor && entry.table_id == table_id &&
               entry.owner.identity == owner.identity && entry.owner.generation <= owner.generation &&
               entry.owner.high_water <= owner.high_water;
    });
    return found == witnesses_.end() ? nullptr : &*found;
}

void TableReachabilityCache::remember(Witness witness) noexcept {
    const auto found = std::ranges::find(witnesses_, witness.table_id, &Witness::table_id);
    if (found != witnesses_.end()) {
        *found = std::move(witness);
        return;
    }
    witnesses_[next_] = std::move(witness);
    next_ = (next_ + 1) % witnesses_.size();
}

const TableReachabilityCache::RowPageWitness*
TableReachabilityCache::find_row_page(const Anchor& owner, PageRef page, PageRef schema,
                                      std::uint64_t table_id, std::uint64_t schema_version,
                                      std::size_t columns) const noexcept {
    const auto set = std::ranges::find(row_sets_, table_id, &RowPageWitnessSet::table_id);
    if (set == row_sets_.end() || set->schema != schema || set->schema_version != schema_version) {
        return nullptr;
    }
    const auto found = set->pages.find(page.id);
    if (found == set->pages.end()) {
        return nullptr;
    }
    const auto& witness = found->second;
    return witness.page == page && witness.owner.identity == owner.identity &&
                   witness.owner.generation <= owner.generation &&
                   witness.owner.high_water <= owner.high_water && witness.columns == columns
               ? &witness
               : nullptr;
}

void TableReachabilityCache::remember_row_page(RowPageWitness witness) noexcept {
    const auto id = witness.page.id;
    if (id > std::numeric_limits<std::uint32_t>::max()) {
        return;
    }
    auto set = std::ranges::find(row_sets_, witness.table_id, &RowPageWitnessSet::table_id);
    if (set == row_sets_.end()) {
        set = std::ranges::find(row_sets_, std::uint64_t{0}, &RowPageWitnessSet::table_id);
        if (set == row_sets_.end()) {
            set = row_sets_.begin() + static_cast<std::ptrdiff_t>(next_row_set_);
            next_row_set_ = (next_row_set_ + 1) % row_sets_.size();
        }
    }
    if (set->table_id != witness.table_id || set->schema != witness.schema ||
        set->schema_version != witness.schema_version) {
        row_page_count_ -= set->pages.size();
        set->pages.clear();
        set->table_id = witness.table_id;
        set->schema = witness.schema;
        set->schema_version = witness.schema_version;
    }
    if (row_page_count_ == kMaxRowPages && !set->pages.contains(id)) {
        return;
    }
    try {
        if (set->pages.insert_or_assign(id, std::move(witness)).second) {
            ++row_page_count_;
        }
    } catch (const std::bad_alloc&) {
        // Optional capture cannot alter an already checked graph outcome.
    }
}

void TableReachabilityCache::invalidate(std::span<const std::uint64_t> reused) noexcept {
    for (auto& witness : witnesses_) {
        if (witness.marks && std::ranges::any_of(reused, [&](const auto id) {
                return id == witness.descriptor.id || std::ranges::binary_search(witness.ids(), id);
            })) {
            witness = {};
        }
    }
    if (reused.empty() || row_page_count_ == 0) {
        return;
    }
    for (auto& set : row_sets_) {
        if (std::ranges::binary_search(reused, set.schema.id)) {
            row_page_count_ -= set.pages.size();
            set = {};
            continue;
        }
        for (const auto id : reused) {
            row_page_count_ -= set.pages.erase(id);
        }
    }
}

Result<void> walk_reachable_content(const Anchor& anchor, const RootSet& roots,
                                    const ReachablePageReader& read, TableReachabilityCache* cache,
                                    const ReachableContentReplay& replay) try {
    return CatalogGraph(anchor, read, cache, replay).walk(roots.catalog);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot inspect paged content reachability");
}

} // namespace glifistore::storage::paged
