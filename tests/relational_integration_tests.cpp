// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "core/state.hpp"
#include "execution/packed_bigint_match.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"
#include "scratch_directory.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using glifistore::Database;
using glifistore::ErrorCode;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Value;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T>
T take(Result<T> result, std::source_location location = std::source_location::current()) {
    if (!result) {
        throw std::runtime_error(result.error().message + " at test line " + std::to_string(location.line()));
    }
    return std::move(*result);
}

void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void rows_equal(const QueryResult& result, const std::vector<std::vector<Value>>& rows,
                std::source_location location = std::source_location::current()) {
    if (result.rows.size() != rows.size()) {
        throw std::runtime_error("row count differs at test line " + std::to_string(location.line()));
    }
    for (std::size_t row = 0; row < rows.size(); ++row) {
        if (result.rows[row].values != rows[row]) {
            throw std::runtime_error("wrong typed values in row " + std::to_string(row) + " at test line " +
                                     std::to_string(location.line()));
        }
    }
}

/// A relational SELECT has no mutation-target name to resolve.
void relational_statement_dispatch() {
    glifistore::detail::CatalogState catalog;
    const auto apply = [&](std::string_view input) {
        return take(glifistore::detail::run_statement(catalog, take(glifistore::sql::parse(input)), {}));
    };
    apply("CREATE TABLE a (id BIGINT PRIMARY KEY)");
    apply("CREATE TABLE b (id BIGINT PRIMARY KEY)");
    apply("INSERT INTO a VALUES (1), (2)");
    apply("INSERT INTO b VALUES (2), (3)");
    const auto extent = take(glifistore::detail::validate_catalog(catalog));
    const auto syntax = take(glifistore::sql::parse("SELECT a.id FROM a JOIN b ON a.id = b.id"));
    const auto& select = std::get<glifistore::sql::Select>(syntax);
    require(select.from && select.table.empty(), "the SELECT must use a FROM tree");
    const auto direct = take(glifistore::detail::run_select(catalog, select, {}));
    const auto dispatched = take(glifistore::detail::run_statement(catalog, syntax, {}));
    rows_equal(direct, {{2}});
    rows_equal(dispatched, {{2}});
    require(dispatched.columns == direct.columns &&
                take(glifistore::detail::validate_catalog(catalog)) == extent,
            "both SELECT entries must preserve columns and catalog bytes");
}

/// Retain the selected diagnostic when only its original allocation can succeed.
void execution_error_ownership() {
    glifistore::detail::CatalogState catalog;
    const auto syntax = take(glifistore::sql::parse("SELECT id FROM a WHERE id = ?"));
    const auto deletion = take(glifistore::sql::parse("DELETE FROM a WHERE id = ?"));
    const std::array<Value, 1> parameters{std::numeric_limits<double>::infinity()};
    const auto read = [&] {
        const glifistore::test::AllocationFailure exhausted{1};
        return glifistore::detail::run_select(catalog, std::get<glifistore::sql::Select>(syntax), parameters);
    }();
    const auto write = [&] {
        const glifistore::test::AllocationFailure exhausted{1};
        return glifistore::detail::run_statement(catalog, deletion, parameters);
    }();
    for (const auto* result : {&read, &write}) {
        require(!*result && result->error().code == ErrorCode::invalid_argument &&
                    result->error().message == "non-finite DOUBLE values are unsupported" &&
                    result->error().offset == 0,
                "retain the first execution diagnostic through the Result boundary");
    }
}

