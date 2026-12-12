// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "platform/private_scratch.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/row_update.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/schema.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace paged = glifistore::storage::paged;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::StorageMode;

constexpr paged::Identity kDatabase{67, 83};
constexpr paged::Anchor kAnchor{12, 100, kDatabase, {100, 12}};
constexpr paged::PageRef kLeaf{10, 11};
constexpr std::string_view kBinaryName{"alpha\0\x80", 7};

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
template <typename T> void rejects(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Assembles the canonical leaf bytes independently of the encoder.
std::array<std::byte, 43> leaf_body() {
    std::array<std::byte, 43> body{};
    const std::string_view magic = "GVC3";
    std::ranges::copy(std::as_bytes(std::span(magic)), body.begin());
    body[4] = std::byte{1};
    body[6] = std::byte{1};
    body[8] = std::byte{36};
    body[10] = std::byte{7};
    body[12] = std::byte{0x08};
    body[13] = std::byte{0x07};
    body[19] = std::byte{0x01};
    body[20] = std::byte{0x1a};
    body[28] = std::byte{0x0b};
    std::ranges::copy(std::as_bytes(std::span(kBinaryName)), body.begin() + 36);
    return body;
}

/// Checks branch fences must fit their combined exact slot and byte extents.
void exact_cells_and_extent() {
    constexpr std::array entries{paged::CatalogNameEntry{kBinaryName, 0x0100000000000708ULL, {26, 11}}};
    const auto body = leaf_body();
    const auto leaf = take(paged::encode_catalog_name_leaf(kLeaf, kDatabase, entries));
    require(leaf == take(paged::encode_page(paged::PageKind::catalog, kLeaf, kDatabase, body)),
            "leaf layout matches independent little-endian bytes");
    const auto view = take(paged::CatalogNameView::open(leaf, kLeaf, kAnchor));
    const auto binding = view.find(kBinaryName);
    require(view.height() == 0 && binding && binding->table_id == entries.front().table_id &&
                binding->descriptor == entries.front().descriptor && !view.find("alpha") &&
                !view.route(kBinaryName),
            "leaf witnesses retain embedded zeros and high bytes by explicit length");

    constexpr paged::PageRef branch_ref{20, 12};
    constexpr std::array children{paged::CatalogNameChild{"A", kLeaf},
                                  paged::CatalogNameChild{"a", {11, 12}}};
    const auto branch = take(paged::encode_catalog_name_branch(branch_ref, kDatabase, 1, children));
    std::array<std::byte, 50> branch_body{};
    std::ranges::copy(std::span(body).first<4>(), branch_body.begin());
    branch_body[4] = std::byte{1};
    branch_body[5] = std::byte{1};
    branch_body[6] = std::byte{2};
    branch_body[8] = std::byte{48};
    branch_body[10] = std::byte{1};
    branch_body[12] = std::byte{10};
    branch_body[20] = std::byte{11};
    branch_body[28] = std::byte{49};
    branch_body[30] = std::byte{1};
    branch_body[32] = std::byte{11};
    branch_body[40] = std::byte{12};
    branch_body[48] = std::byte{'A'};
    branch_body[49] = std::byte{'a'};
    require(branch == take(paged::encode_page(paged::PageKind::catalog, branch_ref, kDatabase, branch_body)),
            "branch layout matches independent little-endian bytes");
    const auto branch_view = take(paged::CatalogNameView::open(branch, branch_ref, kAnchor));
    const auto before_a = branch_view.route("Z");
    const auto at_a = branch_view.route("a");
    require(branch_view.height() == 1 && branch_view.minimum() == "A" && branch_view.maximum_fence() == "a" &&
                !branch_view.route("0") && !branch_view.find("a") && before_a &&
                before_a->child.page == kLeaf && before_a->upper == "a" && at_a &&
                at_a->child.page == children.back().page && at_a->upper.empty(),
            "branch chooses the greatest lower fence without folding case");

    constexpr std::array unsigned_keys{paged::CatalogNameEntry{"z", 1, {26, 11}},
                                       paged::CatalogNameEntry{"\x80", 2, {27, 11}}};
    const auto unsigned_page = take(paged::encode_catalog_name_leaf(kLeaf, kDatabase, unsigned_keys));
    const auto unsigned_view = take(paged::CatalogNameView::open(unsigned_page, kLeaf, kAnchor));
    const auto high_byte_binding = unsigned_view.find("\x80");
    require(unsigned_view.minimum() == "z" && unsigned_view.maximum_fence() == "\x80" && high_byte_binding &&
                high_byte_binding->table_id == 2,
            "byte ordering compares high bytes as unsigned values");

    auto alias = children;
    alias.back().page = {kLeaf.id, kLeaf.birth - 1};
    rejects(paged::encode_catalog_name_branch(branch_ref, kDatabase, 1, alias), ErrorCode::invalid_argument,
            "a physical child ID cannot occur in two branch slots under different births");
    alias = children;
    alias.back().minimum = "A";
    rejects(paged::encode_catalog_name_branch(branch_ref, kDatabase, 1, alias), ErrorCode::invalid_argument,
            "a branch rejects duplicate lower fences");
    const std::array duplicate_id{entries.front(),
                                  paged::CatalogNameEntry{"b", entries.front().table_id, {27, 11}}};
    rejects(paged::encode_catalog_name_leaf(kLeaf, kDatabase, duplicate_id), ErrorCode::invalid_argument,
            "a leaf rejects duplicate stable table IDs");
    const std::array wrong_birth{paged::CatalogNameEntry{"a", 1, {26, 12}}};
    rejects(paged::encode_catalog_name_leaf(kLeaf, kDatabase, wrong_birth), ErrorCode::invalid_argument,
            "a descriptor cannot be younger than its leaf");

    const std::string largest(paged::kMaxInlineCatalogNameBytes, 'a');
    const std::array full{paged::CatalogNameEntry{largest, 1, {26, 11}}};
    const auto full_page = take(paged::encode_catalog_name_leaf(kLeaf, kDatabase, full));
    const auto full_view = take(paged::CatalogNameView::open(full_page, kLeaf, kAnchor));
    require(full_view.find(largest).has_value(), "maximum inline cell fits exactly");
    const auto too_long = largest + 'z';
    const std::array overlong{paged::CatalogNameEntry{too_long, 1, {26, 11}}};
    rejects(paged::encode_catalog_name_leaf(kLeaf, kDatabase, overlong), ErrorCode::limit,
            "one byte over the leaf extent returns a bounded format limit");
    const std::array oversized_branch{
        paged::CatalogNameChild{std::string_view(largest).substr(0, 16272), kLeaf},
        paged::CatalogNameChild{"b", children.back().page}};
    rejects(paged::encode_catalog_name_branch(branch_ref, kDatabase, 1, oversized_branch), ErrorCode::limit,
            "branch fences must fit their combined exact slot and byte extents");
}

/// Checks that a decoded node rejects hidden aliases even across distinct incarnations.
void corrupted_cells() {
    const auto leaf = take(paged::encode_page(paged::PageKind::catalog, kLeaf, kDatabase, leaf_body()));
    rejects(paged::CatalogNameView::open(leaf, {kLeaf.id, kLeaf.birth - 1}, kAnchor), ErrorCode::corruption,
            "an older incarnation cannot satisfy the expected reference");
    auto foreign = kAnchor;
    ++foreign.identity.high;
    rejects(paged::CatalogNameView::open(leaf, kLeaf, foreign), ErrorCode::corruption,
            "physical pages are database-scoped");

    constexpr std::array changes{
        std::pair{std::size_t{4}, std::byte{2}},    std::pair{std::size_t{5}, std::byte{33}},
        std::pair{std::size_t{6}, std::byte{0xff}}, std::pair{std::size_t{8}, std::byte{37}},
        std::pair{std::size_t{10}, std::byte{0}},   std::pair{std::size_t{10}, std::byte{6}},
        std::pair{std::size_t{20}, std::byte{100}}, std::pair{std::size_t{20}, std::byte{101}},
        std::pair{std::size_t{28}, std::byte{12}}};
    for (const auto& [offset, byte] : changes) {
        auto body = leaf_body();
        body[offset] = byte;
        const auto altered = take(paged::encode_page(paged::PageKind::catalog, kLeaf, kDatabase, body));
        rejects(paged::CatalogNameView::open(altered, kLeaf, kAnchor), ErrorCode::corruption,
                "the body rejects checksummed noncanonical extents, versions, or references");
    }

    constexpr paged::PageRef branch_ref{20, 12};
    constexpr std::array children{paged::CatalogNameChild{"A", kLeaf},
                                  paged::CatalogNameChild{"a", {11, 12}}};
    const auto branch = take(paged::encode_catalog_name_branch(branch_ref, kDatabase, 1, children));
    std::array<std::byte, 50> alias_body{};
    std::ranges::copy(std::span(branch).subspan(paged::kPageHeaderBytes, alias_body.size()),
                      alias_body.begin());
    alias_body[32] = static_cast<std::byte>(kLeaf.id);
    const auto alias = take(paged::encode_page(paged::PageKind::catalog, branch_ref, kDatabase, alias_body));
    rejects(paged::CatalogNameView::open(alias, branch_ref, kAnchor), ErrorCode::corruption,
            "a decoded node rejects hidden aliases even across distinct incarnations");
}

/// Checks height-two revision copies the canonical path and exact sibling fences.
void inherited_edges_and_descriptor() {
    constexpr paged::PageRef root{1, 12};
    constexpr paged::PageRef lower_branch{2, 12};
    constexpr paged::PageRef right_leaf{3, 12};
    constexpr paged::PageRef descriptor_ref{4, 12};
    constexpr std::array children{paged::CatalogNameChild{"A", lower_branch},
                                  paged::CatalogNameChild{"Z", {21, 12}}};
    constexpr std::array grandchildren{paged::CatalogNameChild{"A", {22, 12}},
                                       paged::CatalogNameChild{"M", right_leaf}};
    constexpr std::array leaf_entries{paged::CatalogNameEntry{"M", 5, descriptor_ref},
                                      paged::CatalogNameEntry{"N", 6, {6, 12}}};
    constexpr paged::TableDescriptor descriptor{5, 1, 12, 1, StorageMode::row, {23, 12}, {7, 12}, {}, {}};

    std::array pages{take(paged::encode_catalog_name_branch(root, kDatabase, 2, children)),
                     take(paged::encode_catalog_name_branch(lower_branch, kDatabase, 1, grandchildren)),
                     take(paged::encode_catalog_name_leaf(right_leaf, kDatabase, leaf_entries)),
                     take(paged::encode_table_descriptor(descriptor_ref, kDatabase, descriptor))};
    const auto read = [&](paged::PageRef ref, paged::PageKind kind,
                          std::span<std::byte> output) -> Result<void> {
        require(kind == paged::PageKind::catalog && ref.id > 0 && ref.id <= pages.size(),
                "read routed page only");
        std::ranges::copy(pages[ref.id - 1], output.begin());
        return {};
    };

    require(take(paged::lookup_catalog_table(kAnchor, root, "M", read)) == descriptor,
            "a height-two path resolves its typed descriptor");
    constexpr paged::PageRef next_directory{101, 13};
    constexpr std::array<paged::PageRef, 4> destinations{{{102, 13}, {103, 13}, {104, 13}, {105, 13}}};
    constexpr paged::CatalogNameBinding expected{5, descriptor_ref};
    const auto revised = take(
        paged::plan_catalog_row_revision(kAnchor, root, "M", expected, next_directory, destinations, read));
    auto next = descriptor;
    next.revision = 13;
    next.row_directory = next_directory;
    auto next_children = children;
    auto next_grandchildren = grandchildren;
    auto next_entries = leaf_entries;
    next_children[0].page = destinations[2];
    next_grandchildren[1].page = destinations[3];
    next_entries[0].descriptor = destinations[0];
    require(revised.catalog == destinations[1] &&
                revised.displaced ==
                    std::vector<paged::PageRef>{descriptor_ref, root, lower_branch, right_leaf} &&
                revised.images ==
                    std::vector{
                        take(paged::encode_table_descriptor(destinations[0], kDatabase, next)),
                        take(paged::encode_catalog_name_branch(destinations[1], kDatabase, 2, next_children)),
                        take(paged::encode_catalog_name_branch(destinations[2], kDatabase, 1,
                                                               next_grandchildren)),
                        take(paged::encode_catalog_name_leaf(destinations[3], kDatabase, next_entries))},
            "height-two revision copies the canonical path and exact sibling fences");
    rejects(paged::plan_catalog_row_revision(kAnchor, root, "M", {5, {25, 12}}, next_directory, destinations,
                                             read),
            ErrorCode::conflict, "stale descriptor binding cannot be replaced");
    rejects(paged::plan_catalog_row_revision(kAnchor, root, "M", expected, next_directory,
                                             std::span(destinations).first<3>(), read),
            ErrorCode::limit, "catalog path length is admitted against the checked height");
    rejects(paged::plan_catalog_row_revision(kAnchor, root, "M", expected, destinations.back(), destinations,
                                             read),
            ErrorCode::invalid_argument, "catalog and row images cannot share a destination");

    const auto good_leaf = pages[2];
    constexpr std::array crosses_upper{leaf_entries.front(), paged::CatalogNameEntry{"Z", 6, {6, 12}}};
    pages[2] = take(paged::encode_catalog_name_leaf(right_leaf, kDatabase, crosses_upper));
    rejects(paged::lookup_catalog_table(kAnchor, root, "M", read), ErrorCode::corruption,
            "the final child inherits its ancestor's exclusive upper fence");
    rejects(
        paged::plan_catalog_row_revision(kAnchor, root, "M", expected, next_directory, destinations, read),
        ErrorCode::corruption, "catalog revision checks the same inherited fence");
    constexpr std::array wrong_lower{paged::CatalogNameEntry{"N", 5, descriptor_ref}};
    pages[2] = take(paged::encode_catalog_name_leaf(right_leaf, kDatabase, wrong_lower));
    rejects(paged::lookup_catalog_table(kAnchor, root, "M", read), ErrorCode::corruption,
            "child minimum must equal the selected parent fence");
    constexpr std::array wrong_child_height{paged::CatalogNameChild{"M", {24, 12}},
                                            paged::CatalogNameChild{"Y", {25, 12}}};
    pages[2] = take(paged::encode_catalog_name_branch(right_leaf, kDatabase, 1, wrong_child_height));
    rejects(paged::lookup_catalog_table(kAnchor, root, "M", read), ErrorCode::corruption,
            "a consumed edge must decrease height by exactly one");
    pages[2] = good_leaf;

    auto conflicting = descriptor;
    conflicting.table_id = 6;
    pages[3] = take(paged::encode_table_descriptor(descriptor_ref, kDatabase, conflicting));
    rejects(paged::lookup_catalog_table(kAnchor, root, "M", read), ErrorCode::corruption,
            "a checksummed descriptor for the wrong table cannot satisfy a name binding");
    conflicting = descriptor;
    conflicting.schema.id = kAnchor.high_water + 1;
    pages[3] = take(paged::encode_table_descriptor(descriptor_ref, kDatabase, conflicting));
    rejects(paged::lookup_catalog_table(kAnchor, root, "M", read), ErrorCode::corruption,
            "descriptor direct references must stay inside the admitted anchor");
    pages[3] = take(paged::encode_page(paged::PageKind::row, descriptor_ref, kDatabase, {}));
    rejects(paged::lookup_catalog_table(kAnchor, root, "M", read), ErrorCode::corruption,
            "a read returning a different role cannot satisfy the binding");

    const auto failed_read = [](paged::PageRef, paged::PageKind, std::span<std::byte>) -> Result<void> {
        return std::unexpected(Error{ErrorCode::io, "injected catalog read failure"});
    };
    const auto failed = paged::lookup_catalog_table(kAnchor, root, "M", failed_read);
    require(!failed && failed.error().code == ErrorCode::io &&
                failed.error().message == "injected catalog read failure",
            "lookup preserves reader errors");
    const auto revision_failed = paged::plan_catalog_row_revision(kAnchor, root, "M", expected,
                                                                  next_directory, destinations, failed_read);
    require(!revision_failed && revision_failed.error().code == failed.error().code &&
                revision_failed.error().message == failed.error().message,
            "revision propagates the same checked reader failure");
    rejects(paged::lookup_catalog_table(kAnchor, root, "", failed_read), ErrorCode::invalid_argument,
            "empty canonical names reject before I/O");
    rejects(paged::lookup_catalog_table(kAnchor, {1, 13}, "M", failed_read), ErrorCode::invalid_argument,
            "a future root cannot be read from an older owner");
}

struct Scratch {
    std::filesystem::path directory;

    /// Reserves a private directory for this fixture.
    Scratch() {
        const char* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const auto parent =
            configured ? std::filesystem::path{configured} : std::filesystem::temp_directory_path();
        std::filesystem::create_directories(parent);
        directory = take(glifistore::platform::create_private_scratch(parent));
    }

    /// Removes the private fixture directory after its handles are released.
    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }
};

