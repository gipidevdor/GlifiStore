// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "catalog/paged_catalog_identity.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "core/paged_transaction.hpp"
#include "core/sql_row_ids.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"
#include "scratch_directory.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/epochs.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/primary_insert.hpp"
#include "storage/paged/rows.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <latch>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace {

using namespace glifistore;
namespace paged = glifistore::storage::paged;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(Result<T> value) {
    if (!value) {
        throw std::runtime_error(value.error().message);
    }
    return std::move(*value);
}

void success(Result<void> value) {
    if (!value) {
        throw std::runtime_error(value.error().message);
    }
}

template <typename T> void reject(const Result<T>& value, ErrorCode code, std::string_view message) {
    require(!value && value.error().code == code, message);
}

std::string read_bytes(const std::filesystem::path& path) {
    const std::ifstream input(path, std::ios::binary);
    require(input.good(), "open file for verification");
    return std::string(std::istreambuf_iterator<char>(input.rdbuf()), std::istreambuf_iterator<char>());
}

void write_bytes(const std::filesystem::path& path, std::string_view bytes) {
    std::ofstream output(path, std::ios::binary);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    require(output.good(), "write format rejection fixture");
}

/// A checked clone must reject both damaged physical pages and inconsistent logical indexes.
void reject_corrupt_backup(const Database& db, const std::filesystem::path& source) {
    const auto target = std::filesystem::path(source.string() + ".copy");
    const auto wal = std::filesystem::path(target.string() + ".wal");
    reject(db.check_integrity(), ErrorCode::corruption,
           "full verification rejects the corrupt current graph");
    reject(db.backup_to(target), ErrorCode::corruption, "a damaged graph cannot authorize a backup");
    require(!std::filesystem::exists(target) && !std::filesystem::exists(wal),
            "rejected verification publishes neither destination file");
}

/// Check the destination pair independently before attempting a fresh backup.
void backup_destination_guards(const std::filesystem::path& directory) {
    const auto source = directory / "backup-guards.gsdb";
    const auto destination = directory / "backup-existing.gsdb";
    const auto wal = std::filesystem::path(destination.string() + ".wal");
    const auto memory = take(Database::open(":memory:"));
    reject(memory.check_integrity(), ErrorCode::unsupported,
           "physical verification requires durable storage");
    reject(memory.backup_to(destination), ErrorCode::unsupported, "a memory owner has no durable image");
    require(!std::filesystem::exists(destination) && !std::filesystem::exists(wal),
            "memory rejection leaves both names free");
    const auto db = take(Database::open(source));
    take(db.execute("CREATE TABLE inventory (id BIGINT PRIMARY KEY)"));
    success(db.checkpoint());
    constexpr std::string_view original = "prior user file";
    write_bytes(destination, original);
    reject(db.backup_to(destination), ErrorCode::conflict, "an existing main file blocks backup");
    require(read_bytes(destination) == original && !std::filesystem::exists(wal),
            "the existing main file and missing sidecar are preserved");
    const auto other = directory / "backup-orphan.gsdb";
    const auto orphan = std::filesystem::path(other.string() + ".wal");
    write_bytes(orphan, original);
    reject(db.backup_to(other), ErrorCode::conflict, "an existing sidecar alone blocks backup");
    require(!std::filesystem::exists(other) && read_bytes(orphan) == original,
            "backup preserves the orphaned sidecar and absent main");
    success(db.check_integrity());
}

/// Verify the current durable view without retiring redo, then copy exactly that committed view.
void backup_committed_generation(const std::filesystem::path& path, bool deferred) {
    const auto wal = std::filesystem::path(path.string() + ".wal");
    const auto copy = std::filesystem::path(path.string() + ".copy");
    const auto copy_wal = std::filesystem::path(copy.string() + ".wal");
    const auto source =
        take(Database::open(path, {.retain_small_redo = !deferred, .enable_deferred_checkpoint = deferred}));
    take(source.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
    take(source.execute("INSERT INTO edits VALUES (1, 10)"));
    success(source.checkpoint());
    const auto base = read_bytes(path).substr(0, paged::kDataOffset);
    auto old = take(source.begin_transaction());
    take(source.execute("UPDATE edits SET amount = 11 WHERE id = 1"));
    auto writer = take(source.begin_transaction());
    take(writer.execute("UPDATE edits SET amount = 12 WHERE id = 1"));
    const auto main = read_bytes(path);
    const auto redo = read_bytes(wal);
    require(!redo.empty() && (main.substr(0, paged::kDataOffset) == base) == deferred,
            "the chosen profile retains redo with its expected home boundary");
    success(source.check_integrity());
    require(read_bytes(path) == main && read_bytes(wal) == redo,
            "integrity checking leaves both acknowledged files byte-identical");
    success(source.backup_to(copy));
    require(read_bytes(wal).empty() && read_bytes(copy_wal).empty() && read_bytes(copy) == read_bytes(path) &&
                !std::filesystem::equivalent(path, copy),
            "backup settles mandatory redo and publishes an independent exact image with an empty WAL");
    constexpr auto sql = "SELECT amount FROM edits WHERE id = 1";
    const auto amount = [&](auto& owner) { return take(owner.query(sql)).rows.at(0).values.at(0); };
    const auto clone = take(Database::open(copy));
    success(clone.check_integrity());
    require(amount(old) == Value{10} && amount(source) == Value{11} && amount(clone) == Value{11} &&
                amount(writer) == Value{12},
            "backup takes the current committed generation while preserving both private views");
    success(writer.commit());
    old.rollback();
    require(amount(source) == Value{12} && amount(clone) == Value{11},
            "later source publication cannot alter an open copy");
}

/// Model a fragmented row sequence, its pinned predecessor and exhausted identity space.
void stable_identity_runs() {
    detail::SqlRowIds ids;
    for (const auto id : {2, 3, 5, 6, 9}) {
        success(ids.append_recovered(static_cast<std::uint64_t>(id)));
    }
    success(ids.finish_recovery(12));
    const auto previous = ids;
    success(ids.erase_one(2));
    success(ids.erase_one(0));
    success(ids.erase_one(2));
    success(ids.append(2));
    const std::array<std::uint64_t, 4> expected{3, 6, 13, 14};
    std::size_t next_run = 0;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        require(ids.id_at(index) == expected[index] &&
                    ids.id_at_increasing(index, next_run) == expected[index] &&
                    ids.ordinal_of(expected[index]) == index,
                "read and inverse lookup agree on every surviving coordinate");
    }
    require(ids.size() == expected.size() && ids.high_water() == 14 && !ids.ordinal_of(4) &&
                !ids.ordinal_of(12) && previous.size() == 5 && previous.id_at(2) == 5,
            "shared predecessor and sparse gaps retain their own identities");
    success(ids.finish_recovery(std::numeric_limits<std::uint64_t>::max()));
    reject(ids.append(1), ErrorCode::limit, "row identity overflow is a recoverable rejection");
    require(ids.size() == expected.size() && ids.id_at(3) == 14,
            "identity admission failure leaves previously prepared live rows intact");
}

/// Earlier files and the existing sidecar retain their original bytes after rejection by SQL.
void reject_prior_format(const std::filesystem::path& path) {
    std::string main(paged::kDataOffset, '\0');
    main.replace(0, 8, "GLIFR002");
    main.replace(paged::kPageBytes, 8, "GLIFR002");
    auto wal = path;
    wal += ".wal";
    constexpr std::string_view prior_wal = "old sidecar contents";
    write_bytes(path, main);
    reject(Database::open(path), ErrorCode::corruption, "public SQL rejects an earlier main");
    require(read_bytes(path) == main && !std::filesystem::exists(wal), "rejection creates no sidecar");
    write_bytes(wal, prior_wal);
    reject(Database::open(path), ErrorCode::corruption, "public SQL rejects before sidecar recovery");
    require(read_bytes(path) == main && read_bytes(wal) == prior_wal, "old files are preserved");
}

/// Ordinary SQL uses one checked V3 commit for ROW, COLUMN and HYBRID.
void transact_and_reopen(const std::filesystem::path& path) {
    const std::string note(70'000, 'x');
    {
        const auto db = take(Database::open(path));
        auto initial = take(db.begin_transaction());
        take(initial.execute("CREATE TABLE facts (id BIGINT PRIMARY KEY, label TEXT) STORAGE ROW"));
        take(initial.execute(
            "CREATE TABLE dims (name TEXT, number BIGINT, PRIMARY KEY (name, number)) STORAGE HYBRID"));
        take(initial.execute("CREATE TABLE log_rows (body TEXT) STORAGE COLUMN"));
        take(initial.execute("INSERT INTO facts VALUES (30, ?), (10, NULL), (20, 'kept')", note));
        take(initial.execute("INSERT INTO dims VALUES ('a', 10), ('a', 20), ('b', 30)"));
        take(initial.execute("INSERT INTO log_rows VALUES ('one'), ('two')"));
        success(initial.commit());

        auto old = take(db.begin_transaction());
        auto left = take(db.begin_transaction());
        auto right = take(db.begin_transaction());
        auto competing = take(db.begin_transaction());
        take(left.execute("UPDATE facts SET label = 'ten' WHERE id = 10"));
        take(left.execute("DELETE FROM facts WHERE id = 30"));
        take(left.execute("INSERT INTO facts VALUES (40, 'new')"));
        take(right.execute("INSERT INTO dims VALUES ('c', 40)"));
        take(competing.execute("DELETE FROM facts WHERE id = 20"));
        success(left.commit());
        success(right.commit());
        reject(competing.commit(), ErrorCode::conflict, "overlapping V3 commit detects the changed table");
        const auto earlier = take(old.query("SELECT label FROM facts WHERE id = 30"));
        require(earlier.rows.size() == 1 && earlier.rows.front().values.front() == Value{note},
                "pinned SQL snapshot retains the older overflow value");

        auto rolled_back = take(db.begin_transaction());
        take(rolled_back.execute("DELETE FROM facts"));
        rolled_back.rollback();
        success(db.consolidate());
        take(db.execute("INSERT INTO log_rows VALUES ('three')"));
    }

    {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.table_id_high_water == 3 && metadata.tables.size() == 3,
                "three tables are reachable from the single V3 root");
        const detail::PagedCatalogReadLimits inspect_rows{.verify_primary_keys = false};
        const auto stats = take(detail::read_paged_catalog(*file, inspect_rows));
        require(stats.live_rows == 10, "all live SQL rows have native typed page owners");
        std::vector<std::uint64_t> fact_ids;
        const auto facts =
            std::ranges::find(metadata.tables, "facts", &detail::PagedCatalogTableReference::name);
        require(facts != metadata.tables.end() && facts->table.row_id_high_water == 4,
                "deletion and append retain the stable identity high water");
        const detail::PagedCatalogVisitor visitor{.row = [&](const paged::TableDescriptor& table,
                                                             std::uint64_t id, std::uint64_t,
                                                             const Row&) -> Result<void> {
            if (table.table_id == facts->table_id) {
                fact_ids.push_back(id);
            }
            return {};
        }};
        take(detail::read_paged_catalog(*file, inspect_rows, visitor));
        require(fact_ids == std::vector<std::uint64_t>{2, 3, 4}, "surviving RowIds are unchanged");
    }

    {
        const auto db = take(Database::open(path));
        const auto joined = take(
            db.query("SELECT f.id, f.label FROM facts f INNER JOIN dims d ON f.id = d.number ORDER BY f.id"));
        require(joined.rows.size() == 3 &&
                    joined.rows[0].values == std::vector<Value>{std::int64_t{10}, std::string{"ten"}} &&
                    joined.rows[1].values == std::vector<Value>{std::int64_t{20}, std::string{"kept"}} &&
                    joined.rows[2].values == std::vector<Value>{std::int64_t{40}, std::string{"new"}},
                "join observes committed values after V3 recovery");
        reject(db.execute("INSERT INTO dims VALUES ('a', 20)"), ErrorCode::constraint,
               "composite constraint is restored after V3 reopen");
        const auto log = take(db.query("SELECT body FROM log_rows"));
        require(log.rows.size() == 3 && log.rows[0].values.front() == Value{std::string{"one"}} &&
                    log.rows[2].values.front() == Value{std::string{"three"}},
                "consolidated prefix and later delta retain encounter order");
    }
}

/// A rebased private write transfers canonical counts for old and newly assigned table identities.
void paged_commit_accounting(const std::filesystem::path& path) {
    const auto db = take(Database::open(path));
    take(db.execute("CREATE TABLE a (n BIGINT)"));
    take(db.execute("CREATE TABLE z (n BIGINT)"));
    auto private_write = take(db.begin_transaction());
    take(private_write.execute("CREATE TABLE y (body TEXT)"));
    take(private_write.execute("INSERT INTO y VALUES ('one'), ('two')"));
    take(private_write.execute("CREATE TABLE a_middle (n BIGINT)"));
    take(private_write.execute("INSERT INTO a_middle VALUES (6)"));
    take(private_write.execute("INSERT INTO a VALUES (1), (2)"));
    take(db.execute("INSERT INTO z VALUES (8)"));
    success(private_write.commit());
    take(db.execute("INSERT INTO y VALUES ('three')"));
    take(db.execute("INSERT INTO z VALUES (9)"));
    require(take(db.query("SELECT COUNT(*) FROM a")).rows.front().values == std::vector<Value>{Value{2}} &&
                take(db.query("SELECT COUNT(*) FROM a_middle")).rows.front().values ==
                    std::vector<Value>{Value{1}} &&
                take(db.query("SELECT COUNT(*) FROM y")).rows.front().values ==
                    std::vector<Value>{Value{3}} &&
                take(db.query("SELECT COUNT(*) FROM z")).rows.front().values == std::vector<Value>{Value{2}},
            "acknowledged prefix counts remain usable on the merged root");
}

/// Check consolidated summary, ownership and bounded record replacement through the public API.
void consolidated_point_update(const std::filesystem::path& path, bool paged_consolidation = false) {
    constexpr std::int64_t rows = 321;
    constexpr auto point = "SELECT n, previous FROM ledger WHERE id = 300";
    constexpr auto sum = "SELECT SUM(n) FROM ledger";
    constexpr auto total = rows * (rows + 1) / 2;
    const auto values = [](auto& owner, std::string_view sql) {
        return take(owner.query(sql)).rows.at(0).values;
    };
    {
        const auto db = take(Database::open(path, {.enable_paged_consolidation = paged_consolidation}));
        auto initial = take(db.begin_transaction());
        take(initial.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL, "
                             "previous BIGINT NOT NULL) STORAGE COLUMN"));
        take(initial.execute("CREATE TABLE independent (n BIGINT)"));
        for (std::int64_t row = 1; row <= rows; ++row) {
            take(initial.execute("INSERT INTO ledger VALUES (?, ?, ?)", 2 * row, row, -row));
        }
        success(initial.commit());
        success(db.consolidate());
        auto pinned = take(db.begin_transaction());
        auto excluded = take(db.begin_transaction());
        require(take(excluded.execute("UPDATE ledger SET n = 1 / 0 WHERE id = NULL")).affected_rows == 0 &&
                    take(excluded.execute("UPDATE ledger SET n = 1 / 0 WHERE id = 301")).affected_rows == 0,
                "NULL and a gap in an ordered key do not evaluate the RHS");
        excluded.rollback();

        auto write = take(db.begin_transaction());
        constexpr auto edit = "UPDATE ledger SET n = previous, previous = n WHERE ? = id";
        require(take(write.execute(edit, 300)).affected_rows == 1, "an exact point edit changes one row");
        reject(write.execute("UPDATE ledger SET n = 1 / 0 WHERE id = 300"), ErrorCode::invalid_argument,
               "a subsequent failed edit preserves the staged values");
        require(values(write, point) == std::vector<Value>{std::int64_t{-150}, std::int64_t{150}} &&
                    values(write, sum) == std::vector<Value>{total - 300} &&
                    values(pinned, point) == std::vector<Value>{std::int64_t{150}, std::int64_t{-150}} &&
                    values(pinned, sum) == std::vector<Value>{total},
                "all RHS expressions read the input row and both generations retain exact summaries");
        take(db.execute("INSERT INTO independent VALUES (1)"));
        const auto before = std::filesystem::file_size(path);
        success(write.commit());
        require(std::filesystem::file_size(path) - before <= 10 * paged::kPageBytes,
                "consolidated point publication changes only bounded V3 ancestor paths");

        auto discard = take(db.begin_transaction());
        take(discard.execute("UPDATE ledger SET n = 1 WHERE id = 300"));
        discard.rollback();
        require(values(db, point) == std::vector<Value>{std::int64_t{-150}, std::int64_t{150}} &&
                    values(pinned, point) == std::vector<Value>{std::int64_t{150}, std::int64_t{-150}},
                "commit and rollback preserve their respective pinned generations");
    }

    {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto ledger =
            std::ranges::find(metadata.tables, "ledger", &detail::PagedCatalogTableReference::name);
        require(ledger != metadata.tables.end() && ledger->table.consolidated_rows == rows &&
                    !ledger->table.segment_manifest.is_null() && ledger->table.row_id_high_water == rows,
                "point commit retains the full consolidated prefix and stable row identities");
        const auto anchor = take(file->anchor());
        const auto& table = ledger->table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> page) {
            return file->read_page(ref, kind, page);
        };
        const auto locate = [&](std::uint64_t row) {
            return take(
                paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, row, read));
        };
        const auto changed = locate(150);
        const auto neighbor = locate(151);
        require(changed && std::holds_alternative<paged::RowRecordLocation>(changed->location) &&
                    changed->version > table.segment_manifest.birth && neighbor &&
                    std::get<paged::SegmentRowLocation>(neighbor->location).ordinal == 150,
                "the new directory uses an overlay record and keeps its neighbor in the segment");
    }
    const auto db = take(Database::open(path));
    require(values(db, point) == std::vector<Value>{std::int64_t{-150}, std::int64_t{150}} &&
                values(db, sum) == std::vector<Value>{total - 300} &&
                values(db, "SELECT COUNT(*) FROM independent") == std::vector<Value>{std::int64_t{1}},
            "reopen recovers exact edited values and the disjoint write");
}

/// Check the sparse append's placement, encounter order, rejection and snapshot visibility.
void ordered_point_append(const std::filesystem::path& path) {
    constexpr std::int64_t rows = 2400;
    constexpr auto insert = "INSERT INTO ledger VALUES (?, ?)";
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE ROW"));
        for (std::int64_t row = -rows; row < 0; ++row) {
            take(seed.execute(insert, row, -row));
        }
        success(seed.commit());
        auto pinned = take(db.begin_transaction());
        auto writer = take(db.begin_transaction());
        constexpr auto added = std::numeric_limits<std::int64_t>::max() - 3;
        const auto previous = std::filesystem::file_size(path);
        require(take(writer.execute(insert, added, 17)).affected_rows == 1, "checked singleton append");
        reject(writer.execute(insert, added, 91), ErrorCode::constraint, "duplicate preserves staged append");
        success(writer.commit());
        const auto growth = std::filesystem::file_size(path) - previous;
        require(growth >= 7 * paged::kPageBytes && growth <= 12 * paged::kPageBytes,
                "append writes a bounded row, directory, index and catalog path");
        constexpr auto query = "SELECT n FROM ledger WHERE id = ?";
        const std::array key{Value{added}};
        require(take(db.query(query, key)).rows.at(0).values == std::vector<Value>{std::int64_t{17}} &&
                    take(pinned.query(query, key)).rows.empty(),
                "the new RowId is visible only in its successor");
        auto abandoned = take(db.begin_transaction());
        take(abandoned.execute(insert, added + 1, 21));
        abandoned.rollback();
        require(take(db.query(query, std::array{Value{added + 1}})).rows.empty() &&
                    std::filesystem::file_size(path) == previous + growth,
                "rolled-back append leaves the durable tail and live rows unchanged");
    }
    {
        const auto db = take(Database::open(path));
        require(take(db.query("SELECT n FROM ledger OFFSET 2400 ROWS")).rows.at(0).values ==
                    std::vector<Value>{std::int64_t{17}},
                "durable sparse row retains exact encounter order");
        auto twice = take(db.begin_transaction());
        take(twice.execute(insert, 0, 3));
        take(twice.execute(insert, 1, 4));
        success(twice.commit());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.at(0).table.row_id_high_water == rows + 3,
                "ordinary fallback after multiple and nonascending appends preserves RowIds");
    }
    const auto db = take(Database::open(path));
    const auto tail = take(db.query("SELECT n FROM ledger OFFSET 2400 ROWS"));
    require(tail.rows.size() == 3 && tail.rows[0].values == std::vector<Value>{std::int64_t{17}} &&
                tail.rows[1].values == std::vector<Value>{std::int64_t{3}} &&
                tail.rows[2].values == std::vector<Value>{std::int64_t{4}},
            "both publication strategies preserve encounter order");
}