void create_fixture(Database& db) {
    take(db.execute("CREATE TABLE events(eid BIGINT PRIMARY KEY,bucket BIGINT,target BIGINT,"
                    "doc TEXT,body TEXT) STORAGE HYBRID"));
    take(db.execute("CREATE TABLE hits(hid BIGINT PRIMARY KEY,target BIGINT) STORAGE COLUMN"));
    take(db.execute("CREATE TABLE choices(choice BIGINT) STORAGE ROW"));
    take(db.execute("CREATE TABLE markers(id BIGINT PRIMARY KEY)"));
    take(db.execute(R"(INSERT INTO events VALUES(1,11,7,'{"a":[1]}','NORTH-west'),
                        (2,11,99,'{"a":[2]}','west by north'),(3,12,NULL,'{"a":[3]}','North west'),
                        (4,11,7,'[]','NORTH west'),(5,11,7,'{"a":[5]}','north southwest'))"));
    take(db.execute("INSERT INTO hits VALUES(72,7),(71,NULL),(70,7)"));
    take(db.execute("INSERT INTO choices VALUES(1),(2),(3),(4),(5),(NULL),(2)"));
}

/// Bind fresh inputs on each call, then filter the joined relation before assigning window ordinals.
void combined_query(Database& db) {
    constexpr std::string_view query =
        "SELECT e.eid AS event_id,h.hid AS hit_id,"
        "ROW_NUMBER() OVER (PARTITION BY e.bucket ORDER BY h.hid NULLS LAST,e.eid) AS pos "
        "FROM events AS e LEFT JOIN hits AS h ON e.target=h.target "
        "WHERE e.eid IN (SELECT choice FROM choices) AND e.bucket=ANY(ARRAY[?,12,NULL]) "
        "AND ROW(e.eid,e.bucket)<ALL(ARRAY[ROW(8,0),ROW(9,0)]) "
        "AND e.doc IS JSON OBJECT AND FULLTEXT_MATCH(e.body,?) ORDER BY event_id,hit_id";
    const std::array<Value, 2> both_buckets{std::int64_t{11}, std::string("west NORTH")};
    const std::array<Value, 2> one_bucket{std::int64_t{12}, std::string("north")};
    const std::array<Value, 2> empty{std::int64_t{11}, Value{}};
    const std::vector<std::vector<Value>> expected{{1, 70, 1}, {1, 72, 2}, {2, Value{}, 3}, {3, Value{}, 1}};

    auto result = take(db.query(query, both_buckets));
    require(result.columns == std::vector<std::string>{"event_id", "hit_id", "pos"}, "output labels differ");
    rows_equal(result, expected);
    auto tx = take(db.begin_transaction());
    rows_equal(take(tx.execute(query, both_buckets)), expected);
    rows_equal(take(tx.query(query, one_bucket)), {{3, Value{}, 1}});
    success(tx.commit());
    rows_equal(take(db.execute(query, empty)), {});
    rows_equal(result, expected);
}

/// Compare indexed membership and eager quantification on the same truth cases.
void membership_comparison_laws(Database& db) {
    struct MembershipCase {
        std::string_view filter;
        std::string_view candidates;
        std::array<Value, 3> verdicts;
    };

    const std::array cases{
        MembershipCase{"", "7,NULL,7", {true, Value{}, Value{}}},
        MembershipCase{" WHERE target IS NOT NULL", "7,7", {true, false, Value{}}},
        MembershipCase{" WHERE target IS NULL", "NULL", {Value{}, Value{}, Value{}}},
        MembershipCase{" WHERE FALSE", "", {false, false, false}},
    };
    for (const auto& test : cases) {
        const auto source = "(SELECT target FROM hits" + std::string(test.filter) + ")";
        const auto array = "(target = ANY(ARRAY[" + std::string(test.candidates) + "]))";
        const auto answer =
            take(db.query("SELECT eid,target IN " + source + ",target NOT IN " + source + "," + array +
                          ",NOT " + array + " FROM events WHERE eid <= 3 ORDER BY eid"));
        std::vector<std::vector<Value>> expected;
        std::int64_t eid = 1;
        for (const auto& verdict : test.verdicts) {
            const auto* boolean = std::get_if<bool>(&verdict);
            const Value opposite = boolean ? Value{!*boolean} : Value{};
            expected.push_back({eid, verdict, opposite, verdict, opposite});
            ++eid;
        }
        rows_equal(answer, expected);
    }

    const auto left = db.query("SELECT target / 0 IN (SELECT target + 9223372036854775807 FROM hits) "
                               "FROM events WHERE eid = 1");
    require(!left && left.error().code == ErrorCode::invalid_argument &&
                left.error().message == "invalid BIGINT division",
            "probe failure precedes materializing the membership source");
    const auto demand =
        db.query("SELECT target NOT IN (SELECT target / 0 FROM hits) FROM events WHERE eid = 3");
    require(!demand && demand.error().code == ErrorCode::invalid_argument &&
                demand.error().message == "invalid BIGINT division",
            "a NULL probe still demands the membership source before producing UNKNOWN");
}

/// Verify ordered binding and the reduction identities across scalar comparison forms.
void scalar_comparison_domains(Database& db) {
    rows_equal(take(db.query("SELECT NULL BETWEEN 1 AND 2.0,"
                             "9007199254740993 BETWEEN 9007199254740992.0 AND 9007199254740994.0,"
                             "9007199254740993 BETWEEN 9007199254740992.0 AND 9007199254740992.0,"
                             "2 IN (NULL,2.0),2 NOT IN (NULL,3.0),NULL IN (1,NULL),"
                             "NULL = ANY(ARRAY[]),NULL = ALL(ARRAY[]) FROM events WHERE eid=1")),
               {{Value{}, true, false, true, Value{}, Value{}, false, true}});

    const auto rejects = [&](std::string_view sql, std::string_view diagnostic) {
        const auto result = db.query(sql);
        require(!result && result.error().code == ErrorCode::invalid_argument &&
                    result.error().message == diagnostic,
                diagnostic);
    };
    rejects("SELECT NULL BETWEEN 1 AND 'x' FROM events", "comparison requires compatible operand types");
    rejects("SELECT 1 BETWEEN 'x' AND absent FROM events", "unknown column: absent");
    rejects("SELECT NULL IN (1/0,1+9223372036854775807) FROM events WHERE eid=1", "invalid BIGINT division");
}

/// Bind grouping names in written order and reuse their identities for HAVING.
void grouping_name_admission(Database& db) {
    constexpr auto* key = "group_identifier_long_enough_to_require_owned_text";
    take(db.execute("CREATE TABLE group_names(" + std::string(key) + " BIGINT, value BIGINT)"));
    take(db.execute("INSERT INTO group_names VALUES(7,2),(7,3),(8,1)"));
    const auto qualified = "n." + std::string(key);
    const auto grouped = " FROM group_names n GROUP BY " + qualified;
    rows_equal(
        take(db.query("SELECT " + qualified + "+1, SUM(value)" + grouped + " HAVING " + qualified + "=7")),
        {{8, 5}});

    const auto rejects = [&](std::string suffix, std::string_view diagnostic) {
        const auto result = db.query("SELECT COUNT(*)" + grouped + std::move(suffix));
        require(!result && result.error().code == ErrorCode::invalid_argument &&
                    result.error().message == diagnostic,
                diagnostic);
    };
    rejects("," + std::string(key) + ",missing", "duplicate GROUP BY column");
    rejects(",missing," + std::string(key), "unknown column: missing");
    rejects(",other." + std::string(key) + ",missing", "unknown relation qualifier: other");
}

/// Check agreement of result order and window order over typed, nullable keys.
void window_and_result_order() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE ordering_fixture(id BIGINT PRIMARY KEY,label TEXT,happened DATE) "
                    "STORAGE HYBRID"));
    take(db.execute("INSERT INTO ordering_fixture VALUES(1,'beta',DATE '2024-02-01'),"
                    "(2,NULL,DATE '2024-01-03'),(3,'alpha',DATE '2024-01-02'),(4,'beta',NULL)"));
    success(db.consolidate());
    take(db.execute("INSERT INTO ordering_fixture VALUES(5,'alpha',DATE '2024-01-01'),"
                    "(6,'beta',DATE '2024-02-01'),(7,NULL,NULL)"));
    const auto result = take(db.query(
        "SELECT id,label,happened,"
        "ROW_NUMBER() OVER (ORDER BY label DESC NULLS FIRST,happened ASC NULLS LAST,id DESC) AS row_pos,"
        "RANK() OVER (ORDER BY label DESC NULLS FIRST,happened ASC NULLS LAST) AS peer_gap,"
        "DENSE_RANK() OVER (ORDER BY label DESC NULLS FIRST,happened ASC NULLS LAST) AS peer_dense "
        "FROM ordering_fixture ORDER BY label DESC NULLS FIRST,happened ASC NULLS LAST,id DESC"));
    const auto january_first = take(glifistore::Date::parse("2024-01-01"));
    const auto january_second = take(glifistore::Date::parse("2024-01-02"));
    const auto january_third = take(glifistore::Date::parse("2024-01-03"));
    const auto february_first = take(glifistore::Date::parse("2024-02-01"));
    const std::string alpha = "alpha";
    const std::string beta = "beta";
    rows_equal(result, {{2, Value{}, january_third, 1, 1, 1},
                        {7, Value{}, Value{}, 2, 2, 2},
                        {6, beta, february_first, 3, 3, 3},
                        {1, beta, february_first, 4, 3, 3},
                        {4, beta, Value{}, 5, 5, 4},
                        {5, alpha, january_first, 6, 6, 5},
                        {3, alpha, january_second, 7, 7, 6}});
}

