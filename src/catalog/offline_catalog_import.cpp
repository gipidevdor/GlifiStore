// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/offline_catalog_import.hpp"

#include "catalog/legacy_import_source.hpp"
#include "catalog/paged_catalog_identity.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "catalog/row_record_codec.hpp"
#include "core/state.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/import_publish.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/schema.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace glifistore::detail {
namespace {

namespace paged = storage::paged;

constexpr std::size_t kInlineNameBudget = 4000;
constexpr std::size_t kImportSchemaBytes = kMaxSnapshotBytes + 4 * kMaxColumns;

/// Reports that the planned private image exceeds its admitted extent.
[[nodiscard]] Error stage_limit() {
    return {ErrorCode::limit, "Paged import exceeds its stage extent allowance"};
}

/// Reports a staged image that disagrees with its admitted source.
[[nodiscard]] Error mismatch() {
    return {ErrorCode::corruption, "staged Paged catalog differs from the admitted source"};
}

class StageDirectory {
  public:
    /// Takes ownership of the reserved import stage directory.
    explicit StageDirectory(std::filesystem::path path) noexcept : path_(std::move(path)) {}

    StageDirectory(const StageDirectory&) = delete;
    StageDirectory& operator=(const StageDirectory&) = delete;

    /// Attempt to remove the stage directory without changing the publication outcome.
    ~StageDirectory() try {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    } catch (...) {

        // Stage retirement cannot change the confirmed publication outcome.
    }

    /// Returns the main-file path inside the owned stage.
    [[nodiscard]] std::filesystem::path main() const {
        return path_ / "import.gsdb";
    }

  private:
    std::filesystem::path path_;
};

class StageWriter {
  public:
    /// Binds the stage identity, generation and extent cap.
    StageWriter(paged::Identity allocation_identity, std::uint64_t birth, std::uint64_t byte_limit) noexcept
        : identity(allocation_identity), generation(birth), byte_limit_(byte_limit) {}

    /// Creates and exclusively locks the private stage file.
    [[nodiscard]] Result<void> open(const std::filesystem::path& path) {
        const auto opened = main_.open(path);
        if (!opened) {
            return std::unexpected(opened.error());
        }
        if (!*opened) {
            return std::unexpected(Error{ErrorCode::conflict, "Paged import stage is already owned"});
        }
        return main_.lock();
    }

    /// The caller can compute references within a private planned tail before emitting them.
    [[nodiscard]] Result<paged::PageRef> next(std::size_t preceding_pages = 0) const {
        if (generation == 0 || high_water_ == paged::kMaxPageId ||
            preceding_pages >= paged::kMaxPageId - high_water_) {
            return std::unexpected(stage_limit());
        }
        const auto id = high_water_ + 1 + preceding_pages;
        const auto extent = paged::main_extent(id);
        if (!extent || *extent > byte_limit_) {
            return std::unexpected(stage_limit());
        }
        return paged::PageRef{id, generation};
    }

    /// Encodes and writes the next page before advancing the high-water mark.
    template <typename Encoder> [[nodiscard]] Result<paged::PageRef> append(Encoder&& encoder) {
        const auto ref = next();
        if (!ref) {
            return ref;
        }
        const auto page = encoder(*ref);
        if (!page) {
            return std::unexpected(page.error());
        }
        const auto offset = paged::page_offset(ref->id);
        if (!offset) {
            return std::unexpected(offset.error());
        }
        if (auto written = main_.write(*offset, *page); !written) {
            return std::unexpected(std::move(written.error()));
        }
        high_water_ = ref->id;
        return ref;
    }

    /// Write any root set page and both anchors before synchronizing the private file.
    [[nodiscard]] Result<paged::Anchor> seal(paged::PageRef catalog) {
        paged::Anchor anchor{generation, 0, identity, {}};
        if (generation != 0) {
            const auto root = append([&](paged::PageRef ref) {
                anchor.high_water = ref.id;
                anchor.root = ref;
                return paged::encode_root_set(
                    anchor,
                    paged::RootSet{.generation = generation, .high_water = ref.id, .catalog = catalog});
            });
            if (!root) {
                return std::unexpected(root.error());
            }
        }
        const auto bytes = paged::encode_anchor(anchor);
        if (!bytes) {
            return std::unexpected(bytes.error());
        }
        for (const auto offset : {std::size_t{0}, paged::kPageBytes}) {
            if (auto written = main_.write(offset, *bytes); !written) {
                return std::unexpected(std::move(written.error()));
            }
        }
        if (auto synced = main_.sync(); !synced) {
            return std::unexpected(std::move(synced.error()));
        }
        return anchor;
    }