/// Append into a sparse row directory while sharing its untouched left branch.
void paged_insert_keeps_sparse_rows(const std::filesystem::path& path) {
    constexpr auto row_count = static_cast<std::int64_t>(paged::kMaxRowDirectoryLeafEntries) + 21;
    constexpr auto values = "SELECT body FROM notes WHERE id = ?";
    const auto body = [&](auto& owner, std::int64_t id) {
        return take(owner.query(values, std::array{Value{id}}));
    };
    std::string wide(70'000, 'x');
    wide[1031] = '\0';
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE notes (id BIGINT NOT NULL, body TEXT) STORAGE ROW"));
        for (std::int64_t id = 1; id <= row_count; ++id) {
            take(seed.execute("INSERT INTO notes VALUES (?, 'seed')", id));
        }
        success(seed.commit());
        require(take(db.execute("DELETE FROM notes WHERE id = 2 OR id = 175")).affected_rows == 2,
                "the append predecessor has sparse live identities");
    }

    struct Placement {
        paged::PageRef left;
        std::uint64_t high_water;
        std::array<std::optional<paged::RowDirectoryEntry>, 6> rows;
    };

    const auto inspect = [&] {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& table = metadata.tables.front().table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        paged::PageImage image;
        success(read(table.row_directory, paged::PageKind::row_directory, image));
        const auto root =
            take(paged::RowDirectoryView::open(image, table.row_directory, anchor.identity, table.table_id));
        const auto left = root.child(0);
        require(left.has_value() && take(file->root_set()).credit_count == 0,
                "the sparse append fixture has a branched directory and no Reserve destinations");
        const auto entry = [&](std::uint64_t id) {
            return take(
                paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, id, read));
        };
        return Placement{left->page,
                         table.row_id_high_water,
                         {entry(1), entry(2), entry(row_count), entry(row_count + 1), entry(row_count + 2),
                          entry(row_count + 3)}};
    };
    const auto before = inspect();
    {
        const auto db = take(Database::open(path));
        auto older = take(db.begin_transaction());
        require(take(db.execute("INSERT INTO notes VALUES (?, ?)", row_count + 1, wide)).affected_rows == 1 &&
                    body(older, row_count + 1).rows.empty() &&
                    body(db, row_count + 1).rows.at(0).values == std::vector<Value>{wide},
                "the singleton publishes its checked overflow and preserves the older reader");
    }
    const auto singleton = inspect();
    require(singleton.left == before.left && singleton.high_water == row_count + 1 &&
                singleton.rows[0] == before.rows[0] && !singleton.rows[1] &&
                singleton.rows[2] == before.rows[2] && singleton.rows[3] &&
                singleton.rows[3]->row_id == row_count + 1,
            "the right-edge copy shares the exact old subtree, record coordinates and identity gaps");
    {
        const auto db = take(Database::open(path));
        auto older = take(db.begin_transaction());
        require(
            take(db.execute("INSERT INTO notes VALUES (?, NULL), (?, 'last')", row_count + 2, row_count + 3))
                        .affected_rows == 2 &&
                body(older, row_count + 2).rows.empty(),
            "a streamed multi-row append leaves the pinned predecessor unchanged");
    }
    const auto batch = inspect();
    require(batch.high_water == row_count + 3 && batch.rows[0] == singleton.rows[0] && !batch.rows[1] &&
                batch.rows[2] == singleton.rows[2] && batch.rows[3] == singleton.rows[3] && batch.rows[4] &&
                batch.rows[5] && batch.rows[4]->row_id == row_count + 2 &&
                batch.rows[5]->row_id == row_count + 3,
            "the rebuilt directory retains every tested old locator and its absolute RowId high water");
    const auto db = take(Database::open(path));
    require(body(db, row_count + 1).rows.at(0).values == std::vector<Value>{wide} &&
                body(db, row_count + 2).rows.at(0).values == std::vector<Value>{Value{std::monostate{}}} &&
                body(db, row_count + 3).rows.at(0).values == std::vector<Value>{"last"},
            "reopen preserves exact TEXT bytes, NULL and new encounter order");
}

/// Keep the consolidated segment and its locators through both append strategies.
void paged_insert_keeps_consolidated_prefix(const std::filesystem::path& path) {
    constexpr auto values = "SELECT id, n FROM ledger";
    {
        const auto db = take(Database::open(path, {.enable_paged_consolidation = true}));
        take(db.execute("CREATE TABLE ledger (id BIGINT NOT NULL, n BIGINT) STORAGE COLUMN"));
        take(db.execute("INSERT INTO ledger VALUES (1, 21), (2, NULL), (3, 23)"));
        success(db.consolidate());
    }
    const auto inspect = [&] {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& table = metadata.tables.front().table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto entry = [&](std::uint64_t id) {
            return take(
                paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, id, read));
        };
        return std::pair{table, std::array{entry(2), entry(4), entry(5), entry(6)}};
    };
    const auto before = inspect();
    require(before.first.consolidated_rows == 3 && !before.first.segment_manifest.is_null() &&
                before.second[0] &&
                std::holds_alternative<paged::SegmentRowLocation>(before.second[0]->location),
            "the append predecessor stores a native nullable column segment");
    {
        const auto db = take(Database::open(path));
        auto older = take(db.begin_transaction());
        require(take(db.execute("INSERT INTO ledger VALUES (4, 24)")).affected_rows == 1 &&
                    take(db.execute("INSERT INTO ledger VALUES (5, NULL), (6, 26)")).affected_rows == 2 &&
                    take(older.query(values)).rows.size() == 3 && take(db.query(values)).rows.size() == 6,
                "both keyless appends preserve the pinned consolidated prefix");
    }
    const auto after = inspect();
    require(
        after.first.segment_manifest == before.first.segment_manifest && after.first.consolidated_rows == 3 &&
            after.first.row_id_high_water == 6 && after.second[0] == before.second[0] &&
            std::ranges::all_of(std::span(after.second).subspan(1),
                                [](const auto& entry) {
                                    return entry &&
                                           std::holds_alternative<paged::RowRecordLocation>(entry->location);
                                }),
        "the new root retains exact segment witnesses and gives each appended row a record locator");
    const auto db = take(Database::open(path));
    const auto rows = take(db.query(values));
    require(rows.rows.size() == 6 &&
                rows.rows[1].values == std::vector<Value>{Value{2}, Value{std::monostate{}}} &&
                rows.rows[3].values == std::vector<Value>{Value{4}, Value{24}} &&
                rows.rows[4].values == std::vector<Value>{Value{5}, Value{std::monostate{}}} &&
                rows.rows[5].values == std::vector<Value>{Value{6}, Value{26}},
            "reopen returns exact typed values across the retained segment and new record pages");
}

