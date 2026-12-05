// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "catalog/legacy_import_source.hpp"
#include "catalog/offline_catalog_import.hpp"
#include "catalog/paged_catalog.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "core/state.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "platform/private_scratch.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/import_publish.hpp"
#include "vfs/fault_hook.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace glifistore;
using detail::CatalogState;
using detail::LegacyImportSource;
using storage::SnapshotFile;
using vfs::detail::NativeFile;
namespace fault = vfs::detail::testing;
namespace paged = storage::paged;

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

/// Adds the WAL suffix to address the sidecar of this fixture.
std::filesystem::path wal_name(std::filesystem::path path) {
    path += ".wal";
    return path;
}

/// Creates the byte sequence used by the fixture comparisons.
std::vector<std::byte> bytes(const std::filesystem::path& path, std::size_t limit = 512 * 1024) {
    NativeFile file;
    require(take(file.open_existing(path)), "fixture exists");
    const auto extent = take(file.size());
    require(extent <= limit, "bounded fixture file");
    std::vector<std::byte> data(static_cast<std::size_t>(extent));
    success(file.read(0, data));
    return data;
}

struct Scratch {
    std::filesystem::path root;
    std::filesystem::path staging;

    /// Reserves a private directory for this fixture.
    Scratch() {
        const char* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const auto parent =
            configured ? std::filesystem::path{configured} : std::filesystem::temp_directory_path();
        std::filesystem::create_directories(parent);
        root = take(platform::create_private_scratch(parent));
        staging = take(platform::create_private_scratch(root));
    }

    /// Removes the private fixture directory after its handles are released.
    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
};

/// Builds the typed source catalog used by offline conversion witnesses.
CatalogState catalog(std::uint64_t generation, StorageMode mode, std::size_t rows, std::size_t text_bytes) {
    CatalogState state;
    state.generation = generation;
    auto& table = state.tables["legacy"];
    table.storage = mode;
    table.columns = {{"key", SqlType::bigint, true, false},
                     {"label", SqlType::text, false, false},
                     {"real", SqlType::real},
                     {"flag", SqlType::boolean, false, false}};
    for (std::size_t i = 0; i < rows; ++i) {
        const auto key = static_cast<std::int64_t>(i);
        table.delta.push_back(Row{{key, std::string(text_bytes, 't'), -0.0, i == 0}});
    }
    return state;
}

/// Checks that import preserves storage intent, schema, generation and ordered typed values.
void logical_equal(const CatalogState& expected, const CatalogState& observed) {
    require(take(detail::encode_catalog(expected)) == take(detail::encode_catalog(observed)),
            "import preserves storage intent, schema, generation and ordered typed values");
    require(!observed.paged_root && !observed.tables.at("legacy").fixed_point_layout,
            "import source has no legacy physical coordinates");
    require(std::bit_cast<std::uint64_t>(std::get<double>(observed.tables.at("legacy").delta[0][2])) ==
                std::bit_cast<std::uint64_t>(-0.0),
            "import preserves exact REAL bits");
}

/// Checks source bytes and absent sidecar are preserved.
void empty_and_missing_source(const Scratch& scratch) {
    const auto missing = scratch.root / "missing.gsdb";
    const auto rejected = LegacyImportSource::open(missing, scratch.staging, 512 * 1024);
    require(!rejected && rejected.error().code == ErrorCode::io && !std::filesystem::exists(missing) &&
                !std::filesystem::exists(wal_name(missing)),
            "missing source remains absent");

    const auto path = scratch.root / "empty.gsdb";
    take(SnapshotFile::open(path)).reset();
    require(std::filesystem::remove(wal_name(path)), "admit a source without a sidecar");
    const auto before = bytes(path);
    const auto too_small = LegacyImportSource::open(path, scratch.staging, before.size() - 1);
    require(!too_small && too_small.error().code == ErrorCode::limit &&
                std::filesystem::is_empty(scratch.staging),
            "invalid budget is rejected before capture");
    {
        const auto source = take(LegacyImportSource::open(path, scratch.staging, before.size()));
        require(source->catalog().generation == 0 && source->catalog().tables.empty(),
                "recover an empty generation-zero source at the admitted budget");
        const auto competing = SnapshotFile::open(path);
        require(!competing && competing.error().code == ErrorCode::busy,
                "admitted import retains exclusive source lock");
    }
    require(bytes(path) == before && !std::filesystem::exists(wal_name(path)) &&
                std::filesystem::is_empty(scratch.staging),
            "source bytes and absent sidecar are preserved");
    take(SnapshotFile::open(path)).reset();
}

