// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "catalog/catalog_validation.hpp"
#include "catalog/paged_catalog_identity.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_primary_read.hpp"
#include "core/paged_transaction.hpp"
#include "core/state.hpp"
#include "execution/ordered_sort_work.hpp"
#include "execution/paged_distinct_links.hpp"
#include "execution/paged_dml.hpp"
#include "glifistore/sql/parser.hpp"
#include "platform/private_scratch.hpp"
#include "scratch_directory.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/column_segment.hpp"
#include "storage/paged/epochs.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/row_cursor.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/rows.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

namespace glifistore::detail {

/// Observe optional memo ownership without exposing mutable cache state to callers.
struct PagedTableBindingCacheTestAccess {
    [[nodiscard]] static bool has_point_memo(const PagedTableBindingCache& cache) noexcept {
        return static_cast<bool>(cache.point_pages_);
    }
};

} // namespace glifistore::detail

namespace {

using namespace glifistore;
namespace paged = storage::paged;
using detail::PagedCatalogPageReader;
using detail::PagedCatalogReadLimits;
using detail::PagedCatalogSummary;
using detail::PagedCatalogTableSummary;
using detail::PagedCatalogVisitor;
using detail::PagedPrimaryReadLimits;
using detail::read_paged_catalog;
using detail::read_paged_primary_row;

constexpr paged::Identity kDatabase{109, 20};
constexpr std::uint64_t kGeneration = 1;
constexpr std::uint64_t kSchemaVersion = 4;
constexpr std::size_t kBytes = 2 * 1024 * 1024;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Requires the checked error code so a different failure does not satisfy the witness.
template <typename T> void rejects(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Converts an unexpected failure into a test diagnostic.
void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

enum class Flaw {
    none,
    name_fence,
    name_schema,
    duplicate_table,
    row_fence,
    row_high_water,
    row_slot,
    row_schema,
    row_count,
    key_extra,
    key_missing,
    key_wrong_row,
    key_fence,
    segment,
    escaped_child,
    missing_identity_root
};

struct Fixture {
    std::vector<paged::PageImage> pages;
    paged::Anchor anchor;
    paged::RootSet roots;
    std::size_t row_page_reads{};
    std::size_t index_page_reads{};
    std::size_t overflow_page_reads{};
    std::size_t directory_page_reads{};
    std::size_t page_reads{};

    /// Computes the next page reference from the fixture’s current image count.
    [[nodiscard]] paged::PageRef next() const noexcept {
        return {pages.size() + 1U, kGeneration};
    }

    /// Appends one canonical page and returns the reference used to address it.
    [[nodiscard]] paged::PageRef add(Result<paged::PageImage> image) {
        const auto ref = next();
        pages.push_back(take(std::move(image)));
        return ref;
    }

    /// Binds the anchor to the next fixture reference and installs the root set there.
    void root(paged::PageRef catalog) {
        const auto ref = next();
        anchor = {kGeneration, ref.id, kDatabase, ref};
        roots.generation = kGeneration;
        roots.high_water = ref.id;
        roots.catalog = catalog;
        require(add(paged::encode_root_set(anchor, roots)) == ref, "root lands at its planned reference");
    }

    /// Publishes a name tree only through its checked TableId authority.
    void catalog_root(paged::PageRef names, std::uint64_t table_ids) {
        root(add(detail::encode_catalog_identity_root(next(), kDatabase, {table_ids, names})));
    }

    /// Loans a checked image reader and counts its ordered requests.
    [[nodiscard]] PagedCatalogPageReader reader() {
        return [this](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) -> Result<void> {
            ++page_reads;
            row_page_reads += kind == paged::PageKind::row;
            index_page_reads += kind == paged::PageKind::index;
            overflow_page_reads +=
                kind == paged::PageKind::overflow_index || kind == paged::PageKind::overflow_chunk;
            directory_page_reads += kind == paged::PageKind::row_directory;
            if (ref.id == 0 || ref.id > pages.size() || ref.birth != kGeneration) {
                return std::unexpected(Error{ErrorCode::io, "fixture page missing"});
            }
            std::ranges::copy(pages[static_cast<std::size_t>(ref.id - 1)], bytes.begin());
            return {};
        };
    }

    /// Loads the fixture's checked images through the bounded catalog reader.
    [[nodiscard]] Result<PagedCatalogSummary> read(PagedCatalogReadLimits limits = {},
                                                   const PagedCatalogVisitor& visitor = {}) {
        return read_paged_catalog(anchor, roots, limits, reader(), visitor);
    }
};

/// Builds a linked overflow stream and records the chunk references.
paged::PageRef overflow(Fixture& fixture, paged::OverflowOwner owner, std::span<const std::byte> bytes) {
    std::vector<paged::PageRef> chunks;
    for (std::size_t offset = 0; offset < bytes.size();) {
        const auto chunk = bytes.subspan(offset, std::min(paged::kOverflowChunkBytes, bytes.size() - offset));
        chunks.push_back(fixture.add(paged::encode_overflow_chunk(
            fixture.next(), kDatabase, owner, static_cast<std::uint32_t>(chunks.size()), chunk)));
        offset += chunk.size();
    }
    return fixture.add(paged::encode_overflow_index(fixture.next(), kDatabase, owner, chunks));
}

/// Builds the table definition required by the fixture.
paged::PageRef schema(Fixture& fixture, std::string_view name, std::span<const Column> columns,
                      std::uint64_t table, std::span<const std::size_t> key = {}) {
    const auto definition = take(paged::encode_schema_definition(name, columns, kBytes, key));
    const auto root = fixture.next();
    for (std::size_t offset = 0; offset < definition.size();) {
        const auto count = std::min(paged::kSchemaChunkBytes, definition.size() - offset);
        const auto ref = fixture.next();
        const auto next =
            offset + count == definition.size() ? paged::PageRef{} : paged::PageRef{ref.id + 1, ref.birth};
        require(fixture.add(paged::encode_schema_chunk(ref, kDatabase, {table, kSchemaVersion},
                                                       definition.size(), offset, next,
                                                       std::span(definition).subspan(offset, count))) == ref,
                "schema chunk lands at its planned address");
        offset += count;
    }
    return root;
}

/// Creates a name spanning more than one overflow chunk.
std::string long_label() {
    std::string label(paged::kOverflowChunkBytes + 33, 't');
    label.back() = '\0';
    return label;
}

/// Builds a catalog fixture with shared row-page slots, overflow text and optional injected flaws.
Fixture fixture_for(Flaw flaw = Flaw::none, std::uint64_t table_id_high_water = 3,
                    std::uint64_t consolidated_rows = 0) {
    Fixture fixture;
    constexpr std::uint64_t table = 1;
    const auto label = long_label();
    const auto label_index = overflow(fixture, {table, 7, 0, label.size()}, std::as_bytes(std::span(label)));
    const std::array<Column, 4> columns{
        Column{"label", SqlType::text}, Column{"id", SqlType::bigint, true, false},
        Column{"real", SqlType::real}, Column{"flag", SqlType::boolean, false, false}};
    const std::array<Value, 4> first{std::monostate{}, std::int64_t{80}, -0.0, true};
    const std::array<Value, 4> last{label, std::int64_t{10}, 9.25, false};
    const auto row = fixture.next();
    const auto record_a = take(paged::encode_row_values(first, columns, row, {}, std::nullopt, kBytes));
    const std::array refs{paged::RowValueOverflow{0, label_index}};
    const auto record_b = take(paged::encode_row_values(last, columns, row, refs, std::nullopt, kBytes));
    const std::array records{paged::RowRecordImage{2, 1, record_a.record},
                             paged::RowRecordImage{7, 1, record_b.record}};
    const auto row_schema = flaw == Flaw::row_schema ? kSchemaVersion + 1 : kSchemaVersion;
    require(fixture.add(paged::encode_row_page(row, kDatabase, table, row_schema, records)) == row,
            "both live slots share a checked row page");

    const std::array first_entries{paged::RowDirectoryEntry{2, 1, paged::RowRecordLocation{row, 1}},
                                   paged::RowDirectoryEntry{4, 1, paged::RowTombstone{}}};
    const auto left =
        fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, table, first_entries));
    paged::RowLocation location =
        paged::RowRecordLocation{row, static_cast<std::uint16_t>(flaw == Flaw::row_slot ? 1 : 2)};
    if (flaw == Flaw::segment) {
        location = paged::SegmentRowLocation{1, 0};
    }
    const std::array last_entries{paged::RowDirectoryEntry{7, 1, location}};
    const auto right =
        fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, table, last_entries));
    const bool wrong_counts = flaw == Flaw::row_count;
    const std::array children{
        paged::RowDirectoryChild{2, left, wrong_counts ? std::optional<std::uint64_t>{0} : std::nullopt},
        paged::RowDirectoryChild{flaw == Flaw::row_fence ? 6U : 7U, right,
                                 wrong_counts ? std::optional<std::uint64_t>{2} : std::nullopt}};
    const auto directory = fixture.add(
        paged::encode_row_directory_branch(fixture.next(), kDatabase, table, 1, children, wrong_counts));

    const paged::PrimaryIndexBinding binding{table, kSchemaVersion, SqlType::bigint, 1};
    const std::uint64_t selected = flaw == Flaw::key_wrong_row ? 2 : 7;
    const std::array key_left{paged::PrimaryIndexEntry{std::cref(last[1]), selected}};
    const auto key_leaf_a =
        fixture.add(paged::encode_primary_index_leaf(fixture.next(), kDatabase, binding, key_left));
    const Value extra{std::int64_t{90}};
    const auto key_right = std::array{paged::PrimaryIndexEntry{std::cref(first[1]), 2},
                                      paged::PrimaryIndexEntry{std::cref(extra), 2}};
    const auto key_leaf_b = fixture.add(paged::encode_primary_index_leaf(
        fixture.next(), kDatabase, binding, std::span(key_right).first(flaw == Flaw::key_extra ? 2 : 1)));
    const Value bad_fence{std::int64_t{9}};
    const auto key_fences = std::array{
        paged::PrimaryIndexChild{std::cref(flaw == Flaw::key_fence ? bad_fence : last[1]), key_leaf_a},
        paged::PrimaryIndexChild{std::cref(first[1]), key_leaf_b}};
    const auto index =
        fixture.add(paged::encode_primary_index_branch(fixture.next(), kDatabase, binding, 1, key_fences));

    const auto schema_a = schema(fixture, flaw == Flaw::name_schema ? "alas" : "alpha", columns, table);
    const auto definition_a =
        fixture.add(paged::encode_table_descriptor(fixture.next(), kDatabase,
                                                   {table,
                                                    kSchemaVersion,
                                                    1,
                                                    flaw == Flaw::row_high_water ? 6U : 7U,
                                                    StorageMode::hybrid,
                                                    schema_a,
                                                    directory,
                                                    flaw == Flaw::key_missing ? paged::PageRef{} : index,
                                                    {},
                                                    consolidated_rows}));
    const std::array unkeyed{Column{"unkeyed", SqlType::real}};
    const auto beta_id = flaw == Flaw::duplicate_table ? 1U : 2U;
    const auto schema_b = schema(fixture, "beta", unkeyed, beta_id);
    const auto schema_b_ref = flaw == Flaw::escaped_child ? paged::PageRef{1000, 1} : schema_b;
    const auto definition_b = fixture.add(paged::encode_table_descriptor(
        fixture.next(), kDatabase,
        {beta_id, kSchemaVersion, 1, 0, StorageMode::column, schema_b_ref, {}, {}, {}}));
    const auto schema_c = schema(fixture, "gamma", unkeyed, 3);
    const auto definition_c = fixture.add(paged::encode_table_descriptor(
        fixture.next(), kDatabase, {3, kSchemaVersion, 1, 0, StorageMode::row, schema_c, {}, {}, {}}));
    const std::array first_table{paged::CatalogNameEntry{"alpha", table, definition_a}};
    const auto catalog_a =
        fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, first_table));
    const std::array other_tables{paged::CatalogNameEntry{"beta", beta_id, definition_b},
                                  paged::CatalogNameEntry{"gamma", 3, definition_c}};
    const auto catalog_b =
        fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, other_tables));
    const std::array catalogs{paged::CatalogNameChild{flaw == Flaw::name_fence ? "al" : "alpha", catalog_a},
                              paged::CatalogNameChild{"beta", catalog_b}};
    const auto names = fixture.add(paged::encode_catalog_name_branch(fixture.next(), kDatabase, 1, catalogs));
    if (flaw == Flaw::missing_identity_root) {
        fixture.root(names);
    } else {
        fixture.catalog_root(names, table_id_high_water);
    }
    return fixture;
}

/// Checks that second row includes exact text from multiple checked overflow chunks.
void verify_visitor(const std::function<Result<PagedCatalogSummary>(const PagedCatalogVisitor&)>& verify) {
    std::vector<std::string> seen_tables;
    std::vector<std::uint64_t> seen_rows;
    std::vector<StorageMode> seen_layouts;
    std::size_t table_finishes = 0;
    const PagedCatalogVisitor visitor{
        .table = [&](const paged::TableDescriptor& table,
                     const paged::SchemaDefinition& schema) -> Result<void> {
            seen_tables.push_back(schema.table_name);
            seen_layouts.push_back(table.requested_layout);
            require(table.table_id == seen_tables.size() && table.schema_version == kSchemaVersion,
                    "preserve table identities and schema versions in name order");
            return {};
        },
        .row = [&](const paged::TableDescriptor& table, std::uint64_t id, std::uint64_t version,
                   const Row& row) -> Result<void> {
            seen_rows.push_back(id);
            require(table.table_id == 1 && version == 1, "row retains table and version witnesses");
            if (id == 2) {
                require(row.values == std::vector<Value>{std::monostate{}, std::int64_t{80}, -0.0, true} &&
                            std::bit_cast<std::uint64_t>(std::get<double>(row.values[2])) ==
                                std::bit_cast<std::uint64_t>(-0.0),
                        "first row preserves NULL and exact signed zero bits");
            } else {
                require(row.values == std::vector<Value>{long_label(), std::int64_t{10}, 9.25, false},
                        "second row includes exact text from multiple checked overflow chunks");
            }
            return {};
        },
        .finish_table = [&](const paged::TableDescriptor& table,
                            const PagedCatalogTableSummary& summary) -> Result<void> {
            ++table_finishes;
            require(summary.live_rows == (table.table_id == 1 ? 2U : 0U) &&
                        summary.tombstones == (table.table_id == 1 ? 1U : 0U) &&
                        summary.primary_keys == summary.live_rows,
                    "table return includes complete ordered directory and exact key proofs");
            return {};
        }};
    const auto summary = take(verify(visitor));
    require(summary.tables == 3 && summary.live_rows == 2 && summary.tombstones == 1 &&
                summary.primary_keys == 2,
            "complete graph result returns final aggregate counts");
    require(seen_tables == std::vector<std::string>{"alpha", "beta", "gamma"} && table_finishes == 3 &&
                seen_layouts ==
                    std::vector<StorageMode>{StorageMode::hybrid, StorageMode::column, StorageMode::row} &&
                seen_rows == std::vector<std::uint64_t>{2, 7},
            "traverse names and sparse rows in order and preserve requested layouts");
}

/// Compares binding reuse with a complete callback point walk at every page budget boundary.
void verify_native_point_binding(paged::File& file) {
    const auto epoch = take(file.pin_root_epoch());
    const std::array keys{Value{std::int64_t{10}}, Value{std::int64_t{9}}};
    for (const auto& key : keys) {
        std::uint64_t requests = 0;
        const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            ++requests;
            return file.read_snapshot_page(*epoch, ref, kind, bytes);
        };
        auto reference = take(detail::PagedTableCursor::open(epoch, "alpha", read));
        const auto binding = requests;
        const auto expected = take(reference.find_primary(key));
        const auto total = requests;
        require(binding > 0 && total > 2 * binding, "the point oracle covers binding and data requests");
        for (auto budget = binding; budget < total; ++budget) {
            const detail::PagedTableReadLimits limits{.max_page_reads = budget};
            auto ordinary = take(detail::PagedTableCursor::open(epoch, "alpha", read, limits));
            auto native = take(detail::PagedTableCursor::open(epoch, "alpha", file, limits));
            const auto checked = ordinary.find_primary(key);
            const auto reused = native.find_primary(key);
            rejects(checked, ErrorCode::limit, "the ordinary route rejects an incomplete request allowance");
            rejects(reused, ErrorCode::limit, "the native route settles the same logical requests");
            require(reused.error().message == checked.error().message,
                    "both routes preserve the first exhausted allowance diagnostic");
            rejects(native.next(), ErrorCode::closed, "a rejected native point read closes its cursor");
        }
        const auto check_result = [&](detail::PagedTableCursor& cursor) {
            const auto row = take(cursor.find_primary(key));
            require(row.has_value() == expected.has_value() && (!row || row->values == expected->values) &&
                        !take(cursor.next()),
                    "the native route returns the exact owning point row or checked absence");
        };
        auto exact = take(detail::PagedTableCursor::open(epoch, "alpha", file, {.max_page_reads = total}));
        check_result(exact);
        auto twice = take(detail::PagedTableCursor::open(epoch, "alpha", file,
                                                         {.max_page_reads = total + (total - binding)}));
        check_result(twice);
        success(twice.rewind());
        check_result(twice);
        success(twice.rewind());
        rejects(twice.find_primary(key), ErrorCode::limit, "rewind preserves the exhausted allowance");
    }
}

/// Verify the typed native overflow envelope and the cursor's original per-page debit.
void verify_native_overflow_reads(paged::File& file) {
    using detail::PagedTableCursor;
    const auto epoch = take(file.pin_root_epoch());
    const auto label = long_label();
    const paged::OverflowOwner owner{1, 7, 0, label.size()};
    const paged::PageRef index_ref{
        (label.size() + paged::kOverflowChunkBytes - 1) / paged::kOverflowChunkBytes + 1, kGeneration};
    paged::PageImage ordinary_index;
    paged::PageImage native_index;
    success(file.read_snapshot_page(*epoch, index_ref, paged::PageKind::overflow_index, ordinary_index));
    const auto expected = take(paged::OverflowIndexView::open(ordinary_index, index_ref, kDatabase, owner));
    const auto actual = take(file.read_snapshot_overflow_index(*epoch, index_ref, owner, native_index));
    require(expected.owner() == actual.owner() && expected.size() == actual.size() && actual.size() > 1,
            "native overflow reads preserve the complete index and owner");
    paged::PageImage ordinary_chunk;
    paged::PageImage native_chunk;
    for (std::uint32_t ordinal = 0; ordinal < actual.size(); ++ordinal) {
        require(actual.chunk(ordinal) == expected.chunk(ordinal), "native overflow preserves chunk order");
        const auto ref = *actual.chunk(ordinal);
        success(file.read_snapshot_page(*epoch, ref, paged::PageKind::overflow_chunk, ordinary_chunk));
        const auto checked =
            take(paged::decode_overflow_chunk(ordinary_chunk, ref, kDatabase, owner, ordinal));
        const auto direct =
            take(file.read_snapshot_overflow_chunk(*epoch, ref, owner, ordinal, native_chunk));
        require(std::ranges::equal(checked, direct), "native overflow returns the same complete chunk bytes");
    }
    auto other_owner = owner;
    ++other_owner.column;
    const auto bad_index = paged::OverflowIndexView::open(ordinary_index, index_ref, kDatabase, other_owner);
    const auto bad_native_index =
        file.read_snapshot_overflow_index(*epoch, index_ref, other_owner, native_index);
    rejects(bad_index, ErrorCode::corruption, "generic overflow rejects the wrong body owner");
    rejects(bad_native_index, ErrorCode::corruption, "native overflow rejects the wrong body owner");
    require(bad_index.error().message == bad_native_index.error().message,
            "typed overflow body rejection retains the generic diagnostic");
    const auto first_ref = *expected.chunk(0);
    success(file.read_snapshot_page(*epoch, first_ref, paged::PageKind::overflow_chunk, ordinary_chunk));
    const auto wrong_ordinal = paged::decode_overflow_chunk(ordinary_chunk, first_ref, kDatabase, owner, 1);
    const auto wrong_native_ordinal =
        file.read_snapshot_overflow_chunk(*epoch, first_ref, owner, 1, native_chunk);
    rejects(wrong_ordinal, ErrorCode::corruption, "generic overflow rejects a mismatched ordinal");
    rejects(wrong_native_ordinal, ErrorCode::corruption, "native overflow rejects a mismatched ordinal");
    require(wrong_ordinal.error().message == wrong_native_ordinal.error().message,
            "typed overflow retains the generic chunk ordinal diagnostic");

    std::uint64_t requests = 0;
    const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        ++requests;
        return file.read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto reference = take(PagedTableCursor::open(epoch, "alpha", read));
    const auto first = take(reference.next());
    const auto first_budget = requests;
    const auto last = take(reference.next());
    const auto total_budget = requests;
    require(first && last && last->values.front() == Value{label} && total_budget > first_budget + 1,
            "generic oracle reaches overflow pages after the first row");
    for (auto budget = first_budget; budget < total_budget; ++budget) {
        const detail::PagedTableReadLimits limits{.max_page_reads = budget};
        auto ordinary = take(PagedTableCursor::open(epoch, "alpha", read, limits));
        auto native = take(PagedTableCursor::open(epoch, "alpha", file, limits));
        const auto ordinary_prefix = take(ordinary.next());
        const auto native_prefix = take(native.next());
        require(ordinary_prefix && native_prefix && ordinary_prefix->values == first->values &&
                    native_prefix->values == first->values,
                "the admitted prefix is identical before the overflow read");
        const auto rejected = ordinary.next();
        const auto native_rejected = native.next();
        rejects(rejected, ErrorCode::limit, "ordinary cursor exhausts the overflow allowance");
        rejects(native_rejected, ErrorCode::limit, "native cursor exhausts the same overflow allowance");
        require(rejected.error().message == native_rejected.error().message,
                "native overflow does not advance the first exhausted allowance");
    }
    auto native = take(PagedTableCursor::open(epoch, "alpha", file, {.max_page_reads = total_budget}));
    const auto native_first = take(native.next());
    const auto native_last = take(native.next());
    require(native_first && native_last && native_first->values == first->values &&
                native_last->values == last->values,
            "the exact logical page allowance yields the complete native TEXT value");
}

