// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_catalog_writer.hpp"
#include "catalog/paged_primary_read.hpp"
#include "core/state.hpp"
#include "glifistore/concurrency/parallel_executor.hpp"
#include "glifistore/sql/parser.hpp"
#include "scratch_directory.hpp"
#include "storage/column/bigint_column_block.hpp"
#include "storage/paged/column_segment.hpp"
#include "storage/paged/primary_insert.hpp"
#include "storage/paged/row_cursor.hpp"
#include "storage/paged/row_values.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace glifistore;
namespace paged = glifistore::storage::paged;

constexpr paged::Identity kDatabase{23, 71};

/// Raise a diagnostic if the witness fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Extract the checked result or preserve its diagnostic.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Preserve the diagnostic from a rejected operation.
void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

/// Require the exact checked outcome.
template <typename T> void rejects(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Form private, SQL-defined catalog values through the normal parser and executor.
detail::CatalogState catalog(std::initializer_list<std::string_view> statements) {
    detail::CatalogState state;
    for (const auto text : statements) {
        const auto statement = take(sql::parse(text));
        take(detail::run_statement(state, statement, {}));
    }
    return state;
}

using Reading = std::pair<std::uint64_t, std::vector<Value>>;

/// Collect the typed values verified by the catalog walker.
detail::PagedCatalogVisitor collect_rows(std::vector<Reading>& rows) {
    return {.row = [&rows](const paged::TableDescriptor& table, std::uint64_t, std::uint64_t,
                           const Row& row) -> Result<void> {
        rows.emplace_back(table.table_id, row.values);
        return {};
    }};
}

/// Publish and reopen typed coordinate segments through ordinary SQL, including old logical placement.
void typed_coordinate_consolidation(const std::filesystem::path& directory) {
    const auto path = directory / "typed-coordinate-public.gsdb";
    constexpr auto sql_rows = "SELECT id,flag,day,instant,amount,clock,zone_time,zone_stamp,months,duration "
                              "FROM ledger ORDER BY id";
    const auto make_row = [](std::int64_t id) {
        return Row{{Value{id}, id == 2 ? Value{} : Value{id % 2 != 0},
                    Value{take(Date::from_days(static_cast<std::int32_t>(id - 2)))},
                    Value{take(Timestamp::from_microseconds(-id * 1000))},
                    id == 2 ? Value{} : Value{take(Decimal::from_parts(id * -50, 2))},
                    Value{take(Time::from_coordinate(id * 1'000'000))},
                    Value{take(TimeWithZone::from_coordinate(id * 10))},
                    Value{take(TimestampWithZone::from_coordinate(id * -20))},
                    Value{take(YearMonthInterval::from_coordinate(id - 2))},
                    Value{take(DayTimeInterval::from_coordinate(id * -1000))}}};
    };
    std::vector<Row> expected{make_row(1), make_row(2), make_row(3)};
    const auto check = [&](auto& owner, std::span<const Row> rows) {
        const auto result = take(owner.query(sql_rows));
        require(std::ranges::equal(result.rows, rows, {}, &Row::values, &Row::values),
                "typed SELECT preserves every value and null alternative");
        for (const auto& row : result.rows) {
            if (const auto* decimal = std::get_if<Decimal>(&row.values[4])) {
                require(decimal->scale() == 2, "typed DECIMAL retains its declared scale");
            }
        }
    };
    {
        const auto db = take(Database::open(path));
        take(db.execute(
            "CREATE TABLE ledger (id BIGINT PRIMARY KEY, flag BOOLEAN, day DATE NOT NULL, "
            "instant TIMESTAMP(3) NOT NULL, amount DECIMAL(6,2), clock TIME(0) NOT NULL, "
            "zone_time TIME WITH TIME ZONE NOT NULL, zone_stamp TIMESTAMP WITH TIME ZONE NOT NULL, "
            "months INTERVAL YEAR TO MONTH NOT NULL, duration INTERVAL DAY TO SECOND NOT NULL) "
            "STORAGE COLUMN"));
        auto tx = take(db.begin_transaction());
        for (const auto& row : expected) {
            take(tx.execute("INSERT INTO ledger VALUES (?,?,?,?,?,?,?,?,?,?)",
                            std::span<const Value>{row.values}));
        }
        success(tx.commit());
    }
    // A checked earlier logical-only V3 placement still used its original row directory.
    // Reconstruct that admitted descriptor image without adding another user-visible format.
    {
        auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto reference = take(detail::read_paged_catalog_metadata(*file)).tables.front();
        auto old_descriptor = reference.table;
        require(old_descriptor.consolidated_rows == 0 && old_descriptor.segment_manifest.is_null(),
                "the seeded ledger begins with ordinary row placement");
        old_descriptor.consolidated_rows = expected.size();
        const auto image =
            take(paged::encode_table_descriptor(reference.descriptor, anchor.identity, old_descriptor));
        const auto offset = take(paged::page_offset(reference.descriptor.id));
        file.reset();
        std::string bytes;
        bytes.reserve(image.size());
        for (const auto byte : image) {
            bytes.push_back(static_cast<char>(std::to_integer<unsigned char>(byte)));
        }
        std::fstream main(path, std::ios::in | std::ios::out | std::ios::binary);
        main.seekp(static_cast<std::streamoff>(offset));
        main.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        require(main.good(), "construct the checked earlier metadata-only descriptor");
    }
    const auto inspect = [&](bool typed, std::uint64_t rows) {
        const auto file = take(paged::File::open(path));
        const auto descriptor = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
        require(descriptor.consolidated_rows == rows && descriptor.segment_manifest.is_null() != typed,
                "the observed physical segment and logical prefix agree");
        if (typed) {
            paged::PageImage image;
            success(file->read_page(descriptor.segment_manifest, paged::PageKind::segment_manifest, image));
            require(image.at(paged::kPageHeaderBytes + 4) == std::byte{3},
                    "normal catalog publication chooses the distinct typed coordinate mode");
        }
        return descriptor;
    };
    const auto old = inspect(false, expected.size());
    {
        const auto db = take(Database::open(path, {.enable_paged_consolidation = true}));
        auto pinned = take(db.begin_transaction());
        check(pinned, expected);
        success(db.consolidate());
        check(db, expected);
        check(pinned, expected);
        const auto bytes = std::filesystem::file_size(path);
        success(db.consolidate());
        require(std::filesystem::file_size(path) == bytes, "second complete typed consolidation is a no-op");
        const std::array parameters{Value{2}};
        const auto point = take(db.query("SELECT flag,amount,day FROM ledger WHERE id = ?", parameters));
        require(point.rows.front().values == std::vector<Value>{Value{}, Value{}, expected[1].values[2]},
                "typed primary point preserves NULL and DATE alternatives");
    }
    const auto placed = inspect(true, expected.size());
    require(placed.primary_index == old.primary_index && placed.data_revision() == old.data_revision() &&
                placed.revision > old.revision && placed.row_id_high_water == old.row_id_high_water,
            "typed physical upgrade retains exact key and logical revision authority");
    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        const auto before = expected;
        auto inserted = make_row(4);
        take(db.execute("INSERT INTO ledger VALUES (?,?,?,?,?,?,?,?,?,?)",
                        std::span<const Value>{inserted.values}));
        expected.push_back(std::move(inserted));
        check(db, expected);
        check(pinned, before);
        take(db.execute("UPDATE ledger SET flag = FALSE WHERE id = 1"));
        expected[0].values[1] = Value{false};
        take(db.execute("DELETE FROM ledger WHERE id = 2"));
        expected.erase(expected.begin() + 1);
        check(db, expected);
        check(pinned, before);
        pinned.rollback();
        success(db.consolidate());
        check(db, expected);
    }
    const auto rebuilt = inspect(true, expected.size());
    require(rebuilt.row_id_high_water == 4 && rebuilt.data_revision() > old.data_revision(),
            "typed consolidation after logical mutation preserves the gapped stable identities");
    {
        const auto db = take(Database::open(path));
        check(db, expected);
        take(db.execute("CREATE TABLE precise (id DECIMAL(8,2) PRIMARY KEY, flag BOOLEAN) STORAGE COLUMN"));
        take(db.execute("INSERT INTO precise VALUES (CAST('1.20' AS DECIMAL(8,2)),TRUE),"
                        "(CAST('2.30' AS DECIMAL(8,2)),NULL)"));
        success(db.consolidate());
        const std::array parameters{Value{take(Decimal::from_parts(230, 2))}};
        const auto point = take(db.query("SELECT id,flag FROM precise WHERE id = ?", parameters));
        require(point.rows.front().values == std::vector<Value>{parameters.front(), Value{}} &&
                    std::get<Decimal>(point.rows.front().values.front()).scale() == 2,
                "a DECIMAL primary index resolves a typed segment's exact key scale");
        take(db.execute(
            "CREATE TABLE textual (id BIGINT PRIMARY KEY, body TEXT, real_value REAL) STORAGE COLUMN"));
        take(db.execute("INSERT INTO textual VALUES (1,'ordinary',1.25)"));
        success(db.consolidate());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& text = metadata.tables.back();
        require(text.name == "textual" && text.table.segment_manifest.is_null() &&
                    text.table.consolidated_rows == 1,
                "unsupported variable and REAL schemas retain ordinary row-backed placement");
    }
    const auto reopened = take(Database::open(path));
    check(reopened, expected);
}

/// The optional large-tail profile selects a fresh root only when its exact final extent fits.
void tail_intent_catalog_root(const std::filesystem::path& directory) {
    const auto first =
        catalog({"CREATE TABLE alpha (id BIGINT PRIMARY KEY)", "INSERT INTO alpha VALUES (1)"});
    const auto second = catalog({"CREATE TABLE beta (id BIGINT PRIMARY KEY)", "INSERT INTO beta VALUES (2)"});
    const auto third =
        catalog({"CREATE TABLE gamma (id BIGINT PRIMARY KEY)", "INSERT INTO gamma VALUES (3)"});
    const auto run = [&](std::string_view name, bool enabled, std::optional<std::uint64_t> maximum,
                         bool expect_fresh) {
        const auto path = directory / name;
        paged::Limits limits;
        limits.enable_tail_intent = enabled;
        limits.tail_intent_min_frames = 4;
        if (maximum) {
            limits.main_bytes = *maximum;
        }
        paged::Anchor target;
        {
            const auto file = take(paged::File::create(path, kDatabase, limits));
            auto initial = take(detail::plan_catalog_additions(*file, first));
            success(detail::publish_paged_catalog(*file, initial));
            auto next = take(detail::plan_catalog_additions(*file, second));
            success(detail::publish_paged_catalog(*file, next));
            const auto base = take(file->anchor());
            const auto reusable = file->reusable_root_destination();
            require(reusable.has_value() && reusable->id <= base.high_water,
                    "the third addition has exact ordinary root-reuse authority");
            const auto plan = take(detail::plan_catalog_additions(*file, third));
            target = plan.target();
            require(plan.page_count() >= limits.tail_intent_min_frames && plan.base() == base &&
                        target.generation == base.generation + 1,
                    "the final complete catalog plan reaches the optional threshold");
            if (expect_fresh) {
                require(target.root.id == target.high_water &&
                            target.high_water == base.high_water + plan.page_count(),
                        "the exact catalog plan admits one entirely fresh consecutive tail");
            } else {
                require(target.root == *reusable &&
                            target.high_water + 1 == base.high_water + plan.page_count(),
                        "ordinary root reuse survives disabled intent or insufficient fresh extent");
            }
            success(detail::publish_paged_catalog(*file, plan));
            require(take(file->anchor()) == target, "the admitted catalog root is published");
        }
        const auto file = take(paged::File::open(path));
        std::vector<Reading> rows;
        const auto summary = take(detail::read_paged_catalog(*file, {}, collect_rows(rows)));
        require(summary.live_rows == 3 &&
                    rows == std::vector<Reading>{{1, {Value{1}}}, {2, {Value{2}}}, {3, {Value{3}}}} &&
                    take(file->anchor()) == target,
                "complete catalog oracles agree on reopen for either root placement");
        return take(paged::main_extent(target.high_water));
    };
    const auto ordinary = run("tail-intent-ordinary.gsdb", false, std::nullopt, false);
    const auto fresh = run("tail-intent-fresh.gsdb", true, std::nullopt, true);
    require(fresh == ordinary + paged::kPageBytes,
            "fresh root preference consumes exactly one additional page");
    require(run("tail-intent-bounded.gsdb", true, ordinary, false) == ordinary,
            "a precise main extent cap keeps the previously admitted root reuse");
}

/// A conservatively reserved sparse erase can choose fresh deferred publication at its exact frame count.
void small_deferred_sparse_root(const std::filesystem::path& directory) {
    const auto seed = directory / "sparse-deferred-root-seed.gsdb";
    {
        const auto file = take(paged::File::create(seed, kDatabase));
        const auto ledger = catalog({"CREATE TABLE ledger (id BIGINT PRIMARY KEY,value BIGINT NOT NULL)",
                                     "INSERT INTO ledger VALUES (-5,10),(19,20)"});
        const auto marker =
            catalog({"CREATE TABLE marker (id BIGINT PRIMARY KEY)", "INSERT INTO marker VALUES (1)"});
        success(detail::publish_paged_catalog(*file, take(detail::plan_catalog_additions(*file, ledger))));
        success(detail::publish_paged_catalog(*file, take(detail::plan_catalog_additions(*file, marker))));
        success(file->checkpoint());
        require(file->reusable_root_destination().has_value(), "seed retains an ordinary reusable root");
    }
    const auto run = [&](std::string_view name, bool enabled, std::optional<std::uint64_t> maximum,
                         bool expect_fresh) {
        const auto path = directory / name;
        const auto wal_path = path.string() + ".wal";
        require(std::filesystem::copy_file(seed, path) &&
                    std::filesystem::copy_file(seed.string() + ".wal", wal_path),
                "the compared sparse erasures share the exact synchronized predecessor");
        paged::Limits limits;
        limits.enable_small_deferred_commit = enabled;
        if (maximum) {
            limits.main_bytes = *maximum;
        }
        paged::Anchor target;
        std::size_t frames = 0;
        {
            const auto file = take(paged::File::open(path, limits));
            const auto base = take(file->anchor());
            const auto reusable = file->reusable_root_destination();
            require(reusable && reusable->id <= base.high_water,
                    "the sparse successor can initially reserve an ordinary reused root");
            const auto plan = take(detail::plan_catalog_primary_erase(*file, "ledger", -5, 1));
            require(plan.has_value(), "the exact sparse erase fits its ordinary reservation");
            target = plan->target();
            frames = plan->page_count();
            if (expect_fresh) {
                require(target.root.id == target.high_water &&
                            target.high_water == base.high_water + frames &&
                            frames <= limits.deferred_frame_limit(),
                        "the actual sparse frame count admits a fresh consecutive deferred tail");
            } else {
                require(target.root == *reusable && target.high_water + 1 == base.high_water + frames,
                        "the exact ordinary root remains when preference or reserved extent is inadequate");
            }
            success(detail::publish_paged_catalog(*file, *plan));
            require(take(file->anchor()) == target, "actual sparse successor owns the acknowledged root");
            if (enabled) {
                vfs::detail::NativeFile wal;
                require(take(wal.open_existing(wal_path)), "the admitted small record retains its sidecar");
                paged::WalHeaderImage bytes;
                success(wal.read(0, bytes));
                const auto header = take(paged::decode_wal_header(bytes));
                require(header.target == target && header.frame_count == frames &&
                            header.publication == (expect_fresh ? paged::WalPublication::deferred_home
                                                                : paged::WalPublication::retained),
                        "the published mode corresponds to the admitted fresh or reused successor");
            } else {
                require(std::filesystem::file_size(wal_path) == 0,
                        "ordinary publication retires the sidecar");
            }
        }
        const auto reopened = take(paged::File::open(path));
        std::vector<Reading> rows;
        std::vector<std::pair<std::uint64_t, std::uint64_t>> identities;
        const detail::PagedCatalogVisitor visitor{.row = [&](const paged::TableDescriptor& table,
                                                             std::uint64_t id, std::uint64_t,
                                                             const Row& row) -> Result<void> {
            rows.emplace_back(table.table_id, row.values);
            identities.emplace_back(table.table_id, id);
            return {};
        }};
        const auto summary = take(detail::read_paged_catalog(*reopened, {}, visitor));
        require(take(reopened->anchor()) == target, "recovery retains the exact acknowledged sparse anchor");
        require(summary.live_rows == 2 && summary.tombstones == 1 && summary.primary_keys == 2,
                "recovery checks the complete survivor and tombstone census");
        require(rows == std::vector<Reading>{{1, {Value{19}, Value{20}}}, {2, {Value{1}}}} &&
                    identities == std::vector<std::pair<std::uint64_t, std::uint64_t>>{{1, 2}, {2, 1}},
                "fresh and reused root recovery preserves exact surviving cells and RowIds");
        return std::pair{take(paged::main_extent(target.high_water)), frames};
    };
    const auto ordinary = run("sparse-deferred-root-ordinary.gsdb", false, std::nullopt, false);
    const auto fresh = run("sparse-deferred-root-fresh.gsdb", true, std::nullopt, true);
    require(fresh.first == ordinary.first + paged::kPageBytes && fresh.second == ordinary.second,
            "fresh sparse root uses exactly one additional home coordinate and no additional WAL frame");
    require(run("sparse-deferred-root-bounded.gsdb", true, ordinary.first, false) == ordinary,
            "a precise ordinary extent cap retains the original reused-root admission");
}

/// Add populated tables exactly once while retaining the previous rooted graph.
void publish_and_reopen(const std::filesystem::path& directory) {
    auto first = catalog({"CREATE TABLE zebra (id BIGINT PRIMARY KEY, payload TEXT) STORAGE ROW"});
    const auto insert = take(sql::parse("INSERT INTO zebra VALUES (?, ?)"));
    const std::string large_text(2500, 'z');
    const std::array<Value, 2> populated{std::int64_t{-7}, large_text};
    take(detail::run_statement(first, insert, populated));
    const auto second = catalog({"CREATE TABLE alpha (flag BOOLEAN)", "INSERT INTO alpha VALUES (TRUE)"});

    const auto path = directory / "catalog.gsdb";
    std::vector<Reading> rows;
    const std::vector<Reading> old_rows{{1, {std::int64_t{-7}, large_text}}};
    paged::Anchor committed;
    {
        const auto file = take(paged::File::create(path, kDatabase));
        auto other = take(paged::File::create(directory / "other.gsdb", kDatabase));
        const auto initial = take(file->anchor());
        const auto first_plan = take(detail::plan_catalog_additions(*file, first));
        const auto competing = take(detail::plan_catalog_additions(*file, second));
        require(first_plan.base() == initial && take(file->anchor()) == initial &&
                    std::filesystem::file_size(path) == paged::kDataOffset,
                "planning leaves the durable file unchanged");
        rejects(detail::publish_paged_catalog(*other, first_plan), ErrorCode::invalid_argument,
                "an anchor with equal bytes does not authorize another file owner");
        require(take(other->anchor()) == initial, "owner rejection preserves the other file");
        success(detail::publish_paged_catalog(*file, first_plan));
        const auto old_anchor = take(file->anchor());
        const auto old_roots = take(file->root_set());
        const auto old_metadata = take(detail::read_paged_catalog_metadata(*file));
        require(old_anchor == first_plan.target() && old_metadata.table_id_high_water == 1 &&
                    old_metadata.tables.size() == 1 && old_metadata.tables.front().name == "zebra" &&
                    old_metadata.tables.front().table_id == 1,
                "publish the first exact table ID");
        rejects(detail::publish_paged_catalog(*file, competing), ErrorCode::conflict,
                "a competing private plan needs a fresh base");
        rejects(detail::plan_catalog_additions(*file, first), ErrorCode::conflict,
                "an existing name cannot be replaced by an addition");
        require(take(file->anchor()) == old_anchor, "conflicts preserve the committed anchor");

        const auto next = take(detail::plan_catalog_additions(*file, second));
        success(detail::publish_paged_catalog(*file, next));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.table_id_high_water == 2 && metadata.tables.size() == 2 &&
                    metadata.tables[0].name == "alpha" && metadata.tables[0].table_id == 2 &&
                    metadata.tables[1].name == "zebra" && metadata.tables[1].table_id == 1 &&
                    metadata.tables[1].descriptor == old_metadata.tables.front().descriptor,
                "name insertion preserves the prior descriptor and TableId");

        const auto retained_reader = [&file](paged::PageRef ref, paged::PageKind kind,
                                             std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        require(
            take(detail::read_paged_catalog(old_anchor, old_roots, {}, retained_reader, collect_rows(rows)))
                        .table_id_high_water == 1 &&
                rows == old_rows,
            "the prior root retains the original typed row after publication");

        committed = next.target();
    }

    const auto file = take(paged::File::open(path));
    const auto point = take(detail::read_paged_primary_row(*file, "zebra", Value{std::int64_t{-7}}));
    require(point && point->values == old_rows.front().second,
            "reopen serves the exact SQL-created row through its durable key");
    rows.clear();
    const std::vector<Reading> expected{{2, {true}}, {1, {std::int64_t{-7}, large_text}}};
    require(take(file->anchor()) == committed &&
                take(detail::read_paged_catalog(*file, {}, collect_rows(rows))).table_id_high_water == 2 &&
                rows == expected,
            "reopen verifies both tables, unary keys and overflow cells");
}