/// Reuse dead content while retaining the whole current mixed row and segment graph.
void reclaim_durable_pages(const std::filesystem::path& path) {
    const std::string key(2'000, 'k');
    const std::array parameters{Value{key}};
    const std::string original(2'001, 'x');
    const std::string updated(2'002, 'y');
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE notes (id TEXT PRIMARY KEY, message TEXT) STORAGE ROW"));
        take(seed.execute("CREATE TABLE matrix (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE HYBRID"));
        take(seed.execute("INSERT INTO notes VALUES (?, ?)", key, original));
        take(seed.execute("INSERT INTO matrix VALUES (1, 21), (2, 22)"));
        success(seed.commit());
        success(db.consolidate());
        auto older = take(db.begin_transaction());
        take(db.execute("UPDATE notes SET message = ? WHERE id = ?", updated, key));
        take(db.execute("UPDATE matrix SET n = 111 WHERE id = 1"));
        const auto extent = std::filesystem::file_size(path);
        reject(db.reclaim_pages(), ErrorCode::busy, "an older root blocks a full reachability census");
        require(
            std::filesystem::file_size(path) == extent &&
                take(older.query("SELECT message FROM notes WHERE id = ?", parameters)).rows.front().values ==
                    std::vector<Value>{Value{original}},
            "rejected maintenance preserves both extent and the reader's exact words");
        older.rollback();

        auto writer = take(db.begin_transaction());
        take(writer.execute("INSERT INTO matrix VALUES (3, 33)"));
        require(take(db.reclaim_pages()) != 0,
                "maintenance publishes unreachable physical bytes as reserves");
        require(
            std::filesystem::file_size(path) == extent &&
                take(db.query("SELECT message FROM notes WHERE id = ?", parameters)).rows.front().values ==
                    std::vector<Value>{Value{updated}},
            "maintenance preserves the live external key and value without extending the extent");
        success(db.check_integrity());
        const auto copy = std::filesystem::path(path.string() + ".copy");
        success(db.backup_to(copy));
        {
            const auto checked = take(Database::open(copy));
            success(checked.check_integrity());
            const auto matrix = take(checked.query("SELECT id, n FROM matrix ORDER BY id"));
            const auto notes = take(checked.query("SELECT message FROM notes WHERE id = ?", parameters));
            require(matrix.rows.size() == 2 &&
                        matrix.rows[0].values == std::vector<Value>{Value{1}, Value{111}} &&
                        matrix.rows[1].values == std::vector<Value>{Value{2}, Value{22}} &&
                        notes.rows.at(0).values == std::vector<Value>{Value{updated}},
                    "the reclaimed copy retains mixed placement and overflow without the private append");
        }
        success(writer.commit());
    }
    {
        const auto db = take(Database::open(path));
        const auto rows = take(db.query("SELECT id, n FROM matrix ORDER BY id"));
        require(rows.rows.size() == 3 &&
                    rows.rows[0].values == std::vector<Value>{std::int64_t{1}, std::int64_t{111}} &&
                    rows.rows[1].values == std::vector<Value>{std::int64_t{2}, std::int64_t{22}} &&
                    rows.rows[2].values == std::vector<Value>{std::int64_t{3}, std::int64_t{33}},
                "reopen preserves shared segment data, overwritten records and the rebased writer");
    }
}

/// Stop in the current record page and defer faulting a damaged descendant.
void cold_paged_select(const std::filesystem::path& directory) {
    constexpr std::int64_t rows = 512;
    const auto intact_path = directory / "cold-select-intact.gsdb";
    const auto damaged_path = directory / "cold-select-damaged.gsdb";
    std::string note(70'000, 'x');
    note[1'337] = '\0';
    {
        const auto db = take(Database::open(intact_path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE ROW"));
        take(seed.execute("CREATE TABLE notes (id BIGINT PRIMARY KEY, body TEXT) STORAGE ROW"));
        for (std::int64_t row = 1; row <= rows; ++row) {
            take(seed.execute("INSERT INTO ledger VALUES (?, ?)", row, -row));
        }
        take(seed.execute("INSERT INTO notes VALUES (7, ?), (9, NULL), (11, 'tail')", note));
        success(seed.commit());
        require(take(db.execute("DELETE FROM ledger WHERE id = 3")).affected_rows == 1,
                "cold scan fixture contains a gap in its RowIds");
    }

    const auto [damaged_coordinate, directory_coordinate] = [&] {
        const auto file = take(paged::File::open(intact_path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto ledger =
            std::ranges::find(metadata.tables, "ledger", &detail::PagedCatalogTableReference::name);
        require(ledger != metadata.tables.end(), "the cold scan fixture has a durable directory");
        const auto identity = take(file->anchor()).identity;
        const auto& table = ledger->table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto location = [&](std::uint64_t id) {
            const auto entry =
                take(paged::lookup_row_directory(table.row_directory, identity, table.table_id, id, read));
            require(entry.has_value(), "selected test identity has a durable locator");
            return std::get<paged::RowRecordLocation>(entry->location).page;
        };
        const auto last = location(rows);
        const auto erased =
            take(paged::lookup_row_directory(table.row_directory, identity, table.table_id, 3, read));
        require(erased && std::holds_alternative<paged::RowTombstone>(erased->location),
                "the directory retains the checked tombstone for the erased row");
        require(location(1) != last, "the damaged record belongs to a later page");
        const auto payload = [](paged::PageRef ref) {
            return static_cast<std::size_t>(take(paged::page_offset(ref.id))) + paged::kPageHeaderBytes;
        };
        return std::pair{payload(last), payload(table.row_directory)};
    }();
    auto damaged = read_bytes(intact_path);
    auto& payload_byte = damaged.at(damaged_coordinate);
    payload_byte = static_cast<char>(payload_byte ^ 1);
    write_bytes(damaged_path, damaged);
    auto wal = damaged_path;
    wal += ".wal";
    write_bytes(wal, {});

    constexpr auto first = "SELECT id, n FROM ledger FETCH FIRST 2 ROWS ONLY";
    constexpr auto point = "SELECT n FROM ledger WHERE id = 2";
    {
        const auto db = take(Database::open(damaged_path));
        const auto head = take(db.query(first));
        require(head.columns == std::vector<std::string>{"id", "n"} && head.rows.size() == 2 &&
                    head.rows[0].values == std::vector<Value>{std::int64_t{1}, std::int64_t{-1}} &&
                    head.rows[1].values == std::vector<Value>{std::int64_t{2}, std::int64_t{-2}},
                "short FETCH completes without reading the damaged later record page");

        const auto count = take(db.query("SELECT COUNT(*) AS live FROM ledger"));
        require(count.columns == std::vector<std::string>{"live"} && count.rows.size() == 1 &&
                    count.rows.front().values == std::vector<Value>{rows - 1},
                "cold COUNT checks the directory and skips the tombstone without reading record pages");
        const auto early = take(db.query(point));
        require(early.rows.size() == 1 && early.rows.front().values == std::vector<Value>{std::int64_t{-2}},
                "a verified cold index hit avoids the unrelated damaged page");
        const auto unverified_miss = db.query("SELECT n FROM ledger WHERE id = 3");
        reject(unverified_miss, ErrorCode::corruption, "absence verification reaches the damaged row page");
        const auto late = db.query("SELECT n FROM ledger WHERE id = 512");
        reject(late, ErrorCode::corruption, "an indexed hit rejects damage at its own record location");

        const std::array lower{Value{std::int64_t{2}}};
        const auto window = take(db.execute(
            "SELECT n + 4 AS adjusted, id FROM ledger WHERE id >= ? OFFSET 1 ROW FETCH NEXT 2 ROWS ONLY",
            lower));
        require(window.columns == std::vector<std::string>{"adjusted", "id"} && window.rows.size() == 2 &&
                    window.rows[0].values == std::vector<Value>{std::int64_t{0}, std::int64_t{4}} &&
                    window.rows[1].values == std::vector<Value>{std::int64_t{-1}, std::int64_t{5}},
                "cold autocommit evaluates the bound predicate and projection across a RowId gap");
        const auto overflow = take(db.query("SELECT body FROM notes WHERE id = ? FETCH FIRST ROW ONLY",
                                            std::array{Value{std::int64_t{7}}}));
        require(overflow.rows.size() == 1 && overflow.rows.front().values == std::vector<Value>{note},
                "cold SELECT decodes overflow through its own checked row and chunk owners");
        const auto scoped =
            take(db.query("SELECT l.body FROM notes AS l JOIN notes AS r ON l.id = r.id WHERE l.id = 7"));
        require(scoped.rows.size() == 1 && scoped.rows.front().values == std::vector<Value>{note},
                "resident join preparation reads only the tables named in the statement");
        const auto missing = db.query("SELECT id FROM absent FETCH FIRST 0 ROWS ONLY");
        reject(missing, ErrorCode::invalid_argument, "cold binding keeps the ordinary unknown table code");
        require(!missing && missing.error().message == "unknown table: absent",
                "binding rejects an unknown table before a zero FETCH on a cold file");
        const auto expression = db.query("SELECT 10 / (id - 2) FROM ledger");
        reject(expression, ErrorCode::invalid_argument, "an earlier expression fault wins over a later read");
        require(expression.error().message == "invalid BIGINT division",
                "cold SELECT reports the first expression error without exposing an earlier result row");

        const auto full = db.query("SELECT id, n FROM ledger");
        reject(full, ErrorCode::corruption, "full SELECT rejects the damaged page without yielding rows");
        constexpr auto checked_range = "SELECT * FROM ledger WHERE id >= 1 AND id < 3 ORDER BY id";
        const auto first_range = db.query(checked_range);
        const auto repeated_range = db.query(checked_range);
        reject(first_range, ErrorCode::corruption, "an uncached ordered interval reads past its upper bound");
        reject(repeated_range, ErrorCode::corruption, "a rejected ordered interval cannot be reused");
        require(first_range.error().message == full.error().message &&
                    repeated_range.error().message == full.error().message,
                "repeated interval failures preserve the first scan diagnostic");
        auto cold = take(db.begin_transaction());
        require(take(cold.query(point)).rows.at(0).values == std::vector<Value>{std::int64_t{-2}},
                "explicit begin pins the epoch and a checked point lookup can still read it");
        const auto eager = cold.query("SELECT l.id FROM ledger AS l JOIN ledger AS r ON l.id = r.id");
        reject(eager, ErrorCode::corruption, "a JOIN fallback rejects damage while hydrating the root");
        require(eager.error().message == full.error().message &&
                    late.error().message == full.error().message &&
                    unverified_miss.error().message == full.error().message &&
                    take(cold.query(first)).rows.size() == 2 && take(db.query(first)).rows.size() == 2,
                "failed hydration preserves the transaction and its exact cold pager diagnostic");
        reject_corrupt_backup(db, damaged_path);
    }
    require(read_bytes(damaged_path) == damaged && read_bytes(wal).empty(),
            "read-only fault detection preserves damaged main and its retired WAL");

    {
        constexpr auto count_sql = "SELECT COUNT(*) FROM ledger";
        const auto intact = take(Database::open(intact_path));
        require(take(intact.query(count_sql)).rows.at(0).values == std::vector<Value>{rows - 1},
                "the intact file owner completes the directory count");
        auto broken_directory = read_bytes(intact_path);
        auto& byte = broken_directory.at(directory_coordinate);
        byte = static_cast<char>(byte ^ 1);
        const auto path = directory / "cold-count-damaged-directory.gsdb";
        write_bytes(path, broken_directory);
        auto count_wal = path;
        count_wal += ".wal";
        write_bytes(count_wal, {});
        const auto broken = take(Database::open(path));
        require(take(broken.query("SELECT COUNT(*) FROM ledger FETCH FIRST 0 ROWS ONLY")).rows.empty(),
                "zero FETCH skips the damaged directory during scalar count");
        const auto failed = broken.query(count_sql);
        const auto repeated = broken.query(count_sql);
        reject(failed, ErrorCode::corruption, "another file owner must check its own directory");
        reject(repeated, ErrorCode::corruption, "failed directory counts never enter the cache");
        require(failed.error().message == repeated.error().message,
                "failed counts preserve the first directory diagnostic");
    }

    constexpr auto tail = "SELECT n FROM ledger WHERE id = 513";
    {
        const auto db = take(Database::open(intact_path));
        require(take(db.query(first)).rows.size() == 2 &&
                    take(db.query("SELECT n FROM ledger WHERE id = 3")).rows.empty(),
                "an intact cold scan verifies the erased key's absence");
        auto older = take(db.begin_transaction());
        require(take(older.query(point)).rows.at(0).values == std::vector<Value>{std::int64_t{-2}},
                "the explicit reader pins the original root while the catalog is cold");
        require(take(db.execute("UPDATE ledger SET n = 77 WHERE id = 2")).affected_rows == 1 &&
                    take(db.query(point)).rows.at(0).values == std::vector<Value>{std::int64_t{77}} &&
                    take(older.query(point)).rows.at(0).values == std::vector<Value>{std::int64_t{-2}},
                "a paged read under the prior root retains the original row after publication");
        const auto old_ordered =
            take(older.query("SELECT l.id, l.n FROM ledger AS l JOIN ledger AS r ON l.id = r.id "
                             "ORDER BY l.id FETCH FIRST 2 ROWS ONLY"));
        require(old_ordered.rows.size() == 2 &&
                    old_ordered.rows[0].values == std::vector<Value>{std::int64_t{1}, std::int64_t{-1}} &&
                    old_ordered.rows[1].values == std::vector<Value>{std::int64_t{2}, std::int64_t{-2}},
                "the prior recovered owner provides the same values to a resident query");
        require(take(db.execute("INSERT INTO ledger VALUES (513, 99)")).affected_rows == 1 &&
                    take(older.query(tail)).rows.empty() &&
                    take(older.query(point)).rows.at(0).values == std::vector<Value>{std::int64_t{-2}} &&
                    take(db.query(tail)).rows.at(0).values == std::vector<Value>{std::int64_t{99}},
                "the pinned snapshot excludes a later appended row");
        require(take(older.execute("UPDATE ledger SET n = 55 WHERE id = 2")).affected_rows == 1,
                "the older transaction can stage a write against its own snapshot");
        reject(older.commit(), ErrorCode::conflict, "an older writer cannot replace its changed table");
        require(take(db.query(point)).rows.at(0).values == std::vector<Value>{std::int64_t{77}},
                "the rejected older write leaves the current row intact");
    }
    const auto reopened = take(Database::open(intact_path));
    require(take(reopened.query(tail)).rows.at(0).values == std::vector<Value>{std::int64_t{99}} &&
                take(reopened.query(point)).rows.at(0).values == std::vector<Value>{std::int64_t{77}},
            "the cold pager reopens the successor that was published after hydration");
}

void paged_count_reuse(const std::filesystem::path& path) {
    const auto db = take(Database::open(path));
    take(db.execute("CREATE TABLE counted (id BIGINT PRIMARY KEY)"));
    take(db.execute("CREATE TABLE other_count (id BIGINT PRIMARY KEY)"));
    constexpr auto sql = "SELECT COUNT(*) FROM counted";
    const auto check = [](const QueryResult& result, std::int64_t count) {
        require(result.rows.size() == 1 && result.rows.front().values == std::vector<Value>{count},
                "scalar count is exact for its retained generation and table");
    };
    check(take(db.query(sql)), 0);
    check(take(db.query(sql)), 0);
    take(db.execute("INSERT INTO counted VALUES (1), (2)"));
    auto pinned = take(db.begin_transaction());
    check(take(pinned.query(sql)), 2);
    const auto aliased = take(db.query("SELECT COUNT(*) AS live FROM counted"));
    check(aliased, 2);
    require(aliased.columns == std::vector<std::string>{"live"}, "count reuse always binds a fresh label");
    require(take(db.query("SELECT COUNT(*) FROM counted OFFSET 1 ROW FETCH NEXT ROW ONLY")).rows.empty(),
            "the current window can discard a retained scalar count");
    check(take(db.query("SELECT COUNT(*) FROM counted WHERE id = 1")), 1);
    check(take(db.query("SELECT COUNT(*) FROM other_count")), 0);
    auto pages = take(db.query_pages(sql));
    require(take(db.execute("DELETE FROM counted WHERE id = 1")).affected_rows == 1,
            "deletion publishes a new countable generation");
    check(take(db.query(sql)), 1);
    check(take(pinned.query(sql)), 2);
    check(take(db.query(sql)), 1);
    const auto page = take(pages.next());
    require(page && page->size() == 1 && page->front().values == std::vector<Value>{std::int64_t{2}} &&
                !take(pages.next()),
            "paged output owns the predecessor's completed count");
}

/// Completed ordered windows retain only the exact generation, input and bound shape.
void paged_ordered_window_reuse(const std::filesystem::path& path) {
    const auto db = take(Database::open(path));
    take(db.execute("CREATE TABLE ordered_windows (id BIGINT PRIMARY KEY, payload BIGINT NOT NULL, "
                    "a BIGINT NOT NULL, b BIGINT NOT NULL, c BIGINT NOT NULL, "
                    "d BIGINT NOT NULL, e BIGINT NOT NULL, f BIGINT NOT NULL)"));
    take(db.execute("INSERT INTO ordered_windows VALUES (7, 70, 0, 1, 2, 3, 4, 5), "
                    "(-2, -20, 0, 1, 2, 3, 4, 5), (4, 40, 0, 1, 2, 3, 4, 5), "
                    "(0, 0, 0, 1, 2, 3, 4, 5), (12, 120, 0, 1, 2, 3, 4, 5)"));
    constexpr auto sql = "SELECT id, payload FROM ordered_windows WHERE ? <= id AND id < ? "
                         "ORDER BY id OFFSET 1 ROW FETCH NEXT 2 ROWS ONLY";
    constexpr auto aliased =
        "SELECT id AS ordered_id, payload AS content FROM ordered_windows "
        "WHERE ? <= id AND id < ? ORDER BY ordered_id OFFSET 1 ROW FETCH NEXT 2 ROWS ONLY";
    constexpr auto descending = "SELECT id, payload FROM ordered_windows WHERE ? <= id AND id < ? "
                                "ORDER BY id DESC OFFSET 1 ROW FETCH NEXT 2 ROWS ONLY";
    const std::array<Value, 2> bounds{std::int64_t{-2}, std::int64_t{12}};
    const std::array<Value, 2> narrower{std::int64_t{0}, std::int64_t{12}};
    const std::vector<Value> zero{std::int64_t{0}, std::int64_t{0}};
    const std::vector<Value> four{std::int64_t{4}, std::int64_t{40}};
    const std::vector<Value> seven{std::int64_t{7}, std::int64_t{70}};
    const auto check = [&](const QueryResult& result, const std::vector<Value>& first,
                           const std::vector<Value>& second) {
        require(result.rows.size() == 2 && result.rows[0].values == first && result.rows[1].values == second,
                "the requested ordered window is exact despite unsorted RowId encounter order");
    };
    check(take(db.query(sql, bounds)), zero, four);
    check(take(db.query(sql, narrower)), four, seven);
    check(take(db.query(descending, bounds)), four, zero);
    const auto alias_result = take(db.query(aliased, bounds));
    require(alias_result.columns == std::vector<std::string>{"ordered_id", "content"},
            "reused cells always receive freshly bound projection labels");
    check(alias_result, zero, four);

    success(db.consolidate());
    auto paged = take(db.query_pages(sql, bounds));
    auto warm = take(db.query_pages(sql, bounds));
    const auto page = take(paged.next());
    const auto reused = take(warm.next());
    require(page && reused && page->size() == 2 && reused->size() == 2 && (*page)[0].values == zero &&
                (*page)[1].values == four && (*reused)[0].values == zero && (*reused)[1].values == four &&
                !take(paged.next()) && !take(warm.next()),
            "cold and reused paged results have independent complete row owners");

    auto pinned = take(db.begin_transaction());
    take(db.execute("UPDATE ordered_windows SET payload = 400 WHERE id = 4"));
    check(take(db.query(sql, bounds)), zero, {std::int64_t{4}, std::int64_t{400}});
    check(take(pinned.query(sql, bounds)), zero, four);
    check(take(db.query(sql, bounds)), zero, {std::int64_t{4}, std::int64_t{400}});
}

/// Borrow complete monotone windows across derived operands without changing their encounter order.
void paged_ordered_join_reuse(const std::filesystem::path& path) {
    const auto db = take(Database::open(path));
    take(db.execute("CREATE TABLE join_window (id BIGINT PRIMARY KEY, payload BIGINT NOT NULL, "
                    "a BIGINT NOT NULL, b BIGINT NOT NULL, c BIGINT NOT NULL, "
                    "d BIGINT NOT NULL, e BIGINT NOT NULL, f BIGINT NOT NULL)"));
    take(db.execute("INSERT INTO join_window VALUES (-4, -40, 0, 1, 2, 3, 4, 5), "
                    "(-2, -20, 0, 1, 2, 3, 4, 5), (0, 0, 0, 1, 2, 3, 4, 5), "
                    "(1, 10, 0, 1, 2, 3, 4, 5), (3, 30, 0, 1, 2, 3, 4, 5), "
                    "(5, 50, 0, 1, 2, 3, 4, 5), (8, 80, 0, 1, 2, 3, 4, 5)"));
    constexpr auto full = "SELECT * FROM join_window WHERE id >= ? AND id < ? ORDER BY id";
    constexpr auto derived = "SELECT l.id,r.v FROM (SELECT id FROM join_window WHERE id >= ? AND id < ?) l "
                             "JOIN (SELECT payload AS v,id FROM join_window WHERE id > ? AND id <= ?) r "
                             "ON l.id=r.id";
    const std::array<Value, 2> parent{std::int64_t{-2}, std::int64_t{5}};
    constexpr auto same_interval =
        "SELECT l.id,r.v,r.duplicate_payload FROM (SELECT id FROM join_window WHERE id >= ? AND id < ?) l "
        "JOIN (SELECT payload AS v,payload AS duplicate_payload,id FROM join_window WHERE id >= ? AND id < "
        "?) r "
        "ON l.id=r.id";
    const std::array<Value, 4> same_endpoints{parent[0], parent[1], parent[0], parent[1]};
    const auto cold_join = take(db.query(same_interval, same_endpoints));
    const std::vector<std::vector<Value>> same_expected{
        {std::int64_t{-2}, std::int64_t{-20}, std::int64_t{-20}},
        {std::int64_t{0}, std::int64_t{0}, std::int64_t{0}},
        {std::int64_t{1}, std::int64_t{10}, std::int64_t{10}},
        {std::int64_t{3}, std::int64_t{30}, std::int64_t{30}}};
    require(std::ranges::equal(cold_join.rows, same_expected, {}, &Row::values) &&
                std::ranges::equal(take(db.query(same_interval, same_endpoints)).rows, same_expected, {},
                                   &Row::values),
            "a cold same-interval derived join and its replay preserve repeated and reordered payloads");
    const std::array<Value, 4> endpoints{std::int64_t{-2}, std::int64_t{5}, std::int64_t{-2},
                                         std::int64_t{3}};
    const std::vector<std::vector<Value>> expected{{std::int64_t{0}, std::int64_t{0}},
                                                   {std::int64_t{1}, std::int64_t{10}},
                                                   {std::int64_t{3}, std::int64_t{30}}};
    const auto check = [&](const QueryResult& result) {
        require(std::ranges::equal(result.rows, expected, {}, &Row::values),
                "contained derived operands retain the exact interval, projected cells and encounter order");
    };
    require(take(db.query(full, parent)).rows.size() == 4,
            "a complete dense window precedes the derived join");
    check(take(db.query(derived, endpoints)));
    check(take(db.query(derived, endpoints)));
    const auto boundary =
        take(db.query("SELECT a.id FROM (SELECT id FROM join_window WHERE id >= -2 AND id <= 5) a"));
    require(boundary.rows.size() == 5 && boundary.rows.back().values == std::vector<Value>{std::int64_t{5}},
            "an inclusive upper endpoint cannot reuse a window which excluded that key");
    const auto reversed =
        take(db.query("SELECT a.id FROM (SELECT id FROM join_window WHERE id >= 3 AND id < 1) a"));
    require(reversed.rows.empty(), "a reversed contained interval produces an empty derived input");

    take(db.execute("INSERT INTO join_window VALUES (-3, -30, 0, 1, 2, 3, 4, 5)"));
    const std::array<Value, 2> broader{std::int64_t{-4}, std::int64_t{9}};
    require(take(db.query(full, broader)).rows.size() == 8,
            "a sorted result may differ from encounter order");
    const auto encounter =
        take(db.query("SELECT a.id FROM (SELECT id FROM join_window WHERE id >= -4 AND id < 9) a"));
    require(encounter.rows.size() == 8 &&
                encounter.rows.back().values == std::vector<Value>{std::int64_t{-3}},
            "a key inversion prevents replay of the sorted window as an encounter-order source");
    take(db.execute("DELETE FROM join_window WHERE id = -3"));
    success(db.consolidate());
    const auto cold_segment_join = take(db.query(same_interval, same_endpoints));
    require(std::ranges::equal(cold_segment_join.rows, same_expected, {}, &Row::values) &&
                std::ranges::equal(take(db.query(same_interval, same_endpoints)).rows, same_expected, {},
                                   &Row::values),
            "independent consolidated operands preserve exact projected lanes before a covering window");
    require(take(db.query(full, parent)).rows.size() == 4, "a column window verifies the same shape");
    check(take(db.query(derived, endpoints)));
    auto pinned = take(db.begin_transaction());
    auto writer = take(db.begin_transaction());
    take(writer.execute("UPDATE join_window SET payload = 100 WHERE id = 1"));
    const auto private_result = take(writer.query(derived, endpoints));
    require(private_result.rows.size() == expected.size() &&
                private_result.rows[1].values == std::vector<Value>{std::int64_t{1}, std::int64_t{100}},
            "private table overrides cannot use a committed window witness");
    success(writer.commit());
    const auto next = take(db.query(derived, endpoints));
    require(next.rows.size() == expected.size() && next.rows[1].values == private_result.rows[1].values,
            "a successor generation cannot use the predecessor's window witness");
    check(take(pinned.query(derived, endpoints)));
}

/// A full dense construction can feed the first ordered and independent relational windows.
void paged_constructed_windows(const std::filesystem::path& path, bool wide) {
    const auto db = take(Database::open(path));
    std::string schema =
        "CREATE TABLE constructed (payload BIGINT NOT NULL, id BIGINT PRIMARY KEY, a BIGINT NOT NULL";
    if (wide) {
        schema +=
            ", b BIGINT NOT NULL, c BIGINT NOT NULL, d BIGINT NOT NULL, e BIGINT NOT NULL, f BIGINT NOT NULL";
    }
    schema += ')';
    take(db.execute(schema));
    constexpr std::int64_t first = -300;
    constexpr std::int64_t last = 300;
    std::string insert = "INSERT INTO constructed VALUES ";
    for (auto key = first; key <= last; ++key) {
        if (key != first) {
            insert += ',';
        }
        insert += "(" + std::to_string(key * 3) + "," + std::to_string(key) + ",1";
        if (wide) {
            insert += ",2,3,4,5,6";
        }
        insert += ')';
    }
    take(db.execute(insert));
    constexpr auto window = "SELECT * FROM constructed WHERE id>=? AND id<? ORDER BY id";
    const auto check_window = [&](auto& owner, std::int64_t lower, std::int64_t upper) {
        const std::array<Value, 2> endpoints{lower, upper};
        const auto result = take(owner.query(window, endpoints));
        require(result.rows.size() == static_cast<std::size_t>(upper - lower), "constructed window count");
        for (auto key = lower; key < upper; ++key) {
            std::vector<Value> expected{key * 3, key, std::int64_t{1}};
            if (wide) {
                for (std::int64_t value = 2; value <= 6; ++value) {
                    expected.emplace_back(value);
                }
            }
            require(result.rows[static_cast<std::size_t>(key - lower)].values == expected,
                    "constructed window retains exact signed and ordered values");
        }
    };
    const auto check_join = [&](std::int64_t lower, std::int64_t upper) {
        const std::array<Value, 4> endpoints{lower, upper, lower, upper};
        const auto result = take(db.query("SELECT l.id,r.payload,r.payload FROM "
                                          "(SELECT id FROM constructed WHERE id>=? AND id<?) l JOIN "
                                          "(SELECT payload,id FROM constructed WHERE id>=? AND id<?) r "
                                          "ON l.id=r.id ORDER BY l.id",
                                          endpoints));
        require(result.rows.size() == static_cast<std::size_t>(upper - lower), "constructed JOIN count");
        for (auto key = lower; key < upper; ++key) {
            require(result.rows[static_cast<std::size_t>(key - lower)].values ==
                        std::vector<Value>{key, key * 3, key * 3},
                    "constructed JOIN retains bound source ordinals and repeated cells");
        }
    };
    check_join(-20, -18);
    check_window(db, 27, 29);
    check_window(db, 27, 44);
    check_join(-20, -8);
    check_window(db, -200, -50);
    require(take(db.query(window, std::array<Value, 2>{std::int64_t{301}, std::int64_t{302}})).rows.empty(),
            "disjoint construction window remains empty");
    success(db.consolidate());
    check_join(95, 97);
    check_window(db, -60, -58);
    check_join(95, 107);
    check_window(db, -60, -35);
    check_window(db, -200, -50);
    auto pinned = take(db.begin_transaction());
    take(db.execute("UPDATE constructed SET id=400 WHERE id=0"));
    check_window(pinned, -2, 3);
    const auto revised = take(db.query(window, std::array<Value, 2>{std::int64_t{-2}, std::int64_t{3}}));
    require(revised.rows.size() == 4 && revised.rows[2].values[1] == Value{std::int64_t{1}},
            "a changed native epoch cannot reuse the predecessor construction");
}

/// A cold TEXT hit checks its own path while a miss confirms absence in the directory.
void cold_text_point_reads(const std::filesystem::path& directory) {
    const auto intact_path = directory / "cold-text-point-intact.gsdb";
    const auto damaged_path = directory / "cold-text-point-damaged.gsdb";
    const std::string overflow(70'000, 'x');
    const std::string work_boundary(64, 'k');
    const std::array<Value, 1> hit{std::string{"hit"}};
    const std::array<Value, 1> long_key{work_boundary};
    const std::array<Value, 1> null{std::monostate{}};
    constexpr auto equality = "SELECT body AS payload FROM text_points WHERE ? = code";
    {
        const auto db = take(Database::open(intact_path));
        auto seed = take(db.begin_transaction());
        take(
            seed.execute("CREATE TABLE text_points (body TEXT, code TEXT NOT NULL PRIMARY KEY) STORAGE ROW"));
        take(seed.execute("INSERT INTO text_points VALUES (?, 'hit'), ('boundary', ?)", overflow,
                          work_boundary));
        const std::string inline_text(1024, 'p');
        for (int row = 0; row < 32; ++row) {
            take(seed.execute("INSERT INTO text_points VALUES (?, ?)", inline_text,
                              "padding-" + std::to_string(row)));
        }
        success(seed.commit());
        require(take(db.query(equality, hit)).rows.at(0).values == std::vector<Value>{overflow} &&
                    take(db.query(equality, long_key)).rows.at(0).values ==
                        std::vector<Value>{std::string{"boundary"}} &&
                    take(db.query(equality, null)).rows.empty(),
                "short, variable-work and NULL arguments retain exact results");
    }

    const auto damaged_coordinate = [&] {
        const auto file = take(paged::File::open(intact_path));
        const auto table = take(detail::read_paged_catalog_metadata(*file)).tables.at(0).table;
        const auto identity = take(file->anchor()).identity;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto location = [&](std::uint64_t id) {
            const auto entry =
                take(paged::lookup_row_directory(table.row_directory, identity, table.table_id, id, read));
            require(entry.has_value(), "selected TEXT-test identity has a durable locator");
            return std::get<paged::RowRecordLocation>(entry->location).page;
        };
        const auto last = location(34);
        require(location(1) != last, "cold TEXT damage belongs to an unrelated record page");
        return static_cast<std::size_t>(take(paged::page_offset(last.id))) + paged::kPageHeaderBytes;
    }();
    auto damaged = read_bytes(intact_path);
    auto& byte = damaged.at(damaged_coordinate);
    byte = static_cast<char>(byte ^ 1);
    write_bytes(damaged_path, damaged);
    auto wal = damaged_path;
    wal += ".wal";
    write_bytes(wal, {});

    {
        const auto db = take(Database::open(damaged_path));
        const auto found = take(db.query(equality, hit));
        require(found.columns == std::vector<std::string>{"payload"} && found.rows.size() == 1 &&
                    found.rows.front().values == std::vector<Value>{overflow},
                "the admitted hit skips unrelated damage and checks the reached overflow");
        auto pages =
            take(db.query_pages("SELECT body FROM text_points WHERE code = ? FETCH FIRST ROW ONLY", hit));
        const auto page = take(pages.next());
        require(page && page->size() == 1 && page->front().values == std::vector<Value>{overflow} &&
                    !take(pages.next()),
                "the indexed hit preserves the page reader's owned row and end");

        const auto full = db.query("SELECT body FROM text_points");
        const std::array<Value, 1> absent{std::string{"absent"}};
        const auto miss = db.query(equality, absent);
        const auto fallback = db.query(equality, long_key);
        reject(full, ErrorCode::corruption, "ordinary traversal reaches the damaged row page");
        reject(miss, ErrorCode::corruption, "an indexed TEXT miss still checks the directory");
        reject(fallback, ErrorCode::corruption, "an unconstrained key of one text work unit still scans");
        require(miss.error().message == full.error().message &&
                    fallback.error().message == full.error().message,
                "the miss and fallback settle the first reached record error");
        const auto missing = db.query(equality);
        reject(missing, ErrorCode::invalid_argument, "parameter binding precedes a page read");
        const std::array<Value, 2> extra{hit[0], std::int64_t{0}};
        const auto surplus = db.query(equality, extra);
        reject(surplus, ErrorCode::invalid_argument, "a completed hit checks the final parameter count");
        require(missing.error().message == "missing SQL parameter" &&
                    surplus.error().message == "SQL parameter count mismatch",
                "the admitted hit leaves both parameter diagnostics in their ordinary order");
    }
    require(read_bytes(damaged_path) == damaged, "the read paths leave the damaged checkpoint unchanged");
}

/// A checked binary interval keeps ordering, projected ownership and overflow fallback.
void cold_text_range_reads(const std::filesystem::path& path) {
    const std::string first{"a\0a", 3};
    const std::string second{"a\0c", 3};
    const std::string upper{"a\0z", 3};
    const auto overflow = std::string{"a\0d", 3} + std::string(1024, 'x');
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE keyed (id BIGINT NOT NULL, code TEXT NOT NULL PRIMARY KEY, "
                          "payload BIGINT NOT NULL) STORAGE ROW"));
        take(seed.execute("INSERT INTO keyed VALUES (30, ?, 300), (20, ?, -20), (10, ?, 100), "
                          "(40, 'outside', 400), (50, ?, 500)",
                          upper, second, first, overflow));
        success(seed.commit());
    }

    constexpr std::string_view sql = "SELECT code AS chosen, payload FROM keyed WHERE ? <= code AND code < ? "
                                     "ORDER BY chosen OFFSET 1 ROW FETCH NEXT 2 ROWS ONLY";
    const std::array<Value, 2> bounds{first, upper};
    const std::vector<std::string> columns{"chosen", "payload"};
    const std::vector<std::vector<Value>> expected{{second, std::int64_t{-20}},
                                                   {overflow, std::int64_t{500}}};
    const auto db = take(Database::open(path, {.max_workers = 1}));
    const auto result = take(db.query(sql, bounds));
    require(result.columns == columns &&
                std::ranges::equal(result.rows, expected, {}, &glifistore::Row::values),
            "binary bounds, ordered slicing and the overflow row produce the exact owning result");
    auto pages = take(db.query_pages(sql, bounds));
    const auto page = take(pages.next());
    require(page && std::ranges::equal(*page, expected, {}, &glifistore::Row::values) && !take(pages.next()),
            "the paged SQL entry point preserves the same projection, order and terminal state");
    const std::array<Value, 2> null_bound{std::monostate{}, upper};
    require(take(db.query(sql, null_bound)).rows.empty(), "a NULL lower bound retains SQL UNKNOWN");
}

/// A checked index page alone cannot justify a missing SQL row.
void cold_index_miss_checks_live_rows(const std::filesystem::path& path) {
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE ROW"));
        take(seed.execute("INSERT INTO ledger VALUES (1, 11), (2, 22)"));
        success(seed.commit());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto base = take(file->anchor());
        auto roots = take(file->root_set());
        {
            const auto registry = take(paged::EpochRegistry::create(base.identity, 1));
            const auto epoch = take(registry->register_epoch(base, roots));
            const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
                return file->read_page(ref, kind, bytes);
            };
            constexpr auto stream_bytes = 2 * (1 + sizeof(std::int64_t));
            auto exact =
                take(detail::PagedTableCursor::open(epoch, "ledger", read, {.row_bytes = stream_bytes}));
            require(!take(exact.find_primary(Value{std::int64_t{9}})) && !take(exact.next()),
                    "the complete dense directory proves a normal miss at the exact row budget");
            const detail::PagedTableReadLimits short_budget{.row_bytes = stream_bytes - 1};
            auto limited = take(detail::PagedTableCursor::open(epoch, "ledger", read, short_budget));
            auto ordinary = take(detail::PagedTableCursor::open(epoch, "ledger", read, short_budget));
            const auto miss = limited.find_primary(Value{std::int64_t{9}});
            const auto next = ordinary.next();
            reject(miss, ErrorCode::limit, "a short budget rejects the first dense row during a miss");
            reject(next, ErrorCode::limit, "the ordinary decoder also rejects the short budget");
            require(miss.error().message == next.error().message,
                    "dense miss fallback preserves the same byte-budget diagnostic");
            reject(limited.next(), ErrorCode::closed, "the rejected dense miss closes its traversal");
        }
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 1, "the index admission fixture has one table");
        auto descriptor = metadata.tables.front().table;
        const auto generation = base.generation + 1;
        const paged::PageRef index{base.high_water + 1, generation};
        const paged::PageRef table{base.high_water + 2, generation};
        const paged::PageRef names{base.high_water + 3, generation};
        const paged::PageRef identity{base.high_water + 4, generation};
        const paged::PageRef root{base.high_water + 5, generation};
        const Value first_key{std::int64_t{1}};
        const std::array entries{paged::PrimaryIndexEntry{std::cref(first_key), 1}};
        const paged::PrimaryIndexBinding binding{descriptor.table_id, descriptor.schema_version,
                                                 SqlType::bigint, 0};
        descriptor.primary_index = index;
        const std::array name_entries{paged::CatalogNameEntry{"ledger", descriptor.table_id, table}};
        roots.generation = generation;
        roots.high_water = root.id;
        roots.catalog = identity;
        roots.previous_root = base.root;
        roots.previous_high_water = base.high_water;
        roots.previous_mode = base.mode;
        const paged::Anchor target{generation, root.id, base.identity, root, base.mode};
        const std::array pages{take(paged::encode_primary_index_leaf(index, base.identity, binding, entries)),
                               take(paged::encode_table_descriptor(table, base.identity, descriptor)),
                               take(paged::encode_catalog_name_leaf(names, base.identity, name_entries)),
                               take(detail::encode_catalog_identity_root(
                                   identity, base.identity, {metadata.table_id_high_water, names})),
                               take(paged::encode_root_set(target, roots))};
        success(file->commit(target, pages));
    }

    const auto db = take(Database::open(path));
    const auto rows = take(db.query("SELECT id, n FROM ledger"));
    require(rows.rows.size() == 2 &&
                rows.rows[1].values == std::vector<Value>{std::int64_t{2}, std::int64_t{22}},
            "the authoritative directory retains the live row whose index key is absent");
    const auto hit = take(db.query("SELECT n FROM ledger WHERE id = 1"));
    require(hit.rows.size() == 1 && hit.rows.front().values == std::vector<Value>{std::int64_t{11}},
            "the present index entry still binds its exact row");
    const auto absent = take(db.query("SELECT n FROM ledger WHERE id = 9"));
    require(absent.columns == std::vector<std::string>{"n"} && absent.rows.empty(),
            "a query proves real absence in the intact directory");
    const auto omitted = db.query("SELECT n FROM ledger WHERE id = 2");
    reject(omitted, ErrorCode::corruption,
           "missing indexed entry rejects when the directory proves its row is live");
    require(omitted.error().message == "paged index omits a matching live row",
            "absence verification identifies the reached directory and index inconsistency");
    auto writer = take(db.begin_transaction());
    reject(
        writer.execute("INSERT INTO ledger VALUES (2, 99)"), ErrorCode::corruption,
        "a cold sparse transaction must verify the corrupt original graph before accepting a false absence");
    writer.rollback();
    reject_corrupt_backup(db, path);
}

/// Compare packed column groups to their exact live input under serial and worker schedules.
void packed_consolidation_tiles() {
    for (const auto workers : {std::size_t{1}, std::size_t{4}}) {
        const auto db = take(Database::open(":memory:", {.max_workers = workers}));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE tiles (id BIGINT PRIMARY KEY, a BIGINT NOT NULL, b BIGINT NOT NULL, "
                          "c BIGINT NOT NULL, d BIGINT NOT NULL, e BIGINT NOT NULL, f BIGINT NOT NULL, "
                          "g BIGINT NOT NULL, h BIGINT NOT NULL) STORAGE COLUMN"));
        constexpr auto insert = "INSERT INTO tiles VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)";
        constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
        constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
        for (std::int64_t key = -2051; key <= 2051; ++key) {
            take(seed.execute(insert, key, -key, 2 * key, key % 7, -3 * key, key + 9, key % 13,
                              key < 0 ? minimum : maximum, key * 5));
        }
        success(seed.commit());
        require(take(db.execute("DELETE FROM tiles WHERE id = -1988")).affected_rows == 1,
                "a gap splits the visible packed run");
        auto older = take(db.begin_transaction());
        constexpr auto rows = "SELECT * FROM tiles";
        const auto original = take(older.query(rows));
        require(original.rows.size() == 4102, "the admitted fixture has a short final run");
        success(db.consolidate());
        const auto consolidated = take(db.query(rows));
        const auto snapshot = take(older.query(rows));
        require(consolidated.rows.size() == original.rows.size() &&
                    snapshot.rows.size() == original.rows.size(),
                "consolidation and the pinned owner preserve all live rows");
        for (std::size_t ordinal = 0; ordinal < original.rows.size(); ++ordinal) {
            require(consolidated.rows[ordinal].values == original.rows[ordinal].values &&
                        snapshot.rows[ordinal].values == original.rows[ordinal].values,
                    "every typed column stays in the same encounter order across a gap");
        }
        constexpr auto aggregate = "SELECT SUM(a), SUM(b), MIN(g), MAX(g), COUNT(h) FROM tiles";
        require(take(db.query(aggregate)).rows.at(0).values ==
                    std::vector<Value>{std::int64_t{-1988}, std::int64_t{3976}, minimum, maximum,
                                       std::int64_t{4102}},
                "short packed tiles contribute exact signed bounds and sums");
    }
}

/// Verify fixed-width replacement across leaf windows and a retained older generation.
void paged_update_keeps_untouched_locations(const std::filesystem::path& path) {
    constexpr auto leaf = static_cast<std::int64_t>(paged::kMaxRowDirectoryLeafEntries);
    constexpr auto rows = leaf + 22 - leaf % 2;
    constexpr auto matched = "SELECT n, previous FROM ledger WHERE id = 170";
    constexpr auto untouched = "SELECT n, previous FROM ledger WHERE id = 171";
    const auto original = std::vector<Value>{Value{170}, Value{-170}};
    const auto updated = std::vector<Value>{Value{-170}, Value{170}};
    const auto neighbor = std::vector<Value>{Value{171}, Value{-171}};
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL, "
                          "previous BIGINT NOT NULL) STORAGE ROW"));
        for (std::int64_t id = 1; id <= rows; ++id) {
            take(seed.execute("INSERT INTO ledger VALUES (?, ?, ?)", id, id, -id));
        }
        success(seed.commit());
    }

    const auto inspect = [&] {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& table = metadata.tables.front().table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto entry = [&](std::uint64_t id) {
            const auto found = take(
                paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, id, read));
            require(found.has_value(), "the expected UPDATE identity has a durable locator");
            return *found;
        };
        return std::pair{table,
                         std::array{entry(170), entry(171), entry(static_cast<std::uint64_t>(rows - 10))}};
    };
    const auto before = inspect();

    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        const auto extent = std::filesystem::file_size(path);
        const auto late = db.execute("UPDATE ledger SET n = 100 / (id - ?) WHERE id >= 170", leaf + 1);
        reject(late, ErrorCode::invalid_argument, "a later replacement rejects earlier staged updates");
        require(late.error().message == "invalid BIGINT division" &&
                    std::filesystem::file_size(path) == extent,
                "late SQL errors preserve the published database extent");
        const auto extra = db.execute("UPDATE ledger SET n = 42 WHERE id >= 170", std::int64_t{1});
        reject(extra, ErrorCode::invalid_argument, "extra parameters discard all provisional replacements");
        require(extra.error().message == "SQL parameter count mismatch" &&
                    take(db.query(matched)).rows.front().values == original,
                "the first reached diagnostic preserves the exact original fixed-width row");
        const auto result = take(db.execute(
            "UPDATE ledger SET n = previous, previous = n WHERE (id / 2) * 2 = id AND id >= ?", 170));
        require(
            result.affected_rows == static_cast<std::uint64_t>((rows - 170) / 2 + 1) &&
                take(db.query(matched)).rows.front().values == updated &&
                take(db.query(untouched)).rows.front().values == neighbor &&
                take(pinned.query(matched)).rows.front().values == original,
            "paged replacement retains keys, neighbors and pinned rows while swapping original RHS values");
    }
    const auto changed = inspect();
    require(changed.first.primary_index == before.first.primary_index &&
                changed.first.row_id_high_water == before.first.row_id_high_water &&
                changed.second[0].row_id == before.second[0].row_id &&
                changed.second[0].version == changed.first.revision &&
                changed.second[0].location != before.second[0].location &&
                changed.second[1] == before.second[1] &&
                changed.second[2].row_id == before.second[2].row_id &&
                changed.second[2].version == changed.first.revision &&
                changed.second[2].location != before.second[2].location,
            "paged UPDATE keeps untouched locators and the key root across replacement windows");
    {
        const auto db = take(Database::open(path));
        require(take(db.execute("UPDATE ledger SET n = 1 / 0 WHERE id > ?", rows)).affected_rows == 0 &&
                    take(db.query(matched)).rows.front().values == updated,
                "paged UPDATE reopens with exact rows and skips unmatched assignments");
    }
    const auto missed = inspect();
    require(missed.first.revision > changed.first.revision &&
                missed.first.row_directory == changed.first.row_directory && missed.second == changed.second,
            "a checked miss publishes its table revision and retains the original directory");
}