/// Verify that grouping, both DISTINCT readers and window peers agree on tuple identity.
void tuple_key_equivalence() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE tuple_keys(id BIGINT PRIMARY KEY,label TEXT,score DOUBLE) STORAGE HYBRID"));
    std::string first(192, 'q');
    first[127] = '\0';
    auto second = first;
    second[127] = '\1';
    const std::array<Value, 9> first_rows{1, first, -0.0, 2, Value{}, 9.0, 3, second, Value{}};
    const std::array<Value, 12> tail_rows{4, Value{}, 9.0, 5, first, 0.0, 6, first, Value{}, 7, second, -5.0};
    take(db.execute("INSERT INTO tuple_keys VALUES(?,?,?),(?,?,?),(?,?,?)", first_rows));
    success(db.consolidate());
    take(db.execute("INSERT INTO tuple_keys VALUES(?,?,?),(?,?,?),(?,?,?),(?,?,?)", tail_rows));

    const auto verify = [&] {
        const auto grouped = take(db.query("SELECT label,score,COUNT(*) FROM tuple_keys GROUP BY label,score "
                                           "ORDER BY label NULLS FIRST,score NULLS LAST"));
        rows_equal(grouped, {{Value{}, 9.0, 2},
                             {first, 0.0, 2},
                             {first, Value{}, 1},
                             {second, -5.0, 1},
                             {second, Value{}, 1}});
        const std::vector<std::vector<Value>> identities{
            {Value{}, 9.0}, {first, 0.0}, {first, Value{}}, {second, -5.0}, {second, Value{}}};
        for (const auto* query : {"SELECT DISTINCT label,score FROM tuple_keys "
                                  "ORDER BY label NULLS FIRST,score NULLS LAST",
                                  "SELECT DISTINCT label,+score AS score FROM tuple_keys "
                                  "ORDER BY label NULLS FIRST,score NULLS LAST"}) {
            const auto distinct = take(db.query(query));
            rows_equal(distinct, identities);
            require(std::signbit(std::get<double>(distinct.rows[1].values[1])),
                    "both DISTINCT readers retain the first zero representation");
        }
        require(std::signbit(std::get<double>(grouped.rows[1].values[1])),
                "the group retains the first zero representation");
        rows_equal(take(db.query("SELECT id,DENSE_RANK() OVER (ORDER BY label NULLS FIRST,score NULLS LAST) "
                                 "FROM tuple_keys ORDER BY id")),
                   {{1, 2}, {2, 1}, {3, 5}, {4, 1}, {5, 2}, {6, 3}, {7, 4}});
    };
    verify();
    success(db.consolidate());
    verify();
}

/// Check visible merged slots, original qualified slots and the types selected by common keys.
void joined_columns() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE join_left(lid BIGINT,x BIGINT,y BIGINT)"));
    take(db.execute("CREATE TABLE join_right(rid BIGINT,x BIGINT,y BIGINT)"));
    take(db.execute("INSERT INTO join_left VALUES(1,10,5),(2,10,9),(3,NULL,7)"));
    take(db.execute("INSERT INTO join_right VALUES(4,10,5),(5,30,9),(6,NULL,7)"));

    const auto full = take(
        db.query("SELECT * FROM join_left a FULL JOIN join_right b USING(y,x) ORDER BY lid NULLS LAST,rid"));
    require(full.columns == std::vector<std::string>{"y", "x", "lid", "rid"},
            "USING keys must lead the output in list order");
    rows_equal(full, {{5, 10, 1, 4},
                      {9, 10, 2, Value{}},
                      {7, Value{}, 3, Value{}},
                      {9, 30, Value{}, 5},
                      {7, Value{}, Value{}, 6}});

    const auto qualified = take(db.query(
        "SELECT keys.*,a.*,b.* FROM join_left a FULL JOIN join_right b USING(y,x) AS keys WHERE keys.x=30"));
    require(qualified.columns == std::vector<std::string>{"y", "x", "lid", "x", "y", "rid", "x", "y"},
            "USING alias and operand stars must expose their own slots");
    rows_equal(qualified, {{9, 30, Value{}, Value{}, Value{}, 5, 30, 9}});
    const auto nonkey = db.query("SELECT keys.lid FROM join_left a JOIN join_right b USING(x) AS keys");
    require(!nonkey && nonkey.error().code == ErrorCode::invalid_argument,
            "a USING alias must expose merged keys only");

    const auto natural =
        take(db.query("SELECT * FROM join_left NATURAL RIGHT JOIN join_right WHERE y=9 ORDER BY rid"));
    require(natural.columns == std::vector<std::string>{"x", "y", "lid", "rid"},
            "NATURAL keys must follow left operand schema order");
    rows_equal(natural, {{30, 9, Value{}, 5}});

    rows_equal(take(db.query("SELECT a.lid,b.rid,c.lid FROM join_left a "
                             "LEFT JOIN join_right b JOIN join_left c ON b.x=c.x AND c.lid=1 "
                             "ON a.x=b.x AND a.y=b.y ORDER BY a.lid")),
               {{1, 4, 1}, {2, Value{}, Value{}}, {3, Value{}, Value{}}});

    rows_equal(take(db.query("SELECT k,a.k,d.k FROM (SELECT x AS k FROM join_left WHERE lid=1) AS a "
                             "JOIN (SELECT 10.0 AS k FROM join_right WHERE rid=4) AS d USING(k)")),
               {{10.0, std::int64_t{10}, 10.0}});
    rows_equal(take(db.query("SELECT COUNT(*),COUNT(k),MIN(k) FROM "
                             "(SELECT x AS k FROM join_left WHERE lid=1) AS a FULL JOIN "
                             "(SELECT NULL AS k FROM join_right WHERE rid=4) AS d USING(k)")),
               {{2, 1, 10}});

    take(db.execute("INSERT INTO join_left VALUES"
                    "(10,9007199254740992,1),(11,9007199254740993,1),(12,9007199254740992,2)"));
    take(db.execute("CREATE TABLE join_approx(rid BIGINT,x DOUBLE,y BIGINT)"));
    take(db.execute("INSERT INTO join_approx VALUES"
                    "(20,9007199254740992.0,1),(19,9007199254740992.0,1),(21,9007199254740992.0,2)"));
    rows_equal(
        take(db.query("SELECT a.lid,b.rid,x,ROW_NUMBER() OVER (PARTITION BY a.lid ORDER BY y) AS pos "
                      "FROM join_left a JOIN join_approx b USING(y,x) ORDER BY a.lid,pos")),
        {{10, 20, 9007199254740992.0, 1}, {10, 19, 9007199254740992.0, 2}, {12, 21, 9007199254740992.0, 1}});
}

/// Bind distinct parameters and qualified clauses against the same immutable SELECT syntax.
void scoped_select_preparation(Database& db) {
    constexpr std::string_view input =
        "SELECT e.bucket AS \"event bucket\",COUNT(h.hid),? AS \"result marker\" "
        "FROM events e LEFT JOIN hits h ON e.target=h.target WHERE e.eid>=? "
        "GROUP BY e.bucket HAVING COUNT(h.hid)>=? ORDER BY e.bucket DESC NULLS LAST "
        "OFFSET ? ROWS FETCH NEXT ? ROWS ONLY";
    const std::array<Value, 5> include_empty{12, 1, 0, 0, 1};
    const std::array<Value, 5> only_matches{34, 1, 1, 0, 1};
    const auto first = take(db.query(input, include_empty));
    const auto second = take(db.query(input, only_matches));
    const std::vector<std::string> labels{"event bucket", "count(hid)", "result marker"};
    require(first.columns == labels && second.columns == labels, "scoped result labels stay in syntax order");
    rows_equal(first, {{12, 0, 12}});
    rows_equal(second, {{11, 6, 34}});
    rows_equal(take(db.query(input, include_empty)), {{12, 0, 12}});

    const auto failure = db.query("SELECT e.bucket FROM events e JOIN hits h ON e.target=h.target "
                                  "WHERE e.bad_filter>0 GROUP BY h.bad_group ORDER BY h.bad_sort "
                                  "FETCH FIRST 0 ROWS ONLY");
    require(!failure && failure.error().code == ErrorCode::invalid_argument &&
                failure.error().message == "unknown column: bad_filter",
            "scope resolution rejects the first filter error before grouping, ordering and paging");
}