/// Publish multiple streamed versions through one WAL with row, segment and index witnesses.
void publish_streamed_replacements(const std::filesystem::path& directory) {
    const auto path = directory / "streamed-replacements.gsdb";
    const auto initial =
        catalog({"CREATE TABLE ledger (id TEXT PRIMARY KEY, payload BIGINT NOT NULL) "
                 "STORAGE ROW",
                 "INSERT INTO ledger VALUES ('before', 1)", "CREATE TABLE purge (n BIGINT) STORAGE ROW",
                 "INSERT INTO purge VALUES (2)", "CREATE TABLE retained (n BIGINT) STORAGE ROW",
                 "INSERT INTO retained VALUES (3)"});
    const std::array ledger{Column{"id", SqlType::text, true, false},
                            Column{"payload", SqlType::bigint, false, false}};
    const std::array matrix{Column{"id", SqlType::bigint, false, false}, Column{"n", SqlType::bigint}};
    const std::array purge{Column{"n", SqlType::bigint}};
    constexpr std::size_t count = 64;
    const auto key_at = [](std::size_t ordinal) {
        const auto rank = count - ordinal;
        auto value = std::to_string(1000 + rank);
        value.append(rank % 17 == 0 ? 5000 : 3500, 'k');
        return value;
    };
    const std::array expected_matrix{Row{{Value{7}, Value{70}}}, Row{{Value{9}, Value{std::monostate{}}}},
                                     Row{{Value{10}, Value{100}}}, Row{{Value{14}, Value{140}}}};
    const std::array<std::uint64_t, 4> matrix_ids{7, 9, 10, 14};
    const std::array writes{
        detail::PagedTableWrite{.name = "ledger",
                                .columns = ledger,
                                .primary_key_columns = {},
                                .storage = StorageMode::row,
                                .row_id_high_water = count * 2 + 7,
                                .consolidated_rows = 0,
                                .row_count = count,
                                .read = [&](std::size_t ordinal) -> Result<detail::PagedWriteRow> {
                                    const Row row{
                                        {key_at(ordinal), Value{static_cast<std::int64_t>(ordinal)}}};
                                    return detail::PagedWriteRow{2 * ordinal + 1, row};
                                },
                                .read_key_ordinal = [](std::size_t ordinal) -> Result<std::size_t> {
                                    return count - 1 - ordinal;
                                }},
        detail::PagedTableWrite{.name = "matrix",
                                .columns = matrix,
                                .primary_key_columns = {},
                                .storage = StorageMode::column,
                                .row_id_high_water = 18,
                                .consolidated_rows = 3,
                                .row_count = expected_matrix.size(),
                                .read = [&](std::size_t ordinal) -> Result<detail::PagedWriteRow> {
                                    return detail::PagedWriteRow{matrix_ids.at(ordinal),
                                                                 expected_matrix.at(ordinal)};
                                },
                                .read_key_ordinal = {}},
        detail::PagedTableWrite{.name = "purge",
                                .columns = purge,
                                .primary_key_columns = {},
                                .storage = StorageMode::row,
                                .row_id_high_water = 1,
                                .consolidated_rows = 0,
                                .row_count = 0,
                                .read = {},
                                .read_key_ordinal = {}}};

    paged::Anchor acknowledged;
    {
        auto file = take(paged::File::open_or_create(path, kDatabase));
        auto seeded = take(detail::plan_catalog_additions(*file, initial));
        success(detail::publish_paged_catalog(*file, seeded));
        auto old = take(file->pin_root_epoch());
        const auto base = take(detail::read_paged_catalog_metadata(*file));
        auto malformed = writes;
        malformed.front().read_key_ordinal = [&count](std::size_t) -> Result<std::size_t> { return count; };
        rejects(detail::plan_paged_table_replacements(*file, *old, malformed), ErrorCode::corruption,
                "an invalid key ordinal rejects the entire private replacement");
        require(take(file->anchor()) == old->anchor(),
                "a rejected replacement retains the exact base generation");

        const std::array existing{writes.front(), writes.back()};
        const auto revised = take(detail::plan_paged_table_replacements(*file, *old, existing));
        require(revised.placement_changes().count() == 2 && revised.placement_changes()[0] &&
                    revised.placement_changes()[1],
                "ordinary replacements record both existing identities and exclude the untouched relation");
        auto plan = take(detail::plan_paged_table_replacements(*file, *old, writes));
        require(plan.placement_changes().none(), "one new identity declines the complete mutation transfer");
        require(plan.base() == old->anchor() && plan.target().generation == old->anchor().generation + 1,
                "three table revisions share one planned publication");
        success(detail::publish_paged_catalog(*file, plan));
        acknowledged = plan.target();
        const auto current = take(detail::read_paged_catalog_metadata(*file));
        require(current.tables.size() == 4 && current.tables[0].table.schema == base.tables[0].table.schema &&
                    current.tables[1].table.table_id == base.table_id_high_water + 1 &&
                    !current.tables[1].table.segment_manifest.is_null() &&
                    current.tables[1].table.consolidated_rows == 3 &&
                    current.tables[2].table.row_directory.is_null() &&
                    current.tables[2].table.row_id_high_water == 1 &&
                    current.tables[3].descriptor == base.tables[2].descriptor,
                "only changed descriptors are replaced and the new table has a native segment");
        const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_snapshot_page(*old, ref, kind, bytes);
        };
        const auto pinned = take(detail::read_paged_primary_row(old->anchor(), old->roots(), "ledger",
                                                                Value{std::string{"before"}}, read));
        require(pinned && pinned->values.back() == Value{1},
                "the older index still resolves its original key");
        rejects(detail::plan_paged_table_replacements(*file, *old, writes), ErrorCode::conflict,
                "an older root cannot plan replacements against the current owner");
    }

    auto file = take(paged::File::open(path));
    const auto key = key_at(count - 17);
    auto row = take(detail::read_paged_primary_row(*file, "ledger", Value{key}));
    require(row &&
                row->values == std::vector<Value>{Value{key}, Value{static_cast<std::int64_t>(count - 17)}} &&
                take(file->anchor()) == acknowledged,
            "reopen resolves an external TEXT key through the streamed branch fences");
    auto epoch = take(file->pin_root_epoch());
    auto cursor = take(detail::PagedTableCursor::open(epoch, "matrix", *file));
    for (std::size_t i = 0; i < expected_matrix.size(); ++i) {
        const auto actual = take(cursor.next());
        require(actual && actual->values == expected_matrix[i].values &&
                    cursor.last_row_id() == matrix_ids[i],
                "reopen preserves NULL, encounter order and every issued segment and tail RowId");
    }
    require(!take(cursor.next()), "the streamed matrix terminates exactly once");
}

/// Compare the checked stream to the ordinary row owner at its durable byte boundary.
void checked_private_bigint_stream(const std::filesystem::path& directory, std::size_t width,
                                   std::size_t count, StorageMode layout) {
    const std::size_t key_column = width / 2;
    const bool consolidated = layout == StorageMode::column;
    detail::PagedTableBuffer rows(width);
    detail::PagedTableBuffer typed_rows(width);
    std::vector<Column> columns;
    for (std::size_t column = 0; column < width; ++column) {
        columns.push_back({"c" + std::to_string(column), SqlType::bigint, column == key_column, false});
    }
    Row row;
    row.values.resize(width);
    std::vector<std::int64_t> expected(width);
    std::vector<std::byte> stream_bytes(width * paged::kInlineBigintCellBytes);
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        for (std::size_t column = 0; column < width; ++column) {
            row.values[column] = static_cast<std::int64_t>(column) - static_cast<std::int64_t>(ordinal);
        }
        row.values.front() = std::numeric_limits<std::int64_t>::min();
        row.values.back() = std::numeric_limits<std::int64_t>::max();
        row.values[key_column] = static_cast<std::int64_t>(count - ordinal);
        success(rows.append(2 * ordinal + 1, row));
        std::ranges::transform(row.values, expected.begin(),
                               [](const Value& value) { return std::get<std::int64_t>(value); });
        if (ordinal % 2 == 0) {
            success(typed_rows.append_bigints(2 * ordinal + 1, expected));
        } else {
            success(paged::encode_inline_bigint_cells(expected, stream_bytes));
            const auto checked = paged::CheckedInlineBigintStream::bind(stream_bytes, width);
            require(checked.has_value(), "native BIGINT cells form the same checked stream");
            success(typed_rows.append_bigints(2 * ordinal + 1, *checked));
        }
    }
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        const auto ordinary = take(rows.read(ordinal));
        const auto typed = take(typed_rows.read(ordinal));
        require(typed.id == ordinary.id && typed.values.values == ordinary.values.values,
                "both typed append forms decode the exact complete identified frame");
    }
    const auto checked = take(rows.read_bigint_stream(count - 1));
    const auto* stream = std::get_if<paged::CheckedInlineBigintStream>(&checked.cells);
    require(stream && checked.id == 2 * count - 1 && checked.width() == width,
            "the exact private ordinal lends a complete checked BIGINT stream");
    std::ranges::transform(row.values, expected.begin(),
                           [](const Value& value) { return std::get<std::int64_t>(value); });
    for (std::size_t column = 0; column < width; ++column) {
        require(take(stream->at(column)) == expected[column], "the checked stream preserves signed bits");
    }
    rejects(stream->at(width), ErrorCode::corruption, "a key coordinate must remain within the stream");
    std::vector<std::byte> encoded(paged::inline_bigint_row_extent(width));
    success(paged::encode_inline_bigint_row(*stream, encoded));
    require(encoded == take(paged::encode_inline_bigint_row(expected)),
            "the stream emits the exact ordinary canonical row bytes");
    std::vector<std::byte> malformed(stream->cells().begin(), stream->cells().end());
    malformed[(width - 1) * paged::kInlineBigintCellBytes] = std::byte{0xff};
    require(!paged::CheckedInlineBigintStream::bind(malformed, width),
            "a damaged non-key tag prevents binding even a valid selected key");
    auto same = take(typed_rows.read_bigint_stream(0));
    rejects(typed_rows.append_bigints(2 * count + 1, std::get<paged::CheckedInlineBigintStream>(same.cells)),
            ErrorCode::invalid_argument, "a same-owner borrow cannot alias the append frame buffer");
    const auto pending = take(typed_rows.read_bigint_stream(count - 1));
    rejects(
        typed_rows.append_bigints(2 * count + 1, std::get<paged::CheckedInlineBigintStream>(pending.cells)),
        ErrorCode::invalid_argument, "a trailing same-owner borrow also rejects before frame preparation");
    require(typed_rows.size() == count && typed_rows.last_row_id() == 2 * count - 1,
            "self-borrow rejection leaves the acknowledged private extent unchanged");

    detail::PagedTableBuffer mixed(width);
    row.values.back() = 9.5;
    success(mixed.append(1, row));
    auto other = take(mixed.read_bigint_stream(0));
    require(other.id == 1 && std::get<Row>(other.cells).values == row.values,
            "a same-width REAL tag falls back to the full ordinary typed row");

    const auto publish = [&](const std::filesystem::path& path, bool borrowed) {
        auto file = take(paged::File::open_or_create(path, kDatabase));
        auto base = take(file->pin_root_epoch());
        detail::PagedTableWrite source{
            .name = "dense",
            .columns = columns,
            .primary_key_columns = {},
            .storage = layout,
            .row_id_high_water = 2 * count,
            .consolidated_rows = consolidated ? count : 0,
            .row_count = count,
            .read = {},
            .read_key_ordinal = [count](std::size_t ordinal) -> Result<std::size_t> {
                return count - ordinal - 1;
            }};
        if (borrowed) {
            source.private_rows = &typed_rows;
        } else {
            source.read = [&](std::size_t ordinal) { return rows.read(ordinal); };
        }
        auto mismatched = source;
        mismatched.private_rows = &mixed;
        rejects(detail::plan_paged_table_replacements(*file, *base, std::span{&mismatched, 1}),
                ErrorCode::invalid_argument, "a competing or mismatched private owner is rejected");
        auto wrong = source;
        wrong.row_count = 1;
        wrong.consolidated_rows = consolidated ? 1 : 0;
        wrong.row_id_high_water = 1;
        wrong.read_key_ordinal = [](std::size_t ordinal) -> Result<std::size_t> { return ordinal; };
        wrong.private_rows = nullptr;
        wrong.read = [&](std::size_t ordinal) { return mixed.read(ordinal); };
        const auto ordinary_error = detail::plan_paged_table_replacements(*file, *base, std::span{&wrong, 1});
        wrong.read = {};
        wrong.private_rows = &mixed;
        const auto typed_error = detail::plan_paged_table_replacements(*file, *base, std::span{&wrong, 1});
        require(!ordinary_error && !typed_error && ordinary_error.error().code == typed_error.error().code &&
                    ordinary_error.error().message == typed_error.error().message &&
                    ordinary_error.error().offset == typed_error.error().offset &&
                    take(file->anchor()) == base->anchor(),
                "the mixed-tag fallback preserves the first schema diagnostic and the base");
        const auto plan = take(detail::plan_paged_table_replacements(*file, *base, std::span{&source, 1}));
        success(detail::publish_paged_catalog(*file, plan));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 1 &&
                    metadata.tables.front().table.consolidated_rows == (consolidated ? count : 0),
                "the checked stream comparison reaches the requested physical placement");
        const auto actual = take(detail::read_paged_primary_row(*file, "dense", Value{std::int64_t{1}}));
        require(actual && actual->values[key_column] == Value{1} &&
                    actual->values.front() == Value{std::numeric_limits<std::int64_t>::min()},
                "the same reverse ordinal builds the exact unary key");
        auto epoch = take(file->pin_root_epoch());
        auto cursor = take(detail::PagedTableCursor::open(epoch, "dense", *file));
        std::vector<std::int64_t> native(width);
        for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
            const auto baseline = take(rows.read(ordinal));
            const auto decoded = take(cursor.next_dense_bigint_source(native));
            require(decoded && cursor.last_row_id() == baseline.id,
                    "dense source preserves the durable row identity");
            if (const auto* cells = std::get_if<paged::CheckedInlineBigintStream>(&*decoded)) {
                require(!consolidated && cells->copy_strided(native, 1).has_value(),
                        "the ordinary inline carrier supplies a checked borrowed stream");
            } else {
                require(consolidated, "the segment supplies the native decoded lanes");
            }
            for (std::size_t column = 0; column < width; ++column) {
                require(native[column] == std::get<std::int64_t>(baseline.values.values[column]),
                        "dense source preserves every ordinary signed cell");
            }
        }
        require(!take(cursor.next_dense_bigint_source(native)), "dense source ends at the exact row count");
    };
    const auto ordinary =
        directory / (consolidated ? "private-segment-ordinary.gsdb" : "private-row-ordinary.gsdb");
    const auto typed = directory / (consolidated ? "private-segment-stream.gsdb" : "private-row-stream.gsdb");
    publish(ordinary, false);
    publish(typed, true);
    std::ifstream original(ordinary, std::ios::binary);
    std::ifstream candidate_file(typed, std::ios::binary);
    require(original.good() && candidate_file.good() &&
                std::equal(std::istreambuf_iterator<char>(original), {},
                           std::istreambuf_iterator<char>(candidate_file), {}),
            "borrowed rows and keys publish the same complete durable byte sequence");
}

/// Restore the same private owner after crossing a sealed offset window and rewriting its suffix.
void restore_private_append_prefix() {
    detail::PagedTableBuffer rows(1);
    auto empty = rows.checkpoint();
    success(rows.append(1, Row{{Value{std::string{"discarded first frame"}}}}));
    rows.restore(std::move(empty));
    require(rows.size() == 0 && rows.last_row_id() == 0 && !rows.read(0),
            "restoring before first open hides the initial private frame");

    constexpr auto prefix = detail::PagedRowOffsets::kPrefixRows;
    constexpr auto stride = detail::PagedRowOffsets::kRowsPerPage;
    constexpr auto stable = prefix + 2 * stride - 2;
    constexpr auto end = stable + 2 * stride + 9;
    const auto id = [](std::size_t ordinal) { return 2 * ordinal + 1; };
    const auto number = [](std::size_t ordinal) { return Row{{Value{static_cast<std::int64_t>(ordinal)}}}; };
    for (std::size_t ordinal = 0; ordinal < stable; ++ordinal) {
        success(rows.append(id(ordinal), number(ordinal)));
    }
    require(take(rows.read(prefix + 3)).values.values == number(prefix + 3).values,
            "the original sealed offset page can be cached");
    auto partial = rows.checkpoint();
    for (std::size_t ordinal = stable; ordinal < end; ++ordinal) {
        const std::array cells{static_cast<std::int64_t>(ordinal)};
        success(rows.append_bigints(id(ordinal), cells));
    }
    constexpr auto rewritten = stable + stride;
    require(take(rows.read(rewritten)).values.values == number(rewritten).values,
            "a speculative read caches a newly sealed offset page");
    rows.restore(std::move(partial));
    require(rows.size() == stable && rows.last_row_id() == id(stable - 1) && !rows.read(stable) &&
                take(rows.read(stable - 1)).values.values == number(stable - 1).values &&
                take(rows.read(prefix + 3)).values.values == number(prefix + 3).values,
            "rollback restores the old partial offset page and keeps older sealed coordinates");

    const Row updated{{Value{std::string(40, 'r')}}};
    for (std::size_t ordinal = stable; ordinal < end; ++ordinal) {
        success(rows.append(id(ordinal), updated));
    }
    const auto replacement = take(rows.read(rewritten));
    require(replacement.id == id(rewritten) && replacement.values.values == updated.values &&
                take(rows.read(stable - 1)).values.values == number(stable - 1).values,
            "a later append overwrites the hidden suffix and resolves the newer variable frame offsets");
}