    const paged::Identity identity;
    const std::uint64_t generation;

  private:
    std::uint64_t byte_limit_;
    std::uint64_t high_water_ = 0;
    vfs::detail::NativeFile main_;
};

/// Pack the largest prefix fitting a page. An internal level must leave
/// either no remaining children or at least two for the next node.
template <typename Item, typename Measure>
[[nodiscard]] Result<std::size_t> group_size(std::span<const Item> entries, std::size_t available,
                                             std::size_t minimum, Measure&& measure) {
    std::size_t count = 0;
    for (const auto& entry : entries) {
        const auto size = measure(entry);
        if (!size) {
            return std::unexpected(size.error());
        }
        if (*size > available) {
            break;
        }
        available -= *size;
        ++count;
    }
    if (minimum == 2 && entries.size() - count == 1 && count > minimum) {
        --count;
    }
    if (count < minimum || (minimum == 2 && entries.size() - count == 1)) {
        return std::unexpected(
            Error{ErrorCode::limit, "Paged import tree entries exceed their packed extent"});
    }
    return count;
}

/// Packs bounded leaf groups and promotes their separators bottom-up.
template <typename Entry, typename Child, typename MeasureLeaf, typename MeasureBranch, typename EncodeLeaf,
          typename EncodeBranch, typename First, typename Promote>
[[nodiscard]] Result<paged::PageRef>
write_tree(StageWriter& writer, std::span<const Entry> leaves, std::size_t header, std::uint8_t max_height,
           MeasureLeaf&& measure_leaf, MeasureBranch&& measure_branch, EncodeLeaf&& encode_leaf,
           EncodeBranch&& encode_branch, First&& first, Promote&& promote) {
    if (leaves.empty()) {
        return paged::PageRef{};
    }
    const auto available = paged::kPagePayloadBytes - header;
    std::vector<Child> level;
    while (!leaves.empty()) {
        const auto count = group_size(leaves, available, 1, measure_leaf);
        if (!count) {
            return std::unexpected(count.error());
        }
        const auto page =
            writer.append([&](paged::PageRef ref) { return encode_leaf(ref, leaves.first(*count)); });
        if (!page) {
            return page;
        }
        level.push_back(first(leaves.front(), *page));
        leaves = leaves.subspan(*count);
    }
    std::vector<Child> upper;
    for (std::uint8_t height = 1; level.size() > 1; ++height) {
        if (height > max_height) {
            return std::unexpected(stage_limit());
        }
        auto children = std::span<const Child>(level);
        upper.clear();
        while (!children.empty()) {
            const auto count = group_size(children, available, 2, measure_branch);
            if (!count) {
                return std::unexpected(count.error());
            }
            const auto page = writer.append(
                [&](paged::PageRef ref) { return encode_branch(ref, height, children.first(*count)); });
            if (!page) {
                return page;
            }
            upper.push_back(promote(children.front(), *page));
            children = children.subspan(*count);
        }
        level.swap(upper);
    }
    return level.front().page;
}

/// Writes schema chunks backward so each page can name its successor.
[[nodiscard]] Result<paged::PageRef> write_schema(StageWriter& writer, paged::SchemaOwner owner,
                                                  std::string_view name, std::span<const Column> columns) {
    const auto encoded = paged::encode_schema_definition(name, columns, kImportSchemaBytes);
    if (!encoded) {
        return std::unexpected(encoded.error());
    }
    paged::PageRef next;
    for (auto remaining = encoded->size(); remaining > 0;) {
        const auto offset = (remaining - 1) / paged::kSchemaChunkBytes * paged::kSchemaChunkBytes;
        const auto page = writer.append([&](paged::PageRef ref) {
            return paged::encode_schema_chunk(ref, writer.identity, owner, encoded->size(), offset, next,
                                              std::span(*encoded).subspan(offset, remaining - offset));
        });
        if (!page) {
            return page;
        }
        next = *page;
        remaining = offset;
    }
    return next;
}

/// Rounds a nonempty payload up to its overflow chunk count.
[[nodiscard]] std::size_t chunk_count(std::size_t bytes) noexcept {
    return (bytes - 1) / paged::kOverflowChunkBytes + 1;
}

/// Writes bounded overflow chunks and an index of their page references.
[[nodiscard]] Result<paged::PageRef> write_overflow(StageWriter& writer, paged::OverflowOwner owner,
                                                    std::span<const std::byte> bytes) {
    std::vector<paged::PageRef> references;
    references.reserve(chunk_count(bytes.size()));
    for (std::size_t offset = 0; offset < bytes.size();) {
        const auto count = std::min(paged::kOverflowChunkBytes, bytes.size() - offset);
        const auto page = writer.append([&](paged::PageRef ref) {
            return paged::encode_overflow_chunk(ref, writer.identity, owner,
                                                static_cast<std::uint32_t>(references.size()),
                                                bytes.subspan(offset, count));
        });
        if (!page) {
            return page;
        }
        references.push_back(*page);
        offset += count;
    }
    return writer.append([&](paged::PageRef ref) {
        return paged::encode_overflow_index(ref, writer.identity, owner, references);
    });
}

class SourceRows {
  public:
    /// Borrows the source table and fixes the base-to-delta boundary.
    explicit SourceRows(const Table& table) noexcept
        : table_(table), base_rows_(table.base ? table.base->row_count : 0) {}