/// Derived metadata binds before row evaluation, including when a final FETCH skips work.
void derived_operands(Database& db) {
    const std::array<Value, 3> parameters{42, 70, 71};
    const auto result =
        take(db.query("SELECT ? AS marker,d.*,e.eid FROM events e RIGHT JOIN "
                      "(SELECT hid,target FROM hits WHERE hid>=?) AS d(derived_id,target) USING(target) "
                      "WHERE d.derived_id<=? ORDER BY d.derived_id,e.eid",
                      parameters));
    require(result.columns == std::vector<std::string>{"marker", "derived_id", "target", "eid"},
            "derived column aliases must identify their projected slots");
    rows_equal(result, {{42, 70, 7, 1}, {42, 70, 7, 4}, {42, 70, 7, 5}, {42, 71, Value{}, Value{}}});

    const auto invalid =
        db.query("SELECT d.missing FROM events e JOIN (SELECT hid/0 AS target FROM hits) AS d USING(target)");
    require(!invalid && invalid.error().code == ErrorCode::invalid_argument &&
                invalid.error().message.find("unknown column") != std::string::npos,
            "outer binding errors must precede derived row errors");
    rows_equal(
        take(db.query("SELECT d.target FROM events e JOIN "
                      "(SELECT hid/0 AS target FROM hits) AS d USING(target) FETCH FIRST 0 ROWS ONLY")),
        {});
    const auto evaluated =
        db.query("SELECT d.target FROM events e JOIN (SELECT hid/0 AS target FROM hits) AS d USING(target)");
    require(!evaluated && evaluated.error().code == ErrorCode::invalid_argument &&
                evaluated.error().message == "invalid BIGINT division",
            "a demanded derived operand must propagate its first row error");
    rows_equal(take(db.query("SELECT COUNT(*) FROM hits")), {{3}});
}

void create_lateral_fixture(Database& db) {
    take(db.execute("CREATE TABLE parents(pid BIGINT PRIMARY KEY,k BIGINT)"));
    take(db.execute("CREATE TABLE children(cid BIGINT PRIMARY KEY,k BIGINT,score BIGINT)"));
    take(db.execute("CREATE TABLE seed(bias BIGINT)"));
    take(db.execute("CREATE TABLE empty_parent(pid BIGINT,k BIGINT)"));
    take(db.execute("INSERT INTO parents VALUES(1,10),(2,20),(3,NULL),(4,10)"));
    take(db.execute("INSERT INTO children VALUES(1,10,9),(2,10,2),(3,10,2),(4,20,7),(5,NULL,0)"));
    take(db.execute("INSERT INTO seed VALUES(100)"));
}

/// Each invocation runs its own relational clauses before applying its enclosing join condition.
void lateral_rows() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    create_lateral_fixture(db);

    const std::vector<std::vector<Value>> left_results{{1, 1},       {1, 2}, {1, 3}, {2, 4},
                                                       {3, Value{}}, {4, 1}, {4, 2}, {4, 3}};
    rows_equal(take(db.query("SELECT p.pid,d.cid FROM parents p LEFT JOIN LATERAL "
                             "(SELECT c.cid FROM children c WHERE c.k=p.k) d ON TRUE ORDER BY p.pid,d.cid")),
               left_results);
    rows_equal(take(db.query("SELECT p.pid,c.cid FROM parents p LEFT JOIN children c ON p.k=c.k "
                             "ORDER BY p.pid,c.cid")),
               left_results);
    rows_equal(take(db.query("SELECT p.pid,d.cid FROM parents p CROSS JOIN LATERAL "
                             "(SELECT c.cid FROM children c WHERE c.k=p.k) AS d ORDER BY p.pid,d.cid")),
               {{1, 1}, {1, 2}, {1, 3}, {2, 4}, {4, 1}, {4, 2}, {4, 3}});
    rows_equal(take(db.query("SELECT p.pid,d.cid FROM parents p LEFT JOIN LATERAL "
                             "(SELECT c.cid,c.score FROM children c WHERE c.k=p.k ORDER BY c.score,c.cid "
                             "OFFSET 1 ROW FETCH FIRST 1 ROW ONLY) AS d ON TRUE ORDER BY p.pid")),
               {{1, 3}, {2, Value{}}, {3, Value{}}, {4, 3}});
    rows_equal(
        take(db.query("SELECT p.pid,d.n FROM parents p JOIN LATERAL "
                      "(SELECT COUNT(*) AS n FROM children c WHERE c.k=p.k) d ON TRUE ORDER BY p.pid")),
        {{1, 3}, {2, 1}, {3, 0}, {4, 3}});
    rows_equal(take(db.query("SELECT p.pid,d.score,d.n,d.pos FROM parents p LEFT JOIN LATERAL "
                             "(SELECT c.score,COUNT(*) AS n,DENSE_RANK() OVER (ORDER BY c.score) AS pos "
                             "FROM children c WHERE c.k=p.k GROUP BY c.score) d ON TRUE "
                             "ORDER BY p.pid,d.pos")),
               {{1, 2, 2, 1},
                {1, 9, 1, 2},
                {2, 7, 1, 1},
                {3, Value{}, Value{}, Value{}},
                {4, 2, 2, 1},
                {4, 9, 1, 2}});
    rows_equal(take(db.query("SELECT p.pid,d.cid FROM parents p LEFT JOIN LATERAL "
                             "(SELECT c.cid FROM children c WHERE c.k=p.k) d ON d.cid=2 ORDER BY p.pid")),
               {{1, 2}, {2, Value{}}, {3, Value{}}, {4, 2}});
    rows_equal(
        take(db.query("SELECT p.pid,k,d.k FROM parents p LEFT JOIN LATERAL "
                      "(SELECT c.k FROM children c WHERE c.k=p.k AND c.cid=2) d USING(k) ORDER BY p.pid")),
        {{1, 10, 10}, {2, 20, Value{}}, {3, Value{}, Value{}}, {4, 10, 10}});

    constexpr std::string_view with_parameters =
        "SELECT ? AS stamp,p.pid,d.child_id FROM parents p CROSS JOIN LATERAL "
        "(SELECT c.cid FROM children c WHERE c.k=p.k AND c.cid>=?) AS d(child_id) "
        "WHERE p.pid>=? ORDER BY p.pid,d.child_id";
    const std::array<Value, 3> parameters{42, 2, 2};
    const auto result = take(db.query(with_parameters, parameters));
    require(result.columns == std::vector<std::string>{"stamp", "pid", "child_id"},
            "lateral projected labels and aliases should survive parameter capture");
    rows_equal(result, {{42, 2, 4}, {42, 4, 2}, {42, 4, 3}});
}