/// A reopened BIGINT point writer must own the complete bound TEXT across abort, resize and replay.
void cold_bigint_text_update(const std::filesystem::path& path) {
    static constexpr std::string_view edit = "UPDATE edits SET v = ? WHERE id = ?";
    static constexpr std::string_view point = "SELECT v FROM edits WHERE id = ?";
    constexpr std::int64_t key = 170;
    const std::string original(16, 'a');
    const std::string replacement(16, 'b');
    const std::array<Value, 1> parameters{key};
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, v TEXT NOT NULL) STORAGE ROW"));
        std::string insert = "INSERT INTO edits VALUES ";
        std::vector<Value> values;
        constexpr std::int64_t count = 240;
        values.reserve(2 * count);
        for (std::int64_t id = 1; id <= count; ++id) {
            insert += id == 1 ? "(?,?)" : ",(?,?)";
            values.emplace_back(id);
            values.emplace_back(original);
        }
        require(take(seed.execute(insert, std::span<const Value>{values})).affected_rows == count,
                "install the inline TEXT fixture");
        success(seed.commit());
        success(db.checkpoint());
    }
    const auto verify = [&](auto& owner, const std::string& expected) {
        const auto result = take(owner.query(point, parameters));
        require(result.rows.size() == 1 && result.rows.front().values == std::vector<Value>{Value{expected}},
                "the bound BIGINT locator returns the exact owned TEXT bytes");
    };
    for (const bool discard : {true, false}) {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        auto writer = take(db.begin_transaction());
        std::array<Value, 2> bound{Value{replacement}, Value{key}};
        require(take(writer.execute(edit, bound)).affected_rows == 1,
                "the first operation on a reopened owner stages one same-width TEXT edit");
        bound.front() = std::string(32, 'x');
        bound.back() = key + 1;
        verify(writer, replacement);
        verify(pinned, original);
        verify(db, original);
        if (discard) {
            writer.rollback();
        } else {
            success(writer.commit());
        }
        verify(db, discard ? original : replacement);
        verify(pinned, original);
    }
    std::string longer = "an embedded";
    longer.push_back('\0');
    longer += "zero survives a wider replacement";
    {
        const auto db = take(Database::open(path));
        verify(db, replacement);
        auto writer = take(db.begin_transaction());
        require(take(writer.execute(edit, longer, key)).affected_rows == 1,
                "a variable-width replacement still resolves the same key");
        verify(writer, longer);
        verify(db, replacement);
        success(writer.commit());
    }
    const auto reopened = take(Database::open(path));
    verify(reopened, longer);
    const auto adjacent =
        take(reopened.query("SELECT id, v FROM edits WHERE id BETWEEN 169 AND 171 ORDER BY id"));
    require(adjacent.rows.size() == 3 &&
                adjacent.rows[0].values == std::vector<Value>{Value{key - 1}, Value{original}} &&
                adjacent.rows[1].values == std::vector<Value>{Value{key}, Value{longer}} &&
                adjacent.rows[2].values == std::vector<Value>{Value{key + 1}, Value{original}},
            "recovery preserves both neighbours and the one resized payload");
    success(reopened.check_integrity());
}

/// Edit and erase one inline TEXT row while sharing the untouched durable pages.
void paged_text_point_mutations(const std::filesystem::path& path) {
    std::string key = "code-170";
    key.push_back('\0');
    key += "with an embedded zero byte";
    const std::array<Value, 1> parameters{key};
    constexpr auto matched = "SELECT body, n FROM ledger WHERE code = ?";
    const auto original = std::vector<Value>{std::string{"before"}, Value{170}};
    const auto updated = std::vector<Value>{std::string{"a longer inline value"}, Value{170}};
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE ledger (code TEXT PRIMARY KEY NOT NULL, "
                          "body TEXT NOT NULL, n BIGINT NOT NULL) STORAGE ROW"));
        for (std::int64_t id = 1; id <= 360; ++id) {
            const auto code = id == 170 ? key : "code-" + std::to_string(id);
            take(seed.execute("INSERT INTO ledger VALUES (?, ?, ?)", code, std::string{"before"}, id));
        }
        success(seed.commit());
    }

    const auto inspect = [&] {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& table = metadata.tables.front().table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto entry = [&](std::uint64_t id) {
            return take(
                paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, id, read));
        };
        return std::tuple{anchor, table, entry(170), entry(171)};
    };
    const auto [before, previous, old_row, neighbor] = inspect();

    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        auto transaction = take(db.begin_transaction());
        const auto rejected =
            transaction.execute("UPDATE ledger SET n = 1 / 0 WHERE code = ?", key, std::int64_t{1});
        reject(rejected, ErrorCode::invalid_argument,
               "TEXT point errors precede surplus parameter admission");
        require(rejected.error().message == "invalid BIGINT division" &&
                    take(transaction.query(matched, parameters)).rows.front().values == original,
                "a rejected TEXT point statement preserves the transaction view");
        const auto edited =
            take(transaction.execute("UPDATE ledger SET body = ? WHERE ? = code", updated.front(), key));
        require(edited.affected_rows == 1 &&
                    take(transaction.query(matched, parameters)).rows.front().values == updated &&
                    take(pinned.query(matched, parameters)).rows.front().values == original,
                "TEXT point staging preserves the stable earlier snapshot");
        success(transaction.commit());
        require(take(db.query(matched, parameters)).rows.front().values == updated &&
                    take(pinned.query(matched, parameters)).rows.front().values == original,
                "TEXT point publication changes only the new generation");
    }

    const auto [after, current, new_row, untouched] = inspect();
    require(after.high_water - before.high_water <= 8 && current.primary_index == previous.primary_index &&
                current.row_id_high_water == previous.row_id_high_water && old_row && new_row && neighbor &&
                new_row->row_id == old_row->row_id && new_row->version == current.revision &&
                new_row->location != old_row->location && untouched == neighbor,
            "inline TEXT point UPDATE copies only bounded ancestor paths and the edited row");

    const std::string overflow(70'000, 'x');
    {
        const auto db = take(Database::open(path));
        require(take(db.query(matched, parameters)).rows.front().values == updated,
                "the retained TEXT index resolves the changed row after reopen");
        require(take(db.execute("UPDATE ledger SET body = ? WHERE code = ?", overflow, key)).affected_rows ==
                    1,
                "an overflow assignment takes the general typed rewrite");
    }
    {
        const auto db = take(Database::open(path));
        require(take(db.query(matched, parameters)).rows.front().values ==
                    std::vector<Value>{overflow, Value{170}},
                "overflow fallback preserves the binary TEXT key and value after reopen");
        require(take(db.execute("UPDATE ledger SET body = ? WHERE code = ?", updated.front(), key))
                        .affected_rows == 1,
                "the checked fallback restores the inline row");
    }
    const auto [populated, indexed, target, sibling] = inspect();
    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        auto transaction = take(db.begin_transaction());
        const auto rejected = transaction.execute("DELETE FROM ledger WHERE code = ?", key, key);
        reject(rejected, ErrorCode::invalid_argument, "a surplus parameter prevents TEXT deletion");
        require(rejected.error().message == "SQL parameter count mismatch" &&
                    take(transaction.query(matched, parameters)).rows.front().values == updated,
                "rejection leaves the typed key visible to the same transaction");
        require(take(transaction.execute("DELETE FROM ledger WHERE ? = code", key)).affected_rows == 1 &&
                    take(transaction.query(matched, parameters)).rows.empty(),
                "a private TEXT erasure hides only its exact binary key");
        success(transaction.commit());
        require(take(db.query(matched, parameters)).rows.empty() &&
                    take(pinned.query(matched, parameters)).rows.front().values == updated,
                "publication keeps the earlier root available to its pinned reader");
    }
    const auto [erased, remaining, removed, survivor] = inspect();
    require(target && sibling && removed && removed->row_id == target->row_id &&
                removed->version == remaining.revision &&
                std::holds_alternative<paged::RowTombstone>(removed->location) && survivor == sibling &&
                remaining.primary_index != indexed.primary_index &&
                remaining.row_id_high_water == indexed.row_id_high_water &&
                remaining.revision > indexed.revision && erased.high_water - populated.high_water <= 10,
            "TEXT erasure copies bounded ancestor paths and preserves the exact survivor locator");
    {
        const auto db = take(Database::open(path));
        require(take(db.query(matched, parameters)).rows.empty() &&
                    take(db.query("SELECT n FROM ledger WHERE code = 'code-171'")).rows.front().values ==
                        std::vector<Value>{Value{171}},
                "the reopened index preserves the checked miss and the adjacent hit");
    }
}

/// A checked UPDATE demotes physical segment locators without changing the prior snapshot.
void paged_update_demotes_column_segments(const std::filesystem::path& path) {
    constexpr auto values = "SELECT id, n FROM ledger ORDER BY id";
    const auto inspect = [&] {
        const auto file = take(paged::File::open(path));
        return take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
    };
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE COLUMN"));
        for (std::int64_t id = 1; id <= 180; ++id) {
            take(seed.execute("INSERT INTO ledger VALUES (?, ?)", id, -id));
        }
        success(seed.commit());
        success(db.consolidate());
    }
    for (const bool matches : {false, true}) {
        const auto original = inspect();
        require(!original.segment_manifest.is_null() && original.consolidated_rows == 180,
                "the fixed-width UPDATE fixture begins in physical column placement");
        {
            const auto db = take(Database::open(path));
            auto pinned = take(db.begin_transaction());
            const auto before = take(pinned.query(values));
            const auto changed = take(db.execute(matches ? "UPDATE ledger SET n = -n WHERE (id / 2) * 2 = id"
                                                         : "UPDATE ledger SET n = 1 / 0 WHERE id > 180"));
            auto expected = before.rows;
            for (std::size_t index = 1; matches && index < expected.size(); index += 2) {
                auto& cell = std::get<std::int64_t>(expected[index].values[1]);
                cell = -cell;
            }
            require(changed.affected_rows == (matches ? 90U : 0U) &&
                        std::ranges::equal(take(db.query(values)).rows, expected, {}, &Row::values,
                                           &Row::values) &&
                        std::ranges::equal(take(pinned.query(values)).rows, before.rows, {}, &Row::values,
                                           &Row::values),
                    "paged UPDATE demotes the prefix and preserves the snapshot's original segment");
        }
        const auto after = inspect();
        require(after.segment_manifest.is_null() && after.consolidated_rows == 0 &&
                    after.primary_index == original.primary_index && after.row_id_high_water == 180 &&
                    after.revision > original.revision,
                "a demoted prefix shares the exact key root and stable RowId extent");
        const auto reopened = take(Database::open(path));
        require(take(reopened.query("SELECT n FROM ledger WHERE id = 180")).rows.front().values.front() ==
                    Value{matches ? std::int64_t{180} : std::int64_t{-180}},
                "a demoted segment reopens through the original exact key");
        if (!matches) {
            success(reopened.consolidate());
        }
    }
}

/// Cold tuple order survives payload edits and deletion; touching either key still checks uniqueness.
void private_tuple_preservation(const std::filesystem::path& path) {
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE inventory (sku BIGINT NOT NULL, amount BIGINT NOT NULL, "
                        "region BIGINT NOT NULL, PRIMARY KEY (region, sku)) STORAGE ROW"));
        take(db.execute("INSERT INTO inventory VALUES (10, 1, 1), (20, 2, 1), (10, 3, 2), (30, 4, 2)"));
    }
    constexpr auto sql = "SELECT sku, amount, region FROM inventory ORDER BY region, sku";
    const auto verify = [&](auto& owner) {
        const auto rows = take(owner.query(sql)).rows;
        require(rows.size() == 3 && rows[0].values == std::vector<Value>{Value{10}, Value{11}, Value{1}} &&
                    rows[1].values == std::vector<Value>{Value{10}, Value{4}, Value{2}} &&
                    rows[2].values == std::vector<Value>{Value{30}, Value{5}, Value{2}},
                "the private candidate and reopened file retain exact surviving tuples after both failures");
    };
    {
        const auto original = take(Database::open(path));
        auto writer = take(original.begin_transaction());
        require(take(writer.execute("UPDATE inventory SET amount = amount + 10 WHERE region = 1"))
                        .affected_rows == 2,
                "a cold edit preserves declared tuple order across the physical sku inversion");
        reject(writer.execute("UPDATE inventory SET region = 1 WHERE region = 2 AND sku = 10"),
               ErrorCode::constraint, "the leading key cannot collide with a nonadjacent retained tuple");
        require(take(writer.execute("DELETE FROM inventory WHERE sku = 20")).affected_rows == 1,
                "a failed key edit leaves the admitted payload edit available for deletion");
        reject(writer.execute("UPDATE inventory SET amount = 99, sku = 10 WHERE sku = 30"),
               ErrorCode::constraint, "a later key assignment cannot borrow the deletion witness");
        require(
            take(writer.execute("UPDATE inventory SET amount = amount + 1 WHERE region = 2")).affected_rows ==
                2,
            "a retry reads the precise private survivors");
        verify(writer);
        require(take(original.query(sql)).rows.size() == 4,
                "private edits remain isolated until publication");
        success(writer.commit());
    }
    const auto reopened = take(Database::open(path));
    verify(reopened);
    success(reopened.check_integrity());
}

/// A first private mutation must admit rows beyond the index path of its physical hit.
void cold_pair_update_admission(const std::filesystem::path& directory) {
    // Compact rows can outnumber pair keys on a page. Span both physical limits.
    constexpr auto count = std::max(paged::kMaxBigintPairLeafEntries, paged::kMaxRowPageSlots) + 19;
    const auto path = directory / "cold-pair-owner.gsdb";
    const auto damaged = directory / "cold-pair-damage.gsdb";
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE inventory (sku BIGINT NOT NULL, amount BIGINT NOT NULL, "
                          "region BIGINT NOT NULL, PRIMARY KEY (region, sku)) STORAGE ROW"));
        for (std::size_t row = 0; row < count; ++row) {
            const auto id = static_cast<std::int64_t>(row);
            take(seed.execute("INSERT INTO inventory VALUES (?, ?, ?)", id % 64, -id, id / 64));
        }
        success(seed.commit());
        success(db.checkpoint());
    }
    const auto damaged_offset = [&] {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& table = metadata.tables.front().table;
        const auto identity = take(file->anchor()).identity;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto page = [&](std::uint64_t id) {
            const auto entry =
                take(paged::lookup_row_directory(table.row_directory, identity, table.table_id, id, read));
            require(entry.has_value(), "the cold pair fixture retains each selected identity");
            return std::get<paged::RowRecordLocation>(entry->location).page;
        };
        const auto last = page(count);
        require(last != page(1), "the damaged record sits beyond the requested payload page");
        return static_cast<std::size_t>(take(paged::page_offset(last.id))) + paged::kPageHeaderBytes;
    }();
    auto image = read_bytes(path);
    auto& byte = image.at(damaged_offset);
    byte = static_cast<char>(byte ^ 1);
    write_bytes(damaged, image);
    write_bytes(std::filesystem::path(damaged.string() + ".wal"), {});
    constexpr auto edit = "UPDATE inventory SET amount = 99 WHERE region = 0 AND sku = 0";
    constexpr auto probe = "SELECT amount FROM inventory WHERE region = 0 AND sku = 0";
    {
        const auto db = take(Database::open(damaged));
        auto writer = take(db.begin_transaction());
        reject(writer.execute(edit), ErrorCode::corruption,
               "a valid point hit cannot hide a corrupt later source row");
        writer.rollback();
        require(read_bytes(damaged) == image, "rejected private admission writes nothing to the source");
    }
    {
        const auto db = take(Database::open(path));
        auto writer = take(db.begin_transaction());
        require(take(writer.execute(edit)).affected_rows == 1 &&
                    take(writer.query(probe)).rows.at(0).values.front() == Value{99} &&
                    take(db.query(probe)).rows.at(0).values.front() == Value{0},
                "the admitted replacement remains private until acknowledgement");
        success(writer.commit());
    }
    const auto reopened = take(Database::open(path));
    require(take(reopened.query(probe)).rows.at(0).values.front() == Value{99},
            "the independently reopened owner retains the exact updated coordinate");
    success(reopened.check_integrity());
}