/// Read oversized frames, a split frame and a restored tail after the tail has reached the file.
void restore_buffered_row_frames() {
    detail::PagedTableBuffer rows(1);
    const Row first{{Value{std::string(32'500, 'a')}}};
    const Row retained{{Value{std::string(3'000, 'b')}}};
    const Row discarded{{Value{std::string(40'000, 'c')}}};
    const Row replacement{{Value{std::string(2'000, 'd')}}};
    success(rows.append(1, first));
    success(rows.append(2, retained));
    require(take(rows.read(1)).values.values == retained.values, "read the acknowledged private tail");
    auto saved = rows.checkpoint();
    success(rows.append(3, discarded));
    require(take(rows.read(2)).values.values == discarded.values &&
                take(rows.read(1)).values.values == retained.values,
            "read oversized frames and the transferred row spanning two windows");
    rows.restore(std::move(saved));
    success(rows.append(3, replacement));
    const auto restored = take(rows.read(2));
    require(take(rows.read(0)).values.values == first.values &&
                take(rows.read(1)).values.values == retained.values && restored.id == 3 &&
                restored.values.values == replacement.values,
            "the restored extent hides stale window bytes and reads the new tail");
}

/// Reject inadmissible profiles and extent failures before writing the file.
void reject_private_preparation(const std::filesystem::path& directory) {
    const auto simple = catalog({"CREATE TABLE fine (id BIGINT)"});
    const auto tuple = catalog({"CREATE TABLE tuple_key (a BIGINT, b BIGINT, PRIMARY KEY (a, b))"});
    const auto main = directory / "main-quota.gsdb";
    const auto wal = directory / "wal-quota.gsdb";
    auto small_main = take(paged::File::create(main, kDatabase, {.main_bytes = take(paged::main_extent(4))}));
    auto small_wal = take(paged::File::create(wal, kDatabase, {.wal_bytes = take(paged::wal_extent(4))}));
    rejects(detail::plan_catalog_additions(*small_main, simple), ErrorCode::limit,
            "the plan accounts for new descriptors and roots against the owner's main quota");
    rejects(detail::plan_catalog_additions(*small_wal, simple), ErrorCode::limit,
            "the plan accounts for frames against the owner's WAL quota");
    rejects(detail::plan_catalog_additions(*small_main, tuple), ErrorCode::unsupported,
            "tuple metadata does not authorize a durable tuple index");
    const auto out_of_memory = [&] {
        const test::AllocationFailure exhausted;
        return detail::plan_catalog_additions(*small_main, simple);
    }();
    require(!out_of_memory && out_of_memory.error().code == ErrorCode::limit &&
                out_of_memory.error().message.empty(),
            "metadata allocation rejection retains its code under sustained exhaustion");
    require(take(small_main->anchor()).generation == 0 && take(small_wal->anchor()).generation == 0 &&
                std::filesystem::file_size(main) == paged::kDataOffset &&
                std::filesystem::file_size(wal) == paged::kDataOffset,
            "private rejections leave both files at their original extent");
}

/// Compare direct DELETE accounting to independent catalog walks on either side of publication.
void direct_delete_payload_accounting(const std::filesystem::path& directory) {
    auto initial = catalog({"CREATE TABLE charges (id BIGINT NOT NULL, flag BOOLEAN, payload TEXT, "
                            "amount DECIMAL(8,2)) STORAGE ROW"});
    auto overflow = std::string(paged::kInlineTextBytes + 1, 'x');
    overflow[10] = '\0';
    const std::array<Value, 1> parameters{overflow};
    const auto insert = take(sql::parse("INSERT INTO charges VALUES (1,TRUE,?,CAST('1.20' AS DECIMAL(8,2))),"
                                        "(2,NULL,NULL,NULL),(3,FALSE,'kept',NULL)"));
    take(detail::run_statement(initial, insert, parameters));
    const auto file = take(paged::File::create(directory / "delete-accounting.gsdb", kDatabase));
    success(detail::publish_paged_catalog(*file, take(detail::plan_catalog_additions(*file, initial))));
    const auto verify = [&](std::string_view text, std::size_t count) {
        const auto before = take(detail::measure_paged_catalog(*file));
        const auto parsed = take(sql::parse(text));
        std::uint64_t affected = 0;
        auto plan = take(detail::plan_catalog_paged_delete(*file, take(file->pin_root_epoch()),
                                                           std::get<sql::Delete>(parsed), {}, affected));
        require(plan && affected == count, "the ordinary paged predicate visits the expected rows");
        const auto change = plan->direct_mutation();
        success(detail::publish_paged_catalog(*file, std::move(*plan)));
        const auto after = take(detail::measure_paged_catalog(*file));
        require(change && change->visited == before.tables.front().rows && change->removed == count &&
                    change->width == 4 && after.tables.front().rows + count == change->visited &&
                    after.cells + count * change->width == before.cells &&
                    after.bytes + change->removed_bytes == before.bytes,
                "selected logical bytes agree with the independent successor census");
    };
    verify("DELETE FROM charges WHERE id = 4", 0);
    verify("DELETE FROM charges WHERE id < 3", 2);
    verify("DELETE FROM charges", 1);
}

/// Publish the tombstone and key change together and retain the prior row graph.
void erase_and_reopen(const std::filesystem::path& directory) {
    const auto initial = catalog({"CREATE TABLE ledger (id BIGINT PRIMARY KEY, note TEXT) STORAGE ROW",
                                  "INSERT INTO ledger VALUES (-5, 'before'), (19, 'survivor')"});
    const auto path = directory / "erase.gsdb";
    const Value removed{std::int64_t{-5}};
    const Value retained{std::int64_t{19}};
    {
        const auto file = take(paged::File::open_or_create(path, kDatabase));
        auto create = take(detail::plan_catalog_additions(*file, initial));
        success(detail::publish_paged_catalog(*file, create));
        const auto old_anchor = take(file->anchor());
        const auto old_roots = take(file->root_set());
        const auto old_reader = [&file](paged::PageRef ref, paged::PageKind kind,
                                        std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        require(!take(detail::plan_catalog_primary_erase(*file, "ledger", 0)),
                "absent primary key needs no write plan");
        rejects(detail::plan_catalog_primary_erase(*file, "ledger", 0, 1), ErrorCode::corruption,
                "a native miss cannot erase the checked SQL RowId");
        rejects(detail::plan_catalog_primary_erase(*file, "ledger", -5, 2), ErrorCode::corruption,
                "the native key must name the exact checked SQL RowId");
        auto erase = take(detail::plan_catalog_primary_erase(*file, "ledger", -5));
        auto competing = take(detail::plan_catalog_primary_erase(*file, "ledger", 19));
        require(erase && competing && erase->base() == old_anchor && take(file->anchor()) == old_anchor,
                "preparation preserves the current file generation");
        success(detail::publish_paged_catalog(*file, *erase));
        rejects(detail::publish_paged_catalog(*file, *competing), ErrorCode::conflict,
                "a previously prepared erase cannot publish after the base changes");
        require(!take(detail::read_paged_primary_row(*file, "ledger", removed)), "deleted key is absent");
        const auto survivor = take(detail::read_paged_primary_row(*file, "ledger", retained));
        require(survivor && survivor->values == std::vector<Value>{retained, std::string{"survivor"}},
                "the other slot on the old record page stays readable");
        const auto old =
            take(detail::read_paged_primary_row(old_anchor, old_roots, "ledger", removed, old_reader));
        require(old && old->values == std::vector<Value>{removed, std::string{"before"}},
                "the retained generation still observes its original row and key");
        const auto once = take(detail::read_paged_catalog(*file));
        require(once.live_rows == 1 && once.tombstones == 1 && once.primary_keys == 1,
                "the durable graph agrees on its typed live rows and index");

        auto last = take(detail::plan_catalog_primary_erase(*file, "ledger", 19));
        require(last.has_value(), "remove the last key");
        success(detail::publish_paged_catalog(*file, *last));
    }

    const auto file = take(paged::File::open(path));
    const detail::PagedCatalogVisitor visitor{
        .table = [](const paged::TableDescriptor& table, const paged::SchemaDefinition&) -> Result<void> {
            require(table.row_id_high_water == 2 && table.primary_index.is_null(),
                    "erasure retains issued RowIds and empties the durable index");
            return {};
        }};
    const auto empty = take(detail::read_paged_catalog(*file, {}, visitor));
    require(empty.live_rows == 0 && empty.tombstones == 2 && empty.primary_keys == 0 &&
                !take(detail::read_paged_primary_row(*file, "ledger", retained)),
            "reopen preserves both erasures with the expected null index");
}

/// Exercise the SQL erase budget above the ordinary point reader's capped request count.
void erase_at_full_name_probe_budget(const std::filesystem::path& directory) {
    constexpr std::size_t kSuffixWidth = 3;
    const Column key_column{"id", SqlType::bigint, true, false};
    const Value key{std::int64_t{-31}};
    const auto path = directory / "shared-name-prefix.gsdb";
    const auto file = take(paged::File::open_or_create(path, kDatabase));
    std::string chosen_name;
    {
        detail::CatalogState initial;
        const std::string shared(paged::kMaxCatalogNameBytes - kSuffixWidth, 'p');
        for (std::size_t table = 0; table < detail::kMaxTables; ++table) {
            std::string name = shared;
            const auto digits = std::to_string(table);
            name.append(kSuffixWidth - digits.size(), '0');
            name += digits;
            auto& target = initial.tables[std::move(name)];
            target.columns = std::vector<Column>{key_column};
            target.delta = detail::DeltaRows(detail::DeltaRows::Format::bigints);
        }
        auto& [name, target] = *initial.tables.begin();
        chosen_name = name;
        std::array<Row, 1> rows{Row{{key}}};
        target.delta.append(rows);
        take(detail::validate_catalog(initial));
        auto create = take(detail::plan_catalog_additions(*file, initial));
        success(detail::publish_paged_catalog(*file, create));
    }

    const auto old = take(file->anchor());
    const auto ordinary = detail::read_paged_primary_row(*file, chosen_name, key);
    require(!ordinary && ordinary.error().code == ErrorCode::limit &&
                ordinary.error().message == "paged point read budget exhausted" &&
                take(file->anchor()) == old,
            "shared name prefixes exhaust the ordinary probe before any write");
    const auto erase = take(detail::plan_catalog_primary_erase(*file, chosen_name, -31, 1));
    require(erase && take(file->anchor()) == old, "SQL admission finishes the same checked point read");
    success(detail::publish_paged_catalog(*file, *erase));
    const auto summary = take(detail::read_paged_catalog(*file));
    require(summary.tables == detail::kMaxTables && summary.live_rows == 0 && summary.tombstones == 1,
            "the wide catalog survives and the original row becomes a single tombstone");
}

/// Stage a logical replacement and a placement change through the public-file writer.
void stage_sql_successors(const std::filesystem::path& directory) {
    auto candidate = catalog({"CREATE TABLE alpha (a BIGINT, b BIGINT, PRIMARY KEY (a, b))",
                              "INSERT INTO alpha VALUES (1, 2), (1, 4)",
                              "CREATE TABLE zebra (k BIGINT PRIMARY KEY) STORAGE HYBRID",
                              "INSERT INTO zebra VALUES (17), (25), (39)"});
    for (auto& [name, table] : candidate.tables) {
        static_cast<void>(name);
        success(table.row_ids.finish_recovery(0));
        success(table.row_ids.append(table.delta.size()));
        table.revision = 1;
    }
    candidate.generation = 1;
    const auto path = directory / "sql-successor.gsdb";
    const auto file = take(paged::File::create(path, kDatabase));
    rejects(detail::plan_catalog_publication(*file, candidate, {"zebra"}), ErrorCode::invalid_argument,
            "a newly added table must be in the exact write set");
    const auto initial = take(detail::plan_catalog_publication(*file, candidate, {"alpha", "zebra"}));
    success(detail::publish_paged_catalog(*file, initial));
    const auto first = take(detail::read_paged_catalog_metadata(*file));
    require(first.tables.size() == 2 && !first.tables[0].table.primary_index.is_null() &&
                !first.tables[1].table.primary_index.is_null(),
            "typed unary and BIGINT pair indexes use the same V3 root");

    take(detail::run_statement(candidate, take(sql::parse("DELETE FROM zebra WHERE k = 25")), {}));
    candidate.generation = 2;
    candidate.tables.at("zebra").revision = 2;
    const auto update = take(detail::plan_catalog_publication(*file, candidate, {"zebra"}));
    success(detail::publish_paged_catalog(*file, update));
    const auto second = take(detail::read_paged_catalog_metadata(*file));
    require(second.tables[0].descriptor == first.tables[0].descriptor &&
                second.tables[1].table_id == first.tables[1].table_id &&
                second.tables[1].table.schema == first.tables[1].table.schema &&
                second.tables[1].table.row_id_high_water == 3,
            "touched tables retain their stable schema and identity; untouched descriptors are shared");
    std::vector<std::uint64_t> rows;
    const detail::PagedCatalogVisitor visitor{
        .row = [&rows, table_id = second.tables[1].table_id](const paged::TableDescriptor& table,
                                                             std::uint64_t row, std::uint64_t,
                                                             const Row&) -> Result<void> {
            if (table.table_id == table_id) {
                rows.push_back(row);
            }
            return {};
        }};
    const detail::PagedCatalogReadLimits inspect_rows{.verify_primary_keys = false};
    require(take(detail::read_paged_catalog(*file, inspect_rows, visitor)).live_rows == 4 &&
                rows == std::vector<std::uint64_t>{1, 3},
            "deletion preserves the remaining stable RowIds and composite rows");

    auto& zebra = candidate.tables.at("zebra");
    auto segment = std::make_shared<detail::ColumnSegment>();
    segment->row_count = 2;
    segment->prepare_columns(zebra.columns);
    auto& cells = segment->build_bigint_column(0);
    cells.push_back(17);
    cells.push_back(39);
    zebra.base = std::move(segment);
    zebra.delta = detail::DeltaRows{detail::DeltaRows::Format::bigints};
    candidate.generation = 3;
    zebra.revision = candidate.generation;
    const auto original_anchor = take(file->anchor());
    const auto plan = [&] {
        return detail::plan_catalog_publication(*file, candidate, {"zebra"},
                                                detail::PagedCatalogChange::consolidation);
    };
    cells.front() = 19;
    rejects(plan(), ErrorCode::invalid_argument,
            "raw consolidation cannot retain an index for an altered key");
    cells.front() = 17;
    cells.pop_back();
    rejects(plan(), ErrorCode::invalid_argument,
            "raw consolidation rejects a malformed cell owner before access");
    cells.push_back(39);
    const auto original_ids = zebra.row_ids;
    detail::SqlRowIds other_ids;
    success(other_ids.append_recovered(2));
    success(other_ids.append_recovered(3));
    success(other_ids.finish_recovery(3));
    zebra.row_ids = std::move(other_ids);
    rejects(plan(), ErrorCode::invalid_argument,
            "raw consolidation cannot change stable RowIds at equal high water");
    zebra.row_ids = original_ids;
    require(take(file->anchor()) == original_anchor,
            "rejected raw candidates leave their predecessor unchanged");
    const auto layout = take(detail::plan_catalog_publication(*file, candidate, {"zebra"},
                                                              detail::PagedCatalogChange::consolidation));
    require(layout.page_count() > 4, "consolidation includes physical BIGINT and directory pages");
    success(detail::publish_paged_catalog(*file, layout));
    const auto third = take(detail::read_paged_catalog_metadata(*file));
    require(third.tables[1].table.consolidated_rows == 2 &&
                !third.tables[1].table.segment_manifest.is_null() &&
                third.tables[1].table.row_directory != second.tables[1].table.row_directory &&
                third.tables[1].table.primary_index == second.tables[1].table.primary_index,
            "consolidation replaces the row owner and preserves the exact index root");
}

/// A raw metadata-only consolidation must preserve exact non-key representations as well.
void raw_consolidation_exact_content(const std::filesystem::path& directory) {
    auto candidate =
        catalog({"CREATE TABLE mixed (id BIGINT PRIMARY KEY, amount DECIMAL(8,2), real_value REAL, body "
                 "TEXT) STORAGE COLUMN",
                 "INSERT INTO mixed VALUES (1, CAST('1.20' AS DECIMAL(8,2)), 0.0, 'unchanged')"});
    auto& table = candidate.tables.at("mixed");
    success(table.row_ids.finish_recovery(0));
    success(table.row_ids.append(table.delta.size()));
    candidate.generation = 1;
    table.revision = 1;
    const auto file = take(paged::File::create(directory / "raw-consolidation-exact.gsdb", kDatabase));
    success(detail::publish_paged_catalog(
        *file, take(detail::plan_catalog_publication(*file, candidate, {"mixed"}))));
    const auto original_anchor = take(file->anchor());
    const auto before = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
    auto segment = std::make_shared<detail::ColumnSegment>();
    segment->row_count = table.delta.size();
    segment->prepare_columns(table.columns);
    segment->build_bigint_column(0).push_back(std::get<std::int64_t>(table.delta[0][0]));
    for (std::size_t column = 1; column < table.columns.size(); ++column) {
        segment->columns[column].push_back(table.delta[0][column]);
    }
    table.base = segment;
    table.delta = {};
    candidate.generation = 2;
    table.revision = 2;
    const auto plan = [&] {
        return detail::plan_catalog_publication(*file, candidate, {"mixed"},
                                                detail::PagedCatalogChange::consolidation);
    };
    auto& amount = segment->columns[1].front();
    const auto original_amount = amount;
    amount = Value{take(Decimal::from_parts(12, 1))};
    require(amount == original_amount, "numeric DECIMAL equality can hide a changed physical scale");
    rejects(plan(), ErrorCode::invalid_argument, "raw consolidation rejects a different DECIMAL scale");
    amount = original_amount;
    auto& real = segment->columns[2].front();
    const auto original_real = real;
    real = Value{-std::get<double>(real)};
    require(real == original_real, "REAL numeric equality can hide the sign of zero");
    rejects(plan(), ErrorCode::invalid_argument, "raw consolidation rejects a changed REAL representation");
    real = original_real;
    auto& body = segment->columns[3].front();
    const auto original_body = body;
    body = Value{std::string("changed")};
    rejects(plan(), ErrorCode::invalid_argument, "raw consolidation rejects an altered non-key row payload");
    body = original_body;
    require(take(file->anchor()) == original_anchor, "no rejected raw row image can advance publication");
    success(detail::publish_paged_catalog(*file, take(plan())));
    const auto after = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
    require(
        after.row_directory == before.row_directory && after.primary_index == before.primary_index &&
            after.consolidated_rows == 1 && after.segment_manifest.is_null() &&
            after.data_revision() > before.data_revision(),
        "exact raw metadata-only placement retains its graph and conservatively advances logical authority");
}

/// Exact SQL point deletion chooses the tombstone publisher without copying survivors.
void erase_through_public_sql(const std::filesystem::path& directory) {
    const auto path = directory / "sql-point-erase.gsdb";
    {
        const auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, rev BIGINT) STORAGE ROW"));
        take(database.execute("CREATE TABLE independent (n BIGINT)"));
        take(database.execute("INSERT INTO ledger VALUES (3, 10), (7, 20), (12, 30)"));
        auto prior = take(database.begin_transaction());
        auto deletion = take(database.begin_transaction());
        require(take(deletion.execute("DELETE FROM ledger WHERE id = 7")).affected_rows == 1,
                "SQL prepares one exact primary deletion");
        require(take(deletion.query("SELECT id FROM ledger")).rows.size() == 2,
                "a private query sees the erase without losing its durable witness");
        take(database.execute("INSERT INTO independent VALUES (1)"));
        success(deletion.commit());
        require(take(prior.query("SELECT id FROM ledger WHERE id = 7")).rows.size() == 1,
                "the pinned SQL catalog observes its original row");
    }

    {
        const auto file = take(paged::File::open(path));
        const auto stats = take(detail::read_paged_catalog(*file));
        require(stats.live_rows == 3 && stats.primary_keys == 2 && stats.tombstones == 1,
                "a disjoint rebase commits the native tombstone and surviving keys");
    }
    const auto reopened = take(Database::open(path));
    require(take(reopened.query("SELECT id FROM ledger WHERE id = 7")).rows.empty(),
            "public reopen sees the native deletion");
    require(take(reopened.execute("INSERT INTO ledger VALUES (7, 50)")).affected_rows == 1,
            "the erased key can be reissued to a fresh RowId after reopen");
}

/// Directory leaves cross record-page boundaries and advance through disjoint RowId runs.
void packed_directory_runs(const std::filesystem::path& directory) {
    auto candidate = catalog({"CREATE TABLE packed (ordinal BIGINT NOT NULL, payload TEXT) STORAGE ROW"});
    constexpr auto leaf = paged::kMaxRowDirectoryLeafEntries;
    constexpr auto rows = 2 * leaf + 5;
    constexpr auto normal_bytes = std::size_t{33};
    constexpr auto record_bytes = 8 + 9 + 5 + normal_bytes;
    constexpr auto slots = (paged::kPagePayloadBytes - paged::kRelativeRowPageHeaderBytes) /
                           (paged::kRelativeRowPageSlotBytes + record_bytes);
    constexpr auto overflow = slots + 5;
    const std::string normal(normal_bytes, 'a');
    const std::string large(paged::kInlineTextBytes + 1, 'b');
    std::string insert = "INSERT INTO packed VALUES ";
    std::vector<Value> values;
    values.reserve(2 * rows);
    auto& table = candidate.tables.at("packed");
    for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
        insert += ordinal == 0 ? "(?, ?)" : ", (?, ?)";
        values.emplace_back(static_cast<std::int64_t>(ordinal));
        values.emplace_back(ordinal == overflow ? large : normal);
        success(table.row_ids.append_recovered(2 * ordinal + 1));
    }
    constexpr auto high_water = 2 * rows + 1;
    success(table.row_ids.finish_recovery(high_water));
    take(detail::run_statement(candidate, take(sql::parse(insert)), values));
    const auto file = take(paged::File::create(directory / "packed-directory.gsdb", kDatabase));
    const auto plan = take(detail::plan_catalog_additions(*file, candidate));
    success(detail::publish_paged_catalog(*file, plan));
    const auto definition = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
    const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        return file->read_page(ref, kind, bytes);
    };
    const auto location = [&](std::size_t ordinal) {
        const auto row = take(paged::lookup_row_directory(definition.row_directory, kDatabase,
                                                          definition.table_id, 2 * ordinal + 1, read));
        require(row.has_value(), "a live sparse identity reaches its durable slot");
        return std::get<paged::RowRecordLocation>(row->location);
    };
    require(location(slots).page.id > location(0).page.id + 1,
            "overflow creates a physical gap between the first and second record pages");
    const auto end_of_leaf = location(leaf - 1);
    const auto start_of_leaf = location(leaf);
    require(end_of_leaf.page == start_of_leaf.page && start_of_leaf.slot == end_of_leaf.slot + 1,
            "directory leaf boundary retains a record page and advances its local slot");
    std::size_t ordinal = 0;
    const detail::PagedCatalogVisitor visitor{.row = [&](const paged::TableDescriptor& observed,
                                                         std::uint64_t id, std::uint64_t version,
                                                         const Row& row) -> Result<void> {
        require(observed.row_id_high_water == high_water && id == 2 * ordinal + 1 &&
                    version == plan.target().generation && row.values[0] == values[2 * ordinal] &&
                    row.values[1] == values[2 * ordinal + 1],
                "every page, slot, stable identity and exact payload agree in encounter order");
        ++ordinal;
        return {};
    }};
    require(take(detail::read_paged_catalog(*file, {}, visitor)).live_rows == rows && ordinal == rows,
            "the final partial leaf consumes exactly its remaining identities");
}

/// A checked wide RowId gap either converts private geometry or flushes a complete relative prefix.
void relative_record_runs(const std::filesystem::path& directory) {
    constexpr auto record_bytes = 8 + 2 * paged::kInlineBigintCellBytes;
    constexpr auto relative_slots = (paged::kPagePayloadBytes - paged::kRelativeRowPageHeaderBytes) /
                                    (paged::kRelativeRowPageSlotBytes + record_bytes);
    constexpr auto ordinary_slots =
        (paged::kPagePayloadBytes - paged::kRowPageHeaderBytes) / (paged::kRowPageSlotBytes + record_bytes);
    static_assert(relative_slots - 1 > ordinary_slots);
    for (const auto prefix : {std::size_t{2}, relative_slots - 1}) {
        auto candidate =
            catalog({"CREATE TABLE relative_rows (a BIGINT NOT NULL,b BIGINT NOT NULL) STORAGE ROW"});
        constexpr auto distant = std::uint64_t{1} + std::numeric_limits<std::uint16_t>::max() + 1;
        const auto count = prefix + 2;
        auto& table = candidate.tables.at("relative_rows");
        std::string insert = "INSERT INTO relative_rows VALUES ";
        std::vector<Value> values;
        std::vector<std::uint64_t> ids;
        values.reserve(count * 2);
        ids.reserve(count);
        for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
            const auto id = ordinal < prefix ? ordinal + 1 : distant + ordinal - prefix;
            ids.push_back(id);
            success(table.row_ids.append_recovered(id));
            insert += ordinal == 0 ? "(?,?)" : ",(?,?)";
            values.emplace_back(static_cast<std::int64_t>(ordinal));
            values.emplace_back(-static_cast<std::int64_t>(ordinal));
        }
        success(table.row_ids.finish_recovery(ids.back()));
        take(detail::run_statement(candidate, take(sql::parse(insert)), values));
        const auto path = directory / ("relative-" + std::to_string(prefix) + ".gsdb");
        const auto file = take(paged::File::create(path, kDatabase));
        const auto plan = take(detail::plan_catalog_additions(*file, candidate));
        success(detail::publish_paged_catalog(*file, plan));
        const auto definition = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto location = [&](std::uint64_t id) {
            const auto entry = take(paged::lookup_row_directory(definition.row_directory, kDatabase,
                                                                definition.table_id, id, read));
            require(entry.has_value(), "relative or sparse identity retains its checked locator");
            return std::get<paged::RowRecordLocation>(entry->location);
        };
        const auto first = location(ids.front());
        const auto next = location(distant);
        paged::PageImage image;
        success(read(first.page, paged::PageKind::row, image));
        const auto first_slots =
            take(paged::RowPageView::open(image, first.page, kDatabase, definition.table_id,
                                          definition.schema_version))
                .size();
        if (prefix == 2) {
            require(first.page == next.page && next.slot == 3 && first_slots == count &&
                        image[paged::kPageHeaderBytes + 6] == std::byte{0},
                    "a short relative prefix converts to the ordinary full-identity geometry");
        } else {
            require(first.page != next.page && next.slot == 1 && first_slots == prefix &&
                        image[paged::kPageHeaderBytes + 6] == std::byte{1},
                    "a prefix that cannot fit ordinary geometry flushes as a complete relative page");
            success(read(next.page, paged::PageKind::row, image));
            const auto tail = take(paged::RowPageView::open(image, next.page, kDatabase, definition.table_id,
                                                            definition.schema_version));
            require(tail.size() == 2 && tail.record(1)->row_id == distant &&
                        image[paged::kPageHeaderBytes + 6] == std::byte{1},
                    "the next page safely binds its own absolute RowId base");
        }
        std::size_t ordinal = 0;
        const detail::PagedCatalogVisitor visitor{.row = [&](const paged::TableDescriptor&, std::uint64_t id,
                                                             std::uint64_t version,
                                                             const Row& row) -> Result<void> {
            require(ordinal < count && id == ids[ordinal] && version == plan.target().generation &&
                        row.values == std::vector<Value>{values[2 * ordinal], values[2 * ordinal + 1]},
                    "every sparse or relative row retains exact values, identity and version in order");
            ++ordinal;
            return {};
        }};
        require(take(detail::read_paged_catalog(*file, {}, visitor)).live_rows == count && ordinal == count,
                "the complete mixed record geometry agrees with the directory traversal");
    }
}

/// Reuse exactly one fully checked dense record sequence across a leaf boundary and its lookahead.
void dense_leaf_transfer(const std::filesystem::path& directory, StorageMode layout) {
    constexpr auto leaf = paged::kMaxBigintPrimaryIndexLeafEntries;
    constexpr auto count = 2 * leaf + 1;
    const auto first = layout == StorageMode::column
                           ? std::numeric_limits<std::int64_t>::min()
                           : std::numeric_limits<std::int64_t>::max() - static_cast<std::int64_t>(count - 1);
    const auto values = [first](std::size_t ordinal) {
        return Row{{-7, first + static_cast<std::int64_t>(ordinal)}};
    };
    const std::array columns{Column{"payload", SqlType::bigint, false, false},
                             Column{"id", SqlType::bigint, true, false}};
    detail::PagedTableBuffer rows(columns.size());
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        success(rows.append(ordinal + 9, values(ordinal)));
    }
    const auto path =
        directory / (layout == StorageMode::column ? "dense-index-column.gsdb" : "dense-index-row.gsdb");
    const auto control = path.string() + ".control";
    detail::PagedTableWrite write{.name = "dense",
                                  .columns = columns,
                                  .primary_key_columns = {},
                                  .storage = layout,
                                  .row_id_high_water = count + 8,
                                  .consolidated_rows = layout == StorageMode::column ? count : 0,
                                  .row_count = count,
                                  .read = {},
                                  .read_key_ordinal = {},
                                  .private_rows = &rows};
    for (const bool typed : {true, false}) {
        auto file =
            take(paged::File::open_or_create(typed ? path : std::filesystem::path(control), kDatabase));
        const auto base = take(file->pin_root_epoch());
        if (!typed) {
            write.private_rows = nullptr;
            write.read = [&](std::size_t ordinal) -> Result<detail::PagedWriteRow> {
                return detail::PagedWriteRow{ordinal + 9, values(ordinal)};
            };
        }
        const auto plan = [&] {
            return detail::plan_paged_table_replacements(*file, *base, std::span{&write, 1});
        };
        for (const auto code : {ErrorCode::io, ErrorCode::corruption, ErrorCode::limit}) {
            std::size_t calls = 0;
            write.read_key_ordinal = [&](std::size_t sorted) -> Result<std::size_t> {
                require(calls++ == sorted, "each sorted ordinal is reached once in order");
                if (sorted == leaf) {
                    if (code == ErrorCode::io) {
                        return std::unexpected(Error{code, "lookahead ordinal failed"});
                    }
                    return code == ErrorCode::limit ? count : sorted - 1;
                }
                return sorted;
            };
            auto rejected = plan();
            rejects(rejected, code == ErrorCode::io ? ErrorCode::io : ErrorCode::corruption,
                    "an invalid lookahead stops before the next leaf");
            require(calls == leaf + 1 && take(file->anchor()) == base->anchor(),
                    "a failed leaf leaves the original generation authoritative");
            const auto expected = code == ErrorCode::io      ? "lookahead ordinal failed"
                                  : code == ErrorCode::limit ? "paged replacement key ordinal exceeds rows"
                                                             : "paged replacement keys are not increasing";
            require(rejected.error().message == expected, "both leaf routes preserve the first diagnostic");
        }
        write.read_key_ordinal = [](std::size_t sorted) -> Result<std::size_t> { return sorted; };
        const auto accepted = take(plan());
        require(accepted.constructions().front().has_value() == typed,
                "only the immutable owner proves density");
        success(detail::publish_paged_catalog(*file, accepted));
    }
    std::ifstream ordinary(control, std::ios::binary);
    std::ifstream candidate(path, std::ios::binary);
    require(ordinary.good() && candidate.good() &&
                std::equal(std::istreambuf_iterator<char>(ordinary), {},
                           std::istreambuf_iterator<char>(candidate), {}),
            "typed unary index leaves and fences preserve every canonical byte at signed extremes");
}

/// A completed dense native construction supplies only its exact registered table extent.
void checked_dense_construction(const std::filesystem::path& directory, StorageMode layout) {
    constexpr auto count = std::max(std::size_t{480}, paged::kMaxRowDirectoryLeafEntries + 2);
    constexpr std::uint64_t first_id = 20;
    constexpr std::int64_t first_key = -400;
    constexpr auto high_water = first_id + count - 1;
    const std::array columns{Column{"payload", SqlType::bigint, false, false},
                             Column{"id", SqlType::bigint, true, false},
                             Column{"tail", SqlType::bigint, false, false}};
    const auto values = [](std::size_t ordinal) {
        return Row{{std::numeric_limits<std::int64_t>::min(), first_key + static_cast<std::int64_t>(ordinal),
                    std::numeric_limits<std::int64_t>::max()}};
    };
    detail::PagedTableBuffer dense(columns.size());
    detail::PagedTableBuffer gap(columns.size());
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        auto row = values(ordinal);
        success(dense.append(first_id + ordinal, row));
        if (ordinal >= count / 2) {
            ++std::get<std::int64_t>(row.values[1]);
        }
        success(gap.append(first_id + ordinal, row));
    }
    const auto path =
        directory / (layout == StorageMode::column ? "dense-proof-column.gsdb" : "dense-proof-row.gsdb");
    detail::PagedTableBindingCache bindings;
    const auto boundary = layout == StorageMode::column ? storage::detail::kBigintColumnBlockRows
                                                        : paged::kMaxRowDirectoryLeafEntries;
    const auto boundary_key = first_key + static_cast<std::int64_t>(boundary);
    const detail::PagedTableCursor::DenseBigintRange range{1, boundary_key - 1, boundary_key};
    const auto expected = detail::PagedTableCursor::ConstructedRange{count, boundary - 1, boundary + 1};
    detail::PagedTableWrite write{
        .name = "dense",
        .columns = columns,
        .primary_key_columns = {},
        .storage = layout,
        .row_id_high_water = high_water,
        .consolidated_rows = layout == StorageMode::column ? count : 0,
        .row_count = count,
        .read = {},
        .read_key_ordinal = [](std::size_t ordinal) -> Result<std::size_t> { return ordinal; },
        .private_rows = &dense};
    {
        const auto file = take(paged::File::open_or_create(path, kDatabase));
        const auto base = take(file->pin_root_epoch());
        const auto plan = take(detail::plan_paged_table_replacements(*file, *base, std::span{&write, 1}));
        require(plan.constructions().front().has_value(),
                "the full exact dense owner supplies a construction");
        success(detail::publish_paged_catalog(*file, plan, &bindings));
        const auto epoch = take(file->pin_root_epoch());
        auto direct = take(detail::PagedTableCursor::open(epoch, "dense", *file, {}, &bindings));
        require(direct.terminal_constructed_count() == count,
                "the full construction establishes the terminal count before a scan");
        auto terminal = take(detail::PagedTableCursor::open(epoch, "dense", *file, {}, &bindings));
        detail::PagedScalarSelectCache select_cache;
        const auto count_statement = std::get<sql::Select>(take(sql::parse("SELECT COUNT(*) FROM dense")));
        const auto scalar =
            take(detail::run_paged_select(terminal, count_statement, {}, *epoch, select_cache));
        require(
            scalar.rows.size() == 1 &&
                scalar.rows.front().values == std::vector<Value>{static_cast<std::int64_t>(count)} &&
                terminal.terminal_constructed_count() == count,
            "the actual terminal SQL count consumes its proof without preparing or walking a row decoder");
        auto counted = take(detail::PagedTableCursor::open(epoch, "dense", *file, {}, &bindings));
        require(take(counted.count()) == count && !counted.terminal_constructed_count(),
                "the ordinary count agrees and ended cursors cannot use the terminal proof");
        success(counted.rewind());
        require(!counted.terminal_constructed_count() && take(counted.count()) == count,
                "a replay keeps the original directory accounting");
        require(direct.constructed_range(range) == expected,
                "the acknowledged construction admits a short interval");
        const auto selected = direct.read_constructed_range(range, expected);
        require(selected && selected->size() == expected.end - expected.begin,
                "the selected rows cross checked leaf or segment boundaries");
        for (std::size_t ordinal = expected.begin; ordinal < expected.end; ++ordinal) {
            require(std::ranges::equal(selected->row(ordinal - expected.begin), values(ordinal).values, {},
                                       std::identity{},
                                       [](const Value& cell) { return std::get<std::int64_t>(cell); }),
                    "direct coordinates return exact signed cells in encounter order");
        }
        const detail::PagedTableCursor::DenseBigintRange denser{
            1, first_key, first_key + static_cast<std::int64_t>(count / 4)};
        const detail::PagedTableCursor::DenseBigintRange admitted_fraction{1, first_key, denser.upper - 1};
        const auto quarter = direct.constructed_range(admitted_fraction);
        require(quarter && quarter->end - quarter->begin == count / 4,
                "the selected extent exactly one quarter of the source is admitted");
        require(!direct.constructed_range(denser),
                "an intersection greater than one quarter exceeds the direct cost allowance");
        constexpr auto beyond = first_key + static_cast<std::int64_t>(count);
        const detail::PagedTableCursor::DenseBigintRange outside{1, beyond, beyond + 1};
        const auto empty = direct.constructed_range(outside);
        require(empty && empty->live == count && empty->begin == empty->end,
                "an empty interval retains the complete live count");
        const auto empty_rows = direct.read_constructed_range(outside, *empty);
        require(empty_rows && empty_rows->size() == 0, "the disjoint construction interval has no data rows");
        const auto ordinary = take(direct.next());
        require(ordinary && ordinary->values == values(0).values,
                "speculation leaves the original checked cursor fresh");
        const std::array short_limits{detail::PagedTableReadLimits{.max_page_reads = 32},
                                      detail::PagedTableReadLimits{.max_row_visits = count - 1},
                                      detail::PagedTableReadLimits{.row_bytes = 26}};
        for (const auto& limits : short_limits) {
            auto limited = take(detail::PagedTableCursor::open(epoch, "dense", *file, limits, &bindings));
            require(!limited.constructed_range(range),
                    "a short ordinary allowance cannot use construction proof");
        }
        auto short_pages =
            take(detail::PagedTableCursor::open(epoch, "dense", *file, short_limits[0], &bindings));
        require(!short_pages.terminal_constructed_count(), "terminal count admits its directory bound");
        auto short_visits =
            take(detail::PagedTableCursor::open(epoch, "dense", *file, short_limits[1], &bindings));
        require(!short_visits.terminal_constructed_count(), "terminal count admits every locator visit");
        rejects(short_visits.count(), ErrorCode::limit, "a declined proof retains the ordinary visit error");
        auto short_sql =
            take(detail::PagedTableCursor::open(epoch, "dense", *file, short_limits[1], &bindings));
        rejects(detail::run_paged_select(short_sql, count_statement, {}, *epoch, select_cache),
                ErrorCode::limit, "the retained SQL count cannot bypass a tighter locator allowance");
        auto short_payload =
            take(detail::PagedTableCursor::open(epoch, "dense", *file, short_limits[2], &bindings));
        require(short_payload.terminal_constructed_count() == count,
                "count construction has no row-payload byte requirement");
        const auto callback = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_snapshot_page(*epoch, ref, kind, bytes);
        };
        auto unregistered = take(detail::PagedTableCursor::open(epoch, "dense", callback));
        require(!unregistered.constructed_range(range),
                "callback readers cannot use native construction proof");
        require(!unregistered.terminal_constructed_count(),
                "callback counts cannot reuse native publication");
        const auto callback_scalar =
            take(detail::run_paged_select(unregistered, count_statement, {}, *epoch, select_cache));
        require(callback_scalar.rows.size() == 1 &&
                    callback_scalar.rows.front().values == scalar.rows.front().values,
                "callback SQL obtains the same checked count");
        rejects(unregistered.count(), ErrorCode::invalid_argument,
                "callback SQL must walk the directory even with a matching retained count cache");
    }
    const auto file = take(paged::File::open(path));
    const auto reopened = take(file->pin_root_epoch());
    const auto ordinary = take(detail::PagedTableCursor::open(reopened, "dense", *file, {}, &bindings));
    require(!ordinary.constructed_range(range), "reopen cannot inherit the prior registered construction");
    require(!ordinary.terminal_constructed_count(), "reopen cannot inherit the prior terminal count proof");

    using Step = detail::PagedTableCursor::DenseBigintStep;
    const detail::PagedTableCursor::DenseBigintRange first_window{1, first_key, first_key + 1};
    std::array<std::int64_t, columns.size()> projected{};
    auto partial = take(detail::PagedTableCursor::open(reopened, "dense", *file, {}, &bindings));
    require(take(partial.next_dense_bigints(projected, first_window)) == Step::selected,
            "a partial observation reaches one complete checked row");
    auto still_unproved = take(detail::PagedTableCursor::open(reopened, "dense", *file, {}, &bindings));
    require(!still_unproved.constructed_range(range), "a partial scan retains no complete range proof");

    std::uint64_t full_reads = 0;
    const auto callback = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        ++full_reads;
        return file->read_snapshot_page(*reopened, ref, kind, bytes);
    };
    const auto complete = [&](detail::PagedTableCursor& cursor) {
        for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
            const auto step = take(cursor.next_dense_bigints(projected, first_window));
            require(step == (ordinal < 2 ? Step::selected : Step::outside) &&
                        projected[1] == first_key + static_cast<std::int64_t>(ordinal),
                    "the full observing scan checks every key in encounter order");
            if (step == Step::selected) {
                require(projected[0] == std::numeric_limits<std::int64_t>::min() &&
                            projected[2] == std::numeric_limits<std::int64_t>::max(),
                        "selected cells retain exact signed extremes");
            }
        }
        require(take(cursor.next_dense_bigints(projected, first_window)) == Step::end,
                "the observation reaches the ordinary terminal locator checks");
    };
    auto measured = take(detail::PagedTableCursor::open(reopened, "dense", callback));
    complete(measured);
    require(!still_unproved.constructed_range(range), "a complete callback scan retains no native proof");
    const detail::PagedTableReadLimits exact_limits{.max_page_reads = full_reads,
                                                    .max_row_visits = count + 1,
                                                    .row_bytes =
                                                        columns.size() * paged::kInlineBigintCellBytes};
    auto fewer_pages = exact_limits;
    --fewer_pages.max_page_reads;
    auto cut = take(detail::PagedTableCursor::open(reopened, "dense", *file, fewer_pages, &bindings));
    for (std::size_t visited = 0; visited <= count; ++visited) {
        const auto step = cut.next_dense_bigints(projected, first_window);
        if (!step) {
            require(step.error().code == ErrorCode::limit,
                    "the observing pass reaches its page budget failure");
            break;
        }
        require(*step != Step::end && visited != count,
                "a short page allowance cannot complete the observation");
    }
    require(!still_unproved.constructed_range(range), "a failed observation retains no complete range proof");
    auto learner = take(detail::PagedTableCursor::open(reopened, "dense", *file, exact_limits, &bindings));
    complete(learner);
    require(!learner.constructed_range(range), "an ended observing cursor cannot use its retained proof");
    const auto learned =
        take(detail::PagedTableCursor::open(reopened, "dense", *file, exact_limits, &bindings));
    require(learned.constructed_range(range) == expected && !learned.terminal_constructed_count(),
            "the exact reopened binding learns a different short interval but no canonical count");
    const auto learned_rows = learned.read_constructed_range(range, expected);
    require(learned_rows && learned_rows->size() == expected.end - expected.begin,
            "learned coordinates seek across the checked boundary");
    for (std::size_t ordinal = expected.begin; ordinal < expected.end; ++ordinal) {
        require(std::ranges::equal(learned_rows->row(ordinal - expected.begin), values(ordinal).values, {},
                                   std::identity{},
                                   [](const Value& cell) { return std::get<std::int64_t>(cell); }),
                "a different learned interval returns the exact selected cells");
    }
    auto fewer_visits = exact_limits;
    --fewer_visits.max_row_visits;
    auto fewer_bytes = exact_limits;
    --fewer_bytes.row_bytes;
    for (const auto& limits : {fewer_pages, fewer_visits, fewer_bytes}) {
        const auto restricted =
            take(detail::PagedTableCursor::open(reopened, "dense", *file, limits, &bindings));
        require(!restricted.constructed_range(range),
                "an observed extent needs the retained full-scan allowances");
    }

    // The projected observation has independent authority from the previous full-range scan.
    detail::PagedTableBindingCache projected_bindings;
    constexpr std::array<std::size_t, 2> lanes{1, 2};
    constexpr std::array<std::size_t, 1> key_lane{1};
    constexpr std::array<std::size_t, 2> uncovered{0, 1};
    const auto fresh_projection = [&](const detail::PagedTableReadLimits& limits =
                                          detail::PagedTableReadLimits{}) {
        return take(detail::PagedTableCursor::open(reopened, "dense", *file, limits, &projected_bindings));
    };
    const auto observe = [&](detail::PagedTableCursor& cursor) {
        success(cursor.prepare_projected_bigints(
            lanes, detail::PagedTableCursor::BigintProjection::include_row_records));
        cursor.observe_projected_bigint_order(1);
    };
    {
        auto partial_projection = fresh_projection(exact_limits);
        observe(partial_projection);
        require(take(partial_projection.next_projected_bigints()).has_value(),
                "one projected row cannot establish a full source extent");
    }
    require(!fresh_projection().constructed_range(range, lanes),
            "an incomplete projected scan publishes no reusable coordinates");
    auto projected_learner = fresh_projection(exact_limits);
    observe(projected_learner);
    Row projected_row;
    std::size_t projected_count = 0;
    while (take(projected_learner.next_projected_bigints_into(projected_row))) {
        require(projected_row.values ==
                    std::vector<Value>{Value{first_key + static_cast<std::int64_t>(projected_count)},
                                       Value{std::numeric_limits<std::int64_t>::max()}},
                "the ordinary projected learner checks only its admitted original lanes");
        ++projected_count;
    }
    require(projected_count == count, "the projected learner reaches the complete checked source end");
    const auto projected_proof = fresh_projection(exact_limits);
    require(projected_proof.constructed_range(range, lanes) == expected &&
                projected_proof.constructed_range(range, key_lane) == expected &&
                !projected_proof.constructed_range(range, uncovered) &&
                !projected_proof.constructed_range(range),
            "the observed interval admits exactly its covered projections, including a subset");
    require(!projected_proof.read_constructed_range(range, expected, uncovered),
            "direct reading cannot widen the witnessed projected lanes");
    const auto projected_cells = projected_proof.read_constructed_range(range, expected, lanes);
    const auto key_cells = projected_proof.read_constructed_range(range, expected, key_lane);
    require(projected_cells && projected_cells->width == lanes.size() && projected_cells->size() == 2 &&
                key_cells && key_cells->width == 1 && key_cells->size() == 2,
            "compact selected rectangles retain exact covered lane counts");
    for (std::size_t ordinal = expected.begin; ordinal < expected.end; ++ordinal) {
        const auto cells = projected_cells->row(ordinal - expected.begin);
        require(cells.front() == first_key + static_cast<std::int64_t>(ordinal) &&
                    cells.back() == std::numeric_limits<std::int64_t>::max() &&
                    key_cells->row(ordinal - expected.begin).front() == cells.front(),
                "each selected rectangle retains the exact original ordinal and primary witness");
    }
    auto prepared_proof = fresh_projection(exact_limits);
    observe(prepared_proof);
    require(prepared_proof.constructed_range(range) == expected &&
                !prepared_proof.constructed_range(range, key_lane),
            "an already prepared cursor retains its exact projected lane set");
    require(prepared_proof.read_constructed_range(range, expected).has_value() &&
                take(prepared_proof.next_projected_bigints_into(projected_row)) &&
                projected_row.values.front() == Value{first_key},
            "successful speculation leaves the ordinary prepared cursor fresh");
    require(!fresh_projection(fewer_visits).constructed_range(range, lanes) &&
                !fresh_projection(fewer_bytes).constructed_range(range, lanes),
            "a projected observation still admits the incumbent complete source allowances");

    write.private_rows = &gap;
    const auto changed = take(detail::plan_paged_table_replacements(*file, *reopened, std::span{&write, 1}));
    require(
        std::ranges::none_of(changed.constructions(), [](const auto& entry) { return entry.has_value(); }),
        "a monotone gap cannot establish dense arithmetic identity");
    success(detail::publish_paged_catalog(*file, changed, &bindings));
    const auto successor = take(file->pin_root_epoch());
    const auto checked = take(detail::PagedTableCursor::open(successor, "dense", *file, {}, &bindings));
    require(!checked.constructed_range(range), "a successor whose keys have a gap keeps the ordinary route");
    require(!checked.terminal_constructed_count(),
            "a successor without construction needs the ordinary count");
    auto gap_scan = take(detail::PagedTableCursor::open(successor, "dense", *file, {}, &bindings));
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        require(take(gap_scan.next_dense_bigints(projected, first_window)) != Step::end,
                "the gapped successor remains a complete ordinary source");
    }
    require(take(gap_scan.next_dense_bigints(projected, first_window)) == Step::end,
            "a gap does not change ordinary terminal semantics");
    const auto still_gapped = take(detail::PagedTableCursor::open(successor, "dense", *file, {}, &bindings));
    require(!still_gapped.constructed_range(range),
            "observing a complete monotone gap cannot prove dense identity");
    const auto projected_successor =
        take(detail::PagedTableCursor::open(successor, "dense", *file, {}, &projected_bindings));
    require(!projected_successor.constructed_range(range, lanes) &&
                fresh_projection(exact_limits).constructed_range(range, lanes) == expected,
            "changed and pinned owners keep separate projected observations");
}

/// A durable hybrid root uses segment locations and packed delta records in encounter order.
void hybrid_segment_and_record_pages(const std::filesystem::path& directory) {
    constexpr std::size_t width = 2;
    constexpr std::size_t record_bytes = 8 + 9 * width;
    constexpr auto slots = (paged::kPagePayloadBytes - paged::kRelativeRowPageHeaderBytes) /
                           (paged::kRelativeRowPageSlotBytes + record_bytes);
    constexpr auto prefix = slots / 2;
    constexpr auto rows = prefix + slots + 1;
    auto candidate = catalog({"CREATE TABLE ledger (a BIGINT NOT NULL, b BIGINT NOT NULL) STORAGE HYBRID"});
    candidate.generation = 1;
    auto& table = candidate.tables.at("ledger");
    auto segment = std::make_shared<detail::ColumnSegment>();
    segment->row_count = prefix;
    segment->prepare_columns(table.columns);
    table.delta = detail::DeltaRows{detail::DeltaRows::Format::bigints};
    for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
        const auto value = static_cast<std::int64_t>(ordinal + 1);
        if (ordinal < prefix) {
            segment->build_bigint_column(0).push_back(value);
            segment->build_bigint_column(1).push_back(-value);
        } else {
            auto cells = table.delta.append_bigints_row(width);
            cells[0] = value;
            cells[1] = -value;
        }
    }
    table.base = std::move(segment);
    success(table.row_ids.finish_recovery(0));
    success(table.row_ids.append(rows));

    const auto path = directory / "hybrid-segment-and-records.gsdb";
    const auto file = take(paged::File::create(path, kDatabase));
    const auto plan = take(detail::plan_catalog_publication(*file, candidate, {"ledger"}));
    success(detail::publish_paged_catalog(*file, plan));
    const auto definition = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
    const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        return file->read_page(ref, kind, bytes);
    };
    const auto location = [&](std::uint64_t id) {
        const auto row = take(
            paged::lookup_row_directory(definition.row_directory, kDatabase, definition.table_id, id, read));
        require(row.has_value(), "durable directory contains the checked row placement");
        return row->location;
    };
    const auto end_of_prefix = location(prefix);
    const auto first_delta = std::get<paged::RowRecordLocation>(location(prefix + 1));
    const auto tail = std::get<paged::RowRecordLocation>(location(rows));
    require(!definition.segment_manifest.is_null() &&
                std::get<paged::SegmentRowLocation>(end_of_prefix).ordinal == prefix - 1 &&
                first_delta.slot == 1 && tail.page.id == first_delta.page.id + 1 && tail.slot == 1,
            "the consolidated prefix has its own pages and the row delta has a bounded tail");
    std::uint64_t visited = 0;
    const detail::PagedCatalogVisitor visitor{.row = [&](const paged::TableDescriptor& observed,
                                                         std::uint64_t id, std::uint64_t version,
                                                         const Row& row) -> Result<void> {
        ++visited;
        const auto value = static_cast<std::int64_t>(visited);
        require(observed.consolidated_rows == prefix && id == visited && version == 1 &&
                    row.values == std::vector<Value>{value, -value},
                "recycled scratch and moved owners preserve every exact cell in encounter order");
        return {};
    }};
    require(take(detail::read_paged_catalog(*file, {}, visitor)).live_rows == rows && visited == rows,
            "the complete mixed row sequence survives publication");

    const auto limited_path = directory / "shared-row-scratch-limited.gsdb";
    const auto limited = take(paged::File::create(
        limited_path, kDatabase, {.main_bytes = take(paged::main_extent(plan.page_count() - 1))}));
    rejects(detail::plan_catalog_publication(*limited, candidate, {"ledger"}), ErrorCode::limit,
            "an exact frame shortage rejects before any after-image publishes");
    require(take(limited->anchor()).generation == 0 &&
                std::filesystem::file_size(limited_path) == paged::kDataOffset,
            "a rejected scratch plan leaves the durable owner unchanged");
}

/// Check full leaves, signed extremes and permutation fallback against stable physical rows.
void packed_primary_index_order(const std::filesystem::path& directory, bool inverted) {
    auto candidate = catalog({"CREATE TABLE keyed (n BIGINT NOT NULL, id BIGINT PRIMARY KEY) STORAGE ROW"});
    constexpr auto leaf = paged::kMaxBigintPrimaryIndexLeafEntries;
    constexpr auto rows = leaf + 9;
    const auto key_at = [inverted](std::size_t ordinal) -> std::int64_t {
        const auto rank = inverted && ordinal < 2 ? 1 - ordinal : ordinal;
        if (rank == 0) {
            return std::numeric_limits<std::int64_t>::min();
        }
        if (rank == rows - 1) {
            return std::numeric_limits<std::int64_t>::max();
        }
        return static_cast<std::int64_t>(rank) - 500;
    };
    auto& table = candidate.tables.at("keyed");
    for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
        const auto cells = table.delta.append_bigints_row(table.columns.size());
        cells[0] = static_cast<std::int64_t>(ordinal);
        cells[1] = key_at(ordinal);
        success(table.row_ids.append_recovered(3 * ordinal + 1));
    }
    success(table.row_ids.finish_recovery(3 * rows));
    const auto path = directory / (inverted ? "inverted-key-order.gsdb" : "strict-key-order.gsdb");
    {
        const auto file = take(paged::File::create(path, kDatabase));
        const auto plan = take(detail::plan_catalog_additions(*file, candidate));
        success(detail::publish_paged_catalog(*file, plan));
    }
    auto file = take(paged::File::open(path));
    const auto summary = take(detail::read_paged_catalog(*file));
    require(summary.live_rows == rows && summary.primary_keys == rows,
            "the ordered source and inverted fallback each retain the complete primary index");
    for (const auto ordinal : std::array{std::size_t{0}, std::size_t{1}, leaf - 1, leaf, rows - 1}) {
        detail::PagedPrimaryReadWitness witness{};
        const auto found =
            take(detail::read_paged_primary_row(*file, "keyed", Value{key_at(ordinal)}, {}, &witness));
        require(found && found->values[0] == Value{static_cast<std::int64_t>(ordinal)} &&
                    found->values[1] == Value{key_at(ordinal)} && witness.row_id == 3 * ordinal + 1 &&
                    witness.index.key_column == 1,
                "each signed separator keeps its source column and exact stable RowId");
    }
}

/// Distinct scratch windows preserve both tables across ordinary and checked staging.
void checked_consolidation(const std::filesystem::path& directory) {
    auto candidate =
        catalog({"CREATE TABLE untouched (flag BOOLEAN) STORAGE ROW", "INSERT INTO untouched VALUES (TRUE)",
                 "CREATE TABLE typed (id BIGINT PRIMARY KEY, n BIGINT NOT NULL, "
                 "a BIGINT NOT NULL, b BIGINT NOT NULL, c BIGINT NOT NULL, d BIGINT NOT NULL, "
                 "e BIGINT NOT NULL, f BIGINT NOT NULL)",
                 "CREATE TABLE unit_counts (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE COLUMN"});
    auto& table = candidate.tables.at("typed");
    constexpr std::size_t rows = 257;
    for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
        const auto cells = table.delta.append_bigints_row(table.columns.size());
        cells[0] = static_cast<std::int64_t>(rows - ordinal);
        cells[1] = ordinal == 0
                       ? std::numeric_limits<std::int64_t>::min()
                       : std::numeric_limits<std::int64_t>::max() - static_cast<std::int64_t>(ordinal);
        std::ranges::fill(cells.subspan(2), -static_cast<std::int64_t>(ordinal));
        success(table.row_ids.append_recovered(ordinal + 1));
    }
    success(table.row_ids.finish_recovery(rows));
    auto& units = candidate.tables.at("unit_counts");
    const auto unit_rows = paged::column_segment_group_rows() + 17;
    for (std::size_t ordinal = 0; ordinal < unit_rows; ++ordinal) {
        const auto cells = units.delta.append_bigints_row(units.columns.size());
        cells[0] = static_cast<std::int64_t>(ordinal + 1);
        cells[1] = -cells[0] * 19;
        success(units.row_ids.append_recovered(ordinal + 1));
    }
    success(units.row_ids.finish_recovery(unit_rows));
    const auto prepare = [&](const std::filesystem::path& path, bool checked) {
        const auto file = take(paged::File::create(path, kDatabase));
        const auto seed = take(detail::plan_catalog_additions(*file, candidate));
        success(detail::publish_paged_catalog(*file, seed));
        const auto extent = take(detail::measure_paged_catalog(*file));
        const auto before = take(detail::read_paged_catalog_metadata(*file));
        require(before.tables.size() == 3 && extent.tables.size() == 3 && before.tables[0].name == "typed" &&
                    before.tables[1].name == "unit_counts" && before.tables[2].name == "untouched",
                "two selected shapes precede the row-only control");
        std::vector<Reading> expected;
        take(detail::read_paged_catalog(*file, {}, collect_rows(expected)));
        const auto epoch = take(file->pin_root_epoch());
        if (checked) {
            auto other = extent;
            ++other.tables.front().table_id;
            rejects(detail::prepare_paged_consolidation(*file, epoch, &other), ErrorCode::corruption,
                    "the same-anchor proof still needs the exact table identity sequence");
        }
        const auto unrelated = std::make_shared<int>(0);
        const std::shared_ptr<const paged::RootEpoch> alias(unrelated, epoch.get());
        rejects(detail::prepare_paged_consolidation(*file, alias, checked ? &extent : nullptr),
                ErrorCode::conflict, "an aliased epoch address cannot authorize pure placement");
        const auto staged =
            take(detail::prepare_paged_consolidation(*file, epoch, checked ? &extent : nullptr));
        require(staged && !staged->has_parallel_work(), "both routes admit unequal scalar groups");
        const auto plan = take(detail::plan_paged_consolidation_commit(*file, *staged));
        const auto placement = plan.complete_placement();
        const auto exempt = before.tables[2].table_id;
        require(placement && placement->count() == 1 && exempt != 0 && exempt <= placement->size() &&
                    (*placement)[static_cast<std::size_t>(exempt - 1)],
                "only the untouched ROW identity can inherit placement");
        const auto settled = plan.placed_columns();
        require(settled.count() == 2 && settled[static_cast<std::size_t>(before.tables[0].table_id - 1)] &&
                    settled[static_cast<std::size_t>(before.tables[1].table_id - 1)],
                "both column identities carry independent physical coverage");
        success(detail::publish_paged_catalog(*file, plan));
        const auto after = take(detail::read_paged_catalog_metadata(*file));
        const auto current = take(detail::measure_paged_catalog(*file));
        require(after.tables.size() == 3 && current.tables.size() == 3 &&
                    after.tables[0].table.primary_index == before.tables[0].table.primary_index &&
                    after.tables[0].table.consolidated_rows == rows &&
                    after.tables[1].table.primary_index == before.tables[1].table.primary_index &&
                    after.tables[1].table.consolidated_rows == unit_rows &&
                    after.tables[2].descriptor == before.tables[2].descriptor &&
                    current.bytes == extent.bytes && current.cells == extent.cells &&
                    current.tables[0].rows == rows && current.tables[1].rows == unit_rows,
                "placement retains the exact catalog charge, both indexes and the untouched relation");
        // Recreate writer authority without inherited placement bits. A bare epoch or an
        // old accounting proof cannot finish a catalog request on the writer's behalf.
        const auto settled_epoch = take(file->pin_root_epoch());
        const detail::PagedSqlGeneration publication{settled_epoch};
        require(!take(detail::prepare_paged_consolidation(*file, settled_epoch, nullptr, &publication)) &&
                    !take(detail::prepare_paged_consolidation(*file, settled_epoch, &extent, &publication)) &&
                    !take(detail::prepare_paged_consolidation(*file, settled_epoch, &current)),
                "absent, stale and unbound placement evidence delegates to private preparation");
        const auto clean =
            take(detail::prepare_paged_consolidation(*file, settled_epoch, &current, &publication));
        require(clean && clean->verified_noop() && !clean->has_parallel_work(),
                "a complete clean directory walk and a ROW peer finish under one writer");
        rejects(detail::plan_paged_consolidation_commit(*file, *clean), ErrorCode::invalid_argument,
                "a verified no-op cannot request an empty WAL publication");
        require(take(file->anchor()) == current.anchor && !publication.complete_placement &&
                    publication.placed_columns.none(),
                "a fresh no-op can neither advance nor seed the registered publication");
        std::vector<Reading> actual;
        take(detail::read_paged_catalog(*file, {}, collect_rows(actual)));
        require(actual == expected, "cross-table staging preserves every owner and every cell");
    };
    const auto ordinary = directory / "verify-consolidation-ordinary.gsdb";
    const auto typed = directory / "verify-consolidation-typed.gsdb";
    prepare(ordinary, false);
    prepare(typed, true);
    std::ifstream original(ordinary, std::ios::binary);
    std::ifstream candidate_file(typed, std::ios::binary);
    require(original.good() && candidate_file.good() &&
                std::equal(std::istreambuf_iterator<char>(original), {},
                           std::istreambuf_iterator<char>(candidate_file), {}),
            "typed staging preserves the entire durable byte sequence across both partial tails");
}

/// Rebase two selected tables in name order across disjoint additions and reject a late conflict.
void consolidation_name_merge(const std::filesystem::path& path, bool conflict) {
    const auto file = take(paged::File::create(path, kDatabase));
    constexpr std::size_t rows = 257;
    const auto seed = [&](std::string_view statement) {
        auto candidate = catalog({statement});
        auto& table = candidate.tables.begin()->second;
        for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
            const auto cells = table.delta.append_bigints_row(table.columns.size());
            cells[0] = static_cast<std::int64_t>(ordinal + 1);
            cells[1] = -cells[0];
            success(table.row_ids.append_recovered(ordinal + 1));
        }
        success(table.row_ids.finish_recovery(rows));
        success(detail::publish_paged_catalog(*file, take(detail::plan_catalog_additions(*file, candidate))));
    };
    seed("CREATE TABLE tango (id BIGINT PRIMARY KEY, n BIGINT NOT NULL)");
    const auto single = take(detail::prepare_paged_consolidation(*file, take(file->pin_root_epoch())));
    require(single.has_value(), "the first table admits physical placement");
    seed("CREATE TABLE bravo (id BIGINT PRIMARY KEY, n BIGINT NOT NULL)");
    const auto staged = take(detail::prepare_paged_consolidation(*file, take(file->pin_root_epoch())));
    require(staged.has_value(), "both tables admit physical placement");
    const auto additions =
        catalog({"CREATE TABLE alpha (a BOOLEAN) STORAGE ROW", "CREATE TABLE middle (b BOOLEAN) STORAGE ROW",
                 "CREATE TABLE zulu (c BOOLEAN) STORAGE ROW"});
    success(detail::publish_paged_catalog(*file, take(detail::plan_catalog_additions(*file, additions))));
    const auto before = take(detail::read_paged_catalog_metadata(*file));
    require(before.tables.size() == 5 && before.tables[1].name == "bravo" &&
                before.tables[3].name == "tango" && before.tables[1].table_id > before.tables[3].table_id,
            "interleaved catalog names differ from identity order");
    const auto merged = take(detail::plan_paged_consolidation_commit(*file, *staged));
    require(!merged.complete_placement() && merged.placed_columns().none(),
            "a disjoint rebase cannot certify any identity on the new generation");
    if (!conflict) {
        success(detail::publish_paged_catalog(*file, merged));
        const auto after = take(detail::read_paged_catalog_metadata(*file));
        require(after.tables.size() == before.tables.size(), "the merged catalog retains its full extent");
        for (std::size_t index = 0; index < before.tables.size(); ++index) {
            const auto& original = before.tables[index];
            const auto& revised = after.tables[index];
            require(original.name == revised.name && original.table_id == revised.table_id,
                    "each table retains its name and identity");
            if (original.name == "bravo" || original.name == "tango") {
                require(revised.table.consolidated_rows == rows && !revised.table.segment_manifest.is_null(),
                        "both selected tables receive their physical segments");
            } else {
                require(revised.descriptor == original.descriptor, "disjoint additions retain their pages");
            }
        }
        return;
    }
    const auto competing = take(detail::plan_paged_consolidation_commit(*file, *single));
    success(detail::publish_paged_catalog(*file, competing));
    const auto changed = take(file->anchor());
    rejects(detail::plan_paged_consolidation_commit(*file, *staged), ErrorCode::conflict,
            "a stale second descriptor invalidates the entire consolidation");
    require(take(file->anchor()) == changed, "a rejected preparation preserves the latest anchor");
    rejects(detail::publish_paged_catalog(*file, merged), ErrorCode::conflict,
            "the competing consolidation also invalidates the previously prepared merge");
}

/// A separate compound key must not hide a record in a full column prefix on ordinary staging.
void compound_peer_overlay(const std::filesystem::path& directory) {
    const auto path = directory / "compound-peer-overlay.gsdb";
    constexpr DatabaseOptions options{.enable_paged_consolidation = true};
    constexpr std::size_t rows = 512;
    constexpr auto point = "SELECT n FROM readings WHERE id = 13";
    {
        const auto db = take(Database::open(path, options));
        take(db.execute("CREATE TABLE readings (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE COLUMN"));
        std::string sql = "INSERT INTO readings VALUES ";
        for (std::size_t id = 1; id <= rows; ++id) {
            sql += (id == 1 ? "(" : ",(") + std::to_string(id) + ",1)";
        }
        take(db.execute(sql));
        success(db.consolidate());
        take(db.execute("CREATE TABLE row_peer (a BIGINT NOT NULL, b BIGINT NOT NULL, "
                        "PRIMARY KEY (a,b)) STORAGE ROW"));
        take(db.execute("INSERT INTO row_peer VALUES (1,2),(1,3)"));
        auto overlay = take(db.begin_transaction());
        take(overlay.execute("UPDATE readings SET n = 91 WHERE id = 13"));
        success(overlay.commit());
        success(db.checkpoint());
    }
    const auto inspect = [&](bool dirty) {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 2 && metadata.tables.front().name == "readings" &&
                    metadata.tables.back().compound_key,
                "the ROW peer requires ordinary compound-key admission");
        const auto& table = metadata.tables.front().table;
        require(table.consolidated_rows == rows && table.row_id_high_water == rows &&
                    !table.segment_manifest.is_null(),
                "the logical prefix and live high water cover the same physical manifest");
        const auto epoch = take(file->pin_root_epoch());
        const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_snapshot_page(*epoch, ref, kind, bytes);
        };
        auto cursor = take(paged::RowDirectoryCursor::open(epoch, table, read));
        for (std::size_t id = 1; id <= rows; ++id) {
            const auto entry = take(cursor.next());
            const bool record = dirty && id == 13;
            require(entry && entry->row_id == id &&
                        (record ? std::holds_alternative<paged::RowRecordLocation>(entry->location)
                                : std::holds_alternative<paged::SegmentRowLocation>(entry->location)),
                    "the one record overlay is removed and every live identity is retained");
        }
        require(!take(cursor.next()), "the settled directory has no additional identities");
        return table;
    };
    const auto before = inspect(true);
    {
        const auto db = take(Database::open(path, options));
        auto pinned = take(db.begin_transaction());
        success(db.consolidate());
        const auto visible = take(pinned.query(point));
        require(visible.rows.size() == 1 && visible.rows.front().values.front() == Value{91},
                "the prior owner retains its acknowledged overlay");
        pinned.rollback();
        success(db.checkpoint());
    }
    const auto after = inspect(false);
    require(after.revision > before.revision && after.data_revision() == before.data_revision() &&
                after.primary_index == before.primary_index && after.schema == before.schema,
            "ordinary placement preserves the checked logical predecessor and primary index");
    {
        const auto db = take(Database::open(path, options));
        const auto visible = take(db.query(point));
        require(visible.rows.size() == 1 && visible.rows.front().values.front() == Value{91},
                "the replacement remains visible through the reopened index");
        success(db.check_integrity());
        success(db.consolidate());
        success(db.checkpoint());
    }
    require(inspect(false) == after, "a completed physical directory is never rewritten merely for its peer");
}