/// Compare native overflow windows to the original single-page order, including a failed bulk transfer.
void verify_overflow_windows(const std::filesystem::path& directory) {
    constexpr auto kChunks = std::size_t{10};
    constexpr auto kLength = (kChunks - 1) * paged::kOverflowChunkBytes + 17;
    const paged::OverflowOwner owner{1, 1, 0, kLength};
    std::vector<std::byte> input(kLength);
    for (std::size_t offset = 0; offset < input.size(); ++offset) {
        input[offset] = static_cast<std::byte>((offset + offset / paged::kOverflowChunkBytes) % 251);
    }

    struct Scenario {
        std::string_view name;
        bool fragmented;
        std::optional<std::size_t> wrong;
        bool short_file;
    };

    const std::array cases{Scenario{"overflow-window-contiguous", false, {}, false},
                           Scenario{"overflow-window-fragmented", true, {}, false},
                           Scenario{"overflow-window-late-corruption", false, 8, false},
                           Scenario{"overflow-window-short-read", false, {}, true},
                           Scenario{"overflow-window-earlier-corruption", false, 0, true}};
    for (const auto& test : cases) {
        Fixture fixture;
        std::array<paged::PageRef, kChunks> chunks;
        for (std::size_t ordinal = 0; ordinal < chunks.size(); ++ordinal) {
            if (test.fragmented && ordinal % 2 == 0 && ordinal != 0) {
                constexpr std::array padding{std::byte{1}};
                static_cast<void>(fixture.add(
                    paged::encode_page(paged::PageKind::row, fixture.next(), kDatabase, padding)));
            }
            auto chunk_owner = owner;
            if (test.wrong == ordinal) {
                ++chunk_owner.row;
            }
            const auto offset = ordinal * paged::kOverflowChunkBytes;
            const auto bytes =
                std::span{input}.subspan(offset, std::min(paged::kOverflowChunkBytes, input.size() - offset));
            chunks[ordinal] = fixture.add(paged::encode_overflow_chunk(
                fixture.next(), kDatabase, chunk_owner, static_cast<std::uint32_t>(ordinal), bytes));
        }
        const auto ref = fixture.add(paged::encode_overflow_index(fixture.next(), kDatabase, owner, chunks));
        fixture.root({});
        const auto path = directory / (std::string{test.name} + ".gsdb");
        const auto file = take(paged::File::create(path, kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
        const auto epoch = take(file->pin_root_epoch());
        paged::PageImage index_page;
        const auto index = take(file->read_snapshot_overflow_index(*epoch, ref, owner, index_page));
        if (test.short_file) {
            // Simulate an interrupted native transfer while the fixture's anchor and index remain pinned.
            std::filesystem::resize_file(path, take(paged::main_extent(chunks.front().id)));
        }

        struct Observation {
            Result<void> outcome;
            std::vector<std::byte> bytes;
            std::vector<paged::PageRef> requests;
        };

        const auto observe = [&](bool batched, const paged::RootEpoch& snapshot, std::size_t length,
                                 std::uint64_t budget) {
            Observation result{
                .outcome = {}, .bytes = std::vector<std::byte>(length, std::byte{0xff}), .requests = {}};
            const std::function<Result<void>(paged::PageRef, std::size_t)> admit =
                [&](paged::PageRef page, std::size_t extent) -> Result<void> {
                require(extent == paged::kPageBytes, "overflow always charges one complete page");
                result.requests.push_back(page);
                if (result.requests.size() > budget) {
                    return paged::page_error(ErrorCode::limit, "test overflow allowance exhausted");
                }
                return {};
            };
            if (batched) {
                result.outcome =
                    file->read_snapshot_overflow_into(snapshot, index, result.bytes, budget, admit);
            } else {
                result.outcome = paged::read_checked_overflow_into(
                    index, 0, result.bytes,
                    [&](paged::PageRef page, std::uint32_t ordinal,
                        paged::PageImage& scratch) -> Result<std::span<const std::byte>> {
                        if (auto charged = admit(page, scratch.size()); !charged) {
                            return std::unexpected(std::move(charged.error()));
                        }
                        return file->read_snapshot_overflow_chunk(snapshot, page, owner, ordinal, scratch);
                    });
            }
            return result;
        };
        const auto compare = [&](const paged::RootEpoch& snapshot, std::size_t length, std::uint64_t budget) {
            const auto single = observe(false, snapshot, length, budget);
            auto windowed = observe(true, snapshot, length, budget);
            require(single.outcome.has_value() == windowed.outcome.has_value() &&
                        single.bytes == windowed.bytes && single.requests == windowed.requests,
                    "windowed bytes and ordered page charges equal the original native prefix");
            if (!single.outcome) {
                require(single.outcome.error().code == windowed.outcome.error().code &&
                            single.outcome.error().message == windowed.outcome.error().message &&
                            single.outcome.error().offset == windowed.outcome.error().offset,
                        "native window fallback preserves the exact first reached error");
            }
            return windowed;
        };
        const auto full = compare(*epoch, input.size(), kChunks);
        if (test.wrong) {
            rejects(full.outcome, ErrorCode::corruption, "malformed reached chunk rejects in ordinal order");
            require(full.requests.size() == *test.wrong + 1,
                    "no logical page is reached after malformed chunk rejection");
        } else if (test.short_file) {
            rejects(full.outcome, ErrorCode::corruption,
                    "a short transfer reaches the original native truncation error");
            require(full.outcome.error().message == "truncated database file" && full.requests.size() == 2,
                    "one successful prefix precedes the original missing physical page diagnostic");
        } else {
            require(full.outcome.has_value() && full.bytes == input && full.requests.size() == kChunks,
                    "contiguous and fragmented windows copy every exact value byte");
            const auto prefix = compare(*epoch, 8 * paged::kOverflowChunkBytes + 5, 9);
            require(prefix.outcome.has_value() && prefix.requests.size() == 9 &&
                        std::ranges::equal(prefix.bytes, std::span{input}.first(prefix.bytes.size())),
                    "a short requested range does not consume an untouched chunk");
            for (const auto budget : {std::uint64_t{0}, std::uint64_t{1}, std::uint64_t{7}}) {
                const auto limited = compare(*epoch, input.size(), budget);
                rejects(limited.outcome, ErrorCode::limit,
                        "the native window settles the exact page allowance");
                require(limited.requests.size() == budget + 1,
                        "the first logical request beyond the allowance is rejected");
            }
            const auto foreign_registry = take(paged::EpochRegistry::create(kDatabase, 1));
            const auto foreign = take(foreign_registry->register_epoch(fixture.anchor, fixture.roots));
            const auto stale = compare(*foreign, input.size(), kChunks);
            rejects(stale.outcome, ErrorCode::invalid_argument, "a foreign epoch cannot authorize a window");
            require(stale.requests.size() == 1, "stale snapshot fails at its first reached chunk");
        }
    }
}

/// A shared binding preserves metadata charges and the exact native snapshot authority.
void verify_native_binding_cache(const std::filesystem::path& directory) {
    using detail::PagedTableCursor;
    using detail::PagedTableReadLimits;
    constexpr std::string_view name = "alpha";
    const auto fixture = fixture_for();
    const auto file = take(paged::File::create(directory / "catalog-binding-cache.gsdb", kDatabase));
    success(file->commit(fixture.anchor, fixture.pages));
    const auto epoch = take(file->pin_root_epoch());
    detail::PagedTableBindingCache cache;
    const auto cached = [&](const auto& owner, PagedTableReadLimits limits = {}) {
        return PagedTableCursor::open(owner, name, *file, limits, &cache);
    };
    const auto retained = take(cached(epoch));
    const auto same_limit = [](const auto& ordinary, const auto& reused) {
        rejects(ordinary, ErrorCode::limit, "the ordinary route exhausts the checked allowance");
        rejects(reused, ErrorCode::limit, "retention cannot bypass the checked allowance");
        require(ordinary.error().message == reused.error().message &&
                    ordinary.error().offset == reused.error().offset,
                "retention preserves the first checked diagnostic");
    };

    std::uint64_t requests = 0;
    const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        ++requests;
        return file->read_snapshot_page(*epoch, ref, kind, bytes);
    };
    const auto bound = take(PagedTableCursor::open(epoch, name, read));
    const auto metadata_requests = requests;
    require(bound.schema().table_name == name && metadata_requests > 0,
            "the callback observes the original metadata page requests");
    auto exact_binding = take(cached(epoch, {.max_page_reads = metadata_requests}));
    require(&exact_binding.schema() == &retained.schema(),
            "equal owner and limits share the checked binding");
    rejects(exact_binding.next(), ErrorCode::limit, "an exact binding allowance leaves no data requests");
    const PagedTableReadLimits short_binding{.max_page_reads = metadata_requests - 1};
    same_limit(PagedTableCursor::open(epoch, name, *file, short_binding), cached(epoch, short_binding));

    for (const auto& key : std::array{Value{std::int64_t{80}}, Value{std::int64_t{9}}}) {
        requests = 0;
        auto reference = take(PagedTableCursor::open(epoch, name, read));
        const auto expected = take(reference.find_primary(key));
        const auto exact_budget = requests;
        require(exact_budget > 2 * metadata_requests, "the oracle observes both bindings and data");
        auto exact = take(cached(epoch, {.max_page_reads = exact_budget}));
        require(&exact.schema() == &retained.schema(), "a point cursor starts from the same binding");
        const auto observed = take(exact.find_primary(key));
        require(observed.has_value() == expected.has_value() &&
                    (!observed || observed->values == expected->values) && !take(exact.next()),
                "the exact total allowance returns the ordinary point outcome");

        const PagedTableReadLimits short_point{.max_page_reads = exact_budget - 1};
        auto ordinary = take(PagedTableCursor::open(epoch, name, read, short_point));
        auto limited = take(cached(epoch, short_point));
        require(&limited.schema() == &retained.schema(), "the short point can still reuse metadata");
        same_limit(ordinary.find_primary(key), limited.find_primary(key));
        rejects(limited.next(), ErrorCode::closed, "the first point failure closes the reused cursor");
    }

    const paged::PageRef next_root{fixture.anchor.high_water + 1U, kGeneration + 1U};
    const paged::Anchor next{next_root.birth, next_root.id, kDatabase, next_root};
    auto roots = fixture.roots;
    roots.generation = next.generation;
    roots.high_water = next.high_water;
    roots.previous_root = fixture.anchor.root;
    const std::array<paged::PageImage, 1> images{take(paged::encode_root_set(next, roots))};
    success(file->commit(next, images));
    const auto next_epoch = take(file->pin_root_epoch());
    const auto successor = take(cached(next_epoch));
    require(&successor.schema() != &retained.schema(),
            "a successor requalifies the same table even with unchanged metadata coordinates");
    const std::shared_ptr<const paged::RootEpoch> alias(epoch, next_epoch.get());
    const auto aliased = take(cached(alias));
    require(&aliased.schema() != &retained.schema(),
            "an aliased control block still requires the exact epoch object");
    const auto aliased_again = take(cached(alias));
    require(&aliased_again.schema() != &aliased.schema(),
            "an alias to a separately owned epoch cannot publish a binding");
    const auto pinned = take(cached(epoch));
    require(&pinned.schema() == &retained.schema(), "the old pinned epoch can still share its own proof");

    const auto tighter_schema = take(cached(epoch, {.schema_bytes = kBytes}));
    require(&tighter_schema.schema() != &retained.schema(), "a changed schema allowance rebinds");
    const PagedTableReadLimits no_schema_bytes{.schema_bytes = 0};
    same_limit(PagedTableCursor::open(epoch, name, *file, no_schema_bytes), cached(epoch, no_schema_bytes));

    const auto other = take(paged::File::create(directory / "foreign-binding-cache.gsdb", kDatabase));
    success(other->commit(fixture.anchor, fixture.pages));
    const auto other_epoch = take(other->pin_root_epoch());
    require(other_epoch->anchor() == epoch->anchor(), "the foreign file shares numeric coordinates");
    rejects(PagedTableCursor::open(epoch, name, *other, {}, &cache), ErrorCode::invalid_argument,
            "a matching entry cannot authorize the epoch on another file");
    const auto unrelated = take(PagedTableCursor::open(other_epoch, name, *other, {}, &cache));
    require(&unrelated.schema() != &retained.schema(), "equal coordinates in separate owners cannot share");
}

/// Compare owning retained BIGINT hits and a sparse mutation probe with checked point reads.
void verify_native_bigint_point_cache(const std::filesystem::path& path, bool consolidated) {
    using detail::PagedTableBindingCacheTestAccess;
    using detail::PagedTableCursor;
    using detail::PagedTableReadLimits;
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE points (a BIGINT NOT NULL, id BIGINT PRIMARY KEY, b BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO points VALUES (3, 9, 2), (7, 4, 8), (13, 1, 14)"));
        if (consolidated) {
            success(db.consolidate());
        }
    }
    const auto file = take(paged::File::open(path));
    const auto epoch = take(file->pin_root_epoch());
    const auto metadata = take(detail::read_paged_catalog_metadata(*file, *epoch, {}));
    require(metadata.tables.size() == 1, "the native point fixture owns one checked table");
    const auto& descriptor = metadata.tables.front().table;
    require(descriptor.segment_manifest.is_null() != consolidated,
            "the point fixture uses the requested physical placement");
    const Value key{std::int64_t{4}};
    const std::vector<Value> expected{std::int64_t{7}, std::int64_t{4}, std::int64_t{8}};
    std::uint64_t requests = 0;
    const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        ++requests;
        return file->read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto ordinary = take(PagedTableCursor::open(epoch, "points", read));
    const auto original = take(ordinary.find_primary(key));
    require(original && original->values == expected, "the ordinary point reads all checked integer cells");
    const auto full_budget = requests;
    detail::PagedTableBindingCache dense_cache;
    constexpr PagedTableReadLimits dense_limits{.max_row_visits = 3, .row_bytes = 27};
    const auto dense = [&](const auto& owner, PagedTableReadLimits limits) {
        return take(PagedTableCursor::open(owner, "points", *file, limits, &dense_cache));
    };
    std::array<std::int64_t, 3> dense_scratch;
    {
        auto incomplete = dense(epoch, dense_limits);
        require(!incomplete.reuse_or_observe_small_dense_source() &&
                    take(incomplete.next_dense_bigint_source(dense_scratch)),
                "an incomplete source capture cannot establish a reusable extent");
    }
    auto cold_source = dense(epoch, dense_limits);
    require(!cold_source.reuse_or_observe_small_dense_source(),
            "a fresh complete source must be checked first");
    while (take(cold_source.next_dense_bigint_source(dense_scratch))) {
    }
    auto reused_source = dense(epoch, dense_limits);
    const auto small = reused_source.reuse_or_observe_small_dense_source();
    const std::array<std::int64_t, 9> dense_values{3, 9, 2, 7, 4, 8, 13, 1, 14};
    const std::array<std::uint64_t, 3> dense_ids{1, 2, 3};
    require(small && std::ranges::equal(small->cells, dense_values) &&
                std::ranges::equal(small->row_ids, dense_ids) && !take(reused_source.next()),
            "complete small source reuse retains exact native lanes and ended cursor state");
    if (!consolidated) {
        require(take(reused_source.find_staged_primary_identity(key)) == 2,
                "the reused ended source preserves the ordinary staged primary lookup");
    }
    auto tight_source = dense(epoch, {.max_row_visits = 3, .row_bytes = 26});
    require(!tight_source.reuse_or_observe_small_dense_source(),
            "a tighter row allowance cannot reuse cells");
    rejects(tight_source.next_dense_bigint_source(dense_scratch), ErrorCode::limit,
            "a declined small source follows the checked ordinary byte rejection");
    detail::PagedTableBindingCache cache;
    const auto cached = [&](PagedTableReadLimits limits = {}) {
        return take(PagedTableCursor::open(epoch, "points", *file, limits, &cache));
    };

    auto first = cached();
    auto owned = take(first.find_primary(key));
    require(owned && owned->values == expected, "native binding retains a completed checked hit");
    require(!PagedTableBindingCacheTestAccess::has_point_memo(cache),
            "one completed cold point has no page memo owner");
    owned->values[0] = std::int64_t{999};
    auto exact = cached({.max_page_reads = full_budget, .row_bytes = 27});
    const auto repeated = take(exact.find_primary(key));
    require(repeated && repeated->values == expected,
            "retained hit returns an independent result at the exact page and row allowance");
    require(!PagedTableBindingCacheTestAccess::has_point_memo(cache),
            "a repeated single key does not allocate page memo ownership");
    auto probe = cached();
    const auto staged = take(probe.probe_mutation_point(descriptor, key));
    require(staged && staged->row_id == 2 && staged->values.values == expected,
            "sparse mutation borrows the same checked hit identity and original cells");

    const auto compare_rejection = [&](PagedTableReadLimits limits) {
        auto normal = take(PagedTableCursor::open(epoch, "points", *file, limits));
        auto retained = cached(limits);
        const auto a = normal.find_primary(key);
        const auto b = retained.find_primary(key);
        require(!a && !b && a.error().code == b.error().code && a.error().message == b.error().message,
                "a retained hit declines a tighter physical allowance in ordinary diagnostic order");
    };
    compare_rejection({.max_page_reads = full_budget - 1});
    compare_rejection({.row_bytes = 26});
    auto miss = cached();
    require(!take(miss.find_primary(Value{std::int64_t{5}})),
            "an exact hit witness cannot establish absence for a different key");
    auto again = cached();
    const auto again_row = take(again.find_primary(key));
    require(again_row && again_row->values == expected,
            "a rejected or absent point preserves the earlier checked hit");
    require(!PagedTableBindingCacheTestAccess::has_point_memo(cache),
            "a rejection or absent key cannot establish a second completed hit");

    // Alternate the repeatedly used key with two distinct checked keys, then reject a tighter allowance.
    bool memo_admitted = false;
    for (const auto other_key : {std::int64_t{9}, std::int64_t{1}, std::int64_t{9}}) {
        requests = 0;
        auto reference = take(PagedTableCursor::open(epoch, "points", read));
        const auto other_expected = take(reference.find_primary(Value{other_key}));
        const auto other_budget = requests;
        require(other_expected && other_budget > 0, "alternating point oracle has a checked hit");
        auto other_hit = cached({.max_page_reads = other_budget, .row_bytes = 27});
        const auto other_row = take(other_hit.find_primary(Value{other_key}));
        require(other_row && other_row->values == other_expected->values,
                "the alternate point retains its own checked cells and allowance");
        require(PagedTableBindingCacheTestAccess::has_point_memo(cache) == memo_admitted,
                "the initial distinct pair completes before allocating page memo ownership");
        auto hot = cached({.max_page_reads = full_budget, .row_bytes = 27});
        memo_admitted = true;
        require(PagedTableBindingCacheTestAccess::has_point_memo(cache),
                "a later binding can admit the fixed page memo after two distinct checked hits");
        const auto hot_row = take(hot.find_primary(key));
        require(hot_row && hot_row->values == expected,
                "alternating successful hits preserve the repeated key and its original values");
        const PagedTableReadLimits short_other{.max_page_reads = other_budget - 1};
        auto ordinary_other = take(PagedTableCursor::open(epoch, "points", *file, short_other));
        auto cached_other = cached(short_other);
        const auto ordinary_error = ordinary_other.find_primary(Value{other_key});
        const auto cached_error = cached_other.find_primary(Value{other_key});
        require(!ordinary_error && !cached_error &&
                    ordinary_error.error().code == cached_error.error().code &&
                    ordinary_error.error().message == cached_error.error().message,
                "an alternate retained key cannot override a shorter ordinary page allowance");
        auto mutation = cached();
        const auto hot_probe = take(mutation.probe_mutation_point(descriptor, key));
        require(hot_probe && hot_probe->row_id == 2 && hot_probe->values.values == expected,
                "recency and rejected alternate reads preserve the checked mutation identity");
    }

    // A prepared cursor retains its exact binding and optional memo even after the cache handle retires.
    std::optional<PagedTableCursor> detached;
    {
        detail::PagedTableBindingCache transient;
        for (const auto candidate : {std::int64_t{4}, std::int64_t{9}}) {
            auto first_hit = take(PagedTableCursor::open(epoch, "points", *file, {}, &transient));
            require(take(first_hit.find_primary(Value{candidate})).has_value(), "checked distinct point hit");
        }
        detached.emplace(take(PagedTableCursor::open(epoch, "points", *file, {}, &transient)));
        require(PagedTableBindingCacheTestAccess::has_point_memo(transient),
                "the distinct point pair admits a retained cursor memo");
    }
    const auto detached_row = take(detached->find_primary(Value{std::int64_t{1}}));
    require(detached_row && detached_row->values ==
                                std::vector<Value>{std::int64_t{13}, std::int64_t{1}, std::int64_t{14}},
            "the varying point lookup retains checked memo ownership through cursor lifetime");

    // The same table coordinates in a successor root require their own page and point admission.
    const auto prior_anchor = epoch->anchor();
    const paged::PageRef next_root{prior_anchor.high_water + 1U, prior_anchor.generation + 1U};
    const paged::Anchor next{next_root.birth, next_root.id, prior_anchor.identity, next_root,
                             prior_anchor.mode};
    auto roots = epoch->roots();
    roots.generation = next.generation;
    roots.high_water = next.high_water;
    roots.previous_root = prior_anchor.root;
    roots.previous_high_water = prior_anchor.high_water;
    roots.previous_mode = prior_anchor.mode;
    const std::array<paged::PageImage, 1> images{take(paged::encode_root_set(next, roots))};
    success(file->commit(next, images));
    const auto successor = take(file->pin_root_epoch());
    auto fresh_dense = dense(successor, dense_limits);
    require(!fresh_dense.reuse_or_observe_small_dense_source(),
            "an unchanged table in a new epoch still requires a new complete source proof");
    const Value evicted{std::int64_t{1}};
    const std::vector<Value> evicted_values{std::int64_t{13}, std::int64_t{1}, std::int64_t{14}};
    for (const auto& owner : {successor, epoch}) {
        auto normal = take(PagedTableCursor::open(owner, "points", *file));
        auto retained = take(PagedTableCursor::open(owner, "points", *file, {}, &cache));
        const auto ordinary_row = take(normal.find_primary(evicted));
        const auto retained_row = take(retained.find_primary(evicted));
        require(ordinary_row && retained_row && ordinary_row->values == evicted_values &&
                    retained_row->values == evicted_values,
                "point-page evidence changes owner only through an exact checked lookup");
        auto smaller = take(PagedTableCursor::open(owner, "points", *file, {.row_bytes = 26}, &cache));
        auto smaller_normal = take(PagedTableCursor::open(owner, "points", *file, {.row_bytes = 26}));
        const auto a = smaller_normal.find_primary(evicted);
        const auto b = smaller.find_primary(evicted);
        require(!a && !b && a.error().code == b.error().code && a.error().message == b.error().message,
                "point-page evidence retains the ordinary first row-byte rejection after owner change");
    }
}

/// Builds three live TEXT rows and an index that omits one of them.
Fixture text_gap_fixture(const Value& omitted) {
    Fixture fixture;
    constexpr std::uint64_t table = 1;
    const std::array columns{Column{"key", SqlType::text, true, false}};
    const std::array<Value, 1> lower{std::string{"a\0a", 3}};
    const std::array<Value, 1> upper{std::string{"a\0z", 3}};
    const auto row = fixture.next();
    const auto first = take(paged::encode_row_values(upper, columns, row, {}, std::nullopt, kBytes));
    const auto second =
        take(paged::encode_row_values(std::span{&omitted, 1}, columns, row, {}, std::nullopt, kBytes));
    const auto third = take(paged::encode_row_values(lower, columns, row, {}, std::nullopt, kBytes));
    const std::array records{paged::RowRecordImage{1, kGeneration, first.record},
                             paged::RowRecordImage{2, kGeneration, second.record},
                             paged::RowRecordImage{3, kGeneration, third.record}};
    require(fixture.add(paged::encode_row_page(row, kDatabase, table, kSchemaVersion, records)) == row,
            "TEXT gap rows share a checked row page");
    const std::array entries{paged::RowDirectoryEntry{1, kGeneration, paged::RowRecordLocation{row, 1}},
                             paged::RowDirectoryEntry{2, kGeneration, paged::RowRecordLocation{row, 2}},
                             paged::RowDirectoryEntry{3, kGeneration, paged::RowRecordLocation{row, 3}}};
    const auto directory =
        fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, table, entries));
    const paged::PrimaryIndexBinding binding{table, kSchemaVersion, SqlType::text, 0};
    const std::array keys{paged::PrimaryIndexEntry{std::cref(lower.front()), 3},
                          paged::PrimaryIndexEntry{std::cref(upper.front()), 1}};
    const auto index =
        fixture.add(paged::encode_primary_index_leaf(fixture.next(), kDatabase, binding, keys));
    const auto definition = schema(fixture, "text_gap", columns, table);
    const auto descriptor = fixture.add(paged::encode_table_descriptor(
        fixture.next(), kDatabase,
        {table, kSchemaVersion, kGeneration, 3, StorageMode::row, definition, directory, index, {}}));
    const std::array names{paged::CatalogNameEntry{"text_gap", table, descriptor}};
    fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                         table);
    return fixture;
}

/// A checked native record scan can lend a bounded ordered short-key interval in its own epoch.
void observed_text_ranges(bool consolidated) {
    constexpr std::size_t count = 264;
    constexpr std::size_t batch = 128;
    constexpr std::uint64_t table = 1;
    const std::array columns{Column{"key", SqlType::text, true, false},
                             Column{"payload", SqlType::text, false, false}};
    Fixture fixture;
    std::vector<Row> values;
    values.reserve(count);
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        values.push_back(
            Row{{std::string{"k"} + std::to_string(1000 + ordinal * 2), std::to_string(ordinal)}});
    }
    std::vector<paged::RowDirectoryEntry> entries;
    std::vector<paged::PrimaryIndexEntry> keys;
    entries.reserve(count);
    keys.reserve(count);
    for (std::size_t first = 0; first < count; first += batch) {
        const auto page = fixture.next();
        std::vector<paged::EncodedRowValues> encoded;
        std::vector<paged::RowRecordImage> records;
        encoded.reserve(batch);
        records.reserve(batch);
        for (auto ordinal = first; ordinal < std::min(first + batch, count); ++ordinal) {
            encoded.push_back(take(
                paged::encode_row_values(values[ordinal].values, columns, page, {}, std::nullopt, kBytes)));
            const auto row_id = static_cast<std::uint64_t>(ordinal + 1);
            records.push_back({row_id, kGeneration, encoded.back().record});
            entries.push_back({row_id, kGeneration,
                               paged::RowRecordLocation{page, static_cast<std::uint16_t>(records.size())}});
            keys.push_back({std::cref(values[ordinal].values.front()), row_id});
        }
        require(fixture.add(paged::encode_row_page(page, kDatabase, table, kSchemaVersion, records)) == page,
                "the short TEXT fixture keeps its checked record coordinates");
    }
    const auto directory =
        fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, table, entries));
    const paged::PrimaryIndexBinding index_binding{table, kSchemaVersion, SqlType::text, 0};
    constexpr std::size_t leaf_size = 44;
    std::vector<paged::PrimaryIndexChild> leaves;
    for (std::size_t first = 0; first < count; first += leaf_size) {
        const auto group = std::span{keys}.subspan(first, std::min(leaf_size, count - first));
        const auto leaf =
            fixture.add(paged::encode_primary_index_leaf(fixture.next(), kDatabase, index_binding, group));
        leaves.push_back({group.front().key, leaf});
    }
    const auto index =
        fixture.add(paged::encode_primary_index_branch(fixture.next(), kDatabase, index_binding, 1, leaves));
    const auto definition = schema(fixture, "text_order", columns, table);
    const auto descriptor = fixture.add(paged::encode_table_descriptor(fixture.next(), kDatabase,
                                                                       {table,
                                                                        kSchemaVersion,
                                                                        kGeneration,
                                                                        count,
                                                                        StorageMode::hybrid,
                                                                        definition,
                                                                        directory,
                                                                        index,
                                                                        {},
                                                                        consolidated ? count : 0}));
    const std::array names{paged::CatalogNameEntry{"text_order", table, descriptor}};
    fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                         table);

    struct Scratch {
        std::filesystem::path root;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(root, ignored);
        }
    } scratch{take(platform::create_private_scratch(std::filesystem::temp_directory_path()))};

    const auto path = scratch.root / "text-order.gsdb";
    const auto file = take(paged::File::create(path, kDatabase));
    success(file->commit(fixture.anchor, fixture.pages));
    const auto epoch = take(file->pin_root_epoch());
    const paged::PrimaryIndexPageReader direct_read = [&](paged::PageRef ref, paged::PageKind kind,
                                                          std::span<std::byte> bytes) {
        return file->read_snapshot_page(*epoch, ref, kind, bytes);
    };
    const paged::PrimaryIndexNodeReader displaced = [&](paged::PageRef, paged::PageImage& scratch,
                                                        const paged::PrimaryIndexPageReader& reader) {
        return file->read_snapshot_primary_index(*epoch, leaves.front().page, index_binding, scratch, reader);
    };
    const auto wrong = paged::lookup_primary_index(index, kDatabase, index_binding,
                                                   values.front().values.front(), direct_read, &displaced);
    rejects(wrong, ErrorCode::corruption, "a typed opener cannot substitute a distinct checked node");
    detail::PagedTableBindingCache bindings;
    using Cursor = detail::PagedTableCursor;
    const Cursor::TextRange exact{"k1100", "k1110", true, false};
    const auto open = [&](detail::PagedTableReadLimits limits = {}) {
        return take(Cursor::open(epoch, "text_order", *file, limits, &bindings));
    };
    // Alternate across all six leaves, exceeding the three retained non-root slots.
    for (const auto ordinal : std::array<std::size_t, 9>{0, 44, 88, 132, 176, 220, 0, 132, 44}) {
        const auto& key = values[ordinal].values.front();
        auto cached = open();
        const auto hit = take(cached.find_primary(key));
        require(hit && hit->values == values[ordinal].values,
                "an exact retained node traversal preserves checked values across node eviction");
    }
    const auto& edge_key = values[132].values.front();
    std::uint64_t point_requests = 0;
    const auto point_reader = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        ++point_requests;
        return file->read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto callback = take(Cursor::open(epoch, "text_order", point_reader));
    const auto callback_hit = take(callback.find_primary(edge_key));
    require(callback_hit && callback_hit->values == values[132].values && point_requests > 1,
            "the original point-reader trace supplies the logical allowance");
    auto exact_point = open({.max_page_reads = point_requests});
    const auto exact_hit = take(exact_point.find_primary(edge_key));
    require(exact_hit && exact_hit->values == values[132].values,
            "an exact native point budget includes all retained index requests");
    for (const auto limits : std::array{detail::PagedTableReadLimits{.max_page_reads = point_requests - 1},
                                        detail::PagedTableReadLimits{.row_bytes = 1}}) {
        auto ordinary = take(Cursor::open(epoch, "text_order", *file, limits));
        auto retained = open(limits);
        const auto a = ordinary.find_primary(edge_key);
        const auto b = retained.find_primary(edge_key);
        require(!a && !b && a.error().code == b.error().code && a.error().message == b.error().message,
                "retained nodes keep the first ordinary page and row limit diagnostics");
    }
    {
        auto cursor = open();
        require(!cursor.read_observed_text_range(0, exact),
                "a cold binding has no complete text observation");
        cursor.observe_text_order(0);
        require(take(cursor.next()).has_value(), "one row alone cannot qualify a complete source");
    }
    require(!open().read_observed_text_range(0, exact), "a partial observation never becomes reusable");
    {
        auto miss = open();
        require(!take(miss.find_primary(Value{std::string{"missing"}})),
                "the ordinary miss checks every row");
    }
    const auto verify = [&](const Cursor::TextRange& range, std::size_t first, std::size_t size) {
        auto cursor = open();
        const auto selected = cursor.read_observed_text_range(0, range);
        require(selected && selected->live == count && selected->rows.size() == size &&
                    std::ranges::equal(selected->rows, std::span{values}.subspan(first, size), {},
                                       &Row::values, &Row::values),
                "the admitted TEXT range agrees with checked encounter keys and complete selected rows");
        const auto next = take(cursor.next());
        require(next && next->values == values.front().values,
                "a bounded read leaves the ordinary cursor fresh");
    };
    verify(exact, 50, 5);
    verify({"k1101", "k1111", true, true}, 51, 5);
    verify({"a", "k1000", true, true}, 0, 1);
    verify({"k1524", "z", false, false}, count - 1, 1);
    verify({"z", "zz", true, true}, 0, 0);
    require(!open().read_observed_text_range(0, {"a", "z", true, true}),
            "a broad interval declines before collection");
    require(!open({.max_row_visits = count - 1}).read_observed_text_range(0, exact) &&
                !open({.row_bytes = 1}).read_observed_text_range(0, exact),
            "a complete old observation cannot skip a tighter visit or row-byte allowance");
    std::uint64_t requests = 0;
    const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        ++requests;
        return file->read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto ordinary = take(Cursor::open(epoch, "text_order", read));
    while (take(ordinary.next())) {
    }
    require(requests > 1, "the ordinary oracle observes the full-source page allowance");
    auto limited = open({.max_page_reads = requests - 1});
    require(!limited.read_observed_text_range(0, exact),
            "an interval does not bypass the ordinary first page limit");
    auto limited_reference = take(Cursor::open(epoch, "text_order", read, {.max_page_reads = requests - 1}));
    const auto first_error = [](Cursor& cursor) {
        auto row = cursor.next();
        while (row && *row) {
            row = cursor.next();
        }
        return row;
    };
    const auto a = first_error(limited);
    const auto b = first_error(limited_reference);
    rejects(a, ErrorCode::limit, "the original native scan reaches its ordinary page limit");
    rejects(b, ErrorCode::limit, "the callback scan reaches the same page limit");
    require(a.error().message == b.error().message,
            "the declined interval preserves the original first error");

    const paged::PageRef next_root{fixture.anchor.high_water + 1U, kGeneration + 1U};
    const paged::Anchor next{next_root.birth, next_root.id, kDatabase, next_root};
    auto roots = fixture.roots;
    roots.generation = next.generation;
    roots.high_water = next.high_water;
    roots.previous_root = fixture.anchor.root;
    const std::array<paged::PageImage, 1> images{take(paged::encode_root_set(next, roots))};
    success(file->commit(next, images));
    const auto current = take(file->pin_root_epoch());
    auto changed = take(Cursor::open(current, "text_order", *file, {}, &bindings));
    require(!changed.read_observed_text_range(0, exact), "a successor needs its own complete observation");
    changed.observe_text_order(0);
    while (take(changed.next())) {
    }
    require(take(Cursor::open(current, "text_order", *file, {}, &bindings))
                .read_observed_text_range(0, exact)
                .has_value(),
            "a complete ordinary ascending scan provides its owner's interval proof");
    verify(exact, 50, 5);
}

/// A completed native unary projection can conservatively certify its remaining replay allowance.
void verify_native_unary_replay(const std::filesystem::path& path) {
    using detail::PagedTableCursor;
    using detail::PagedTableReadLimits;
    const auto file = take(paged::File::open(path));
    const auto epoch = take(file->pin_root_epoch());
    constexpr std::array<std::size_t, 1> lane{1};
    const auto prepare = [&](PagedTableCursor& cursor) {
        success(
            cursor.prepare_projected_bigints(lane, PagedTableCursor::BigintProjection::include_row_records));
        require(!cursor.completed_projected_replay_fits(),
                "an incomplete unary scan permits no replay proof");
    };
    const auto visit = [](PagedTableCursor& cursor) {
        std::vector<std::int64_t> values;
        Row row;
        while (take(cursor.next_projected_bigints_into(row))) {
            values.push_back(std::get<std::int64_t>(row.values.front()));
        }
        return values;
    };
    const auto visit_typed = [](PagedTableCursor& cursor) {
        std::vector<std::int64_t> values;
        std::int64_t lane_value = 0;
        while (take(cursor.next_projected_bigint_into(lane_value))) {
            values.push_back(lane_value);
        }
        return values;
    };
    std::uint64_t requests = 0;
    std::vector<std::pair<paged::PageRef, paged::PageKind>> trace;
    const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        ++requests;
        trace.emplace_back(ref, kind);
        return file->read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto callback = take(PagedTableCursor::open(epoch, "points", read));
    prepare(callback);
    const auto expected = visit(callback);
    require(expected.size() == 3 && !callback.completed_projected_replay_fits(),
            "a callback traversal cannot certify native replay allowance");
    const auto expected_trace = trace;
    requests = 0;
    trace.clear();
    auto typed_callback = take(PagedTableCursor::open(epoch, "points", read));
    prepare(typed_callback);
    require(visit_typed(typed_callback) == expected && !typed_callback.completed_projected_replay_fits() &&
                trace == expected_trace && requests == expected_trace.size(),
            "typed projection preserves complete callback page order and exact value oracle");
    auto exhausted = take(
        PagedTableCursor::open(epoch, "points", *file, PagedTableReadLimits{.max_page_reads = requests}));
    prepare(exhausted);
    require(visit_typed(exhausted) == expected && !exhausted.completed_projected_replay_fits(),
            "a successful full scan can exhaust its replay allowance");
    success(exhausted.rewind());
    rejects(exhausted.next_projected_bigints(), ErrorCode::limit,
            "ordinary replay observes its exhausted budget");

    const auto ample =
        requests * 2 + paged::column_segment_unary_replay_page_bound(callback.consolidated_rows());
    auto certified =
        take(PagedTableCursor::open(epoch, "points", *file, PagedTableReadLimits{.max_page_reads = ample}));
    prepare(certified);
    require(visit_typed(certified) == expected && certified.completed_projected_replay_fits(),
            "complete native unary scan certifies sufficient replay allowance");
    success(certified.rewind());
    require(visit(certified) == expected && !certified.completed_projected_replay_fits(),
            "certified ordinary replay succeeds and cannot issue a first-pass proof again");

    auto mixed = take(PagedTableCursor::open(epoch, "points", *file));
    prepare(mixed);
    require(take(mixed.next()).has_value(), "mixed fixture starts with a full-width row");
    require(visit(mixed).size() == expected.size() - 1 && !mixed.completed_projected_replay_fits(),
            "mixed cursor readers cannot establish the single-lane proof");
}