/// Checks staged reader reaches only catalog path pages and descriptor in its own generation.
void staged_and_reopened_owner() {
    constexpr paged::Anchor target{1, 8, kDatabase, {8, 1}};
    constexpr paged::PageRef name_root{7, 1};
    constexpr paged::TableDescriptor upper{100, 1, 1, 0, StorageMode::row, {1, 1}, {}, {}, {}};
    constexpr paged::TableDescriptor lower{101, 1, 1, 0, StorageMode::hybrid, {2, 1}, {}, {}, {}};
    constexpr std::array left_leaf{paged::CatalogNameEntry{"Alpha", upper.table_id, {3, 1}}};
    constexpr std::array right_leaf{paged::CatalogNameEntry{kBinaryName, lower.table_id, {4, 1}}};
    constexpr std::array children{paged::CatalogNameChild{"Alpha", {5, 1}},
                                  paged::CatalogNameChild{kBinaryName, {6, 1}}};
    paged::RootSet roots{};
    roots.generation = target.generation;
    roots.high_water = target.high_water;
    roots.catalog = name_root;
    const std::array staged{
        take(paged::encode_page(paged::PageKind::catalog, upper.schema, kDatabase, {})),
        take(paged::encode_page(paged::PageKind::catalog, lower.schema, kDatabase, {})),
        take(paged::encode_table_descriptor(left_leaf.front().descriptor, kDatabase, upper)),
        take(paged::encode_table_descriptor(right_leaf.front().descriptor, kDatabase, lower)),
        take(paged::encode_catalog_name_leaf(children.front().page, kDatabase, left_leaf)),
        take(paged::encode_catalog_name_leaf(children.back().page, kDatabase, right_leaf)),
        take(paged::encode_catalog_name_branch(name_root, kDatabase, 1, children)),
        take(paged::encode_root_set(target, roots))};
    std::size_t reads = 0;
    const auto inspect_stage = [&](paged::PageRef ref, paged::PageKind kind,
                                   std::span<std::byte> scratch) -> Result<void> {
        require(kind == paged::PageKind::catalog && ref.id >= 3 && ref.id <= 7 &&
                    ref.birth == target.generation,
                "staged reader reaches only catalog path pages and descriptor in its own generation");
        ++reads;
        std::ranges::copy(staged[ref.id - 1], scratch.begin());
        return {};
    };

    constexpr paged::Anchor empty{0, 0, kDatabase, {}};
    require(!take(paged::lookup_catalog_table(empty, {}, "Alpha", inspect_stage)) && reads == 0,
            "bootstrap empty lookup leaves the private stage untouched");
    require(take(paged::lookup_catalog_table(target, name_root, "Alpha", inspect_stage)) == upper &&
                reads == 3,
            "candidate anchor authorizes its same-generation branch, leaf, and descriptor");
    reads = 0;
    require(take(paged::lookup_catalog_table(target, name_root, kBinaryName, inspect_stage)) == lower &&
                reads == 3,
            "embedded zero and high byte route to their own staged name");
    reads = 0;
    require(!take(paged::lookup_catalog_table(target, name_root, "alpha", inspect_stage)) && reads == 2,
            "a prefix miss loads only branch and leaf");
    reads = 0;
    require(!take(paged::lookup_catalog_table(target, name_root, "0", inspect_stage)) && reads == 1,
            "a miss below the first fence loads only the branch");

    const Scratch scratch;
    const auto path = scratch.directory / "name-tree.gsdb";
    auto file = take(paged::File::create(path, kDatabase));
    require(take(file->anchor()) == empty, "staged lookup cannot publish a file generation");
    success(file->commit(target, staged));
    file.reset();
    file = take(paged::File::open(path));
    const auto admitted = take(file->anchor());
    const auto root_set = take(file->root_set());
    const auto read_file = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> output) {
        return file->read_page(ref, kind, output);
    };
    require(admitted == target && root_set.catalog == name_root &&
                take(paged::lookup_catalog_table(admitted, root_set.catalog, "Alpha", read_file)) == upper &&
                take(paged::lookup_catalog_table(admitted, root_set.catalog, kBinaryName, read_file)) ==
                    lower &&
                !take(paged::lookup_catalog_table(admitted, root_set.catalog, "alpha", read_file)),
            "reopened file resolves the same exact bindings as the staged candidate");
}