/// Replay the bound text predicate per frame and own both borrowed and computed result cells.
void lateral_text_rows() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE text_parents(pid BIGINT PRIMARY KEY,label TEXT)"));
    take(db.execute("CREATE TABLE text_children(cid BIGINT PRIMARY KEY,label TEXT)"));
    const auto alpha = "a" + std::string(129, 'x');
    const auto beta = "b" + std::string(128, 'y');
    const std::array<Value, 2> parents{alpha, beta};
    const std::array<Value, 4> children{alpha, std::string{"other"}, beta, alpha};
    take(db.execute("INSERT INTO text_parents VALUES(1,?),(2,?)", parents));
    take(db.execute("INSERT INTO text_children VALUES(1,NULL),(2,?),(3,?),(4,NULL),(5,?),(6,?)", children));

    rows_equal(take(db.query("SELECT p.pid,d.label,d.echo FROM text_parents p CROSS JOIN LATERAL "
                             "(SELECT c.label,CASE WHEN p.pid>0 THEN p.label END AS echo "
                             "FROM text_children c WHERE c.label SIMILAR TO '(a|b)%') d "
                             "ORDER BY p.pid,d.label")),
               {{1, alpha, alpha},
                {1, alpha, alpha},
                {1, beta, alpha},
                {2, alpha, beta},
                {2, alpha, beta},
                {2, beta, beta}});
    rows_equal(take(db.query("SELECT p.pid,d.label FROM text_parents p CROSS JOIN LATERAL "
                             "(SELECT DISTINCT c.label FROM text_children c WHERE c.label=p.label) d "
                             "ORDER BY p.pid")),
               {{1, alpha}, {2, beta}});
    rows_equal(take(db.query("SELECT p.pid,d.best FROM text_parents p CROSS JOIN LATERAL "
                             "(SELECT MIN(p.label) AS best FROM text_children c "
                             "WHERE c.label SIMILAR TO '(a|b)%') d ORDER BY p.pid")),
               {{1, alpha}, {2, beta}});
}

/// Verify which left rows are visible, their exact types and restoration of nested frames.
void lateral_scopes() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    create_lateral_fixture(db);
    rows_equal(
        take(db.query("SELECT p.pid,d.cost FROM parents p, (seed s CROSS JOIN LATERAL "
                      "(SELECT p.pid+s.bias AS cost FROM children c WHERE c.cid=1) d) ORDER BY p.pid")),
        {{1, 101}, {2, 102}, {3, 103}, {4, 104}});
    rows_equal(take(db.query("SELECT p.pid,d.cost FROM parents p LEFT JOIN LATERAL "
                             "(SELECT c.cid,t.cost FROM children c CROSS JOIN LATERAL "
                             "(SELECT c.score+p.pid AS cost FROM seed s) t WHERE c.k=p.k "
                             "ORDER BY c.cid FETCH FIRST ROW ONLY) d ON TRUE ORDER BY p.pid")),
               {{1, 10}, {2, 9}, {3, Value{}}, {4, 13}});
    rows_equal(take(db.query("SELECT p.pid,d.cid FROM parents p CROSS JOIN LATERAL "
                             "(SELECT p.cid FROM children p WHERE p.cid=1) d ORDER BY p.pid")),
               {{1, 1}, {2, 1}, {3, 1}, {4, 1}});
    rows_equal(take(db.query("SELECT p.pid,d.cid FROM empty_parent p RIGHT JOIN LATERAL "
                             "(SELECT c.cid FROM children c WHERE c.cid=1) d ON TRUE")),
               {{Value{}, 1}});

    take(db.execute("CREATE TABLE typed(id BIGINT,amount DECIMAL(18,3),label TEXT,flag BOOLEAN)"));
    take(db.execute("INSERT INTO typed VALUES(1,CAST('12.310' AS DECIMAL(18,3)),'owned',TRUE)"));
    const auto original = take(db.query("SELECT amount,label,flag FROM typed"));
    const auto captured = take(db.query("SELECT d.* FROM typed v CROSS JOIN LATERAL "
                                        "(SELECT v.amount,v.label,v.flag FROM seed s) AS d"));
    rows_equal(captured, {original.rows.front().values});
    require(captured.columns == original.columns, "captured column names should match the written names");
    rows_equal(take(db.query("SELECT p.pid,d.captured FROM parents p LEFT JOIN children c ON p.k=c.k "
                             "CROSS JOIN LATERAL (SELECT c.cid AS captured FROM seed s) d "
                             "WHERE p.pid=3")),
               {{3, Value{}}});
}

/// A dependent child join retires each row bag and leaves returned TEXT owned after database close.
void lateral_operand_ownership() {
    constexpr std::string_view sql =
        "SELECT p.pid,d.cid,d.label FROM parents p LEFT JOIN (seed s CROSS JOIN LATERAL "
        "(SELECT c.cid,? AS label FROM children c WHERE p.k=c.k) d) ON TRUE ORDER BY p.pid,d.cid";
    const std::string payload(96, 'x');
    const std::array<Value, 1> parameters{payload};
    const std::vector<std::vector<Value>> expected{{1, 1, payload}, {1, 2, payload},       {1, 3, payload},
                                                   {2, 4, payload}, {3, Value{}, Value{}}, {4, 1, payload},
                                                   {4, 2, payload}, {4, 3, payload}};
    const auto retained = [&] {
        auto db = take(Database::open(":memory:", {.max_workers = 1}));
        create_lateral_fixture(db);
        auto result = take(db.query(sql, parameters));
        const auto failure = db.query("SELECT p.pid,d.cost FROM parents p, (seed s CROSS JOIN LATERAL "
                                      "(SELECT s.bias/(4-p.pid) AS cost FROM children c WHERE c.cid=1) d)");
        require(!failure && failure.error().code == ErrorCode::invalid_argument &&
                    failure.error().message == "invalid BIGINT division",
                "the final lateral frame reports the reached projection failure");
        rows_equal(take(db.query(sql, parameters)), expected);
        return result;
    }();
    rows_equal(retained, expected);
}

/// Binding checks run on empty or final zero-FETCH input, while row errors need a reached invocation.
void lateral_rejections() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    create_lateral_fixture(db);
    for (auto sql : {"SELECT d.x FROM parents p CROSS JOIN children c CROSS JOIN LATERAL "
                     "(SELECT k AS x FROM seed) d",
                     "SELECT d.x FROM parents p CROSS JOIN LATERAL (SELECT p.pid AS x FROM children p) d",
                     "SELECT d.x FROM parents p CROSS JOIN (SELECT p.pid AS x FROM seed) d",
                     "SELECT d.x FROM parents p, (seed s JOIN LATERAL (SELECT p.pid AS x FROM seed) d "
                     "ON p.pid=d.x)",
                     "SELECT d.x FROM parents p CROSS JOIN LATERAL "
                     "(SELECT s.bias AS x FROM seed WHERE s.bias=t.bias) d CROSS JOIN seed t",
                     "SELECT d.x FROM empty_parent p CROSS JOIN LATERAL "
                     "(SELECT s.bias AS x FROM seed WHERE p.pid='invalid') d FETCH FIRST 0 ROWS ONLY"}) {
        const auto rejected = db.query(sql);
        require(!rejected && rejected.error().code == ErrorCode::invalid_argument,
                "lateral name and type errors must fail during binding");
    }
    for (auto sql : {"SELECT d.x FROM empty_parent p RIGHT JOIN LATERAL "
                     "(SELECT p.pid AS x FROM seed) d ON TRUE",
                     "SELECT d.x FROM empty_parent p FULL JOIN LATERAL "
                     "(SELECT p.pid AS x FROM seed) d ON TRUE"}) {
        const auto rejected = db.query(sql);
        require(!rejected, "a dependent right operand is illegal on a RIGHT or FULL join");
    }

    constexpr std::string_view invalid = "SELECT p.pid,d.x FROM parents p LEFT JOIN LATERAL "
                                         "(SELECT s.bias/(p.pid-p.pid) AS x FROM seed s) d ON FALSE";
    rows_equal(take(db.query(std::string(invalid) + " FETCH FIRST 0 ROWS ONLY")), {});
    rows_equal(take(db.query("SELECT p.pid,d.x FROM empty_parent p LEFT JOIN LATERAL "
                             "(SELECT s.bias/(p.pid-p.pid) AS x FROM seed s) d ON FALSE")),
               {});
    const auto reached = db.query(invalid);
    require(!reached && reached.error().code == ErrorCode::invalid_argument &&
                reached.error().message == "invalid BIGINT division",
            "an invoked lateral must evaluate its own projection before a false ON can discard it");

    auto private_reader = take(db.begin_transaction());
    take(private_reader.execute("INSERT INTO seed VALUES(200)"));
    const auto late =
        private_reader.query("SELECT p.pid,d.x FROM parents p CROSS JOIN LATERAL "
                             "(SELECT CASE WHEN p.pid=2 THEN s.bias/(p.pid-2) ELSE s.bias END AS x "
                             "FROM seed s) d");
    require(!late && late.error().code == ErrorCode::invalid_argument &&
                late.error().message == "invalid BIGINT division",
            "a later lateral invocation must report its first row failure");
    rows_equal(take(private_reader.query("SELECT COUNT(*) FROM seed")), {{2}});
    rows_equal(take(db.query("SELECT COUNT(*) FROM seed")), {{1}});
    private_reader.rollback();
}