/// Checks that both paged fixtures preserve complete source bytes.
void paged_variants(const Scratch& scratch) {
    for (const bool multipage : {false, true}) {
        const auto path = scratch.root / (multipage ? "multipage.gsdb" : "one-page.gsdb");
        const auto expected = catalog(1, StorageMode::row, multipage ? 3 : 1, multipage ? 9 * 1024 : 7);
        const auto paged = take(detail::encode_paged_catalog(expected));
        require(paged && paged->payload[7] == static_cast<std::byte>(multipage ? '3' : '2'),
                "fixture uses the intended legacy paged format");
        success(take(SnapshotFile::open(path))->commit(paged->payload, 1));
        const auto main = bytes(path);
        const auto wal = bytes(wal_name(path));
        const auto source = take(LegacyImportSource::open(path, scratch.staging, main.size()));
        logical_equal(expected, source->catalog());
        require(bytes(path) == main && bytes(wal_name(path)) == wal &&
                    std::filesystem::is_empty(scratch.staging),
                "both paged fixtures preserve complete source bytes");
    }
}

/// Checks that a valid envelope with mismatching catalog generation is rejected and source remains unchanged.
void source_pair_conflict_and_generation(const Scratch& scratch) {
    const auto path = scratch.root / "conflict.gsdb";
    const auto wal = wal_name(path);
    const auto mismatch = take(detail::encode_catalog(catalog(2, StorageMode::hybrid, 1, 2)));
    success(take(SnapshotFile::open(path))->commit(mismatch, 1));
    const auto before = bytes(path);
    const auto wal_before = bytes(wal);
    {
        NativeFile competing;
        require(take(competing.open_existing(wal)), "existing sidecar to lock");
        success(competing.lock());
        const auto rejected = LegacyImportSource::open(path, scratch.staging, 512 * 1024);
        require(!rejected && rejected.error().code == ErrorCode::busy &&
                    std::filesystem::is_empty(scratch.staging),
                "source sidecar lock failure leaves no scratch");
    }
    const auto rejected = LegacyImportSource::open(path, scratch.staging, 512 * 1024);
    require(!rejected && rejected.error().code == ErrorCode::corruption && bytes(path) == before &&
                bytes(wal) == wal_before && std::filesystem::is_empty(scratch.staging),
            "a valid envelope with mismatching catalog generation is rejected and source remains unchanged");

    require(std::filesystem::remove(wal), "remove fixture WAL to construct alias");
    std::filesystem::create_hard_link(path, wal);
    const auto alias = LegacyImportSource::open(path, scratch.staging, 512 * 1024);
    require(!alias && alias.error().code == ErrorCode::busy && std::filesystem::equivalent(path, wal) &&
                bytes(path) == before && std::filesystem::is_empty(scratch.staging),
            "main-and-sidecar inode alias is rejected without modification");
}

struct RejectNativeOperation {
    const std::filesystem::path& path;
    fault::Operation operation;
    std::optional<test::AllocationFailure>* exhausted = nullptr;

    /// Injects the selected conversion or publication failure at its event ordinal.
    static fault::Decision on_event(void* context, const fault::Event& event) noexcept {
        const auto& state = *static_cast<RejectNativeOperation*>(context);
        if (event.operation == state.operation && event.boundary == fault::Boundary::before &&
            event.path == state.path) {
            if (state.exhausted) {
                state.exhausted->emplace();
                return {fault::Effect::fail_diagnostic_allocation};
            }
            return {fault::Effect::fail_io};
        }
        return {};
    }
};