    /// Reports the combined logical length of the source row sequence.
    [[nodiscard]] std::size_t size() const noexcept {
        return base_rows_ + table_.delta.size();
    }

    /// Reserve stable owners for native keys borrowed by the index builder.
    void reserve_keys(std::size_t column) {
        const auto base_count = table_.base ? table_.base->bigint_cells(column).size() : 0;
        const auto delta_count = table_.delta.stores_bigints() ? table_.delta.size() : 0;
        native_keys_.reserve(base_count + delta_count);
    }

    /// Borrows each primary key once in row order through the final index build.
    [[nodiscard]] const Value& primary_key(std::size_t row, std::size_t column) {
        if (row < base_rows_) {
            if (const auto integers = table_.base->bigint_cells(column); !integers.empty()) {
                return native_keys_.emplace_back(integers[row]);
            }
            return table_.base->columns[column][row];
        }
        const auto delta_row = row - base_rows_;
        if (table_.delta.stores_bigints()) {
            return native_keys_.emplace_back(table_.delta.bigint_cell_at(delta_row, column));
        }
        return table_.delta[delta_row][column];
    }

    /// Recovers row schema order through a direct borrow or owned scratch.
    [[nodiscard]] std::span<const Value> values(std::size_t row) {
        if (row < base_rows_) {
            row_values_.clear();
            Value scratch;
            for (std::size_t column = 0; column < table_.columns.size(); ++column) {
                row_values_.push_back(table_.base->read_cell(row, column, scratch));
            }
        } else {
            return borrow_catalog_row(table_.delta, row - base_rows_, row_values_);
        }
        return row_values_;
    }

