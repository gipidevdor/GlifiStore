// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/primary_insert.hpp"
#include "storage/paged/row_append.hpp"
#include "storage/paged/row_update.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/schema.hpp"
#include "storage/paged/table_descriptor.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace paged = glifistore::storage::paged;
using glifistore::Column;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::SqlType;
using glifistore::StorageMode;
using glifistore::Value;

constexpr paged::Identity kDatabase{89, 107};
constexpr std::uint64_t kTable = 19;
constexpr std::uint64_t kSchema = 1;
constexpr paged::Anchor kBase{1, 9, kDatabase, {9, 1}};
constexpr paged::Anchor kTarget{2, 15, kDatabase, {15, 2}};
constexpr std::array<paged::PageRef, 3> kDestinations{{{10, 2}, {11, 2}, {12, 2}}};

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

/// Converts an unexpected failure into a test diagnostic.
void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

/// Requires the checked error code so a different failure does not satisfy the witness.
template <typename T> void rejects(const Result<T>& result, ErrorCode code) {
    require(!result && result.error().code == code, "unexpected row update rejection outcome");
}

struct Scratch {
    std::filesystem::path directory =
        take(glifistore::vfs::detail::create_private_scratch(std::filesystem::temp_directory_path()));

    /// Removes the private fixture directory after its handles are released.
    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }
};