/// Verify ordered composite filtering and exact fallback for an inverted tuple sequence.
void paged_delete_composite_keys(const std::filesystem::path& path) {
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE ordered_keys (a BIGINT NOT NULL, b BIGINT NOT NULL, "
                        "flag BOOLEAN, PRIMARY KEY (a, b)) STORAGE ROW"));
        take(db.execute("CREATE TABLE inverted_keys (a BIGINT NOT NULL, b BIGINT NOT NULL, "
                        "flag BOOLEAN, PRIMARY KEY (a, b)) STORAGE ROW"));
        take(db.execute("INSERT INTO ordered_keys VALUES (1, 1, TRUE), (1, 2, NULL), "
                        "(2, 1, FALSE), (2, 2, TRUE)"));
        take(db.execute("INSERT INTO inverted_keys VALUES (2, 1, FALSE), (1, 1, TRUE), "
                        "(1, 2, NULL), (2, 2, TRUE)"));
    }
    const auto ordered_survivor = [&] {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto table =
            std::ranges::find(metadata.tables, "ordered_keys", &detail::PagedCatalogTableReference::name);
        require(table != metadata.tables.end() && !table->table.primary_index.is_null(),
                "the BIGINT pair retains a checked physical index");
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        auto entry = take(paged::lookup_row_directory(
            table->table.row_directory, take(file->anchor()).identity, table->table_id, 2, read));
        require(entry.has_value(), "the expected composite survivor has a durable locator");
        return *entry;
    };
    const auto before = ordered_survivor();
    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        const auto extra = db.execute("DELETE FROM ordered_keys WHERE flag", std::int64_t{1});
        reject(extra, ErrorCode::invalid_argument, "composite proof preserves final parameter admission");
        require(extra.error().message == "SQL parameter count mismatch" &&
                    take(db.query("SELECT a FROM ordered_keys")).rows.size() == 4,
                "failed ordered composite deletion retains all predecessor rows");
        require(take(db.execute("DELETE FROM ordered_keys WHERE flag")).affected_rows == 2 &&
                    take(db.execute("DELETE FROM inverted_keys WHERE flag")).affected_rows == 2 &&
                    take(pinned.query("SELECT a FROM ordered_keys")).rows.size() == 4,
                "both key orders preserve SQL filtering and pinned visibility");
    }
    require(ordered_survivor() == before, "the admitted ordering preserves the survivor's exact record");
    const auto db = take(Database::open(path));
    const auto expected = std::vector<Value>{Value{1}, Value{2}, Value{std::monostate{}}};
    const auto ordered = take(db.query("SELECT a, b, flag FROM ordered_keys ORDER BY a, b"));
    const auto inverted = take(db.query("SELECT a, b, flag FROM inverted_keys ORDER BY a, b"));
    require(ordered.rows.size() == 2 && inverted.rows.size() == 2 && ordered.rows[0].values == expected &&
                inverted.rows[0].values == expected && ordered.rows[1].values == inverted.rows[1].values,
            "both composite routes reopen with the exact surviving typed tuples");
}

/// Keep row-backed tails and demote segment survivors, including on a predicate miss.
void paged_delete_demotes_keyless_segments(const std::filesystem::path& path) {
    constexpr auto query = "SELECT id, n FROM ledger";
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE ledger (id BIGINT NOT NULL, n BIGINT) STORAGE COLUMN"));
        take(db.execute("CREATE TABLE retained (id BIGINT NOT NULL, n BIGINT) STORAGE COLUMN"));
        take(db.execute("INSERT INTO ledger VALUES (1, 3), (2, NULL), (3, 5), (4, 1)"));
        take(db.execute("INSERT INTO retained VALUES (1, NULL), (2, 5)"));
        success(db.consolidate());
        take(db.execute("INSERT INTO ledger VALUES (5, 0)"));
    }
    const auto placement = [&] {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto& ledger = metadata.tables.at(0).table;
        const auto& retained = metadata.tables.at(1).table;
        const auto anchor = take(file->anchor());
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto entry = [&](std::uint64_t id) {
            auto located = take(paged::lookup_row_directory(ledger.row_directory, anchor.identity,
                                                            ledger.table_id, id, read));
            require(located.has_value(), "the expected segment or row-backed survivor is present");
            return *located;
        };
        return std::tuple{ledger, retained, entry(2), entry(5)};
    };
    const auto before = placement();
    require(!std::get<0>(before).segment_manifest.is_null() &&
                !std::get<1>(before).segment_manifest.is_null() &&
                std::holds_alternative<paged::SegmentRowLocation>(std::get<2>(before).location) &&
                std::holds_alternative<paged::RowRecordLocation>(std::get<3>(before).location),
            "the fixture has a durable nullable segment and a row-backed tail");
    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        const auto extent = std::filesystem::file_size(path);
        const auto late = db.execute("DELETE FROM ledger WHERE 100 / (id - 3) < 0");
        reject(late, ErrorCode::invalid_argument, "a later segment-row error discards earlier selections");
        require(late.error().message == "invalid BIGINT division" &&
                    std::filesystem::file_size(path) == extent,
                "a failed predicate preserves the exact predecessor extent");
        require(take(db.execute("DELETE FROM ledger WHERE n > 1")).affected_rows == 2,
                "a keyless segment filter deletes matching rows and keeps SQL NULL");
        require(take(db.execute("DELETE FROM retained WHERE id < 0")).affected_rows == 0,
                "a checked miss retains every logical value");
        const auto current = take(db.query(query));
        const auto original = take(pinned.query(query));
        require(current.rows.size() == 3 &&
                    current.rows[0].values == std::vector<Value>{Value{2}, Value{std::monostate{}}} &&
                    original.rows.size() == 5 &&
                    original.rows[0].values == std::vector<Value>{Value{1}, Value{3}},
                "the new row directory and pinned original segment remain separately visible");
    }
    const auto after = placement();
    require(std::get<0>(after).segment_manifest.is_null() && std::get<0>(after).consolidated_rows == 0 &&
                std::get<0>(after).row_id_high_water == 5 && std::get<1>(after).segment_manifest.is_null() &&
                std::get<1>(after).revision > std::get<1>(before).revision &&
                std::holds_alternative<paged::RowRecordLocation>(std::get<2>(after).location) &&
                std::get<2>(after).row_id == std::get<2>(before).row_id &&
                std::get<3>(after) == std::get<3>(before),
            "the segment survivors get new row records and the tail keeps its exact original locator");
    const auto db = take(Database::open(path));
    const auto survivors = take(db.query(query));
    const auto miss = take(db.query("SELECT id, n FROM retained"));
    require(survivors.rows.size() == 3 &&
                survivors.rows[1].values == std::vector<Value>{Value{4}, Value{1}} &&
                survivors.rows[2].values == std::vector<Value>{Value{5}, Value{0}} && miss.rows.size() == 2 &&
                miss.rows[0].values == std::vector<Value>{Value{1}, Value{std::monostate{}}} &&
                miss.rows[1].values == std::vector<Value>{Value{2}, Value{5}},
            "reopen preserves all typed survivors and the zero-match demotion");
}

/// Filter row pages directly and preserve the original record witnesses of every survivor.
void paged_delete_keeps_survivor_locations(const std::filesystem::path& path) {
    constexpr auto values = "SELECT serial FROM notes";
    const auto serials = [&](auto& owner) {
        std::vector<std::int64_t> output;
        const auto result = take(owner.query(values));
        for (const auto& row : result.rows) {
            output.push_back(std::get<std::int64_t>(row.values.front()));
        }
        return output;
    };
    const auto initial = std::vector<std::int64_t>{1, 2, 3, 4};
    const auto survivors = std::vector<std::int64_t>{2, 3};
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE notes (serial BIGINT NOT NULL, flag BOOLEAN, payload TEXT) "
                        "STORAGE ROW"));
        take(db.execute("CREATE TABLE support (value BIGINT)"));
        take(db.execute("CREATE TABLE keyed (id BIGINT PRIMARY KEY, payload BIGINT NOT NULL) "
                        "STORAGE COLUMN"));
        take(db.execute("INSERT INTO notes VALUES (1, TRUE, 'remove'), (2, NULL, 'retain'), "
                        "(3, FALSE, 'retain too'), (4, NULL, 'bound key')"));
        take(db.execute("INSERT INTO support VALUES (7)"));
        take(db.execute("INSERT INTO keyed VALUES (1, 21), (2, 22)"));
        success(db.consolidate());
    }

    const auto inspect_rows = [&] {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto found =
            std::ranges::find(metadata.tables, "notes", &detail::PagedCatalogTableReference::name);
        require(found != metadata.tables.end(), "the paged DELETE preserves its table identity");
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto entry = [&](std::uint64_t id) {
            return take(paged::lookup_row_directory(found->table.row_directory, anchor.identity,
                                                    found->table_id, id, read));
        };
        return std::pair{found->table.row_id_high_water,
                         std::array{entry(1), entry(2), entry(3), entry(4), entry(5)}};
    };
    const auto original = inspect_rows();

    {
        const auto db = take(Database::open(path));
        const auto invalid = db.execute("DELETE FROM notes WHERE 100 / (serial - 3) < 0");
        reject(invalid, ErrorCode::invalid_argument,
               "a later predicate error rejects earlier selected deletes");
        require(invalid.error().message == "invalid BIGINT division" && serials(db) == initial,
                "rejection preserves every original row and the first SQL arithmetic diagnostic");
        const auto extra = db.execute("DELETE FROM notes WHERE serial < 3", std::int64_t{3});
        reject(extra, ErrorCode::invalid_argument, "extra parameters reject before staging a new directory");
        require(extra.error().message == "SQL parameter count mismatch" && serials(db) == initial,
                "final parameter admission leaves earlier selection private");
        auto pinned = take(db.begin_transaction());
        auto same = take(db.begin_transaction());
        auto disjoint = take(db.begin_transaction());
        take(same.execute("UPDATE notes SET payload = 'stale' WHERE serial = 2"));
        take(disjoint.execute("UPDATE support SET value = 8"));
        const auto deleted = take(db.execute("DELETE FROM notes WHERE flag OR serial = ?", std::int64_t{4}));
        require(deleted.affected_rows == 2 && serials(db) == survivors && serials(pinned) == initial,
                "predicate selection preserves SQL NULL and both pinned generations");
        reject(same.commit(), ErrorCode::conflict, "resident writer conflicts with the paged table revision");
        success(disjoint.commit());
        require(take(db.query("SELECT value FROM support")).rows.front().values.front() == Value{8} &&
                    serials(db) == survivors,
                "resident rebase observes the paged deletion and preserves the disjoint update");
        auto stale = take(db.begin_transaction());
        take(stale.execute("UPDATE notes SET payload = 'stale' WHERE serial = 2"));
        require(take(db.execute("DELETE FROM notes WHERE serial = 99")).affected_rows == 0,
                "a verified paged miss reports zero affected rows");
        reject(stale.commit(), ErrorCode::conflict, "a paged miss still advances the table revision");
    }
    const auto filtered = inspect_rows();
    require(filtered.first == 4 && !filtered.second[0] && filtered.second[1] == original.second[1] &&
                filtered.second[2] == original.second[2] && !filtered.second[3],
            "partial deletion reuses exact survivor PageRefs, slots and versions");

    {
        const auto db = take(Database::open(path));
        require(take(db.execute("DELETE FROM notes")).affected_rows == 2 && serials(db).empty(),
                "unconditional deletion publishes an empty directory");
        require(take(db.reclaim_pages()) != 0, "maintenance reclaims the now unreachable record pages");
    }
    const auto reserved = [&] {
        const auto file = take(paged::File::open(path));
        const auto roots = take(file->root_set());
        require(roots.credit_count >= 6, "maintenance provides room for the complete dense insert");
        return std::pair{take(file->anchor()), roots};
    }();
    {
        const auto db = take(Database::open(path));
        require(take(db.execute("INSERT INTO notes VALUES (7, FALSE, 'after deletion')")).affected_rows == 1,
                "the ordinary writer resumes from the paged successor");
    }
    {
        const auto file = take(paged::File::open(path));
        const auto roots = take(file->root_set());
        const auto anchor = take(file->anchor());
        require(roots.credit_count < reserved.second.credit_count &&
                    anchor.high_water == reserved.first.high_water,
                "dense SQL consumes reclaimed addresses without extending the file");
        const auto consumed = reserved.second.credit_count - roots.credit_count;
        require(
            consumed > 1 && anchor.root.id == reserved.second.credits[consumed - 1] &&
                std::ranges::equal(
                    std::span(roots.credits).first(roots.credit_count),
                    std::span(reserved.second.credits).first(reserved.second.credit_count).subspan(consumed)),
            "the root is last in the consumed prefix and the exact remaining credits survive");
    }
    const auto appended = inspect_rows();
    require(appended.first == 5 && appended.second[4] && appended.second[4]->row_id == 5,
            "an empty paged deletion retains the RowId high water for the next insert");
    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        require(take(db.execute("DELETE FROM keyed")).affected_rows == 2 &&
                    take(db.query("SELECT payload FROM keyed")).rows.empty() &&
                    take(pinned.query("SELECT payload FROM keyed")).rows.size() == 2,
                "unconditional deletion drops a live keyed segment and preserves pinned data");
    }
    {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto found =
            std::ranges::find(metadata.tables, "keyed", &detail::PagedCatalogTableReference::name);
        require(found != metadata.tables.end() && found->table.row_id_high_water == 2 &&
                    found->table.row_directory.is_null() && found->table.primary_index.is_null() &&
                    found->table.segment_manifest.is_null(),
                "the keyed empty successor preserves its identity and drops all data roots");
    }
}

/// A sparse statement retains encounter identities and can feed a complete multi-table commit.
void private_dense_point_update(const std::filesystem::path& path, bool consolidated) {
    constexpr std::string_view update = "UPDATE edits SET a = b, b = a WHERE ? = id";
    constexpr std::string_view point = "SELECT a, b FROM edits WHERE id = 4";
    const std::array<Value, 1> key{std::int64_t{4}};
    const std::vector<Value> before{std::int64_t{7}, std::int64_t{8}};
    const std::vector<Value> after{std::int64_t{8}, std::int64_t{7}};
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, a BIGINT NOT NULL, b BIGINT NOT NULL)"));
        take(db.execute("CREATE TABLE audit (applied BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO edits VALUES (9, 2, 3), (4, 7, 8), (1, 13, 14)"));
        if (consolidated) {
            success(db.consolidate());
        }
        require(take(db.query(point)).rows.at(0).values == before,
                "a native point read can precede sparse mutation on the same epoch");
        {
            auto transaction = take(db.begin_transaction());
            const std::array<Value, 1> absent{std::int64_t{3}};
            require(take(transaction.execute(update, absent)).affected_rows == 0 &&
                        take(transaction.query(point)).rows.at(0).values == before,
                    "a checked absent key leaves the private view unchanged");
            transaction.rollback();
        }
        {
            auto transaction = take(db.begin_transaction());
            const std::array<Value, 2> surplus{std::int64_t{4}, std::int64_t{0}};
            const auto failed = transaction.execute("UPDATE edits SET a = 1 / 0 WHERE id = ?", surplus);
            require(!failed && failed.error().message == "invalid BIGINT division",
                    "the targeted assignment fails before the final parameter-count check");
            require(take(transaction.execute(update, key)).affected_rows == 1 &&
                        take(transaction.query(point)).rows.at(0).values == after,
                    "the private view uses both replacement values from the original row");
            transaction.rollback();
        }
        require(take(db.query(point)).rows.at(0).values == before, "rollback preserves the committed row");
        auto prior = take(db.begin_transaction());
        auto writer = take(db.begin_transaction());
        require(take(writer.execute(update, key)).affected_rows == 1, "the next transaction stages one edit");
        take(writer.execute("INSERT INTO audit VALUES (4)"));
        success(writer.commit());
        require(take(db.query(point)).rows.at(0).values == after,
                "the successor's checked table binding returns the new point value");
        require(take(prior.query(point)).rows.at(0).values == before,
                "multi-table publication retains the earlier record for a pinned reader");
        require(take(prior.execute("UPDATE edits SET a = a + 1 WHERE id = ?", key)).affected_rows == 1 &&
                    take(prior.query(point)).rows.at(0).values ==
                        std::vector<Value>{std::int64_t{8}, std::int64_t{8}},
                "the point probe follows the writer's retained epoch after a newer publication");
        reject(prior.commit(), ErrorCode::conflict, "an older point write cannot replace a newer table");
    }
    const auto db = take(Database::open(path));
    require(take(db.query(point)).rows.at(0).values == after &&
                take(db.query("SELECT a FROM edits WHERE id = 9")).rows.at(0).values[0] ==
                    Value{std::int64_t{2}} &&
                take(db.query("SELECT a FROM edits WHERE id = 1")).rows.at(0).values[0] ==
                    Value{std::int64_t{13}} &&
                take(db.query("SELECT applied FROM audit")).rows.at(0).values[0] == Value{std::int64_t{4}},
            "reopen binds each inverted key to its exact original or successor record");
}

/// Exhaust each private allocation without installing a partially edited column set.
void consolidated_point_allocation_cuts() {
    const auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, a BIGINT NOT NULL, b BIGINT NOT NULL)"));
    take(db.execute("INSERT INTO edits VALUES (1, 7, 8), (2, 11, 12)"));
    success(db.consolidate());
    constexpr auto point = "SELECT a, b FROM edits WHERE id = 1";
    for (std::size_t cut = 0; cut != 128; ++cut) {
        auto transaction = take(db.begin_transaction());
        take(transaction.execute("UPDATE edits SET a = 9 WHERE id = 1"));
        const auto result = [&] {
            const test::AllocationFailure exhausted{cut};
            return transaction.execute("UPDATE edits SET a = b, b = a WHERE id = 1");
        }();
        const auto actual = take(transaction.query(point)).rows.at(0).values;
        if (result) {
            require(cut > 1 && result->affected_rows == 1 &&
                        actual == std::vector<Value>{std::int64_t{8}, std::int64_t{9}},
                    "the successful retry installs both columns together");
            return;
        }
        require(result.error().code == ErrorCode::limit &&
                    actual == std::vector<Value>{std::int64_t{9}, std::int64_t{8}},
                "every cut preserves the preceding private edit without installing either replacement");
    }
    throw std::runtime_error("allocation sweep never reached the successful point update");
}