  private:
    const Table& table_;
    const std::size_t base_rows_;
    std::vector<Value> row_values_;
    std::vector<Value> native_keys_;
};

/// Builds the staged row-directory tree from ordered row locations.
[[nodiscard]] Result<paged::PageRef> write_row_directory(StageWriter& writer, std::uint64_t table,
                                                         std::span<const paged::RowDirectoryEntry> entries) {
    return write_tree<paged::RowDirectoryEntry, paged::RowDirectoryChild>(
        writer, entries, paged::kRowDirectoryHeaderBytes, paged::kMaxRowDirectoryHeight,
        [](const auto&) -> Result<std::size_t> { return paged::kRowDirectoryLeafEntryBytes; },
        [](const auto&) -> Result<std::size_t> { return paged::kRowDirectoryBranchEntryBytes; },
        [&](auto ref, auto group) {
            return paged::encode_row_directory_leaf(ref, writer.identity, table, group);
        },
        [&](auto ref, auto height, auto group) {
            return paged::encode_row_directory_branch(ref, writer.identity, table, height, group);
        },
        [](const auto& entry, auto page) { return paged::RowDirectoryChild{entry.row_id, page}; },
        [](const auto& child, auto page) { return paged::RowDirectoryChild{child.minimum, page}; });
}

/// Compares admitted legacy keys under their shared scalar type.
[[nodiscard]] bool less_source_key(const Value& left, const Value& right) {
    // All keys of an admitted legacy table have exactly the declared finite type.
    return left < right;
}

/// Sorts primary entries and packs leaves and branches within page limits.
[[nodiscard]] Result<paged::PageRef> write_primary_index(StageWriter& writer,
                                                         paged::PrimaryIndexBinding binding,
                                                         std::span<paged::PrimaryIndexEntry> entries) {
    std::ranges::sort(entries, [](const auto& left, const auto& right) {
        return less_source_key(left.key.get(), right.key.get());
    });
    const auto key_bytes = [&](const Value& key, std::size_t slot) -> Result<std::size_t> {
        const auto bytes = paged::primary_index_key_extent(binding.key_type, key);
        if (!bytes) {
            return std::unexpected(bytes.error());
        }
        return slot + *bytes;
    };
    return write_tree<paged::PrimaryIndexEntry, paged::PrimaryIndexChild>(
        writer, entries, paged::kPrimaryIndexHeaderBytes, paged::kMaxPrimaryIndexHeight,
        [&](const auto& entry) { return key_bytes(entry.key.get(), paged::kPrimaryIndexLeafSlotBytes); },
        [&](const auto& child) {
            return key_bytes(child.minimum.get(), paged::kPrimaryIndexBranchSlotBytes);
        },
        [&](auto ref, auto group) {
            return paged::encode_primary_index_leaf(ref, writer.identity, binding, group);
        },
        [&](auto ref, auto height, auto group) {
            return paged::encode_primary_index_branch(ref, writer.identity, binding, height, group);
        },
        [](const auto& entry, auto page) {
            return paged::PrimaryIndexChild{entry.key, page, entry.overflow};
        },
        [](const auto& child, auto page) {
            return paged::PrimaryIndexChild{child.minimum, page, child.overflow};
        });
}

/// Packs catalog names and separator keys into a bounded tree.
[[nodiscard]] Result<paged::PageRef> write_name_tree(StageWriter& writer,
                                                     std::span<const paged::CatalogNameEntry> entries) {
    return write_tree<paged::CatalogNameEntry, paged::CatalogNameChild>(
        writer, entries, paged::kCatalogNameHeaderBytes, paged::kMaxCatalogNameHeight,
        [](const auto& entry) -> Result<std::size_t> { return paged::catalog_name_leaf_entry_bytes(entry); },
        [](const auto& child) -> Result<std::size_t> {
            return paged::catalog_name_branch_entry_bytes(child);
        },
        [&](auto ref, auto group) { return paged::encode_catalog_name_leaf(ref, writer.identity, group); },
        [&](auto ref, auto height, auto group) {
            return paged::encode_catalog_name_branch(ref, writer.identity, height, group);
        },
        [](const auto& entry, auto page) {
            return paged::CatalogNameChild{entry.name, page, entry.overflow};
        },
        [](const auto& child, auto page) {
            return paged::CatalogNameChild{child.minimum, page, child.overflow};
        });
}

class PackedRows {
  public:
    /// Binds the page writer and reserves one locator per expected row.
    PackedRows(StageWriter& writer, paged::SchemaOwner owner, std::size_t count)
        : writer_(writer), owner_(owner) {
        placements.reserve(count);
    }

    /// Flushes the current page when the next encoded row cannot fit.
    [[nodiscard]] Result<void> add(std::uint64_t row, std::vector<std::byte> bytes) {
        const auto charge = paged::kRowPageSlotBytes + bytes.size();
        if (charge > paged::kPagePayloadBytes - used_) {
            if (auto flushed = flush(); !flushed) {
                return flushed;
            }
        }
        used_ += charge;
        pending_.emplace_back(row, std::move(bytes));
        return {};
    }

