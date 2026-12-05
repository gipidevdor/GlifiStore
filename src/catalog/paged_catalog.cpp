// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog.hpp"

#include "catalog/paged_rows.hpp"
#include "catalog/row_record_codec.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "storage/index/leaf_page.hpp"
#include "storage/record/row_record_page.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <new>
#include <optional>
#include <utility>
#include <variant>

namespace glifistore::detail {
namespace {

using storage::detail::IndexLeafEntry;
using storage::detail::IndexLeafView;
using storage::detail::RecordSlotId;
using storage::detail::RowRecordPageBuilder;
using storage::detail::RowRecordPageView;

constexpr std::array kMagicPrefix{std::byte{'G'}, std::byte{'S'}, std::byte{'C'}, std::byte{'A'},
                                  std::byte{'T'}, std::byte{'0'}, std::byte{'0'}};
constexpr auto kOrdinaryVersion = std::byte{'1'};
constexpr auto kSinglePageVersion = std::byte{'2'};
constexpr auto kMultipageVersion = std::byte{'3'};
constexpr std::size_t kPageBytes = storage::kSnapshotPageBytes;
constexpr std::size_t kGenerationOffset = 8;
constexpr std::size_t kSchemaBytesOffset = 16;
constexpr std::size_t kRowCountOffset = 20;
constexpr std::size_t kRootOffset = 24;
constexpr std::size_t kHeightOffset = 32;
constexpr std::size_t kRecordPagesOffset = 36;
constexpr std::size_t kHeaderBytes = 40;
constexpr std::size_t kSchemaCapacity = kPageBytes - kHeaderBytes;
constexpr std::size_t kLegacyMaximumRows = 256;
constexpr std::size_t kMaximumRows = 512;
constexpr storage::PageId kFirstRecordPage = 2;
constexpr std::uint32_t kTreeHeight = 1;

static_assert(kGenerationOffset == kCatalogGenerationOffset);
static_assert(kGenerationOffset == kMagicPrefix.size() + 1);
static_assert((kMaxPagedCatalogRecordPages + 2) * kPageBytes <= kMaxSnapshotBytes);
static_assert(kMaximumRows <=
              storage::detail::max_fixed_index_leaf_entries(kPageBytes, sizeof(std::uint64_t)));

using PackedKey = decltype(paged_bigint_key(std::int64_t{}));

struct LeafRow {
    PackedKey key;
    std::uint64_t locator;
};

/// Admit the next row key at its original encounter, without reopening any generated page.
[[nodiscard]] bool admit_key(std::span<const LeafRow> prefix, const LeafRow& row,
                             std::map<PackedKey, std::uint64_t>& membership) {
    if (membership.empty()) {
        if (prefix.empty() || prefix.back().key < row.key) {
            return true;
        }
        if (prefix.back().key == row.key) {
            return false;
        }
        for (const auto& [key, locator] : prefix) {
            membership.emplace_hint(membership.end(), key, locator);
        }
    }
    return membership.try_emplace(row.key, row.locator).second;
}

/// Returns the format byte only after the catalog prefix matches.
[[nodiscard]] std::byte catalog_version(std::span<const std::byte> payload) noexcept {
    if (payload.size() <= kMagicPrefix.size() ||
        !std::ranges::equal(payload.first(kMagicPrefix.size()), kMagicPrefix)) {
        return std::byte{};
    }
    return payload[kMagicPrefix.size()];
}

struct PagedCatalogHeader {
    std::uint64_t generation;
    std::size_t schema_bytes;
    std::size_t rows;
    storage::PageId root;
};

/// Checks the descriptor, embedded schema generation and canonical padding.
[[nodiscard]] Result<PagedCatalogHeader> read_paged_header(std::span<const std::byte, kPageBytes> header) {
    const auto version = catalog_version(header);
    if (version != kSinglePageVersion && version != kMultipageVersion) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog magic"});
    }
    const auto generation = core::read_le<std::uint64_t>(header.subspan<kGenerationOffset, 8>());
    const auto schema_bytes = core::read_le<std::uint32_t>(header.subspan<kSchemaBytesOffset, 4>());
    const auto rows = core::read_le<std::uint32_t>(header.subspan<kRowCountOffset, 4>());
    const auto root = core::read_le<std::uint64_t>(header.subspan<kRootOffset, 8>());
    const auto page_count = core::read_le<std::uint32_t>(header.subspan<kRecordPagesOffset, 4>());
    const bool single = version == kSinglePageVersion;
    if (schema_bytes < kCatalogGenerationOffset + sizeof(std::uint64_t) || schema_bytes > kSchemaCapacity ||
        rows == 0 || rows > kMaximumRows ||
        core::read_le<std::uint32_t>(header.subspan<kHeightOffset, 4>()) != kTreeHeight ||
        (single && (page_count != 0 || rows > kLegacyMaximumRows)) ||
        (!single && (page_count == 0 || page_count > kMaxPagedCatalogRecordPages ||
                     (page_count == 1 && rows <= kLegacyMaximumRows)))) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog descriptor"});
    }
    const auto record_pages = single ? 1U : page_count;
    if (root != record_pages + kFirstRecordPage) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog root"});
    }
    const auto schema = header.subspan(kHeaderBytes, schema_bytes);
    if (catalog_version(schema) != kOrdinaryVersion ||
        core::read_le<std::uint64_t>(schema.subspan<kCatalogGenerationOffset, 8>()) != generation) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog schema generation"});
    }
    if (!std::ranges::all_of(header.subspan(kHeaderBytes + schema_bytes),
                             [](std::byte byte) noexcept { return byte == std::byte{}; })) {
        return std::unexpected(Error{ErrorCode::corruption, "nonzero paged catalog padding"});
    }
    return PagedCatalogHeader{generation, schema_bytes, rows, root};
}