/// Checks that durable replay stays in scratch and does not change original names or bytes.
void durable_wal_recovery(const Scratch& scratch) {
    const auto path = scratch.root / "unapplied.gsdb";
    const auto wal = wal_name(path);
    const auto base = catalog(1, StorageMode::hybrid, 1, 2);
    const auto target = catalog(2, StorageMode::hybrid, 1, 34 * 1024);
    auto writer = take(SnapshotFile::open(path));
    success(writer->commit(take(detail::encode_catalog(base)), 1));
    const auto before = bytes(path);
    {
        RejectNativeOperation cut_context{path, fault::Operation::write};
        fault::Observer observer{&cut_context, RejectNativeOperation::on_event};
        const fault::ObserverScope scope(observer);
        const auto cut = writer->commit(take(detail::encode_catalog(target)), 2);
        require(!cut && cut.error().code == ErrorCode::indeterminate,
                "cut after complete WAL sync and before first main write");
    }
    writer.reset();
    const auto wal_before = bytes(wal);
    require(!wal_before.empty() && bytes(path) == before, "fixture has durable WAL and unmodified old main");
    const auto budget = before.size() + 2 * wal_before.size();
    const auto reduced = LegacyImportSource::open(path, scratch.staging, budget - 1);
    require(!reduced && reduced.error().code == ErrorCode::limit &&
                std::filesystem::is_empty(scratch.staging),
            "budget includes private replay growth allowance");
    const auto source = take(LegacyImportSource::open(path, scratch.staging, budget));
    logical_equal(target, source->catalog());
    NativeFile competing;
    require(take(competing.open_existing(wal)), "existing sidecar after import");
    const auto locked = competing.lock();
    require(!locked && locked.error().code == ErrorCode::busy, "source admission retains sidecar lock");
    require(bytes(path) == before && bytes(wal) == wal_before && std::filesystem::is_empty(scratch.staging),
            "durable replay stays in scratch and does not change original names or bytes");
}

/// Commits a private stage and verifies its anchor on an independent reopen.
paged::Anchor build_verified_stage(const std::filesystem::path& path, paged::Identity identity) {
    const paged::Anchor anchor{1, 1, identity, {1, 1}};
    {
        auto stage = take(paged::File::create(path, identity));
        const paged::RootSet roots{.generation = 1, .high_water = 1};
        const std::array<paged::PageImage, 1> images{take(paged::encode_root_set(anchor, roots))};
        success(stage->commit(anchor, images));
    }
    const auto checked = take(paged::File::open(path));
    require(take(checked->anchor()) == anchor && take(checked->root_set()).generation == anchor.generation,
            "independently reopen the prepared paged stage");
    return anchor;
}

/// Removes the owned staged main file and any sidecar.
void clean_test_stage(const std::filesystem::path& stage) {
    require(std::filesystem::remove(stage), "remove owned staged main name");
    static_cast<void>(std::filesystem::remove(wal_name(stage)));
}