/// A checked dirty-group placement retains exact unchanged column pages, logical versions and key paths.
void incremental_column_groups(const std::filesystem::path& directory) {
    const auto path = directory / "incremental-groups.gsdb";
    const auto predecessor_path = directory / "incremental-groups-before.gsdb";
    const auto successor_path = directory / "incremental-groups-after.gsdb";
    const auto stride = paged::column_segment_group_rows();
    const auto rows = 10 * stride + 17;
    constexpr std::size_t extra = 32;
    const auto seed = [](auto& owner, std::size_t first, std::size_t count) {
        while (count != 0) {
            const auto group = std::min<std::size_t>(count, 512);
            std::string sql = "INSERT INTO ledger VALUES ";
            for (std::size_t offset = 0; offset < group; ++offset) {
                const auto id = std::to_string(first + offset);
                sql += (offset ? ",(" : "(") + id + "," + id + ")";
            }
            take(owner.execute(sql));
            first += group;
            count -= group;
        }
    };
    constexpr auto select = "SELECT id,n FROM ledger ORDER BY id";
    {
        const auto db = take(Database::open(
            path, {.enable_paged_consolidation = true, .enable_small_deferred_commit = false}));
        take(db.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY,n BIGINT NOT NULL) STORAGE HYBRID"));
        auto transaction = take(db.begin_transaction());
        seed(transaction, 1, rows);
        success(transaction.commit());
        success(db.consolidate());
        auto overlay = take(db.begin_transaction());
        take(overlay.execute("UPDATE ledger SET n = -7 WHERE id = 1"));
        success(overlay.commit());
        auto append = take(db.begin_transaction());
        seed(append, rows + 1, extra);
        success(append.commit());
        auto pinned = take(db.begin_transaction());
        const auto expected = take(pinned.query(select));
        require(expected.rows.size() == rows + extra && expected.rows.front().values[1] == Value{-7},
                "the immutable dirty predecessor exposes its overlay and appended rows");
        require(std::filesystem::copy_file(path, predecessor_path), "capture the exact dirty main image");
        require(std::filesystem::file_size(path.string() + ".wal") == 0 &&
                    std::filesystem::copy_file(path.string() + ".wal", predecessor_path.string() + ".wal"),
                "capture the dirty predecessor's bound empty WAL");
        const auto full_growth = [&] {
            const auto cold = take(paged::File::open(predecessor_path));
            const auto epoch = take(cold->pin_root_epoch());
            const auto staged = take(detail::prepare_paged_consolidation(*cold, epoch));
            require(staged.has_value(), "the same predecessor admits complete staged consolidation");
            const auto complete = take(detail::plan_paged_consolidation_commit(*cold, *staged));
            return (complete.target().high_water - complete.base().high_water) * paged::kPageBytes;
        }();
        const auto bytes = std::filesystem::file_size(path);
        success(db.consolidate());
        const auto delta = std::filesystem::file_size(path) - bytes;
        require(delta < full_growth, "the admitted dirty-group placement grows less than the exact complete "
                                     "plan for this predecessor");
        require(
            std::ranges::equal(take(db.query(select)).rows, expected.rows, {}, &Row::values, &Row::values) &&
                std::ranges::equal(take(pinned.query(select)).rows, expected.rows, {}, &Row::values,
                                   &Row::values),
            "placement and the older pinned epoch preserve every visible value");
        pinned.rollback();
        const auto placed = std::filesystem::file_size(path);
        success(db.consolidate());
        require(std::filesystem::file_size(path) == placed, "clean physical placement is a no-op");
        require(std::filesystem::copy_file(path, successor_path), "capture the exact placed main image");
        require(std::filesystem::file_size(path.string() + ".wal") == 0 &&
                    std::filesystem::copy_file(path.string() + ".wal", successor_path.string() + ".wal"),
                "capture the placed successor's bound empty WAL");

        // A dirty overlay within an already full logical prefix must still be consolidated.
        const auto key = static_cast<std::int64_t>(2 * stride + 1);
        auto later = take(db.begin_transaction());
        take(later.execute("UPDATE ledger SET n = -8 WHERE id = ?", std::array{Value{key}}));
        success(later.commit());
        const auto dirty_bytes = std::filesystem::file_size(path);
        success(db.consolidate());
        require(std::filesystem::file_size(path) > dirty_bytes,
                "a dirty full prefix is admitted for incremental placement");
        const auto point = take(db.query("SELECT n FROM ledger WHERE id = ?", std::array{Value{key}}));
        require(point.rows.front().values == std::vector<Value>{Value{-8}},
                "the consolidated overlay remains visible through the exact index");
        const auto complete = std::filesystem::file_size(path);
        success(db.consolidate());
        require(std::filesystem::file_size(path) == complete,
                "repeated dirty-group consolidation is a no-op");
    }

    const auto previous = take(paged::File::open(predecessor_path));
    const auto current = take(paged::File::open(successor_path));
    const auto before = take(detail::read_paged_catalog_metadata(*previous)).tables.front().table;
    const auto after = take(detail::read_paged_catalog_metadata(*current)).tables.front().table;
    require(after.consolidated_rows == rows + extra && after.data_revision() == before.data_revision() &&
                after.revision > before.revision && after.schema == before.schema &&
                after.primary_index == before.primary_index &&
                after.row_id_high_water == before.row_id_high_water,
            "incremental physical placement preserves exact logical authority and index paths");
    auto old_epoch = take(previous->pin_root_epoch());
    auto new_epoch = take(current->pin_root_epoch());
    std::vector<paged::PageRef> old_blocks;
    std::vector<paged::PageRef> new_blocks;
    const auto make_reader = [](const paged::File& file, const paged::RootEpoch& epoch,
                                std::vector<paged::PageRef>& blocks) {
        return paged::SegmentPageReader{
            [&file, &epoch, &blocks](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
                if (kind == paged::PageKind::column_block) {
                    blocks.push_back(ref);
                }
                return file.read_snapshot_page(epoch, ref, kind, bytes);
            }};
    };
    const auto old_read = make_reader(*previous, *old_epoch, old_blocks);
    const auto new_read = make_reader(*current, *new_epoch, new_blocks);
    const auto schema_cursor = take(detail::PagedTableCursor::open(new_epoch, "ledger", *current));
    const auto& columns = schema_cursor.schema().columns;
    auto old_segment = take(paged::ColumnSegmentReader::open(old_epoch->anchor(), before, columns, old_read));
    auto new_segment = take(paged::ColumnSegmentReader::open(new_epoch->anchor(), after, columns, new_read));
    require(old_segment.segment_id() == new_segment.segment_id(),
            "the segment's stable identity is retained");
    auto old_directory = take(paged::RowDirectoryCursor::open(old_epoch, before, old_read));
    auto new_directory = take(paged::RowDirectoryCursor::open(new_epoch, after, new_read));
    std::size_t count = 0;
    std::size_t relocated = 0;
    for (auto entry = take(old_directory.next()); entry; entry = take(old_directory.next())) {
        auto placed = take(new_directory.next());
        require(placed && placed->row_id == entry->row_id && placed->version == entry->version,
                "every row retains its stable identity and exact version");
        if (std::holds_alternative<paged::RowRecordLocation>(entry->location)) {
            ++relocated;
            require(placed->location ==
                        paged::RowLocation{paged::SegmentRowLocation{new_segment.segment_id(), count}},
                    "only record overlays become segment locators");
        } else {
            require(*placed == *entry, "unchanged segment locators retain every coordinate");
        }
        if (count == stride) {
            const auto old_row = take(old_segment.row(*entry));
            const auto new_row = take(new_segment.row(*placed));
            require(old_row.values == new_row.values && !old_blocks.empty() && old_blocks == new_blocks,
                    "a clean group's column pages retain their exact qualified addresses");
        }
        ++count;
    }
    require(!take(new_directory.next()) && count == rows + extra && relocated == extra + 1,
            "the placement changes precisely the overlay and appended row locators");
    success(old_segment.verify_storage());
    success(new_segment.verify_storage());
}