/// Reuse requires an exact owner and admitted traversal even for an index miss.
void verify_text_primary_gaps() {
    struct Scratch {
        std::filesystem::path root;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(root, ignored);
        }
    } scratch{take(platform::create_private_scratch(std::filesystem::temp_directory_path()))};

    const Value first{std::string{"a\0m", 3}};
    const Value another{std::string{"a\0q", 3}};
    const Value endpoint{std::string{"a\0z", 3}};
    const Value outside{std::string{"b"}};
    const auto fixture = text_gap_fixture(outside);
    const auto file = take(paged::File::create(scratch.root / "text-gap.gsdb", kDatabase));
    success(file->commit(fixture.anchor, fixture.pages));
    const auto epoch = take(file->pin_root_epoch());
    detail::PagedTextPrimaryGaps gaps;
    detail::PagedTableBindingCache bindings;
    std::optional<detail::PagedTextPrimaryGap> learned;
    const auto probe = [&](const Value& key, detail::PagedTableReadLimits limits = {}) {
        return take(detail::PagedTableCursor::open(epoch, "text_gap", *file, limits, &bindings))
            .find_primary(key, gaps, learned);
    };
    require(!take(probe(first)) && learned, "a checked miss learns an open binary interval");
    gaps.gaps.front().emplace(std::move(*learned));
    learned.reset();
    require(!take(probe(another)) && !learned, "a distinct key in the same interval reuses its proof");
    const auto row = take(probe(endpoint));
    require(row && row->values == std::vector<Value>{endpoint} && !learned,
            "an exact endpoint still returns the checked index row");
    const auto binary = take(probe(Value{std::string{"a\0a", 3}}));
    require(binary && binary->values == std::vector<Value>{Value{std::string{"a\0a", 3}}},
            "a retained binary TEXT index view preserves the embedded-zero endpoint");
    const auto omitted = probe(outside);
    rejects(omitted, ErrorCode::corruption, "an omitted live row outside a gap is never skipped");
    require(omitted.error().message == "paged index omits a matching live row" && !learned,
            "a rejected ordinary confirmation cannot supply a gap");

    std::uint64_t requests = 0;
    const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        ++requests;
        return file->read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto reference = take(detail::PagedTableCursor::open(epoch, "text_gap", read));
    require(!take(reference.find_primary(another)), "the callback oracle confirms the same absent key");
    require(requests > 0, "the page limit oracle observes native page requests");
    require(!take(probe(another, {.max_page_reads = requests})) && !learned,
            "gap reuse admits precisely the ordinary page allowance");
    const detail::PagedTableReadLimits tight{.max_page_reads = requests - 1};
    auto ordinary = take(detail::PagedTableCursor::open(epoch, "text_gap", read, tight));
    const auto expected = ordinary.find_primary(another);
    const auto limited = probe(another, tight);
    rejects(expected, ErrorCode::limit, "the ordinary confirmation needs all reached requests");
    rejects(limited, ErrorCode::limit, "a gap cannot bypass the checked page allowance");
    require(expected.error().message == limited.error().message &&
                expected.error().offset == limited.error().offset && !learned,
            "a tight page allowance retains the ordered diagnostic");
    rejects(probe(another, {.max_row_visits = 2}), ErrorCode::limit,
            "a gap proved under a different visit allowance cannot skip a limit");
    rejects(probe(another, {.row_bytes = 1}), ErrorCode::limit,
            "a gap proved under a different row-byte allowance cannot skip decoding");

    const paged::PageRef next_root{fixture.anchor.high_water + 1U, kGeneration + 1U};
    const paged::Anchor next{next_root.birth, next_root.id, kDatabase, next_root};
    auto roots = fixture.roots;
    roots.generation = next.generation;
    roots.high_water = next.high_water;
    roots.previous_root = fixture.anchor.root;
    const std::array<paged::PageImage, 1> images{take(paged::encode_root_set(next, roots))};
    success(file->commit(next, images));
    const auto current = take(file->pin_root_epoch());
    auto later = take(detail::PagedTableCursor::open(current, "text_gap", *file));
    require(!take(std::move(later).find_primary(another, gaps, learned)) && learned,
            "a new epoch has to prove an interval even when it retains the same rows");
    require(!take(probe(another)) && !learned, "the retained old epoch can still consume its own proof");

    const auto other_fixture = text_gap_fixture(another);
    const auto other = take(paged::File::create(scratch.root / "other-gap.gsdb", kDatabase));
    success(other->commit(other_fixture.anchor, other_fixture.pages));
    const auto other_epoch = take(other->pin_root_epoch());
    require(other_epoch->anchor() == epoch->anchor(), "the two files share numeric anchor coordinates");
    auto other_cursor = take(detail::PagedTableCursor::open(other_epoch, "text_gap", *other, {}, &bindings));
    rejects(std::move(other_cursor).find_primary(another, gaps, learned), ErrorCode::corruption,
            "another file with matching coordinates must detect its own omitted live row");
}