/// Checks publication names exact main bytes and no destination sidecar.
void publication_namespaces(const Scratch& scratch) {
    const auto stage = scratch.staging / "publication-stage.gsdb";
    const auto anchor = build_verified_stage(stage, {12, 31});
    const auto staged_bytes = bytes(stage);

    const auto occupied = scratch.root / "occupied.gsdb";
    const auto other_anchor = build_verified_stage(occupied, {13, 31});
    const auto other_bytes = bytes(occupied);
    const auto rejected_main = paged::publish_verified_import_stage(stage, occupied, anchor);
    require(!rejected_main && rejected_main.error().code == ErrorCode::conflict &&
                bytes(occupied) == other_bytes &&
                take(take(paged::File::open(occupied))->anchor()) == other_anchor,
            "publication cannot replace an existing main");

    const auto wal_only = scratch.root / "wal-only.gsdb";
    std::filesystem::create_symlink("nonexistent", wal_name(wal_only));
    const auto rejected_wal = paged::publish_verified_import_stage(stage, wal_only, anchor);
    require(!rejected_wal && rejected_wal.error().code == ErrorCode::conflict &&
                !std::filesystem::exists(wal_only) &&
                std::filesystem::read_symlink(wal_name(wal_only)) == "nonexistent",
            "a dangling destination sidecar is an existing entry and remains intact");

    const auto destination = scratch.root / "imported.gsdb";
    const auto alias = scratch.root / "foreign-alias.gsdb";
    std::filesystem::create_hard_link(stage, alias);
    const auto aliased = paged::publish_verified_import_stage(stage, destination, anchor);
    require(!aliased && aliased.error().code == ErrorCode::conflict && bytes(alias) == staged_bytes &&
                !std::filesystem::exists(destination),
            "publication rejects links to the staged inode under other names");
    require(std::filesystem::remove(alias), "remove test alias");

    const auto wrong_anchor = paged::publish_verified_import_stage(stage, destination, other_anchor);
    require(!wrong_anchor && wrong_anchor.error().code == ErrorCode::corruption &&
                !std::filesystem::exists(destination),
            "publication requires the exact independently verified anchor");
    {
        NativeFile wal;
        require(take(wal.open_existing(wal_name(stage))), "open stage sidecar for dirty test");
        const std::array dirty{std::byte{1}};
        success(wal.write(0, dirty));
    }
    const auto dirty_stage = paged::publish_verified_import_stage(stage, destination, anchor);
    require(!dirty_stage && dirty_stage.error().code == ErrorCode::conflict &&
                bytes(wal_name(stage)) == std::vector<std::byte>{std::byte{1}} &&
                !std::filesystem::exists(destination),
            "publication rejects a dirty stage without recovering it");
    require(std::filesystem::remove(wal_name(stage)), "clear the staged sidecar");
    const auto overlap = paged::publish_verified_import_stage(stage, wal_name(stage), anchor);
    require(!overlap && overlap.error().code == ErrorCode::invalid_argument &&
                !std::filesystem::exists(wal_name(stage)) && bytes(stage) == staged_bytes,
            "a destination cannot reuse the absent staged WAL name");

    success(paged::publish_verified_import_stage(stage, destination, anchor));
    require(bytes(destination) == staged_bytes && !std::filesystem::exists(wal_name(destination)),
            "publication names exact main bytes and no destination sidecar");
    clean_test_stage(stage);
    const auto reopened = take(paged::File::open(destination));
    require(take(reopened->anchor()) == anchor && bytes(destination) == staged_bytes,
            "destination stays intact and opens after owned staging cleanup");
}

/// Checks that parent sync failure follows installation and retains the complete candidate.
void publication_sync_outcomes(const Scratch& scratch) {
    for (const bool exhaust_diagnostic : {false, true}) {
        const auto stage = scratch.staging / "fault-stage.gsdb";
        const auto destination =
            scratch.root / (exhaust_diagnostic ? "uncertain-diagnostic.gsdb" : "uncertain.gsdb");
        const auto anchor = build_verified_stage(stage, {14, 31});
        const auto staged_bytes = bytes(stage);
        std::optional<test::AllocationFailure> exhausted;
        const auto fail_publication = [&](const std::filesystem::path& path, fault::Operation operation) {
            RejectNativeOperation cut{path, operation, exhaust_diagnostic ? &exhausted : nullptr};
            fault::Observer observer{&cut, RejectNativeOperation::on_event};
            const fault::ObserverScope scope(observer);
            auto result = paged::publish_verified_import_stage(stage, destination, anchor);
            exhausted.reset();
            return result;
        };
        const auto before = fail_publication(stage, fault::Operation::sync);
        require(!before && before.error().code == (exhaust_diagnostic ? ErrorCode::limit : ErrorCode::io) &&
                    (!exhaust_diagnostic || before.error().message.empty()) &&
                    !std::filesystem::exists(destination) &&
                    !std::filesystem::exists(wal_name(destination)) && bytes(stage) == staged_bytes,
                "failure to sync the stage precedes installation");
        const auto after = fail_publication(destination, fault::Operation::sync_parent);
        require(!after && after.error().code == ErrorCode::indeterminate &&
                    (!exhaust_diagnostic || after.error().message.empty()) &&
                    bytes(destination) == staged_bytes && !std::filesystem::exists(wal_name(destination)),
                "parent sync failure follows installation and retains the complete candidate");
        clean_test_stage(stage);
        const auto reconciled = take(paged::File::open(destination));
        require(take(reconciled->anchor()) == anchor && bytes(destination) == staged_bytes,
                "the indeterminate target stays inspectable after staging cleanup");
    }
}