/// Checks that old and new roots preserve exact typed values and their respective shared rows.
void publishes_two_level_update() {
    const Scratch scratch;
    const auto path = scratch.directory / "rows.gsdb";
    auto file = take(paged::File::create(path, kDatabase));
    const std::array columns{Column{"title", SqlType::text}, Column{"units", SqlType::bigint},
                             Column{"measure", SqlType::real}, Column{"visible", SqlType::boolean}};
    const std::array before_values{Value{std::string{"before"}}, Value{std::int64_t{-31}}, Value{1.25},
                                   Value{false}};
    const std::array after_values{Value{std::string{"longer after value"}}, Value{std::int64_t{47}},
                                  Value{-35.5}, Value{true}};
    auto encode_values = [&](std::span<const Value> values, paged::PageRef owner) {
        return take(paged::encode_row_values(values, columns, owner, {}, std::nullopt, 1024)).record;
    };
    const auto old_bytes = encode_values(before_values, {1, 1});
    const auto right_bytes = encode_values(after_values, {3, 1});
    const auto replacement = encode_values(after_values, kDestinations.front());
    const std::array old_records{paged::RowRecordImage{10, 1, old_bytes},
                                 paged::RowRecordImage{20, 1, old_bytes}};
    const std::array right_records{paged::RowRecordImage{100, 1, right_bytes}};
    const std::array left_entries{paged::RowDirectoryEntry{10, 1, paged::RowRecordLocation{{1, 1}, 1}},
                                  paged::RowDirectoryEntry{20, 1, paged::RowRecordLocation{{1, 1}, 2}}};
    const std::array right_entries{paged::RowDirectoryEntry{100, 1, paged::RowRecordLocation{{3, 1}, 1}}};
    const std::array children{paged::RowDirectoryChild{10, {2, 1}}, paged::RowDirectoryChild{100, {4, 1}}};
    auto table = paged::TableDescriptor{kTable, kSchema, 1, 100, StorageMode::row, {6, 1}, {5, 1}, {}, {}};
    const auto schema = take(paged::encode_schema_definition("tracked", columns, 1024));
    const std::array base_catalog{paged::CatalogNameEntry{"tracked", kTable, {7, 1}}};
    const std::array initial{
        take(paged::encode_row_page({1, 1}, kDatabase, kTable, kSchema, old_records)),
        take(paged::encode_row_directory_leaf({2, 1}, kDatabase, kTable, left_entries)),
        take(paged::encode_row_page({3, 1}, kDatabase, kTable, kSchema, right_records)),
        take(paged::encode_row_directory_leaf({4, 1}, kDatabase, kTable, right_entries)),
        take(paged::encode_row_directory_branch({5, 1}, kDatabase, kTable, 1, children)),
        take(paged::encode_schema_chunk({6, 1}, kDatabase, {kTable, kSchema}, schema.size(), 0, {}, schema)),
        take(paged::encode_table_descriptor({7, 1}, kDatabase, table)),
        take(paged::encode_catalog_name_leaf({8, 1}, kDatabase, base_catalog)),
        take(paged::encode_root_set(kBase, {1, 9, {8, 1}, {}, {}})),
    };
    success(file->commit(kBase, initial));
    std::size_t reads{};
    const paged::RowUpdatePageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> output) {
        ++reads;
        return file->read_page(ref, kind, output);
    };
    auto plan = take(paged::plan_row_update(kBase, table.row_directory, kTable, kSchema, 10, 1, replacement,
                                            kDestinations, reader));
    require(reads == 3 && plan.previous == left_entries[0] &&
                plan.replacement == paged::RowDirectoryEntry{10, 2, paged::RowRecordLocation{{10, 2}, 1}} &&
                plan.displaced_directory == std::vector<paged::PageRef>{{5, 1}, {2, 1}} &&
                plan.directory_root == paged::PageRef{11, 2},
            "planner reads exactly the old path and row, then prepares a new root");
    const auto branch = take(paged::RowDirectoryView::open(plan.images[1], {11, 2}, kDatabase, kTable));
    require(branch.child(0) == paged::RowDirectoryChild{10, {12, 2}} && branch.child(1) == children[1],
            "copied branch changes only the routed reference");
    const auto leaf = take(paged::RowDirectoryView::open(plan.images[2], {12, 2}, kDatabase, kTable));
    require(leaf.entry(1) == left_entries[1], "the other row keeps its shared old physical page");
    rejects(paged::plan_row_update(kBase, table.row_directory, kTable, kSchema, 11, 1, replacement,
                                   kDestinations, reader),
            ErrorCode::conflict);
    rejects(paged::plan_row_update(kBase, table.row_directory, kTable, kSchema, 10, 1, replacement,
                                   std::span(kDestinations).first<2>(), reader),
            ErrorCode::limit);
    auto unsafe = kDestinations;
    unsafe[0].id = 1;
    rejects(paged::plan_row_update(kBase, table.row_directory, kTable, kSchema, 10, 1, replacement, unsafe,
                                   reader),
            ErrorCode::invalid_argument);
    const auto fail_read = [](paged::PageRef, paged::PageKind, std::span<std::byte>) -> Result<void> {
        return std::unexpected(Error{ErrorCode::io, "forced row update witness failure"});
    };
    rejects(paged::plan_row_update(kBase, table.row_directory, kTable, kSchema, 10, 1, replacement,
                                   kDestinations, fail_read),
            ErrorCode::io);
    require(take(file->anchor()) == kBase, "private planning has no publication authority");

    constexpr std::array<paged::PageRef, 2> catalog_destinations{{{13, 2}, {14, 2}}};
    auto revised = take(paged::plan_catalog_row_revision(kBase, {8, 1}, "tracked", {kTable, {7, 1}},
                                                         plan.directory_root, catalog_destinations, reader));
    table.revision = kTarget.generation;
    table.row_directory = plan.directory_root;
    const std::array target_catalog{paged::CatalogNameEntry{"tracked", kTable, {13, 2}}};
    require(revised.catalog == catalog_destinations.back() && revised.images.size() == 2 &&
                revised.displaced == std::vector<paged::PageRef>{{7, 1}, {8, 1}} &&
                revised.images[0] == take(paged::encode_table_descriptor({13, 2}, kDatabase, table)) &&
                revised.images[1] ==
                    take(paged::encode_catalog_name_leaf({14, 2}, kDatabase, target_catalog)),
            "composed catalog revision matches independent canonical descriptor and name bytes");
    for (auto& image : revised.images) {
        plan.images.push_back(std::move(image));
    }
    plan.images.push_back(take(paged::encode_root_set(kTarget, {2, 15, revised.catalog, {}, {}})));
    success(file->commit(kTarget, plan.images));
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == kTarget, "durable reopen resolves the new root");
    const auto roots = take(file->root_set());
    const auto positioned = take(paged::lookup_catalog_table(kTarget, roots.catalog, "tracked", reader));
    require(positioned == table, "the new catalog binds the planned directory");
    constexpr std::array<paged::PageRef, 3> further{{{16, 3}, {17, 3}, {18, 3}}};
    rejects(paged::plan_row_update(kTarget, table.row_directory, kTable, kSchema, 10, 1, replacement, further,
                                   reader),
            ErrorCode::conflict);

    paged::PageImage observed;
    const auto read_row = [&](paged::PageRef directory, std::uint64_t row) {
        const auto location = take(paged::lookup_row_directory(directory, kDatabase, kTable, row, reader));
        require(location.has_value(), "witness row exists");
        const auto record =
            take(paged::resolve_row_record(*location, kDatabase, kTable, kSchema, observed, reader));
        const auto page = std::get<paged::RowRecordLocation>(location->location).page;
        return take(paged::decode_row_values(record.bytes, columns, page, kTable, row, 1024, {})).values;
    };
    require(std::ranges::equal(read_row(table.row_directory, 10), after_values) &&
                std::ranges::equal(read_row({5, 1}, 10), before_values) &&
                std::ranges::equal(read_row(table.row_directory, 20), before_values) &&
                std::ranges::equal(read_row(table.row_directory, 100), after_values),
            "old and new roots preserve exact typed values and their respective shared rows");
    for (std::size_t ordinal = 0; ordinal < initial.size(); ++ordinal) {
        const auto header = take(paged::decode_page(initial[ordinal]));
        success(file->read_page(header.ref, header.kind, observed));
        require(observed == initial[ordinal], "publishing the plan did not overwrite a base page");
    }
}