/// Checks that durable high water survives file reopen and can exceed live IDs.
void local_and_persisted() {
    auto fixture = fixture_for();
    verify_visitor([&](const PagedCatalogVisitor& visitor) -> Result<PagedCatalogSummary> {
        auto summary = take(fixture.read({}, visitor));
        require(summary.table_id_high_water == 3, "the populated graph carries a checked table counter");
        return summary;
    });
    require(
        fixture.row_page_reads == 1 && fixture.index_page_reads == 7,
        "a repeated physical row page is reused while each expected point and full index path is checked");
    fixture = fixture_for(Flaw::none, 58);
    const auto* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
    const auto parent =
        configured ? std::filesystem::path{configured} : std::filesystem::temp_directory_path();
    std::filesystem::create_directories(parent);

    struct Scratch {
        std::filesystem::path root;

        /// Removes the private fixture directory after its handles are released.
        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(root, ignored);
        }
    } scratch{take(platform::create_private_scratch(parent))};

    const auto path = scratch.root / "graph.gsdb";
    {
        const auto file = take(paged::File::create(path, kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
    }
    const auto file = take(paged::File::open(path));
    const auto row = take(read_paged_primary_row(*file, "alpha", std::int64_t{10}));
    require(row && row->values == std::vector<Value>{long_label(), std::int64_t{10}, 9.25, false},
            "reopen and read the complete typed row through the V3 page cache");
    verify_native_point_binding(*file);
    verify_native_overflow_reads(*file);
    verify_overflow_windows(scratch.root);
    verify_native_binding_cache(scratch.root);
    verify_native_bigint_point_cache(scratch.root / "point-cache-rows.gsdb", false);
    verify_native_bigint_point_cache(scratch.root / "point-cache-columns.gsdb", true);
    verify_native_unary_replay(scratch.root / "point-cache-rows.gsdb");
    verify_native_unary_replay(scratch.root / "point-cache-columns.gsdb");
    verify_visitor([&](const PagedCatalogVisitor& visitor) -> Result<PagedCatalogSummary> {
        auto summary = take(read_paged_catalog(*file, {}, visitor));
        require(summary.table_id_high_water == 58,
                "durable high water survives file reopen and can exceed live IDs");
        return summary;
    });
}

/// Exercises the full SQL owner reconstruction through durable V3 pages and checked key leaves.
void recover_sql_catalog() {
    struct Scratch {
        std::filesystem::path root;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(root, ignored);
        }
    } scratch{take(platform::create_private_scratch(std::filesystem::temp_directory_path()))};

    for (const auto prefix : {std::uint64_t{0}, std::uint64_t{1}, std::uint64_t{2}}) {
        const auto fixture = fixture_for(Flaw::none, 58, prefix);
        const auto path = scratch.root / ("recovered-" + std::to_string(prefix) + ".gsdb");
        {
            const auto file = take(paged::File::create(path, kDatabase));
            const auto empty = take(detail::measure_paged_catalog(*file));
            require(empty.anchor.generation == 0 && empty.bytes == detail::kCatalogEnvelopeBytes &&
                        empty.cells == 0 && empty.tables.empty(),
                    "empty file retains only the canonical catalog envelope");
            success(file->commit(fixture.anchor, fixture.pages));
        }
        const auto file = take(paged::File::open(path));
        const auto catalog = take(detail::recover_paged_catalog(*file));
        const auto extent = take(detail::measure_paged_catalog(*file));
        require(extent.anchor == fixture.anchor && extent.bytes == catalog.canonical_catalog_extent &&
                    extent.cells == 8 && extent.tables.size() == 3 && extent.tables.front().rows == 2 &&
                    extent.tables.front().cumulative_cells == 8 &&
                    extent.tables.back().cumulative_bytes == extent.bytes,
                "paged canonical bytes match resident recovery across logical prefix layouts");
        const auto& table = catalog.tables.at("alpha");
        require(catalog.generation == kGeneration && table.revision == kGeneration &&
                    table.row_ids.id_at(0) == 2 && table.row_ids.id_at(1) == 7 &&
                    table.row_ids.high_water() == 7,
                "recovery keeps the exact current generation and sparse stable row identities");
        require(table.delta.size() == 2 - prefix && (table.base ? table.base->row_count : 0) == prefix,
                "the consolidated prefix and row delta reopen under their own SQL owners");
        const auto row = [&](std::size_t ordinal) {
            std::vector<Value> values;
            Value scratch;
            for (std::size_t column = 0; column < table.columns.size(); ++column) {
                values.push_back(ordinal < prefix ? table.base->read_cell(ordinal, column, scratch)
                                                  : table.delta.read_cell(ordinal - prefix, column, scratch));
            }
            return values;
        };
        const auto first = row(0);
        require(first == std::vector<Value>{std::monostate{}, std::int64_t{80}, -0.0, true} &&
                    row(1) == std::vector<Value>{long_label(), std::int64_t{10}, 9.25, false} &&
                    std::bit_cast<std::uint64_t>(std::get<double>(first[2])) ==
                        std::bit_cast<std::uint64_t>(-0.0),
                "SQL recovery preserves typed values, signed zero, and RowId encounter order");
        if (prefix == 0) {
            const auto lookup = detail::probe_memory_primary_key(table, std::int64_t{10});
            require(lookup.admitted && lookup.row == 1, "checked leaf order installs a private lookup");
        }
    }

    for (const auto [flaw, prefix] :
         {std::pair{Flaw::key_wrong_row, std::uint64_t{0}}, std::pair{Flaw::none, std::uint64_t{3}}}) {
        const auto fixture = fixture_for(flaw, 3, prefix);
        const auto path = scratch.root / ("rejected-" + std::to_string(prefix) + ".gsdb");
        const auto file = take(paged::File::create(path, kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
        rejects(detail::recover_paged_catalog(*file), ErrorCode::corruption,
                "contradictory physical row ownership exposes no SQL catalog");
    }

    for (const auto flaw : {Flaw::row_schema, Flaw::row_slot, Flaw::row_count}) {
        const auto fixture = fixture_for(flaw);
        const auto path =
            scratch.root / ("rejected-row-" + std::to_string(std::to_underlying(flaw)) + ".gsdb");
        const auto file = take(paged::File::create(path, kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
        const auto ordinary = read_paged_catalog(*file);
        const auto direct = detail::recover_paged_catalog(*file);
        const auto measured = detail::measure_paged_catalog(*file);
        require(!ordinary && !direct && ordinary.error().code == ErrorCode::corruption &&
                    direct.error().code == ordinary.error().code &&
                    direct.error().message == ordinary.error().message && !measured &&
                    measured.error().code == direct.error().code &&
                    measured.error().message == direct.error().message,
                "private measurement preserves the ordinary row owner, slot or exact child count failure");
    }
}

/// A checked row lookup cannot replace the final index walk without consecutive full-tree coverage.
void checked_catalog_census_closure() {
    enum class Scenario { complete, extra_first, extra_middle, extra_last, bad_record, competing_key };
    const glifistore::test::ScratchDirectory scratch;
    constexpr std::size_t row_count = 4;
    const std::array columns{
        Column{"id", SqlType::bigint, true, false},  Column{"v1", SqlType::bigint, false, false},
        Column{"v2", SqlType::bigint, false, false}, Column{"v3", SqlType::bigint, false, false},
        Column{"v4", SqlType::bigint, false, false}, Column{"v5", SqlType::bigint, false, false},
        Column{"v6", SqlType::bigint, false, false}, Column{"v7", SqlType::bigint, false, false}};
    const std::array<std::int64_t, row_count> keys{10, 20, 30, 40};
    const paged::PrimaryIndexBinding binding{1, kSchemaVersion, SqlType::bigint, 0};
    for (const auto scenario : {Scenario::complete, Scenario::extra_first, Scenario::extra_middle,
                                Scenario::extra_last, Scenario::bad_record, Scenario::competing_key}) {
        Fixture fixture;
        const auto definition = schema(fixture, "dense_census", columns, 1);
        const auto row_page = fixture.next();
        std::array<std::vector<std::byte>, row_count> owned;
        std::vector<paged::RowRecordImage> records;
        std::vector<paged::RowDirectoryEntry> entries;
        for (std::size_t row = 0; row < row_count; ++row) {
            std::array<std::int64_t, 8> values{};
            for (std::size_t col = 0; col < values.size(); ++col) {
                values[col] = keys[row] + static_cast<std::int64_t>(col);
            }
            if (row == 1) {
                owned[row].resize(paged::compact_bigint_row_extent(values.size()));
                require(paged::try_encode_compact_bigint_row(values, owned[row]),
                        "encode checked compact carrier");
            } else if (row == 2) {
                values.back() = std::numeric_limits<std::int64_t>::min();
                owned[row].resize(paged::narrow_bigint_row_extent(values.size(), true));
                const auto size = paged::try_encode_narrow_bigint_row(values, owned[row]);
                require(size == owned[row].size(), "encode the exceptional narrow coordinate");
            } else {
                owned[row] = take(paged::encode_inline_bigint_row(values));
            }
            if (row == row_count - 1 &&
                (scenario == Scenario::bad_record || scenario == Scenario::competing_key)) {
                owned[row][owned[row].size() - paged::kInlineBigintCellBytes] = std::byte{0};
            }
            records.push_back({row + 1, kGeneration, owned[row]});
            entries.push_back({row + 1, kGeneration,
                               paged::RowRecordLocation{row_page, static_cast<std::uint16_t>(row + 1)}});
        }
        require(fixture.add(paged::encode_row_page(row_page, kDatabase, 1, kSchemaVersion, records)) ==
                    row_page,
                "the complete private row owner shares one immutable page");
        const auto directory =
            fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, 1, entries));
        std::vector<paged::BigintPrimaryIndexChild> leaves;
        const auto append_leaf = [&](std::span<const paged::BigintPrimaryIndexEntry> leaf) {
            const auto ref = fixture.add(
                paged::encode_bigint_primary_index_leaf(fixture.next(), kDatabase, binding, leaf));
            leaves.push_back({leaf.front().key, ref});
        };
        for (std::size_t row = 0; row < row_count; ++row) {
            if (row == 2 && scenario == Scenario::extra_middle) {
                const std::array extra{paged::BigintPrimaryIndexEntry{25, 2}};
                append_leaf(extra);
            }
            std::vector<paged::BigintPrimaryIndexEntry> leaf;
            if (row == 0 && scenario == Scenario::extra_first) {
                leaf.push_back({9, 1});
            }
            leaf.push_back({keys[row], row == 0 && scenario == Scenario::competing_key ? 2 : row + 1});
            if (row == row_count - 1 && scenario == Scenario::extra_last) {
                leaf.push_back({41, row_count});
            }
            append_leaf(leaf);
        }
        std::array<paged::BigintPrimaryIndexChild, 2> branches{};
        for (std::size_t i = 0; i < branches.size(); ++i) {
            const auto child = i == 0 ? std::span{leaves}.first(2) : std::span{leaves}.subspan(2);
            branches[i] = {child.front().minimum, fixture.add(paged::encode_bigint_primary_index_branch(
                                                      fixture.next(), kDatabase, binding, 1, child))};
        }
        const auto index = fixture.add(
            paged::encode_bigint_primary_index_branch(fixture.next(), kDatabase, binding, 2, branches));
        const auto descriptor = fixture.add(paged::encode_table_descriptor(
            fixture.next(), kDatabase,
            {1, kSchemaVersion, kGeneration, row_count, StorageMode::row, definition, directory, index, {}}));
        const std::array names{paged::CatalogNameEntry{"dense_census", 1, descriptor}};
        fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                             1);
        const auto path = scratch.path() / (std::to_string(std::to_underlying(scenario)) + ".gsdb");
        const auto file = take(paged::File::create(path, kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
        const auto epoch = take(file->pin_root_epoch());
        const auto ordinary = read_paged_catalog(*file);
        const auto current = detail::measure_paged_catalog(*file);
        const auto retained = detail::measure_paged_catalog(*file, *epoch);
        if (scenario == Scenario::complete) {
            const auto recovered = take(detail::recover_paged_catalog(*file));
            require(ordinary && current && retained && ordinary->primary_keys == row_count &&
                        current->bytes == recovered.canonical_catalog_extent &&
                        retained->bytes == current->bytes && retained->cells == row_count * columns.size(),
                    "two branch levels and all fixed carriers admit the exact complete extent");
        } else {
            require(!ordinary && !current && !retained && ordinary.error().code == ErrorCode::corruption &&
                        current.error().code == ordinary.error().code &&
                        retained.error().code == ordinary.error().code &&
                        current.error().message == ordinary.error().message &&
                        retained.error().message == ordinary.error().message,
                    "an incomplete closure or corrupt row preserves the ordinary first error");
            if (scenario == Scenario::competing_key) {
                require(current.error().message == "paged primary key does not resolve to its live row",
                        "the earlier exact key mismatch precedes a later malformed dense record");
            }
        }
    }
}

/// Same-leaf successors preserve exact typed hits and logical charges through two branch levels.
template <bool Pair> void checked_same_leaf_census() {
    using Key = std::conditional_t<Pair, paged::BigintPairKey, std::int64_t>;
    using IndexEntry = std::conditional_t<Pair, paged::BigintPairIndexEntry, paged::BigintPrimaryIndexEntry>;
    using Child = std::conditional_t<Pair, paged::BigintPairIndexChild, paged::BigintPrimaryIndexChild>;
    enum class Scenario { complete, inverted, extra, missing, malformed_record, competing_key };
    const test::ScratchDirectory scratch;
    constexpr std::size_t row_count = 8;
    const std::array columns{
        Column{"id", SqlType::bigint, !Pair, false}, Column{"v1", SqlType::bigint, false, false},
        Column{"v2", SqlType::bigint, false, false}, Column{"v3", SqlType::bigint, false, false},
        Column{"v4", SqlType::bigint, false, false}, Column{"v5", SqlType::bigint, false, false},
        Column{"v6", SqlType::bigint, false, false}, Column{"v7", SqlType::bigint, false, false}};
    constexpr std::array<std::size_t, 2> pair_columns{1, 0};
    constexpr std::array<std::int64_t, row_count> coordinates{-40, -30, -20, -10, 0, 10, 20, 30};
    const auto key_at = [](std::int64_t coordinate) -> Key {
        if constexpr (Pair) {
            return {coordinate < 0 ? -1 : 0, coordinate};
        } else {
            return coordinate;
        }
    };
    const paged::PrimaryIndexBinding binding{1, kSchemaVersion, SqlType::bigint, Pair ? 1U : 0U,
                                             Pair ? std::optional{0U} : std::nullopt};
    for (const auto scenario : {Scenario::complete, Scenario::inverted, Scenario::extra, Scenario::missing,
                                Scenario::malformed_record, Scenario::competing_key}) {
        Fixture fixture;
        const auto definition =
            schema(fixture, "same_leaf", columns, 1,
                   Pair ? std::span<const std::size_t>{pair_columns} : std::span<const std::size_t>{});
        const auto row_page = fixture.next();
        std::array<std::vector<std::byte>, row_count> owned;
        std::vector<paged::RowRecordImage> records;
        std::vector<paged::RowDirectoryEntry> locations;
        const auto encounter = [scenario](std::size_t ordinal) {
            return scenario == Scenario::inverted ? row_count - ordinal - 1 : ordinal;
        };
        for (std::size_t row = 0; row < row_count; ++row) {
            const auto coordinate = coordinates[encounter(row)];
            std::array<std::int64_t, 8> values{};
            for (std::size_t column = 0; column < values.size(); ++column) {
                values[column] = coordinate + static_cast<std::int64_t>(column);
            }
            if constexpr (Pair) {
                values[1] = key_at(coordinate)[0];
            }
            if (row == 1) {
                owned[row].resize(paged::compact_bigint_row_extent(values.size()));
                require(paged::try_encode_compact_bigint_row(values, owned[row]),
                        "same-leaf hit checks the compact fixed carrier");
            } else if (row == 2) {
                values.back() = std::numeric_limits<std::int64_t>::min();
                owned[row].resize(paged::narrow_bigint_row_extent(values.size(), true));
                require(paged::try_encode_narrow_bigint_row(values, owned[row]) == owned[row].size(),
                        "same-leaf hit checks the exceptional narrow carrier");
            } else {
                owned[row] = take(paged::encode_inline_bigint_row(values));
            }
            if ((row == 3 && scenario == Scenario::malformed_record) ||
                (row + 1 == row_count && scenario == Scenario::competing_key)) {
                owned[row][owned[row].size() - paged::kInlineBigintCellBytes] = std::byte{0};
            }
            records.push_back({row + 1, kGeneration, owned[row]});
            locations.push_back({row + 1, kGeneration,
                                 paged::RowRecordLocation{row_page, static_cast<std::uint16_t>(row + 1)}});
        }
        require(fixture.add(paged::encode_row_page(row_page, kDatabase, 1, kSchemaVersion, records)) ==
                    row_page,
                "all row carriers retain exact checked locators");
        const auto directory =
            fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, 1, locations));
        std::array<Child, 4> leaves{};
        for (std::size_t leaf = 0; leaf < leaves.size(); ++leaf) {
            const auto first = leaf * 2;
            std::vector<IndexEntry> entries{{key_at(coordinates[first]), encounter(first) + 1}};
            if (leaf == 0 && scenario == Scenario::extra) {
                entries.push_back({key_at(-35), 1});
            }
            if (leaf != 0 || scenario != Scenario::missing) {
                const auto row_id =
                    leaf == 0 && scenario == Scenario::competing_key ? 3 : encounter(first + 1) + 1;
                entries.push_back({key_at(coordinates[first + 1]), row_id});
            }
            const auto image = [&] {
                if constexpr (Pair) {
                    return paged::encode_bigint_pair_index_leaf(fixture.next(), kDatabase, binding, entries);
                } else {
                    return paged::encode_bigint_primary_index_leaf(fixture.next(), kDatabase, binding,
                                                                   entries);
                }
            };
            const auto ref = fixture.add(image());
            leaves[leaf] = {entries.front().key, ref};
        }
        const auto append_branch = [&](std::uint8_t height, std::span<const Child> children) {
            if constexpr (Pair) {
                return fixture.add(paged::encode_bigint_pair_index_branch(fixture.next(), kDatabase, binding,
                                                                          height, children));
            } else {
                return fixture.add(paged::encode_bigint_primary_index_branch(fixture.next(), kDatabase,
                                                                             binding, height, children));
            }
        };
        const std::array branches{Child{leaves[0].minimum, append_branch(1, std::span{leaves}.first(2))},
                                  Child{leaves[2].minimum, append_branch(1, std::span{leaves}.last(2))}};
        const auto index = append_branch(2, branches);
        const auto descriptor = fixture.add(paged::encode_table_descriptor(
            fixture.next(), kDatabase,
            {1, kSchemaVersion, kGeneration, row_count, StorageMode::row, definition, directory, index, {}}));
        const std::array names{paged::CatalogNameEntry{"same_leaf", 1, descriptor}};
        fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                             1);
        const auto path = scratch.path() / (std::to_string(std::to_underlying(scenario)) + ".gsdb");
        auto file = take(paged::File::create(path, kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
        const auto epoch = take(file->pin_root_epoch());
        // A callback reader keeps the step traversal as an independent control for native leaf visits.
        const auto missing = key_at(scenario == Scenario::missing ? -30 : -38);
        const auto compare_miss = [&](detail::PagedTableReadLimits limits) {
            const auto probe = [&](bool native) -> Result<std::optional<Row>> {
                auto source =
                    native ? detail::PagedTableCursor::open(epoch, "same_leaf", *file, limits)
                           : detail::PagedTableCursor::open(epoch, "same_leaf", fixture.reader(), limits);
                if (!source) {
                    return std::unexpected(std::move(source.error()));
                }
                if constexpr (Pair) {
                    return source->find_bigint_pair(missing);
                } else {
                    return source->find_primary(missing);
                }
            };
            const auto ordinary = probe(false);
            const auto candidate = probe(true);
            require(ordinary.has_value() == candidate.has_value(),
                    "native and stepped absence agree on the reached admission");
            if (!ordinary) {
                require(ordinary.error().code == candidate.error().code &&
                            ordinary.error().message == candidate.error().message &&
                            ordinary.error().offset == candidate.error().offset,
                        "native absence preserves the stepped locator and payload diagnostic");
            } else {
                require(!*ordinary && !*candidate,
                        "a missing gap survives every fully checked record and row charge");
            }
        };
        for (std::uint64_t pages = 0; pages <= 12; ++pages) {
            compare_miss({.max_page_reads = pages});
        }
        for (std::uint64_t visits = 0; visits <= row_count; ++visits) {
            compare_miss({.max_row_visits = visits});
        }
        compare_miss({.row_bytes = columns.size() * paged::kInlineBigintCellBytes - 1});
        compare_miss({.row_bytes = columns.size() * paged::kInlineBigintCellBytes});
        fixture.page_reads = 0;
        const auto ordinary = fixture.read();
        const auto maximum_reads = fixture.page_reads;
        for (std::uint64_t budget = 0; budget <= maximum_reads; ++budget) {
            const auto reference = read_paged_catalog(*file, {.max_page_reads = budget});
            std::uint64_t visits = 0;
            const PagedCatalogVisitor stage{.row = [&](const paged::TableDescriptor&, std::uint64_t,
                                                       std::uint64_t, const Row& row) -> Result<void> {
                require(row.values.size() == columns.size(), "private staging receives the entire row");
                ++visits;
                return {};
            }};
            const auto staged =
                detail::read_paged_consolidation_rows(*file, {.max_page_reads = budget}, stage);
            require(reference.has_value() == staged.has_value(), "consolidation retains index page charges");
            if (reference) {
                require(staged->page_reads == reference->page_reads && visits == reference->live_rows &&
                            staged->primary_keys == reference->primary_keys,
                        "staging visits every checked row and retains full index coverage");
            } else {
                require(staged.error().code == reference.error().code &&
                            staged.error().message == reference.error().message,
                        "staging reports the same first index, locator or budget failure");
            }
            const auto current = detail::measure_paged_catalog(*file, budget);
            const auto retained = detail::measure_paged_catalog(*file, *epoch, budget);
            require(reference.has_value() == current.has_value() &&
                        reference.has_value() == retained.has_value(),
                    "same-leaf reuse settles the original page debit at every boundary");
            if (!reference) {
                require(current.error().code == reference.error().code &&
                            current.error().message == reference.error().message &&
                            retained.error().code == reference.error().code &&
                            retained.error().message == reference.error().message,
                        "same-leaf reuse preserves the ordinary first reached diagnostic");
            }
        }
        const auto current = detail::measure_paged_catalog(*file);
        if (scenario == Scenario::complete || scenario == Scenario::inverted) {
            const auto recovered = take(detail::recover_paged_catalog(*file));
            require(
                ordinary && current && ordinary->live_rows == row_count &&
                    current->bytes == recovered.canonical_catalog_extent &&
                    current->cells == row_count * columns.size() && current->tables.size() == 1 &&
                    current->tables.front().ordered_composite_keys ==
                        (Pair && scenario == Scenario::complete),
                "fixed carriers and index ties preserve the complete logical extent and ordered-pair fact");
            const auto prior = epoch->anchor();
            const paged::PageRef next_root{prior.high_water + 1U, prior.generation + 1U};
            const paged::Anchor next{next_root.birth, next_root.id, prior.identity, next_root};
            auto roots = epoch->roots();
            roots.generation = next.generation;
            roots.high_water = next.high_water;
            roots.previous_root = prior.root;
            const std::array<paged::PageImage, 1> images{take(paged::encode_root_set(next, roots))};
            success(file->commit(next, images));
            const auto retained = take(detail::measure_paged_catalog(*file, *epoch));
            require(retained.anchor == prior && retained.bytes == current->bytes &&
                        retained.cells == current->cells,
                    "native row-page ownership and index coverage remain valid on the pinned old root");
            file.reset();
            const auto reopened = take(paged::File::open(path));
            const auto extent = take(detail::measure_paged_catalog(*reopened));
            require(extent.anchor == next && extent.bytes == current->bytes && extent.cells == current->cells,
                    "reopening the successor independently verifies all retained rows");
        } else {
            require(!ordinary && !current && current.error().code == ordinary.error().code &&
                        current.error().message == ordinary.error().message,
                    "omitted, extra and wrongly mapped slots or malformed rows cannot complete the census");
            if (scenario == Scenario::competing_key) {
                require(current.error().message == "paged primary key does not resolve to its live row",
                        "the wrong adjacent RowId precedes the malformed later payload");
            }
        }
    }
}

/// Bind metadata eagerly and expose only checked rows and errors reached by the pull source.
void read_table_cursor() {
    auto fixture = fixture_for();
    const auto registry = take(paged::EpochRegistry::create(kDatabase, 2));
    auto epoch = take(registry->register_epoch(fixture.anchor, fixture.roots));
    {
        auto counter = take(detail::PagedTableCursor::open(epoch, "alpha", fixture.reader()));
        require(take(counter.count()) == 2 && !take(counter.next()) && fixture.directory_page_reads != 0 &&
                    fixture.row_page_reads == 0 && fixture.overflow_page_reads == 0 &&
                    fixture.index_page_reads == 0,
                "count walks sparse locators without consulting record, overflow or key pages");
        rejects(counter.count(), ErrorCode::invalid_argument, "count requires a fresh snapshot cursor");
    }
    fixture.directory_page_reads = 0;
    {
        auto cursor = take(detail::PagedTableCursor::open(epoch, "alpha", fixture.reader()));
        require(fixture.row_page_reads == 0 && fixture.directory_page_reads == 0 &&
                    fixture.index_page_reads == 0 && cursor.schema().columns.size() == 4,
                "table binding returns checked schema without scanning the table data");
        auto first = take(cursor.next());
        auto last = take(cursor.next());
        require(first && last && fixture.row_page_reads == 1 &&
                    first->values == std::vector<Value>{std::monostate{}, std::int64_t{80}, -0.0, true} &&
                    std::bit_cast<std::uint64_t>(std::get<double>(first->values[2])) ==
                        std::bit_cast<std::uint64_t>(-0.0) &&
                    last->values == std::vector<Value>{long_label(), std::int64_t{10}, 9.25, false},
                "sparse live rows retain encounter order, repeated row-page cache and exact typed values");
        require(!take(cursor.next()) && !take(cursor.next()), "end is terminal and can be observed again");
        success(cursor.rewind());
        const auto repeated = take(cursor.next());
        require(repeated && repeated->values == first->values,
                "rewind starts the same immutable directory while earlier values remain owned");
    }
    {
        auto indexed = take(detail::PagedTableCursor::open(epoch, "alpha", fixture.reader()));
        require(indexed.indexed_primary_column() == 1 && indexed.row_id_high_water() == 7,
                "the bound BIGINT column exposes the checked sparse identity ceiling");
        const auto row = take(indexed.find_primary(Value{std::int64_t{10}}));
        require(row && row->values == std::vector<Value>{long_label(), std::int64_t{10}, 9.25, false} &&
                    !take(indexed.next()) && !indexed.indexed_primary_column(),
                "a hit resolves the exact typed and overflow values and finishes its source");

        auto miss = take(detail::PagedTableCursor::open(epoch, "alpha", fixture.reader()));
        const auto directory_reads = fixture.directory_page_reads;
        const auto record_reads = fixture.row_page_reads;
        const auto overflow_reads = fixture.overflow_page_reads;
        require(!take(miss.find_primary(Value{std::int64_t{11}})) && !take(miss.next()) &&
                    fixture.directory_page_reads > directory_reads &&
                    fixture.row_page_reads == record_reads + 1 &&
                    fixture.overflow_page_reads > overflow_reads,
                "an indexed miss verifies both live rows through the checked directory and shared page");
    }

    const auto missing = detail::PagedTableCursor::open(epoch, "absent", fixture.reader());
    require(!missing && missing.error().code == ErrorCode::invalid_argument &&
                missing.error().message == "unknown table: absent",
            "unknown name retains the ordinary SQL binding diagnostic");
    const auto previous = fixture.page_reads;
    rejects(detail::PagedTableCursor::open(epoch, "alpha", fixture.reader(), {.max_page_reads = 0}),
            ErrorCode::limit, "page budget covers metadata binding before its callbacks");
    require(fixture.page_reads == previous, "an exhausted budget prevents physical reads");
    {
        const auto before = fixture.page_reads;
        auto witness = take(detail::PagedTableCursor::open(epoch, "alpha", fixture.reader()));
        require(take(witness.count()) == 2, "locators establish the exact binding and traversal charge");
        const auto allowance = fixture.page_reads - before;
        auto limited = take(
            detail::PagedTableCursor::open(epoch, "alpha", fixture.reader(), {.max_page_reads = allowance}));
        require(take(limited.count()) == 2, "the exact request allowance admits the first traversal");
        success(limited.rewind());
        const auto reads = fixture.page_reads;
        rejects(limited.next(), ErrorCode::limit, "rewind preserves the exhausted page allowance");
        rejects(limited.rewind(), ErrorCode::closed, "rewind preserves a terminal rejection");
        require(fixture.page_reads == reads, "an exhausted restarted cursor invokes no page reader");
    }
    {
        auto limited =
            take(detail::PagedTableCursor::open(epoch, "alpha", fixture.reader(), {.max_row_visits = 1}));
        require(take(limited.next()).has_value(), "one admitted visit emits one owning row");
        rejects(limited.next(), ErrorCode::limit, "the next tombstone also consumes a directory visit");
        rejects(limited.next(), ErrorCode::closed, "a rejected cursor cannot expose a later locator");
    }

    auto bad = fixture_for(Flaw::row_slot);
    {
        const auto bad_registry = take(paged::EpochRegistry::create(kDatabase, 1));
        auto bad_epoch = take(bad_registry->register_epoch(bad.anchor, bad.roots));
        auto counter = take(detail::PagedTableCursor::open(bad_epoch, "alpha", bad.reader()));
        require(take(counter.count()) == 2 && bad.row_page_reads == 0 && bad.overflow_page_reads == 0,
                "count defers the reported mismatch in an unread record slot");
        auto cursor = take(detail::PagedTableCursor::open(std::move(bad_epoch), "alpha", bad.reader()));
        require(take(cursor.next()).has_value(), "a corrupt later record does not advance binding");
        const auto failure = cursor.next();
        const auto ordinary = bad.read();
        require(!failure && !ordinary && failure.error().code == ordinary.error().code &&
                    failure.error().message == ordinary.error().message,
                "the pull source preserves the ordinary reached slot diagnostic");
        const auto reads = bad.page_reads;
        rejects(cursor.next(), ErrorCode::closed, "the first record rejection closes the traversal");
        require(bad.page_reads == reads, "a closed source makes no further read requests");
    }

    auto cursor = take(detail::PagedTableCursor::open(std::move(epoch), "beta", fixture.reader()));
    require(cursor.schema().table_name == "beta" && !take(cursor.next()),
            "a read retains its epoch and returns an empty table with its schema");
}

/// A completed projected observation must never authorize an independently damaged lane.
void observed_projected_range_limits() {
    constexpr std::size_t count = 300;
    constexpr std::uint64_t table = 1;
    constexpr std::uint64_t segment = 17;
    constexpr std::int64_t first_key = -100;
    static_assert(count < paged::kMaxRowDirectoryLeafEntries);
    const std::array columns{Column{"untouched", SqlType::bigint, false, false},
                             Column{"id", SqlType::bigint, true, false},
                             Column{"payload", SqlType::bigint, false, false}};
    Fixture fixture;
    std::vector<paged::PageRef> column_pages;
    const auto manifest = take(paged::write_column_segment(
        kDatabase, {table, kSchemaVersion, segment}, count, columns,
        [](std::uint64_t ordinal) -> Result<paged::SegmentRowWitness> {
            return paged::SegmentRowWitness{ordinal + 1, kGeneration};
        },
        [](std::uint64_t first, std::uint32_t column, std::span<std::int64_t> output,
           std::span<std::uint64_t>) -> Result<void> {
            for (std::size_t lane = 0; lane < output.size(); ++lane) {
                const auto ordinal = static_cast<std::int64_t>(first + lane);
                output[lane] = column == 1 ? first_key + ordinal : ordinal * 7;
            }
            return {};
        },
        [&](const paged::SegmentPageEncoder& encoder) -> Result<paged::PageRef> {
            const auto ref = fixture.next();
            auto image = take(encoder(ref));
            if (take(paged::decode_page(image)).kind == paged::PageKind::column_block) {
                column_pages.push_back(ref);
            }
            return fixture.add(std::move(image));
        }));
    require(column_pages.size() == columns.size(),
            "each column owns an independent physical carrier in the projected range fixture");
    std::vector<Value> keys;
    std::vector<paged::PrimaryIndexEntry> index_entries;
    std::vector<paged::RowDirectoryEntry> entries;
    keys.reserve(count);
    index_entries.reserve(count);
    entries.reserve(count);
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        const auto row_id = static_cast<std::uint64_t>(ordinal + 1);
        keys.emplace_back(first_key + static_cast<std::int64_t>(ordinal));
        index_entries.push_back({std::cref(keys.back()), row_id});
        entries.push_back({row_id, kGeneration, paged::SegmentRowLocation{segment, ordinal}});
    }
    const auto directory =
        fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, table, entries));
    const paged::PrimaryIndexBinding binding{table, kSchemaVersion, SqlType::bigint, 1};
    const auto index =
        fixture.add(paged::encode_primary_index_leaf(fixture.next(), kDatabase, binding, index_entries));
    const auto definition = schema(fixture, "projected_range", columns, table);
    const auto descriptor = fixture.add(
        paged::encode_table_descriptor(fixture.next(), kDatabase,
                                       {table, kSchemaVersion, kGeneration, count, StorageMode::column,
                                        definition, directory, index, manifest, count}));
    const std::array names{paged::CatalogNameEntry{"projected_range", table, descriptor}};
    fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                         table);
    const glifistore::test::ScratchDirectory scratch;
    const auto path = scratch.path() / "projected-range-column-fault.gsdb";
    {
        const auto file = take(paged::File::create(path, kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
    }
    {
        const auto offset = take(paged::page_offset(column_pages.front().id));
        std::fstream bytes(path, std::ios::in | std::ios::out | std::ios::binary);
        bytes.seekp(static_cast<std::streamoff>(offset));
        bytes.put('\0');
        require(bytes.good(), "damage only the first unrequested column carrier before reopen");
    }
    const auto file = take(paged::File::open(path));
    const auto epoch = take(file->pin_root_epoch());
    detail::PagedTableBindingCache bindings;
    using Cursor = detail::PagedTableCursor;
    constexpr std::array<std::size_t, 2> lanes{1, 2};
    constexpr std::array<std::size_t, 2> wider{0, 1};
    constexpr Cursor::DenseBigintRange range{1, 42, 44};
    constexpr Cursor::ConstructedRange expected{count, 142, 145};
    constexpr Cursor::DenseBigintRange crossed{1, 154, 158};
    constexpr Cursor::DenseBigintRange broad{1, std::numeric_limits<std::int64_t>::min(),
                                             std::numeric_limits<std::int64_t>::max()};
    constexpr Cursor::ConstructedRange cross_extent{count, 254, 259};
    using Step = Cursor::DenseBigintStep;
    detail::PagedTableBindingCache typed_bindings;
    const auto typed_open = [&] {
        return take(Cursor::open(epoch, "projected_range", *file, {}, &typed_bindings));
    };
    auto typed = typed_open();
    rejects(typed.prepare_projected_dense_range(crossed), ErrorCode::invalid_argument,
            "typed selection requires its checked projection first");
    success(typed.prepare_projected_bigints(lanes));
    rejects(typed.prepare_projected_dense_range({2, crossed.lower, crossed.upper}),
            ErrorCode::invalid_argument, "typed selection binds the original primary ordinal");
    success(typed.prepare_projected_dense_range(crossed));
    Row scratch_row;
    rejects(typed.next_projected_bigints_into(scratch_row), ErrorCode::invalid_argument,
            "a typed scan cannot certify an ordinary materialized projection");
    std::array<std::int64_t, 1> short_cells{};
    rejects(typed.next_projected_dense_range(short_cells), ErrorCode::invalid_argument,
            "a short typed destination never advances the cursor");
    const auto check_typed = [&](Cursor& reader, const Cursor::DenseBigintRange& bound) {
        std::array<std::int64_t, lanes.size()> cells{};
        for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
            const auto key = first_key + static_cast<std::int64_t>(ordinal);
            const auto step = take(reader.next_projected_dense_range(cells));
            require(cells.front() == key && step == (bound.contains(key) ? Step::selected : Step::outside),
                    "the typed projection observes every key and excludes only the bound interval");
            if (step == Step::selected) {
                require(cells.back() == static_cast<std::int64_t>(ordinal) * 7,
                        "typed selected cells cross the checked raw tile boundary exactly");
            }
        }
        require(take(reader.next_projected_dense_range(cells)) == Step::end &&
                    !reader.completed_projected_replay_fits(),
                "the typed range settles terminal locators without a materialized replay witness");
    };
    check_typed(typed, crossed);
    auto typed_proof = typed_open();
    require(typed_proof.constructed_range(crossed, lanes) == cross_extent &&
                !typed_proof.constructed_range(crossed, wider),
            "typed completion retains exactly its checked projection extent");
    const auto typed_rows = typed_proof.read_constructed_range(crossed, cross_extent, lanes);
    require(typed_rows && typed_rows->size() == 5 && typed_rows->row(0).front() == crossed.lower &&
                typed_rows->row(4).back() == 258 * 7,
            "the projected direct typed reread preserves both sides of the tile boundary");
    success(typed.rewind());
    success(typed.prepare_projected_dense_range(crossed));
    check_typed(typed, crossed);
    auto complete_projection = typed_open();
    success(complete_projection.prepare_projected_bigints(lanes));
    rejects(complete_projection.prepare_projected_dense_range({1, broad.upper, broad.lower}),
            ErrorCode::invalid_argument, "reversed native endpoints leave the fresh projection available");
    success(complete_projection.prepare_projected_dense_range(broad));
    check_typed(complete_projection, broad);
    auto direct_proof = typed_open();
    require(!direct_proof.constructed_range(broad, lanes) &&
                direct_proof.constructed_range(crossed, lanes) == cross_extent,
            "broad sequential admission preserves the independently bounded direct result proof");

    // Both carriers use the identical checked callback and page-debit boundary.
    std::size_t requested_pages = 0;
    const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        ++requested_pages;
        return file->read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto ordinary_projection = take(Cursor::open(epoch, "projected_range", read));
    success(ordinary_projection.prepare_projected_bigints(lanes));
    std::size_t ordinary_rows = 0;
    while (take(ordinary_projection.next_projected_bigints_into(scratch_row))) {
        ++ordinary_rows;
    }
    require(ordinary_rows == count, "ordinary projection reaches the same live rows");
    const auto ordinary_pages = std::exchange(requested_pages, 0);
    auto typed_projection = take(Cursor::open(epoch, "projected_range", read));
    success(typed_projection.prepare_projected_bigints(lanes));
    success(typed_projection.prepare_projected_dense_range(broad));
    check_typed(typed_projection, broad);
    require(requested_pages == ordinary_pages, "typed and ordinary projection issue the same page debit");
    const std::array limits{
        detail::PagedTableReadLimits{.max_page_reads = ordinary_pages - 1},
        detail::PagedTableReadLimits{.max_row_visits = count - 1},
        detail::PagedTableReadLimits{.row_bytes = columns.size() * paged::kInlineBigintCellBytes - 1}};
    for (const auto& bound : limits) {
        auto scalar = take(Cursor::open(epoch, "projected_range", read, bound));
        auto compact = take(Cursor::open(epoch, "projected_range", read, bound));
        success(scalar.prepare_projected_bigints(lanes));
        success(compact.prepare_projected_bigints(lanes));
        success(compact.prepare_projected_dense_range(broad));
        std::array<std::int64_t, lanes.size()> cells{};
        std::size_t prefix = 0;
        for (;;) {
            const auto before = scalar.next_projected_bigints_into(scratch_row);
            const auto after = compact.next_projected_dense_range(cells);
            require(before.has_value() == after.has_value(),
                    "both projections reach errors at equal ordinals");
            if (!before) {
                require(before.error().code == ErrorCode::limit &&
                            before.error().code == after.error().code &&
                            before.error().message == after.error().message && prefix < count,
                        "typed projection preserves the ordinary first resource failure");
                break;
            }
            require(*before && *after != Step::end &&
                        cells.front() == std::get<std::int64_t>(scratch_row.values.front()),
                    "successful prefix keys agree before bounded rejection");
            ++prefix;
        }
    }

    auto typed_widened = typed_open();
    success(typed_widened.prepare_projected_bigints(wider));
    success(typed_widened.prepare_projected_dense_range({1, 1000, 2000}));
    std::array<std::int64_t, wider.size()> widened_cells{};
    const auto typed_error = typed_widened.next_projected_dense_range(widened_cells);
    auto ordinary_widened = typed_open();
    success(ordinary_widened.prepare_projected_bigints(wider));
    const auto ordinary_error = ordinary_widened.next_projected_bigints_into(scratch_row);
    require(!typed_error && !ordinary_error && typed_error.error().code == ErrorCode::corruption &&
                typed_error.error().code == ordinary_error.error().code &&
                typed_error.error().message == ordinary_error.error().message,
            "typed widening reports the same first ordinary corruption before any selected row");

    const auto open = [&] { return take(Cursor::open(epoch, "projected_range", *file, {}, &bindings)); };
    auto learner = open();
    success(learner.prepare_projected_bigints(lanes));
    learner.observe_projected_bigint_order(1);
    std::size_t visited = 0;
    while (take(learner.next_projected_bigints_into(scratch_row))) {
        const auto ordinal = static_cast<std::int64_t>(visited++);
        require(scratch_row.values == std::vector<Value>{Value{first_key + ordinal}, Value{ordinal * 7}},
                "projection completes without demanding the independently damaged column");
    }
    require(visited == count, "the covered columns observe every live row");
    auto fresh = open();
    require(fresh.constructed_range(range, lanes) == expected && !fresh.constructed_range(range, wider) &&
                !fresh.constructed_range(range),
            "the observation can authorize neither the independently damaged lane nor an all-lane read");
    const auto selected = fresh.read_constructed_range(range, expected, lanes);
    require(selected && selected->size() == 3 && selected->width == 2,
            "direct partial reading retains only the checked lanes");
    for (std::size_t ordinal = 0; ordinal < selected->size(); ++ordinal) {
        require(selected->row(ordinal).front() == range.lower + static_cast<std::int64_t>(ordinal) &&
                    selected->row(ordinal).back() == static_cast<std::int64_t>(expected.begin + ordinal) * 7,
                "each projected direct row matches its original exact coordinate");
    }
    detail::PagedScalarSelectCache scalar_cache;
    auto scalar = open();
    const auto ordered = std::get<sql::Select>(
        take(sql::parse("SELECT id,payload FROM projected_range WHERE id>=42 AND id<45 ORDER BY id")));
    const auto result = take(detail::run_paged_select(scalar, ordered, {}, *epoch, scalar_cache));
    require(result.rows.size() == selected->size(),
            "the ordered SQL projection accepts the same covered interval");
    for (std::size_t ordinal = 0; ordinal < result.rows.size(); ++ordinal) {
        require(std::ranges::equal(selected->row(ordinal), result.rows[ordinal].values, {}, std::identity{},
                                   [](const Value& cell) { return std::get<std::int64_t>(cell); }),
                "ordered SQL and compact direct selection preserve every selected cell");
    }
    if (platform::has_qualified_comparison_work()) {
        require(scalar.constructed_range(range) == expected,
                "the admitted projected SQL window leaves the ordinary cursor fresh");
    }
    detail::PagedJoinRangeCache ranges;
    detail::PagedOrderedRangeCache ordered_ranges;
    detail::ResidentOperatorPool pool(0);
    const auto join = std::get<sql::Select>(
        take(sql::parse("SELECT a.id,b.payload FROM "
                        "(SELECT id,payload FROM projected_range WHERE id>=42 AND id<45) a "
                        "JOIN (SELECT id,payload FROM projected_range WHERE id>=43 AND id<46) b "
                        "ON a.id=b.id ORDER BY a.id")));
    const auto joined =
        take(detail::run_paged_query(*file, epoch, join, {}, ranges, ordered_ranges, bindings, pool));
    require(joined.rows.size() == 2 &&
                joined.rows.front().values == std::vector<Value>{Value{43}, Value{1001}} &&
                joined.rows.back().values == std::vector<Value>{Value{44}, Value{1008}},
            "independent derived windows reuse different covered intervals without widening their lanes");
    detail::PagedJoinRangeCache cold_ranges;
    detail::PagedOrderedRangeCache cold_ordered;
    detail::PagedTableBindingCache cold_bindings;
    const auto cold_joined =
        take(detail::run_paged_query(*file, epoch, join, {}, cold_ranges, cold_ordered, cold_bindings, pool));
    require(cold_joined.columns == joined.columns &&
                std::ranges::equal(cold_joined.rows, joined.rows, {}, &Row::values, &Row::values),
            "cold selective JOIN acquisition and direct covered reuse agree on every cell");

    require(!fresh.read_constructed_range(range, expected, wider), "widened direct reading declines");
    std::array<std::int64_t, 3> all{};
    const auto failure = fresh.next_dense_bigints(all);
    auto ordinary = take(Cursor::open(epoch, "projected_range", *file));
    const auto ordinary_failure = ordinary.next_dense_bigints(all);
    require(!failure && !ordinary_failure && failure.error().code == ErrorCode::corruption &&
                failure.error().code == ordinary_failure.error().code &&
                failure.error().message == ordinary_failure.error().message,
            "the widened request reaches the ordinary first corruption after the direct proof declines");
    const auto widened_sql = std::get<sql::Select>(
        take(sql::parse("SELECT id,untouched FROM projected_range WHERE id>=42 AND id<45 ORDER BY id")));
    auto widened = open();
    const auto widened_result = detail::run_paged_select(widened, widened_sql, {}, *epoch, scalar_cache);
    require(!widened_result && widened_result.error().code == ordinary_failure.error().code &&
                widened_result.error().message == ordinary_failure.error().message,
            "a SQL request for an uncovered lane reaches the same checked corruption");
}

/// An exact observation can reuse consecutive identities whose immutable row versions differ.
void observed_dense_row_versions(bool consolidated) {
    const glifistore::test::ScratchDirectory scratch;
    const auto path = scratch.path() / "observed-mixed-versions.gsdb";
    constexpr std::int64_t count = 512;
    {
        const auto database = take(Database::open(path, {.max_workers = 1}));
        take(database.execute(std::string("CREATE TABLE observed_versions (id BIGINT PRIMARY KEY NOT NULL,"
                                          "payload BIGINT NOT NULL,tier BIGINT NOT NULL)") +
                              (consolidated ? " STORAGE COLUMN" : " STORAGE ROW")));
        for (std::int64_t first = 0; first < count; first += 256) {
            std::string statement = "INSERT INTO observed_versions VALUES ";
            for (auto id = first; id < first + 256; ++id) {
                if (id != first) {
                    statement += ',';
                }
                statement += '(' + std::to_string(id) + ',' + std::to_string(id * 7) + ',' +
                             std::to_string(id % 8) + ')';
            }
            take(database.execute(statement));
        }
        if (consolidated) {
            success(database.consolidate());
        }
        take(database.execute("UPDATE observed_versions SET payload = payload + 1 WHERE id=256"));
    }
    const auto file = take(paged::File::open(path));
    auto epoch = take(file->pin_root_epoch());
    const auto metadata = take(detail::read_paged_catalog_metadata(*file));
    auto descriptor = metadata.tables.front().table;
    require(descriptor.consolidated_rows == (consolidated ? static_cast<std::uint64_t>(count) : 0),
            "mixed versions retain the selected pure storage placement");
    const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        return file->read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto directory = take(paged::RowDirectoryCursor::open(epoch, descriptor, read));
    std::set<std::uint64_t> versions;
    std::vector<std::uint64_t> row_versions;
    std::size_t segment_locators = 0;
    while (const auto entry = take(directory.next())) {
        require(entry->row_id == row_versions.size() + 1,
                "the independent pure-placement witness retains each exact live identity");
        versions.insert(entry->version);
        row_versions.push_back(entry->version);
        segment_locators += std::holds_alternative<paged::SegmentRowLocation>(entry->location);
    }
    require(row_versions.size() == static_cast<std::size_t>(count) && versions.size() > 1,
            "the admitted source contains every live identity and distinct logical row versions");

    detail::PagedTableBindingCache bindings;
    using Cursor = detail::PagedTableCursor;
    constexpr std::array<std::size_t, 2> lanes{0, 2};
    constexpr Cursor::DenseBigintRange range{0, 253, 259};
    const auto open = [&] { return take(Cursor::open(epoch, "observed_versions", *file, {}, &bindings)); };
    const auto learn = [&] {
        auto learner = open();
        success(learner.prepare_projected_bigints(lanes, Cursor::BigintProjection::include_row_records));
        learner.observe_projected_bigint_order(0);
        Row scratch_row;
        std::int64_t visited = 0;
        while (take(learner.next_projected_bigints_into(scratch_row))) {
            require(scratch_row.values == std::vector<Value>{Value{visited}, Value{visited % 8}},
                    "ordinary mixed-version row verification retains exact projected values");
            ++visited;
        }
        require(visited == count, "all admitted row versions were reached");
    };
    learn();
    if (consolidated) {
        // A logical consolidated count can coexist with a replacement record. That
        // source must decline the pure-column observation despite consecutive keys.
        require(segment_locators + 1 == static_cast<std::size_t>(count) &&
                    !open().constructed_range(range, lanes),
                "a record overlay inside the consolidated prefix prevents pure-segment reuse");
        auto source = open();
        const auto& columns = source.schema().columns;
        for (std::int64_t id = 0; id < count; ++id) {
            const auto row = take(source.next());
            require(row && row->values ==
                               std::vector<Value>{Value{id}, Value{id * 7 + (id == 256)}, Value{id % 8}},
                    "the independent pure-segment fixture preserves the admitted edited row values");
        }
        require(!take(source.next()), "the independent source is complete before native placement");
        const auto prior = epoch->anchor();
        const auto generation = prior.generation + 1;
        constexpr std::uint64_t segment = 91;
        std::vector<paged::PageImage> pages;
        const auto next = [&] { return paged::PageRef{prior.high_water + pages.size() + 1, generation}; };
        const auto append = [&](Result<paged::PageImage> image) {
            const auto ref = next();
            pages.push_back(take(std::move(image)));
            return ref;
        };
        const auto manifest = take(paged::write_column_segment(
            prior.identity, {descriptor.table_id, descriptor.schema_version, segment}, row_versions.size(),
            columns,
            [&](std::uint64_t ordinal) -> Result<paged::SegmentRowWitness> {
                return paged::SegmentRowWitness{ordinal + 1, row_versions[static_cast<std::size_t>(ordinal)]};
            },
            [&](std::uint64_t first, std::uint32_t column, std::span<std::int64_t> output,
                std::span<std::uint64_t>) -> Result<void> {
                for (std::size_t lane = 0; lane < output.size(); ++lane) {
                    const auto id = static_cast<std::int64_t>(first + lane);
                    output[lane] = column == 0 ? id : column == 1 ? id * 7 + (id == 256) : id % 8;
                }
                return {};
            },
            [&](const paged::SegmentPageEncoder& encoder) -> Result<paged::PageRef> {
                return append(encoder(next()));
            }));
        std::vector<paged::RowDirectoryEntry> entries;
        entries.reserve(row_versions.size());
        for (std::size_t ordinal = 0; ordinal < row_versions.size(); ++ordinal) {
            entries.push_back(
                {ordinal + 1, row_versions[ordinal], paged::SegmentRowLocation{segment, ordinal}});
        }
        std::vector<paged::RowDirectoryChild> leaves;
        for (std::size_t first = 0; first < entries.size(); first += paged::kMaxRowDirectoryLeafEntries) {
            const auto group = std::span{entries}.subspan(
                first, std::min(paged::kMaxRowDirectoryLeafEntries, entries.size() - first));
            const auto leaf =
                append(paged::encode_row_directory_leaf(next(), prior.identity, descriptor.table_id, group));
            leaves.push_back({group.front().row_id, leaf});
        }
        descriptor.row_directory = append(
            paged::encode_row_directory_branch(next(), prior.identity, descriptor.table_id, 1, leaves));
        descriptor.segment_manifest = manifest;
        descriptor.advance_layout_revision(generation);
        const auto table_page = append(paged::encode_table_descriptor(next(), prior.identity, descriptor));
        const std::array names{paged::CatalogNameEntry{"observed_versions", descriptor.table_id, table_page}};
        const auto name_page = append(paged::encode_catalog_name_leaf(next(), prior.identity, names));
        const auto catalog = append(detail::encode_catalog_identity_root(
            next(), prior.identity, {metadata.table_id_high_water, name_page}));
        const auto root = next();
        const paged::Anchor target{generation, root.id, prior.identity, root, prior.mode};
        auto roots = epoch->roots();
        roots.generation = generation;
        roots.high_water = root.id;
        roots.catalog = catalog;
        roots.previous_root = prior.root;
        if (target.mode == paged::AnchorMode::alternating) {
            roots.previous_high_water = prior.high_water;
            roots.previous_mode = prior.mode;
        }
        require(append(paged::encode_root_set(target, roots)) == root,
                "pure mixed-version segment graph publishes one checked root");
        success(file->commit(target, pages));
        epoch = take(file->pin_root_epoch());
        require(!open().constructed_range(range, lanes),
                "the new pure placement earns its own observed proof");
        learn();
    }
    const auto witness = open();
    const auto window = witness.constructed_range(range, lanes);
    const auto expected = Cursor::ConstructedRange{static_cast<std::size_t>(count), 253, 260};
    require(window && *window == expected,
            "the exact epoch observation admits a range crossing distinct row versions");
    const auto rows = witness.read_constructed_range(range, expected, lanes);
    require(rows && rows->size() == 7 && rows->width == 2,
            "each directly reached selected locator validates its own immutable version");
    for (std::size_t index = 0; index < rows->size(); ++index) {
        const auto id = range.lower + static_cast<std::int64_t>(index);
        require(rows->row(index).front() == id && rows->row(index).back() == id % 8,
                "mixed-version selected rows keep their signed primary identity and exact payload");
    }

    detail::PagedTableBindingCache ordered_bindings;
    detail::PagedScalarSelectCache ordered_cache;
    const auto ordered_cursor = [&] {
        return take(Cursor::open(epoch, "observed_versions", *file, {}, &ordered_bindings));
    };
    auto cold = ordered_cursor();
    require(!cold.constructed_range(range, lanes), "a fresh SQL owner has no complete typed range proof");
    const auto select = std::get<sql::Select>(
        take(sql::parse("SELECT id,tier FROM observed_versions WHERE id>=253 AND id<=259 ORDER BY id")));
    const auto first = take(detail::run_paged_select(cold, select, {}, *epoch, ordered_cache));
    require(first.rows.size() == rows->size(), "cold typed SQL scans its exact selected interval");
    for (std::size_t ordinal = 0; ordinal < first.rows.size(); ++ordinal) {
        require(std::ranges::equal(first.rows[ordinal].values, rows->row(ordinal), {},
                                   [](const Value& cell) { return std::get<std::int64_t>(cell); }),
                "the typed ordered SQL projector preserves every selected lane");
    }
    auto warm = ordered_cursor();
    require(warm.constructed_range(range, lanes) == expected,
            "both row and segment narrow SQL scans learn the same exact dense range extent");
    constexpr Cursor::DenseBigintRange later{0, 257, 261};
    const auto changed = std::get<sql::Select>(
        take(sql::parse("SELECT tier,id AS row_key,id AS copy_id FROM observed_versions WHERE id>=257 AND "
                        "id<=261 ORDER BY row_key")));
    const auto result = take(detail::run_paged_select(warm, changed, {}, *epoch, ordered_cache));
    require(result.columns == std::vector<std::string>{"tier", "row_key", "copy_id"} &&
                result.rows.size() == 5,
            "a later typed ordered range keeps projected labels and duplicate cells");
    for (std::size_t ordinal = 0; ordinal < result.rows.size(); ++ordinal) {
        const auto id = later.lower + static_cast<std::int64_t>(ordinal);
        require(result.rows[ordinal].values == std::vector<Value>{Value{id % 8}, Value{id}, Value{id}},
                "a changed short interval keeps exact projected order and duplicate values");
    }
    if (platform::has_qualified_comparison_work()) {
        require(warm.constructed_range(later).has_value(), "the qualified window reuses its checked owner");
    }
}