/// Reopens the converted graph and checks its anchor, table and row counts.
void verify_converted_file(const std::filesystem::path& destination, paged::Anchor anchor, std::size_t tables,
                           std::size_t rows, const detail::PagedCatalogVisitor& visitor = {}) {
    require(!std::filesystem::exists(wal_name(destination)), "install only the clean converted main");
    const auto file = take(paged::File::open(destination));
    require(take(file->anchor()) == anchor, "reopen exact converted Paged generation");
    const auto summary = take(detail::read_paged_catalog(*file, {}, visitor));
    require(summary.tables == tables && summary.live_rows == rows && summary.tombstones == 0,
            "reopen and verify the installed graph");
}

/// Checks single-page and multipage conversions preserve generation and both source files.
void convert_paged_sources(const Scratch& scratch) {
    for (const bool multipage : {false, true}) {
        const auto legacy = scratch.root / (multipage ? "multipage.gsdb" : "one-page.gsdb");
        const auto destination = scratch.root / (multipage ? "typed-multi.gsdb" : "typed-single.gsdb");
        const auto before = bytes(legacy);
        const auto wal_before = bytes(wal_name(legacy));
        const auto anchor = take(detail::import_legacy_catalog(legacy, destination, {15U + multipage, 31}));
        require(anchor.generation == 1, "preserve recovered source generation");
        verify_converted_file(destination, anchor, 1, multipage ? 3 : 1);
        require(bytes(legacy) == before && bytes(wal_name(legacy)) == wal_before,
                "conversion preserves both source files");
    }
}