/// Composes a fresh record, checked directory and index changes, and a single catalog publication.
void publishes_primary_insert() {
    const Scratch scratch;
    const auto path = scratch.directory / "insert.gsdb";
    auto file = take(paged::File::create(path, kDatabase));
    const std::array columns{Column{"id", SqlType::bigint, true, false}, Column{"measure", SqlType::real}};
    const auto schema = take(paged::encode_schema_definition("tracked", columns, 1024));
    const paged::Anchor empty{1, 4, kDatabase, {4, 1}};
    const paged::TableDescriptor empty_table{kTable, kSchema, 1, 0, StorageMode::hybrid, {1, 1}, {}, {}, {}};
    const std::array names{paged::CatalogNameEntry{"tracked", kTable, {2, 1}}};
    const std::array initial{
        take(paged::encode_schema_chunk({1, 1}, kDatabase, {kTable, kSchema}, schema.size(), 0, {}, schema)),
        take(paged::encode_table_descriptor({2, 1}, kDatabase, empty_table)),
        take(paged::encode_catalog_name_leaf({3, 1}, kDatabase, names)),
        take(paged::encode_root_set(empty, {1, 4, {3, 1}, {}, {}})),
    };
    success(file->commit(empty, initial));

    std::size_t reads = 0;
    const paged::RowUpdatePageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                                std::span<std::byte> bytes) {
        ++reads;
        return file->read_page(ref, kind, bytes);
    };
    const paged::PrimaryIndexBinding binding{kTable, kSchema, SqlType::bigint};
    auto insert = [&](const paged::Anchor& base, paged::PageRef catalog, paged::PageRef descriptor_ref,
                      const paged::TableDescriptor& table, std::int64_t key, double measure) {
        const auto generation = base.generation + 1;
        const auto row_id = table.row_id_high_water + 1;
        std::vector<paged::PageImage> images;
        auto reserve = [&](std::size_t count) {
            std::vector<paged::PageRef> refs;
            refs.reserve(count);
            for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
                refs.push_back({base.high_water + images.size() + ordinal + 1, generation});
            }
            return refs;
        };
        auto append = [&](std::vector<paged::PageImage>& tail) {
            for (auto& image : tail) {
                images.push_back(std::move(image));
            }
        };
        const auto row_page = reserve(1).front();
        const std::array values{Value{key}, Value{measure}};
        const auto encoded =
            take(paged::encode_row_values(values, columns, row_page, {}, std::nullopt, 1024));
        const paged::RowRecordImage record{row_id, generation, encoded.record};
        images.push_back(
            take(paged::encode_row_page(row_page, kDatabase, kTable, kSchema, std::span(&record, 1))));
        const paged::RowDirectoryEntry entry{row_id, generation, paged::RowRecordLocation{row_page, 1}};
        auto directory = take(paged::plan_row_directory_append(
            base, table.row_directory, kTable, entry, reserve(paged::kMaxRowDirectoryAppendImages), read));
        append(directory.images);
        auto primary =
            take(paged::plan_bigint_primary_insert(base, table.primary_index, binding, key, row_id,
                                                   reserve(paged::kMaxPrimaryIndexInsertImages), read));
        append(primary.images);

        const paged::CatalogNameBinding previous{kTable, descriptor_ref};
        const auto destinations = reserve(2);
        const paged::CatalogPrimaryInsert prepared{row_id, directory.directory_root, primary.index_root};
        const auto before_rejection = reads;
        rejects(paged::plan_catalog_primary_insert(base, catalog, "tracked", previous,
                                                   {row_id, prepared.row_directory, prepared.row_directory},
                                                   destinations, read),
                ErrorCode::invalid_argument);
        rejects(paged::plan_catalog_primary_insert(base, catalog, "tracked", previous,
                                                   {row_id, prepared.row_directory, destinations.front()},
                                                   destinations, read),
                ErrorCode::invalid_argument);
        rejects(paged::plan_catalog_primary_insert(base, catalog, "tracked", previous,
                                                   {0, prepared.row_directory, prepared.primary_index},
                                                   destinations, read),
                ErrorCode::invalid_argument);
        require(reads == before_rejection, "aliasing successor roots are rejected before catalog reads");
        rejects(paged::plan_catalog_primary_insert(base, catalog, "tracked", {kTable + 1, descriptor_ref},
                                                   prepared, destinations, read),
                ErrorCode::conflict);
        rejects(paged::plan_catalog_primary_insert(
                    base, catalog, "tracked", previous,
                    {row_id + 1, prepared.row_directory, prepared.primary_index}, destinations, read),
                ErrorCode::conflict);
        if (table.row_id_high_water != 0) {
            rejects(paged::plan_catalog_primary_insert(
                        base, catalog, "tracked", previous,
                        {table.row_id_high_water, prepared.row_directory, prepared.primary_index},
                        destinations, read),
                    ErrorCode::conflict);
        } else {
            auto exhausted = table;
            exhausted.row_id_high_water = std::numeric_limits<std::uint64_t>::max();
            const auto sealed = take(paged::encode_table_descriptor(descriptor_ref, kDatabase, exhausted));
            auto read_exhausted = [&](paged::PageRef ref, paged::PageKind kind,
                                      std::span<std::byte> out) -> Result<void> {
                if (ref == descriptor_ref && kind == paged::PageKind::catalog) {
                    std::ranges::copy(sealed, out.begin());
                    return {};
                }
                return read(ref, kind, out);
            };
            rejects(paged::plan_catalog_primary_insert(base, catalog, "tracked", previous, prepared,
                                                       destinations, read_exhausted),
                    ErrorCode::limit);
        }
        auto revised = take(paged::plan_catalog_primary_insert(base, catalog, "tracked", previous, prepared,
                                                               destinations, read));
        append(revised.images);
        const auto root = reserve(1).front();
        const paged::Anchor target{generation, root.id, kDatabase, root};
        images.push_back(
            take(paged::encode_root_set(target, {generation, root.id, revised.catalog, {}, {}})));
        require(take(file->anchor()) == base, "prepared names, directory and keys are private before commit");
        success(file->commit(target, images));
        return destinations.front();
    };

    const auto first_descriptor = insert(empty, {3, 1}, {2, 1}, empty_table, 27, -6.5);
    const auto first = take(file->anchor());
    const auto first_root = take(file->root_set()).catalog;
    const auto first_table = take(paged::lookup_catalog_table(first, first_root, "tracked", read));
    require(first_table && first_table->row_id_high_water == 1, "first insert advances the durable RowId");
    insert(first, first_root, first_descriptor, *first_table, -12, 35.25);
    file.reset();
    file = take(paged::File::open(path));
    const auto latest = take(file->anchor());
    const auto latest_root = take(file->root_set()).catalog;
    const auto latest_table = take(paged::lookup_catalog_table(latest, latest_root, "tracked", read));
    require(latest_table && latest_table->row_id_high_water == 2 &&
                latest_table->schema == empty_table.schema &&
                latest_table->requested_layout == StorageMode::hybrid,
            "reopened descriptor binds both prepared roots, original schema and new high water");
    require(!take(paged::lookup_primary_index(first_table->primary_index, kDatabase, binding,
                                              Value{std::int64_t{-12}}, read)),
            "old snapshot does not contain the new signed key");
    require(take(paged::lookup_catalog_table(first, first_root, "tracked", read)) == first_table &&
                take(paged::lookup_catalog_table(empty, {3, 1}, "tracked", read)) == empty_table,
            "previous named descriptors survive both commits and reopen");

    paged::PageImage scratch_page;
    auto read_value = [&](std::int64_t key, std::uint64_t expected_id) {
        const auto row_id = take(
            paged::lookup_primary_index(latest_table->primary_index, kDatabase, binding, Value{key}, read));
        require(row_id == expected_id, "primary order is independent of monotone RowIds");
        const auto location =
            take(paged::lookup_row_directory(latest_table->row_directory, kDatabase, kTable, *row_id, read));
        require(location.has_value(), "indexed RowId resolves in the same successor directory");
        const auto row =
            take(paged::resolve_row_record(*location, kDatabase, kTable, kSchema, scratch_page, read));
        const auto page = std::get<paged::RowRecordLocation>(location->location).page;
        const auto values =
            take(paged::decode_row_values(row.bytes, columns, page, kTable, *row_id, 1024, {}));
        require(values.values[0] == Value{key}, "index and record carry the exact same key");
        return std::get<double>(values.values[1]);
    };
    require(read_value(27, 1) == -6.5 && read_value(-12, 2) == 35.25,
            "both committed rows preserve their exact typed values");
}