    /// Writes pending records and assigns their row directory slots.
    [[nodiscard]] Result<void> flush() {
        if (pending_.empty()) {
            return {};
        }
        records_.clear();
        records_.reserve(pending_.size());
        for (const auto& [row, bytes] : pending_) {
            records_.push_back({row, writer_.generation, bytes});
        }
        const auto page = writer_.append([&](paged::PageRef ref) {
            return paged::encode_row_page(ref, writer_.identity, owner_.table_id, owner_.schema_version,
                                          records_);
        });
        if (!page) {
            return std::unexpected(page.error());
        }
        std::uint16_t slot = 0;
        for (const auto& record : records_) {
            placements.push_back({record.row_id, record.version, paged::RowRecordLocation{*page, ++slot}});
        }
        records_.clear();
        pending_.clear();
        used_ = paged::kRowPageHeaderBytes;
        return {};
    }

    std::vector<paged::RowDirectoryEntry> placements;

  private:
    StageWriter& writer_;
    paged::SchemaOwner owner_;
    std::size_t used_ = paged::kRowPageHeaderBytes;
    std::vector<std::pair<std::uint64_t, std::vector<std::byte>>> pending_;
    std::vector<paged::RowRecordImage> records_;
};

/// Encodes a row and moves oversized value fields into owned overflow pages.
[[nodiscard]] Result<std::vector<std::byte>> write_row_values(StageWriter& writer, paged::SchemaOwner owner,
                                                              std::uint64_t row,
                                                              std::span<const Value> values,
                                                              std::span<const Column> columns,
                                                              std::vector<paged::RowValueOverflow>& refs) {
    const auto extent = paged::measure_row_value_stream(values, columns, paged::kMaxRowValueStreamBytes);
    if (!extent) {
        return std::unexpected(extent.error());
    }
    refs.clear();
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto* text = std::get_if<std::string>(&values[i]);
        if (!text || text->size() <= paged::kInlineTextBytes) {
            continue;
        }
        const auto column = static_cast<std::uint32_t>(i);
        const auto index = write_overflow(writer, {owner.table_id, row, column, text->size()},
                                          std::as_bytes(std::span(*text)));
        if (!index) {
            return std::unexpected(index.error());
        }
        refs.push_back({column, *index});
    }

    std::size_t external_pages = 0;
    std::optional<paged::PageRef> stream;
    if (*extent > paged::kMaxInlineRowValueStreamBytes) {
        external_pages = chunk_count(*extent) + 1;
        const auto index = writer.next(external_pages - 1);
        if (!index) {
            return std::unexpected(index.error());
        }
        stream = *index;
    }
    // The packed row page will follow all of its overflow pages in the stage.
    const auto row_page = writer.next(external_pages);
    if (!row_page) {
        return std::unexpected(row_page.error());
    }
    auto encoded = paged::encode_row_values(values, columns, *row_page, refs, stream, *extent);
    if (!encoded) {
        return std::unexpected(encoded.error());
    }
    if (stream) {
        const auto index =
            write_overflow(writer, {owner.table_id, row, paged::kRowValueStreamOwnerColumn, *extent},
                           encoded->external_stream);
        if (!index) {
            return std::unexpected(index.error());
        }
        if (*index != *stream) {
            return std::unexpected(mismatch());
        }
    }
    return std::move(encoded->record);
}