/// Exercise a bounded private key set across successful and failed statements and stable RowId transitions.
void sparse_keyed_write_set(const std::filesystem::path& path) {
    constexpr std::int64_t rows = 600;
    constexpr auto values = "SELECT n FROM ledger WHERE id = ?";
    const auto value_for = [&](auto& owner, std::int64_t key) {
        return take(owner.query(values, std::array{Value{key}}));
    };
    const auto inspect = [&](std::uint64_t id) {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto table = metadata.tables.front().table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        auto entry =
            take(paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, id, read));
        return std::pair{table, std::move(entry)};
    };
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE ROW"));
        for (std::int64_t id = 1; id <= rows; ++id) {
            take(seed.execute("INSERT INTO ledger VALUES (?, ?)", id, id * 10));
        }
        success(seed.commit());
    }
    const auto before_batch = inspect(2);
    {
        const auto db = take(Database::open(path));
        const auto previous_size = std::filesystem::file_size(path);
        auto pinned = take(db.begin_transaction());
        auto edit = take(db.begin_transaction());
        take(edit.execute("UPDATE ledger SET n = n + 1 WHERE id = 1"));
        take(edit.execute("UPDATE ledger SET n = n + 2 WHERE id = 600"));
        reject(edit.execute("UPDATE ledger SET n = 1 / 0 WHERE id = ?", std::int64_t{1}, std::int64_t{99}),
               ErrorCode::invalid_argument, "a later assignment error preserves the previous sparse edits");
        require(value_for(edit, 1).rows.front().values == std::vector<Value>{Value{11}} &&
                    value_for(edit, 600).rows.front().values == std::vector<Value>{Value{6002}} &&
                    value_for(pinned, 1).rows.front().values == std::vector<Value>{Value{10}},
                "two distinct sparse replacements remain private and visible to the same writer");
        success(edit.commit());
        require(value_for(db, 600).rows.front().values == std::vector<Value>{Value{6002}} &&
                    value_for(pinned, 600).rows.front().values == std::vector<Value>{Value{6000}} &&
                    std::filesystem::file_size(path) - previous_size <= 10 * paged::kPageBytes,
                "one bounded committed update batch retains the earlier snapshot");
    }
    const auto after_batch = inspect(2);
    require(after_batch.first.primary_index == before_batch.first.primary_index &&
                after_batch.second == before_batch.second,
            "multipoint path copying preserves the entire primary root and untouched record incarnation");
    const auto before_append = inspect(1);
    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        auto edit = take(db.begin_transaction());
        const auto before = std::filesystem::file_size(path);
        require(take(edit.execute("INSERT INTO ledger VALUES (-5, 65)")).affected_rows == 1 &&
                    value_for(edit, -5).rows.front().values == std::vector<Value>{Value{65}},
                "a nonmonotone key has an exact private absence and new RowId");
        success(edit.commit());
        require(value_for(pinned, -5).rows.empty() &&
                    std::filesystem::file_size(path) - before <= 12 * paged::kPageBytes,
                "arbitrary-key singleton publication retains bounded directory and index paths");
    }
    const auto appended = inspect(1);
    require(appended.first.row_id_high_water == rows + 1 && appended.second == before_append.second,
            "a keyed insert shares the exact untouched row incarnation");
    {
        const auto db = take(Database::open(path));
        auto erase = take(db.begin_transaction());
        require(take(erase.execute("DELETE FROM ledger WHERE ? = id", std::int64_t{2})).affected_rows == 1 &&
                    value_for(erase, 2).rows.empty(),
                "direct keyed deletion removes the original live identity");
        success(erase.commit());
    }
    const auto deleted = inspect(2);
    require(deleted.first.row_id_high_water == rows + 1 &&
                (!deleted.second || std::holds_alternative<paged::RowTombstone>(deleted.second->location)),
            "erasure retains assigned identity high water");
    const auto rank_free_before = inspect(600);
    const auto rank_free_untouched = inspect(1);
    {
        const auto db = take(Database::open(path));
        const auto before = std::filesystem::file_size(path);
        auto pinned = take(db.begin_transaction());
        auto edit = take(db.begin_transaction());
        const auto invalid =
            edit.execute("UPDATE ledger SET n = 1 / 0 WHERE id = ?", std::int64_t{600}, std::int64_t{99});
        require(!invalid && invalid.error().message == "invalid BIGINT division",
                "the gapped UPDATE preserves assignment failure before surplus parameter validation");
        require(take(edit.execute("UPDATE ledger SET n = 1 / 0 WHERE id = 2")).affected_rows == 0 &&
                    take(edit.execute("UPDATE ledger SET n = 1 / 0 WHERE id = NULL")).affected_rows == 0,
                "gapped missing and NULL keys still skip fallible assignment evaluation");
        require(take(edit.execute("UPDATE ledger SET n = -(n + ?) WHERE ? = id", std::int64_t{3},
                                  std::int64_t{600}))
                            .affected_rows == 1 &&
                    value_for(edit, 600).rows.front().values == std::vector<Value>{Value{-6005}} &&
                    value_for(pinned, 600).rows.front().values == std::vector<Value>{Value{6002}},
                "rank-free fixed work updates the original typed row without changing its identity");
        success(edit.commit());
        require(value_for(db, 600).rows.front().values == std::vector<Value>{Value{-6005}} &&
                    value_for(pinned, 600).rows.front().values == std::vector<Value>{Value{6002}} &&
                    std::filesystem::file_size(path) - before <= 10 * paged::kPageBytes,
                "a rank-free singleton copies bounded paths and retains the pinned source");
    }
    const auto rank_free_after = inspect(600);
    require(rank_free_after.first.primary_index == rank_free_before.first.primary_index &&
                rank_free_after.first.row_id_high_water == rank_free_before.first.row_id_high_water &&
                rank_free_after.second && rank_free_before.second &&
                rank_free_after.second->version != rank_free_before.second->version &&
                inspect(1).second == rank_free_untouched.second,
            "rank-free physical replacement preserves the index, identities and exact untouched record");
    {
        const auto db = take(Database::open(path));
        auto older = take(db.begin_transaction());
        auto edit = take(db.begin_transaction());
        take(edit.execute("DELETE FROM ledger WHERE id = 3"));
        take(edit.execute("INSERT INTO ledger VALUES (3, 300), (999, 909)"));
        take(edit.execute("DELETE FROM ledger WHERE id = 999"));
        const auto duplicate = edit.execute("INSERT INTO ledger VALUES (?, ?)", std::int64_t{7},
                                            std::int64_t{70}, std::int64_t{0});
        require(!duplicate && duplicate.error().code == ErrorCode::constraint &&
                    duplicate.error().message == "duplicate PRIMARY KEY",
                "verified uniqueness fails before final surplus parameter admission");
        const auto input_error = edit.execute("INSERT INTO ledger VALUES (7, 1), (1000, 1 / 0)");
        require(!input_error && input_error.error().message == "invalid BIGINT division",
                "later incoming expressions settle before checking a duplicate key");
        require(value_for(edit, 3).rows.front().values == std::vector<Value>{Value{300}} &&
                    value_for(edit, 999).rows.empty() &&
                    value_for(older, 3).rows.front().values == std::vector<Value>{Value{30}},
                "deleted and reinserted keys, cancelled append and failed statements compose exactly");
        success(edit.commit());
    }
    const auto replaced = inspect(3);
    const auto reinserted = inspect(rows + 2);
    require(
        replaced.first.row_id_high_water == rows + 3 &&
            (!replaced.second || std::holds_alternative<paged::RowTombstone>(replaced.second->location)) &&
            reinserted.second && !std::holds_alternative<paged::RowTombstone>(reinserted.second->location) &&
            !inspect(rows + 3).second,
        "reinsert owns a new RowId and a cancelled insertion still advances high water");
    {
        const auto db = take(Database::open(path));
        auto edit = take(db.begin_transaction());
        take(edit.execute("DELETE FROM ledger WHERE id = -5"));
        take(edit.execute("INSERT INTO ledger VALUES (-5, 66)"));
        const auto current = value_for(edit, -5);
        require(current.rows.front().values == std::vector<Value>{Value{66}},
                "a gapped predecessor supports a private replacement of the key identity");
        edit.rollback();
        require(value_for(db, -5).rows.front().values == std::vector<Value>{Value{65}},
                "rollback discards both sparse changes");
        auto next = take(db.begin_transaction());
        take(next.execute("INSERT INTO ledger VALUES (-6, 67)"));
        success(next.commit());
    }
    require(inspect(rows + 4).second.has_value(), "rollback cannot consume the next committed RowId");
    const auto db = take(Database::open(path));
    require(value_for(db, 2).rows.empty() &&
                value_for(db, 3).rows.front().values == std::vector<Value>{Value{300}} &&
                value_for(db, 600).rows.front().values == std::vector<Value>{Value{-6005}} &&
                value_for(db, -6).rows.front().values == std::vector<Value>{Value{67}},
            "the exact private write-set outcome survives reopen");
}

/// Structural batches preserve old record incarnations at split and collapse boundaries.
void sparse_structural_batches(const std::filesystem::path& path, std::size_t count) {
    constexpr std::int64_t batch = 32;
    const auto last = static_cast<std::int64_t>(count);
    const auto lookup = [&](auto& owner, std::int64_t key) {
        return take(owner.query("SELECT n FROM ledger WHERE id = ?", std::array{Value{key}}));
    };
    const auto insert_rows = [&](auto& owner, std::int64_t first, std::int64_t size) {
        std::string sql{"INSERT INTO ledger VALUES "};
        std::vector<Value> values;
        for (std::int64_t index = 0; index < size; ++index) {
            if (index != 0) {
                sql += ',';
            }
            sql += "(?,?)";
            values.emplace_back(first + index);
            values.emplace_back((first + index) * 10);
        }
        require(take(owner.execute(sql, std::span<const Value>{values})).affected_rows ==
                    static_cast<std::uint64_t>(size),
                "bounded insert result count");
    };

    struct Layout {
        paged::TableDescriptor table;
        paged::RowDirectoryEntry first;
        std::optional<paged::RowDirectoryEntry> last_insert;
        std::uint8_t primary_height;
        std::uint8_t directory_height;
    };

    const auto inspect = [&](std::uint64_t id) {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto table = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto first =
            take(paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, 1, read));
        require(first.has_value(), "first assigned RowId remains in the directory");
        auto last_insert =
            take(paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, id, read));
        paged::PageImage page;
        success(read(table.primary_index, paged::PageKind::index, page));
        auto height =
            take(paged::PrimaryIndexView::open(page, table.primary_index, anchor.identity,
                                               {table.table_id, table.schema_version, SqlType::bigint}))
                .height();
        success(read(table.row_directory, paged::PageKind::row_directory, page));
        auto directory_height =
            take(paged::RowDirectoryView::open(page, table.row_directory, anchor.identity, table.table_id))
                .height();
        return Layout{table, *first, std::move(last_insert), height, directory_height};
    };
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE ROW"));
        for (std::int64_t first = 1; first <= last; first += batch) {
            insert_rows(seed, first, std::min(batch, last - first + 1));
        }
        success(seed.commit());
    }
    const auto before = inspect(1);
    {
        const auto db = take(Database::open(path));
        const auto initial_bytes = std::filesystem::file_size(path);
        auto pinned = take(db.begin_transaction());
        auto edit = take(db.begin_transaction());
        insert_rows(edit, last + 1, batch);
        require(lookup(edit, last + batch).rows.front().values ==
                        std::vector<Value>{Value{(last + batch) * 10}} &&
                    lookup(pinned, last + batch).rows.empty(),
                "batch insertion is private until acknowledged");
        success(edit.commit());
        require(lookup(db, last + batch).rows.size() == 1 && lookup(pinned, last + batch).rows.empty() &&
                    std::filesystem::file_size(path) - initial_bytes <= 12 * paged::kPageBytes,
                "insert batch has bounded copied pages and retains the old root");
    }
    const auto after = inspect(count + static_cast<std::size_t>(batch));
    require(after.first == before.first && after.table.row_id_high_water == count + batch &&
                after.last_insert &&
                std::holds_alternative<paged::RowRecordLocation>(after.last_insert->location),
            "structural batch appends records without rewriting the previous identities");
    if (count == paged::kMaxBigintPrimaryIndexLeafEntries) {
        require(before.primary_height == 0 && after.primary_height == 1,
                "the full primary leaf splits during the bounded batch");
    } else {
        require(before.directory_height == 0 && after.directory_height == 1,
                "the full directory leaf splits during the bounded batch");
    }
    {
        const auto db = take(Database::open(path));
        const auto initial_bytes = std::filesystem::file_size(path);
        auto pinned = take(db.begin_transaction());
        auto edit = take(db.begin_transaction());
        constexpr auto range = "DELETE FROM ledger WHERE id >= ? AND id < ?";
        reject(edit.execute(range, last + 1, last + batch + 1, std::int64_t{0}), ErrorCode::invalid_argument,
               "surplus range DELETE parameter rejects before the private transition");
        require(lookup(edit, last + batch).rows.size() == 1 &&
                    take(edit.execute(range, last + 1, last + batch + 1)).affected_rows == batch &&
                    lookup(edit, last + batch).rows.empty(),
                "fixed-work range erasure settles the exact original rows");
        success(edit.commit());
        require(lookup(db, last + batch).rows.empty() && lookup(pinned, last + batch).rows.size() == 1 &&
                    std::filesystem::file_size(path) - initial_bytes <= 10 * paged::kPageBytes,
                "erasure batch retains acknowledged old readers and bounds page growth");
    }
    const auto erased = inspect(count + static_cast<std::size_t>(batch));
    require(erased.first == before.first && erased.last_insert &&
                std::holds_alternative<paged::RowTombstone>(erased.last_insert->location) &&
                erased.table.row_id_high_water == after.table.row_id_high_water &&
                erased.primary_height == before.primary_height,
            "erasure preserves the earlier record, assigned high water and collapsed primary root");
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        auto edit = take(db.begin_transaction());
        require(take(edit.execute("DELETE FROM ledger WHERE id >= ? AND id < ?", std::int64_t{2},
                                  std::int64_t{4}))
                        .affected_rows == 2,
                "erase from the current gapped RowId source");
        take(edit.execute("UPDATE ledger SET n = 444 WHERE id = 4"));
        take(edit.execute("DELETE FROM ledger WHERE id = 5"));
        take(edit.execute("INSERT INTO ledger VALUES (5, 50)"));
        take(edit.execute("INSERT INTO ledger VALUES (?, 90), (?, 91), (-100, 92)", largest, smallest));
        take(edit.execute("DELETE FROM ledger WHERE id = ?", std::int64_t{-100}));
        require(take(edit.execute("DELETE FROM ledger WHERE id > ? AND id <= ?", largest, largest))
                            .affected_rows == 0 &&
                    lookup(edit, 2).rows.empty() && lookup(edit, smallest).rows.size() == 1 &&
                    lookup(edit, 4).rows.front().values == std::vector<Value>{Value{444}},
                "mixed net edits admit signed endpoints, updates, reinsertion and canceled identities");
        success(edit.commit());
        require(lookup(pinned, 2).rows.size() == 1 && lookup(pinned, smallest).rows.empty() &&
                    lookup(pinned, 4).rows.front().values == std::vector<Value>{Value{40}},
                "mixed changes leave the earlier generation intact");
    }
    {
        const auto db = take(Database::open(path));
        require(lookup(db, 2).rows.empty() && lookup(db, 3).rows.empty() && lookup(db, -100).rows.empty() &&
                    lookup(db, 4).rows.front().values == std::vector<Value>{Value{444}} &&
                    lookup(db, 5).rows.front().values == std::vector<Value>{Value{50}} &&
                    lookup(db, smallest).rows.front().values == std::vector<Value>{Value{91}} &&
                    lookup(db, largest).rows.front().values == std::vector<Value>{Value{90}} &&
                    take(db.query("SELECT COUNT(*) FROM ledger")).rows.front().values ==
                        std::vector<Value>{Value{last}},
                "mixed structural and update oracles agree after complete native recovery");
    }
    const auto old_five = inspect(5);
    const auto new_five = inspect(erased.table.row_id_high_water + 1);
    const auto canceled = inspect(erased.table.row_id_high_water + 4);
    const auto updated = inspect(4);
    require(new_five.first == before.first && old_five.last_insert &&
                std::holds_alternative<paged::RowTombstone>(old_five.last_insert->location) &&
                new_five.last_insert &&
                std::holds_alternative<paged::RowRecordLocation>(new_five.last_insert->location) &&
                new_five.table.row_id_high_water == erased.table.row_id_high_water + 4 &&
                !canceled.last_insert && updated.last_insert &&
                updated.last_insert->version == new_five.table.revision,
            "mixed path copies preserve unrelated records, the exact reinserted identity and canceled high "
            "water");
}

void sparse_structural_empty_roots(const std::filesystem::path& path) {
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE ROW"));
        auto append = take(db.begin_transaction());
        take(append.execute("INSERT INTO ledger VALUES (3,30),(1,10),(2,20)"));
        success(append.commit());
        auto erase = take(db.begin_transaction());
        require(take(erase.execute("DELETE FROM ledger WHERE id >= 1 AND id <= 3")).affected_rows == 3,
                "bounded complete erasure admits the empty primary root");
        success(erase.commit());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto table = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
        require(table.row_id_high_water == 3 && table.primary_index.is_null() &&
                    !table.row_directory.is_null(),
                "empty live tables preserve their directory tombstones and assigned identities");
    }
    {
        const auto db = take(Database::open(path));
        auto append = take(db.begin_transaction());
        take(append.execute("INSERT INTO ledger VALUES (3,300),(1,100)"));
        success(append.commit());
    }
    {
        const auto db = take(Database::open(path));
        const auto rows = take(db.query("SELECT id,n FROM ledger")).rows;
        require(rows.size() == 2 && rows.front().values == std::vector<Value>{Value{3}, Value{300}} &&
                    rows.back().values == std::vector<Value>{Value{1}, Value{100}},
                "reinsertion after complete erasure restores exact encounter order");
        auto replace = take(db.begin_transaction());
        take(replace.execute("DELETE FROM ledger WHERE id = 3"));
        take(replace.execute("INSERT INTO ledger VALUES (3,300)"));
        success(replace.commit());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto table = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
        const auto anchor = take(file->anchor());
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto old =
            take(paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, 4, read));
        const auto now =
            take(paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, 6, read));
        require(table.row_id_high_water == 6 && old &&
                    std::holds_alternative<paged::RowTombstone>(old->location) && now &&
                    std::holds_alternative<paged::RowRecordLocation>(now->location),
                "a same-key same-value reinsertion cannot retain the old identity");
    }
}

/// Check bounded primary replacement in encounter order, with gaps and a private predecessor edit.
void bounded_primary_range_update(const std::filesystem::path& path) {
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    constexpr auto query = "SELECT id, n, v FROM ledger";
    constexpr auto swap = "UPDATE ledger SET n = v, v = n WHERE id >= ? AND id < ?";
    const auto exact = [&](auto& owner, std::span<const Row> expected) {
        const auto result = take(owner.query(query));
        require(std::ranges::equal(result.rows, expected, {}, &Row::values, &Row::values),
                "range UPDATE preserves all typed rows in their original encounter order");
    };
    const std::array<Row, 5> original{
        Row{{Value{3}, Value{0}, Value{1}}},         Row{{Value{1}, Value{1}, Value{largest}}},
        Row{{Value{2}, Value{2}, Value{20}}},        Row{{Value{largest}, Value{5}, Value{50}}},
        Row{{Value{smallest}, Value{6}, Value{60}}},
    };
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        take(db.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL, "
                        "v BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("INSERT INTO ledger VALUES (3,0,1),(10,9,90),(1,1,?), (2,2,20), (?,5,50), (?,6,60)",
                        largest, largest, smallest));
        take(db.execute("DELETE FROM ledger WHERE id = 10"));
        exact(db, original);
    }
    const auto inspect_untouched = [&] {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto table = metadata.tables.front().table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        auto entry =
            take(paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, 5, read));
        require(table.row_id_high_water == 6 && table.consolidated_rows == 0 && entry.has_value(),
                "the bounded range fixture has sparse RowIds and an untouched endpoint");
        return std::pair{table.primary_index, *entry};
    };
    const auto untouched = inspect_untouched();
    auto swapped = original;
    for (std::size_t index = 0; index < 3; ++index) {
        std::swap(swapped[index].values[1], swapped[index].values[2]);
    }
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        auto pinned = take(db.begin_transaction());
        auto edit = take(db.begin_transaction());
        take(edit.execute("UPDATE ledger SET v = v + 1 WHERE id = 2"));
        const auto failure = edit.execute("UPDATE ledger SET n = 10 / n + v WHERE id >= ? AND id < ?",
                                          std::int64_t{1}, std::int64_t{4}, std::int64_t{99});
        require(!failure && failure.error().message == "invalid BIGINT division",
                "the earlier RowId's division wins over key order overflow and surplus parameters");
        auto private_original = original;
        private_original[2].values[2] = Value{21};
        exact(edit, private_original);
        require(take(edit.execute(swap, std::int64_t{1}, std::int64_t{4})).affected_rows == 3,
                "an admitted range updates each selected live key exactly once");
        auto private_swapped = swapped;
        private_swapped[2].values[1] = Value{21};
        exact(edit, private_swapped);
        exact(pinned, original);
        edit.rollback();
        exact(db, original);
        auto committed = take(db.begin_transaction());
        require(take(committed.execute(swap, std::int64_t{1}, std::int64_t{4})).affected_rows == 3,
                "private publication selects the same bounded range on the current gapped source");
        success(committed.commit());
        exact(db, swapped);
        exact(pinned, original);
    }
    require(inspect_untouched() == untouched,
            "the committed range preserves the untouched record and exact primary index");
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        auto edit = take(db.begin_transaction());
        require(take(edit.execute("UPDATE ledger SET n = n + 1 WHERE id >= ? AND id <= ?", largest, largest))
                            .affected_rows == 1 &&
                    take(edit.execute("UPDATE ledger SET n = n + 1 WHERE id >= ? AND id <= ?", smallest,
                                      smallest))
                            .affected_rows == 1,
                "both signed endpoint singletons retain their checked keys");
        require(
            take(edit.execute("UPDATE ledger SET n = 1 / 0 WHERE id > ? AND id <= ?", largest, largest))
                        .affected_rows == 0 &&
                take(edit.execute("UPDATE ledger SET n = 1 / 0 WHERE id >= ? AND id < ?", smallest, smallest))
                        .affected_rows == 0,
            "empty exclusive endpoints skip all fallible assignments");
        const auto extra = edit.execute("UPDATE ledger SET n = 1 / 0 WHERE id > ? AND id <= ?", largest,
                                        largest, std::int64_t{99});
        require(!extra && extra.error().message == "SQL parameter count mismatch",
                "empty admitted ranges still settle the original parameter count");
        require(take(edit.execute("UPDATE ledger SET v = v WHERE id >= 1 AND id < 65")).affected_rows == 3,
                "the maximum admitted span preserves sparse live matches");
        require(take(edit.execute("UPDATE ledger SET v = v + ? WHERE id >= ? AND id < ?", std::int64_t{1},
                                  std::int64_t{-100}, std::int64_t{100}))
                        .affected_rows == 3,
                "a span above the bounded key cap uses the ordinary range mutation");
        swapped[3].values[1] = Value{6};
        swapped[4].values[1] = Value{7};
        swapped[0].values[2] = Value{1};
        swapped[1].values[2] = Value{2};
        swapped[2].values[2] = Value{3};
        exact(edit, swapped);
        success(edit.commit());
        exact(db, swapped);
        auto null_bound = take(db.begin_transaction());
        require(take(null_bound.execute("UPDATE ledger SET n = 1 / 0 WHERE id >= NULL AND id < 4"))
                        .affected_rows == 0,
                "the ordinary NULL bound skips all fallible assignments");
        null_bound.rollback();
    }
    const auto db = take(Database::open(path));
    exact(db, swapped);
}

/// A consolidated segment with deleted RowIds needs the general uniqueness proof.
void gapped_segment_duplicate_insert(const std::filesystem::path& path) {
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE ledger (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE COLUMN"));
        for (std::int64_t id = 1; id <= 180; ++id) {
            take(seed.execute("INSERT INTO ledger VALUES (?, ?)", id, id * 10));
        }
        success(seed.commit());
        require(take(db.execute("DELETE FROM ledger WHERE id = 2")).affected_rows == 1,
                "the base has a stable RowId gap");
        success(db.consolidate());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto table = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto row =
            take(paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, 3, read));
        require(table.row_id_high_water == 180 && table.consolidated_rows == 179 &&
                    !table.segment_manifest.is_null() && row &&
                    std::get<paged::SegmentRowLocation>(row->location).ordinal == 1,
                "the consolidated survivor has a segment ordinal distinct from its original RowId");
    }
    const auto db = take(Database::open(path));
    auto edit = take(db.begin_transaction());
    const auto duplicate = edit.execute("INSERT INTO ledger VALUES (3, 99)");
    require(!duplicate && duplicate.error().code == ErrorCode::constraint &&
                duplicate.error().message == "duplicate PRIMARY KEY",
            "a valid gapped segment returns the ordinary duplicate-key constraint");
    require(take(edit.query("SELECT n FROM ledger WHERE id = 3")).rows.front().values ==
                std::vector<Value>{Value{30}},
            "the rejected insertion preserves the original exact typed row");
    auto pinned = take(db.begin_transaction());
    require(take(edit.execute("UPDATE ledger SET n = n + 1 WHERE id = 3")).affected_rows == 1,
            "the gapped physical segment delegates to the ordinary rank-aware update");
    success(edit.commit());
    require(take(db.query("SELECT n FROM ledger WHERE id = 3")).rows.front().values ==
                    std::vector<Value>{Value{31}} &&
                take(pinned.query("SELECT n FROM ledger WHERE id = 3")).rows.front().values ==
                    std::vector<Value>{Value{30}},
            "physical segment fallback retains the checked ordinal and immutable reader");
}