/// Checks that converted BIGINT base and native delta retain values and order.
void convert_full_extent_and_base_rows(const Scratch& scratch) {
    constexpr std::size_t large_text = 1024 * 1024;
    constexpr std::size_t small_rows = 1000;
    const auto source = scratch.root / "all-shapes-legacy.gsdb";
    const auto destination = scratch.root / "all-shapes-paged.gsdb";
    auto input = catalog(7, StorageMode::hybrid, small_rows, 0);
    for (char prefix : std::string_view("abcdefg")) {
        auto& table = input.tables[std::string(4000, prefix)];
        table.storage = StorageMode::row;
        table.columns = {{"empty", SqlType::bigint}};
    }

    auto long_name = std::string(large_text, 'z');
    long_name[4006] = 0;
    auto& column = input.tables[long_name];
    column.storage = StorageMode::column;
    column.columns = {{"real", SqlType::real}, {"key", SqlType::text, true, false, large_text}};
    auto segment = std::make_shared<detail::ColumnSegment>();
    segment->row_count = 2;
    auto long_key = std::string(large_text, 'z');
    long_key.back() = 'x';
    segment->columns = {{-0.0, 0.0}, {std::move(long_key), std::string(8192, 'z')}};
    column.base = std::move(segment);
    for (char suffix : std::string_view("987654321")) {
        auto key = std::string(4054, 'y');
        key.back() = suffix;
        column.delta.push_back(Row{{std::monostate{}, std::move(key)}});
    }
    auto& wide = input.tables["wide"];
    wide.storage = StorageMode::hybrid;
    Row wide_row;
    std::vector<Column> wide_columns;
    for (std::size_t ordinal = 0; ordinal < 17; ++ordinal) {
        wide_columns.push_back({std::to_string(ordinal), SqlType::text});
        wide_row.values.emplace_back(std::string(1024, static_cast<char>('a' + ordinal)));
    }
    wide.columns = std::move(wide_columns);
    wide.delta.push_back(std::move(wide_row));

    std::vector<std::int64_t> integer_values{-17};
    for (std::int64_t key = 640; key != 0; --key) {
        integer_values.push_back(key);
    }
    auto& integers = input.tables["native_bigints"];
    integers.columns = {{"n", SqlType::bigint, true, false}};
    auto integer_base = std::make_shared<detail::ColumnSegment>();
    constexpr std::size_t base_count = 128;
    integer_base->row_count = base_count;
    integer_base->columns.resize(1);
    for (const auto key : std::span{integer_values}.first(base_count)) {
        integer_base->columns.front().emplace_back(key);
    }
    integers.base = std::move(integer_base);
    for (const auto key : std::span{integer_values}.subspan(base_count)) {
        integers.delta.push_back(Row{{key}});
    }

    {
        const auto writer = take(SnapshotFile::open(source));
        for (std::uint64_t generation = 1; generation < input.generation; ++generation) {
            success(writer->commit(take(detail::encode_catalog(CatalogState{.generation = generation})),
                                   generation));
        }
        success(writer->commit(take(detail::encode_catalog(input)), input.generation));
    }
    const auto before = bytes(source, 5 * large_text);
    const auto wal_before = bytes(wal_name(source));
    const auto anchor = take(detail::import_legacy_catalog(source, destination, {48, 71}));
    require(anchor.generation == 7, "retain a noninitial source generation");
    std::uint64_t integer_table = 0;
    std::size_t observed = 0;
    const detail::PagedCatalogVisitor visitor{
        .table = [&](const paged::TableDescriptor& table,
                     const paged::SchemaDefinition& schema) -> Result<void> {
            if (schema.table_name == "native_bigints") {
                integer_table = table.table_id;
                require(!table.primary_index.is_null(), "converted packed keys have a live index");
            }
            return {};
        },
        .row = [&](const paged::TableDescriptor& table, std::uint64_t row_id, std::uint64_t,
                   const Row& row) -> Result<void> {
            if (table.table_id == integer_table) {
                require(observed < integer_values.size() && row_id == observed + 1 &&
                            row.values.size() == 1 &&
                            take(row.get<std::int64_t>(0)).get() == integer_values[observed],
                        "converted BIGINT base and native delta retain values and order");
                ++observed;
            }
            return {};
        },
        .finish_table = {}};
    verify_converted_file(destination, anchor, input.tables.size(), small_rows + 12 + integer_values.size(),
                          visitor);
    require(observed == integer_values.size(), "converted BIGINT table emits each indexed row");
    require(bytes(source, 5 * large_text) == before && bytes(wal_name(source)) == wal_before,
            "typed conversion of a multipage graph never modifies legacy bytes");
}