/// Checks staged lookup finds both typed names through ordered schema-backed fences.
void schema_backed_names() {
    std::string first(paged::kSchemaChunkBytes + 37, 'c');
    first[3] = '\0';
    first[10] = '\x80';
    std::string largest = first;
    largest.back() = 'd';
    largest.resize(paged::kMaxCatalogNameBytes, 'e');

    constexpr std::size_t kPageBudget = 80;
    constexpr std::size_t kDefinitionBudget = paged::kMaxCatalogNameBytes + 128;
    constexpr std::uint64_t kGeneration = 1;
    const std::array columns{glifistore::Column{"value", glifistore::SqlType::bigint}};
    std::vector<paged::PageImage> pages;
    pages.reserve(kPageBudget);
    const auto next = [&] { return paged::PageRef{pages.size() + 1, kGeneration}; };
    const auto append_schema = [&](std::string_view name, paged::SchemaOwner owner) {
        const auto definition = take(paged::encode_schema_definition(name, columns, kDefinitionBudget));
        const auto root = next();
        const auto input = std::span{definition};
        for (std::size_t offset = 0; offset < input.size();) {
            const auto part =
                input.subspan(offset, std::min(paged::kSchemaChunkBytes, input.size() - offset));
            const auto ref = next();
            const auto successor = offset + part.size() == input.size()
                                       ? paged::PageRef{}
                                       : paged::PageRef{ref.id + 1, kGeneration};
            pages.push_back(take(
                paged::encode_schema_chunk(ref, kDatabase, owner, input.size(), offset, successor, part)));
            offset += part.size();
        }
        return root;
    };

    const auto append_table = [&](std::string_view name, paged::SchemaOwner owner) {
        const auto schema = append_schema(name, owner);
        const auto row = next();
        const std::array values{glifistore::Value{std::int64_t{13}}};
        const auto encoded = take(paged::encode_row_values(values, columns, row, {}, std::nullopt, 1024));
        const std::array records{paged::RowRecordImage{1, kGeneration, encoded.record}};
        pages.push_back(
            take(paged::encode_row_page(row, kDatabase, owner.table_id, owner.schema_version, records)));
        const auto directory = next();
        const std::array entries{paged::RowDirectoryEntry{1, kGeneration, paged::RowRecordLocation{row, 1}}};
        pages.push_back(
            take(paged::encode_row_directory_leaf(directory, kDatabase, owner.table_id, entries)));
        const paged::TableDescriptor descriptor{owner.table_id,
                                                owner.schema_version,
                                                kGeneration,
                                                1,
                                                StorageMode::row,
                                                schema,
                                                directory,
                                                {},
                                                {}};
        const auto ref = next();
        pages.push_back(take(paged::encode_table_descriptor(ref, kDatabase, descriptor)));
        const auto witness = paged::CatalogNameOverflow{schema, owner.table_id, owner.schema_version};
        const auto leaf = next();
        const auto slot = paged::CatalogNameEntry{name, owner.table_id, ref, witness};
        require(paged::catalog_name_leaf_entry_bytes(slot) == 96,
                "schema-backed leaf has an exact constant extent");
        pages.push_back(take(paged::encode_catalog_name_leaf(leaf, kDatabase, std::array{slot})));
        return paged::CatalogNameChild{name, leaf, witness};
    };

    const auto left = append_table(first, {7, 2});
    const auto right = append_table(largest, {8, 3});
    const auto root = next();
    const std::array children{left, right};
    require(paged::catalog_name_branch_entry_bytes(right) == 88,
            "schema-backed branch fence has a constant extent");
    pages.push_back(take(paged::encode_catalog_name_branch(root, kDatabase, 1, children)));
    const auto root_set = next();
    const paged::Anchor anchor{kGeneration, root_set.id, kDatabase, root_set};
    pages.push_back(take(paged::encode_root_set(
        anchor, paged::RootSet{.generation = kGeneration, .high_water = root_set.id, .catalog = root})));
    require(pages.size() <= kPageBudget, "long name fixture keeps stage at a fixed page budget");

    std::size_t reads = 0;
    const auto staged = [&](paged::PageRef ref, paged::PageKind kind,
                            std::span<std::byte> output) -> Result<void> {
        require(kind == paged::PageKind::catalog && ref.id > 0 && ref.id < root_set.id &&
                    ref.birth == anchor.generation,
                "the candidate sees only checked same-generation catalog pages");
        ++reads;
        std::ranges::copy(pages[ref.id - 1], output.begin());
        return {};
    };

    const auto& branch = pages[root.id - 1];
    const auto node = take(paged::CatalogNameView::open(branch, root, anchor));
    require(node.has_overflow() && node.size() == 2 && node.child(1).has_value() && !node.child(2) &&
                branch[paged::kPageHeaderBytes + 4] == std::byte{2},
            "mixed-node version and ordered child iteration expose the witness");
    const auto left_key = *node.key_at(0);
    const auto right_key = node.child(1)->key;
    require(left_key.prefix == right_key.prefix && right_key.overflow == right.overflow &&
                right_key.byte_length == paged::kMaxCatalogNameBytes,
            "staged fences can share prefixes and preserve exact extents and schema owners");
    require(take(paged::compare_catalog_names(anchor, left_key, right_key, staged)) < 0 && reads == 4,
            "tied prefix comparison reads only through the first unequal schema chunk");

    reads = 0;
    rejects(paged::read_catalog_name(anchor, right_key, largest.size() - 1, staged), ErrorCode::limit,
            "materialization rejects its byte budget before reading or allocating a name");
    require(reads == 0, "an exhausted name budget performs no reads");
    require(take(paged::read_catalog_name(anchor, right_key, largest.size(), staged)) == largest &&
                reads == 65,
            "full 1 MiB name uses exactly the bounded name chunks and preserves all binary bytes");
    const auto exact_first = take(paged::lookup_catalog_table(anchor, root, first, staged));
    const auto exact_largest = take(paged::lookup_catalog_table(anchor, root, largest, staged));
    require(exact_first && exact_largest && exact_first->table_id == 7 && exact_largest->table_id == 8,
            "staged lookup finds both typed names through ordered schema-backed fences");
    require(!take(paged::lookup_catalog_table(anchor, root,
                                              std::string_view(largest).substr(0, first.size() - 1), staged)),
            "a prefix of both long names remains an exact lookup miss");

    auto wrong_prefix = right_key;
    const std::string misleading_prefix(paged::kCatalogNamePrefixBytes, 'z');
    wrong_prefix.prefix = misleading_prefix;
    rejects(paged::read_catalog_name(anchor, wrong_prefix, largest.size(), staged), ErrorCode::corruption,
            "stream check authenticates the exact stored name prefix against schema");
    auto wrong_extent = right_key;
    --wrong_extent.byte_length;
    rejects(paged::read_catalog_name(anchor, wrong_extent, largest.size(), staged), ErrorCode::corruption,
            "stream check authenticates the exact declared name extent");
    auto wrong_owner = right_key;
    ++wrong_owner.overflow->schema_version;
    rejects(paged::read_catalog_name(anchor, wrong_owner, largest.size(), staged), ErrorCode::corruption,
            "stream check rejects a different schema owner");

    const auto header = take(paged::decode_page(branch));
    std::array<std::byte, 184> swapped_body{};
    require(header.payload_size == swapped_body.size(), "two fixed fences fit their exact encoded extent");
    std::ranges::copy(std::span{branch}.subspan(paged::kPageHeaderBytes, swapped_body.size()),
                      swapped_body.begin());
    const auto names = std::span{swapped_body}.subspan(48);
    std::ranges::swap_ranges(names.first(68), names.last(68));
    const auto swapped = take(paged::encode_page(paged::PageKind::catalog, root, kDatabase, swapped_body));
    static_cast<void>(take(paged::CatalogNameView::open(swapped, root, anchor)));
    const auto corrupt_order = [&](paged::PageRef ref, paged::PageKind kind,
                                   std::span<std::byte> output) -> Result<void> {
        if (ref == root) {
            std::ranges::copy(swapped, output.begin());
            return {};
        }
        return staged(ref, kind, output);
    };
    rejects(paged::lookup_catalog_table(anchor, root, first, corrupt_order), ErrorCode::corruption,
            "point lookup verifies tied suffix order before binary routing");

    const auto descriptor_ref = paged::PageRef{right.page.id - 1, right.page.birth};
    auto wrong_descriptor = *exact_largest;
    ++wrong_descriptor.schema_version;
    const auto mismatched = take(paged::encode_table_descriptor(descriptor_ref, kDatabase, wrong_descriptor));
    const auto corrupt_descriptor = [&](paged::PageRef ref, paged::PageKind kind,
                                        std::span<std::byte> output) -> Result<void> {
        if (ref == descriptor_ref) {
            std::ranges::copy(mismatched, output.begin());
            return {};
        }
        return staged(ref, kind, output);
    };
    rejects(paged::lookup_catalog_table(anchor, root, largest, corrupt_descriptor), ErrorCode::corruption,
            "the exact key binds to the same schema identity as its admitted table descriptor");

    const auto too_long = largest + 'f';
    const paged::CatalogNameEntry oversize{too_long, 8, descriptor_ref, right.overflow};
    rejects(paged::encode_catalog_name_leaf(right.page, kDatabase, std::array{oversize}), ErrorCode::limit,
            "maximum legacy name extent is enforced even with an overflow witness");
    rejects(paged::lookup_catalog_table(anchor, root, too_long, staged), ErrorCode::limit,
            "a query beyond the supported name domain receives a typed bound");

    const Scratch scratch;
    const auto path = scratch.directory / "long-name-tree.gsdb";
    auto file = take(paged::File::create(path, kDatabase));
    success(file->commit(anchor, pages));
    file.reset();
    file = take(paged::File::open(path));
    const auto live_anchor = take(file->anchor());
    const auto live_roots = take(file->root_set());
    const auto reopened = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> output) {
        return file->read_page(ref, kind, output);
    };
    require(take(paged::lookup_catalog_table(live_anchor, live_roots.catalog, first, reopened)) ==
                    exact_first &&
                take(paged::lookup_catalog_table(live_anchor, live_roots.catalog, largest, reopened)) ==
                    exact_largest,
            "schema-backed exact names agree through the candidate and reopened file");

    const std::array<paged::PageRef, 2> row_destinations{{{root_set.id + 1, 2}, {root_set.id + 2, 2}}};
    const std::array<paged::PageRef, 3> name_destinations{
        {{root_set.id + 3, 2}, {root_set.id + 4, 2}, {root_set.id + 5, 2}}};
    const std::array replacement{glifistore::Value{std::int64_t{29}}};
    const auto encoded = take(
        paged::encode_row_values(replacement, columns, row_destinations.front(), {}, std::nullopt, 1024));
    auto row = take(paged::plan_row_update(live_anchor, exact_largest->row_directory, 8, 3, 1, 1,
                                           encoded.record, row_destinations, reopened));
    auto revised =
        take(paged::plan_catalog_row_revision(live_anchor, live_roots.catalog, largest, {8, descriptor_ref},
                                              row.directory_root, name_destinations, reopened));
    const paged::PageRef target_root{root_set.id + 6, 2};
    const paged::Anchor target{2, target_root.id, kDatabase, target_root};
    for (auto& image : revised.images) {
        row.images.push_back(std::move(image));
    }
    row.images.push_back(take(paged::encode_root_set(target, {2, target_root.id, revised.catalog})));
    success(file->commit(target, row.images));
    file.reset();
    file = take(paged::File::open(path));
    auto revised_table = *exact_largest;
    revised_table.revision = 2;
    revised_table.row_directory = row.directory_root;
    require(take(file->anchor()) == target &&
                take(paged::lookup_catalog_table(target, revised.catalog, first, reopened)) == exact_first &&
                take(paged::lookup_catalog_table(target, revised.catalog, largest, reopened)) ==
                    revised_table &&
                take(paged::lookup_catalog_table(live_anchor, root, largest, reopened)) == exact_largest,
            "the maximum-name path and old descriptor survive the atomic composed revision");
}

} // namespace

/// Runs exact name routing, path copying and durable reopen cases.
int main() {
    try {
        exact_cells_and_extent();
        corrupted_cells();
        inherited_edges_and_descriptor();
        staged_and_reopened_owner();
        schema_backed_names();
        std::cout << "paged catalog name tree checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