/// Rejects off-route aliases without consulting unrelated pages.
void rejects_update_path_aliases() {
    constexpr paged::PageRef row{1, 1};
    constexpr paged::PageRef leaf{2, 1};
    constexpr paged::PageRef parent{4, 1};
    constexpr paged::PageRef directory{5, 1};
    constexpr std::array<paged::PageRef, 4> destinations{{{10, 2}, {11, 2}, {12, 2}, {13, 2}}};
    const std::array columns{Column{"key", SqlType::bigint}};
    const std::array values{Value{std::int64_t{42}}};
    const auto old_record = take(paged::encode_row_values(values, columns, row, {}, std::nullopt, 128));
    const auto replacement =
        take(paged::encode_row_values(values, columns, destinations.front(), {}, std::nullopt, 128));
    const std::array row_records{paged::RowRecordImage{10, 1, old_record.record}};
    const std::array parent_edges{paged::RowDirectoryChild{10, leaf}, paged::RowDirectoryChild{30, {3, 1}}};

    struct ReadImage {
        paged::PageRef ref;
        paged::PageKind kind;
        paged::PageImage image;
    };

    for (const bool branch_alias : {false, true}) {
        const auto untouched = branch_alias ? paged::PageRef{6, 1} : directory;
        const std::array leaf_entries{
            paged::RowDirectoryEntry{10, 1, paged::RowRecordLocation{row, 1}},
            paged::RowDirectoryEntry{20, 1, paged::RowRecordLocation{untouched, 1}}};
        const auto sibling = branch_alias ? leaf : paged::PageRef{7, 1};
        const std::array root_edges{paged::RowDirectoryChild{10, parent},
                                    paged::RowDirectoryChild{100, sibling}};
        const std::array source{
            ReadImage{row, paged::PageKind::row,
                      take(paged::encode_row_page(row, kDatabase, kTable, kSchema, row_records))},
            ReadImage{leaf, paged::PageKind::row_directory,
                      take(paged::encode_row_directory_leaf(leaf, kDatabase, kTable, leaf_entries))},
            ReadImage{parent, paged::PageKind::row_directory,
                      take(paged::encode_row_directory_branch(parent, kDatabase, kTable, 1, parent_edges))},
            ReadImage{directory, paged::PageKind::row_directory,
                      take(paged::encode_row_directory_branch(directory, kDatabase, kTable, 2, root_edges))},
        };
        std::size_t reads{};
        const paged::RowUpdatePageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                                    std::span<std::byte> output) -> Result<void> {
            ++reads;
            const auto item = std::ranges::find(source, ref, &ReadImage::ref);
            require(item != source.end() && item->kind == kind, "row update reads only its routed pages");
            std::ranges::copy(item->image, output.begin());
            return {};
        };
        const auto result = paged::plan_row_update(kBase, directory, kTable, kSchema, 10, 1,
                                                   replacement.record, destinations, read);
        const std::string_view expected = branch_alias
                                              ? "paged copied directory child aliases the update path"
                                              : "paged copied row aliases the update path";
        require(!result && result.error().code == ErrorCode::corruption &&
                    result.error().message == expected && reads == source.size(),
                "row update rejects a copied link that aliases the path without another read");
        reads = 0;
        const auto under_exhaustion = [&] {
            // Admit the private image and reference vectors, then exhaust diagnosis storage.
            const glifistore::test::AllocationFailure exhausted{2};
            return paged::plan_row_update(kBase, directory, kTable, kSchema, 10, 1, replacement.record,
                                          destinations, read);
        }();
        require(!under_exhaustion && under_exhaustion.error().code == ErrorCode::corruption &&
                    under_exhaustion.error().message.empty() && reads == source.size(),
                "row update keeps corruption when the alias diagnostic cannot allocate");
    }
}