/// A compact cursor keeps the original row authority and charges all source cells.
void projected_dense_cursor() {
    Fixture fixture;
    constexpr std::uint64_t table_id = 1;
    constexpr std::uint64_t segment_id = 17;
    const std::array columns{Column{"a", SqlType::bigint, false, false},
                             Column{"b", SqlType::bigint, true, false},
                             Column{"c", SqlType::bigint, false, false}};
    const auto schema_ref = schema(fixture, "projected", columns, table_id);
    std::vector<paged::PageRef> column_pages;
    const auto manifest = take(paged::write_column_segment(
        kDatabase, {table_id, kSchemaVersion, segment_id}, 1, columns,
        [](std::uint64_t) -> Result<paged::SegmentRowWitness> {
            return paged::SegmentRowWitness{2, kGeneration};
        },
        [](std::uint64_t, std::uint32_t column, std::span<std::int64_t> output,
           std::span<std::uint64_t>) -> Result<void> {
            output.front() = 10 * (static_cast<std::int64_t>(column) + 1);
            return {};
        },
        [&](const paged::SegmentPageEncoder& encoder) -> Result<paged::PageRef> {
            const auto ref = fixture.next();
            auto image = take(encoder(ref));
            if (take(paged::decode_page(image)).kind == paged::PageKind::column_block) {
                column_pages.push_back(ref);
            }
            return fixture.add(std::move(image));
        }));
    const auto row = fixture.next();
    const std::array<std::int64_t, 3> tail{40, 50, 60};
    const auto bytes = take(paged::encode_inline_bigint_row(tail));
    const std::array records{paged::RowRecordImage{4, kGeneration, bytes}};
    require(fixture.add(paged::encode_row_page(row, kDatabase, table_id, kSchemaVersion, records)) == row,
            "mixed projection uses a checked delta record");
    const std::array entries{
        paged::RowDirectoryEntry{2, kGeneration, paged::SegmentRowLocation{segment_id, 0}},
        paged::RowDirectoryEntry{4, kGeneration, paged::RowRecordLocation{row, 1}}};
    const auto directory =
        fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, table_id, entries));
    const std::array keys{Value{20}, Value{50}};
    const std::array index_entries{paged::PrimaryIndexEntry{std::cref(keys[0]), 2},
                                   paged::PrimaryIndexEntry{std::cref(keys[1]), 4}};
    const auto index = fixture.add(paged::encode_primary_index_leaf(
        fixture.next(), kDatabase, {table_id, kSchemaVersion, SqlType::bigint, 1}, index_entries));
    const auto descriptor = fixture.add(
        paged::encode_table_descriptor(fixture.next(), kDatabase,
                                       {table_id, kSchemaVersion, kGeneration, 4, StorageMode::hybrid,
                                        schema_ref, directory, index, manifest, 1}));
    const std::array names{paged::CatalogNameEntry{"projected", table_id, descriptor}};
    fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                         table_id);
    const auto registry = take(paged::EpochRegistry::create(kDatabase, 1));
    const auto epoch = take(registry->register_epoch(fixture.anchor, fixture.roots));
    require(column_pages.size() == columns.size(), "one physical group owns each selected lane");
    std::size_t column_reads = 0;
    const auto physical = fixture.reader();
    const auto checked = [&](paged::PageRef ref, paged::PageKind kind,
                             std::span<std::byte> page) -> Result<void> {
        if (kind == paged::PageKind::column_block) {
            ++column_reads;
            if (ref == column_pages.front()) {
                return paged::page_error(ErrorCode::io, "unreached column callback");
            }
        }
        return physical(ref, kind, page);
    };
    auto cursor = take(detail::PagedTableCursor::open(epoch, "projected", checked));
    require(cursor.supports_projected_bigints(), "dense durable segment admits projection");
    rejects(cursor.next_projected_bigints(), ErrorCode::invalid_argument, "projection requires preparation");
    std::int64_t native_value = 0;
    rejects(cursor.next_projected_bigint_into(native_value), ErrorCode::invalid_argument,
            "native unary projection also requires preparation");
    constexpr std::array<std::size_t, 2> unsorted{2, 1};
    constexpr std::array<std::size_t, 2> repeated{1, 1};
    constexpr std::array<std::size_t, 1> excess{3};
    for (const auto invalid : {std::span<const std::size_t>{unsorted}, std::span<const std::size_t>{repeated},
                               std::span<const std::size_t>{excess}}) {
        rejects(cursor.prepare_projected_bigints(invalid), ErrorCode::invalid_argument,
                "reject unusable coordinates without disk traversal");
    }
    require(column_reads == 0, "preparation reads no column data");
    std::array<std::size_t, 2> selected{1, 2};
    success(cursor.prepare_projected_bigints(selected));
    selected.front() = 0;
    const auto first = take(cursor.next_projected_bigints());
    const auto last = take(cursor.next_projected_bigints());
    require(first && last && first->values == std::vector<Value>{std::int64_t{20}, std::int64_t{30}} &&
                last->values == std::vector<Value>{std::int64_t{50}, std::int64_t{60}} &&
                !take(cursor.next_projected_bigints()) && column_reads == 2,
            "owned ordinals compact both locations and avoid the unrelated source column");
    success(cursor.rewind());
    const auto rewound = take(cursor.next_projected_bigints());
    require(rewound && rewound->values == first->values,
            "immutable projected layout and returned cells survive rewind");

    auto reusable = take(detail::PagedTableCursor::open(epoch, "projected", checked));
    constexpr std::array<std::size_t, 2> reusable_lanes{1, 2};
    success(reusable.prepare_projected_bigints(
        reusable_lanes, detail::PagedTableCursor::BigintProjection::include_row_records));
    rejects(reusable.next_projected_bigint_into(native_value), ErrorCode::invalid_argument,
            "native unary projection requires exactly one lane");
    Row scratch;
    require(take(reusable.next_projected_bigints_into(scratch)) && scratch.values == first->values,
            "reused destination yields the owning segment result");
    const auto* storage = scratch.values.data();
    require(take(reusable.next_projected_bigints_into(scratch)) && scratch.values == last->values &&
                scratch.values.data() == storage && !take(reusable.next_projected_bigints_into(scratch)),
            "checked inline rows reuse the segment allocation and preserve the ordinary end");
    success(reusable.rewind());
    require(take(reusable.next_projected_bigints_into(scratch)) && scratch.values == first->values &&
                scratch.values.data() == storage,
            "rewind uses the remaining checked reads and retains the private row allocation");

    constexpr std::array<std::size_t, 1> lane{1};
    auto typed = take(detail::PagedTableCursor::open(epoch, "projected", checked));
    success(typed.prepare_projected_bigints(lane,
                                            detail::PagedTableCursor::BigintProjection::include_row_records));
    const auto before_typed = column_reads;
    require(take(typed.next_projected_bigint_into(native_value)) && native_value == 20 &&
                take(typed.next_projected_bigint_into(native_value)) && native_value == 50 &&
                !take(typed.next_projected_bigint_into(native_value)) && column_reads == before_typed + 1,
            "native unary scratch reads exactly the selected segment column then the checked inline record");
    success(typed.rewind());
    require(take(typed.next_projected_bigint_into(native_value)) && native_value == 20,
            "a native unary projection preserves the original lane through rewind");

    auto typed_limited =
        take(detail::PagedTableCursor::open(epoch, "projected", physical, {.row_bytes = 26}));
    auto owned_limited =
        take(detail::PagedTableCursor::open(epoch, "projected", physical, {.row_bytes = 26}));
    success(typed_limited.prepare_projected_bigints(lane));
    success(owned_limited.prepare_projected_bigints(lane));
    const auto typed_limit = typed_limited.next_projected_bigint_into(native_value);
    const auto owned_limit = owned_limited.next_projected_bigints();
    require(!typed_limit && !owned_limit && typed_limit.error().code == ErrorCode::limit &&
                typed_limit.error().message == owned_limit.error().message,
            "native unary scratch settles the same complete row byte allowance");

    auto constants = take(detail::PagedTableCursor::open(epoch, "projected", checked));
    success(constants.prepare_projected_bigints({}));
    const auto before_constant = column_reads;
    const auto empty = take(constants.next_projected_bigints());
    require(empty && empty->values.empty() && column_reads == before_constant,
            "a constant projection checks the row but requests no columns");

    auto ordinary = take(detail::PagedTableCursor::open(epoch, "projected", checked));
    rejects(ordinary.next(), ErrorCode::io, "ordinary row evaluation reaches the unread column");
    auto limited = take(detail::PagedTableCursor::open(epoch, "projected", physical, {.row_bytes = 26}));
    success(limited.prepare_projected_bigints({}));
    rejects(limited.next_projected_bigints(), ErrorCode::limit,
            "even the empty projection charges all 27 dense row bytes");

    using DenseStep = detail::PagedTableCursor::DenseBigintStep;
    constexpr detail::PagedTableCursor::DenseBigintRange interval{1, 50, 50};
    std::array<std::int64_t, 3> dense{};
    auto bounded = take(detail::PagedTableCursor::open(epoch, "projected", physical));
    require(bounded.registered_epoch().expired(), "a callback-backed reader issues no native epoch witness");
    require(take(bounded.next_dense_bigints(dense, interval)) == DenseStep::outside && dense[1] == 20 &&
                take(bounded.next_dense_bigints(dense, interval)) == DenseStep::selected && dense == tail &&
                take(bounded.next_dense_bigints(dense, interval)) == DenseStep::end,
            "an excluded segment reports its key and every selected delta lane remains available");
    auto inline_miss = take(detail::PagedTableCursor::open(epoch, "projected", physical));
    constexpr detail::PagedTableCursor::DenseBigintRange absent{1, 99, 99};
    require(take(inline_miss.next_dense_bigints(dense, absent)) == DenseStep::outside,
            "the first checked segment is outside the requested range");
    dense = {};
    require(take(inline_miss.next_dense_bigints(dense, absent)) == DenseStep::outside &&
                dense == std::array<std::int64_t, 3>{0, 50, 0} &&
                take(inline_miss.next_dense_bigints(dense, absent)) == DenseStep::end,
            "an excluded inline record reports its checked key without copying other lanes");
    auto cutoff = take(detail::PagedTableCursor::open(epoch, "projected", physical, {.max_row_visits = 1}));
    auto complete_cutoff =
        take(detail::PagedTableCursor::open(epoch, "projected", physical, {.max_row_visits = 1}));
    require(take(cutoff.next_dense_bigints(dense, interval)) == DenseStep::outside &&
                take(complete_cutoff.next_dense_bigints(dense)),
            "a checked row outside the interval still consumes its visit");
    const auto cutoff_error = cutoff.next_dense_bigints(dense, interval);
    const auto full_cutoff_error = complete_cutoff.next_dense_bigints(dense);
    rejects(cutoff_error, ErrorCode::limit, "selective admission preserves the full visit cap");
    require(!full_cutoff_error && cutoff_error.error().message == full_cutoff_error.error().message,
            "the first capped visit has the same diagnostic as complete decoding");

    auto invalid_witness = fixture;
    auto wrong_entries = entries;
    wrong_entries.front().row_id = 3;
    invalid_witness.pages[directory.id - 1] =
        take(paged::encode_row_directory_leaf(directory, kDatabase, table_id, wrong_entries));
    auto wrong_identity = take(detail::PagedTableCursor::open(epoch, "projected", invalid_witness.reader()));
    success(wrong_identity.prepare_projected_bigints({}));
    const auto rejected = wrong_identity.next_projected_bigints();
    rejects(rejected, ErrorCode::corruption, "an empty projection still checks the exact row identity");
    require(rejected.error().message == "paged directory and column segment witness differ",
            "wrong identity fails inside the reached witness before any result");
    rejects(wrong_identity.next_projected_bigints(), ErrorCode::closed,
            "a rejected selected row closes its cursor");

    auto invalid_record = fixture;
    auto invalid_bytes = bytes;
    invalid_bytes[invalid_bytes.size() - paged::kInlineBigintCellBytes] = std::byte{0};
    const std::array invalid_records{paged::RowRecordImage{4, kGeneration, invalid_bytes}};
    invalid_record.pages[row.id - 1] =
        take(paged::encode_row_page(row, kDatabase, table_id, kSchemaVersion, invalid_records));
    auto complete = take(detail::PagedTableCursor::open(epoch, "projected", invalid_record.reader()));
    auto compact = take(detail::PagedTableCursor::open(epoch, "projected", invalid_record.reader()));
    auto filtered = take(detail::PagedTableCursor::open(epoch, "projected", invalid_record.reader()));
    constexpr detail::PagedTableCursor::DenseBigintRange outside{1, 99, 99};
    success(compact.prepare_projected_bigints(
        lane, detail::PagedTableCursor::BigintProjection::include_row_records));
    require(take(complete.next()).has_value() && take(compact.next_projected_bigints()).has_value(),
            "both readers admit the valid consolidated prefix");
    require(take(filtered.next_dense_bigints(dense, outside)) == DenseStep::outside,
            "the interval discards the valid prefix before reaching the damaged record");
    const auto full_error = complete.next();
    const auto compact_error = compact.next_projected_bigints();
    const auto filtered_error = filtered.next_dense_bigints(dense, outside);
    require(!full_error && !compact_error && full_error.error().code == ErrorCode::corruption &&
                compact_error.error().code == full_error.error().code &&
                compact_error.error().message == full_error.error().message,
            "an omitted inline lane keeps the complete row decoder's first diagnostic");
    rejects(filtered_error, ErrorCode::corruption,
            "a malformed omitted lane still rejects a nonmatching row");
    require(filtered_error.error().message == full_error.error().message,
            "the filtered dense read preserves the ordinary first malformed lane diagnostic");
    auto reusable_invalid = take(detail::PagedTableCursor::open(epoch, "projected", invalid_record.reader()));
    success(reusable_invalid.prepare_projected_bigints(
        lane, detail::PagedTableCursor::BigintProjection::include_row_records));
    require(take(reusable_invalid.next_projected_bigints_into(scratch)),
            "a reused destination admits the valid segment before the malformed row");
    const auto reuse_error = reusable_invalid.next_projected_bigints_into(scratch);
    rejects(reuse_error, ErrorCode::corruption, "reused destination retains omitted-lane validation");
    require(reuse_error.error().message == full_error.error().message,
            "reused destination reports the ordinary first malformed lane diagnostic");
    rejects(reusable_invalid.next_projected_bigints_into(scratch), ErrorCode::closed,
            "the first reached I/O or decode error closes a reused destination cursor");
    auto typed_invalid = take(detail::PagedTableCursor::open(epoch, "projected", invalid_record.reader()));
    success(typed_invalid.prepare_projected_bigints(
        lane, detail::PagedTableCursor::BigintProjection::include_row_records));
    require(take(typed_invalid.next_projected_bigint_into(native_value)) && native_value == 20,
            "native unary scratch admits the valid segment before the malformed row");
    const auto typed_error = typed_invalid.next_projected_bigint_into(native_value);
    require(!typed_error && typed_error.error().code == full_error.error().code &&
                typed_error.error().message == full_error.error().message,
            "native unary scratch preserves the earliest corruption in an omitted record lane");
    rejects(typed_invalid.next_projected_bigint_into(native_value), ErrorCode::closed,
            "rejected unary projection closes the cursor");
    auto range_invalid = take(detail::PagedTableCursor::open(epoch, "projected", invalid_record.reader()));
    success(range_invalid.prepare_projected_bigints(
        lane, detail::PagedTableCursor::BigintProjection::include_row_records));
    success(range_invalid.prepare_projected_dense_range(outside));
    std::array<std::int64_t, lane.size()> selected_values{};
    require(take(range_invalid.next_projected_dense_range(selected_values)) == DenseStep::outside &&
                selected_values.front() == 20,
            "typed range checks its mixed segment prefix before excluding it");
    const auto range_error = range_invalid.next_projected_dense_range(selected_values);
    require(!range_error && range_error.error().code == full_error.error().code &&
                range_error.error().message == full_error.error().message,
            "typed projection preserves malformed omitted inline tags on excluded rows");
    rejects(range_invalid.next_projected_dense_range(selected_values), ErrorCode::closed,
            "rejected typed range closes its cursor");
    rejects(filtered.next_dense_bigints(dense, outside), ErrorCode::closed,
            "a failed selective read closes the cursor");
}

/// A checked binary TEXT view preserves row ownership, budgets and first errors.
void inline_text_cursor() {
    Fixture fixture;
    constexpr std::uint64_t table = 1;
    constexpr std::string_view name = "inline_text";
    const std::array columns{
        Column{"left", SqlType::bigint, false, false}, Column{"text", SqlType::text, false, false},
        Column{"other", SqlType::text, false, false}, Column{"right", SqlType::bigint, false, false}};
    const std::string repeated(96, 'r');
    const std::vector<Value> outside{std::int64_t{11}, std::string{"z"}, std::string{"small"},
                                     std::int64_t{-11}};
    const std::vector<Value> first{std::numeric_limits<std::int64_t>::min(), std::string{"a\0m", 3}, repeated,
                                   std::numeric_limits<std::int64_t>::max()};
    const std::vector<Value> last{std::int64_t{33}, std::string{"a\0a", 3}, repeated, std::int64_t{-33}};
    const auto first_page = fixture.next();
    const auto excluded =
        take(paged::encode_row_values(outside, columns, first_page, {}, std::nullopt, kBytes));
    const auto selected =
        take(paged::encode_row_values(first, columns, first_page, {}, std::nullopt, kBytes));
    const std::array records{paged::RowRecordImage{1, kGeneration, excluded.record},
                             paged::RowRecordImage{2, kGeneration, selected.record}};
    require(fixture.add(paged::encode_row_page(first_page, kDatabase, table, kSchemaVersion, records)) ==
                first_page,
            "the first record page contains both a skipped and an owning row");
    const auto last_page = fixture.next();
    const auto final = take(paged::encode_row_values(last, columns, last_page, {}, std::nullopt, kBytes));
    const std::array tail{paged::RowRecordImage{3, kGeneration, final.record}};
    require(fixture.add(paged::encode_row_page(last_page, kDatabase, table, kSchemaVersion, tail)) ==
                last_page,
            "the last record row replaces the previous borrowed page");
    const std::array entries{
        paged::RowDirectoryEntry{1, kGeneration, paged::RowRecordLocation{first_page, 1}},
        paged::RowDirectoryEntry{2, kGeneration, paged::RowRecordLocation{first_page, 2}},
        paged::RowDirectoryEntry{3, kGeneration, paged::RowRecordLocation{last_page, 1}}};
    const auto directory =
        fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, table, entries));
    const auto definition = schema(fixture, name, columns, table);
    const auto descriptor = fixture.add(paged::encode_table_descriptor(
        fixture.next(), kDatabase,
        {table, kSchemaVersion, kGeneration, 3, StorageMode::row, definition, directory, {}, {}}));
    const std::array names{paged::CatalogNameEntry{name, table, descriptor}};
    fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                         table);
    const auto registry = take(paged::EpochRegistry::create(kDatabase, 1));
    const auto epoch = take(registry->register_epoch(fixture.anchor, fixture.roots));
    const detail::PagedTableCursor::TextMatcher matches = [](std::string_view key) {
        return key.starts_with(std::string_view{"a\0", 2});
    };
    const auto budget = take(paged::measure_row_value_stream(first, columns, kBytes)) +
                        std::get<std::string>(first[1]).size() + repeated.size();
    auto cursor = take(detail::PagedTableCursor::open(epoch, name, fixture.reader(), {.row_bytes = budget}));
    require(cursor.supports_inline_text(1) && cursor.supports_inline_text(2) &&
                !cursor.supports_inline_text(0),
            "both text lanes and surrounding BIGINT spans are admitted");
    const auto skipped = take(cursor.next_inline_text(1, matches));
    require(skipped && !skipped->row && skipped->text_bytes == 1 && cursor.last_row_id() == 1,
            "an excluded row still settles its identity and exact TEXT work length");
    const auto owning = take(cursor.next_inline_text(1, matches));
    require(owning && owning->row && owning->text_bytes == 3 && cursor.last_row_id() == 2,
            "the first selected row is admitted at the exact stream and decoded TEXT budget");
    const auto later = take(cursor.next_inline_text(1, matches));
    require(later && later->row && later->row->values == last && later->text_bytes == 3 &&
                cursor.last_row_id() == 3 && !take(cursor.next_inline_text(1, matches)) &&
                owning->row->values == first,
            "encounter order and owning cells survive replacement and release of the borrowed page");

    const detail::PagedTableReadLimits tight{.row_bytes = budget - 1};
    auto full = take(detail::PagedTableCursor::open(epoch, name, fixture.reader(), tight));
    auto filtered = take(detail::PagedTableCursor::open(epoch, name, fixture.reader(), tight));
    require(take(full.next()).has_value() && take(filtered.next_inline_text(1, matches)).has_value(),
            "both readers admit the shorter first record");
    const auto full_limit = full.next();
    const auto inline_limit = filtered.next_inline_text(1, matches);
    rejects(full_limit, ErrorCode::limit, "the ordinary decoder charges the decoded TEXT bytes");
    rejects(inline_limit, ErrorCode::limit, "a tight byte budget rejects the same row");
    require(full_limit.error().message == inline_limit.error().message &&
                full_limit.error().offset == inline_limit.error().offset,
            "budget fallback preserves the exact first diagnostic");

    const detail::PagedTableCursor::TextMatcher other_matches = [&](std::string_view value) {
        return value == repeated;
    };
    auto other = take(detail::PagedTableCursor::open(epoch, name, fixture.reader()));
    const auto other_skipped = take(other.next_inline_text(2, other_matches));
    const auto other_first = take(other.next_inline_text(2, other_matches));
    const auto other_last = take(other.next_inline_text(2, other_matches));
    require(other_skipped && !other_skipped->row && other_first && other_first->row &&
                other_first->row->values == first && other_last && other_last->row &&
                other_last->row->values == last && !take(other.next_inline_text(2, other_matches)),
            "another predicate lane preserves both repeated matching payload owners");

    std::size_t invocations = 0;
    const detail::PagedTableCursor::TextMatcher rejecting = [&](std::string_view) -> Result<bool> {
        ++invocations;
        return std::unexpected(Error{ErrorCode::invalid_argument, "predicate"});
    };
    auto matcher_error = take(detail::PagedTableCursor::open(epoch, name, fixture.reader()));
    const auto rejected_matcher = matcher_error.next_inline_text(1, rejecting);
    require(!rejected_matcher && rejected_matcher.error().code == ErrorCode::invalid_argument &&
                rejected_matcher.error().message == "predicate" && invocations == 1,
            "a reached matcher rejection preserves its diagnostic after owning decode");
    rejects(matcher_error.next_inline_text(1, matches), ErrorCode::closed,
            "a rejected matcher cannot expose a later row");

    auto ordinary_allocation = take(detail::PagedTableCursor::open(epoch, name, fixture.reader()));
    auto borrowed_allocation = take(detail::PagedTableCursor::open(epoch, name, fixture.reader()));
    auto borrowed_exclusion = take(detail::PagedTableCursor::open(epoch, name, fixture.reader()));
    require(take(ordinary_allocation.next()) && take(borrowed_allocation.next_inline_text(1, matches)) &&
                take(borrowed_exclusion.next_inline_text(1, matches)),
            "warm the exact same row-page owner before cutting allocations");
    const auto ordinary_exhausted = [&] {
        const glifistore::test::AllocationFailure exhausted{
            glifistore::test::AllocationLimits{.maximum_bytes = 64}};
        return ordinary_allocation.next();
    }();
    const auto borrowed_exhausted = [&] {
        const glifistore::test::AllocationFailure exhausted{
            glifistore::test::AllocationLimits{.maximum_bytes = 64}};
        return borrowed_allocation.next_inline_text(1, rejecting);
    }();
    const detail::PagedTableCursor::TextMatcher exclude = [](std::string_view) { return false; };
    const auto borrowed_skipped = [&] {
        const glifistore::test::AllocationFailure exhausted{
            glifistore::test::AllocationLimits{.maximum_bytes = 64}};
        return borrowed_exclusion.next_inline_text(1, exclude);
    }();
    require(
        !ordinary_exhausted && !borrowed_exhausted && ordinary_exhausted.error().code == ErrorCode::limit &&
            ordinary_exhausted.error().code == borrowed_exhausted.error().code &&
            ordinary_exhausted.error().message == borrowed_exhausted.error().message && invocations == 2 &&
            borrowed_skipped && *borrowed_skipped && !(*borrowed_skipped)->row,
        "an owning allocation failure precedes a competing matcher error; exclusion needs no row allocation");

    auto damaged = excluded.record;
    damaged[damaged.size() - paged::kInlineBigintCellBytes] = std::byte{0};
    const std::array malformed{paged::RowRecordImage{1, kGeneration, damaged}, records[1]};
    fixture.pages[first_page.id - 1] =
        take(paged::encode_row_page(first_page, kDatabase, table, kSchemaVersion, malformed));
    auto ordinary_damage = take(detail::PagedTableCursor::open(epoch, name, fixture.reader()));
    auto inline_damage = take(detail::PagedTableCursor::open(epoch, name, fixture.reader()));
    const auto full_error = ordinary_damage.next();
    const auto inline_error = inline_damage.next_inline_text(1, matches);
    rejects(full_error, ErrorCode::corruption, "the ordinary reader rejects the malformed trailing tag");
    rejects(inline_error, ErrorCode::corruption, "a nonmatching TEXT row still checks the trailing BIGINT");
    require(full_error.error().message == inline_error.error().message &&
                full_error.error().offset == inline_error.error().offset,
            "borrowed admission preserves the reached malformed cell diagnostic");
    rejects(inline_damage.next_inline_text(1, matches), ErrorCode::closed,
            "a rejected TEXT row prevents later rows from escaping");
    auto competing = take(detail::PagedTableCursor::open(epoch, name, fixture.reader()));
    const auto rejected_record = competing.next_inline_text(1, rejecting);
    require(!rejected_record && rejected_record.error().code == ErrorCode::corruption &&
                rejected_record.error().message == full_error.error().message && invocations == 2,
            "the complete row decoder rejects before invoking a competing SQL matcher error");
}

