// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/database.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace {

constexpr std::size_t kColumnBoundary = 10000;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T>
T take(glifistore::Result<T> result, std::source_location location = std::source_location::current()) {
    if (!result) {
        throw std::runtime_error(result.error().message + " at test line " + std::to_string(location.line()));
    }
    return std::move(*result);
}

/// Converts an unexpected failure into a test diagnostic.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

struct Scratch {
    std::filesystem::path directory;

    /// Reserves a private directory for this fixture.
    Scratch() {
        const char* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const char* home = std::getenv("HOME");
        require(configured || home, "set GLIFISTORE_TEST_DIRECTORY");
        const auto root = configured ? std::filesystem::path(configured)
                                     : std::filesystem::path(home) / ".cache/glifistore-tests";
        directory = root / ("capacity-" +
                            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        require(std::filesystem::create_directories(directory), "create capacity scratch directory");
    }

    /// Removes the private fixture directory after its handles are released.
    ~Scratch() {
        // Cleanup cannot report through a test destructor; failures leave only this bounded fixture.
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }
};

/// Builds the table definition required by the fixture.
std::string schema(std::string_view table, std::size_t columns) {
    std::string sql = "CREATE TABLE ";
    sql += table;
    sql += " (c0 BIGINT PRIMARY KEY";
    for (std::size_t column = 1; column < columns; ++column) {
        sql += ", c" + std::to_string(column) + " BIGINT";
    }
    sql += ") STORAGE HYBRID";
    return sql;
}

/// Checks typed sparse endpoints survive wide storage.
void check_sparse_rows(const glifistore::QueryResult& result) {
    require(result.columns.size() == kColumnBoundary && result.rows.size() == 2,
            "star projection retains the full wide schema and both rows");
    bool saw_first = false;
    bool saw_second = false;
    for (const auto& row : result.rows) {
        require(row.values.size() == kColumnBoundary, "wide result row matches schema width");
        const auto first = take(row.get<std::int64_t>(0)).get();
        const auto last = take(row.get<std::int64_t>(kColumnBoundary - 1)).get();
        require((first == 7 && last == 9) || (first == 42 && last == 99),
                "typed sparse endpoints survive wide storage");
        saw_first = saw_first || first == 7;
        saw_second = saw_second || first == 42;
        for (std::size_t column = 1; column + 1 < row.values.size(); ++column) {
            require(std::holds_alternative<std::monostate>(row.values[column]),
                    "omitted wide columns remain SQL NULL");
        }
    }
    require(saw_first && saw_second, "wide results contain both distinct expected primary keys");
}

/// Checks that prepared wide INSERT shares the same target bindings.
void wide_mutation_bindings(const glifistore::Database& database, std::string_view table) {
    using namespace glifistore;
    auto transaction = take(database.begin_transaction());
    const std::string target{table};
    const std::string insert = "INSERT INTO " + target + " ";
    const std::string update = "UPDATE " + target + " SET ";
    const std::string erase = "DELETE FROM " + target + " WHERE ";
    const auto rejects = [](const Result<QueryResult>& result, std::string_view message) {
        require(!result && result.error().code == ErrorCode::invalid_argument &&
                    result.error().message == message,
                message);
    };

    std::string targets = "(C0, \"c9999\"";
    std::string values = "(314, 10";
    std::string assignments = "\"c9999\" = c9999 + 1";
    for (std::size_t index = 1; index < 64; ++index) {
        const auto column = "c" + std::to_string(kColumnBoundary - 1 - index);
        targets += ", " + column;
        values += ", " + std::to_string(index);
        assignments += ", " + column + " = " + column + " + 2";
    }
    const auto insert_row = insert + targets + ") VALUES " + values + ")";
    require(take(transaction.execute(insert_row)).affected_rows == 1, "wide INSERT resolves named targets");
    rejects(transaction.execute(insert + "(C0, c0, missing) VALUES (1, 2, 1 / 0)"),
            "duplicate INSERT column");
    rejects(transaction.execute(insert + "(C0, \"C9999\", c0) VALUES (1, 2, 1 / 0)"),
            "unknown column: C9999");
    rejects(transaction.execute(update + "missing = 1 WHERE \"C0\" = 314"), "unknown column: C0");
    rejects(transaction.execute(update + "c9999 = missing, c9999 = 1 WHERE c0 = 314"),
            "unknown column: missing");
    rejects(transaction.execute(update + "c9999 = 1, c9999 = missing WHERE c0 = 314"),
            "duplicate UPDATE assignment");
    require(take(transaction.execute(update + assignments + " WHERE c0 = 314")).affected_rows == 1,
            "wide UPDATE evaluates its bound target assignments");
    const auto selected =
        take(transaction.query("SELECT c0, \"c9999\", c9998, c9936 FROM " + target + " WHERE c0 = 314"));
    require(selected.rows.size() == 1 &&
                selected.rows.front().values == std::vector<Value>{std::int64_t{314}, std::int64_t{11},
                                                                   std::int64_t{3}, std::int64_t{65}},
            "wide mutated values preserve column ordinals and exact RHS evaluation");
    rejects(transaction.execute(erase + "\"C9999\" > 0"), "unknown column: C9999");
    require(take(transaction.execute(erase + "c0 = 314 AND \"c9999\" = 11")).affected_rows == 1,
            "wide DELETE uses the same predicate bindings");
    require(take(transaction.query("SELECT c0 FROM " + target + " WHERE c0 = 314")).rows.empty(),
            "wide DELETE removes only the chosen row");
    require(take(transaction.execute(insert_row)).affected_rows == 1,
            "prepared wide INSERT shares the same target bindings");
    transaction.rollback();
}

/// Checks that name resolution preserves physical ordinals and exact spelling on both sides of threshold.
void name_lookup_threshold() {
    using namespace glifistore;
    for (const auto width : {256U, 257U}) {
        std::vector<Column> columns(width);
        for (std::size_t index = 0; index < columns.size(); ++index) {
            columns[index].name = "c" + std::to_string(columns.size() - index);
        }
        columns.back().name = "Quoted";
        detail::TableColumns owned;
        owned = std::move(columns);
        const auto pinned = owned;
        require(pinned.find_ordinal("Quoted") == width - 1 && pinned.find_ordinal("c2") == width - 2 &&
                    !pinned.find_ordinal("quoted") && !pinned.find_ordinal("c1"),
                "name resolution preserves physical ordinals and exact spelling on both sides of threshold");
        std::vector<Column> replacement(owned.begin(), owned.end());
        replacement.back().name = "Replaced";
        owned = std::move(replacement);
        require(!owned.find_ordinal("Quoted") && owned.find_ordinal("Replaced") == width - 1 &&
                    pinned.find_ordinal("Quoted") == width - 1 && !pinned.find_ordinal("Replaced"),
                "name resolution follows the retained schema owner");
    }
}

/// Checks memory database enforces the same CREATE boundary.
void memory_capacity_boundary() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(database.execute(schema("memory_wide", kColumnBoundary)));
    const auto rejected = database.execute(schema("memory_excess", kColumnBoundary + 1));
    require(!rejected && rejected.error().code == ErrorCode::limit,
            "memory database enforces the same CREATE boundary");
    const auto count = take(database.query("SELECT COUNT(*) FROM memory_wide"));
    require(count.rows.size() == 1 && take(count.rows[0].get<std::int64_t>(0)).get() == 0,
            "failed memory CREATE preserves the admitted wide schema");
    require(!database.query("SELECT COUNT(*) FROM memory_excess"),
            "failed memory CREATE exposes no partial schema");
    wide_mutation_bindings(database, "memory_wide");
}