/// Compare native fixed-width and consolidated inputs against the same independent bag.
void lateral_packed_keys() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE probes(pid BIGINT,k BIGINT)"));
    take(db.execute("CREATE TABLE packed_keys(k BIGINT NOT NULL,payload BIGINT NOT NULL)"));
    take(db.execute("CREATE TABLE packed_single(k BIGINT NOT NULL)"));
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    const std::array<Value, 7> keys{smallest, -6, 0, 6, 7, largest, Value{}};
    for (std::size_t index = 0; index < keys.size(); ++index) {
        const std::array<Value, 2> inputs{static_cast<std::int64_t>(index), keys[index]};
        take(db.execute("INSERT INTO probes VALUES(?,?)", inputs));
    }
    // The last three rows span an incomplete native block and carry both signed extremes.
    std::string insert = "INSERT INTO packed_keys VALUES ";
    std::string insert_single = "INSERT INTO packed_single VALUES ";
    std::vector<Value> inputs;
    std::vector<Value> single_inputs;
    for (std::int64_t row = 0; row < 131; ++row) {
        insert += row == 0 ? "(?,?)" : ",(?,?)";
        insert_single += row == 0 ? "(?)" : ",(?)";
        inputs.emplace_back(row == 129 ? smallest : row == 130 ? largest : row % 13 - 6);
        single_inputs.push_back(inputs.back());
        inputs.emplace_back(row);
    }
    take(db.execute(insert, inputs));
    take(db.execute(insert_single, single_inputs));

    std::vector<std::vector<Value>> expected;
    std::vector<std::vector<Value>> expected_keys;
    for (std::size_t index = 0; index < keys.size(); ++index) {
        const auto start = expected.size();
        for (std::size_t row = 0; row < inputs.size(); row += 2) {
            if (inputs[row] == keys[index]) {
                expected.push_back({static_cast<std::int64_t>(index), inputs[row + 1]});
                expected_keys.push_back({static_cast<std::int64_t>(index), inputs[row]});
            }
        }
        if (start == expected.size()) {
            expected.push_back({static_cast<std::int64_t>(index), Value{}});
            expected_keys.push_back({static_cast<std::int64_t>(index), Value{}});
        }
    }
    constexpr std::string_view query =
        "SELECT p.pid,d.payload FROM probes p LEFT JOIN LATERAL "
        "(SELECT r.payload FROM packed_keys r WHERE r.k=p.k) d ON TRUE ORDER BY p.pid,d.payload";
    constexpr std::string_view query_single =
        "SELECT p.pid,d.k FROM probes p LEFT JOIN LATERAL "
        "(SELECT r.k FROM packed_single r WHERE r.k=p.k) d ON TRUE ORDER BY p.pid,d.k";
    rows_equal(take(db.query(query)), expected);
    rows_equal(take(db.query(query_single)), expected_keys);
    success(db.consolidate());
    rows_equal(take(db.query(query)), expected);
    rows_equal(take(db.query(query_single)), expected_keys);
}

/// Verify every position and tail size without relying on packed storage to align its first row.
void lateral_packed_mask_parity() {
    using namespace glifistore::platform;
    alignas(16) std::array<std::int64_t, kPackedBigintMatchRows + 1> values;
    constexpr std::array<std::int64_t, 5> keys{std::numeric_limits<std::int64_t>::min(), -1, 0, 1,
                                               std::numeric_limits<std::int64_t>::max()};
    for (std::size_t offset = 0; offset < 2; ++offset) {
        for (std::size_t length = 0; length <= kPackedBigintMatchRows; ++length) {
            auto input = std::span(values).subspan(offset, length);
            for (const auto key : keys) {
                const auto verify = [&](std::uint64_t expected) {
                    require(packed_bigint_equal_mask(input, key) == expected &&
                                packed_bigint_equal_mask_scalar(input, key) == expected,
                            "the packed native and scalar masks must preserve each matching lane");
                };
                const auto other = key == 0 ? 1 : 0;
                std::ranges::fill(input, other);
                verify(0);
                for (std::size_t column = 0; column < length; ++column) {
                    input[column] = key;
                    verify(std::uint64_t{1} << column);
                    input[column] = other;
                }
                std::ranges::fill(input, key);
                const auto all = length == kPackedBigintMatchRows ? std::numeric_limits<std::uint64_t>::max()
                                                                  : (std::uint64_t{1} << length) - 1;
                verify(all);
            }
        }
    }
}

void insert_lateral_keys(Database& db, std::string_view table, std::span<const Value> keys) {
    constexpr std::size_t batch_limit = 128;
    for (std::size_t start = 0; start < keys.size(); start += batch_limit) {
        const auto batch = keys.subspan(start, std::min(keys.size() - start, batch_limit));
        std::string sql = "INSERT INTO " + std::string(table) + " VALUES(?)";
        for (std::size_t index = 1; index < batch.size(); ++index) {
            sql += ",(?)";
        }
        take(db.execute(sql, batch));
    }
}