/// Fills full and short native column tiles and delta blocks through public reopen.
void recover_dense_column_tiles() {
    struct Scratch {
        std::filesystem::path root;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(root, ignored);
        }
    } scratch{take(platform::create_private_scratch(std::filesystem::temp_directory_path()))};

    const auto path = scratch.root / "tiles.gsdb";
    constexpr std::size_t kBaseRows = 321;
    constexpr std::size_t kTailRows = 137;
    detail::BigintColumnBounds expected_bounds;
    {
        const auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE packed (id BIGINT PRIMARY KEY NOT NULL, v BIGINT NOT NULL)"));
        take(database.execute("CREATE TABLE tiny (v BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO tiny VALUES (-19)"));
        const auto append = [&](std::size_t first, std::size_t count) {
            std::string insert = "INSERT INTO packed VALUES ";
            std::vector<Value> values;
            for (std::size_t row = first; row < first + count; ++row) {
                if (row != first) {
                    insert += ", ";
                }
                insert += "(?, ?)";
                const auto v = 7 - 2 * static_cast<std::int64_t>(row);
                if (row < kBaseRows) {
                    expected_bounds.include(v);
                }
                values.emplace_back(static_cast<std::int64_t>(row));
                values.emplace_back(v);
            }
            auto transaction = take(database.begin_transaction());
            require(take(transaction.execute(insert, values)).affected_rows == count,
                    "write every source row on the normal SQL path");
            success(transaction.commit());
        };
        append(0, kBaseRows);
        success(database.consolidate());
        append(kBaseRows, kTailRows);
    }

    {
        const auto file = take(paged::File::open(path));
        const auto catalog = take(detail::recover_paged_catalog(*file));
        const auto extent = take(detail::measure_paged_catalog(*file));
        const auto rows = kBaseRows + kTailRows;
        require(extent.bytes == catalog.canonical_catalog_extent && extent.cells == 2 * rows + 1 &&
                    extent.tables.size() == 2 && extent.tables.front().rows == rows &&
                    extent.tables.front().cumulative_cells == 2 * rows &&
                    extent.tables.back().cumulative_cells == extent.cells &&
                    extent.tables.back().cumulative_bytes == extent.bytes,
                "physical BIGINT segments and mixed delta share canonical logical accounting");
        const auto& packed = catalog.tables.at("packed");
        const auto& tiny = catalog.tables.at("tiny");
        require(packed.base && packed.base->row_count == kBaseRows && packed.delta.size() == kTailRows &&
                    tiny.base && tiny.base->row_count == 1 && tiny.base->bigint_cell_at(0, 0) == -19,
                "full, short and terminal native tiles coexist with a checked packed delta");
        const auto bounds = packed.base->bigint_bounds.at(1);
        require(bounds.maximum == expected_bounds.maximum && bounds.minimum == expected_bounds.minimum &&
                    bounds.modular_sum == expected_bounds.modular_sum && bounds.has_value && !bounds.has_null,
                "per-tile folds preserve signed extrema, modular sum and NULL witnesses");
    }

    const auto database = take(Database::open(path));
    const auto rows = take(database.query("SELECT id,v FROM packed ORDER BY id"));
    require(rows.rows.size() == kBaseRows + kTailRows, "reopen exposes the exact complete row sequence");
    for (std::size_t row = 0; row < rows.rows.size(); ++row) {
        const auto id = static_cast<std::int64_t>(row);
        require(rows.rows[row].values == std::vector<Value>{id, 7 - 2 * id},
                "every recovered native cell preserves its exact encounter ordinal across tile boundaries");
    }
}

/// A malformed second cell in a partially written private slot keeps the ordinary first diagnostic.
void reject_partial_packed_row() {
    struct Scratch {
        std::filesystem::path root;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(root, ignored);
        }
    } scratch{take(platform::create_private_scratch(std::filesystem::temp_directory_path()))};

    for (const auto prefix : {std::uint64_t{0}, std::uint64_t{2}}) {
        Fixture fixture;
        constexpr std::uint64_t table = 1;
        const std::array columns{Column{"a", SqlType::bigint, false, false},
                                 Column{"b", SqlType::bigint, false, false}};
        const auto row = fixture.next();
        const auto record = take(paged::encode_inline_bigint_row(std::array<std::int64_t, 2>{-90, 2}));
        auto malformed = record;
        malformed[malformed.size() - (1 + sizeof(std::int64_t))] = std::byte{0};
        const std::array records{paged::RowRecordImage{1, kGeneration, record},
                                 paged::RowRecordImage{2, kGeneration, malformed}};
        require(fixture.add(paged::encode_row_page(row, kDatabase, table, kSchemaVersion, records)) == row,
                "the malformed codec fixture preserves row page ownership");
        const std::array entries{paged::RowDirectoryEntry{1, kGeneration, paged::RowRecordLocation{row, 1}},
                                 paged::RowDirectoryEntry{2, kGeneration, paged::RowRecordLocation{row, 2}},
                                 paged::RowDirectoryEntry{3, kGeneration, paged::RowRecordLocation{row, 1}}};
        const auto directory =
            fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, table, entries));
        const auto definition = schema(fixture, "packed", columns, table);
        const auto descriptor = fixture.add(paged::encode_table_descriptor(fixture.next(), kDatabase,
                                                                           {table,
                                                                            kSchemaVersion,
                                                                            kGeneration,
                                                                            3,
                                                                            StorageMode::hybrid,
                                                                            definition,
                                                                            directory,
                                                                            {},
                                                                            {},
                                                                            prefix}));
        const std::array names{paged::CatalogNameEntry{"packed", table, descriptor}};
        const auto name_root = fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names));
        fixture.catalog_root(name_root, table);

        const auto path = scratch.root / ("partial-packed-" + std::to_string(prefix) + ".gsdb");
        const auto file = take(paged::File::create(path, kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
        const auto expected = paged::decode_row_values(malformed, columns, row, table, 2, kBytes, {});
        const auto recovered = detail::recover_paged_catalog(*file);
        require(!expected && !recovered && recovered.error().code == expected.error().code &&
                    recovered.error().message == expected.error().message &&
                    recovered.error().offset == expected.error().offset,
                "scratch rejection replays the first codec error before the later slot mismatch");
    }
}

/// Composite SQL identity is checked before a privately recovered owner can escape.
void recover_composite_keys() {
    struct Scratch {
        std::filesystem::path root;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(root, ignored);
        }
    } scratch{take(platform::create_private_scratch(std::filesystem::temp_directory_path()))};

    enum class Third { absent, duplicate, wrong_slot };

    struct Scenario {
        std::string_view name;
        std::int64_t second;
        std::string_view second_text;
        Third third;
    };

    constexpr std::array scenarios{Scenario{"ordered", 2, "y", Third::absent},
                                   Scenario{"equal", 4, "x", Third::absent},
                                   Scenario{"inverted", 2, "x", Third::absent},
                                   Scenario{"duplicate-after-inversion", 2, "x", Third::duplicate},
                                   Scenario{"malformed-after-equal", 4, "x", Third::wrong_slot}};
    detail::PagedCheckpointCache checkpoints;
    for (const auto& test : scenarios) {
        const bool ordered = test.second_text == "y";
        const bool adjacent_duplicate = test.second == 4;
        const bool duplicate = adjacent_duplicate || test.third == Third::duplicate;
        Fixture fixture;
        constexpr std::array<std::size_t, 2> key{1, 0};
        const std::array columns{Column{"a", SqlType::bigint, false, false},
                                 Column{"b", SqlType::text, false, false}, Column{"body", SqlType::text}};
        const auto definition = schema(fixture, "composite", columns, 1, key);
        const auto page = fixture.next();
        const std::array<Value, 3> first{std::int64_t{4}, std::string{"x"}, std::string(200, 'a')};
        const std::array<Value, 3> second{test.second, std::string{test.second_text}, std::monostate{}};
        const auto record_a = take(paged::encode_row_values(first, columns, page, {}, std::nullopt, kBytes));
        const auto record_b = take(paged::encode_row_values(second, columns, page, {}, std::nullopt, kBytes));
        std::vector records{paged::RowRecordImage{1, 1, record_a.record},
                            paged::RowRecordImage{2, 1, record_b.record}};
        std::vector entries{paged::RowDirectoryEntry{1, 1, paged::RowRecordLocation{page, 1}},
                            paged::RowDirectoryEntry{2, 1, paged::RowRecordLocation{page, 2}}};
        if (test.third != Third::absent) {
            records.push_back({3, 1, record_a.record});
            const std::uint16_t slot = test.third == Third::wrong_slot ? 2 : 3;
            entries.push_back({3, 1, paged::RowRecordLocation{page, slot}});
        }
        require(fixture.add(paged::encode_row_page(page, kDatabase, 1, kSchemaVersion, records)) == page,
                "compound rows keep their exact page coordinates");
        const auto directory =
            fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, 1, entries));
        const auto descriptor = fixture.add(paged::encode_table_descriptor(
            fixture.next(), kDatabase,
            {1, kSchemaVersion, 1, entries.size(), StorageMode::row, definition, directory, {}, {}}));
        const std::array names{paged::CatalogNameEntry{"composite", 1, descriptor}};
        fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                             1);
        const auto file =
            take(paged::File::create(scratch.root / (std::string{test.name} + ".gsdb"), kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
        const auto epoch = take(file->pin_root_epoch());
        const auto retained = detail::measure_paged_catalog(*file, *epoch);
        const auto preceding = checkpoints.value;
        const auto working = detail::PagedWorkingCatalog::open(*file, epoch, nullptr, &checkpoints);
        if (test.third == Third::wrong_slot) {
            require(!retained && !working && working.error().code == ErrorCode::corruption &&
                        working.error().message == "paged directory and row slot witnesses do not match" &&
                        retained.error().message == working.error().message && checkpoints.value == preceding,
                    "extent traversal reports the later bad record before deferred tuple equality");
            continue;
        }
        require(retained && retained->tables.front().ordered_composite_keys == ordered,
                "the retained scan certifies strict order in declaration order only");
        const auto catalog = detail::recover_paged_catalog(*file);
        const auto extent = detail::measure_paged_catalog(*file);
        if (duplicate) {
            rejects(catalog, ErrorCode::corruption, "equal composite keys reject even without an index root");
            rejects(extent, adjacent_duplicate ? ErrorCode::corruption : ErrorCode::unsupported,
                    "a non-strict sequence cannot supply the standalone extent proof");
            require(!working && working.error().code == ErrorCode::corruption &&
                        working.error().message == "duplicate persisted PRIMARY KEY" &&
                        checkpoints.value == preceding,
                    "the projected tuple spool rejects duplicates after any inversion");
        } else {
            require(working && catalog &&
                        catalog->tables.at("composite").primary_key_columns ==
                            std::vector<std::size_t>{1, 0} &&
                        detail::checked_composite_key_order(catalog->tables.at("composite")),
                    "recovery retains declared composite key order and unique typed tuples");
            const auto admitted = checkpoints.value;
            require(admitted && admitted != preceding && checkpoints.independently_measured &&
                        checkpoints.epoch.lock() == epoch,
                    "successful checkpoint admission retains the exact measured owner only");
            require(detail::PagedWorkingCatalog::open(*file, epoch, nullptr, &checkpoints).has_value() &&
                        checkpoints.value == admitted,
                    "a repeated private transaction shares the immutable measured checkpoint");
            const auto* promoted = detail::current_measured_extent(*file, checkpoints);
            require((promoted != nullptr) == ordered,
                    "deferred uniqueness alone never admits unordered unindexed compound accounting");
            if (ordered) {
                require(extent && extent->bytes == catalog->canonical_catalog_extent && extent->cells == 6,
                        "strict compound ordering supplies the exact bounded catalog extent");
                const auto work =
                    take(read_paged_catalog(*file, {.verify_ordered_composite_keys = true})).page_reads;
                require(promoted && promoted->bytes == extent->bytes && work != 0 &&
                            detail::current_measured_extent(*file, checkpoints, work) == promoted &&
                            !detail::current_measured_extent(*file, checkpoints, work - 1),
                        "the complete logical charge fits exactly and fails one page below");
                auto foreign = checkpoints;
                const auto borrowed = std::make_shared<int>(0);
                const std::shared_ptr<const paged::RootEpoch> alias(borrowed, epoch.get());
                foreign.epoch = alias;
                require(!detail::current_measured_extent(*file, foreign),
                        "a different owner with an identical epoch address cannot export a census");
                foreign.epoch.reset();
                require(!detail::current_measured_extent(*file, foreign),
                        "an expired owner requires the current-file proof");
                detail::PagedCheckpointCache supplied;
                require(detail::PagedWorkingCatalog::open(*file, epoch, &*extent, &supplied).has_value() &&
                            supplied.value && !supplied.independently_measured,
                        "a supplied extent cannot establish an independent census witness");
                require(!detail::current_measured_extent(*file, supplied),
                        "a supplied accounting vector cannot reenter as an independent census");
                const auto supplied_checkpoint = supplied.value;
                require(detail::PagedWorkingCatalog::open(*file, epoch, &*extent, &supplied).has_value() &&
                            supplied.value == supplied_checkpoint,
                        "the identical admitted extent may share its complete checkpoint");
                auto mismatched = *extent;
                ++mismatched.tables.front().table_id;
                rejects(detail::PagedWorkingCatalog::open(*file, epoch, &mismatched, &supplied),
                        ErrorCode::corruption, "a conflicting extent must reach ordinary admission");
                require(supplied.value == supplied_checkpoint &&
                            detail::PagedWorkingCatalog::open(*file, epoch, nullptr, &supplied).has_value() &&
                            supplied.value != supplied_checkpoint && supplied.independently_measured,
                        "the absent extent requires an independent census before reuse");
            } else {
                rejects(extent, ErrorCode::unsupported,
                        "compound inversion delegates uniqueness to recovery");
            }
        }
    }
}

/// A checked interval must validate its final carrier before a consumer borrows any coordinate.
void checked_run_projection(const paged::RowPageView& view, paged::RowRecordRun run, bool compact,
                            bool damaged) {
    constexpr std::array<std::size_t, 2> keys{2, 0};
    constexpr std::size_t width = 3;
    constexpr auto bytes = width * paged::kInlineBigintCellBytes;
    std::array<std::int64_t, paged::kMaxRowDirectoryLeafEntries * keys.size()> scratch{};
    ++run.first.slot;
    ++run.row_id;
    --run.count;
    const auto exact = std::span{scratch}.first(run.count * keys.size());
    require(!paged::CheckedBigintRun::bind(view, run, width, keys, exact, bytes - 1) &&
                !paged::CheckedBigintRun::bind(view, run, width, keys, exact.first(exact.size() - 1), bytes),
            "one fewer byte or one fewer projected cell rejects the entire run");
    const auto checked = paged::CheckedBigintRun::bind(view, run, width, keys, exact, bytes);
    if (damaged) {
        require(!checked && !paged::project_bigint_run(view, run, width, keys, exact, bytes),
                "a malformed later prefix invalidates borrowed and owned projections of the same suffix");
        --run.count;
        const auto prefix = paged::CheckedBigintRun::bind(view, run, width, keys, exact, bytes);
        require(prefix && prefix->borrowed_records() == compact,
                "an unreached corrupt suffix cannot disqualify an earlier complete interval");
        return;
    }
    require(checked && checked->borrowed_records() == compact,
            "only a canonical compact run borrows the complete admitted carrier");
    const auto visited = checked->visit([&](const auto& read, std::size_t lanes) {
        for (std::size_t lane = 0; lane < lanes; ++lane) {
            const auto image = view.record(static_cast<std::uint16_t>(run.first.slot + lane));
            std::array<std::int64_t, 2> scalar{};
            require(image &&
                        paged::decode_inline_bigint_projection(image->bytes, width, keys, scalar, bytes) &&
                        read(lane, 0) == scalar[0] && read(lane, 1) == scalar[1],
                    "the borrowed projection preserves reordered signs, ordinals and slot origins");
        }
        return lanes;
    });
    require(visited == run.count && paged::project_bigint_run(view, run, width, keys, exact, bytes),
            "both checked and materialized scans admit the same suffix");
    for (std::size_t lane = 0; lane < run.count; ++lane) {
        const auto image = view.record(static_cast<std::uint16_t>(run.first.slot + lane));
        std::array<std::int64_t, width> decoded{};
        require(image && paged::decode_inline_bigint_row(image->bytes, decoded, bytes) &&
                    exact[lane * keys.size()] == decoded[keys[0]] &&
                    exact[lane * keys.size() + 1] == decoded[keys[1]],
                "materialized coordinates agree with their original signed values");
    }
}

/// A cold private UPDATE measures complete dense pairs before the target, including an uneven last page.
void private_pair_run_census() {
    constexpr std::size_t count = 257;
    constexpr std::size_t group = 250;
    static_assert(count <= paged::kMaxBigintPairLeafEntries && count <= paged::kMaxRowDirectoryLeafEntries);
    constexpr std::array<std::size_t, 2> ordinals{1, 0};
    const std::array columns{Column{"a", SqlType::bigint, false, false},
                             Column{"b", SqlType::bigint, false, false},
                             Column{"payload", SqlType::bigint, false, false}};
    const test::ScratchDirectory scratch;
    enum class Shape { ordered, inverted, malformed_tail, competing_index, wrong_after_inversion };
    for (const auto shape : {Shape::ordered, Shape::inverted, Shape::malformed_tail, Shape::competing_index,
                             Shape::wrong_after_inversion}) {
        const bool wrong_suffix = shape == Shape::wrong_after_inversion;
        const bool damaged =
            shape == Shape::malformed_tail || shape == Shape::competing_index || wrong_suffix;
        Fixture fixture;
        const auto definition = schema(fixture, "staged", columns, 1, ordinals);
        std::vector<paged::RowDirectoryEntry> locations;
        std::vector<paged::BigintPairIndexEntry> entries;
        for (std::size_t first = 0; first < count; first += group) {
            const auto page = fixture.next();
            const auto lanes = std::min(group, count - first);
            std::vector<std::vector<std::byte>> owned(lanes);
            std::vector<paged::RowRecordImage> records;
            for (std::size_t lane = 0; lane < lanes; ++lane) {
                const auto id = first + lane + 1;
                auto value = static_cast<std::int64_t>(id);
                if ((shape == Shape::inverted || wrong_suffix) && (id == 17 || id == 18)) {
                    value = 35 - value;
                }
                const auto payload = id == 2   ? std::numeric_limits<std::int32_t>::min()
                                     : id == 3 ? std::numeric_limits<std::int32_t>::max()
                                               : -value;
                const std::array cells{value, value / 32, payload};
                if (first == 0) {
                    owned[lane].resize(paged::compact_bigint_row_extent(columns.size()));
                    require(paged::try_encode_compact_bigint_row(cells, owned[lane]),
                            "the first private record run uses compact signed lanes");
                } else {
                    owned[lane] = take(paged::encode_inline_bigint_row(cells));
                }
                if (damaged && id == group) {
                    // The last reserved byte must be zero even in a constant-width compact carrier.
                    owned[lane][7] = std::byte{1};
                }
                records.push_back({id, kGeneration, owned[lane]});
                locations.push_back(
                    {id, kGeneration, paged::RowRecordLocation{page, static_cast<std::uint16_t>(lane + 1)}});
                // After a local restart, the suffix is still checked against each live RowId.
                const bool wrong_owner =
                    (shape == Shape::competing_index && id == 17) || (wrong_suffix && id == 143);
                entries.push_back({{cells[1], cells[0]}, wrong_owner ? id + 1 : id});
            }
            require(fixture.add(paged::encode_row_page(page, kDatabase, 1, kSchemaVersion, records,
                                                       paged::RowPagePacking::relative_birth)) == page,
                    "the last record page retains its short consecutive suffix");
            const auto view =
                take(paged::RowPageView::open(fixture.pages.back(), page, kDatabase, 1, kSchemaVersion));
            checked_run_projection(view, {{page, 1}, first + 1, kGeneration, lanes}, first == 0,
                                   damaged && first == 0);
        }
        const auto directory =
            fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, 1, locations));
        std::ranges::sort(entries, {}, &paged::BigintPairIndexEntry::key);
        constexpr paged::PrimaryIndexBinding binding{1, kSchemaVersion, SqlType::bigint, 1, 0};
        const auto leaf = [&](std::span<const paged::BigintPairIndexEntry> slots) {
            return paged::BigintPairIndexChild{
                slots.front().key,
                fixture.add(paged::encode_bigint_pair_index_leaf(fixture.next(), kDatabase, binding, slots))};
        };
        // The second leaf starts five rows before the physical record-page change.
        constexpr auto split = group - 5;
        const std::array children{leaf(std::span{entries}.first(split)),
                                  leaf(std::span{entries}.subspan(split))};
        const auto index = fixture.add(
            paged::encode_bigint_pair_index_branch(fixture.next(), kDatabase, binding, 1, children));
        const auto descriptor = fixture.add(paged::encode_table_descriptor(
            fixture.next(), kDatabase,
            {1, kSchemaVersion, 1, count, StorageMode::row, definition, directory, index, {}}));
        const std::array names{paged::CatalogNameEntry{"staged", 1, descriptor}};
        fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                             1);
        const auto path = scratch.path() / ("census-" + std::to_string(std::to_underlying(shape)) + ".gsdb");
        const auto file = take(paged::File::create(path, kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
        const auto epoch = take(file->pin_root_epoch());
        detail::PagedCheckpointCache checkpoints;
        auto working = detail::PagedWorkingCatalog::open(*file, epoch, nullptr, &checkpoints);
        const auto ordinary = fixture.read();
        if (damaged) {
            rejects(ordinary, ErrorCode::corruption, "the ordinary scan detects reached row or index damage");
            rejects(working, ErrorCode::corruption,
                    "a malformed later payload cannot authorize a checkpoint");
            const auto expected = shape == Shape::competing_index || wrong_suffix
                                      ? "paged primary key does not resolve to its live row"
                                      : "invalid paged row value record";
            require(!checkpoints.value && working.error().message == ordinary.error().message &&
                        ordinary.error().message == expected,
                    "a declined run keeps the prior lookup failure before its malformed non-key suffix");
            continue;
        }
        const auto reads = take(ordinary).page_reads;
        const auto* extent = detail::current_measured_extent(*file, checkpoints, reads);
        require(working && extent && extent->tables.size() == 1 && extent->tables.front().rows == count &&
                    extent->cells == count * columns.size() &&
                    extent->tables.front().ordered_composite_keys == (shape == Shape::ordered) &&
                    extent->bytes == take(detail::recover_paged_catalog(*file)).canonical_catalog_extent &&
                    reads != 0 && !detail::current_measured_extent(*file, checkpoints, reads - 1),
                "the measured predecessor has the ordinary extent and exact lookup charges");
        rejects(detail::measure_paged_catalog(*file, *epoch, reads - 1), ErrorCode::limit,
                "the cold census still requires its final index coverage charge");
        detail::PagedTableBindingCache bindings;
        const auto update = take(sql::parse("UPDATE staged SET payload = 73 WHERE b = 8 AND a = 257"));
        require(take((*working)->stage(update, {}, bindings)).affected_rows == 1,
                "the first private UPDATE resolves the final live tuple in the short run");
        auto durable = take(detail::PagedTableCursor::open(epoch, "staged", *file));
        const auto row = take(durable.find_bigint_pair({8, 257}));
        require(row && row->values.back() == Value{std::int64_t{-257}},
                "preparing the last tuple preserves the pinned durable predecessor");
    }
}

/// A malformed pair tree must fail both its public point and whole-catalog witnesses.
void read_bigint_pair_index() {
    enum class Shape { valid, missing, wrong_row, extra };
    const glifistore::test::ScratchDirectory scratch;
    for (const auto shape : {Shape::valid, Shape::missing, Shape::wrong_row, Shape::extra}) {
        Fixture fixture;
        constexpr std::array<std::size_t, 2> key{1, 0};
        const std::array columns{Column{"a", SqlType::bigint, false, false},
                                 Column{"b", SqlType::bigint, false, false}, Column{"body", SqlType::text}};
        const auto definition = schema(fixture, "pair", columns, 1, key);
        const auto row = fixture.next();
        const std::array<Value, 3> first{std::int64_t{2}, std::int64_t{3}, std::string{"first"}};
        const std::array<Value, 3> second{std::int64_t{1}, std::int64_t{3}, std::monostate{}};
        const auto record_a = take(paged::encode_row_values(first, columns, row, {}, std::nullopt, kBytes));
        const auto record_b = take(paged::encode_row_values(second, columns, row, {}, std::nullopt, kBytes));
        const std::array records{paged::RowRecordImage{1, 1, record_a.record},
                                 paged::RowRecordImage{2, 1, record_b.record}};
        require(fixture.add(paged::encode_row_page(row, kDatabase, 1, kSchemaVersion, records)) == row,
                "pair rows retain their checked slots");
        const std::array locations{paged::RowDirectoryEntry{1, 1, paged::RowRecordLocation{row, 1}},
                                   paged::RowDirectoryEntry{2, 1, paged::RowRecordLocation{row, 2}}};
        const auto directory =
            fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, 1, locations));
        std::vector entries{paged::BigintPairIndexEntry{{3, 1}, 2}, paged::BigintPairIndexEntry{{3, 2}, 1}};
        if (shape == Shape::missing) {
            entries.pop_back();
        } else if (shape == Shape::wrong_row) {
            std::swap(entries[0].row_id, entries[1].row_id);
        } else if (shape == Shape::extra) {
            entries.push_back({{3, 4}, 1});
        }
        const auto index = fixture.add(paged::encode_bigint_pair_index_leaf(
            fixture.next(), kDatabase, {1, kSchemaVersion, SqlType::bigint, 1, 0}, entries));
        const auto descriptor = fixture.add(paged::encode_table_descriptor(
            fixture.next(), kDatabase,
            {1, kSchemaVersion, 1, locations.size(), StorageMode::row, definition, directory, index, {}}));
        const std::array names{paged::CatalogNameEntry{"pair", 1, descriptor}};
        fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                             1);
        const auto registry = take(paged::EpochRegistry::create(kDatabase, 1));
        const auto epoch = take(registry->register_epoch(fixture.anchor, fixture.roots));
        auto cursor = take(detail::PagedTableCursor::open(epoch, "pair", fixture.reader()));
        require(cursor.has_bigint_pair_index(), "cursor binds actual pair schema and index owner");
        const auto resolved = cursor.find_bigint_pair(shape == Shape::extra ? paged::BigintPairKey{3, 4}
                                                                            : paged::BigintPairKey{3, 2});
        const auto summary = fixture.read();
        const auto file = take(paged::File::create(
            scratch.path() / (std::to_string(static_cast<unsigned>(shape)) + ".gsdb"), kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
        const auto retained = take(file->pin_root_epoch());
        if (shape == Shape::missing) {
            detail::PagedTableBindingCache cache;
            detail::PagedTableBindingCache sibling;
            sibling.link_pair_census(cache);
            const auto checked = [&](paged::BigintPairKey query, detail::PagedTableReadLimits limits = {}) {
                auto source = take(detail::PagedTableCursor::open(retained, "pair", *file, limits, &cache));
                return source.find_bigint_pair(query);
            };
            const auto omitted = [&] {
                auto source = take(detail::PagedTableCursor::open(retained, "pair", *file, {}, &sibling));
                return source.find_bigint_pair({3, 2});
            };
            rejects(checked({4, 0}, {.max_row_visits = 1}), ErrorCode::limit,
                    "a rejected prefix cannot publish its partial coordinate bounds");
            rejects(omitted(), ErrorCode::corruption,
                    "a sibling cannot use the incomplete second-coordinate bound of a failed scan");
            rejects(checked({3, 2}), ErrorCode::corruption,
                    "the last live locator remains authoritative after a rejected prefix");
            require(!take(checked({4, 0})), "a different absent key admits a complete census");
            rejects(omitted(), ErrorCode::corruption,
                    "a shared gap leaves an unindexed live endpoint visible to the directory check");
            rejects(checked({3, 2}), ErrorCode::corruption,
                    "an omitted live endpoint still requires the ordinary directory proof");
        }
        const auto extent = detail::measure_paged_catalog(*file, *retained);
        const auto recovered = detail::recover_paged_catalog(*file);
        if (shape == Shape::valid) {
            require(resolved && *resolved &&
                        (**resolved).values == std::vector<Value>(first.begin(), first.end()) && summary &&
                        summary->live_rows == 2 && summary->primary_keys == 2 && extent && recovered,
                    "full and point pair checks match exact rows even after inversion");
        } else {
            rejects(resolved, ErrorCode::corruption, "missing, wrong and extra keys cannot yield a row");
            rejects(summary, ErrorCode::corruption, "callback census rejects an invalid pair relation");
            rejects(extent, ErrorCode::corruption, "native census rejects an invalid pair relation");
            rejects(recovered, ErrorCode::corruption, "recovery rejects an invalid pair relation");
        }
    }
}