/// Check retained typed carriers, canonical NULL extents and packed-geometry fallback.
void incremental_coordinate_groups(const std::filesystem::path& directory, bool retain_geometry,
                                   bool nullable_bigints = false) {
    const auto stride = paged::column_segment_group_rows();
    const auto mixed_rows = retain_geometry ? 4 * stride + 17 : 4 * stride - 1;
    const auto rows = nullable_bigints ? 2 * stride + 17 : mixed_rows;
    constexpr std::size_t extra = 32;
    const auto mixed_name = retain_geometry ? "mixed-groups" : "mixed-geometry";
    const std::string name = nullable_bigints ? "nullable-groups" : mixed_name;
    const auto path = directory / (name + ".gsdb");
    const auto before_path = directory / (name + "-before.gsdb");
    const auto after_path = directory / (name + "-after.gsdb");
    const auto make_row = [nullable_bigints](std::size_t ordinal) {
        const auto id = static_cast<std::int64_t>(ordinal);
        if (nullable_bigints) {
            return Row{{Value{id}, id % 3 == 0 ? Value{} : Value{-id}, Value{-id},
                        id % 5 == 0 ? Value{} : Value{id * -17}, Value{-id * 1000}, Value{id * 17}, Value{id},
                        Value{}}};
        }
        return Row{{Value{id}, id % 3 == 0 ? Value{} : Value{id % 2 == 0},
                    Value{take(Date::from_days(static_cast<std::int32_t>(-id)))},
                    id % 5 == 0 ? Value{} : Value{take(Decimal::from_parts(-id * 17, 2))},
                    Value{take(Timestamp::from_microseconds(-id * 1000))},
                    Value{take(Time::from_coordinate(id * 1'000'000))},
                    Value{take(YearMonthInterval::from_coordinate(-id))}, Value{}}};
    };
    const auto seed = [&](auto& owner, std::size_t first, std::size_t count) {
        while (count != 0) {
            const auto group = std::min<std::size_t>(count, 64);
            std::string sql = "INSERT INTO ledger VALUES ";
            std::vector<Value> values;
            values.reserve(group * 8);
            for (std::size_t offset = 0; offset < group; ++offset) {
                sql += offset ? ",(?,?,?,?,?,?,?,?)" : "(?,?,?,?,?,?,?,?)";
                auto row = make_row(first + offset);
                std::ranges::move(row.values, std::back_inserter(values));
            }
            take(owner.execute(sql, values));
            first += group;
            count -= group;
        }
    };
    constexpr auto select = "SELECT * FROM ledger ORDER BY id";
    const auto copy = [&](const std::filesystem::path& target) {
        require(std::filesystem::copy_file(path, target) &&
                    std::filesystem::file_size(path.string() + ".wal") == 0 &&
                    std::filesystem::copy_file(path.string() + ".wal", target.string() + ".wal"),
                "capture an exact typed root and its bound empty WAL");
    };
    const auto check_result = [&](auto& owner) {
        const auto result = take(owner.query(select));
        require(result.rows.size() == rows + extra, "the typed result contains every appended row");
        for (std::size_t ordinal = 0; ordinal < result.rows.size(); ++ordinal) {
            require(result.rows[ordinal].values == make_row(ordinal + 1).values,
                    "typed coordinates, signed domains and null alternatives survive placement");
        }
    };
    {
        const auto db = take(Database::open(
            path, {.enable_paged_consolidation = true, .enable_small_deferred_commit = false}));
        take(db.execute(
            nullable_bigints
                ? "CREATE TABLE ledger (id BIGINT PRIMARY KEY,a BIGINT,b BIGINT NOT NULL,"
                  "c BIGINT,d BIGINT NOT NULL,e BIGINT NOT NULL,f BIGINT NOT NULL,g BIGINT) STORAGE HYBRID"
                : "CREATE TABLE ledger (id BIGINT PRIMARY KEY,flag BOOLEAN,day DATE NOT NULL,"
                  "amount DECIMAL(8,2),instant TIMESTAMP(3) NOT NULL,clock TIME(0) NOT NULL,"
                  "months INTERVAL YEAR TO MONTH NOT NULL,empty BIGINT) STORAGE HYBRID"));
        auto transaction = take(db.begin_transaction());
        seed(transaction, 1, rows);
        success(transaction.commit());
        success(db.consolidate());
        auto append = take(db.begin_transaction());
        seed(append, rows + 1, extra);
        success(append.commit());
        auto pinned = take(db.begin_transaction());
        copy(before_path);
        const auto bytes = std::filesystem::file_size(path);
        success(db.consolidate());
        copy(after_path);
        check_result(db);
        check_result(pinned);
        pinned.rollback();
        const auto placed = std::filesystem::file_size(path);
        require(placed > bytes, "typed conversion publishes its checked physical root");
        success(db.consolidate());
        require(std::filesystem::file_size(path) == placed, "a complete typed placement is a no-op");
    }
    const auto previous = take(paged::File::open(before_path));
    const auto current = take(paged::File::open(after_path));
    const auto before = take(detail::read_paged_catalog_metadata(*previous)).tables.front().table;
    const auto after = take(detail::read_paged_catalog_metadata(*current)).tables.front().table;
    require(before.consolidated_rows == rows && after.consolidated_rows == rows + extra &&
                after.data_revision() == before.data_revision() && after.schema == before.schema &&
                after.primary_index == before.primary_index,
            "physical placement leaves logical authority and the primary index unchanged");
    const auto checked_mode = [&](const paged::File& file, const paged::TableDescriptor& table) {
        paged::PageImage image;
        success(file.read_page(table.segment_manifest, paged::PageKind::segment_manifest, image));
        require(image.at(paged::kPageHeaderBytes + 4) == (nullable_bigints ? std::byte{1} : std::byte{3}),
                "the admitted fixture retains its intended existing column segment mode");
    };
    checked_mode(*previous, before);
    checked_mode(*current, after);
    auto old_epoch = take(previous->pin_root_epoch());
    auto new_epoch = take(current->pin_root_epoch());
    std::vector<paged::PageRef> old_blocks;
    std::vector<paged::PageRef> new_blocks;
    const auto make_reader = [](const paged::File& file, const paged::RootEpoch& epoch,
                                std::vector<paged::PageRef>& blocks) {
        return paged::SegmentPageReader{
            [&file, &epoch, &blocks](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
                if (kind == paged::PageKind::column_block) {
                    blocks.push_back(ref);
                }
                return file.read_snapshot_page(epoch, ref, kind, bytes);
            }};
    };
    const auto old_read = make_reader(*previous, *old_epoch, old_blocks);
    const auto new_read = make_reader(*current, *new_epoch, new_blocks);
    auto cursor = take(detail::PagedTableCursor::open(old_epoch, "ledger", *previous));
    const auto& columns = cursor.schema().columns;
    auto old_segment = take(paged::ColumnSegmentReader::open(old_epoch->anchor(), before, columns, old_read));
    auto new_segment = take(paged::ColumnSegmentReader::open(new_epoch->anchor(), after, columns, new_read));
    require((old_segment.segment_id() == new_segment.segment_id()) == retain_geometry,
            "only compatible packed geometry retains the old segment identity");
    const auto staged = take(detail::prepare_paged_consolidation(*previous, old_epoch));
    require(staged && !staged->has_parallel_work(), "the cold complete typed stage has no dense workers");
    const auto full = take(detail::plan_paged_consolidation_commit(*previous, *staged));
    if (retain_geometry) {
        const auto old_anchor = take(previous->anchor());
        const auto new_anchor = take(current->anchor());
        require(new_anchor.high_water - old_anchor.high_water <
                    full.target().high_water - full.base().high_water,
                "only the typed dirty-group union contributes new frames");
    }
    Row unused{{Value{-99}}};
    auto first = take(cursor.next_coordinate_consolidation(unused, false));
    require(first && first->row_id == 1 && unused.values == std::vector<Value>{Value{-99}},
            "clean verification leaves the caller's owning row untouched");
    Row decoded;
    require(take(old_segment.verify_coordinate_row_storage(*first)) ==
                    take(old_segment.row_into(*first, decoded)) &&
                decoded.values == make_row(1).values,
            "verification and owning projection debit the exact same nullable typed width");
    auto stale = *first;
    ++stale.version;
    rejects(old_segment.verify_coordinate_row_storage(stale), ErrorCode::corruption,
            "an altered logical version cannot borrow a clean typed tile");
    auto old_directory = take(paged::RowDirectoryCursor::open(old_epoch, before, old_read));
    auto new_directory = take(paged::RowDirectoryCursor::open(new_epoch, after, new_read));
    for (std::size_t ordinal = 0; ordinal < rows + extra; ++ordinal) {
        const auto old = take(old_directory.next());
        const auto placed = take(new_directory.next());
        require(old && placed && old->row_id == ordinal + 1 && placed->row_id == old->row_id &&
                    (retain_geometry ? old->version == placed->version : placed->version == after.revision),
                "the admitted route preserves its complete identity/version law");
        if (retain_geometry && ordinal < rows) {
            require(*placed == *old, "a retained locator keeps every identity coordinate");
        }
        if (ordinal == stride) {
            old_blocks.clear();
            new_blocks.clear();
            require(take(old_segment.row(*old)).values == take(new_segment.row(*placed)).values &&
                        !old_blocks.empty() && (old_blocks == new_blocks) == retain_geometry,
                    "the retained typed carrier has the exact old qualified address");
        }
    }
    require(!take(old_directory.next()) && !take(new_directory.next()),
            "placement leaves no missing or extra RowIds");
    success(old_segment.verify_storage());
    success(new_segment.verify_storage());
    const auto reopened = take(Database::open(path));
    check_result(reopened);
}