/// A checked monotone sequence and its inverted permutation admit identical bags.
void lateral_packed_order() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE order_probes(k BIGINT NOT NULL)"));
    take(db.execute("CREATE TABLE ordered_keys(k BIGINT NOT NULL)"));
    take(db.execute("CREATE TABLE inverted_keys(k BIGINT NOT NULL)"));
    std::vector<Value> probes;
    for (std::int64_t row = 0; row < 20; ++row) {
        probes.emplace_back(row % 9 - 4);
    }
    insert_lateral_keys(db, "order_probes", probes);
    constexpr std::int64_t rows = 257;
    std::vector<Value> ordered;
    std::vector<Value> inverted;
    for (std::int64_t row = 0; row < rows; ++row) {
        ordered.emplace_back(row / 37 - 3);
        inverted.emplace_back((row * 17 % rows) / 37 - 3);
    }
    insert_lateral_keys(db, "ordered_keys", ordered);
    insert_lateral_keys(db, "inverted_keys", inverted);
    std::vector<std::vector<Value>> expected;
    for (const auto& probe : probes) {
        const auto start = expected.size();
        for (const auto& candidate : inverted) {
            if (probe == candidate) {
                expected.push_back({probe, candidate});
            }
        }
        if (start == expected.size()) {
            expected.push_back({probe, Value{}});
        }
    }
    for (std::string_view table : {"ordered_keys", "inverted_keys"}) {
        const auto sql = "SELECT p.k,d.k FROM order_probes p LEFT JOIN LATERAL (SELECT r.k FROM " +
                         std::string(table) + " r WHERE r.k=p.k) d ON TRUE";
        rows_equal(take(db.query(sql)), expected);
    }
}

/// A lookup charges each skipped candidate. A streaming FETCH stops at its decisive matching row.
void lateral_work_boundary() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE work_probes(k BIGINT NOT NULL)"));
    take(db.execute("CREATE TABLE work_keys(k BIGINT NOT NULL)"));
    constexpr std::size_t right_rows = 700;
    constexpr std::size_t work = 10'000'000;
    constexpr auto admitted_misses = (work - 1) / (right_rows * 3 + 1);
    std::vector<Value> keys(right_rows, std::int64_t{1});
    keys.front() = std::int64_t{0};
    const std::vector<Value> misses(admitted_misses, std::int64_t{-1});
    insert_lateral_keys(db, "work_keys", keys);
    insert_lateral_keys(db, "work_probes", misses);
    constexpr std::string_view scan =
        "SELECT COUNT(*) FROM work_probes p CROSS JOIN LATERAL (SELECT r.k FROM work_keys r WHERE r.k=p.k) d";
    rows_equal(take(db.query(scan)), {{0}});
    take(db.execute("INSERT INTO work_probes VALUES(-1)"));
    const auto rejected = db.query(scan);
    require(!rejected && rejected.error().code == ErrorCode::limit &&
                rejected.error().message == "statement exceeds 10 million execution steps",
            "one extra indexed miss must reach the ordinary shared work limit");

    take(db.execute("UPDATE work_probes SET k=0"));
    rows_equal(take(db.query("SELECT COUNT(*) FROM work_probes p CROSS JOIN LATERAL "
                             "(SELECT r.k FROM work_keys r WHERE r.k=p.k FETCH FIRST ROW ONLY) d")),
               {{static_cast<std::int64_t>(admitted_misses + 1)}});
    const auto early_error = db.query("SELECT COUNT(*) FROM work_probes p CROSS JOIN LATERAL "
                                      "(SELECT 1/r.k AS x FROM work_keys r WHERE r.k=p.k) d");
    require(!early_error && early_error.error().message == "invalid BIGINT division",
            "a reached projection failure must precede exhaustion in a later invocation");
}

/// Separate right results may fit individually while their joined output hits the common stage limit.
void lateral_output_limit() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE lateral_extent(v BIGINT NOT NULL)"));
    std::string insert = "INSERT INTO lateral_extent VALUES ";
    std::vector<Value> inputs;
    for (std::int64_t row = 0; row < 317; ++row) {
        insert += row == 0 ? "(?)" : ",(?)";
        inputs.emplace_back(row);
    }
    take(db.execute(insert, inputs));
    const auto rejected = db.query("SELECT COUNT(*) FROM lateral_extent l CROSS JOIN LATERAL "
                                   "(SELECT r.v FROM lateral_extent r WHERE l.v>=0) d");
    require(!rejected && rejected.error().code == ErrorCode::limit,
            "a lateral result must enforce the joined output limit across outer invocations");
    rows_equal(take(db.query("SELECT COUNT(*) FROM lateral_extent")), {{317}});
}

/// A joined or nested read ties the later writer to every observed table revision.
void conflict_after_read(Database& db, std::string_view read, std::string_view competing_write) {
    auto writer = take(db.begin_transaction());
    take(writer.execute("INSERT INTO markers VALUES(19)"));
    const auto original = take(writer.query(read));
    require(!original.rows.empty(), "read dependency fixture should find rows");
    take(db.execute(competing_write));
    const auto pinned = take(writer.query(read));
    require(original.rows.size() == pinned.rows.size(), "pinned relation cardinality changed");
    for (std::size_t row = 0; row < original.rows.size(); ++row) {
        require(original.rows[row].values == pinned.rows[row].values, "pinned relation values changed");
    }
    const auto committed = writer.commit();
    require(!committed && committed.error().code == ErrorCode::conflict, "missed multi-table conflict");
    const auto closed = writer.query("SELECT id FROM markers");
    require(!closed && closed.error().code == ErrorCode::closed, "conflict left transaction active");
    rows_equal(take(db.query("SELECT id FROM markers")), {});
}

void dependencies_and_rejected_reads(Database& db) {
    conflict_after_read(db,
                        "SELECT h.hid FROM events e JOIN hits h ON e.target=h.target "
                        "WHERE e.eid=1 ORDER BY hid",
                        "INSERT INTO hits VALUES(80,7)");
    conflict_after_read(db, "SELECT eid FROM events WHERE eid IN (SELECT choice FROM choices) ORDER BY eid",
                        "DELETE FROM choices WHERE choice=3");
    conflict_after_read(db,
                        "SELECT d.hid FROM events e JOIN "
                        "(SELECT m.hid,m.target FROM (SELECT hid,target FROM hits) AS m) AS d "
                        "USING(target) WHERE e.eid=1",
                        "INSERT INTO hits VALUES(81,7)");
    conflict_after_read(db,
                        "SELECT d.hid FROM events e LEFT JOIN LATERAL "
                        "(SELECT h.hid FROM hits h WHERE h.target=e.target) d ON TRUE "
                        "WHERE e.eid=1 ORDER BY d.hid",
                        "INSERT INTO hits VALUES(82,7)");

    auto private_reader = take(db.begin_transaction());
    take(private_reader.execute("INSERT INTO choices VALUES(3)"));
    constexpr std::string_view private_query =
        "SELECT eid FROM events WHERE eid=3 AND EXISTS (SELECT choice FROM choices WHERE choice=3)";
    rows_equal(take(private_reader.query(private_query)), {{3}});
    rows_equal(take(db.query(private_query)), {});
    const auto cardinality_error =
        private_reader.query("SELECT (SELECT choice FROM choices WHERE choice=2) FROM events WHERE eid=1");
    require(!cardinality_error && cardinality_error.error().code == ErrorCode::execution,
            "multirow scalar should fail during evaluation");
    rows_equal(take(private_reader.execute(private_query)), {{3}});
    private_reader.rollback();
    rows_equal(take(db.query(private_query)), {});

    for (const auto& reference : std::array<std::pair<std::string_view, std::string_view>, 4>{
             {{"SELECT e.eid FROM events e JOIN absent_join a ON e.eid=a.id",
               "CREATE TABLE absent_join(id BIGINT)"},
              {"SELECT eid FROM events WHERE EXISTS (SELECT id FROM absent_sub)",
               "CREATE TABLE absent_sub(id BIGINT)"},
              {"SELECT e.eid FROM events e LEFT JOIN (SELECT id FROM absent_derived) AS d ON e.eid=d.id "
               "FETCH FIRST 0 ROWS ONLY",
               "CREATE TABLE absent_derived(id BIGINT)"},
              {"SELECT e.eid FROM events e LEFT JOIN LATERAL "
               "(SELECT id FROM absent_lateral WHERE id=e.eid) AS d ON TRUE FETCH FIRST 0 ROWS ONLY",
               "CREATE TABLE absent_lateral(id BIGINT)"}}}) {
        auto writer = take(db.begin_transaction());
        take(writer.execute("INSERT INTO markers VALUES(21)"));
        const auto missing = writer.query(reference.first);
        require(!missing && missing.error().code == ErrorCode::invalid_argument,
                "missing source must fail binding");
        rows_equal(take(writer.query("SELECT id FROM markers")), {{21}});
        take(db.execute(reference.second));
        const auto conflict = writer.commit();
        require(!conflict && conflict.error().code == ErrorCode::conflict,
                "concurrent creation of an observed absent source must conflict");
        rows_equal(take(db.query("SELECT id FROM markers")), {});
    }
}