/// Checks corrected INSERT commits after rejected shape without losing earlier private work.
void wide_insert_shape_boundary() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(database.execute(schema("bounded_insert", kColumnBoundary)));
    constexpr std::string_view kTarget = "INSERT INTO bounded_insert (c0) VALUES (1 / 0)";
    std::string oversized{kTarget};
    for (std::size_t row = 1; row < detail::kMaxCells / kColumnBoundary + 1; ++row) {
        oversized += ", (0)";
    }
    const auto check_shape = [](const Result<QueryResult>& result) {
        require(!result && result.error().code == ErrorCode::limit &&
                    result.error().message == "table exceeds row or cell limit",
                "wide INSERT checks owned slots before evaluating any VALUES expression");
    };
    check_shape(database.execute(oversized));

    auto transaction = take(database.begin_transaction());
    take(transaction.execute("INSERT INTO bounded_insert (c0) VALUES (1)"));
    check_shape(transaction.execute(oversized));
    const auto admitted = transaction.execute(kTarget);
    require(!admitted && admitted.error().code == ErrorCode::invalid_argument &&
                admitted.error().message == "invalid BIGINT division",
            "admitted row shape retains ordinary VALUES evaluation errors");
    take(transaction.execute("INSERT INTO bounded_insert (c0) VALUES (2)"));
    success(transaction.commit());
    const auto rows = take(database.query("SELECT c0 FROM bounded_insert ORDER BY c0"));
    require(rows.rows.size() == 2 && take(rows.rows[0].get<std::int64_t>(0)).get() == 1 &&
                take(rows.rows[1].get<std::int64_t>(0)).get() == 2,
            "corrected INSERT commits after rejected shape without losing earlier private work");
}