/// Check a composed column witness before replacing the stable row with an ordinary record.
void replaces_segment_location() {
    constexpr paged::Anchor base{3, 9, kDatabase, {9, 3}};
    constexpr paged::PageRef directory{8, 3};
    constexpr paged::SegmentRowLocation expected{71, 20};
    constexpr std::array entries{paged::RowDirectoryEntry{10, 2, expected},
                                 paged::RowDirectoryEntry{11, 1, paged::SegmentRowLocation{71, 21}}};
    const auto source = take(paged::encode_row_directory_leaf(directory, kDatabase, kTable, entries));
    constexpr std::array<paged::PageRef, 2> destinations{{{10, 4}, {11, 4}}};
    constexpr std::array bytes{std::byte{0x41}, std::byte{0x26}};
    std::size_t reads{};
    const paged::RowUpdatePageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> output) -> Result<void> {
        require(ref == directory && kind == paged::PageKind::row_directory,
                "segment replacement consults only the authoritative directory page");
        ++reads;
        std::ranges::copy(source, output.begin());
        return {};
    };
    const auto update = [&](std::uint64_t version, std::optional<paged::SegmentRowLocation> witness) {
        return paged::plan_row_update(base, directory, kTable, kSchema, 10, version, bytes, destinations,
                                      reader, witness);
    };
    const auto plan = take(update(2, expected));
    const auto& row_page = plan.images[0];
    const auto row =
        take(paged::RowPageView::open(row_page, destinations.front(), kDatabase, kTable, kSchema));
    const auto record = row.record(1);
    const auto leaf =
        take(paged::RowDirectoryView::open(plan.images[1], destinations.back(), kDatabase, kTable));
    require(reads == 1 && plan.previous == entries.front() && plan.directory_root == destinations.back() &&
                plan.replacement ==
                    paged::RowDirectoryEntry{10, 4, paged::RowRecordLocation{destinations.front(), 1}} &&
                leaf.find(10) == plan.replacement && leaf.find(11) == entries.back() && record &&
                record->row_id == 10 && record->version == 4 && std::ranges::equal(record->bytes, bytes),
            "segment witness preserves stable identity and exact new payload and sibling location");

    rejects(update(2, paged::SegmentRowLocation{72, 20}), ErrorCode::conflict);
    rejects(update(2, paged::SegmentRowLocation{71, 21}), ErrorCode::conflict);
    rejects(update(1, expected), ErrorCode::conflict);
    rejects(update(2, std::nullopt), ErrorCode::unsupported);
    rejects(update(2, paged::SegmentRowLocation{0, 20}), ErrorCode::invalid_argument);
    require(reads == 5, "old location and version rejections preserve exact checked read count");
}

} // namespace

/// Runs atomic composition and reopen of copied row and catalog paths.
int main() {
    try {
        rejects_update_path_aliases();
        publishes_two_level_update();
        publishes_primary_insert();
        replaces_segment_location();
        std::cout << "paged row update tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << "paged row update tests failed: " << error.what() << '\n';
        return 1;
    }
}