/// Finds the unique non-null BIGINT primary column in an eligible schema.
[[nodiscard]] std::optional<std::size_t> bigint_primary(std::span<const Column> columns) noexcept {
    std::optional<std::size_t> primary;
    for (std::size_t index = 0; index < columns.size(); ++index) {
        const auto& column = columns[index];
        if (column.primary_key) {
            if (primary || column.type != SqlType::bigint || column.nullable) {
                return std::nullopt;
            }
            primary = index;
        }
    }
    return primary;
}

} // namespace

/// Recognizes one of the admitted paged catalog format bytes.
bool is_paged_catalog(std::span<const std::byte> payload) noexcept {
    const auto version = catalog_version(payload);
    return version == kSinglePageVersion || version == kMultipageVersion;
}

/// Packs an eligible table into record pages with a checked primary leaf.
Result<std::optional<EncodedPagedCatalog>> encode_paged_catalog(const CatalogState& state) {
    if (state.tables.size() != 1) {
        return std::nullopt;
    }
    const auto& [name, table] = *state.tables.begin();
    if (table.storage != StorageMode::row || table.base || table.delta.empty() ||
        table.delta.size() > kMaximumRows || table.columns.size() > kMaxColumns) {
        return std::nullopt;
    }
    const auto primary = bigint_primary(table.columns);
    if (!primary) {
        return std::nullopt;
    }

    if (name.size() > kSchemaCapacity) {
        return std::nullopt;
    }
    auto remaining_name_bytes = kSchemaCapacity - name.size();
    for (const auto& column : table.columns) {
        if (column.name.size() > remaining_name_bytes) {
            return std::nullopt;
        }
        remaining_name_bytes -= column.name.size();
    }

    try {
        CatalogState schema;
        schema.generation = state.generation;
        auto& schema_table = schema.tables[name];
        schema_table.columns = table.columns;
        schema_table.storage = StorageMode::row;
        const auto schema_size = validate_catalog(schema);
        if (!schema_size) {
            return std::unexpected(schema_size.error());
        }
        if (*schema_size > kSchemaCapacity) {
            return std::nullopt;
        }
        const auto encoded_schema = encode_catalog(schema, *schema_size);
        if (!encoded_schema) {
            return std::unexpected(encoded_schema.error());
        }

        std::vector<std::byte> bytes(2 * kPageBytes);
        std::optional<RowRecordPageBuilder> page;
        const auto start_page = [&]() -> Result<void> {
            auto next = RowRecordPageBuilder::start(std::span{bytes}.last<kPageBytes>());
            if (!next) {
                return std::unexpected(std::move(next.error()));
            }
            page.emplace(std::move(*next));
            return {};
        };
        if (auto initialized = start_page(); !initialized) {
            return std::unexpected(std::move(initialized.error()));
        }
        std::array<LeafRow, kMaximumRows> leaf_rows;
        std::map<PackedKey, std::uint64_t> membership;
        std::size_t row_count = 0;
        std::size_t record_pages = 1;
        bool page_has_rows = false;
        std::vector<Value> row_scratch;
        for (std::size_t ordinal = 0; ordinal < table.delta.size(); ++ordinal) {
            const auto row = borrow_catalog_row(table.delta, ordinal, row_scratch);
            const auto encoded = encode_row_record(row, table.columns, kPageBytes);
            if (!encoded) {
                if (encoded.error().code == ErrorCode::limit) {
                    return std::nullopt;
                }
                return std::unexpected(encoded.error());
            }
            auto slot = page->append(*encoded);
            if (!slot && slot.error().code == ErrorCode::limit && page_has_rows &&
                record_pages < kMaxPagedCatalogRecordPages) {
                ++record_pages;
                page.reset();
                bytes.resize((record_pages + 1) * kPageBytes);
                if (auto initialized = start_page(); !initialized) {
                    return std::unexpected(std::move(initialized.error()));
                }
                slot = page->append(*encoded);
            }
            if (!slot) {
                if (slot.error().code == ErrorCode::limit) {
                    return std::nullopt;
                }
                return std::unexpected(slot.error());
            }
            page_has_rows = true;
            const auto key = paged_bigint_key(std::get<std::int64_t>(row[*primary]));
            const auto locator = pack_paged_row_locator(record_pages + 1, *slot);
            if (!locator) {
                return std::unexpected(locator.error());
            }
            const LeafRow entry{key, *locator};
            if (!admit_key(std::span{leaf_rows}.first(row_count), entry, membership)) {
                return std::unexpected(Error{ErrorCode::corruption, "duplicate persisted PRIMARY KEY"});
            }
            leaf_rows[row_count++] = entry;
        }

        std::array<IndexLeafEntry, kMaximumRows> leaf_entries;
        auto entries = std::span{leaf_entries}.first(row_count);
        const auto prepare_entries = [entries](const auto& ordered_rows) {
            auto output = entries.begin();
            for (const auto& [key, locator] : ordered_rows) {
                *output++ = IndexLeafEntry{key, locator};
            }
        };
        if (membership.empty()) {
            prepare_entries(std::span{leaf_rows}.first(row_count));
        } else {
            prepare_entries(membership);
        }
        page.reset();
        bytes.resize((record_pages + 2) * kPageBytes);
        if (auto indexed =
                storage::detail::encode_ordered_index_leaf(std::span{bytes}.last<kPageBytes>(), entries);
            !indexed) {
            return std::unexpected(std::move(indexed.error()));
        }
        const auto header = std::span{bytes}.first<kPageBytes>();
        const bool single = record_pages == 1 && table.delta.size() <= kLegacyMaximumRows;
        const auto root = static_cast<storage::PageId>(record_pages + kFirstRecordPage);
        std::ranges::copy(kMagicPrefix, header.begin());
        header[kMagicPrefix.size()] = single ? kSinglePageVersion : kMultipageVersion;
        core::write_le<std::uint64_t>(header.subspan<kGenerationOffset, 8>(), state.generation);
        core::write_le<std::uint32_t>(header.subspan<kSchemaBytesOffset, 4>(),
                                      static_cast<std::uint32_t>(encoded_schema->size()));
        core::write_le<std::uint32_t>(header.subspan<kRowCountOffset, 4>(),
                                      static_cast<std::uint32_t>(table.delta.size()));
        core::write_le<std::uint64_t>(header.subspan<kRootOffset, 8>(), root);
        core::write_le<std::uint32_t>(header.subspan<kHeightOffset, 4>(), kTreeHeight);
        core::write_le<std::uint32_t>(header.subspan<kRecordPagesOffset, 4>(),
                                      single ? 0U : static_cast<std::uint32_t>(record_pages));
        std::ranges::copy(*encoded_schema, header.subspan<kHeaderBytes>().begin());
        return std::optional{EncodedPagedCatalog{std::move(bytes), root}};
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, "insufficient memory to encode a paged catalog"});
    }
}

