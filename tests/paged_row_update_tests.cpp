// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/row_update.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/schema.hpp"
#include "storage/paged/table_descriptor.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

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

} // namespace

/// Runs atomic composition and reopen of copied row and catalog paths.
int main() {
    try {
        publishes_two_level_update();
        std::cout << "paged row update tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << "paged row update tests failed: " << error.what() << '\n';
        return 1;
    }
}
