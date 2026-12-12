// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "core/sql_row_ids.hpp"
#include "glifistore/database.hpp"
#include "scratch_directory.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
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

/// Check consolidated summary, ownership and bounded record replacement through the public API.
void consolidated_point_update(const std::filesystem::path& path) {
    constexpr std::int64_t rows = 321;
    constexpr auto point = "SELECT n, previous FROM ledger WHERE id = 300";
    constexpr auto sum = "SELECT SUM(n) FROM ledger";
    constexpr auto total = rows * (rows + 1) / 2;
    const auto values = [](auto& owner, std::string_view sql) {
        return take(owner.query(sql)).rows.at(0).values;
    };
    {
        const auto db = take(Database::open(path));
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
                    ledger->table.row_id_high_water == rows,
                "point commit retains the full consolidated prefix and stable row identities");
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

} // namespace

int main() try {
    const glifistore::test::ScratchDirectory scratch;
    stable_identity_runs();
    reject_prior_format(scratch.path() / "prior.gsdb");
    transact_and_reopen(scratch.path() / "public-v3.gsdb");
    consolidated_point_update(scratch.path() / "consolidated-point.gsdb");
    ordered_point_append(scratch.path() / "ordered-point-append.gsdb");
    consolidated_point_allocation_cuts();
    return EXIT_SUCCESS;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