/// A rejected source retains the successfully observed prefix, including an absent name in slot 256.
void observation_limit() {
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE markers(id BIGINT)"));
    auto writer = take(db.begin_transaction());
    take(writer.execute("INSERT INTO markers VALUES(9)"));
    // The writer's table plus 254 absent names leave exactly one observation available.
    for (std::size_t index = 0; index < 254; ++index) {
        const auto missing = writer.query("SELECT id FROM absent_" + std::to_string(index));
        require(!missing && missing.error().code == ErrorCode::invalid_argument,
                "each admitted absent table should reach binding");
    }
    for (const auto query :
         {"SELECT markers.id FROM markers CROSS JOIN last_observed CROSS JOIN beyond_limit",
          "SELECT id FROM markers WHERE EXISTS (SELECT id FROM beyond_limit)"}) {
        const auto overflow = writer.query(query);
        require(!overflow && overflow.error().code == ErrorCode::limit &&
                    overflow.error().message == "transaction table observation limit exceeded",
                "joined and nested sources must enforce the transaction observation cap");
    }
    rows_equal(take(writer.query("SELECT id FROM markers")), {{9}});
    rows_equal(take(db.query("SELECT id FROM markers")), {});
    take(db.execute("CREATE TABLE last_observed(id BIGINT)"));
    const auto committed = writer.commit();
    require(!committed && committed.error().code == ErrorCode::conflict,
            "creating the final admitted name must conflict after the rejected query");
    rows_equal(take(db.query("SELECT id FROM markers")), {});
}

/// Two independent ordered ranges fit the statement budget by visiting only their bounded inputs.
void ordered_ranges_in_large_join() {
    glifistore::detail::CatalogState catalog;
    auto& table = catalog.tables["pairs"];
    table.columns = {{"id", glifistore::SqlType::bigint, true, false},
                     {"val", glifistore::SqlType::bigint, false, false}};
    table.delta = glifistore::detail::DeltaRows(glifistore::detail::DeltaRows::Format::bigints);
    constexpr std::int64_t count = 750'000;
    table.delta.reserve(count, 2);
    for (std::int64_t ordinal = 0; ordinal < count; ++ordinal) {
        auto cells = table.delta.append_bigints_row(2);
        cells[0] = 2 * ordinal;
        cells[1] = -ordinal;
    }
    glifistore::detail::record_ordered_memory_primary_key(table);
    const auto query = [&](std::string_view sql, std::span<const Value> parameters) {
        const auto syntax = take(glifistore::sql::parse(sql));
        return glifistore::detail::run_select(catalog, std::get<glifistore::sql::Select>(syntax), parameters);
    };
    constexpr std::string_view bounded =
        "SELECT a.id,b.val FROM (SELECT id FROM pairs WHERE id >= ? AND id < ?) a "
        "JOIN (SELECT id,val FROM pairs WHERE id >= ? AND id < ?) b ON a.id=b.id ORDER BY a.id";
    const std::array<Value, 4> endpoints{750'001, 750'007, 750'000, 750'005};
    rows_equal(take(query(bounded, endpoints)), {{750'002, -375'001}, {750'004, -375'002}});
    const std::array<Value, 4> reversed{750'007, 750'001, 750'000, 750'005};
    rows_equal(take(query(bounded, reversed)), {});

    constexpr std::string_view ordinary =
        "SELECT a.id,b.val FROM (SELECT id+0 AS id FROM pairs WHERE id >= ? AND id < ?) a "
        "JOIN (SELECT id,val+0 AS val FROM pairs WHERE id >= ? AND id < ?) b ON a.id=b.id ORDER BY a.id";
    const auto limited = query(ordinary, endpoints);
    require(!limited && limited.error().code == ErrorCode::limit,
            "computed operands retain ordinary shared work admission");
}

/// A paged single-table file exercises both aliases and the nested view after reopen.
void paged_self_join() {
    glifistore::test::ScratchDirectory scratch;
    const auto path = scratch.path() / "relational.gsdb";
    constexpr std::string_view query =
        "SELECT a.id AS left_id,b.id AS right_id FROM items a JOIN items b ON a.grp=b.grp "
        "WHERE a.id IN (SELECT id FROM items WHERE id<3) ORDER BY left_id,right_id";
    const std::vector<std::vector<Value>> expected{{1, 1}, {1, 2}, {2, 1}, {2, 2}};
    {
        auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE items(id BIGINT PRIMARY KEY,grp BIGINT) STORAGE ROW"));
        take(db.execute("INSERT INTO items VALUES(1,9),(2,9),(3,10)"));
        rows_equal(take(db.query(query)), expected);
    }
    {
        auto file = take(glifistore::storage::paged::File::open(path));
        require(!take(file->root_set()).catalog.is_null(), "self-join fixture publishes a V3 catalog");
    }
    auto reopened = take(Database::open(path));
    auto pinned = take(reopened.begin_transaction());
    take(reopened.execute("UPDATE items SET grp=11 WHERE id=2"));
    rows_equal(take(pinned.query(query)), expected);
    rows_equal(take(reopened.query(query)), {{1, 1}, {2, 2}});
    success(pinned.commit());
}
} // namespace

int main() try {
    relational_statement_dispatch();
    execution_error_ownership();
    auto db = take(Database::open(":memory:", {.max_workers = 2, .enable_parallel_queries = true}));
    create_fixture(db);
    combined_query(db);
    membership_comparison_laws(db);
    scalar_comparison_domains(db);
    grouping_name_admission(db);
    success(db.consolidate());
    combined_query(db);
    window_and_result_order();
    tuple_key_equivalence();
    joined_columns();
    scoped_select_preparation(db);
    derived_operands(db);
    lateral_rows();
    lateral_text_rows();
    lateral_scopes();
    lateral_operand_ownership();
    lateral_rejections();
    lateral_packed_keys();
    lateral_packed_mask_parity();
    lateral_packed_order();
    lateral_work_boundary();
    lateral_output_limit();
    dependencies_and_rejected_reads(db);
    observation_limit();
    ordered_ranges_in_large_join();
    paged_self_join();
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