/// Exercise shared reader lanes, saturation, epoch changes and private transaction overlays.
void concurrent_paged_readers(const std::filesystem::path& path, bool consolidated) {
    constexpr std::size_t clients = 6;
    constexpr std::int64_t rows = 512;
    constexpr std::int64_t attempts = 24;
    constexpr std::int64_t writes = 8;
    const auto db = take(Database::open(path, {.max_workers = 2}));
    take(db.execute("CREATE TABLE read_source (id BIGINT PRIMARY KEY NOT NULL, "
                    "a BIGINT NOT NULL, b BIGINT NOT NULL)"));
    {
        auto seed = take(db.begin_transaction());
        std::string insert = "INSERT INTO read_source VALUES ";
        for (std::int64_t id = 1; id <= rows; ++id) {
            if (id != 1) {
                insert += ',';
            }
            const auto payload = id == 1 ? 0 : id;
            insert += '(' + std::to_string(id) + ',' + std::to_string(payload) + ',' +
                      std::to_string(-payload) + ')';
        }
        take(seed.execute(insert));
        success(seed.commit());
    }
    if (consolidated) {
        success(db.consolidate());
    }
    constexpr auto point = "SELECT id,a,b FROM read_source WHERE id=?";
    const std::array<Value, 2> extra{std::int64_t{1}, std::int64_t{0}};
    const auto expected_error = db.query(point, extra);
    require(!expected_error, "the ordinary parameter mismatch rejects before publishing a result");
    auto old = take(db.begin_transaction());
    auto overlay = take(db.begin_transaction());
    take(overlay.execute("UPDATE read_source SET a=999,b=-999 WHERE id=2"));

    std::atomic<std::int64_t> acknowledged{0};
    std::array<std::exception_ptr, clients> failures{};
    std::latch ready(static_cast<std::ptrdiff_t>(clients));
    std::latch start(1);
    const std::array<Value, 1> first_key{std::int64_t{1}};
    const std::array<Value, 1> second_key{std::int64_t{2}};
    const std::array<Value, 1> rank_bound{rows - 4};
    const auto read = [&](std::size_t client) {
        ready.count_down();
        start.wait();
        try {
            std::int64_t previous = 0;
            for (std::int64_t attempt = 0; attempt < attempts; ++attempt) {
                const auto id =
                    attempt % 2 == 0
                        ? 1
                        : 2 + (attempt * 17 + static_cast<std::int64_t>(client) * 31) % (rows - 1);
                const auto floor = acknowledged.load(std::memory_order_acquire);
                const std::array<Value, 1> key{id};
                const auto output = take(db.query(point, key));
                require(output.rows.size() == 1 && output.rows.front().values.size() == 3,
                        "concurrent point SELECT has its own complete shape");
                const auto& row = output.rows.front();
                const auto a = take(row.get<std::int64_t>(1)).get();
                require(a >= 0 && a <= rows && take(row.get<std::int64_t>(0)).get() == id &&
                            take(row.get<std::int64_t>(2)).get() == -a,
                        "concurrent binding preserves key and atomic tuple identity");
                if (id == 1) {
                    require(a >= floor && a >= previous && a <= writes,
                            "a newly admitted read sees an acknowledged or later whole generation");
                    previous = a;
                } else {
                    require(a == id, "an unrelated row remains unchanged during publication");
                }
                if (attempt % 4 == 0) {
                    auto pages = take(
                        db.query_pages("SELECT id,ROW_NUMBER() OVER (ORDER BY a DESC,id) FROM read_source "
                                       "WHERE id > ? ORDER BY id",
                                       rank_bound));
                    auto expected = rows - 3;
                    while (const auto batch = take(pages.next())) {
                        for (const auto& member : *batch) {
                            require(member.values ==
                                        std::vector<Value>{Value{expected}, Value{rows - expected + 1}},
                                    "concurrent ranked pages preserve full selection and peer order");
                            ++expected;
                        }
                    }
                    require(expected == rows + 1, "concurrent ranked page result is complete");
                    const auto rejected = db.query_pages(point, extra);
                    require(!rejected && rejected.error().code == expected_error.error().code &&
                                rejected.error().message == expected_error.error().message,
                            "concurrent rejected results retain the ordinary diagnostic");
                }
            }
        } catch (...) {
            failures[client] = std::current_exception();
        }
    };
    std::array<std::jthread, clients> readers;
    try {
        for (std::size_t client = 0; client < clients; ++client) {
            readers[client] = std::jthread(read, client);
        }
    } catch (...) {
        start.count_down();
        throw;
    }
    ready.wait();
    start.count_down();
    for (std::int64_t sequence = 1; sequence <= writes; ++sequence) {
        const std::array<Value, 2> values{sequence, -sequence};
        take(db.execute("UPDATE read_source SET a=?,b=? WHERE id=1", values));
        acknowledged.store(sequence, std::memory_order_release);
        const auto pinned = take(old.query(point, first_key));
        require(pinned.rows.front().values == std::vector<Value>{Value{std::int64_t{1}},
                                                                 Value{std::int64_t{0}},
                                                                 Value{std::int64_t{0}}},
                "the older root remains readable across exclusive publications");
        const auto private_row = take(overlay.query(point, second_key));
        require(private_row.rows.front().values == std::vector<Value>{Value{std::int64_t{2}},
                                                                      Value{std::int64_t{999}},
                                                                      Value{std::int64_t{-999}}},
                "transaction-private input remains local while other readers and the writer proceed");
    }
    for (auto& reader : readers) {
        reader.join();
    }
    for (const auto& failure : failures) {
        if (failure) {
            std::rethrow_exception(failure);
        }
    }
    overlay.rollback();
    old.rollback();
    require(take(db.query(point, first_key)).rows.front().values ==
                std::vector<Value>{Value{std::int64_t{1}}, Value{writes}, Value{-writes}},
            "all completed reads leave the final writer generation visible");
    require(take(db.query(point, second_key)).rows.front().values ==
                std::vector<Value>{Value{std::int64_t{2}}, Value{std::int64_t{2}}, Value{std::int64_t{-2}}},
            "the discarded private overlay has no publication authority");
}

/// A checked row-backed logical placement keeps the exact predecessor physical graph.
void retained_row_placement(const std::filesystem::path& directory) {
    const auto path = directory / "retained-row-placement.gsdb";
    const auto damaged_path = directory / "damaged-retained-row-placement.gsdb";
    std::string payload(80'000, 'x');
    payload[40'000] = '\0';
    const auto key = std::string{"a\0key", 5};
    constexpr auto values = "SELECT token, payload, n FROM textual ORDER BY token";
    const std::vector<std::vector<Value>> expected{{key, payload, Value{1}},
                                                   {std::string{"z"}, payload, Value{3}}};
    const auto check_values = [&](auto& owner) {
        const auto result = take(owner.query(values));
        require(std::ranges::equal(result.rows, expected, {}, &Row::values),
                "retained row placement preserves binary TEXT, overflow and encounter order");
    };
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE textual (token TEXT PRIMARY KEY NOT NULL, payload TEXT NOT NULL, "
                          "n BIGINT NOT NULL) STORAGE COLUMN"));
        take(seed.execute("INSERT INTO textual VALUES (?, ?, 1), ('gone', ?, 2), ('z', ?, 3)", key, payload,
                          std::string{"short"}, payload));
        take(seed.execute("CREATE TABLE numeric (id BIGINT PRIMARY KEY NOT NULL, n BIGINT NOT NULL) "
                          "STORAGE COLUMN"));
        take(seed.execute("INSERT INTO numeric VALUES (1, 10), (2, 20)"));
        success(seed.commit());
        require(take(db.execute("DELETE FROM textual WHERE token = 'gone'")).affected_rows == 1,
                "retained placement source has a RowId gap");
        check_values(db);
    }
    const auto inspect = [&] {
        const auto file = take(paged::File::open(path));
        const auto anchor = take(file->anchor());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto table = metadata.tables.at(1).table;
        require(metadata.tables.at(0).name == "numeric" && metadata.tables.at(1).name == "textual",
                "the inspected mixed catalog retains its ordered names");
        const auto read = [&file](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_page(ref, kind, bytes);
        };
        const auto entry = [&](std::uint64_t id) {
            return take(
                paged::lookup_row_directory(table.row_directory, anchor.identity, table.table_id, id, read));
        };
        return std::tuple{anchor, table, metadata.tables.at(0).table, entry(1), entry(2), entry(3)};
    };
    const auto [before, textual, numeric, first, erased, last] = inspect();
    require(textual.consolidated_rows == 0 && textual.segment_manifest.is_null() &&
                textual.row_id_high_water == 3 && first && last &&
                (!erased || std::holds_alternative<paged::RowTombstone>(erased->location)) &&
                numeric.consolidated_rows == 0,
            "both selected tables begin unconsolidated with the checked physical text records");
    auto damaged = read_bytes(path);
    const auto row = std::get<paged::RowRecordLocation>(last->location).page;
    auto& byte =
        damaged.at(static_cast<std::size_t>(take(paged::page_offset(row.id))) + paged::kPageHeaderBytes);
    byte = static_cast<char>(byte ^ 1);
    write_bytes(damaged_path, damaged);
    auto damaged_wal = damaged_path;
    damaged_wal += ".wal";
    write_bytes(damaged_wal, {});
    {
        const auto db = take(Database::open(damaged_path));
        reject(db.consolidate(), ErrorCode::corruption,
               "a cold placement cannot skip checking a damaged retained row");
    }
    require(read_bytes(damaged_path) == damaged && read_bytes(damaged_wal).empty(),
            "rejection leaves the old anchor and its empty WAL unchanged");
    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        success(db.consolidate());
        check_values(pinned);
        check_values(db);
        require(take(db.query("SELECT n FROM numeric WHERE id = 2")).rows.front().values ==
                    std::vector<Value>{Value{20}},
                "ordinary BIGINT physical placement settles in the same commit");
    }
    const auto [after, placed, segmented, new_first, new_erased, new_last] = inspect();
    auto expected_descriptor = textual;
    expected_descriptor.advance_layout_revision(after.generation);
    expected_descriptor.consolidated_rows = 2;
    require(after.generation == before.generation + 1 && placed == expected_descriptor &&
                first == new_first && erased == new_erased && last == new_last &&
                !segmented.segment_manifest.is_null() && segmented.consolidated_rows == 2,
            "metadata-only placement retains the exact row versions, locators, schema and primary root");
    {
        const auto db = take(Database::open(path));
        check_values(db);
        const auto settled = std::filesystem::file_size(path);
        success(db.consolidate());
        require(std::filesystem::file_size(path) == settled, "already settled placement is a no-op");

        take(db.execute("INSERT INTO textual VALUES ('zz', ?, 4)", payload));
        const auto warm = std::filesystem::file_size(path);
        success(db.consolidate());
        require(std::filesystem::file_size(path) - warm <= 5 * paged::kPageBytes &&
                    take(db.query("SELECT payload FROM textual WHERE token = 'zz'")).rows.front().values ==
                        std::vector<Value>{payload},
                "warm placement writes only metadata while retaining the newly acknowledged overflow");
    }
}

/// Pure placement cannot invalidate an observed data revision; exact-hit writes can rebind their row owner.
void logical_layout_dependencies(const std::filesystem::path& path, bool staged) {
    const auto value = [](auto& owner, std::string_view sql) {
        return take(owner.query(sql)).rows.at(0).values.at(0);
    };
    const DatabaseOptions options{.max_workers = 2, .enable_paged_consolidation = staged};
    {
        const auto db = take(Database::open(path, options));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE HYBRID"));
        take(db.execute("CREATE TABLE audit (entry BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("INSERT INTO edits VALUES (1, 10), (2, 20)"));
        auto pinned = take(db.begin_transaction());
        auto observer = take(db.begin_transaction());
        auto exact = take(db.begin_transaction());
        auto ordinary = take(db.begin_transaction());
        require(value(observer, "SELECT SUM(amount) FROM edits") == Value{30},
                "read dependency records the exact pre-placement logical state");
        take(observer.execute("INSERT INTO audit VALUES (30)"));
        take(exact.execute("UPDATE edits SET amount = amount + 1 WHERE id = 1"));
        take(ordinary.execute("UPDATE edits SET amount = amount + 10"));
        success(db.consolidate());
        reject(ordinary.commit(), ErrorCode::conflict, "general stale writes retain physical validation");
        success(observer.commit());
        require(value(db, "SELECT entry FROM audit") == Value{30}, "layout-only read dependency revalidates");
        success(exact.commit());
        require(value(db, "SELECT SUM(amount) FROM edits") == Value{31} &&
                    value(pinned, "SELECT SUM(amount) FROM edits") == Value{30},
                "exact-hit update rebases across pure placement while older generation remains readable");
    }
    {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto table =
            std::ranges::find(metadata.tables, "edits", &detail::PagedCatalogTableReference::name);
        require(table != metadata.tables.end() && table->table.logical_revision == 0 &&
                    table->table.data_revision() == table->table.revision &&
                    table->table.consolidated_rows == 2,
                "logical replacement republishes both revisions while preserving the latest placement");
    }
    const auto reopened = take(Database::open(path, options));
    require(value(reopened, "SELECT SUM(amount) FROM edits") == Value{31} &&
                value(reopened, "SELECT entry FROM audit") == Value{30},
            "reopen retains logical data and the observed-only merged writer");
}

/// Validate only the reached immutable row versions across concurrent private preparations.
void row_version_rebase(const std::filesystem::path& path, bool consolidated) {
    constexpr auto increment = "UPDATE edits SET amount = amount + 1 WHERE id = ?";
    const auto amount = [](auto& owner, std::int64_t key) {
        const std::array<Value, 1> parameters{key};
        return take(owner.query("SELECT amount FROM edits WHERE id = ?", parameters)).rows.at(0).values.at(0);
    };
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO edits VALUES (9, 90), (1, 10), (4, 40)"));
        if (consolidated) {
            success(db.consolidate());
        }
        auto pinned = take(db.begin_transaction());
        auto left = take(db.begin_transaction());
        auto right = take(db.begin_transaction());
        take(left.execute(increment, 1));
        take(right.execute(increment, 4));
        take(right.execute(increment, 4));
        take(right.execute(increment, 9));
        success(left.commit());
        success(right.commit());
        require(amount(db, 1) == Value{11} && amount(db, 4) == Value{42} && amount(db, 9) == Value{91} &&
                    amount(pinned, 4) == Value{40} && amount(pinned, 9) == Value{90},
                "disjoint exact-hit updates preserve both successors and the old snapshot");
        pinned.rollback();

        auto competing = take(db.begin_transaction());
        take(competing.execute(increment, 1));
        take(db.execute(increment, 1));
        take(db.execute("UPDATE edits SET amount = amount - 1 WHERE id = 1"));
        reject(competing.commit(), ErrorCode::conflict, "change and revert changes the original row version");

        auto coarse_read = take(db.begin_transaction());
        require(amount(coarse_read, 1) == Value{11}, "query observes the pinned table");
        take(coarse_read.execute(increment, 4));
        take(db.execute(increment, 9));
        reject(coarse_read.commit(), ErrorCode::conflict, "ordinary query retains table validation");

        auto missed = take(db.begin_transaction());
        require(take(missed.execute(increment, 99)).affected_rows == 0, "observe the exact missing key");
        take(missed.execute(increment, 4));
        take(db.execute(increment, 9));
        success(missed.commit());
        require(amount(db, 4) == Value{43}, "the original absence and independent row remain valid");

        auto failed = take(db.begin_transaction());
        reject(failed.execute("UPDATE edits SET amount = 1 / 0 WHERE id = 1"), ErrorCode::invalid_argument,
               "failed expression observes the table");
        take(failed.execute(increment, 4));
        take(db.execute(increment, 9));
        reject(failed.commit(), ErrorCode::conflict, "failed statement retains table validation");

        auto changed_membership = take(db.begin_transaction());
        take(changed_membership.execute(increment, 4));
        take(db.execute("INSERT INTO edits VALUES (99, 99)"));
        success(changed_membership.commit());
    }
    const auto reopened = take(Database::open(path));
    require(amount(reopened, 1) == Value{11} && amount(reopened, 4) == Value{44} &&
                amount(reopened, 9) == Value{94} && amount(reopened, 99) == Value{99},
            "reopen retains both admitted updates and all independently committed values");
}

/// A bounded primary predicate retains original hits and every enumerated hole.
void bounded_predicate_rebase(const std::filesystem::path& path) {
    constexpr auto range = "UPDATE edits SET amount = amount + 1 WHERE id >= 1 AND id <= 5";
    constexpr auto point = "UPDATE edits SET amount = amount + 1 WHERE id = ?";
    const auto observe = [](auto& owner) {
        return take(owner.query("SELECT id, amount FROM edits ORDER BY id")).rows;
    };
    const auto expected = std::vector<Row>{
        {{Value{1}, Value{11}}}, {{Value{2}, Value{20}}}, {{Value{3}, Value{31}}}, {{Value{5}, Value{51}}},
        {{Value{7}, Value{70}}}, {{Value{8}, Value{80}}}, {{Value{9}, Value{94}}}};
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("INSERT INTO edits VALUES (9, 90), (1, 10), (5, 50), (3, 30)"));
        auto older = take(db.begin_transaction());
        auto pinned = take(db.begin_transaction());
        const auto old_rows = observe(pinned);
        require(take(older.execute(range)).affected_rows == 3, "stage every original range hit");
        take(db.execute("INSERT INTO edits VALUES (7, 70)"));
        take(db.execute(point, 9));
        success(older.commit());
        require(std::ranges::equal(observe(pinned), old_rows, {}, &Row::values, &Row::values),
                "range publication retains the earlier snapshot");
        pinned.rollback();

        auto phantom = take(db.begin_transaction());
        require(take(phantom.execute(range)).affected_rows == 3, "the range originally has two holes");
        take(db.execute("INSERT INTO edits VALUES (2, 20)"));
        reject(phantom.commit(), ErrorCode::conflict, "a newly filled range hole conflicts the whole update");

        auto absent_point = take(db.begin_transaction());
        require(take(absent_point.execute(point, 8)).affected_rows == 0, "key eight is originally absent");
        take(absent_point.execute(point, 9));
        take(db.execute("INSERT INTO edits VALUES (8, 80)"));
        reject(absent_point.commit(), ErrorCode::conflict, "a newly filled exact miss also conflicts");

        auto aba = take(db.begin_transaction());
        require(take(aba.execute(point, 6)).affected_rows == 0, "key six is originally absent");
        take(aba.execute(point, 9));
        take(db.execute("INSERT INTO edits VALUES (6, 60)"));
        take(db.execute("DELETE FROM edits WHERE id = 6"));
        success(aba.commit());

        auto repeated = take(db.begin_transaction());
        take(repeated.execute(point, 9));
        for (int repeat = 0; repeat < 3; ++repeat) {
            require(take(repeated.execute(point, 6)).affected_rows == 0, "repeated absence is one key");
        }
        take(db.execute(point, 1));
        take(db.execute("UPDATE edits SET amount = amount - 1 WHERE id = 1"));
        success(repeated.commit());

        auto capped = take(db.begin_transaction());
        require(take(capped.execute("UPDATE edits SET amount = amount + 1 WHERE id >= -54 AND id <= 9"))
                        .affected_rows == expected.size(),
                "the bounded range consumes all 64 predicate keys");
        take(capped.execute(point, 100));
        take(db.execute("INSERT INTO edits VALUES (101, 101)"));
        reject(capped.commit(), ErrorCode::conflict,
               "more than 64 combined dependencies retain table validation");
        take(db.execute("DELETE FROM edits WHERE id = 101"));
        take(db.execute(point, 9));
        require(std::ranges::equal(observe(db), expected, {}, &Row::values, &Row::values),
                "all admitted and rejected transaction outcomes are exact");
    }
    const auto reopened = take(Database::open(path));
    require(std::ranges::equal(observe(reopened), expected, {}, &Row::values, &Row::values),
            "recovery retains complete bounded-predicate outcomes");
}

/// Verify that original hits survive private erasures and stale disjoint publications.
void bounded_erasure_rebase(const std::filesystem::path& path) {
    constexpr auto erase = "DELETE FROM edits WHERE id = ?";
    constexpr auto update = "UPDATE edits SET amount = amount + 1 WHERE id = ?";
    const auto observe = [](auto& owner, std::string_view table) {
        return take(owner.query("SELECT id, amount FROM " + std::string(table) + " ORDER BY id")).rows;
    };
    const std::vector<std::vector<Value>> expected{{Value{7}, Value{71}},
                                                   {Value{11}, Value{111}},
                                                   {Value{13}, Value{132}},
                                                   {Value{15}, Value{150}},
                                                   {Value{16}, Value{160}}};
    {
        const auto db = take(Database::open(path, {.max_workers = 1}));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("CREATE TABLE other (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute(
            "INSERT INTO edits VALUES (9,90), (1,10), (5,50), (3,30), (7,70), (11,110), (13,130)"));
        take(db.execute("INSERT INTO other VALUES (1,10),(2,20),(3,30),(4,40)"));
        auto pinned = take(db.begin_transaction());
        const auto original_rows = observe(pinned, "edits");
        auto erasing = take(db.begin_transaction());
        require(take(erasing.execute("DELETE FROM edits WHERE id >= 1 AND id <= 5")).affected_rows == 3,
                "the bounded erasure records three original hits and two holes");
        require(take(erasing.execute(erase, 1)).affected_rows == 0 &&
                    take(erasing.execute(update, 3)).affected_rows == 0,
                "subsequent private misses remain covered by their erased original identities");
        require(take(erasing.execute(update, 7)).affected_rows == 1,
                "a successful UPDATE after erasure retains its translated base work bound");
        take(db.execute(erase, 9));
        take(db.execute("INSERT INTO edits VALUES (15,150)"));
        take(db.execute(update, 11));
        success(erasing.commit());
        require(std::ranges::equal(observe(pinned, "edits"), original_rows, {}, &Row::values, &Row::values),
                "the old root retains every erased original row");
        pinned.rollback();

        auto phantom = take(db.begin_transaction());
        require(take(phantom.execute("DELETE FROM edits WHERE id >= 13 AND id <= 16")).affected_rows == 2,
                "the DELETE predicate records the original two holes");
        take(db.execute("INSERT INTO edits VALUES (16,160)"));
        reject(phantom.commit(), ErrorCode::conflict,
               "a newly filled DELETE hole conflicts the whole statement");

        auto replaced = take(db.begin_transaction());
        take(replaced.execute(erase, 11));
        take(db.execute(erase, 11));
        take(db.execute("INSERT INTO edits VALUES (11,111)"));
        reject(replaced.commit(), ErrorCode::conflict,
               "the same key with a different stable RowId conflicts");

        auto change_revert = take(db.begin_transaction());
        take(change_revert.execute(erase, 7));
        take(db.execute(update, 7));
        take(db.execute("UPDATE edits SET amount = amount - 1 WHERE id = 7"));
        reject(change_revert.commit(), ErrorCode::conflict,
               "erasure also validates the original row version");

        auto across_tables = take(db.begin_transaction());
        take(across_tables.execute(update, 13));
        take(across_tables.execute("DELETE FROM other WHERE id = 2"));
        take(db.execute(update, 7));
        take(db.execute("UPDATE edits SET amount = amount - 1 WHERE id = 7"));
        take(db.execute("DELETE FROM other WHERE id = 1"));
        success(across_tables.commit());

        auto last = take(db.begin_transaction());
        take(last.execute("DELETE FROM other WHERE id = 3"));
        take(db.execute("DELETE FROM other WHERE id = 4"));
        take(db.execute("UPDATE edits SET amount = amount + 1 WHERE id = 13"));
        success(last.commit());
        require(observe(db, "other").empty(), "the last admitted erasure publishes an empty directory");

        auto capped = take(db.begin_transaction());
        require(take(capped.execute("DELETE FROM edits WHERE id >= -60 AND id <= 3")).affected_rows == 0,
                "the bounded range records 64 original absences");
        take(capped.execute(erase, 7));
        take(db.execute("INSERT INTO edits VALUES (101,101)"));
        reject(capped.commit(), ErrorCode::conflict,
               "65 observed predicate keys retain the table dependency");
        take(db.execute(erase, 101));

        auto cap = take(db.begin_transaction());
        require(take(cap.execute("DELETE FROM edits WHERE id >= -47 AND id <= 16")).affected_rows == 5,
                "the 64-key bound may select the complete live source");
        require(take(cap.execute(erase, 100)).affected_rows == 0,
                "an unprobed empty input preserves coarse validation");
        take(db.execute("INSERT INTO edits VALUES (101,101)"));
        reject(cap.commit(), ErrorCode::conflict,
               "an unadmitted structural history cannot erase a stale source");
        take(db.execute(erase, 101));
        require(std::ranges::equal(observe(db, "edits"), expected, {}, &Row::values),
                "all disjoint and rejected structural publications have exact outcomes");
    }
    const auto reopened = take(Database::open(path));
    require(std::ranges::equal(observe(reopened, "edits"), expected, {}, &Row::values) &&
                observe(reopened, "other").empty(),
            "reopened rows and empty root preserve the exact committed erasures");
}

