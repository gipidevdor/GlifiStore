// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"

#include "catalog/paged_catalog_identity.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/rows.hpp"

#include <algorithm>
#include <array>
#include <compare>
#include <memory>
#include <new>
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
[[nodiscard]] std::unexpected<Error> corrupt(std::string message) {
    return std::unexpected(Error{ErrorCode::corruption, std::move(message)});
}

/// Returns a checked resource limit diagnostic for traversal.
[[nodiscard]] std::unexpected<Error> limit(std::string message) {
    return std::unexpected(Error{ErrorCode::limit, std::move(message)});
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

class TableScan {
  public:
    /// Binds a table scan to the admitted schema, page reader and visitor.
    TableScan(paged::Identity identity, const paged::TableDescriptor& table,
              const paged::SchemaDefinition& schema, const PagedCatalogReadLimits& limits,
              const PagedCatalogPageReader& reader, const PagedCatalogVisitor& visitor) noexcept
        : identity_(identity), table_(table), schema_(schema), limits_(limits), read_(reader),
          visitor_(visitor) {}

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
    const PagedCatalogVisitor& visitor_;
    std::optional<std::size_t> key_column_;
    paged::PrimaryIndexBinding index_binding_{};
    PagedCatalogTableSummary counts_;
    std::uint64_t previous_row_{};
    paged::PageRef row_ref_;
    paged::PageImage row_image_;
    std::optional<paged::RowPageView> row_page_;
};

/// Check key and index compatibility, scan any row directory and optionally verify the index count.
[[nodiscard]] Result<PagedCatalogTableSummary> TableScan::run() {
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
    if (limits_.verify_primary_keys && !table_.primary_index.is_null()) {
        TreePages<paged::kMaxPrimaryIndexHeight> pages;
        if (auto index = walk_index(table_.primary_index, {}, 0, pages); !index) {
            return std::unexpected(std::move(index.error()));
        }
        if (counts_.primary_keys != counts_.live_rows) {
            return corrupt("paged table key count does not match its live rows");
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
    const auto row = paged::decode_row_values(
        image->bytes, schema_.columns, location->page, table_.table_id, entry.row_id, limits_.row_bytes,
        [this](paged::PageRef index, paged::OverflowOwner owner, std::span<std::byte> output) {
            return read_overflow(index, owner, output);
        });
    if (!row) {
        return std::unexpected(row.error());
    }
    if (key_column_ && limits_.verify_primary_keys) {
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
    if (visitor_.row) {
        return visitor_.row(table_, entry.row_id, entry.version, *row);
    }
    return {};
}

/// Reads the owning record page and verifies the row identity at its slot.
[[nodiscard]] Result<paged::RowRecordImage> TableScan::record(const paged::RowDirectoryEntry& entry,
                                                              const paged::RowRecordLocation& location) {
    if (location.page != row_ref_) {
        if (auto loaded = read_(location.page, paged::PageKind::row, row_image_); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        const auto page = paged::RowPageView::open(row_image_, location.page, identity_, table_.table_id,
                                                   table_.schema_version);
        if (!page) {
            return std::unexpected(page.error());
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
    for (std::size_t position = 0; position < node.size(); ++position) {
        const auto key = node.key(position);
        if (key.external) {
            if (key.external->logical_size > limits_.row_bytes) {
                return limit("paged primary index key exceeds row byte budget");
            }
            // A comparator can finish before reading every byte of an external key.
            if (auto resolved = paged::read_primary_index_key(key, identity_, index_binding_, read_);
                !resolved) {
                return std::unexpected(std::move(resolved.error()));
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
                const PagedCatalogVisitor& visitor)
        : anchor_(anchor), limits_(limits), read_(std::move(reader)), visitor_(visitor),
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
    [[nodiscard]] Result<void> walk_name_image(paged::PageRef ref, TreeEdge<paged::CatalogNameKey> edge,
                                               std::size_t depth, std::span<const std::byte> image);
    [[nodiscard]] Result<void> check_name_node(const paged::CatalogNameView& node,
                                               const TreeEdge<paged::CatalogNameKey>& edge) const;
    [[nodiscard]] Result<void> read_table(const paged::CatalogNameSlot& slot);
    [[nodiscard]] Result<void> read_checked(paged::PageRef ref, paged::PageKind kind,
                                            std::span<std::byte> bytes);

    const paged::Anchor anchor_;
    const PagedCatalogReadLimits limits_;
    const PagedCatalogPageReader read_;
    const PagedCatalogVisitor& visitor_;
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
        if (anchor_.generation == 0) {
            counts_.table_id_high_water = 0;
        }
        return {};
    }
    auto& image = pages_.at(0);
    if (auto loaded = read_checked(root, paged::PageKind::catalog, image); !loaded) {
        return std::unexpected(std::move(loaded.error()));
    }
    if (is_catalog_identity_root(image)) {
        const auto checkpoint = decode_catalog_identity_root(image, root, anchor_);
        if (!checkpoint) {
            return std::unexpected(checkpoint.error());
        }
        counts_.table_id_high_water = checkpoint->table_id_high_water;
        if (!checkpoint->names.is_null()) {
            if (auto scanned = walk_names(checkpoint->names, {}, 0); !scanned) {
                return std::unexpected(std::move(scanned.error()));
            }
        }
    } else if (auto scanned = walk_name_image(root, {}, 0, image); !scanned) {
        return std::unexpected(std::move(scanned.error()));
    }
    return {};
}

/// Check reference coordinates against the anchor, then charge one read before calling the reader.
[[nodiscard]] Result<void> CatalogScan::read_checked(paged::PageRef ref, paged::PageKind kind,
                                                     std::span<std::byte> bytes) {
    if (!reachable_ref(anchor_, ref) || bytes.size() != paged::kPageBytes) {
        return corrupt("paged catalog page reference escapes the admitted anchor");
    }
    if (counts_.page_reads == limits_.max_page_reads) {
        return limit("paged catalog page read budget exhausted");
    }
    ++counts_.page_reads;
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

/// Reads a name node into depth-local scratch before traversing its image.
[[nodiscard]] Result<void> CatalogScan::walk_names(paged::PageRef ref, TreeEdge<paged::CatalogNameKey> edge,
                                                   std::size_t depth) {
    auto& image = pages_.at(depth);
    if (auto loaded = read_checked(ref, paged::PageKind::catalog, image); !loaded) {
        return loaded;
    }
    return walk_name_image(ref, edge, depth, image);
}

/// Visits catalog name slots in order and descends through their checked edges.
[[nodiscard]] Result<void> CatalogScan::walk_name_image(paged::PageRef ref,
                                                        TreeEdge<paged::CatalogNameKey> edge,
                                                        std::size_t depth, std::span<const std::byte> image) {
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
    if (counts_.table_id_high_water && slot.table_id > *counts_.table_id_high_water) {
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
    const auto schema =
        paged::read_schema(table->schema, anchor_.identity, {table->table_id, table->schema_version},
                           limits_.schema_bytes, checked_reader_);
    if (!schema) {
        return std::unexpected(schema.error());
    }
    if (schema->table_name.size() != slot.key.byte_length ||
        !schema->table_name.starts_with(slot.key.prefix)) {
        return corrupt("paged schema table name differs from the catalog key");
    }
    if (visitor_.table) {
        if (auto visited = visitor_.table(*table, *schema); !visited) {
            return visited;
        }
    }
    const auto summary =
        TableScan{anchor_.identity, *table, *schema, limits_, checked_reader_, visitor_}.run();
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

/// Verifies one file snapshot and rechecks the anchor after traversal.
[[nodiscard]] Result<PagedCatalogSummary> read_paged_catalog(const paged::File& file,
                                                             PagedCatalogReadLimits limits,
                                                             const PagedCatalogVisitor& visitor) try {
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
    const auto scan = std::make_unique<CatalogScan>(*anchor, limits, reader, visitor);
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
    return scan->summary();
} catch (const std::bad_alloc&) {

    return limit("cannot allocate paged catalog file reader");
}

} // namespace glifistore::detail
