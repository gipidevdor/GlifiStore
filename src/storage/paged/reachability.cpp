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
#include <memory>
#include <optional>
#include <utility>

namespace glifistore::storage::paged {
namespace {

constexpr std::size_t kMaxMaintenanceTables = 128;
constexpr std::size_t kMaxSchemaBytes = 321U * 1024U * 1024U;
constexpr std::size_t kMaxRecordBytes = 320U * 1024U * 1024U;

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
               const ReachablePageReader& reader) noexcept
        : anchor_(anchor), table_(table), schema_(schema), read_(reader) {}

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
            return page_error(ErrorCode::corruption, "paged table index has no owning key");
        }
        const PrimaryIndexBinding binding{table_.table_id, table_.schema_version, key->type,
                                          static_cast<std::uint32_t>(key - schema_.columns.begin())};
        return walk_index(table_.primary_index, binding, std::nullopt, 0);
    }

  private:
    [[nodiscard]] Result<void> walk_rows(PageRef ref, std::optional<std::uint8_t> height, std::size_t depth) {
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
        if (node->height() == 0) {
            for (std::size_t slot = 0; slot < node->size(); ++slot) {
                if (auto visited = walk_row(*node->entry(slot)); !visited) {
                    return visited;
                }
            }
        } else {
            const auto child_height = static_cast<std::uint8_t>(node->height() - 1);
            for (std::size_t slot = 0; slot < node->size(); ++slot) {
                if (auto visited = walk_rows(node->child(slot)->page, child_height, depth + 1); !visited) {
                    return visited;
                }
            }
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
        const auto* location = std::get_if<RowRecordLocation>(&entry.location);
        if (!location) {
            if (!segment_) {
                return page_error(ErrorCode::corruption, "paged row graph lacks its column segment");
            }
            return segment_->verify_locator(entry);
        }
        if (location->page != record_ref_) {
            if (auto loaded = read_(location->page, PageKind::row, record_page_); !loaded) {
                return loaded;
            }
            auto records = RowPageView::open(record_page_, location->page, anchor_.identity, table_.table_id,
                                             table_.schema_version);
            if (!records) {
                return std::unexpected(records.error());
            }
            records_ = *records;
            record_ref_ = location->page;
        }
        const auto record = records_->record(location->slot);
        if (!record || record->row_id != entry.row_id || record->version != entry.version) {
            return page_error(ErrorCode::corruption, "paged row graph locator differs from its record");
        }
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
    TreeScratch<kMaxRowDirectoryHeight> row_nodes_;
    TreeScratch<kMaxPrimaryIndexHeight> index_nodes_;
    PageImage record_page_;
    PageRef record_ref_;
    std::optional<RowPageView> records_;
    std::optional<ColumnSegmentReader> segment_;
    std::uint64_t previous_row_{};
};

class CatalogGraph {
  public:
    CatalogGraph(const Anchor& anchor, const ReachablePageReader& reader) noexcept
        : anchor_(anchor), read_(reader) {}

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
        const SchemaOwner owner{table->table_id, table->schema_version};
        const auto schema = read_schema(table->schema, anchor_.identity, owner, kMaxSchemaBytes, read_);
        if (!schema) {
            return std::unexpected(schema.error());
        }
        return TableGraph(anchor_, *table, *schema, read_).walk();
    }

    const Anchor& anchor_;
    const ReachablePageReader& read_;
    TreeScratch<kMaxCatalogNameHeight> names_;
    std::size_t table_count_{};
    std::uint64_t high_water_{};
};

} // namespace

Result<void> walk_reachable_content(const Anchor& anchor, const RootSet& roots,
                                    const ReachablePageReader& read) try {
    return CatalogGraph(anchor, read).walk(roots.catalog);
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot inspect paged content reachability");
}

} // namespace glifistore::storage::paged