/// A checked run must settle each live record before charging the next directory visit.
void cold_pair_record_run() {
    using detail::PagedTableCursor;
    using detail::PagedTableReadLimits;
    using Key = paged::BigintPairKey;
    enum class Shape {
        complete,
        shifted_identity,
        omitted_tail,
        malformed_tail,
        omitted_before_damage,
        compact_bad_prefix,
        omitted_before_bad_prefix,
        split_omission
    };
    constexpr std::size_t count = 24;
    constexpr std::size_t shifted = 11;
    constexpr std::array<std::size_t, 2> key{1, 0};
    const std::array columns{Column{"a", SqlType::bigint, false, false},
                             Column{"b", SqlType::bigint, false, false},
                             Column{"payload", SqlType::bigint, false, false}};
    const test::ScratchDirectory scratch;
    for (const auto shape : {Shape::complete, Shape::shifted_identity, Shape::omitted_tail,
                             Shape::malformed_tail, Shape::omitted_before_damage, Shape::compact_bad_prefix,
                             Shape::omitted_before_bad_prefix, Shape::split_omission}) {
        const bool split = shape == Shape::split_omission;
        const bool compact =
            split || shape == Shape::compact_bad_prefix || shape == Shape::omitted_before_bad_prefix;
        const bool competing =
            shape == Shape::omitted_before_damage || shape == Shape::omitted_before_bad_prefix;
        const bool missing = shape == Shape::omitted_tail || competing || split;
        const auto omitted = split ? count / 2 : competing ? shifted : count - 1;
        const auto coordinate = [split](std::size_t position) -> std::int64_t {
            if (!split) {
                return static_cast<std::int64_t>(position + 1);
            }
            if (position == 0) {
                return std::numeric_limits<std::int32_t>::min();
            }
            if (position == 1) {
                return std::numeric_limits<std::int32_t>::max();
            }
            // Alternate both sides of the probe in each page. The omitted slot carries 14.
            const auto rank = position % 2 == 0 ? position / 2 + 1 : count - position / 2;
            return 2 * static_cast<std::int64_t>(rank);
        };
        Fixture fixture;
        const auto definition = schema(fixture, "run", columns, 1, key);
        auto page = fixture.next();
        std::array<std::vector<std::byte>, count> owned;
        std::vector<paged::RowRecordImage> records;
        std::vector<paged::RowDirectoryEntry> locations;
        std::vector<paged::BigintPairIndexEntry> entries;
        const auto flush = [&] {
            require(fixture.add(paged::encode_row_page(page, kDatabase, 1, kSchemaVersion, records,
                                                       paged::RowPagePacking::relative_birth)) == page,
                    "each dense run occupies consecutive slots on one checked page");
            records.clear();
            page = fixture.next();
        };
        for (std::size_t position = 0; position < count; ++position) {
            if (split && position == omitted) {
                flush();
            }
            const auto id = position + 1;
            const auto value = coordinate(position);
            const std::array values{value, std::int64_t{-3}, -static_cast<std::int64_t>(id)};
            if (compact) {
                owned[position].resize(paged::compact_bigint_row_extent(values.size()));
                require(paged::try_encode_compact_bigint_row(values, owned[position]),
                        "every carrier has the same checked physical length before header mutation");
                if (!split && position == count - 1) {
                    owned[position][7] = std::byte{1};
                }
            } else {
                owned[position] = take(paged::encode_inline_bigint_row(values));
            }
            if (position == count - 1 &&
                (shape == Shape::malformed_tail || shape == Shape::omitted_before_damage)) {
                auto& bytes = owned[position];
                bytes[bytes.size() - paged::kInlineBigintCellBytes] = std::byte{0};
            }
            const bool displaced = shape == Shape::shifted_identity && position >= shifted;
            records.push_back({id + static_cast<std::uint64_t>(displaced), kGeneration, owned[position]});
            locations.push_back({id, kGeneration,
                                 paged::RowRecordLocation{page, static_cast<std::uint16_t>(records.size())}});
            if (!missing || position != omitted) {
                entries.push_back({{-3, value}, id});
            }
        }
        flush();
        if (split) {
            std::ranges::sort(entries, {}, &paged::BigintPairIndexEntry::key);
        }
        const auto directory =
            fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, 1, locations));
        const auto index = fixture.add(paged::encode_bigint_pair_index_leaf(
            fixture.next(), kDatabase, {1, kSchemaVersion, SqlType::bigint, 1, 0}, entries));
        const auto descriptor = fixture.add(paged::encode_table_descriptor(
            fixture.next(), kDatabase,
            {1, kSchemaVersion, 1, count, StorageMode::row, definition, directory, index, {}}));
        const std::array names{paged::CatalogNameEntry{"run", 1, descriptor}};
        fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)),
                             1);
        const auto file = take(paged::File::create(
            scratch.path() / ("run-" + std::to_string(std::to_underlying(shape)) + ".gsdb"), kDatabase));
        success(file->commit(fixture.anchor, fixture.pages));
        const auto epoch = take(file->pin_root_epoch());
        const Key query{-3, missing ? coordinate(omitted) : -1};
        const auto compare = [&](PagedTableReadLimits limits) {
            auto scalar = take(PagedTableCursor::open(epoch, "run", fixture.reader(), limits));
            auto native = take(PagedTableCursor::open(epoch, "run", *file, limits));
            const auto reference = scalar.find_bigint_pair(query);
            auto actual = native.find_bigint_pair(query);
            if (reference) {
                require(!*reference && actual && !*actual && !take(native.next()),
                        "the complete same-page run proves terminal absence");
            } else {
                require(!actual && actual.error().code == reference.error().code &&
                            actual.error().message == reference.error().message,
                        "the native run preserves the scalar first error and diagnostic");
            }
            return actual;
        };
        const auto prefix = shape == Shape::shifted_identity ? shifted : omitted;
        rejects(compare({.max_row_visits = prefix}), ErrorCode::limit,
                "an exhausted prefix stops before a later corrupt slot or omitted key");
        rejects(compare({.max_row_visits = count, .row_bytes = 26}), ErrorCode::limit,
                "the full-run allowance does not waive the first record's three BIGINT charge");
        if (competing) {
            const auto first = compare({.max_row_visits = omitted + 1});
            rejects(first, ErrorCode::corruption, "the admitted matching slot precedes any further visit");
            require(first.error().message == "paged index omits a matching live row",
                    "later payload corruption cannot mask the earlier live key");
        }
        const auto full = compare({.max_row_visits = count});
        if (split) {
            rejects(full, ErrorCode::corruption, "the admitted suffix begins with an omitted live key");
            // The two absent probes straddle the omitted key, strictly inside each page's trailing range.
            detail::PagedTableBindingCache bindings;
            const auto retained = [&](Key probe) {
                auto native = take(PagedTableCursor::open(epoch, "run", *file, {}, &bindings));
                return native.find_bigint_pair(probe);
            };
            for (const auto offset : {-1, 1}) {
                require(!take(retained({query[0], query[1] + offset})),
                        "both checked runs contribute opposite trailing bounds under a matching lead");
                const auto actual = retained(query);
                rejects(actual, ErrorCode::corruption, "an interior run gap cannot cover its live endpoint");
                require(actual.error().message == full.error().message,
                        "the first record after the page boundary remains authoritative under either bound");
            }
        }
        if (shape == Shape::complete) {
            require(full && !*full, "exact visit allowance admits every record in the leaf");
        } else if (shape == Shape::compact_bad_prefix) {
            rejects(full, ErrorCode::corruption, "a malformed final compact prefix invalidates the run");
            require(full.error().message == "invalid paged row value record",
                    "the last reserved byte retains the original scalar diagnostic");
        } else if (shape == Shape::malformed_tail) {
            rejects(full, ErrorCode::corruption, "a malformed final non-key carrier rejects absence");
            require(full.error().message == "invalid paged row value for schema",
                    "the last payload retains the ordinary carrier diagnostic");
        } else {
            rejects(full, ErrorCode::corruption, "a witness mismatch or omitted key rejects");
            require(full.error().message == (shape == Shape::shifted_identity
                                                 ? "paged directory and row slot witnesses do not match"
                                                 : "paged index omits a matching live row"),
                    "the first reached directory authority failure identifies its exact cause");
        }
    }
}

/// A typed prefix never crosses the requested run, the current slot range or an identity break.
void checked_pair_leaf_prefix() {
    using Key = paged::BigintPairKey;
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    constexpr std::array entries{
        paged::BigintPairIndexEntry{Key{low, high}, 5}, paged::BigintPairIndexEntry{Key{-1, low}, 6},
        paged::BigintPairIndexEntry{Key{-1, high}, 7}, paged::BigintPairIndexEntry{Key{high, low}, 9}};
    Fixture fixture;
    const auto ref = fixture.next();
    const paged::PrimaryIndexBinding binding{1, kSchemaVersion, SqlType::bigint, 1, 0};
    const auto image = take(paged::encode_bigint_pair_index_leaf(ref, kDatabase, binding, entries));
    const auto view = take(paged::PrimaryIndexView::open(image, ref, kDatabase, binding));
    std::size_t visits = 0;
    const auto read = [&](std::size_t lane, std::size_t component) {
        ++visits;
        return entries.at(lane).key.at(component);
    };
    require(view.matching_pair_prefix(entries.size(), 5, 1, read) == 0 &&
                view.matching_pair_prefix(1, 6, entries.size(), read) == 0 &&
                view.matching_pair_prefix(0, std::numeric_limits<std::uint64_t>::max(), 2, read) == 0 &&
                view.matching_pair_prefix(0, 5, 0, read) == 0 && visits == 0,
            "inadmissible ranges cannot borrow any coordinate");
    require(view.matching_pair_prefix(0, 5, entries.size(), read) == 3,
            "signed extremes match up to the exact first wrong row identity");
    const auto suffix = [&](std::size_t lane, std::size_t component) { return read(lane + 1, component); };
    require(view.matching_pair_prefix(1, 6, 2, suffix) == 2 && view.matching_pair_prefix(1, 6, 1, read) == 0,
            "a subrun compares both coordinates in index order");
    const auto missing = [&](std::size_t lane, std::size_t component) {
        require(lane <= 2, "a miss must stop before touching a subsequent coordinate");
        return lane == 2 && component == 1 ? low : read(lane, component);
    };
    require(view.matching_pair_prefix(0, 5, entries.size(), missing) == 2,
            "a matching first component never conceals a different second component");
}

/// Each side of a cold gap needs its true tuple extremum, including peers away from both run edges.
void cold_pair_run_neighbors(bool aligned) {
    using detail::PagedTableBindingCache;
    using detail::PagedTableCursor;
    using Key = paged::BigintPairKey;
    constexpr Key lower{-4, std::numeric_limits<std::int64_t>::max()};
    constexpr Key upper{4, std::numeric_limits<std::int64_t>::min()};
    constexpr std::array<std::int64_t, 8> coordinates{-5, 0, lower[1], 6, upper[1], 11, 1, 3};
    constexpr std::array<std::int64_t, 24> leading{5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 7,
                                                   7, 7, 7, 8, 8, 8, 8, 8, 9, 9, 9, 9};
    constexpr std::size_t count = leading.size();
    constexpr std::array<std::size_t, 2> ordinals{1, 0};
    const std::array columns{Column{"a", SqlType::bigint, false, false},
                             Column{"b", SqlType::bigint, false, false},
                             Column{"payload", SqlType::bigint, false, false}};
    Fixture fixture;
    const auto definition = schema(fixture, "neighbors", columns, 1, ordinals);
    std::vector<paged::RowDirectoryEntry> locations;
    std::vector<paged::BigintPairIndexEntry> entries;
    for (const auto sign : {1, -1}) {
        const auto page = fixture.next();
        std::array<std::vector<std::byte>, count> owned;
        std::vector<paged::RowRecordImage> records;
        for (std::size_t lane = 0; lane < count; ++lane) {
            const auto id = locations.size() + 1;
            const auto ordinal = static_cast<std::int64_t>(lane);
            // The aligned group places the omitted signed extremes in different complete quartets.
            // The mixed variant exchanges slot two across pages, then changes the lead at the
            // unindexed tuple. Later strict groups have lengths three, four, five and four.
            const auto interior = sign > 0 ? 4U : 2U;
            const auto direction = !aligned && lane == 1 ? -sign : sign;
            const bool closest = aligned ? lane < coordinates.size() : lane == interior;
            const Key key{direction * (closest ? 4 : leading[lane]), coordinates[lane % coordinates.size()]};
            const std::array values{key[1], key[0], ordinal};
            owned[lane] = take(paged::encode_inline_bigint_row(values));
            records.push_back({id, kGeneration, owned[lane]});
            locations.push_back(
                {id, kGeneration, paged::RowRecordLocation{page, static_cast<std::uint16_t>(lane + 1)}});
            if (key != lower && key != upper) {
                entries.push_back({key, id});
            }
        }
        require(fixture.add(paged::encode_row_page(page, kDatabase, 1, kSchemaVersion, records,
                                                   paged::RowPagePacking::relative_birth)) == page,
                "each side of the gap occupies one checked record run");
    }
    std::ranges::sort(entries, {}, &paged::BigintPairIndexEntry::key);
    const auto directory =
        fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, 1, locations));
    const auto index = fixture.add(paged::encode_bigint_pair_index_leaf(
        fixture.next(), kDatabase, {1, kSchemaVersion, SqlType::bigint, 1, 0}, entries));
    const auto descriptor = fixture.add(paged::encode_table_descriptor(
        fixture.next(), kDatabase,
        {1, kSchemaVersion, 1, locations.size(), StorageMode::row, definition, directory, index, {}}));
    const std::array names{paged::CatalogNameEntry{"neighbors", 1, descriptor}};
    fixture.catalog_root(fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names)), 1);
    const test::ScratchDirectory scratch;
    const auto file = take(paged::File::create(scratch.path() / "neighbors.gsdb", kDatabase));
    success(file->commit(fixture.anchor, fixture.pages));
    const auto epoch = take(file->pin_root_epoch());
    PagedTableBindingCache bindings;
    const auto probe = [&](Key key) {
        auto cursor = take(PagedTableCursor::open(epoch, "neighbors", *file, {}, &bindings));
        return cursor.find_bigint_pair(key);
    };
    require(!take(probe({0, 0})), "a miss lies strictly between the two runs in reverse encounter order");
    for (const auto endpoint : {lower, upper}) {
        auto scalar = take(PagedTableCursor::open(epoch, "neighbors", fixture.reader()));
        auto cold = take(PagedTableCursor::open(epoch, "neighbors", *file));
        const auto ordinary = scalar.find_bigint_pair(endpoint);
        const auto unretained = cold.find_bigint_pair(endpoint);
        const auto retained = probe(endpoint);
        rejects(ordinary, ErrorCode::corruption, "the scalar scan finds an unindexed live tuple");
        rejects(unretained, ErrorCode::corruption,
                "uncached matching cannot skip an omitted live tuple after alternating signed leads");
        rejects(retained, ErrorCode::corruption, "a completed gap cannot hide its live endpoint");
        require(unretained.error().message == ordinary.error().message &&
                    retained.error().message == ordinary.error().message &&
                    ordinary.error().message == "paged index omits a matching live row",
                "mixed first coordinates retain both omitted tuples as exact open endpoints");
    }
    require(!take(probe({-4, lower[1] - 1})) && !take(probe({4, upper[1] + 1})),
            "a query sharing the leading coordinate must inspect every trailing peer in order");
}

/// Reuse completed native pair witnesses only under their original page, visit and row allowances.
void verify_native_pair_witnesses() {
    using detail::PagedTableBindingCache;
    using detail::PagedTableBindingCacheTestAccess;
    using detail::PagedTableCursor;
    using detail::PagedTableReadLimits;
    using Key = paged::BigintPairKey;
    test::ScratchDirectory scratch;
    const auto path = scratch.path() / "pair-witnesses.gsdb";
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE pairs (a BIGINT NOT NULL,b BIGINT NOT NULL,p BIGINT NOT NULL,"
                        "PRIMARY KEY(b,a))"));
        take(db.execute("INSERT INTO pairs VALUES (1,4,10),(9,4,20),(-1,8,30),(7,8,40),(6,12,50)"));
    }
    const auto file = take(paged::File::open(path));
    const auto owner = take(file->pin_root_epoch());
    PagedTableBindingCache cache;
    PagedTableBindingCache sibling;
    sibling.link_pair_census(cache);
    constexpr Key lower{4, 1};
    constexpr Key upper{4, 9};
    constexpr Key first_miss{4, 3};
    constexpr Key later_miss{4, 7};
    constexpr Key outside_high{4, 12};
    constexpr Key outside_low{7, std::numeric_limits<std::int64_t>::min()};
    constexpr Key outside_first{-1, 3};
    constexpr Key outside_stripe{8, 8};
    constexpr Key inside_stripe{8, 3};
    constexpr std::array keys{lower, upper};
    for (const auto key : keys) {
        auto source = take(PagedTableCursor::open(owner, "pairs", *file, {}, &cache));
        const auto row = take(source.find_bigint_pair(key));
        require(row && row->values[0] == Value{key[1]} && row->values[1] == Value{key[0]},
                "native pair hit verifies tuple order and the actual row");
    }
    auto cold_absence = take(PagedTableCursor::open(owner, "pairs", *file, {}, &cache));
    require(PagedTableBindingCacheTestAccess::has_point_memo(cache),
            "two distinct completed pair hits admit the shared inline index memo");
    require(!take(cold_absence.find_bigint_pair(first_miss)), "first pair miss checks complete directory");
    // A cold walk needs a directory frame larger than a page. An admitted proof checks only the index.
    const auto constrained = [&](const std::shared_ptr<const paged::RootEpoch>& epoch,
                                 PagedTableBindingCache* bindings, Key key,
                                 PagedTableReadLimits limits = {}) {
        auto source = take(PagedTableCursor::open(epoch, "pairs", *file, limits, bindings));
        const test::AllocationFailure exhausted{test::AllocationLimits{.maximum_bytes = paged::kPageBytes}};
        return source.find_bigint_pair(key);
    };
    rejects(constrained(owner, nullptr, outside_first), ErrorCode::limit,
            "a cold proof requires the separately allocated directory frame");
    require(!take(constrained(owner, &sibling, outside_first)),
            "a fresh lane reuses the first coordinate bounds with an interior second coordinate");
    require(!PagedTableBindingCacheTestAccess::has_point_memo(sibling),
            "handoff never shares the private index memo");
    require(!take(constrained(owner, &sibling, outside_stripe)) &&
                !take(constrained(owner, &cache, outside_stripe)),
            "a different tuple gap inside both global ranges uses its own trailing coordinate bounds");
    require(!take(constrained(owner, &sibling, {6, 3})),
            "an empty first-coordinate residue excludes a miss inside both global ranges");
    rejects(constrained(owner, &sibling, inside_stripe), ErrorCode::limit,
            "an interior tuple of an occupied residue still requires the authoritative directory");
    rejects(constrained(owner, &sibling, {12, 3}), ErrorCode::limit,
            "colliding leading keys combine their trailing bounds instead of replacing them");
    rejects(constrained(owner, &sibling, outside_stripe, {.max_row_visits = 4}), ErrorCode::limit,
            "a stripe cannot spend five checked visits under a four-visit allowance");
    rejects(constrained(owner, &sibling, outside_first, {.max_row_visits = 2}), ErrorCode::limit,
            "a second lane cannot consume a proof with a different visit allowance");
    rejects(constrained(owner, &sibling, outside_first, {.row_bytes = 26}), ErrorCode::limit,
            "a second lane cannot consume a proof with a different byte allowance");
    const auto unrelated = std::make_shared<int>(0);
    const std::shared_ptr<const paged::RootEpoch> alias(unrelated, owner.get());
    rejects(constrained(alias, &sibling, outside_first), ErrorCode::limit,
            "a borrowed epoch address does not admit a different control block");
    require(!take(constrained(owner, &sibling, outside_first)),
            "declined operations leave the original epoch proof available");
    std::uint64_t requests = 0;
    const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        ++requests;
        return file->read_snapshot_page(*owner, ref, kind, bytes);
    };
    auto oracle = take(PagedTableCursor::open(owner, "pairs", read));
    require(!take(oracle.find_bigint_pair(outside_first)) && requests > 0,
            "the independent scan charges registration, index, directory and record pages");
    const PagedTableReadLimits exact{.max_page_reads = requests};
    const PagedTableReadLimits short_budget{.max_page_reads = requests - 1};
    require(!take(constrained(owner, &sibling, outside_first, exact)),
            "the borrowing lane requires exactly the physical walk's logical page allowance");
    for (const auto& epoch : {owner, alias}) {
        auto source = take(PagedTableCursor::open(epoch, "pairs", *file, short_budget, &sibling));
        auto control = take(PagedTableCursor::open(epoch, "pairs", *file, short_budget));
        const auto ordinary = control.find_bigint_pair(outside_first);
        const auto linked = source.find_bigint_pair(outside_first);
        rejects(ordinary, ErrorCode::limit, "the native cold walk needs its final logical page");
        rejects(linked, ErrorCode::limit, "a sibling cannot erase the last page's debit");
        require(ordinary.error().message == linked.error().message,
                "declined reuse retains the exact page limit diagnostic under both owners");
        rejects(source.next(), ErrorCode::closed, "a declined and failed lookup stays rejected");
    }
    auto retained = take(PagedTableCursor::open(owner, "pairs", *file, {}, &cache));
    require(!take(retained.find_bigint_pair(later_miss)) && !take(retained.next()),
            "the second tuple is absent within the completed open interval");
    for (const auto key : {outside_high, outside_low}) {
        auto source = take(PagedTableCursor::open(owner, "pairs", *file, {}, &cache));
        require(!take(source.find_bigint_pair(key)) && !take(source.next()),
                "second-key bounds cover misses across distinct tuple gaps");
    }
    for (const auto key : keys) {
        auto boundary = take(PagedTableCursor::open(owner, "pairs", *file, {}, &cache));
        require(take(boundary.find_bigint_pair(key)).has_value(), "gap endpoints remain exact live hits");
    }
    const auto compare = [&](PagedTableReadLimits limits, Key key) {
        const auto query = [&](PagedTableBindingCache* reused) -> Result<std::optional<Row>> {
            auto source = PagedTableCursor::open(owner, "pairs", *file, limits, reused);
            if (!source) {
                return std::unexpected(std::move(source.error()));
            }
            return source->find_bigint_pair(key);
        };
        const auto plain = query(nullptr);
        const auto reused = query(&cache);
        require(plain.has_value() == reused.has_value(),
                "pair reuse preserves the ordinary admission outcome");
        if (plain) {
            require(plain->has_value() == reused->has_value() &&
                        (!*plain || (**plain).values == (**reused).values),
                    "pair reuse preserves the ordinary complete row or absence");
        } else {
            require(plain.error().code == reused.error().code &&
                        plain.error().message == reused.error().message,
                    "pair reuse preserves the first checked rejection");
        }
    };
    for (std::uint64_t pages = 0; pages <= 20; ++pages) {
        compare({.max_page_reads = pages}, outside_stripe);
        compare({.max_page_reads = pages}, later_miss);
        compare({.max_page_reads = pages}, outside_high);
        compare({.max_page_reads = pages}, outside_low);
        compare({.max_page_reads = pages}, lower);
    }
    compare({.max_row_visits = 2}, later_miss);
    compare({.max_row_visits = 2}, outside_high);
    compare({.row_bytes = 26}, outside_low);
    compare({.row_bytes = 26}, later_miss);
    compare({.row_bytes = 26}, upper);
}

/// A checked positional append must preserve the owning evaluator's outcomes and prefix transfer.
void checked_positional_bigint_extension() {
    const paged::SchemaDefinition schema{
        "dense",
        {Column{"id", SqlType::bigint, true, false}, Column{"payload", SqlType::bigint, false, false}}};
    const detail::PagedDmlTable source{schema, StorageMode::hybrid, 1, 0, 7};
    const auto insert = std::get<sql::Insert>(take(sql::parse("INSERT INTO dense VALUES (?,?),(?,?)")));
    const std::array<Value, 4> arguments{std::numeric_limits<std::int64_t>::min(), std::int64_t{-5},
                                         std::numeric_limits<std::int64_t>::max(), std::int64_t{8}};
    std::vector<detail::PagedWriteRow> staged;
    std::size_t native_calls = 0;
    std::size_t validations = 0;
    const auto evaluate = [&](const detail::PagedDmlTable& input, const sql::Insert& statement,
                              std::span<const Value> parameters, bool native, bool transfer_error = false,
                              bool key_error = false) {
        staged.clear();
        native_calls = 0;
        validations = 0;
        const detail::PagedDmlEmitRow emit = [&](std::uint64_t id, const Row& row) -> Result<void> {
            if (transfer_error) {
                return std::unexpected(Error{ErrorCode::io, "private transfer rejected"});
            }
            staged.push_back({id, row});
            return {};
        };
        const detail::PagedDmlEmitBigints typed = [&](std::uint64_t id,
                                                      std::span<const std::int64_t> cells) -> Result<void> {
            ++native_calls;
            Row row;
            for (const auto cell : cells) {
                row.values.emplace_back(cell);
            }
            return emit(id, row);
        };
        return detail::extend_paged_insert(
            input, statement, 18, parameters, emit,
            [&](const detail::PagedDmlResult&) -> Result<void> {
                ++validations;
                if (key_error) {
                    return std::unexpected(Error{ErrorCode::constraint, "duplicate key"});
                }
                return {};
            },
            native ? typed : detail::PagedDmlEmitBigints{});
    };
    const auto baseline = take(evaluate(source, insert, arguments, false));
    const auto expected = staged;
    const auto candidate = take(evaluate(source, insert, arguments, true));
    require(candidate.rows == baseline.rows && candidate.row_bytes == baseline.row_bytes &&
                candidate.row_id_high_water == baseline.row_id_high_water &&
                candidate.affected_rows == baseline.affected_rows && native_calls == 2 && validations == 1 &&
                staged.size() == expected.size(),
            "typed positional append settles the same geometry and callback order");
    for (std::size_t ordinal = 0; ordinal < staged.size(); ++ordinal) {
        require(staged[ordinal].id == expected[ordinal].id &&
                    staged[ordinal].values.values == expected[ordinal].values.values,
                "typed positional append preserves signed cells and stable RowIds");
    }
    rejects(evaluate(source, insert, arguments, true, true), ErrorCode::io,
            "the first deferred typed transfer error survives");
    require(native_calls == 1 && validations == 0, "a failed transfer stops writes and key verification");
    rejects(evaluate(source, insert, arguments, true, false, true), ErrorCode::constraint,
            "typed staging keeps final key admission");
    auto invalid = arguments;
    invalid.back() = std::monostate{};
    const auto ordinary_error = evaluate(source, insert, invalid, false, true);
    const auto candidate_error = evaluate(source, insert, invalid, true, true);
    require(!ordinary_error && !candidate_error && ordinary_error.error().code == ErrorCode::constraint &&
                candidate_error.error().code == ordinary_error.error().code &&
                candidate_error.error().message == ordinary_error.error().message && native_calls == 0,
            "a later constraint error precedes a deferred transfer after positional admission declines");
    const auto missing = std::span{arguments}.first(3);
    const auto ordinary_missing = evaluate(source, insert, missing, false);
    const auto candidate_missing = evaluate(source, insert, missing, true);
    require(!ordinary_missing && !candidate_missing &&
                ordinary_missing.error().message == candidate_missing.error().message && native_calls == 0,
            "missing arguments retain their ordinary diagnostic");
    const auto full =
        detail::PagedDmlTable{schema, StorageMode::hybrid, detail::kMaxRows, 0, detail::kMaxRows};
    const auto rejected = evaluate(full, insert, missing, true);
    require(!rejected && rejected.error().code == ErrorCode::limit &&
                rejected.error().message == "table exceeds row limit" && native_calls == 0 && staged.empty(),
            "the row limit precedes missing parameter evaluation");
}