/// Checks wide WHERE and aggregate member evaluation share retained column bindings.
void wide_select_bindings(const glifistore::Database& database) {
    const auto filtered = take(database.query("SELECT SUM(c9999), COUNT(*) FROM wide WHERE c0 > 10"));
    require(filtered.rows.size() == 1 && take(filtered.rows[0].get<std::int64_t>(0)).get() == 99 &&
                take(filtered.rows[0].get<std::int64_t>(1)).get() == 1,
            "wide WHERE and aggregate member evaluation share retained column bindings");
    const auto grouped =
        take(database.query("SELECT c9999 AS ending, SUM(c0) AS total, COUNT(*) AS n FROM wide WHERE c0 > 0 "
                            "GROUP BY c9999 ORDER BY ending"));
    require(grouped.rows.size() == 2 && take(grouped.rows[0].get<std::int64_t>(0)).get() == 9 &&
                take(grouped.rows[0].get<std::int64_t>(1)).get() == 7 &&
                take(grouped.rows[0].get<std::int64_t>(2)).get() == 1 &&
                take(grouped.rows[1].get<std::int64_t>(0)).get() == 99 &&
                take(grouped.rows[1].get<std::int64_t>(1)).get() == 42 &&
                take(grouped.rows[1].get<std::int64_t>(2)).get() == 1,
            "wide grouping, projections, aggregate children and ORDER BY aliases preserve expected rows");
    const auto quoted = take(database.query("SELECT \"c9999\" AS \"Last\" FROM wide WHERE \"c0\" = 7"));
    require(quoted.columns.size() == 1 && quoted.columns[0] == "Last" && quoted.rows.size() == 1 &&
                take(quoted.rows[0].get<std::int64_t>(0)).get() == 9,
            "quoted wide names and aliases preserve exact spelling");
    const auto unknown = database.query("SELECT \"C9999\" FROM wide WHERE FALSE");
    require(!unknown && unknown.error().code == glifistore::ErrorCode::invalid_argument,
            "unknown quoted wide column is rejected before row evaluation");
}

/// Checks that wide ORDER BY preserves written order, repeated keys and all projected values.
void wide_order_bindings(const glifistore::Database& database) {
    const auto reference = take(database.query("SELECT * FROM wide ORDER BY c9999 DESC"));
    std::string ordered = "SELECT * FROM wide ORDER BY c9999 DESC, c9999 ASC";
    for (std::size_t column = 0; column < 1024; ++column) {
        ordered += ", c" + std::to_string(column);
    }
    const auto indexed = take(database.query(ordered));
    require(indexed.columns == reference.columns && indexed.rows.size() == 2 && reference.rows.size() == 2 &&
                indexed.rows[0].values == reference.rows[0].values &&
                indexed.rows[1].values == reference.rows[1].values,
            "wide ORDER BY preserves written order, repeated keys and all projected values");

    std::string projected = "SELECT c0 AS duplicate, c9999 AS duplicate";
    std::string tail;
    for (std::size_t column = 1; column < 1024; ++column) {
        projected += ", c" + std::to_string(column);
        tail += ", c1";
    }
    projected += " FROM wide ORDER BY ";
    tail += " FETCH FIRST 0 ROWS ONLY";
    const auto missing = database.query(projected + "absent, duplicate" + tail);
    require(!missing && missing.error().code == glifistore::ErrorCode::invalid_argument &&
                missing.error().message == "ORDER BY key is not a projected column name or alias: absent",
            "wide ORDER BY reports the first missing key before a later ambiguity");
    const auto ambiguous = database.query(projected + "duplicate, absent" + tail);
    require(!ambiguous && ambiguous.error().code == glifistore::ErrorCode::invalid_argument &&
                ambiguous.error().message == "ambiguous ORDER BY key: duplicate",
            "wide ORDER BY reports the first ambiguity before a later missing key");
}