/// Exercise the worker admission boundary without revalidating three large file catalogs.
void checked_parallel_segment() {
    constexpr std::size_t width = 8;
    const auto group_rows = paged::column_segment_group_rows();
    const auto rows = 4 * group_rows + 1;
    const std::vector<Column> columns(width, Column{"n", SqlType::bigint, false, false});
    const auto value = [](std::uint64_t row, std::size_t column) {
        return row == 0 ? std::numeric_limits<std::int64_t>::min() + static_cast<std::int64_t>(column)
                        : -static_cast<std::int64_t>(row + column);
    };
    const paged::SegmentWitnessReader witness =
        [](std::uint64_t ordinal) -> Result<paged::SegmentRowWitness> {
        return paged::SegmentRowWitness{ordinal + 1, 1};
    };
    std::vector<std::pair<std::uint64_t, std::uint32_t>> scalar_trace;
    const paged::ColumnSegmentBlockSource scalar = [&](std::uint64_t ordinal, std::uint32_t column,
                                                       std::span<std::int64_t> output,
                                                       std::span<std::uint64_t>) -> Result<void> {
        scalar_trace.emplace_back(ordinal, column);
        for (auto& cell : output) {
            cell = value(ordinal++, column);
        }
        return {};
    };
    const auto encode = [&](std::uint64_t count, const paged::ColumnSegmentBlockSource& source,
                            const paged::BigintSegmentWorkers* workers) {
        std::vector<paged::PageImage> pages;
        const paged::SegmentPageAppender append =
            [&](const paged::SegmentPageEncoder& encode_page) -> Result<paged::PageRef> {
            const paged::PageRef ref{pages.size() + 1, 1};
            pages.push_back(take(encode_page(ref)));
            return ref;
        };
        const auto manifest = take(paged::write_column_segment(kDatabase, {1, 1, 1}, count, columns, witness,
                                                               source, append, workers));
        require(manifest.id == pages.size(), "segment manifest is emitted after its canonical pages");
        return pages;
    };
    std::size_t groups = 0;
    const paged::BigintSegmentGroupSource group = [&](std::uint64_t first,
                                                      std::span<std::int64_t> output) -> Result<void> {
        require(output.size() == group_rows * width, "short tail remains on the scalar route");
        for (std::size_t column = 0; column < width; ++column) {
            auto ordinal = first;
            for (auto& cell : output.subspan(column * group_rows, group_rows)) {
                cell = value(ordinal++, column);
            }
        }
        ++groups;
        return {};
    };
    auto executor = take(concurrency::ParallelExecutor::create(4));
    const paged::BigintSegmentWorkers workers{*executor, group};
    const auto serial = encode(rows, scalar, nullptr);
    std::vector<std::pair<std::uint64_t, std::uint32_t>> expected_trace;
    for (std::uint64_t first = 0; first < rows; first += group_rows) {
        for (std::uint32_t column = 0; column < width; ++column) {
            for (auto tile = first; tile < std::min<std::uint64_t>(rows, first + group_rows);
                 tile += storage::detail::kBigintColumnBlockRows) {
                expected_trace.emplace_back(tile, column);
            }
        }
    }
    require(scalar_trace == expected_trace, "serial packing retains every exact ordered source callback");
    scalar_trace.clear();
    const auto packed = encode(rows, scalar, &workers);
    require(serial == packed && groups == 4 &&
                packed.size() < take(paged::column_segment_page_count(rows, width)),
            "scalar and parallel packing produce the same canonical bytes within the page bound");
    require(scalar_trace.size() == width && scalar_trace.front().first == rows - 1,
            "the short tail uses the ordinary checked scalar source");
    const auto payload = [](const paged::PageImage& image) {
        const auto header = take(paged::decode_page(image));
        return std::span{image}.subspan(paged::kPageHeaderBytes, header.payload_size);
    };
    const auto u16 = [](std::span<const std::byte> bytes, std::size_t offset) {
        return std::to_integer<std::size_t>(bytes[offset]) |
               (std::to_integer<std::size_t>(bytes[offset + 1]) << 8U);
    };
    require(payload(serial.back())[4] == std::byte{2}, "the default manifest selects packed group geometry");

    // Busy worker admission falls back to the same scalar pages under the new manifest.
    scalar_trace.clear();
    std::vector<paged::PageImage> fallback;
    success(executor->parallel_for(1, [&](std::size_t) { fallback = encode(rows, scalar, &workers); }));
    require(fallback == serial && groups == 5 && scalar_trace == expected_trace,
            "declined worker admission retains exact scalar callbacks and canonical pages");

    const paged::ColumnSegmentBlockSource full_width = [](std::uint64_t, std::uint32_t,
                                                          std::span<std::int64_t> output,
                                                          std::span<std::uint64_t>) -> Result<void> {
        for (std::size_t lane = 0; lane < output.size(); ++lane) {
            output[lane] = lane % 2 == 0 ? std::numeric_limits<std::int64_t>::min()
                                         : std::numeric_limits<std::int64_t>::max();
        }
        return {};
    };
    const auto standalone = encode(4 * group_rows, full_width, nullptr);
    require(standalone.size() == take(paged::column_segment_page_count(4 * group_rows, width)) &&
                payload(standalone.back())[4] == std::byte{2},
            "full-range values retain one physical page per column and exact conservative admission");

    const auto reader = [](const std::vector<paged::PageImage>& pages, std::size_t& reads) {
        return paged::SegmentPageReader{[&pages, &reads](paged::PageRef ref, paged::PageKind kind,
                                                         std::span<std::byte> output) -> Result<void> {
            require(ref.id != 0 && ref.id <= pages.size() && ref.birth == 1,
                    "segment callback uses an admitted reference");
            reads += static_cast<std::size_t>(kind == paged::PageKind::column_block);
            std::ranges::copy(pages[ref.id - 1], output.begin());
            return {};
        }};
    };
    const auto anchor = [](const auto& pages) {
        return paged::Anchor{1, pages.size() + 1, kDatabase, {pages.size() + 1, 1}};
    };
    const auto table = [&](const auto& pages) {
        return paged::TableDescriptor{1,   1, 1, rows, StorageMode::column, {}, {}, {}, {pages.size(), 1},
                                      rows};
    };
    const auto locate = [](std::uint64_t ordinal) {
        return paged::RowDirectoryEntry{ordinal + 1, 1, paged::SegmentRowLocation{1, ordinal}};
    };
    std::size_t ordinary_reads = 0;
    std::size_t packed_reads = 0;
    const auto old_read = reader(serial, ordinary_reads);
    const auto new_read = reader(packed, packed_reads);
    auto old = take(paged::ColumnSegmentReader::open(anchor(serial), table(serial), columns, old_read));
    auto current = take(paged::ColumnSegmentReader::open(anchor(packed), table(packed), columns, new_read));
    for (const auto ordinal : std::array<std::uint64_t, 4>{0, group_rows, 2 * group_rows - 1, rows - 1}) {
        require(take(old.row(locate(ordinal))).values == take(current.row(locate(ordinal))).values,
                "packed groups resolve the same exact rows at full and short group boundaries");
        const auto point = take(paged::ColumnSegmentReader::read_point(anchor(packed), table(packed), columns,
                                                                       new_read, locate(ordinal)));
        require(point.values == take(old.row(locate(ordinal))).values,
                "point scratch and retained packed group views match");
    }
    ordinary_reads = 0;
    packed_reads = 0;
    success(old.verify_storage());
    success(current.verify_storage());
    require(packed_reads == ordinary_reads && packed_reads < 5 * width,
            "graph verification reads each adjacent packed carrier once");

    const auto found = std::ranges::find_if(packed, [&](const auto& page) {
        return take(paged::decode_page(page)).kind == paged::PageKind::column_block &&
               payload(page)[2] == std::byte{'S'};
    });
    require(found != packed.end(), "at least one full group has two adjacent prepared columns");
    const auto carrier_index = static_cast<std::size_t>(found - packed.begin());
    const auto carrier_header = take(paged::decode_page(*found));
    const auto carrier = payload(*found);
    const auto count = u16(carrier, 4);
    const auto second = 48 + count * 2 + u16(carrier, 48);
    require(carrier[40] == std::byte{0} && carrier[32] == std::byte{0},
            "first carrier begins at the first group's first column");
    auto damaged = packed;
    auto body = std::vector<std::byte>(carrier.begin(), carrier.end());
    body[second + 8] = std::byte{2};
    damaged[carrier_index] =
        take(paged::encode_page(carrier_header.kind, carrier_header.ref, kDatabase, body));
    std::size_t damaged_reads = 0;
    const auto damaged_read = reader(damaged, damaged_reads);
    auto changed =
        take(paged::ColumnSegmentReader::open(anchor(damaged), table(damaged), columns, damaged_read));
    require(take(changed.value(locate(0), 0)) == value(0, 0),
            "a later malformed inner group does not reject the first projected column");
    rejects(changed.row(locate(0)), ErrorCode::corruption,
            "a malformed later inner owner rejects at its reached schema coordinate");

    damaged = packed;
    const auto directory_header = take(paged::decode_page(damaged[damaged.size() - 2]));
    const auto directory = payload(damaged[damaged.size() - 2]);
    body.assign(directory.begin(), directory.end());
    // The first three slots are witnesses. Retarget the second column to a distinct valid PageRef.
    auto foreign = std::span{body}.subspan(40 + 4 * 16, 8);
    std::ranges::fill(foreign, std::byte{0});
    foreign.front() = std::byte{1};
    damaged[damaged.size() - 2] =
        take(paged::encode_page(directory_header.kind, directory_header.ref, kDatabase, body));
    auto mismapped =
        take(paged::ColumnSegmentReader::open(anchor(damaged), table(damaged), columns, damaged_read));
    rejects(mismapped.value(locate(0), 0), ErrorCode::corruption,
            "a reached carrier requires its declared exact qualified reference span");

    std::size_t staged = 0;
    const paged::SegmentPageAppender interrupt =
        [&](const paged::SegmentPageEncoder& encoder) -> Result<paged::PageRef> {
        const paged::PageRef ref{staged + 1, 1};
        auto page = encoder(ref);
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        if (staged == 3) {
            return paged::page_error(ErrorCode::io, "test carrier transfer failure");
        }
        ++staged;
        return ref;
    };
    const auto failed = paged::write_column_segment(kDatabase, {1, 1, 1}, rows, columns, witness, scalar,
                                                    interrupt, &workers);
    rejects(failed, ErrorCode::io, "failed first carrier transfer leaves only its preceding witnesses");
    require(staged == 3 && groups == 6, "a failed append does not expose a carrier or reach another group");

    // A later scalar lookahead error stays pending behind both the successful prefix
    // transfer and the next physical destination's admission.
    bool allocation_failure = false;
    std::size_t failed_columns = 0;
    const paged::ColumnSegmentBlockSource later_error = [&](std::uint64_t ordinal, std::uint32_t column,
                                                            std::span<std::int64_t> output,
                                                            std::span<std::uint64_t>) -> Result<void> {
        require(column <= 2, "no scalar source follows the failing column");
        if (column == 2) {
            ++failed_columns;
            if (allocation_failure) {
                throw std::bad_alloc{};
            }
            return paged::page_error(ErrorCode::corruption, "test later column rejection");
        }
        for (auto& cell : output) {
            cell = value(ordinal++, column);
        }
        return {};
    };
    bool reject_next = false;
    bool fail_prefix = false;
    const paged::SegmentPageAppender pending =
        [&](const paged::SegmentPageEncoder& encoder) -> Result<paged::PageRef> {
        if (reject_next && staged == 4) {
            return paged::page_error(ErrorCode::limit, "test next carrier admission limit");
        }
        const paged::PageRef ref{staged + 1, 1};
        auto page = encoder(ref);
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        if (staged == 3) {
            require(payload(*page)[2] == std::byte{'S'} && u16(payload(*page), 4) == 2,
                    "the successful prefix precedes the pending third column error");
            if (fail_prefix) {
                return paged::page_error(ErrorCode::io, "test preceding carrier transfer failure");
            }
        }
        ++staged;
        return ref;
    };
    const auto write_failed = [&] {
        staged = 0;
        failed_columns = 0;
        return paged::write_column_segment(kDatabase, {1, 1, 1}, rows, columns, witness, later_error,
                                           pending);
    };
    rejects(write_failed(), ErrorCode::corruption, "a later scalar failure follows its valid prefix");
    require(staged == 4 && failed_columns == 1, "the failed lookahead is not read again");
    reject_next = true;
    rejects(write_failed(), ErrorCode::limit, "next destination admission precedes its pending error");
    require(staged == 4 && failed_columns == 1, "admission failure leaves the same private prefix");
    reject_next = false;
    fail_prefix = true;
    rejects(write_failed(), ErrorCode::io, "earlier carrier transfer failure precedes later source error");
    require(staged == 3 && failed_columns == 1, "a failed prefix transfer emits no carrier");
    fail_prefix = false;
    allocation_failure = true;
    rejects(write_failed(), ErrorCode::limit, "speculative allocation failure follows its valid prefix");
    require(staged == 4 && failed_columns == 1, "allocation rejection settles the same private prefix");
}