/// Verifies exact temporal and DECIMAL values and key order after conversion and reopen.
void convert_temporal_and_decimal(const Scratch& scratch) {
    const auto source = scratch.root / "scalar-legacy.gsdb";
    const auto target = scratch.root / "scalar-paged.gsdb";
    CatalogState input;
    input.generation = 1;
    const auto old_date = take(Date::parse("0001-01-01"));
    const auto new_date = take(Date::parse("9999-12-31"));
    const auto old_instant = take(Timestamp::parse("1969-12-31 23:59:59.999999"));
    const auto new_instant = take(Timestamp::parse("9999-12-31 23:59:59.999999"));
    const auto amount = take(Decimal::parse("1.20"));

    auto& dates = input.tables["dates"];
    dates.columns = {{.name = "day", .type = SqlType::date, .primary_key = true, .nullable = false},
                     {.name = "instant", .type = SqlType::timestamp},
                     {.name = "amount", .type = SqlType::decimal, .decimal_precision = 8, .decimal_scale = 2},
                     {.name = "body", .type = SqlType::text}};
    dates.delta.push_back(Row{{new_date, new_instant, amount, std::string(4096, 'z')}});
    dates.delta.push_back(Row{{old_date, old_instant, std::monostate{}, std::monostate{}}});
    auto& timestamps = input.tables["instants"];
    timestamps.columns = {
        {.name = "instant", .type = SqlType::timestamp, .primary_key = true, .nullable = false}};
    timestamps.delta.push_back(Row{{new_instant}});
    timestamps.delta.push_back(Row{{old_instant}});
    auto& amounts = input.tables["amounts"];
    amounts.columns = {{.name = "number",
                        .type = SqlType::decimal,
                        .primary_key = true,
                        .nullable = false,
                        .decimal_precision = 8,
                        .decimal_scale = 2}};
    amounts.delta.push_back(Row{{amount}});
    amounts.delta.push_back(Row{{take(Decimal::parse("-1.00"))}});

    const auto add_keys = [&](std::string name, SqlType type, Value first, Value second,
                              std::uint8_t fraction = 6, IntervalQualifier qualifier = {}) {
        auto& table = input.tables[std::move(name)];
        table.columns = {{.name = "k",
                          .type = type,
                          .primary_key = true,
                          .nullable = false,
                          .fractional_seconds_precision = fraction,
                          .interval_qualifier = qualifier}};
        table.delta.push_back(Row{{std::move(first)}});
        table.delta.push_back(Row{{std::move(second)}});
    };
    add_keys("clocks", SqlType::time, take(Time::parse("23:59:59.999999")), Time{});
    add_keys("zoned_clocks", SqlType::time_with_zone, take(TimeWithZone::parse("00:00:00+14:00")),
             TimeWithZone{}, 0);
    add_keys("zoned_instants", SqlType::timestamp_with_zone,
             take(TimestampWithZone::parse("1969-12-31 23:59:59.999999+00:00")), TimestampWithZone{});
    add_keys("month_intervals", SqlType::year_month_interval, take(YearMonthInterval::from_coordinate(-14)),
             YearMonthInterval{}, 6, {IntervalField::month, IntervalField::month, 2});
    add_keys("microsecond_intervals", SqlType::day_time_interval,
             take(DayTimeInterval::from_coordinate(-86400000001)), DayTimeInterval{}, 6,
             {.leading_precision = 1});

    {
        const auto writer = take(SnapshotFile::open(source));
        success(writer->commit(take(detail::encode_catalog(input)), input.generation));
    }
    const auto initial = bytes(source);
    const auto anchor = take(detail::import_legacy_catalog(source, target, {51, 72}));
    const detail::Table* expected = nullptr;
    const detail::PagedCatalogVisitor visitor{
        .table = [&](const paged::TableDescriptor&, const paged::SchemaDefinition& schema) -> Result<void> {
            expected = &input.tables.at(schema.table_name);
            require(schema.columns.size() == expected->columns.size(), "converted typed schema width");
            for (std::size_t column = 0; column < schema.columns.size(); ++column) {
                const auto& canonical = expected->columns[column];
                const auto& observed = schema.columns[column];
                require(observed.type == canonical.type && observed.primary_key == canonical.primary_key &&
                            observed.decimal_precision == canonical.decimal_precision &&
                            observed.decimal_scale == canonical.decimal_scale &&
                            observed.fractional_seconds_precision == canonical.fractional_seconds_precision &&
                            observed.interval_qualifier == canonical.interval_qualifier,
                        "converted exact type identity and modifiers");
            }
            return {};
        },
        .row = [&](const paged::TableDescriptor&, std::uint64_t row_id, std::uint64_t,
                   const Row& row) -> Result<void> {
            require(expected != nullptr && row_id > 0 && row_id <= expected->delta.size(),
                    "converted temporal/decimal row identity");
            const auto before = expected->delta[static_cast<std::size_t>(row_id - 1)];
            require(std::ranges::equal(before, row.values), "converted temporal and decimal row value");
            for (const auto& cell : row.values) {
                if (const auto* decimal = std::get_if<Decimal>(&cell)) {
                    require(decimal->scale() == 2, "converted decimal retains declared scale");
                }
            }
            return {};
        },
        .finish_table = {}};
    verify_converted_file(target, anchor, 8, 16, visitor);
    require(bytes(source) == initial, "typed offline import retains the legacy source bytes");
}