/// Checks that projection admission rejects an expansion of 2.56 million columns before evaluation.
void projection_shape_boundary(const glifistore::Database& database) {
    using namespace glifistore;
    std::string oversized = "SELECT *";
    for (std::size_t star = 1; star < 256; ++star) {
        oversized += ", *";
    }
    const auto expanded = database.query(oversized + " FROM wide FETCH FIRST 0 ROWS ONLY");
    require(!expanded && expanded.error().code == ErrorCode::limit &&
                expanded.error().message == "projection count exceeds limit",
            "projection admission rejects an expansion of 2.56 million columns before evaluation");
    const auto aliased = database.query("SELECT *, *, * AS bad FROM wide");
    require(!aliased && aliased.error().code == ErrorCode::invalid_argument &&
                aliased.error().message == "SELECT * cannot have an alias",
            "an alias on a later star still takes precedence over the width limit");

    const auto mixed = take(database.query("SELECT *, 2 AS marker, * FROM narrow ORDER BY marker"));
    require(mixed.columns == std::vector<std::string>{"id", "label", "marker", "id", "label"} &&
                mixed.rows.size() == 1 &&
                mixed.rows.front().values == std::vector<Value>{std::int64_t{1}, std::string{"unchanged"},
                                                                std::int64_t{2}, std::int64_t{1},
                                                                std::string{"unchanged"}},
            "direct and explicit projections preserve order, ownership and alias binding");
    const auto ambiguous = database.query("SELECT *, label AS id FROM narrow ORDER BY id");
    require(!ambiguous && ambiguous.error().message == "ambiguous ORDER BY key: id",
            "star names still participate in ORDER BY ambiguity");
    const auto group = take(database.query("SELECT *, COUNT(*) AS n FROM narrow GROUP BY id, label"));
    require(group.rows.size() == 1 &&
                group.rows.front().values ==
                    std::vector<Value>{std::int64_t{1}, std::string{"unchanged"}, std::int64_t{1}},
            "star values are read from the group's representative row");
    const auto ungrouped = database.query("SELECT *, COUNT(*) FROM narrow GROUP BY id");
    require(!ungrouped && ungrouped.error().code == ErrorCode::invalid_argument &&
                ungrouped.error().message == "non-aggregate projection must reference only GROUP BY columns",
            "a star still requires every expanded column in the group context");
}