/// Exact SQL point updates retain the index and untouched record versions across a disjoint rebase.
void update_through_public_sql(const std::filesystem::path& directory) {
    const auto path = directory / "sql-point-update.gsdb";
    constexpr auto kRows = paged::kMaxRowDirectoryLeafEntries + 1;
    constexpr std::string_view kLookup = "SELECT tick, signed_zero FROM tracked WHERE id = 5";
    constexpr auto kNegativeZero = std::uint64_t{1} << 63U;
    {
        const auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE tracked (id BIGINT PRIMARY KEY, payload TEXT, tick BIGINT, "
                              "signed_zero REAL) STORAGE ROW"));
        take(database.execute("CREATE TABLE independent (n BIGINT)"));
        std::string insert = "INSERT INTO tracked VALUES ";
        std::vector<Value> values(kRows, Value{-0.0});
        for (std::size_t row = 0; row < kRows; ++row) {
            if (row != 0) {
                insert += ", ";
            }
            insert += "(" + std::to_string(row) + ", 'before', 2, ?)";
        }
        require(take(database.execute(insert, std::span<const Value>{values})).affected_rows == kRows,
                "seed enough rows to grow the directory");
    }

    paged::Anchor old_anchor;
    paged::RootSet old_roots;
    paged::TableDescriptor old_table{};
    {
        const auto file = take(paged::File::open(path));
        old_anchor = take(file->anchor());
        old_roots = take(file->root_set());
        old_table = take(detail::read_paged_catalog_metadata(*file)).tables.back().table;
        const auto recovered = take(detail::recover_paged_catalog(*file));
        const auto& original = recovered.tables.at("tracked");
        auto stale = original;
        constexpr std::array<std::size_t, 1> column{3};
        std::array<Value, 1> opposite_zero{0.0};
        stale.delta.update_row(5, column, opposite_zero);
        rejects(detail::plan_catalog_primary_update(*file, "tracked", stale, original, 5),
                ErrorCode::corruption, "equal numeric values cannot replace an exact old record witness");
        require(take(file->anchor()) == old_anchor, "mismatched old bytes leave the base generation intact");
    }
    {
        const auto database = take(Database::open(path));
        auto prior = take(database.begin_transaction());
        auto writer = take(database.begin_transaction());
        require(take(writer.execute("UPDATE tracked SET tick = tick + 9 WHERE id = 5")).affected_rows == 1,
                "the logical point evaluator stages one non-key change");
        const auto failure = writer.execute("UPDATE tracked SET tick = 1 / 0 WHERE id = 5");
        require(!failure && failure.error().code == ErrorCode::invalid_argument &&
                    failure.error().message == "invalid BIGINT division",
                "the ordinary assignment diagnostic preserves the original private point witness");
        require(take(writer.query(kLookup)).rows.front().values.front() == Value{std::int64_t{11}},
                "private reads see the new value and retain the commit observation");
        take(database.execute("INSERT INTO independent VALUES (1)"));
        const auto prior_extent = std::filesystem::file_size(path);
        success(writer.commit());
        require(std::filesystem::file_size(path) - prior_extent == 7 * paged::kPageBytes,
                "publish just the record, two directory pages, descriptor, name and checkpoint roots");
        require(take(prior.query(kLookup)).rows.front().values.front() == Value{std::int64_t{2}},
                "the retained SQL reader sees its original row");
    }
    {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& current = metadata.tables.back().table;
        require(current.table_id == old_table.table_id && current.schema == old_table.schema &&
                    current.primary_index == old_table.primary_index &&
                    current.row_id_high_water == old_table.row_id_high_water &&
                    current.row_directory != old_table.row_directory,
                "point replacement shares the durable schema and key without reissuing identities");
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const Value key{std::int64_t{5}};
        const auto prior = take(detail::read_paged_primary_row(old_anchor, old_roots, "tracked", key, read));
        const auto successor = take(detail::read_paged_primary_row(*file, "tracked", key));
        require(prior && successor && prior->values[2] == Value{std::int64_t{2}} &&
                    successor->values[2] == Value{std::int64_t{11}} &&
                    std::bit_cast<std::uint64_t>(std::get<double>(successor->values[3])) == kNegativeZero,
                "both V3 roots retain exact typed bytes across restart");
    }
    const auto database = take(Database::open(path));
    const auto before_extent = std::filesystem::file_size(path);
    const std::string large_text(paged::kInlineTextBytes + 1, 'x');
    require(take(database.execute("UPDATE tracked SET payload = ? WHERE id = 5", large_text)).affected_rows ==
                    1 &&
                std::filesystem::file_size(path) - before_extent > 7 * paged::kPageBytes,
            "a result with overflow safely chooses ordinary typed publication");
}

/// Check the actual counted SQL writer and its retained generation on fragmented RowIds.
void counted_directory_rank_through_sql(const std::filesystem::path& directory) {
    constexpr std::size_t count = 2048;
    constexpr auto point =
        "UPDATE ranked SET payload = CASE WHEN id = 1000 THEN payload + 3 ELSE 0 END WHERE id = 1000";
    constexpr auto range = "UPDATE ranked SET payload = CASE WHEN id < 1402 THEN payload + 7 ELSE payload - "
                           "2 END WHERE id >= 1400 AND id <= 1403";
    const auto path = directory / "counted-rank.gsdb";
    const std::array<std::int64_t, 5> deleted{17, 510, 511, 512, 700};
    {
        const auto database = take(Database::open(path, {.max_workers = 1}));
        take(database.execute(
            "CREATE TABLE ranked (id BIGINT PRIMARY KEY NOT NULL, payload BIGINT NOT NULL) STORAGE ROW"));
        std::string sql = "INSERT INTO ranked VALUES ";
        for (std::size_t row = 0; row < count; ++row) {
            sql += (row != 0 ? ",(" : "(") + std::to_string(row) + "," + std::to_string(row * 2) + ")";
        }
        require(take(database.execute(sql)).affected_rows == count,
                "canonical seed reaches multiple counted leaves");
        auto erase = take(database.begin_transaction());
        for (const auto key : deleted) {
            require(take(erase.execute("DELETE FROM ranked WHERE id = ?", key)).affected_rows == 1,
                    "bounded erasure retains each predecessor RowId as a tombstone");
        }
        success(erase.commit());
        auto snapshot = take(database.begin_transaction());
        auto write = take(database.begin_transaction());
        require(take(write.execute(point)).affected_rows == 1,
                "gapped variable-work equality uses the exact point");
        const auto first_error =
            write.execute("UPDATE ranked SET payload = CASE WHEN id = 1401 THEN 1 / 0 ELSE payload + 1 END "
                          "WHERE id >= 1400 AND id <= 1403");
        require(!first_error && first_error.error().code == ErrorCode::invalid_argument &&
                    first_error.error().message == "invalid BIGINT division",
                "the counted range preserves the ordinary first reached assignment error");
        const auto unchanged =
            take(write.query("SELECT id,payload FROM ranked WHERE id >= 1400 AND id <= 1403 ORDER BY id"));
        require(unchanged.rows.size() == 4 && unchanged.rows.front().values[1] == Value{std::int64_t{2800}},
                "a rejected ranked range installs no partial replacement");
        require(take(write.execute(range)).affected_rows == 4,
                "bounded variable-work range stages exact ranked rows");
        const auto before_extent = std::filesystem::file_size(path);
        success(write.commit());
        require(std::filesystem::file_size(path) - before_extent < 32 * paged::kPageBytes,
                "small ranked updates preserve the existing directory and primary index paths");
        const auto old = take(snapshot.query("SELECT payload FROM ranked WHERE id=1000"));
        require(old.rows.size() == 1 && old.rows.front().values[0] == Value{std::int64_t{2000}},
                "ranked successor does not affect a pinned reader");
    }
    {
        const auto file = take(paged::File::open(path));
        const auto extent = take(detail::measure_paged_catalog(*file));
        const auto descriptor = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
        require(extent.tables.front().rows == count - deleted.size() &&
                    extent.tables.front().ranked_directory == descriptor.row_directory,
                "complete native reopen verification binds the exact counted directory authority");
        const auto anchor = take(file->anchor());
        const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        paged::RowDirectoryRankLookup rank{extent.tables.front().rows, descriptor.row_id_high_water};
        const auto located = take(paged::lookup_row_directory(descriptor.row_directory, anchor.identity,
                                                              descriptor.table_id, 1401, read, &rank));
        require(located && located->row_id == 1401 && rank.rank == 1400 - deleted.size(),
                "persistent rank counts live identities, excluding all five tombstones below the hit");
    }
    const auto reopened = take(Database::open(path, {.max_workers = 1}));
    const auto rows = take(reopened.query("SELECT id,payload FROM ranked ORDER BY id"));
    require(rows.rows.size() == count - deleted.size(), "exact reopened cardinality");
    std::size_t ordinal = 0;
    for (std::int64_t key = 0; key < static_cast<std::int64_t>(count); ++key) {
        if (std::ranges::find(deleted, key) != deleted.end()) {
            continue;
        }
        auto payload = key * 2;
        if (key == 1000) {
            payload += 3;
        }
        if (key >= 1400 && key <= 1403) {
            payload += key < 1402 ? 7 : -2;
        }
        require(rows.rows[ordinal++].values == std::vector<Value>{Value{key}, Value{payload}},
                "every reopened row matches the independent gapped mutation oracle");
    }
}

/// Exercise the persisted tuple index through creation, arbitrary mutation, consolidation and recovery.
void bigint_pair_index_through_sql(const std::filesystem::path& directory) {
    constexpr std::size_t count = paged::kMaxBigintPairLeafEntries + 19;
    const auto path = directory / "bigint-pair.gsdb";
    {
        const auto database =
            take(Database::open(path, {.max_workers = 1, .enable_paged_consolidation = true}));
        take(database.execute("CREATE TABLE pairs (a BIGINT NOT NULL, b BIGINT NOT NULL, payload TEXT, "
                              "PRIMARY KEY(b,a)) STORAGE HYBRID"));
        auto transaction = take(database.begin_transaction());
        std::string sql = "INSERT INTO pairs VALUES ";
        std::vector<Value> values;
        for (std::size_t slot = 0; slot < count; ++slot) {
            if (slot != 0) {
                sql += ',';
            }
            sql += "(?,?,?)";
            const auto key = static_cast<std::int64_t>(count - slot) - 1;
            values.emplace_back(key % 17);
            values.emplace_back(key / 17);
            values.emplace_back(std::to_string(key));
        }
        take(transaction.execute(sql, std::span<const Value>{values}));
        success(transaction.commit());
        const auto check = [&](std::int64_t a, std::int64_t b, std::string_view expected) {
            const std::array<Value, 2> args{a, b};
            const auto result = take(database.query("SELECT payload FROM pairs WHERE a=? AND b=?", args));
            require(result.rows.size() == 1 &&
                        result.rows.front().values == std::vector<Value>{Value{std::string{expected}}},
                    "pair point returns exact mixed payload in declaration order");
        };
        check(3, 5, "88");
        const std::array<Value, 2> tuple_args{std::int64_t{5}, std::int64_t{3}};
        const auto tuple = take(database.query("SELECT payload FROM pairs WHERE (b,a)=(?,?)", tuple_args));
        require(tuple.rows.size() == 1 &&
                    tuple.rows.front().values == std::vector<Value>{Value{std::string{"88"}}},
                "tuple equality matches conjunction");
        const std::array<Value, 2> absent_args{std::int64_t{-1}, std::int64_t{5}};
        require(take(database.query("SELECT payload FROM pairs WHERE a=? AND b=?", absent_args)).rows.empty(),
                "existing prefix with absent member returns no row");
        rejects(database.execute("INSERT INTO pairs VALUES (3,5,'duplicate')"), ErrorCode::constraint,
                "persistent pair uniqueness still rejects duplicates atomically");
        auto pinned = take(database.begin_transaction());
        take(database.execute("UPDATE pairs SET a=20,payload='changed' WHERE a=3 AND b=5"));
        check(20, 5, "changed");
        require(
            take(pinned.query("SELECT payload FROM pairs WHERE a=3 AND b=5")).rows.front().values.front() ==
                Value{std::string{"88"}},
            "old snapshot retains the exact earlier tuple index");
        pinned.rollback();
        take(database.execute("DELETE FROM pairs WHERE a=4 AND b=5"));
        require(take(database.query("SELECT payload FROM pairs WHERE a=4 AND b=5")).rows.empty(),
                "unordered pair DELETE rebuilds the exact index");
        success(database.consolidate());
        check(20, 5, "changed");
        take(database.reclaim_pages());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& table = metadata.tables.front().table;
        require(!table.primary_index.is_null(), "reclamation retains the pair root");
        paged::PageImage image;
        success(file->read_page(table.primary_index, paged::PageKind::index, image));
        const auto node = take(
            paged::PrimaryIndexView::open(image, table.primary_index, take(file->anchor()).identity,
                                          {table.table_id, table.schema_version, SqlType::bigint, 1, 0}));
        require(node.height() == 1, "pair rows cross a physical leaf boundary");
        const auto summary = take(detail::read_paged_catalog(*file));
        require(summary.live_rows == count - 1 && summary.primary_keys == count - 1,
                "full checked catalog covers every pair entry and live row");
        const auto recovered = take(detail::recover_paged_catalog(*file));
        require(recovered.tables.at("pairs").row_ids.size() == count - 1,
                "recovery resolves every tuple to a live RowId");
    }
    const auto reopened = take(Database::open(path));
    const auto point = take(reopened.query("SELECT payload FROM pairs WHERE a=20 AND b=5"));
    require(point.rows.size() == 1 && point.rows.front().values.front() == Value{std::string{"changed"}},
            "reopened pair lookup retains the exact updated coordinate");
    take(reopened.execute("DELETE FROM pairs"));
    require(take(reopened.query("SELECT a FROM pairs")).rows.empty(),
            "whole-table delete removes the tuple root");
}