/// Checks empty import, rejection before installation and recovery after an indeterminate install.
void convert_empty_and_failure_outcomes(const Scratch& scratch) {
    const auto empty = scratch.root / "empty-import.gsdb";
    take(SnapshotFile::open(empty)).reset();
    const auto empty_target = scratch.root / "empty-converted.gsdb";
    const auto empty_anchor = take(detail::import_legacy_catalog(empty, empty_target, {22, 23}));
    require(empty_anchor.generation == 0 && empty_anchor.high_water == 0, "generation-zero Paged anchor");
    verify_converted_file(empty_target, empty_anchor, 0, 0);

    const auto source = scratch.root / "one-page.gsdb";
    const auto before = bytes(source);
    const auto wal_before = bytes(wal_name(source));
    const auto destination = scratch.root / "conversion-fault.gsdb";
    detail::OfflineImportLimits limits;
    limits.stage.main_bytes = paged::kDataOffset;
    const auto too_small = detail::import_legacy_catalog(source, destination, {24, 23}, limits);
    require(!too_small && too_small.error().code == ErrorCode::limit && !std::filesystem::exists(destination),
            "stage quota failure leaves namespace unattached");
    {
        const auto reject_stage_write = [](void*, const fault::Event& event) noexcept -> fault::Decision {
            if (event.operation == fault::Operation::write && event.boundary == fault::Boundary::before &&
                event.path.filename() == "import.gsdb") {
                return {fault::Effect::fail_io};
            }
            return {};
        };
        fault::Observer observer{nullptr, reject_stage_write};
        const fault::ObserverScope scope(observer);
        const auto failure = detail::import_legacy_catalog(source, destination, {24, 23});
        require(!failure && failure.error().code == ErrorCode::io && !std::filesystem::exists(destination) &&
                    !std::filesystem::exists(wal_name(destination)),
                "failed page emission precedes any publication");
    }
    {
        RejectNativeOperation cut{destination, fault::Operation::sync_parent};
        fault::Observer observer{&cut, RejectNativeOperation::on_event};
        const fault::ObserverScope scope(observer);
        const auto failure = detail::import_legacy_catalog(source, destination, {24, 23});
        require(!failure && failure.error().code == ErrorCode::indeterminate &&
                    std::filesystem::exists(destination) && !std::filesystem::exists(wal_name(destination)),
                "post-install failure leaves a checked reconciliable destination");
    }
    {
        const auto target = take(paged::File::open(destination));
        require(take(detail::read_paged_catalog(*target)).live_rows == 1, "reconcile exact published graph");
    }
    const auto conflict = detail::import_legacy_catalog(source, destination, {25, 23});
    require(!conflict && conflict.error().code == ErrorCode::conflict, "retry cannot replace installed data");
    require(bytes(source) == before && bytes(wal_name(source)) == wal_before,
            "all errors preserve the authoritative Legacy source");
}

} // namespace

/// Runs staged conversion, identity preservation and atomic installation cases.
int main() try {
    const Scratch scratch;
    empty_and_missing_source(scratch);
    paged_variants(scratch);
    source_pair_conflict_and_generation(scratch);
    durable_wal_recovery(scratch);
    publication_namespaces(scratch);
    publication_sync_outcomes(scratch);
    convert_paged_sources(scratch);
    convert_full_extent_and_base_rows(scratch);
    convert_temporal_and_decimal(scratch);
    convert_empty_and_failure_outcomes(scratch);
    std::cout << "Offline legacy source and paged publication tests passed\n";
    return 0;
} catch (const std::exception& exception) {

    std::cerr << exception.what() << '\n';
    return 1;
}