/// Checks that 10000 ORDER BY keys bind within the independent expression-node budget.
void sql_capacity_and_reopen(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.directory / "wide.gsdb";
    {
        auto database = take(Database::open(path, DatabaseOptions{.max_workers = 1}));
        auto transaction = take(database.begin_transaction());
        take(transaction.execute("CREATE TABLE narrow (id BIGINT PRIMARY KEY, label TEXT)"));
        take(transaction.execute("INSERT INTO narrow VALUES (1, 'unchanged')"));
        const auto oversized = transaction.execute(schema("oversized", kColumnBoundary + 1));
        require(!oversized && oversized.error().code == ErrorCode::limit,
                "10001-column schema is rejected before publication");
        require(!transaction.query("SELECT COUNT(*) FROM oversized"),
                "rejected wide CREATE exposes no partial table");
        const auto narrow = take(transaction.query("SELECT label FROM narrow"));
        require(narrow.rows.size() == 1 && take(narrow.rows[0].get<std::string>(0)).get() == "unchanged",
                "rejected CREATE preserves an earlier successful transaction statement");
        take(transaction.execute(schema("wide", kColumnBoundary)));
        take(transaction.execute("INSERT INTO wide (c0, c9999) VALUES (?, ?)", 7, 9));
        success(transaction.commit());
        success(database.consolidate());
        take(database.execute("INSERT INTO wide (c0, c9999) VALUES (?, ?)", 42, 99));
        const auto selected = take(database.query("SELECT c0, c9999 FROM wide"));
        require(selected.columns.size() == 2 && selected.rows.size() == 2,
                "individual columns bind across the full schema width");
        check_sparse_rows(take(database.query("SELECT * FROM wide")));
        wide_select_bindings(database);
        wide_order_bindings(database);
        projection_shape_boundary(database);

        std::string ordered = "SELECT c0 FROM wide ORDER BY c0";
        for (std::size_t key = 1; key < kColumnBoundary; ++key) {
            ordered += ", c0";
        }
        require(take(database.query(ordered + " FETCH FIRST 0 ROWS ONLY")).rows.empty(),
                "10000 ORDER BY keys bind within the independent expression-node budget");
        const auto extra_key = database.query(ordered + ", c0 FETCH FIRST 0 ROWS ONLY");
        require(!extra_key && extra_key.error().code == ErrorCode::limit,
                "10001 ORDER BY keys are rejected before evaluation");
    }
    auto reopened = take(Database::open(path));
    check_sparse_rows(take(reopened.query("SELECT * FROM wide")));
    wide_select_bindings(reopened);
    wide_mutation_bindings(reopened, "wide");
    const auto narrow = take(reopened.query("SELECT label FROM narrow WHERE id = 1"));
    require(narrow.rows.size() == 1 && take(narrow.rows[0].get<std::string>(0)).get() == "unchanged",
            "narrow schemas retain their ordinary persistence behavior");
    require(std::filesystem::file_size(path) < 3 * 1024 * 1024, "wide-schema fixture remains below 3 MiB");
}

/// Checks that wide catalog roundtrip preserves canonical bytes.
void catalog_capacity_roundtrip() {
    using namespace glifistore;
    using namespace glifistore::detail;
    CatalogState catalog;
    Table table;
    table.storage = StorageMode::hybrid;
    std::vector<Column> columns;
    columns.reserve(kColumnBoundary);
    for (std::size_t column = 0; column < kColumnBoundary; ++column) {
        columns.push_back(Column{"c" + std::to_string(column), SqlType::bigint, false, true, 0});
    }
    table.columns = std::move(columns);
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = 1;
    base->columns.resize(kColumnBoundary);
    for (auto& column : base->columns) {
        column.emplace_back(std::monostate{});
    }
    base->columns.front().front() = std::int64_t{7};
    base->columns.back().front() = std::int64_t{9};
    table.base = std::move(base);
    Row delta;
    delta.values.resize(kColumnBoundary);
    delta.values.front() = std::int64_t{42};
    delta.values.back() = std::int64_t{99};
    table.delta.push_back(std::move(delta));
    catalog.tables.emplace("wide", std::move(table));
    const auto encoded = take(encode_catalog(catalog));
    require(encoded.size() < 1024 * 1024, "wide codec fixture remains below 1 MiB");
    const auto decoded = take(decode_catalog(encoded));
    require(decoded.tables.at("wide").columns.size() == kColumnBoundary &&
                decoded.tables.at("wide").base->row_count == 1 && decoded.tables.at("wide").delta.size() == 1,
            "wide codec preserves schema and mixed base/delta geometry");
    require(take(encode_catalog(decoded)) == encoded, "wide catalog roundtrip preserves canonical bytes");

    auto invalid = encoded;
    // GSCAT001(8), generation(8), table count(4), name length(4), "wide"(4), storage(1).
    constexpr std::size_t column_count_offset = 8 + 8 + 4 + 4 + 4 + 1;
    success(core::write_le<std::uint32_t>(invalid, column_count_offset, 10001));
    const auto rejected = decode_catalog(invalid);
    require(!rejected && rejected.error().code == ErrorCode::corruption &&
                rejected.error().message == "catalog column limit exceeded",
            "oversized stored column count rejects before schema allocation or value parsing");
}

} // namespace

/// Runs schema and SQL admission cases at the configured capacity limits.
int main() {
    try {
        const Scratch scratch;
        name_lookup_threshold();
        memory_capacity_boundary();
        wide_insert_shape_boundary();
        catalog_capacity_roundtrip();
        sql_capacity_and_reopen(scratch);
        std::cout << "Wide-column capacity tests passed (10000 columns; unchanged cell/byte budgets)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