/// Write schema, rows and indexes before appending their private descriptor.
[[nodiscard]] Result<paged::CatalogNameEntry> write_table(StageWriter& writer, std::uint64_t table_id,
                                                          std::string_view name, const Table& table) {
    const paged::SchemaOwner owner{table_id, 1};
    const auto schema = write_schema(writer, owner, name, table.columns);
    if (!schema) {
        return std::unexpected(schema.error());
    }
    const auto primary = std::ranges::find(table.columns, true, &Column::primary_key);
    const auto primary_column = static_cast<std::size_t>(primary - table.columns.begin());

    SourceRows rows(table);
    PackedRows packed(writer, owner, rows.size());
    std::vector<paged::PrimaryIndexEntry> keys;
    if (primary != table.columns.end()) {
        keys.reserve(rows.size());
        rows.reserve_keys(primary_column);
    }
    std::vector<paged::RowValueOverflow> refs;
    for (std::size_t position = 0; position < rows.size(); ++position) {
        const auto row_id = position + 1;
        auto record = write_row_values(writer, owner, row_id, rows.values(position), table.columns, refs);
        if (!record) {
            return std::unexpected(record.error());
        }
        if (auto written = packed.add(row_id, std::move(*record)); !written) {
            return std::unexpected(std::move(written.error()));
        }
        if (primary != table.columns.end()) {
            const auto& key = rows.primary_key(position, primary_column);
            std::optional<paged::PrimaryIndexOverflow> overflow;
            const auto* text = std::get_if<std::string>(&key);
            if (text && text->size() > paged::kMaxInlinePrimaryKeyBytes) {
                const auto ref = std::ranges::find(refs, primary_column, &paged::RowValueOverflow::column);
                if (ref == refs.end()) {
                    return std::unexpected(mismatch());
                }
                overflow = paged::PrimaryIndexOverflow{row_id, ref->index};
            }
            keys.push_back({std::cref(key), row_id, overflow});
        }
    }
    if (auto flushed = packed.flush(); !flushed) {
        return std::unexpected(std::move(flushed.error()));
    }
    const auto directory = write_row_directory(writer, table_id, packed.placements);
    if (!directory) {
        return std::unexpected(directory.error());
    }

    paged::PageRef index;
    if (!keys.empty()) {
        const paged::PrimaryIndexBinding binding{table_id, owner.schema_version, primary->type,
                                                 static_cast<std::uint32_t>(primary_column)};
        const auto root = write_primary_index(writer, binding, keys);
        if (!root) {
            return std::unexpected(root.error());
        }
        index = *root;
    }
    const paged::TableDescriptor descriptor{table_id,
                                            owner.schema_version,
                                            writer.generation,
                                            rows.size(),
                                            table.storage,
                                            *schema,
                                            *directory,
                                            index,
                                            {}};
    const auto page = writer.append(
        [&](paged::PageRef ref) { return paged::encode_table_descriptor(ref, writer.identity, descriptor); });
    if (!page) {
        return std::unexpected(page.error());
    }
    paged::CatalogNameEntry entry{name, table_id, *page};
    if (name.size() > kInlineNameBudget) {
        entry.overflow = paged::CatalogNameOverflow{*schema, table_id, owner.schema_version};
    }
    return entry;
}

/// Builds and seals the complete catalog at its private stage path.
[[nodiscard]] Result<paged::Anchor> stage_catalog(const std::filesystem::path& path,
                                                  const CatalogState& source, paged::Identity identity,
                                                  std::uint64_t max_bytes) {
    StageWriter writer(identity, source.generation, max_bytes);
    if (auto opened = writer.open(path); !opened) {
        return std::unexpected(std::move(opened.error()));
    }
    std::vector<paged::CatalogNameEntry> entries;
    entries.reserve(source.tables.size());
    for (const auto& [name, table] : source.tables) {
        auto entry = write_table(writer, entries.size() + 1, name, table);
        if (!entry) {
            return std::unexpected(entry.error());
        }
        entries.push_back(*entry);
    }
    const auto root = write_name_tree(writer, entries);
    if (!root) {
        return std::unexpected(root.error());
    }
    if (writer.generation == 0) {
        return writer.seal({});
    }
    const auto identity_root = writer.append([&](paged::PageRef ref) {
        return encode_catalog_identity_root(ref, identity, {entries.size(), *root});
    });
    if (!identity_root) {
        return std::unexpected(identity_root.error());
    }
    return writer.seal(*identity_root);
}

/// Compares all stored schema attributes for import verification.
bool equal_columns(const Column& left, const Column& right) {
    return left.name == right.name && left.type == right.type && left.primary_key == right.primary_key &&
           left.nullable == right.nullable && left.max_length == right.max_length &&
           left.decimal_precision == right.decimal_precision && left.decimal_scale == right.decimal_scale &&
           left.fractional_seconds_precision == right.fractional_seconds_precision &&
           left.interval_qualifier == right.interval_qualifier;
}

/// Checks REAL bits exactly and uses typed equality for other values.
bool equal_values(const Value& left, const Value& right) {
    if (const auto* real = std::get_if<double>(&left)) {
        const auto* other = std::get_if<double>(&right);
        return other && std::bit_cast<std::uint64_t>(*real) == std::bit_cast<std::uint64_t>(*other);
    }
    return left == right;
}