/// Rebuilds rows from record pages and verifies the canonical schema and leaf.
Result<CatalogState> decode_paged_catalog(std::span<const std::byte> payload) {
    if (payload.size() < kPageBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog extent"});
    }
    const auto header = payload.first<kPageBytes>();
    auto descriptor = read_paged_header(header);
    if (!descriptor) {
        return std::unexpected(std::move(descriptor.error()));
    }
    if (payload.size() != descriptor->root * kPageBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog extent"});
    }

    try {
        const auto encoded_schema = header.subspan(kHeaderBytes, descriptor->schema_bytes);
        auto state = decode_catalog(encoded_schema);
        if (!state) {
            return std::unexpected(std::move(state.error()));
        }
        if (state->generation != descriptor->generation || state->tables.size() != 1) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog schema identity"});
        }
        auto& table = state->tables.begin()->second;
        const auto primary = bigint_primary(table.columns);
        if (!primary || table.storage != StorageMode::row || table.base || !table.delta.empty()) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog schema shape"});
        }
        const auto canonical_schema = encode_catalog(*state);
        if (!canonical_schema || !std::ranges::equal(*canonical_schema, encoded_schema)) {
            return std::unexpected(Error{ErrorCode::corruption, "noncanonical paged catalog schema"});
        }
        const auto leaf = IndexLeafView::open(payload.last<kPageBytes>());
        if (!leaf) {
            return std::unexpected(leaf.error());
        }
        if (leaf->size() != descriptor->rows || leaf->next_page() != 0) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog leaf count or link"});
        }
        table.delta.reserve(descriptor->rows, table.columns.size());
        std::optional<RowRecordPageView> previous_page;
        for (auto page = kFirstRecordPage; page < descriptor->root; ++page) {
            const auto records =
                RowRecordPageView::open(payload.subspan((page - 1) * kPageBytes, kPageBytes));
            if (!records) {
                return std::unexpected(records.error());
            }
            if (records->slot_count() == 0 || records->slot_count() > descriptor->rows - table.delta.size()) {
                return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog row count"});
            }
            for (std::size_t ordinal = 1; ordinal <= records->slot_count(); ++ordinal) {
                const auto slot = static_cast<RecordSlotId>(ordinal);
                const auto record = records->find(slot);
                if (!record) {
                    return std::unexpected(Error{ErrorCode::corruption, "missing paged catalog row slot"});
                }
                if (ordinal == 1 && previous_page && previous_page->can_insert_record(record->size())) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "noncanonical paged catalog packing"});
                }
                auto row = decode_row_record(*record, table.columns);
                if (!row) {
                    return std::unexpected(std::move(row.error()));
                }
                const auto key = paged_bigint_key(std::get<std::int64_t>(row->values[*primary]));
                const auto locator = pack_paged_row_locator(page, slot);
                if (!locator || leaf->find(key) != *locator) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "paged catalog leaf binding mismatch"});
                }
                table.delta.push_back(std::move(*row));
            }
            previous_page = *records;
        }
        if (table.delta.size() != descriptor->rows) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged catalog row count"});
        }
        table.fixed_point_layout.reset();
        state->paged_root = descriptor->root;
        return state;
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, "insufficient memory to decode a paged catalog"});
    }
}

/// Checks root and generation before advancing both embedded generation fields.
Result<void> advance_paged_catalog_generation(std::span<std::byte> header, std::uint64_t expected,
                                              std::uint64_t next, std::uint64_t root) {
    if (header.size() != kPageBytes) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged catalog metadata image"});
    }
    const auto descriptor = read_paged_header(header.first<kPageBytes>());
    if (!descriptor) {
        return std::unexpected(descriptor.error());
    }
    if (descriptor->root != root) {
        return std::unexpected(Error{ErrorCode::corruption, "unexpected paged catalog root"});
    }
    if (descriptor->generation != expected || next <= expected || next - expected != 1) {
        return std::unexpected(Error{ErrorCode::conflict, "unexpected paged catalog generation"});
    }
    core::write_le<std::uint64_t>(header.subspan<kGenerationOffset, 8>(), next);
    core::write_le<std::uint64_t>(header.subspan<kHeaderBytes + kCatalogGenerationOffset, 8>(), next);
    return {};
}

} // namespace glifistore::detail