/// Check full private candidates, delayed transfer errors and exact RowIds across statement shapes.
void transform_private_mutations() {
    const paged::SchemaDefinition schema{
        "ledger", {Column{"id", SqlType::bigint, true, false}, Column{"label", SqlType::text}}};
    using detail::PagedWriteRow;
    const std::array old{PagedWriteRow{17, Row{{std::int64_t{2}, std::string{"old"}}}},
                         PagedWriteRow{23, Row{{std::int64_t{3}, std::string{"retained"}}}}};
    std::vector<PagedWriteRow> staged;
    const auto run = [&](std::string_view sql_text, std::span<const Value> parameters = {},
                         std::uint64_t high_water = 31, bool reject_stage = false,
                         std::size_t base_rows = 1) {
        std::size_t next = 0;
        staged.clear();
        return detail::transform_paged_dml(
            {schema, StorageMode::hybrid, old.size(), base_rows, high_water}, take(sql::parse(sql_text)),
            parameters,
            [&]() -> Result<std::optional<PagedWriteRow>> {
                if (next == old.size()) {
                    return std::nullopt;
                }
                return std::optional{old[next++]};
            },
            [&](std::uint64_t id, const Row& values) -> Result<void> {
                if (reject_stage) {
                    return std::unexpected(Error{ErrorCode::io, "test private transfer failure"});
                }
                staged.push_back({id, values});
                return {};
            },
            [&](const detail::PagedDmlResult& candidate) -> Result<void> {
                auto order = detail::prepare_paged_key_order(
                    schema.columns, schema.primary_key_columns, candidate.rows,
                    [&](std::size_t ordinal) -> Result<PagedWriteRow> { return staged.at(ordinal); });
                if (!order) {
                    return std::unexpected(std::move(order.error()));
                }
                return {};
            });
    };

    const auto updated = take(run("UPDATE ledger SET id = id + 20, label = 'replacement' WHERE id = 2"));
    require(updated.rows == 2 && updated.base_rows == 0 && !updated.point &&
                updated.row_id_high_water == 31 && updated.row_bytes == updated.old_row_bytes + 8 &&
                updated.affected_rows == 1 && staged[0].id == 17 &&
                staged[0].values.values == std::vector<Value>{std::int64_t{22}, std::string{"replacement"}} &&
                staged[1].id == 23 && staged[1].values.values == old[1].values.values,
            "variable-width key UPDATE retains stable RowIds and validates the whole successor");
    const auto deleted = take(run("DELETE FROM ledger WHERE id = 2"));
    require(deleted.rows == 1 && deleted.base_rows == 0 && !deleted.point && deleted.affected_rows == 1 &&
                deleted.row_id_high_water == 31 && staged.front().id == 23,
            "DELETE retains the surviving identity and high water");
    const auto point = take(run("UPDATE ledger SET label = 'next' WHERE 3 = id", {}, 31, false, 0));
    require(point.affected_rows == 1 && point.point && point.point->key == Value{3} &&
                point.point->row_id == 23 && point.point->ordinal == 1 &&
                staged.back().values.values[1] == Value{std::string{"next"}},
            "exact row-backed UPDATE carries the stable point identity and its encounter ordinal");
    const auto erased = take(run("DELETE FROM ledger WHERE id = 2", {}, 31, false, 0));
    require(erased.point && erased.point->key == Value{2} && erased.point->row_id == 17 &&
                erased.point->ordinal == 0 && staged.size() == 1 && staged.front().id == 23,
            "exact row-backed DELETE carries the omitted point identity");
    const std::array null_parameter{Value{std::monostate{}}};
    const auto absent =
        take(run("UPDATE ledger SET label = 'absent' WHERE id = ?", null_parameter, 31, false, 0));
    require(absent.affected_rows == 0 && !absent.point && staged.size() == old.size(),
            "an exact NULL key leaves the rows unchanged and observes no point effect");
    const std::array long_text{Value{std::string(paged::kInlineTextBytes + 1, 'a')}};
    const auto external = take(run("UPDATE ledger SET label = ? WHERE id = 3", long_text, 31, false, 0));
    require(external.affected_rows == 1 && !external.point &&
                staged.back().values.values[1] == long_text.front(),
            "an exact UPDATE needing external value pages keeps the general successor");
    const auto appended = take(run("INSERT INTO ledger VALUES (5, NULL)"));
    require(appended.rows == 3 && appended.base_rows == 1 && appended.row_id_high_water == 32 &&
                appended.row_bytes == appended.old_row_bytes + 10 && staged.back().id == 32,
            "INSERT retains the prior prefix and charges the new typed cells");

    staged.clear();
    std::vector<std::size_t> key_reads;
    const auto insert = std::get<sql::Insert>(take(sql::parse("INSERT INTO ledger VALUES (5, NULL)")));
    const auto extension = take(detail::extend_paged_insert(
        {schema, StorageMode::hybrid, old.size(), 1, 31}, insert, appended.old_row_bytes, {},
        [&](std::uint64_t id, const Row& values) -> Result<void> {
            staged.push_back({id, values});
            return {};
        },
        [&](const detail::PagedDmlResult& candidate) -> Result<void> {
            const auto checked = detail::proves_paged_key_extension(
                schema.columns, schema.primary_key_columns, old.size(), candidate.rows,
                [&](std::size_t ordinal) -> Result<PagedWriteRow> {
                    key_reads.push_back(ordinal);
                    return ordinal < old.size() ? old[ordinal] : staged.at(ordinal - old.size());
                });
            require(take(checked), "the exact previous key and incoming tuple extend the strict proof");
            return {};
        }));
    require(staged.size() == 1 && staged.front().id == 32 && key_reads == std::vector<std::size_t>{1, 2} &&
                extension.rows == appended.rows && extension.base_rows == appended.base_rows &&
                extension.row_bytes == appended.row_bytes,
            "paged extension emits only incoming rows and inspects only the exact old tail");
    for (const auto key : {std::int64_t{3}, std::int64_t{1}}) {
        require(!take(detail::proves_paged_key_extension(
                    schema.columns, schema.primary_key_columns, old.size(), old.size() + 1,
                    [&](std::size_t ordinal) -> Result<PagedWriteRow> {
                        if (ordinal < old.size()) {
                            return old[ordinal];
                        }
                        return PagedWriteRow{32, Row{{key, std::monostate{}}}};
                    })),
                "equality and inversion request the complete key proof");
    }

    const std::array extra{Value{std::int64_t{7}}};
    rejects(run("INSERT INTO ledger VALUES (2, 'duplicate')", extra), ErrorCode::constraint,
            "the candidate duplicate precedes surplus parameters");
    rejects(run("INSERT INTO ledger VALUES (2, 'duplicate')", {}, std::numeric_limits<std::uint64_t>::max()),
            ErrorCode::constraint, "the candidate duplicate precedes exhausted RowId capacity");
    const auto expression = run("UPDATE ledger SET id = 10 / (id - 3)", {}, 31, true);
    require(!expression && expression.error().code == ErrorCode::invalid_argument &&
                expression.error().message == "invalid BIGINT division",
            "a later ordinary expression failure precedes a private scratch error");
}

/// Compare qualified native membership and paged membership at every comparator invocation.
void paged_distinct_comparison_trace() {
    if (!platform::has_qualified_comparison_work()) {
        return;
    }
    constexpr std::size_t count = 16'384;

    struct Candidate {
        std::int64_t key;
        std::size_t id;
    };

    using Trace = std::vector<std::pair<std::size_t, std::size_t>>;

    struct Before {
        using is_transparent = void;
        const std::vector<std::int64_t>& values;
        Trace& calls;

        bool operator()(const Candidate& left, std::size_t right) const {
            calls.emplace_back(left.id, right);
            return left.key < values[right];
        }

        bool operator()(std::size_t left, const Candidate& right) const {
            calls.emplace_back(left, right.id);
            return values[left] < right.key;
        }

        bool operator()(std::size_t left, std::size_t right) const {
            calls.emplace_back(left, right);
            return values[left] < values[right];
        }
    };

    std::vector<std::int64_t> values;
    values.reserve(count);
    Trace native_calls;
    Trace page_calls;
    const Before native_before{values, native_calls};
    const Before page_before{values, page_calls};
    std::set<std::size_t, Before> native(native_before);
    auto paged_index = take(detail::PagedDistinctLinks::open(count));
    const auto visit = [&](Candidate candidate) {
        native_calls.clear();
        page_calls.clear();
        const auto native_hint = native.lower_bound(candidate);
        const auto page_hint = take(paged_index.lower_bound(candidate, page_before));
        const auto successor = page_hint.successor();
        const auto expected = native_hint == native.end() ? std::nullopt : std::optional{*native_hint};
        require(successor == expected, "paged DISTINCT returns the exact native lower bound");
        const auto native_unique = !expected || native_before(candidate, *expected);
        const auto page_unique = !successor || page_before(candidate, *successor);
        require(native_unique == page_unique && native_calls == page_calls,
                "paged DISTINCT preserves candidate comparison order before result admission");
        if (native_unique) {
            const auto ordinal = values.size();
            values.push_back(candidate.key);
            native.emplace_hint(native_hint, ordinal);
            success(paged_index.insert(page_hint, ordinal, page_before));
            require(native_calls == page_calls, "paged DISTINCT preserves hinted comparison order");
        }
    };
    for (std::size_t index = 0; index < count; ++index) {
        const auto key = static_cast<std::int64_t>((index * 5483) % count) - 8192;
        visit({key, count + index});
        if (index % 4 == 0) {
            visit({key, 2 * count + index});
        }
    }
    require(values.size() == count, "paged DISTINCT retains every representative across scratch windows");
}

/// Match the qualified map search, insertion and group order across scratch windows.
void paged_group_comparison_trace() {
    if (!platform::has_qualified_comparison_work()) {
        return;
    }
    constexpr std::size_t count = 12'288;

    struct Key {
        std::size_t value;
        std::size_t encounter;
    };

    using Trace = std::vector<std::pair<std::size_t, std::size_t>>;

    struct Before {
        Trace& calls;

        bool operator()(const Key& left, const Key& right) const {
            calls.emplace_back(left.encounter, right.encounter);
            return left.value < right.value;
        }
    };

    struct PageBefore {
        const std::vector<Key>& representatives;
        Before before;

        bool operator()(const Key& left, std::size_t right) const {
            return before(left, representatives.at(right));
        }

        bool operator()(std::size_t left, const Key& right) const {
            return before(representatives.at(left), right);
        }
    };

    Trace native_calls;
    Trace paged_calls;
    std::map<Key, std::size_t, Before> native(Before{native_calls});
    std::vector<Key> representatives;
    representatives.reserve(count);
    auto paged_index = take(detail::PagedDistinctLinks::open(count));
    const PageBefore compare{representatives, Before{paged_calls}};
    const auto visit = [&](Key candidate) {
        native_calls.clear();
        paged_calls.clear();
        const bool inserted = native[candidate]++ == 0;
        const auto [node, added] = take(paged_index.find_or_insert(candidate, compare));
        require(added == inserted && paged_calls == native_calls,
                "paged GROUP preserves every native map comparison in order");
        if (added) {
            require(node == representatives.size(),
                    "paged GROUP assigns consecutive representative ordinals");
            representatives.push_back(candidate);
        } else {
            require(representatives.at(node).value == candidate.value,
                    "paged GROUP returns the original equivalent representative");
        }
    };
    const auto key_at = [](std::size_t index) { return index * 5'483 % count; };
    for (std::size_t index = 0; index < count; ++index) {
        visit({key_at(index), index});
        if (index % 4 == 0) {
            visit({key_at(index / 3), count + index});
        }
    }
    auto expected = native.cbegin();
    success(paged_index.in_order([&](std::size_t node) -> Result<bool> {
        require(expected != native.cend() && expected->first.encounter == representatives.at(node).encounter,
                "paged GROUP visits the same first-encounter representatives in key order");
        ++expected;
        return true;
    }));
    require(expected == native.cend() && representatives.size() == count,
            "paged GROUP retains all distinct representatives");
}

/// Verify typed ordering across more than one private sorted run and ordinal page.
void paged_key_order_runs() {
    constexpr std::size_t count = 1'025;
    const std::array columns{Column{"label", SqlType::text, false, false},
                             Column{"major", SqlType::bigint, false, false}};
    constexpr std::array<std::size_t, 2> composite{1, 0};
    const auto key_at = [](std::size_t ordinal) {
        const auto rank = count - ordinal;
        return Row{{std::to_string(rank % 3) + std::string(11 + rank % 13, 'x'),
                    static_cast<std::int64_t>(rank / 3)}};
    };
    const auto order = take(detail::prepare_paged_key_order(
        columns, composite, count, [&](std::size_t ordinal) -> Result<detail::PagedWriteRow> {
            return detail::PagedWriteRow{ordinal + 1, key_at(ordinal)};
        }));
    require(order.size() == count && !order.encounter_order(),
            "the key-order tape retains every source ordinal after inversion");
    for (std::size_t rank = 0; rank < count; ++rank) {
        require(take(order.at(rank)) == count - rank - 1, "read the exact sorted ordinal across pages");
    }
    rejects(detail::prepare_paged_key_order(columns, composite, count,
                                            [&](std::size_t ordinal) -> Result<detail::PagedWriteRow> {
                                                return detail::PagedWriteRow{
                                                    ordinal + 1, key_at(ordinal == 900 ? 123 : ordinal)};
                                            }),
            ErrorCode::constraint, "a duplicate across two sorted runs rejects");
}

/// A checked unary cell reader must observe the same strict and replay ordinals.
void paged_key_cell_order() {
    const std::array columns{Column{"payload", SqlType::bigint, false, false},
                             Column{"key", SqlType::bigint, true, false},
                             Column{"other", SqlType::bigint, false, false}};
    const auto verify = [&](std::span<const Value> keys, std::optional<std::size_t> failed,
                            std::optional<std::size_t> prior, ErrorCode duplicate = ErrorCode::constraint) {
        std::vector<std::size_t> row_trace;
        std::vector<std::size_t> cell_trace;
        const auto key_at = [&](std::size_t ordinal) -> Result<Value> {
            if (ordinal == failed) {
                return std::unexpected(Error{ErrorCode::io, "injected private key read"});
            }
            return keys[ordinal];
        };
        const detail::PagedKeyRead read = [&](std::size_t ordinal) -> Result<detail::PagedWriteRow> {
            row_trace.push_back(ordinal);
            return key_at(ordinal).transform([&](Value&& key) {
                return detail::PagedWriteRow{ordinal + 1, Row{{Value{7}, std::move(key), Value{9}}}};
            });
        };
        const detail::PagedKeyCellRead cell = [&](std::size_t ordinal) -> Result<Value> {
            cell_trace.push_back(ordinal);
            return key_at(ordinal);
        };
        const detail::PagedKeyRead unused = [](std::size_t) -> Result<detail::PagedWriteRow> {
            return std::unexpected(Error{ErrorCode::io, "unexpected boxed key replay"});
        };
        const auto same_error = [](const Error& left, const Error& right) {
            return left.code == right.code && left.message == right.message && left.offset == right.offset;
        };
        if (prior) {
            const auto ordinary = detail::proves_paged_key_extension(columns, {}, *prior, keys.size(), read);
            const auto typed =
                detail::proves_paged_key_extension(columns, {}, *prior, keys.size(), unused, &cell);
            require(ordinary.has_value() == typed.has_value() &&
                        (ordinary ? *ordinary == *typed : same_error(ordinary.error(), typed.error())),
                    "typed extension preserves exact acceptance and diagnostic precedence");
        } else {
            const auto ordinary = detail::prepare_paged_key_order(columns, {}, keys.size(), read, duplicate);
            const auto typed =
                detail::prepare_paged_key_order(columns, {}, keys.size(), unused, duplicate, &cell);
            require(ordinary.has_value() == typed.has_value(),
                    "typed key order preserves ordinary acceptance");
            if (ordinary) {
                require(ordinary->encounter_order() == typed->encounter_order() &&
                            ordinary->size() == typed->size(),
                        "typed key order preserves its admitted proof strategy");
                for (std::size_t ordinal = 0; ordinal < keys.size(); ++ordinal) {
                    require(take(ordinary->at(ordinal)) == take(typed->at(ordinal)),
                            "typed key replay preserves exact sorted source ordinals");
                }
            } else {
                require(same_error(ordinary.error(), typed.error()),
                        "typed key order preserves its first error");
            }
        }
        require(row_trace == cell_trace, "typed and ordinary key checks read identical reached ordinals");
    };
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    const std::array<Value, 4> rising{smallest, std::int64_t{-1}, std::int64_t{0}, largest};
    const std::array<Value, 4> repeated{std::int64_t{1}, std::int64_t{1}, std::int64_t{-1}, largest};
    const std::array<Value, 4> inverted{std::int64_t{2}, std::int64_t{1}, std::int64_t{4}, std::int64_t{3}};
    const std::array<Value, 4> inverted_duplicate{std::int64_t{2}, std::int64_t{1}, std::int64_t{2}, largest};
    const std::array<Value, 3> wrong{smallest, 9.5, largest};
    verify(rising, {}, {});
    verify(rising, 2, {});
    verify(repeated, 2, {});
    verify(repeated, {}, {}, ErrorCode::corruption);
    verify(inverted, {}, {});
    verify(inverted, 2, {});
    verify(inverted_duplicate, {}, {});
    verify(wrong, {}, {});
    verify(rising, {}, 2);
    verify(rising, 2, 2);
    verify(repeated, 2, 1);
    verify(inverted, {}, 1);
    std::vector<Value> descending;
    for (std::int64_t value = 1'025; value > 0; --value) {
        descending.emplace_back(value);
    }
    verify(descending, {}, {});
}

/// Checks branch fences compare exact names sharing a prefix beyond one page.
void external_names_and_key() {
    std::string first_name(paged::kMaxInlineCatalogNameBytes + 100, 'n');
    std::string second_name = first_name;
    first_name.back() = '\0';
    second_name.back() = static_cast<char>(0xFF);
    const std::string text = long_label();
    const std::array<Value, 1> values{text};
    const std::array<Column, 1> columns{Column{"key", SqlType::text, true, false}};

    for (const bool wrong_schema : {false, true}) {
        Fixture fixture;
        const auto text_index = overflow(fixture, {1, 1, 0, text.size()}, std::as_bytes(std::span(text)));
        const auto row = fixture.next();
        const std::array refs{paged::RowValueOverflow{0, text_index}};
        const auto encoded = take(paged::encode_row_values(values, columns, row, refs, std::nullopt, kBytes));
        const std::array records{paged::RowRecordImage{1, 1, encoded.record}};
        require(fixture.add(paged::encode_row_page(row, kDatabase, 1, kSchemaVersion, records)) == row,
                "external primary key row gets its expected witness");
        const std::array rows{paged::RowDirectoryEntry{1, 1, paged::RowRecordLocation{row, 1}}};
        const auto directory =
            fixture.add(paged::encode_row_directory_leaf(fixture.next(), kDatabase, 1, rows));
        const std::array keys{
            paged::PrimaryIndexEntry{std::cref(values[0]), 1, paged::PrimaryIndexOverflow{1, text_index}}};
        const auto index = fixture.add(paged::encode_primary_index_leaf(
            fixture.next(), kDatabase, {1, kSchemaVersion, SqlType::text, 0}, keys));

        const auto first_schema = schema(fixture, first_name, columns, 1);
        const auto other_schema = wrong_schema ? schema(fixture, first_name, columns, 1) : first_schema;
        const auto second_schema = schema(fixture, second_name, columns, 2);
        const auto descriptor_a = fixture.add(paged::encode_table_descriptor(
            fixture.next(), kDatabase,
            {1, kSchemaVersion, 1, 1, StorageMode::row, first_schema, directory, index, {}}));
        const auto descriptor_b = fixture.add(paged::encode_table_descriptor(
            fixture.next(), kDatabase,
            {2, kSchemaVersion, 1, 0, StorageMode::row, second_schema, {}, {}, {}}));
        const paged::CatalogNameOverflow overflow_a{other_schema, 1, kSchemaVersion};
        const paged::CatalogNameOverflow overflow_b{second_schema, 2, kSchemaVersion};
        const std::array names_a{paged::CatalogNameEntry{first_name, 1, descriptor_a, overflow_a}};
        const std::array names_b{paged::CatalogNameEntry{second_name, 2, descriptor_b, overflow_b}};
        const auto catalog_a =
            fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names_a));
        const auto catalog_b =
            fixture.add(paged::encode_catalog_name_leaf(fixture.next(), kDatabase, names_b));
        const std::array names{paged::CatalogNameChild{first_name, catalog_a, overflow_a},
                               paged::CatalogNameChild{second_name, catalog_b, overflow_b}};
        const auto catalog =
            fixture.add(paged::encode_catalog_name_branch(fixture.next(), kDatabase, 1, names));
        fixture.catalog_root(catalog, 2);

        if (wrong_schema) {
            rejects(fixture.read(), ErrorCode::corruption,
                    "exact even identical long name bytes cannot substitute another schema incarnation");
        } else {
            std::vector<std::string> seen;
            const PagedCatalogVisitor visitor{
                .table = [&](const paged::TableDescriptor&,
                             const paged::SchemaDefinition& schema) -> Result<void> {
                    seen.push_back(schema.table_name);
                    return {};
                },
                .row = [&](const paged::TableDescriptor&, std::uint64_t id, std::uint64_t,
                           const Row& value) -> Result<void> {
                    require(id == 1 && value.values.size() == 1 && value.values[0] == values[0],
                            "long primary key bytes are the typed value they index");
                    return {};
                }};
            const auto checked = take(fixture.read({}, visitor));
            require(checked.tables == 2 && checked.primary_keys == 1 &&
                        seen == std::vector<std::string>{first_name, second_name},
                    "branch fences compare exact names sharing a prefix beyond one page");
            const auto registry = take(paged::EpochRegistry::create(kDatabase, 1));
            const auto epoch = take(registry->register_epoch(fixture.anchor, fixture.roots));
            auto cursor = take(detail::PagedTableCursor::open(epoch, first_name, fixture.reader()));
            require(cursor.indexed_primary_column() == 0, "the TEXT key uses the qualified unary index");
            rejects(cursor.find_primary(Value{std::int64_t{1}}), ErrorCode::invalid_argument,
                    "a TEXT index requires the exact argument type");
            const auto hit = take(cursor.find_primary(values[0]));
            require(hit && hit->values == std::vector<Value>{values[0]} && !take(cursor.next()),
                    "a typed TEXT probe verifies and returns an overflow key exactly");

            struct Scratch {
                std::filesystem::path root;

                ~Scratch() {
                    std::error_code ignored;
                    std::filesystem::remove_all(root, ignored);
                }
            } scratch{take(platform::create_private_scratch(std::filesystem::temp_directory_path()))};

            const auto file = take(paged::File::create(scratch.root / "external-key.gsdb", kDatabase));
            success(file->commit(fixture.anchor, fixture.pages));
            const auto owner = take(file->pin_root_epoch());
            detail::PagedTableBindingCache bindings;
            std::uint64_t requests = 0;
            const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
                ++requests;
                return file->read_snapshot_page(*owner, ref, kind, bytes);
            };
            auto reference = take(detail::PagedTableCursor::open(owner, first_name, read));
            const auto expected = take(reference.find_primary(values[0]));
            require(expected && expected->values == hit->values && requests > 1,
                    "the callback traces the full external-key and row witness reads");
            for (std::size_t repeat = 0; repeat != 2; ++repeat) {
                auto native = take(detail::PagedTableCursor::open(owner, first_name, *file,
                                                                  {.max_page_reads = requests}, &bindings));
                const auto actual = take(native.find_primary(values[0]));
                require(actual && actual->values == expected->values,
                        "external nodes retain their full native key validation across repeated hits");
                auto limited = take(detail::PagedTableCursor::open(
                    owner, first_name, *file, {.max_page_reads = requests - 1}, &bindings));
                const auto rejection = limited.find_primary(values[0]);
                rejects(rejection, ErrorCode::limit, "an external-key node cannot skip its page charges");
            }
        }
    }
}

/// Checks page budget limits graph reads before invoking the next callback.
void errors_and_limits() {
    for (const auto flaw :
         {Flaw::name_fence, Flaw::name_schema, Flaw::duplicate_table, Flaw::row_fence, Flaw::row_high_water,
          Flaw::row_slot, Flaw::row_schema, Flaw::row_count, Flaw::key_extra, Flaw::key_missing,
          Flaw::key_wrong_row, Flaw::key_fence, Flaw::escaped_child, Flaw::missing_identity_root}) {
        auto fixture = fixture_for(flaw);
        rejects(fixture.read(), ErrorCode::corruption, "contradictory typed graph witness rejects");
    }
    auto segmented = fixture_for(Flaw::segment);
    const auto unowned = segmented.read();
    rejects(unowned, ErrorCode::corruption, "a column locator without a manifest is corrupt");
    require(unowned.error().message == "paged column locator differs from its consolidated prefix",
            "an unowned segment position is rejected before resolving its contents");

    auto extra = fixture_for(Flaw::key_extra);
    const auto unchecked = take(extra.read(PagedCatalogReadLimits{.verify_primary_keys = false}));
    require(unchecked.live_rows == 2 && unchecked.primary_keys == 0 && extra.index_page_reads == 0,
            "an explicitly unverified key tree is omitted from proofs and visited reads");

    auto limited = fixture_for();
    rejects(limited.read(PagedCatalogReadLimits{.max_page_reads = 1}), ErrorCode::limit,
            "page budget limits graph reads before invoking the next callback");
    require(limited.page_reads == 1, "read budget stops at its exact read count");
    rejects(limited.read(PagedCatalogReadLimits{.max_tables = 1}), ErrorCode::limit,
            "table budget is honored");
    rejects(limited.read(PagedCatalogReadLimits{.schema_bytes = 12}), ErrorCode::limit,
            "schema budget is honored");
    rejects(limited.read(PagedCatalogReadLimits{.row_bytes = 128}), ErrorCode::limit,
            "materialized overflow text remains under the row budget");
    require(take(limited.read()).tables == 3, "budget rejection does not affect a subsequent verification");
    std::size_t visited = 0;
    const PagedCatalogVisitor rejected_visitor{
        .row = [&](const paged::TableDescriptor&, std::uint64_t, std::uint64_t, const Row&) -> Result<void> {
            ++visited;
            return std::unexpected(Error{ErrorCode::execution, "verification caller rejected the first row"});
        }};
    rejects(limited.read({}, rejected_visitor), ErrorCode::execution, "visitor failure propagates");
    require(visited == 1, "no later row is emitted following visitor rejection");
    limited.roots.generation += 1;
    rejects(limited.read(), ErrorCode::invalid_argument, "mismatching snapshot witnesses reject");
    auto foreign = fixture_for();
    foreign.anchor.identity.high += 1;
    rejects(foreign.read(), ErrorCode::corruption, "a checksummed image from a foreign database rejects");

    Fixture empty;
    empty.anchor.identity = kDatabase;
    const auto summary = take(empty.read(PagedCatalogReadLimits{.max_page_reads = 0, .max_tables = 0}));
    require(summary.tables == 0 && summary.page_reads == 0 && summary.table_id_high_water == 0,
            "an admitted new empty catalog visits no pages and has no issued tables");

    empty.catalog_root({}, 55);
    const auto retired = take(empty.read());
    require(retired.tables == 0 && retired.page_reads == 1 && retired.table_id_high_water == 55,
            "an emptied catalog retains its counter");
    auto underreported = fixture_for(Flaw::none, 2);
    rejects(underreported.read(), ErrorCode::corruption, "catalog counter cannot be less than a live ID");
}

/// Exercise a complete typed point read without traversing unrelated records.
void indexed_row_read() {
    const Value key{std::int64_t{10}};
    auto fixture = fixture_for(Flaw::escaped_child, 3);
    const auto row =
        take(read_paged_primary_row(fixture.anchor, fixture.roots, "alpha", key, fixture.reader()));
    require(row && row->values == std::vector<Value>{long_label(), key, 9.25, false},
            "read exactly the indexed row, including its overflow, despite an unrelated invalid table");
    require(fixture.row_page_reads == 1 && fixture.index_page_reads == 2 && fixture.directory_page_reads == 2,
            "index hit follows one index path and one row-directory path");

    auto miss = fixture_for(Flaw::none, 3);
    require(!take(read_paged_primary_row(miss.anchor, miss.roots, "alpha", std::int64_t{9}, miss.reader())) &&
                miss.directory_page_reads == 0 && miss.row_page_reads == 0,
            "an exact miss does not read the row directory or records");
    rejects(read_paged_primary_row(miss.anchor, miss.roots, "absent", key, miss.reader()),
            ErrorCode::execution, "missing table has a distinct checked outcome");

    auto limited = fixture_for(Flaw::none, 3);
    rejects(read_paged_primary_row(limited.anchor, limited.roots, "alpha", key, limited.reader(),
                                   PagedPrimaryReadLimits{.max_page_reads = 3}),
            ErrorCode::limit, "charge every attempted read at the bound");
    require(limited.page_reads == 3 && limited.row_page_reads == 0,
            "read budget failure has the exact prefix and allocates no output row");
    rejects(read_paged_primary_row(limited.anchor, limited.roots, "alpha", key, limited.reader(),
                                   PagedPrimaryReadLimits{.row_bytes = 128}),
            ErrorCode::limit, "point overflow observes the checked row byte budget");

    for (const auto flaw : {Flaw::name_schema, Flaw::row_high_water, Flaw::row_slot, Flaw::key_wrong_row}) {
        auto bad = fixture_for(flaw, 3);
        rejects(read_paged_primary_row(bad.anchor, bad.roots, "alpha", key, bad.reader()),
                ErrorCode::corruption, "a contradictory indexed row witness rejects");
    }
}

} // namespace

/// Runs bounded catalog traversal, typed row and malformed-link witnesses.
int main() try {
    projected_dense_cursor();
    observed_projected_range_limits();
    observed_dense_row_versions(false);
    observed_dense_row_versions(true);
    inline_text_cursor();
    local_and_persisted();
    verify_text_primary_gaps();
    observed_text_ranges(false);
    observed_text_ranges(true);
    recover_sql_catalog();
    checked_catalog_census_closure();
    checked_same_leaf_census<false>();
    checked_same_leaf_census<true>();
    private_pair_run_census();
    read_table_cursor();
    recover_dense_column_tiles();
    reject_partial_packed_row();
    recover_composite_keys();
    read_bigint_pair_index();
    cold_pair_record_run();
    checked_pair_leaf_prefix();
    cold_pair_run_neighbors(false);
    cold_pair_run_neighbors(true);
    verify_native_pair_witnesses();
    checked_positional_bigint_extension();
    transform_private_mutations();
    paged_distinct_comparison_trace();
    paged_group_comparison_trace();
    paged_key_order_runs();
    paged_key_cell_order();
    external_names_and_key();
    errors_and_limits();
    indexed_row_read();
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