/// A metadata-only consolidated prefix remains incompatible with a stale structural erasure.
void bounded_erasure_layout_rebase(const std::filesystem::path& path) {
    constexpr std::int64_t rows = 4;
    {
        const auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE singleton (id BIGINT PRIMARY KEY NOT NULL) STORAGE HYBRID"));
        take(seed.execute("INSERT INTO singleton VALUES (1),(2),(3),(4)"));
        success(seed.commit());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto pinned = take(file->pin_root_epoch());
        const auto metadata = take(detail::read_paged_catalog_metadata(*file, *pinned));
        require(metadata.tables.size() == 1 && metadata.tables.front().name == "singleton",
                "the inspected unary table retains its checked name");
        const auto before = metadata.tables.front().table;
        require(before.consolidated_rows == 0 && before.segment_manifest.is_null() &&
                    std::cmp_equal(before.row_id_high_water, rows),
                "the original unary extent is wholly unconsolidated");
        const auto erasing = take(detail::PagedWorkingCatalog::open(*file, pinned));
        detail::PagedTableBindingCache bindings;
        bool bounded = false;
        require(take(erasing->stage(take(sql::parse("DELETE FROM singleton WHERE id >= 2 AND id <= 3")), {},
                                    bindings, &bounded))
                            .affected_rows == 2 &&
                    bounded,
                "bounded erasure retains the two original live identities");

        // The current column planner admits a compact unary segment. Construct the
        // accepted metadata-only descriptor form independently, preserving the row graph.
        const auto prior = pinned->anchor();
        const auto generation = prior.generation + 1;
        std::vector<paged::PageImage> pages;
        const auto next = [&] { return paged::PageRef{prior.high_water + pages.size() + 1, generation}; };
        const auto append = [&](Result<paged::PageImage> image) {
            const auto ref = next();
            pages.push_back(take(std::move(image)));
            return ref;
        };
        auto placed = before;
        placed.advance_layout_revision(generation);
        placed.consolidated_rows = rows;
        const auto descriptor = append(paged::encode_table_descriptor(next(), prior.identity, placed));
        const std::array names{paged::CatalogNameEntry{"singleton", placed.table_id, descriptor}};
        const auto name_page = append(paged::encode_catalog_name_leaf(next(), prior.identity, names));
        const auto catalog = append(detail::encode_catalog_identity_root(
            next(), prior.identity, {metadata.table_id_high_water, name_page}));
        const auto root = next();
        const paged::Anchor target{generation, root.id, prior.identity, root, prior.mode};
        auto roots = pinned->roots();
        roots.generation = generation;
        roots.high_water = root.id;
        roots.catalog = catalog;
        roots.previous_root = prior.root;
        if (target.mode == paged::AnchorMode::alternating) {
            roots.previous_high_water = prior.high_water;
            roots.previous_mode = prior.mode;
        }
        require(append(paged::encode_root_set(target, roots)) == root,
                "the metadata-only placement publishes one checked root");
        success(file->commit(target, pages));
        const auto latest = take(file->pin_root_epoch());
        const auto current = take(detail::read_paged_catalog_metadata(*file, *latest));
        require(current.tables.front().table == placed &&
                    take(detail::measure_paged_catalog(*file, *latest)).tables.front().rows == rows,
                "the latest metadata-only placement is a checked complete row extent");
        const std::set<std::string, std::less<>> observed{"singleton"};
        reject(erasing->plan_commit(*latest, observed, nullptr, nullptr, true), ErrorCode::conflict,
               "a stale structural write cannot shorten a metadata-only consolidated prefix");
        for (const auto& owner : {pinned, latest}) {
            auto cursor = take(detail::PagedTableCursor::open(owner, "singleton", *file));
            for (std::int64_t id = 1; id <= rows; ++id) {
                const auto row = take(cursor.next());
                require(row && row->values == std::vector<Value>{Value{id}},
                        "both owners retain every original live row after rejection");
            }
            require(!take(cursor.next()), "the exact unary extent is complete");
        }
        require(take(file->pin_root_epoch()).get() == latest.get(),
                "the rejected private plan retains the published owner");
    }
    const auto reopened = take(Database::open(path));
    const auto result = take(reopened.query("SELECT id FROM singleton"));
    const std::vector<std::vector<Value>> expected{{Value{1}}, {Value{2}}, {Value{3}}, {Value{4}}};
    require(std::ranges::equal(result.rows, expected, {}, &Row::values),
            "reopened metadata-only placement retains every original row");
}

/// Check the public checkpoint boundary and a close with retained durable redo.
void retained_redo_public_checkpoint(const std::filesystem::path& path) {
    const auto wal = std::filesystem::path(path.string() + ".wal");
    const auto amount = "SELECT amount FROM edits WHERE id = 1";
    {
        const auto db = take(Database::open(path, {.retain_small_redo = true}));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO edits VALUES (1, 10)"));
        success(db.checkpoint());
        require(std::filesystem::file_size(wal) == 0, "explicit checkpoint retires acknowledged redo");
        auto pinned = take(db.begin_transaction());
        for (int step = 0; step < 3; ++step) {
            take(db.execute("UPDATE edits SET amount = amount + 1 WHERE id = 1"));
        }
        require(std::filesystem::file_size(wal) != 0 &&
                    take(db.query(amount)).rows.at(0).values.at(0) == Value{13},
                "small commits acknowledge their installed successor with retained redo");
        success(db.checkpoint());
        require(std::filesystem::file_size(wal) == 0 &&
                    take(pinned.query(amount)).rows.at(0).values.at(0) == Value{10},
                "checkpoint preserves pinned snapshot reads");
        take(db.execute("UPDATE edits SET amount = amount + 1 WHERE id = 1"));
        require(std::filesystem::file_size(wal) != 0, "closing owner can leave a retained prefix");
    }
    const auto reopened = take(Database::open(path));
    require(take(reopened.query(amount)).rows.at(0).values.at(0) == Value{14} &&
                std::filesystem::file_size(wal) == 0,
            "reopen verifies and retires the durable prefix even in ordinary mode");
    success(reopened.checkpoint());
    const auto memory = take(Database::open(":memory:"));
    success(memory.checkpoint());
}

/// An older transaction defers only optional physical work after a durable public checkpoint.
void scheduled_checkpoint(const std::filesystem::path& path) {
    const DatabaseOptions options{.enable_deferred_checkpoint = true, .checkpoint_release_interval = 1};
    const auto memory = take(Database::open(":memory:", options));
    success(memory.checkpoint());
    const auto wal = std::filesystem::path(path.string() + ".wal");
    {
        const auto db = take(Database::open(path, options));
        success(db.checkpoint());
        take(db.execute("CREATE TABLE paced (id BIGINT PRIMARY KEY)"));
        take(db.execute("INSERT INTO paced VALUES (1)"));
        {
            auto pinned = take(db.begin_transaction());
            take(db.execute("INSERT INTO paced VALUES (2)"));
            success(db.checkpoint());
            require(std::filesystem::file_size(wal) == 0 &&
                        take(pinned.query("SELECT id FROM paced")).rows.size() == 1,
                    "deferred maintenance allows redo retirement without moving the pinned generation");
        }
        const auto attempt = db.checkpoint();
        if (!attempt) {
            require(attempt.error().code == ErrorCode::unsupported, "native sparse support is checked");
        } else {
            success(db.checkpoint());
        }
    }
    const auto reopened = take(Database::open(path));
    require(take(reopened.query("SELECT id FROM paced ORDER BY id")).rows.at(1).values.at(0) == Value{2},
            "both committed rows survive scheduled physical release and reopen");
}

/// Explicit sparsification preserves SQL data and the logical file under deferred checkpoints.
void public_unreachable_release(const std::filesystem::path& path) {
    const auto memory = take(Database::open(":memory:"));
    reject(memory.release_unreachable_space(), ErrorCode::unsupported,
           "a memory owner has no physical ranges");
    const auto wal = std::filesystem::path(path.string() + ".wal");
    const auto query = "SELECT id,amount FROM retained ORDER BY id";
    {
        const auto db = take(Database::open(path, {.enable_deferred_checkpoint = true}));
        require(take(db.release_unreachable_space()) == 0, "empty file has no eligible sparse coordinates");
        take(db.execute("CREATE TABLE retained (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO retained VALUES (1, 10), (2, 20)"));
        {
            auto pinned = take(db.begin_transaction());
            take(db.execute("UPDATE retained SET amount = amount + 1 WHERE id = 1"));
            reject(db.release_unreachable_space(), ErrorCode::busy,
                   "older reader blocks sparse deallocation");
            require(take(pinned.query(query)).rows.at(0).values.at(1) == Value{10},
                    "blocked release preserves the exact old generation");
        }
        take(db.execute("UPDATE retained SET amount = amount + 1 WHERE id = 1"));
        const auto extent = std::filesystem::file_size(path);
        const auto released = db.release_unreachable_space();
        require((released && *released != 0) ||
                    (!released && released.error().code == ErrorCode::unsupported),
                "checked maintenance accepts the eligible physical extent or reports native unavailability");
        require(std::filesystem::file_size(path) == extent && std::filesystem::file_size(wal) == 0 &&
                    take(db.query(query)).rows.at(0).values.at(1) == Value{12},
                "public physical maintenance settles deferred publication and preserves logical values");
    }
    const auto db = take(Database::open(path));
    const auto result = take(db.query(query));
    require(result.rows.size() == 2 && result.rows.at(0).values == std::vector<Value>{Value{1}, Value{12}} &&
                result.rows.at(1).values == std::vector<Value>{Value{2}, Value{20}},
            "reopen checks every durable row after explicit sparse deallocation");
}

/// A durable SQL commit can expose its new snapshot before its physical anchor checkpoint.
void deferred_home_public_checkpoint(const std::filesystem::path& path, bool explicit_profile) {
    const auto wal = std::filesystem::path(path.string() + ".wal");
    constexpr auto query = "SELECT amount FROM edits WHERE id = 1";
    {
        const auto db = take(Database::open(path, {.enable_deferred_checkpoint = explicit_profile}));
        take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO edits VALUES (1, 10)"));
        success(db.checkpoint());
        const auto base_anchors = read_bytes(path).substr(0, paged::kDataOffset);
        auto pinned = take(db.begin_transaction());
        for (int step = 0; step < 3; ++step) {
            take(db.execute("UPDATE edits SET amount = amount + 1 WHERE id = 1"));
        }
        require(read_bytes(wal).at(111) == 4 &&
                    read_bytes(path).substr(0, paged::kDataOffset) == base_anchors &&
                    take(db.query(query)).rows.at(0).values.at(0) == Value{13},
                "SQL acknowledges the checked redo before changing the main anchors");
        success(db.checkpoint());
        require(std::filesystem::file_size(wal) == 0 &&
                    take(pinned.query(query)).rows.at(0).values.at(0) == Value{10},
                "deferred checkpoint preserves the earlier transaction snapshot");
        take(db.execute("UPDATE edits SET amount = amount + 1 WHERE id = 1"));
        require(read_bytes(wal).at(111) == 4, "close can leave a complete deferred prefix");
    }
    const auto reopened = take(Database::open(path, {.enable_small_deferred_commit = false}));
    require(take(reopened.query(query)).rows.at(0).values.at(0) == Value{14} &&
                std::filesystem::file_size(wal) == 0,
            "ordinary reopen replays the deferred prefix and settles its checkpoint");
    take(reopened.execute("UPDATE edits SET amount = amount + 1 WHERE id = 1"));
    require(std::filesystem::file_size(wal) == 0 &&
                take(reopened.query(query)).rows.at(0).values.at(0) == Value{15},
            "explicitly disabling automatic admission restores the installed publication boundary");
}

/// A checked sparse mixed-write sequence retains one fresh deferred prefix across all three operations.
void automatic_mixed_deferred_prefix(const std::filesystem::path& path) {
    constexpr std::int64_t rows = 100;
    const auto wal = std::filesystem::path(path.string() + ".wal");
    const auto verify = [&](const Database& db) {
        const auto result = take(db.query("SELECT id,v1,v2 FROM sample ORDER BY id"));
        require(result.rows.size() == static_cast<std::size_t>(rows),
                "mixed deferred prefix preserves the complete live row extent");
        std::size_t ordinal = 0;
        for (std::int64_t key = 1; key <= rows; ++key) {
            if (key == 2) {
                continue;
            }
            const auto update = static_cast<std::int64_t>(key == 1);
            const std::array<Value, 3> wanted{key, key * 2 + update, -key - update};
            require(std::ranges::equal(result.rows.at(ordinal++).values, wanted),
                    "mixed deferred prefix preserves every surviving and updated cell");
        }
        const std::array<Value, 3> inserted{103, 206, -103};
        require(std::ranges::equal(result.rows.at(ordinal).values, inserted),
                "mixed deferred prefix preserves all inserted cells");
    };
    {
        const auto db = take(Database::open(path, {.enable_small_deferred_commit = true}));
        auto seed = take(db.begin_transaction());
        take(seed.execute(
            "CREATE TABLE sample (id BIGINT PRIMARY KEY NOT NULL,v1 BIGINT NOT NULL,v2 BIGINT NOT NULL)"));
        for (std::int64_t key = 1; key <= rows; ++key) {
            take(seed.execute("INSERT INTO sample VALUES (?,?,?)", key, key * 2, -key));
        }
        success(seed.commit());
        success(db.checkpoint());
        const auto base_anchors = read_bytes(path).substr(0, paged::kDataOffset);
        std::string prefix;
        std::optional<paged::Anchor> previous;
        for (const std::string_view sql :
             {"UPDATE sample SET v1=v1+1,v2=v2-1 WHERE id=1", "DELETE FROM sample WHERE id=2",
              "INSERT INTO sample VALUES (103,206,-103)"}) {
            auto edit = take(db.begin_transaction());
            require(take(edit.execute(sql)).affected_rows == 1, "mixed deferred mutation changes one row");
            success(edit.commit());
            auto archive = read_bytes(wal);
            require(archive.starts_with(prefix) && archive.size() - prefix.size() >= paged::kWalHeaderBytes &&
                        archive.size() <= paged::kRetainedWalBytes,
                    "eligible mixed mutation appends to the exact preceding synchronized prefix");
            const auto header_bytes = std::as_bytes(std::span<const char>{archive.data(), archive.size()});
            const auto header =
                take(paged::decode_wal_header(header_bytes.subspan(prefix.size(), paged::kWalHeaderBytes)));
            const auto stored = take(paged::wal_stored_extent(header));
            require(header.deferred_home() && (!previous || header.base == *previous) &&
                        header.frame_count == header.target.high_water - header.base.high_water &&
                        header.target.root.id == header.target.high_water &&
                        stored <= paged::kRetainedWalBytes &&
                        paged::retained_wal_extent(stored) == archive.size() - prefix.size() &&
                        read_bytes(path).substr(0, paged::kDataOffset) == base_anchors,
                    "three unary sparse writes retain consecutive fresh records without home checkpoint");
            previous = header.target;
            prefix = std::move(archive);
        }
        verify(db);
    }
    const auto reopened = take(Database::open(path, {.enable_small_deferred_commit = false}));
    verify(reopened);
    require(std::filesystem::file_size(wal) == 0,
            "ordinary reopen recovers and retires the complete mixed deferred prefix");
}

} // namespace

int main(int argc, char** argv) try {
    const glifistore::test::ScratchDirectory scratch;
    if (argc != 1) {
        if (argc != 2 || std::string_view{argv[1]} != "--metadata-only-erasure") {
            throw std::runtime_error("unknown V3 public database test profile");
        }
        bounded_erasure_layout_rebase(scratch.path() / "bounded-erasure-layout-rebase.gsdb");
        return EXIT_SUCCESS;
    }
    stable_identity_runs();
    backup_destination_guards(scratch.path());
    backup_committed_generation(scratch.path() / "backup-deferred.gsdb", true);
    backup_committed_generation(scratch.path() / "backup-retained.gsdb", false);
    reject_prior_format(scratch.path() / "prior.gsdb");
    transact_and_reopen(scratch.path() / "public-v3.gsdb");
    paged_commit_accounting(scratch.path() / "commit-accounting.gsdb");
    consolidated_point_update(scratch.path() / "consolidated-point.gsdb");
    consolidated_point_update(scratch.path() / "paged-consolidated-point.gsdb", true);
    private_dense_point_update(scratch.path() / "private-point-rows.gsdb", false);
    private_dense_point_update(scratch.path() / "private-point-columns.gsdb", true);
    sparse_keyed_write_set(scratch.path() / "sparse-keyed-write-set.gsdb");
    sparse_structural_batches(scratch.path() / "structural-directory.gsdb",
                              paged::kMaxRowDirectoryLeafEntries);
    sparse_structural_batches(scratch.path() / "structural-primary.gsdb",
                              paged::kMaxBigintPrimaryIndexLeafEntries);
    sparse_structural_empty_roots(scratch.path() / "structural-empty.gsdb");
    row_version_rebase(scratch.path() / "row-version-rebase.gsdb", false);
    row_version_rebase(scratch.path() / "column-row-version-rebase.gsdb", true);
    bounded_predicate_rebase(scratch.path() / "bounded-predicate-rebase.gsdb");
    bounded_erasure_rebase(scratch.path() / "bounded-erasure-rebase.gsdb");
    logical_layout_dependencies(scratch.path() / "logical-layout-revisions.gsdb", false);
    logical_layout_dependencies(scratch.path() / "logical-layout-staged.gsdb", true);
    retained_redo_public_checkpoint(scratch.path() / "retained-redo-checkpoint.gsdb");
    scheduled_checkpoint(scratch.path() / "scheduled-checkpoint.gsdb");
    public_unreachable_release(scratch.path() / "release-unreachable-space.gsdb");
    deferred_home_public_checkpoint(scratch.path() / "deferred-home-checkpoint.gsdb", true);
    deferred_home_public_checkpoint(scratch.path() / "automatic-small-checkpoint.gsdb", false);
    automatic_mixed_deferred_prefix(scratch.path() / "automatic-mixed-checkpoint.gsdb");
    bounded_primary_range_update(scratch.path() / "bounded-primary-range.gsdb");
    gapped_segment_duplicate_insert(scratch.path() / "gapped-segment-duplicate.gsdb");
    ordered_point_append(scratch.path() / "ordered-point-append.gsdb");
    paged_insert_keeps_sparse_rows(scratch.path() / "paged-insert-sparse.gsdb");
    paged_insert_keeps_consolidated_prefix(scratch.path() / "paged-insert-segment.gsdb");
    reclaim_durable_pages(scratch.path() / "reclaim-durable.gsdb");
    cold_paged_select(scratch.path());
    paged_count_reuse(scratch.path() / "count-reuse.gsdb");
    paged_ordered_window_reuse(scratch.path() / "ordered-window-reuse.gsdb");
    paged_ordered_join_reuse(scratch.path() / "ordered-join-reuse.gsdb");
    paged_constructed_windows(scratch.path() / "constructed-windows.gsdb", true);
    paged_constructed_windows(scratch.path() / "constructed-narrow-windows.gsdb", false);
    cold_text_point_reads(scratch.path());
    cold_text_range_reads(scratch.path() / "cold-text-range.gsdb");
    cold_index_miss_checks_live_rows(scratch.path() / "cold-index-directory-check.gsdb");
    private_tuple_preservation(scratch.path() / "tuple-witness.gsdb");
    cold_pair_update_admission(scratch.path());
    paged_delete_composite_keys(scratch.path() / "paged-delete-composite.gsdb");
    paged_delete_demotes_keyless_segments(scratch.path() / "paged-delete-segment.gsdb");
    paged_update_keeps_untouched_locations(scratch.path() / "paged-update.gsdb");
    cold_bigint_text_update(scratch.path() / "cold-bigint-text.gsdb");
    paged_text_point_mutations(scratch.path() / "paged-text-point.gsdb");
    paged_update_demotes_column_segments(scratch.path() / "paged-column-update.gsdb");
    paged_delete_keeps_survivor_locations(scratch.path() / "paged-delete.gsdb");
    retained_row_placement(scratch.path());
    packed_consolidation_tiles();
    consolidated_point_allocation_cuts();
    concurrent_paged_readers(scratch.path() / "concurrent-readers-rows.gsdb", false);
    concurrent_paged_readers(scratch.path() / "concurrent-readers-columns.gsdb", true);
    return EXIT_SUCCESS;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