/// Reopens the stage and compares the anchor, schema and rows against the source.
[[nodiscard]] Result<void> verify_stage(const std::filesystem::path& path, const CatalogState& source,
                                        const paged::Anchor& expected, paged::Limits limits) {
    auto file = paged::File::open(path, limits);
    if (!file) {
        auto error = std::move(file.error());
        // A failure reconciling this private file has no publication authority.
        if (error.code == ErrorCode::indeterminate) {
            error.code = ErrorCode::io;
        }
        return std::unexpected(std::move(error));
    }
    const auto anchor = (*file)->anchor();
    if (!anchor) {
        return std::unexpected(anchor.error());
    }
    if (*anchor != expected || anchor->generation != source.generation) {
        return std::unexpected(mismatch());
    }

    auto current = source.tables.begin();
    std::optional<SourceRows> rows;
    std::size_t table_id = 1;
    std::size_t position = 0;
    const PagedCatalogVisitor visitor{
        .table = [&](const paged::TableDescriptor& table,
                     const paged::SchemaDefinition& schema) -> Result<void> {
            if (current == source.tables.end() || table.table_id != table_id || table.schema_version != 1 ||
                table.revision != expected.generation || table.requested_layout != current->second.storage ||
                schema.table_name != current->first ||
                !std::ranges::equal(schema.columns, current->second.columns, equal_columns)) {
                return std::unexpected(mismatch());
            }
            rows.emplace(current->second);
            position = 0;
            if (table.row_id_high_water != rows->size()) {
                return std::unexpected(mismatch());
            }
            return {};
        },
        .row = [&](const paged::TableDescriptor&, std::uint64_t row_id, std::uint64_t version,
                   const Row& row) -> Result<void> {
            if (!rows || position >= rows->size() || row_id != position + 1 ||
                version != expected.generation ||
                !std::ranges::equal(row.values, rows->values(position), equal_values)) {
                return std::unexpected(mismatch());
            }
            ++position;
            return {};
        },
        .finish_table = [&](const paged::TableDescriptor&,
                            const PagedCatalogTableSummary& table) -> Result<void> {
            if (!rows || position != rows->size() || table.live_rows != position || table.tombstones != 0) {
                return std::unexpected(mismatch());
            }
            rows.reset();
            ++current;
            ++table_id;
            return {};
        }};
    const PagedCatalogReadLimits verification{.schema_bytes = kImportSchemaBytes,
                                              .row_bytes = 2 * kMaxSnapshotBytes};
    auto checked = read_paged_catalog(**file, verification, visitor);
    if (!checked) {
        return std::unexpected(checked.error());
    }
    if (current != source.tables.end() || checked->tables != source.tables.size() ||
        checked->table_id_high_water != source.tables.size() || rows.has_value()) {
        return std::unexpected(mismatch());
    }
    return {};
}

} // namespace

/// Stages and verifies a locked legacy import before installing its destination.
[[nodiscard]] Result<paged::Anchor> import_legacy_catalog(const std::filesystem::path& source,
                                                          const std::filesystem::path& destination,
                                                          paged::Identity identity,
                                                          OfflineImportLimits limits) try {
    if (!destination.has_filename() || identity == paged::Identity{} ||
        limits.stage.main_bytes < paged::kDataOffset || limits.stage.main_bytes > paged::kMaxFileOffset) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "invalid Paged import destination or limits"});
    }
    const auto parent =
        destination.has_parent_path() ? destination.parent_path() : std::filesystem::path{"."};
    const auto admitted = LegacyImportSource::open(source, parent, limits.source_scratch_bytes);
    if (!admitted) {
        return std::unexpected(admitted.error());
    }
    auto reserved = vfs::detail::create_private_scratch(parent);
    if (!reserved) {
        return std::unexpected(reserved.error());
    }
    const StageDirectory directory(std::move(*reserved));
    const auto path = directory.main();
    const auto anchor = stage_catalog(path, (*admitted)->catalog(), identity, limits.stage.main_bytes);
    if (!anchor) {
        return anchor;
    }
    if (auto verified = verify_stage(path, (*admitted)->catalog(), *anchor, limits.stage); !verified) {
        return std::unexpected(std::move(verified.error()));
    }
    if (auto installed = paged::publish_verified_import_stage(path, destination, *anchor); !installed) {
        return std::unexpected(std::move(installed.error()));
    }
    return anchor;
} catch (const std::bad_alloc&) {

    return std::unexpected(stage_limit());
} catch (const std::filesystem::filesystem_error& error) {
    return std::unexpected(Error{ErrorCode::io, error.what()});
}

} // namespace glifistore::detail