/// Both normal SQL entry points publish directory tombstones and a bounded pair-index copy.
void pair_delete_path_copy_sql(const std::filesystem::path& directory) {
    constexpr std::int64_t count = 2600;
    const auto path = directory / "pair-delete-copy.gsdb";
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        take(db.execute("CREATE TABLE pairs (a BIGINT NOT NULL, b BIGINT NOT NULL, payload BIGINT NOT NULL, "
                        "PRIMARY KEY(b,a))"));
        auto load = take(db.begin_transaction());
        for (std::int64_t start = 0; start < count; start += 100) {
            std::string sql = "INSERT INTO pairs VALUES ";
            std::vector<Value> values;
            for (std::int64_t i = start; i < std::min(start + 100, count); ++i) {
                if (i != start) {
                    sql += ',';
                }
                sql += "(?,?,?)";
                values.insert(values.end(), {Value{i % 10}, Value{i / 10}, Value{i}});
            }
            take(load.execute(sql, values));
        }
        success(load.commit());
        auto pinned = take(db.begin_transaction());
        const auto prior = std::filesystem::file_size(path);
        require(take(db.execute("DELETE FROM pairs WHERE a=0 AND b=60")).affected_rows == 1,
                "direct pair erase removes its selected row");
        const auto direct = std::filesystem::file_size(path);
        require(direct - prior <= 9 * paged::kPageBytes,
                "ordered direct DELETE copies a bounded fresh directory and pair path");
        auto unchanged_key = take(db.begin_transaction());
        require(take(unchanged_key.execute("UPDATE pairs SET payload=payload+1 WHERE a=2 AND b=100"))
                        .affected_rows == 1,
                "a selected pair UPDATE retains its original key");
        success(unchanged_key.commit());
        const auto unchanged = std::filesystem::file_size(path);
        require(unchanged - direct <= 8 * paged::kPageBytes,
                "same-key pair UPDATE copies the record and directory without rebuilding its index");
        auto changed_key = take(db.begin_transaction());
        require(
            take(changed_key.execute("UPDATE pairs SET b=190,a=-1,payload=payload+10000 WHERE a=8 AND b=60"))
                    .affected_rows == 1,
            "a selected pair UPDATE changes the key across distant leaf ranges");
        success(changed_key.commit());
        const auto changed = std::filesystem::file_size(path);
        require(changed - unchanged <= 12 * paged::kPageBytes,
                "key-changing pair UPDATE publishes only the row and two checked index paths");
        auto duplicate = take(db.begin_transaction());
        rejects(duplicate.execute("UPDATE pairs SET a=0 WHERE a=-1 AND b=190"), ErrorCode::constraint,
                "ordinary pair uniqueness rejects a duplicate before its copied path can publish");
        duplicate.rollback();
        require(std::filesystem::file_size(path) == changed &&
                    take(db.query("SELECT payload FROM pairs WHERE a=8 AND b=60")).rows.empty() &&
                    take(db.query("SELECT payload FROM pairs WHERE a=-1 AND b=190")).rows.front().values ==
                        std::vector<Value>{Value{std::int64_t{10608}}} &&
                    take(pinned.query("SELECT payload FROM pairs WHERE a=8 AND b=60")).rows.front().values ==
                        std::vector<Value>{Value{std::int64_t{608}}} &&
                    take(pinned.query("SELECT payload FROM pairs WHERE a=2 AND b=100")).rows.front().values ==
                        std::vector<Value>{Value{std::int64_t{1002}}},
                "duplicate rollback and pinned original pair mappings retain the exact images");
        auto mutation = take(db.begin_transaction());
        require(take(mutation.execute("DELETE FROM pairs WHERE a=1 AND b=120")).affected_rows == 1,
                "explicit pair erase removes its selected row");
        success(mutation.commit());
        require(std::filesystem::file_size(path) - changed <= 9 * paged::kPageBytes,
                "explicit DELETE publishes only the bounded copied paths after pair updates");
        require(take(db.query("SELECT payload FROM pairs WHERE a=0 AND b=60")).rows.empty() &&
                    take(db.query("SELECT payload FROM pairs WHERE a=1 AND b=120")).rows.empty(),
                "both exact pair slots are absent from the successor");
        require(take(pinned.query("SELECT payload FROM pairs WHERE a=0 AND b=60")).rows.front().values ==
                        std::vector<Value>{Value{std::int64_t{600}}} &&
                    take(pinned.query("SELECT payload FROM pairs WHERE a=1 AND b=120")).rows.front().values ==
                        std::vector<Value>{Value{std::int64_t{1201}}},
                "a pinned snapshot retains both removed mappings and row bytes");
        pinned.rollback();
    }
    {
        const auto file = take(paged::File::open(path));
        const auto census = take(detail::read_paged_catalog(*file));
        require(census.live_rows == count - 2 && census.primary_keys == count - 2 && census.tombstones == 2,
                "reopen checks the two preserved tombstone identities and surviving pair mappings");
    }
    const auto reopened = take(Database::open(path));
    const auto rows = take(reopened.query("SELECT b,a,payload FROM pairs ORDER BY b,a"));
    require(rows.rows.size() == count - 2, "pair delete oracle has exact survivor cardinality");
    std::vector<std::array<std::int64_t, 3>> expected;
    expected.reserve(static_cast<std::size_t>(count - 2));
    for (std::int64_t i = 0; i < count; ++i) {
        if (i == 600 || i == 1201) {
            continue;
        }
        if (i == 608) {
            expected.push_back({190, -1, 10608});
        } else {
            expected.push_back({i / 10, i % 10, i + static_cast<std::int64_t>(i == 1002)});
        }
    }
    std::ranges::sort(expected);
    for (std::size_t ordinal = 0; ordinal < expected.size(); ++ordinal) {
        const auto& row = expected[ordinal];
        require(rows.rows[ordinal].values == std::vector<Value>{Value{row[0]}, Value{row[1]}, Value{row[2]}},
                "the complete pair oracle retains every unrelated tuple and selected replacement");
    }
}

/// A metadata-only prefix cannot remain attached to the row-backed survivor after erasure.
void pair_erase_after_metadata_consolidation(const std::filesystem::path& directory) {
    const auto path = directory / "pair-metadata-erase.gsdb";
    constexpr auto select = "SELECT b,a,payload FROM pairs ORDER BY b,a";
    const std::vector<Row> original{
        {{Value{1}, Value{0}, Value{std::string{"first"}}}},
        {{Value{1}, Value{1}, Value{std::string{"removed"}}}},
        {{Value{2}, Value{0}, Value{std::string{"third"}}}},
        {{Value{2}, Value{1}, Value{std::string{"fourth"}}}},
    };
    auto expected = original;
    expected.erase(expected.begin() + 1);
    const auto check = [](const QueryResult& result, std::span<const Row> rows) {
        require(std::ranges::equal(result.rows, rows, {}, &Row::values, &Row::values),
                "metadata-only pair mutation preserves every expected tuple and payload");
    };
    {
        const auto db = take(Database::open(path, {.max_workers = 1, .enable_paged_consolidation = true}));
        take(db.execute("CREATE TABLE pairs (a BIGINT NOT NULL,b BIGINT NOT NULL,payload TEXT,"
                        "PRIMARY KEY(b,a)) STORAGE HYBRID"));
        take(db.execute("INSERT INTO pairs VALUES (0,1,'first'),(1,1,'removed'),"
                        "(0,2,'third'),(1,2,'fourth')"));
        success(db.consolidate());
        check(take(db.query(select)), original);
    }
    const auto descriptor = [&] {
        const auto file = take(paged::File::open(path));
        return take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
    };
    const auto before = descriptor();
    require(before.segment_manifest.is_null() && before.consolidated_rows == original.size(),
            "the mixed pair table starts with an actual metadata-only consolidated prefix");
    {
        const auto db = take(Database::open(path, {.max_workers = 1, .enable_paged_consolidation = true}));
        auto pinned = take(db.begin_transaction());
        require(take(db.execute("DELETE FROM pairs WHERE a=1 AND b=1")).affected_rows == 1,
                "the direct DELETE removes exactly one indexed pair from the logical prefix");
        check(take(db.query(select)), expected);
        check(take(pinned.query(select)), original);
    }
    const auto erased = descriptor();
    require(erased.consolidated_rows == 0 && erased.segment_manifest.is_null() &&
                erased.row_id_high_water == before.row_id_high_water &&
                erased.data_revision() > before.data_revision(),
            "direct pair erasure clears the logical prefix and preserves stable identity authority");
    {
        const auto file = take(paged::File::open(path));
        const auto census = take(detail::read_paged_catalog(*file));
        require(census.live_rows == expected.size() && census.primary_keys == expected.size() &&
                    census.tombstones == 1,
                "the reopened catalog verifies the bounded pair path, removed identity and index relation");
        const auto recovered = take(detail::recover_paged_catalog(*file));
        const auto& ids = recovered.tables.at("pairs").row_ids;
        require(ids.size() == 3 && ids.id_at(0) == 1 && ids.id_at(1) == 3 && ids.id_at(2) == 4,
                "the pair erasure leaves every surviving RowId unchanged");
    }
    {
        const auto db = take(Database::open(path, {.max_workers = 1, .enable_paged_consolidation = true}));
        success(db.consolidate());
        auto update = take(db.begin_transaction());
        require(
            take(update.execute("UPDATE pairs SET a=-1,payload='changed' WHERE a=0 AND b=2")).affected_rows ==
                1,
            "the ordinary pair UPDATE reaches the metadata-only predecessor");
        success(update.commit());
        expected[1].values[1] = Value{-1};
        expected[1].values[2] = Value{std::string{"changed"}};
        check(take(db.query(select)), expected);
    }
    require(descriptor().consolidated_rows == 0, "metadata-only pair UPDATE also clears the old prefix");
    const auto reopened = take(Database::open(path));
    check(take(reopened.query(select)), expected);
}

/// Complete canonical pair construction authority stays bound to its acknowledged epoch and budget.
void checked_pair_construction(const std::filesystem::path& directory) {
    constexpr std::size_t count = 16;
    const auto path = directory / "pair-construction.gsdb";
    const std::array columns{Column{"a", SqlType::bigint, false, false},
                             Column{"b", SqlType::bigint, false, false},
                             Column{"payload", SqlType::bigint, false, false}};
    constexpr std::array<std::size_t, 2> keys{1, 0};
    detail::PagedTableBuffer rows(columns.size());
    for (std::size_t i = 0; i < count; ++i) {
        success(rows.append(i + 1, Row{{static_cast<std::int64_t>(i), std::int64_t{4}, std::int64_t{42}}}));
    }
    detail::PagedTableBindingCache bindings;
    constexpr paged::BigintPairKey missing{4, -1};
    const detail::PagedTableWrite write{
        .name = "pairs",
        .columns = columns,
        .primary_key_columns = keys,
        .storage = StorageMode::row,
        .row_id_high_water = count,
        .consolidated_rows = 0,
        .row_count = count,
        .read = {},
        .read_key_ordinal = [](std::size_t ordinal) -> Result<std::size_t> { return ordinal; },
        .private_rows = &rows};
    {
        const auto file = take(paged::File::open_or_create(path, kDatabase));
        const auto base = take(file->pin_root_epoch());
        const auto plan = take(detail::plan_paged_table_replacements(*file, *base, std::span{&write, 1}));
        require(plan.pair_constructions().front() && plan.pair_constructions().front()->rows == count &&
                    plan.pair_constructions().front()->inline_bigints,
                "complete immutable private pair construction certifies every live tuple and inline record");
        success(detail::publish_paged_catalog(*file, plan, &bindings));
        const auto owner = take(file->pin_root_epoch());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file, *owner, {}));
        const auto& descriptor = metadata.tables.front().table;
        auto source = take(detail::PagedTableCursor::open(owner, "pairs", *file, {}, &bindings));
        require(source.has_checked_pair_construction(descriptor, count) &&
                    !source.has_checked_pair_construction(descriptor, count + 1),
                "the exact descriptor and row count determine pair construction authority");
        auto altered = descriptor;
        ++altered.row_id_high_water;
        require(!source.has_checked_pair_construction(altered, count),
                "an unrelated descriptor cannot borrow the pair construction");
        require(!take(std::move(source).find_bigint_pair_terminal(missing)),
                "a certified terminal pair miss returns the checked empty relation");
        detail::PagedTableBindingCache lane;
        lane.inherit_constructions(bindings);
        auto inherited = take(detail::PagedTableCursor::open(owner, "pairs", *file, {}, &lane));
        require(inherited.has_checked_pair_construction(descriptor, count),
                "an independent reader lane shares only the acknowledged immutable pair proof");
        const auto compare = [&](detail::PagedTableReadLimits limits) {
            auto run = [&](detail::PagedTableBindingCache* cache) -> Result<std::optional<Row>> {
                auto cursor = detail::PagedTableCursor::open(owner, "pairs", *file, limits, cache);
                if (!cursor) {
                    return std::unexpected(std::move(cursor.error()));
                }
                if (cache) {
                    return std::move(*cursor).find_bigint_pair_terminal(missing);
                }
                return cursor->find_bigint_pair(missing);
            };
            const auto checked = run(nullptr);
            const auto optimized = run(&lane);
            require(checked.has_value() == optimized.has_value(), "terminal pair proof preserves admission");
            if (checked) {
                require(!*checked && !*optimized, "ordinary and terminal native pair misses agree");
            } else {
                require(checked.error().code == optimized.error().code &&
                            checked.error().message == optimized.error().message,
                        "tight pair budgets preserve the original first failure");
            }
        };
        compare({.max_row_visits = count - 1});
        compare({.row_bytes = 26});
        for (std::uint64_t pages = 0; pages <= 12; ++pages) {
            compare({.max_page_reads = pages});
        }
        auto replayable = take(detail::PagedTableCursor::open(owner, "pairs", *file, {}, &bindings));
        require(!take(replayable.find_bigint_pair(missing)),
                "ordinary pair cursor retains its exact traversal");
        success(replayable.rewind());
        require(take(replayable.count()) == count, "ordinary pair cursor remains replayable");
    }
    const auto reopened = take(paged::File::open(path));
    const auto owner = take(reopened->pin_root_epoch());
    const auto metadata = take(detail::read_paged_catalog_metadata(*reopened, *owner, {}));
    auto unproved = take(
        detail::PagedTableCursor::open(owner, "pairs", *reopened, {.max_row_visits = count - 1}, &bindings));
    require(!unproved.has_checked_pair_construction(metadata.tables.front().table, count),
            "reopened file owner cannot borrow a previous construction witness");
    rejects(std::move(unproved).find_bigint_pair_terminal(missing), ErrorCode::limit,
            "a reopened owner confirms its unproved first miss under the actual visit budget");
}

/// A bounded pair overlay composes with the ordinary private transaction and stale-table contracts.
void checked_pair_private_mutation(const std::filesystem::path& directory) {
    const auto path = directory / "pair-private-mutation.gsdb";
    constexpr auto select = "SELECT b,a,payload FROM pairs ORDER BY b,a";
    const std::vector<Row> original{
        {{Value{1}, Value{0}, Value{10}}},
        {{Value{1}, Value{1}, Value{11}}},
        {{Value{2}, Value{0}, Value{20}}},
        {{Value{2}, Value{1}, Value{21}}},
    };
    auto expected = original;
    const auto check = [](const QueryResult& result, std::span<const Row> rows) {
        require(std::ranges::equal(result.rows, rows, {}, &Row::values, &Row::values),
                "the complete private pair relation retains its expected tuples and payloads");
    };
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        take(db.execute("CREATE TABLE marker (id BIGINT PRIMARY KEY,value BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO marker VALUES (1,0)"));
        take(db.execute("CREATE TABLE pairs (a BIGINT NOT NULL,b BIGINT NOT NULL,payload BIGINT NOT NULL,"
                        "PRIMARY KEY(b,a))"));
        auto seed = take(db.begin_transaction());
        take(seed.execute("INSERT INTO pairs VALUES (0,1,10),(1,1,11),(0,2,20),(1,2,21)"));
        success(seed.commit());
        const auto compare_error = [&](std::string_view bounded, std::string_view ordinary,
                                       std::span<const Value> parameters, ErrorCode code,
                                       std::string_view message) {
            auto fast = take(db.begin_transaction());
            auto slow = take(db.begin_transaction());
            const auto checked = fast.execute(bounded, parameters);
            const auto reference = slow.execute(ordinary, parameters);
            require(!checked && !reference && checked.error().code == code &&
                        reference.error().code == code && checked.error().message == message &&
                        reference.error().message == message,
                    message);
            check(take(fast.query(select)), original);
            check(take(slow.query(select)), original);
        };
        const std::array excess{Value{1}, Value{0}, Value{99}};
        compare_error("UPDATE pairs SET a=1 WHERE b=? AND a=?",
                      "UPDATE pairs SET a=1 WHERE b=? AND a=? AND 1=1", excess, ErrorCode::constraint,
                      "duplicate PRIMARY KEY");
        compare_error("UPDATE pairs SET payload=payload+9223372036854775807,a=1 WHERE b=? AND a=?",
                      "UPDATE pairs SET payload=payload+9223372036854775807,a=1 WHERE b=? AND a=? AND 1=1",
                      excess, ErrorCode::invalid_argument, "BIGINT overflow");
        auto pinned = take(db.begin_transaction());
        auto first = take(db.begin_transaction());
        require(take(first.execute("UPDATE pairs SET b=9,a=-2,payload=payload+100 WHERE (a,b)=(0,1)"))
                        .affected_rows == 1,
                "an exact pair UPDATE changes both key members in the selected private row");
        expected.erase(expected.begin());
        expected.push_back({{Value{9}, Value{-2}, Value{110}}});
        check(take(first.query(select)), expected);
        require(take(first.execute("UPDATE pairs SET payload=payload+1 WHERE a=-2 AND b=9")).affected_rows ==
                    1,
                "a follow-on logical mutation consumes the exact reconstructed private pair source");
        expected.back().values[2] = Value{111};
        check(take(first.query(select)), expected);
        success(first.commit());
        check(take(db.query(select)), expected);
        check(take(pinned.query(select)), original);
        pinned.rollback();
    }
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        // The reopened transaction obtains a fully checked checkpoint before its bounded hit.
        auto erased = take(db.begin_transaction());
        require(take(erased.execute("DELETE FROM pairs WHERE 2=b AND 0=a")).affected_rows == 1,
                "a reflected exact pair DELETE removes the original stable row");
        expected.erase(expected.begin() + 1);
        check(take(erased.query(select)), expected);
        require(take(erased.execute("INSERT INTO pairs VALUES (2,2,22)")).affected_rows == 1,
                "a following append consumes the reconstructed erasure rather than the old base");
        expected.insert(expected.begin() + 2, Row{{Value{2}, Value{2}, Value{22}}});
        success(erased.commit());
        check(take(db.query(select)), expected);
        const std::array null_pair{Value{}, Value{2}};
        require(take(db.execute("DELETE FROM pairs WHERE a=? AND b=?", null_pair)).affected_rows == 0,
                "an exact pair NULL comparison retains the ordinary UNKNOWN result");
        check(take(db.query(select)), expected);
        // The acknowledged no-op retains complete pair authority. Stage the stale hit
        // under that owner before another selected mutation advances its table revision.
        auto stale = take(db.begin_transaction());
        take(stale.execute("UPDATE pairs SET payload=0 WHERE a=-2 AND b=9"));
        take(db.execute("UPDATE pairs SET payload=99 WHERE b=1 AND a=1"));
        rejects(stale.commit(), ErrorCode::conflict, "a bounded pair keeps conservative table dependencies");
        expected.front().values[2] = Value{99};
        check(take(db.query(select)), expected);
        auto unrelated = take(db.begin_transaction());
        require(
            take(unrelated.execute("UPDATE pairs SET payload=payload+1 WHERE b=9 AND a=-2")).affected_rows ==
                1,
            "prepare one selected pair before an unrelated publication");
        take(db.execute("UPDATE marker SET value=1 WHERE id=1"));
        success(unrelated.commit());
        expected.back().values[2] = Value{112};
        check(take(db.query(select)), expected);
        require(take(db.query("SELECT value FROM marker")).rows.front().values ==
                    std::vector<Value>{Value{1}},
                "ordinary stale fallback keeps the disjoint table publication");
        require(take(db.execute("DELETE FROM pairs WHERE (b,a)=(2,2)")).affected_rows == 1,
                "the autocommit exact pair DELETE uses the ordinary public transaction boundary");
        expected.erase(expected.begin() + 2);
        check(take(db.query(select)), expected);
        success(db.checkpoint());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto checked = take(detail::read_paged_catalog(*file));
        require(checked.live_rows == expected.size() + 1 && checked.primary_keys == checked.live_rows,
                "reopen checks the complete pair and marker catalog relations");
        const auto recovered = take(detail::recover_paged_catalog(*file));
        const auto& ids = recovered.tables.at("pairs").row_ids;
        require(ids.size() == 3 && ids.id_at(0) == 1 && ids.id_at(1) == 2 && ids.id_at(2) == 4 &&
                    ids.high_water() == 5,
                "private and public pair mutations preserve original and allocated RowId authority");
    }
    const auto reopened = take(Database::open(path));
    check(take(reopened.query(select)), expected);
}

} // namespace

int main(int argc, char** argv) try {
    const glifistore::test::ScratchDirectory scratch;
    if (argc != 1) {
        if (argc != 2) {
            throw std::runtime_error("unknown paged catalog writer test profile");
        }
        const auto profile = std::string_view{argv[1]};
        if (profile == "--counted-directory-rank") {
            counted_directory_rank_through_sql(scratch.path());
        } else if (profile == "--incremental-column-groups") {
            incremental_column_groups(scratch.path());
            compound_peer_overlay(scratch.path());
        } else if (profile == "--incremental-mixed-groups") {
            incremental_coordinate_groups(scratch.path(), true);
        } else if (profile == "--incremental-geometry-fallback") {
            incremental_coordinate_groups(scratch.path(), false);
        } else if (profile == "--incremental-nullable-groups") {
            incremental_coordinate_groups(scratch.path(), true, true);
        } else if (profile == "--pair-publication") {
            bigint_pair_index_through_sql(scratch.path());
            pair_delete_path_copy_sql(scratch.path());
            pair_erase_after_metadata_consolidation(scratch.path());
            checked_pair_construction(scratch.path());
            checked_pair_private_mutation(scratch.path());
        } else {
            throw std::runtime_error("unknown paged catalog writer test profile");
        }
        return EXIT_SUCCESS;
    }
    publish_and_reopen(scratch.path());
    tail_intent_catalog_root(scratch.path());
    small_deferred_sparse_root(scratch.path());
    typed_coordinate_consolidation(scratch.path());
    publish_streamed_replacements(scratch.path());
    checked_private_bigint_stream(scratch.path(), 30, 600, StorageMode::row);
    checked_private_bigint_stream(scratch.path(), 3, paged::column_segment_group_rows() + 5,
                                  StorageMode::column);
    restore_private_append_prefix();
    restore_buffered_row_frames();
    reject_private_preparation(scratch.path());
    direct_delete_payload_accounting(scratch.path());
    erase_and_reopen(scratch.path());
    erase_at_full_name_probe_budget(scratch.path());
    stage_sql_successors(scratch.path());
    raw_consolidation_exact_content(scratch.path());
    erase_through_public_sql(scratch.path());
    packed_directory_runs(scratch.path());
    relative_record_runs(scratch.path());
    dense_leaf_transfer(scratch.path(), StorageMode::row);
    dense_leaf_transfer(scratch.path(), StorageMode::column);
    checked_dense_construction(scratch.path(), StorageMode::row);
    checked_dense_construction(scratch.path(), StorageMode::column);
    hybrid_segment_and_record_pages(scratch.path());
    packed_primary_index_order(scratch.path(), false);
    packed_primary_index_order(scratch.path(), true);
    checked_consolidation(scratch.path());
    consolidation_name_merge(scratch.path() / "consolidation-merge.gsdb", false);
    consolidation_name_merge(scratch.path() / "consolidation-conflict.gsdb", true);
    checked_parallel_segment();
    update_through_public_sql(scratch.path());
    return EXIT_SUCCESS;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
