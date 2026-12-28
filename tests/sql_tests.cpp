// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "glifistore/sql/diagnostics.hpp"
#include "glifistore/sql/generated_grammar.hpp"
#include "glifistore/sql/lexer.hpp"
#include "glifistore/sql/parser.hpp"
#include "lexer/sql_quote_scan.hpp"
#include "lexer/sql_space_scan.hpp"
#include "lexer/tokenize.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {
/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Parses the statement and surfaces a rejected test fixture immediately.
glifistore::sql::Statement parse(std::string_view text) {
    auto result = glifistore::sql::parse(text);
    if (!result) {
        throw std::runtime_error("unexpected parse error: " + result.error().message);
    }
    return std::move(*result);
}

/// Requires the checked error code so a different failure does not satisfy the witness.
void rejects(std::string_view text, glifistore::ErrorCode code = glifistore::ErrorCode::syntax) {
    const auto result = glifistore::sql::parse(text);
    require(!result, "invalid SQL was accepted");
    require(result.error().code == code, "incorrect parser error code");
    const auto state = glifistore::sql::sqlstate(result.error().code);
    if (code == glifistore::ErrorCode::syntax) {
        require(state == "42601", "the syntax diagnostic keeps its SQLSTATE");
    } else if (code == glifistore::ErrorCode::unsupported) {
        require(state == "0A000", "explicit feature refusal is distinct from syntax");
    }
}

/// Walk token and syntax allocations through their public checked return paths.
void test_frontend_allocation_failures() {
    using glifistore::ErrorCode;
    static_assert(!glifistore::sql::sqlstate(ErrorCode::limit));
    static_assert(!glifistore::sql::sqlstate(ErrorCode::constraint));
    static_assert(!glifistore::sql::sqlstate(static_cast<ErrorCode>(255)));
    const auto first_complete_cut = [](const auto& invoke, const auto& complete) {
        for (std::size_t cut = 0; cut != 64; ++cut) {
            const auto result = [&] {
                const glifistore::test::AllocationFailure exhausted{cut};
                return invoke();
            }();
            if (complete(result)) {
                return cut;
            }
            require(!result && result.error().code == ErrorCode::limit && result.error().message.empty(),
                    "frontend allocation failure returns an empty checked diagnostic");
        }
        throw std::runtime_error("frontend allocation sweep did not complete");
    };
    constexpr std::string_view input = "SELECT id + 2, 'retained text exceeds the short string size' FROM t";
    const auto token_cut = first_complete_cut([&] { return glifistore::sql::tokenize(input); },
                                              [](const auto& result) { return result.has_value(); });
    const auto syntax_cut = first_complete_cut([&] { return glifistore::sql::parse(input); },
                                               [](const auto& result) { return result.has_value(); });
    require(token_cut > 0 && syntax_cut > token_cut, "the cut sweep reaches both token and syntax storage");
    std::size_t markers = 9;
    const auto source_cut = first_complete_cut(
        [&] { return glifistore::sql::parse_with_arity("INSERT INTO t SELECT ? FROM u", markers); },
        [&](const auto& result) {
            require(markers == (result ? 1U : 9U), "only a complete INSERT source publishes its arity");
            return result.has_value();
        });
    require(source_cut > 0, "the allocation sweep reaches the owned query source");

    constexpr std::string_view unterminated = "  /* unterminated";
    const auto lexical_error = [](const auto& result) {
        return !result && result.error().code == ErrorCode::syntax && result.error().offset == 2 &&
               result.error().message == "unterminated SQL comment";
    };
    const auto lexical_cut =
        first_complete_cut([&] { return glifistore::sql::tokenize(unterminated); }, lexical_error);
    require(first_complete_cut([&] { return glifistore::sql::parse(unterminated); }, lexical_error) ==
                lexical_cut,
            "forwarding a completed lexical diagnostic requires no extra allocation");

    constexpr std::string_view suffix = "SELECT id FROM t; SELECT id FROM t";
    const auto rejected_syntax = first_complete_cut(
        [&] { return glifistore::sql::parse(suffix); },
        [](const auto& result) {
            return !result && result.error().code == ErrorCode::syntax && result.error().offset == 18 &&
                   result.error().message == "only one SQL statement is accepted; unexpected trailing token";
        });
    require(rejected_syntax > 0, "syntax diagnostics survive allocation cuts");
    require(std::get<glifistore::sql::Select>(parse(input)).projections.size() == 2,
            "public parsing succeeds after previous allocation failures");
}

/// Checks that explicit NOT NULL agrees with PRIMARY KEY in either order.
void test_schema() {
    const auto statement =
        parse("/* header */ CREATE TABLE Clienti (Id BIGINT PRIMARY KEY, Nome VARCHAR(100) NOT NULL, "
              "attivo BOOLEAN, saldo DOUBLE) STORAGE HYBRID; -- trailing\n");
    const auto& table = std::get<glifistore::sql::CreateTable>(statement);
    require(table.table == "clienti" && table.columns.size() == 4, "schema identifier folding failed");
    require(table.columns[0].primary_key && !table.columns[0].nullable, "primary key contract failed");
    require(table.columns[1].max_length == 100 && !table.columns[1].nullable, "VARCHAR contract failed");
    require(table.storage == glifistore::StorageMode::hybrid, "storage mode lost");
    const auto quoted = parse("create table \"Select\" (\"A\"\"B\" integer) storage row");
    require(std::get<glifistore::sql::CreateTable>(quoted).columns[0].name == "A\"B",
            "quoted identifier failed");
    rejects("CREATE TABLE a (id BIGINT) STORAGE AUTO", glifistore::ErrorCode::unsupported);
    rejects("CREATE TABLE a (id INTERVAL DAY TO MONTH)");
    rejects("CREATE TABLE a (name VARCHAR(0))");
    rejects("CREATE TABLE a (name VARCHAR(1.5))");
    rejects("CREATE TABLE a (name VARCHAR(4294967296))");
    rejects("CREATE TABLE select (id BIGINT)");
    rejects("CREATE TABLE a (id BIGINT PRIMARY KEY NULL)");
    rejects("CREATE TABLE a (id BIGINT NULL PRIMARY KEY)");
    const auto constraints = parse("CREATE TABLE a (id BIGINT NOT NULL PRIMARY KEY, "
                                   "fallback BIGINT PRIMARY KEY NOT NULL, description TEXT NULL)");
    const auto& columns = std::get<glifistore::sql::CreateTable>(constraints).columns;
    require(columns[0].primary_key && !columns[0].nullable && columns[1].primary_key &&
                !columns[1].nullable && !columns[2].primary_key && columns[2].nullable,
            "explicit NOT NULL agrees with PRIMARY KEY in either order");
}

/// Checks that a table constraint binds forward names and retains ordered, non-null key components.
void test_table_primary_key() {
    using glifistore::ErrorCode;
    using glifistore::SqlType;
    using glifistore::sql::CreateTable;
    const auto composite =
        parse("CREATE TABLE examples (tenant VARCHAR(12), PRIMARY KEY (VERSION, tenant, \"Created\"), "
              "version BIGINT NOT NULL, \"Created\" DATE, active BOOLEAN NULL) STORAGE ROW");
    const auto& table = std::get<CreateTable>(composite);
    require(table.primary_key_columns == std::vector<std::size_t>{1, 0, 2} &&
                std::ranges::none_of(table.columns, &glifistore::Column::primary_key) &&
                table.columns[0].type == SqlType::text && table.columns[1].type == SqlType::bigint &&
                table.columns[2].type == SqlType::date &&
                std::ranges::none_of(std::span{table.columns}.first<3>(), &glifistore::Column::nullable) &&
                table.columns[3].nullable && table.storage == glifistore::StorageMode::row,
            "a composite key retains listed ordinals and makes only its components non-null");
    const auto unary = parse("CREATE TABLE unary (PRIMARY KEY (item), item DECIMAL(8,2))");
    const auto& lowered = std::get<CreateTable>(unary);
    require(lowered.primary_key_columns.empty() && lowered.columns.front().primary_key &&
                !lowered.columns.front().nullable,
            "a single table key component lowers to the existing column constraint");

    constexpr std::string_view duplicate = "CREATE TABLE t (id BIGINT, PRIMARY KEY (id, ID))";
    const auto repeated = glifistore::sql::parse(duplicate);
    require(!repeated && repeated.error().code == ErrorCode::syntax &&
                repeated.error().offset == duplicate.find("ID") &&
                repeated.error().message == "duplicate PRIMARY KEY column",
            "duplicate folded names identify the repeated key token");
    constexpr std::string_view competing = "CREATE TABLE t (z BIGINT, a TEXT, PRIMARY KEY (z, Z, a, A))";
    const auto first_duplicate = glifistore::sql::parse(competing);
    require(!first_duplicate && first_duplicate.error().code == ErrorCode::syntax &&
                first_duplicate.error().offset == competing.find("Z") &&
                first_duplicate.error().message == "duplicate PRIMARY KEY column",
            "duplicate diagnostics follow declaration order across names");
    std::string wide_competing(competing.substr(0, competing.size() - 2));
    for (std::size_t index = 0; index < 32; ++index) {
        wide_competing += ",c" + std::to_string(index);
    }
    wide_competing += "))";
    const auto wide_duplicate = glifistore::sql::parse(wide_competing);
    require(!wide_duplicate && wide_duplicate.error().code == ErrorCode::syntax &&
                wide_duplicate.error().offset == competing.find("Z") &&
                wide_duplicate.error().message == "duplicate PRIMARY KEY column",
            "a rejected wide key retains the earliest repeated name in its prefix");
    constexpr std::string_view unresolved = "CREATE TABLE t (id BIGINT, PRIMARY KEY (absent, missing))";
    const auto unknown = glifistore::sql::parse(unresolved);
    require(!unknown && unknown.error().code == ErrorCode::syntax &&
                unknown.error().offset == unresolved.find("absent") &&
                unknown.error().message == "unknown PRIMARY KEY column",
            "unknown name errors use primary-key reference order");
    constexpr std::string_view nullable = "CREATE TABLE t (PRIMARY KEY (b, a), a BIGINT, b TEXT NULL)";
    const auto explicit_null = glifistore::sql::parse(nullable);
    require(!explicit_null && explicit_null.error().code == ErrorCode::syntax &&
                explicit_null.error().offset == nullable.find("(b") + 1 &&
                explicit_null.error().message == "PRIMARY KEY cannot be nullable",
            "the table key rejects explicit NULL on a forward reference");

    rejects("CREATE TABLE t (id BIGINT, PRIMARY KEY ())");
    rejects("CREATE TABLE t (id BIGINT, PRIMARY KEY (t.id))");
    rejects("CREATE TABLE t (PRIMARY KEY (id))");
    rejects("CREATE TABLE t (id BIGINT, id TEXT, PRIMARY KEY (id))", ErrorCode::constraint);
    rejects("CREATE TABLE t (id BIGINT PRIMARY KEY, PRIMARY KEY (id))");
    rejects("CREATE TABLE t (PRIMARY KEY (id), id BIGINT PRIMARY KEY)");
    rejects("CREATE TABLE t (id BIGINT, PRIMARY KEY (id), PRIMARY KEY (id))");
}

/// Confirms the key-list limit before binding and the complete ordinal range at the bound.
void test_table_primary_key_limit() {
    constexpr std::size_t kColumns = 10'000;
    std::string sql = "CREATE TABLE broad (PRIMARY KEY (c9999";
    for (std::size_t index = 1; index < kColumns; ++index) {
        sql += ",c" + std::to_string(kColumns - index - 1);
    }
    const auto last_key = sql.size();
    sql += "),c0 BIGINT";
    for (std::size_t index = 1; index < kColumns; ++index) {
        sql += ",c" + std::to_string(index) + " BIGINT";
    }
    sql += ")";
    const auto admitted = parse(sql);
    const auto& ordinal = std::get<glifistore::sql::CreateTable>(admitted).primary_key_columns;
    require(ordinal.size() == kColumns && ordinal.front() == kColumns - 1 && ordinal.back() == 0,
            "the maximal table key retains its first and final declared component");
    sql.insert(last_key, ",extra");
    rejects(sql, glifistore::ErrorCode::limit);
}

/// Checks that typed temporal literals retain exact Gregorian and signed microsecond values.
void test_scalar_types() {
    using glifistore::Date;
    using glifistore::ErrorCode;
    using glifistore::SqlType;
    using glifistore::Timestamp;
    using namespace glifistore::sql;
    using Kind = Expression::Kind;
    const auto schema =
        parse("CREATE TABLE date (date DATE PRIMARY KEY, "
              "timestamp TIMESTAMP WITHOUT TIME ZONE, time TIMESTAMP, "
              "cast DECIMAL(18,2), zone DEC(7), decimal NUMERIC, precision DOUBLE PRECISION)");
    const auto& table = std::get<CreateTable>(schema);
    const auto& columns = table.columns;
    require(table.table == "date" && columns[0].name == "date" && columns[0].type == SqlType::date &&
                columns[0].primary_key && columns[1].type == SqlType::timestamp &&
                columns[2].type == SqlType::timestamp && columns[6].type == SqlType::real,
            "temporal and DOUBLE PRECISION schema types");
    require(columns[3].type == SqlType::decimal && columns[3].decimal_precision == 18 &&
                columns[3].decimal_scale == 2 && columns[4].type == SqlType::decimal &&
                columns[4].decimal_precision == 7 && columns[4].decimal_scale == 0 &&
                columns[5].type == SqlType::decimal && columns[5].decimal_precision == 18 &&
                columns[5].decimal_scale == 0,
            "decimal aliases, precision and defaults");

    const auto inserted = parse("INSERT INTO date VALUES (DATE '2000-02-29', "
                                "TIMESTAMP '1969-12-31 23:59:59.999999', CAST('1.25' AS DEC(4,2)), "
                                "CAST(? + 1 AS NUMERIC), 1.25)");
    const auto& values = std::get<Insert>(inserted).rows.front();
    require(std::get<Date>(values[0]->literal).days_since_epoch() == 11016 &&
                std::get<Timestamp>(values[1]->literal).microseconds_since_epoch() == -1,
            "typed temporal literals retain exact Gregorian and signed microsecond values");
    require(values[2]->kind == Kind::cast_decimal && values[2]->decimal_precision == 4 &&
                values[2]->decimal_scale == 2 && values[2]->children.size() == 1 &&
                std::get<std::string>(values[2]->children.front()->literal) == "1.25",
            "decimal cast owns its child and checked target parameters");
    require(values[3]->kind == Kind::cast_decimal && values[3]->decimal_precision == 18 &&
                values[3]->decimal_scale == 0 && values[3]->children.front()->kind == Kind::binary &&
                values[3]->children.front()->children.front()->parameter_index == 0 &&
                std::get<double>(values[4]->literal) == 1.25,
            "cast expression precedence and unadorned DOUBLE literals");

    const auto selected = parse("SELECT date, timestamp, decimal, cast, precision, zone FROM date");
    const auto& projections = std::get<Select>(selected).projections;
    require(std::ranges::all_of(projections, [](const Expr& item) { return item->kind == Kind::column; }),
            "bare type and cast tokens remain valid identifiers");

    rejects("CREATE TABLE a (x TIMESTAMP WITHOUT TIME)");
    rejects("CREATE TABLE a (x DECIMAL(0))");
    rejects("CREATE TABLE a (x NUMERIC(19))");
    rejects("CREATE TABLE a (x NUMERIC(4,5))");
    rejects("CREATE TABLE a (x NUMERIC(4,-1))");
    rejects("CREATE TABLE a (x NUMERIC(4,1e0))");
    rejects("SELECT DATE '1900-02-29' FROM a");
    rejects("SELECT DATE '2000-01-01''z' FROM a");
    rejects("SELECT TIMESTAMP '2000-01-01 24:00:00' FROM a");
    rejects("SELECT TIMESTAMP '2000-01-01 00:00:00.1234567' FROM a");
    rejects("SELECT TIMESTAMP '2000-01-01T00:00:00' FROM a");
    rejects("SELECT TIMESTAMP '2000-01-01 00:00:00Z' FROM a");
    rejects("SELECT CAST(1 AS DATE) FROM a", ErrorCode::unsupported);
    rejects("SELECT CAST(1 AS DECIMAL(18,19)) FROM a");
}

/// Checks that literal constraints retain exact coordinates and admit redundant digits.
void test_temporal_modifiers() {
    using glifistore::DayTimeInterval;
    using glifistore::IntervalField;
    using glifistore::IntervalQualifier;
    using glifistore::SqlType;
    using glifistore::YearMonthInterval;
    using namespace glifistore::sql;
    using enum IntervalField;

    const auto schema =
        parse("CREATE TABLE a (a TIME, b TIMESTAMP(6), c TIME(0) WITHOUT TIME ZONE, "
              "d TIME(1) WITH TIME ZONE, e TIMESTAMP(2) WITHOUT TIME ZONE, f TIMESTAMP(3) WITH TIME ZONE, "
              "g INTERVAL YEAR(4) TO MONTH, h INTERVAL YEAR(1), i INTERVAL HOUR(2) TO SECOND(4), "
              "j INTERVAL SECOND(19,5), k INTERVAL MINUTE, l INTERVAL DAY(9) TO SECOND(0))");
    const auto& columns = std::get<CreateTable>(schema).columns;
    require(
        columns[0].fractional_seconds_precision == 6 && columns[1].fractional_seconds_precision == 6 &&
            columns[2].fractional_seconds_precision == 0 && columns[3].fractional_seconds_precision == 1 &&
            columns[3].type == SqlType::time_with_zone && columns[4].fractional_seconds_precision == 2 &&
            columns[5].fractional_seconds_precision == 3 && columns[5].type == SqlType::timestamp_with_zone,
        "explicit and default fractional precision on all clock types");
    require(columns[6].interval_qualifier == IntervalQualifier{unspecified, unspecified, 4} &&
                columns[7].interval_qualifier == IntervalQualifier{year, year, 1} &&
                columns[8].interval_qualifier == IntervalQualifier{hour, second, 2} &&
                columns[8].fractional_seconds_precision == 4 &&
                columns[9].interval_qualifier == IntervalQualifier{second, second, 19} &&
                columns[9].fractional_seconds_precision == 5 &&
                columns[10].interval_qualifier == IntervalQualifier{minute, minute} &&
                columns[11].interval_qualifier == IntervalQualifier{unspecified, unspecified, 9} &&
                columns[11].fractional_seconds_precision == 0,
            "interval columns retain ordered fields and both precisions");

    const auto selected = parse("SELECT INTERVAL '00002-11' YEAR(1) TO MONTH, INTERVAL '99.12' SECOND(2,2), "
                                "INTERVAL '-1 01:00:00.123400' DAY(1) TO SECOND(4) FROM a");
    const auto& expressions = std::get<Select>(selected).projections;
    require(std::get<YearMonthInterval>(expressions[0]->literal).coordinate() == 35 &&
                std::get<DayTimeInterval>(expressions[1]->literal).coordinate() == 99'120'000 &&
                std::get<DayTimeInterval>(expressions[2]->literal).coordinate() == -90'000'123'400,
            "literal constraints retain exact coordinates and admit redundant digits");

    rejects("CREATE TABLE a (x TIME(7))");
    rejects("CREATE TABLE a (x TIMESTAMP(-1))");
    rejects("CREATE TABLE a (x TIME(3.0))");
    rejects("CREATE TABLE a (x TIME WITH TIME ZONE(5))");
    rejects("CREATE TABLE a (x INTERVAL YEAR(0) TO MONTH)");
    rejects("CREATE TABLE a (x INTERVAL YEAR TO MONTH(1))");
    rejects("CREATE TABLE a (x INTERVAL SECOND(20,0))");
    rejects("CREATE TABLE a (x INTERVAL HOUR(2,1) TO SECOND)");
    rejects("CREATE TABLE a (x INTERVAL HOUR TO SECOND(7))");
    rejects("SELECT INTERVAL '12' DAY(1) FROM a");
    rejects("SELECT INTERVAL '1:02.03' MINUTE TO SECOND(1) FROM a");
    rejects("SELECT INTERVAL '-123.00' SECOND(2,2) FROM a");
    rejects("SELECT INTERVAL '0.1' SECOND(1,0) FROM a");
}

/// Checks canonical interval bodies round trip through maximal SQL qualifiers.
void test_time_interval_and_round() {
    using glifistore::DayTimeInterval;
    using glifistore::SqlType;
    using glifistore::Time;
    using glifistore::TimestampWithZone;
    using glifistore::TimeWithZone;
    using glifistore::YearMonthInterval;
    using namespace glifistore::sql;
    using Kind = Expression::Kind;

    const auto schema = parse("CREATE TABLE interval (time TIME WITHOUT TIME ZONE, "
                              "with TIME WITH TIME ZONE PRIMARY KEY, "
                              "zone TIMESTAMP WITH TIME ZONE, "
                              "year INTERVAL YEAR TO MONTH, day INTERVAL DAY TO SECOND, round TIME)");
    const auto& columns = std::get<CreateTable>(schema).columns;
    require(columns[0].type == SqlType::time && columns[1].type == SqlType::time_with_zone &&
                columns[1].primary_key && columns[2].type == SqlType::timestamp_with_zone &&
                columns[3].type == SqlType::year_month_interval &&
                columns[4].type == SqlType::day_time_interval && columns[5].type == SqlType::time,
            "clock and interval schema types retain separate families and ordinary constraints");

    const auto selected = parse("SELECT TIME '23:59:59.999999', TIME '00:01:00+00:02', "
                                "TIMESTAMP '1970-01-01 00:00:00.000001+00:01', "
                                "ROUND(CAST(? AS DECIMAL(5,2)), 1 + ?), ROUND(CAST(? AS DECIMAL)), "
                                "interval - 1, with, year, month, day, hour, minute, second, to, round "
                                "FROM interval");
    const auto& columns_and_literals = std::get<Select>(selected).projections;
    require(std::get<Time>(columns_and_literals[0]->literal).coordinate() == 86'399'999'999 &&
                std::get<TimeWithZone>(columns_and_literals[1]->literal).coordinate() == 86'340'000'000 &&
                std::get<TimestampWithZone>(columns_and_literals[2]->literal).coordinate() == -59'999'999,
            "civil clock and zoned literals preserve exact microseconds across midnight");
    const auto& round = columns_and_literals[3];
    const auto& default_round = columns_and_literals[4];
    require(round->kind == Kind::round_decimal && round->children.size() == 2 &&
                round->children[0]->kind == Kind::cast_decimal &&
                round->children[0]->children.front()->parameter_index == 0 &&
                round->children[1]->kind == Kind::binary &&
                round->children[1]->children[1]->parameter_index == 1 &&
                default_round->kind == Kind::round_decimal && default_round->children.size() == 1 &&
                default_round->children[0]->children.front()->parameter_index == 2,
            "ROUND owns value and optional scale expressions in parameter encounter order");
    require(columns_and_literals[5]->kind == Kind::binary &&
                columns_and_literals[5]->children[0]->name == "interval" &&
                std::ranges::all_of(std::span(columns_and_literals).subspan(6),
                                    [](const Expr& item) { return item->kind == Kind::column; }),
            "new scalar and function keywords remain contextual");

    const auto intervals = parse("SELECT INTERVAL - '2-7' YEAR TO MONTH, INTERVAL '+12' MONTH, "
                                 "INTERVAL '1' YEAR, INTERVAL '2' DAY, INTERVAL '25' HOUR, "
                                 "INTERVAL '89' MINUTE, INTERVAL '-90.123456' SECOND, "
                                 "INTERVAL '3 02' DAY TO HOUR, INTERVAL '3 02:01' DAY TO MINUTE, "
                                 "INTERVAL '3 02:01:05.6' DAY TO SECOND, "
                                 "INTERVAL '1:02' HOUR TO MINUTE, INTERVAL '1:02:03.4' HOUR TO SECOND, "
                                 "INTERVAL + '65:02.03' MINUTE TO SECOND, "
                                 "INTERVAL '9223372036854775807' MONTH, "
                                 "INTERVAL '-9223372036854.775807' SECOND FROM interval");
    const auto& values = std::get<Select>(intervals).projections;
    require(std::get<YearMonthInterval>(values[0]->literal).coordinate() == -31 &&
                std::get<YearMonthInterval>(values[1]->literal).coordinate() == 12 &&
                std::get<YearMonthInterval>(values[2]->literal).coordinate() == 12 &&
                std::get<YearMonthInterval>(values[13]->literal).coordinate() ==
                    std::numeric_limits<std::int64_t>::max(),
            "year-month qualifiers admit exact signed total months");
    constexpr std::array<std::int64_t, 10> day_time_values{
        172'800'000'000, 90'000'000'000,  5'340'000'000, -90'123'456,   266'400'000'000,
        266'460'000'000, 266'465'600'000, 3'720'000'000, 3'723'400'000, 3'902'030'000};
    for (std::size_t index = 0; index < day_time_values.size(); ++index) {
        require(std::get<DayTimeInterval>(values[index + 3]->literal).coordinate() == day_time_values[index],
                "day-time qualifier produces an exact signed microsecond coordinate");
    }
    require(std::get<DayTimeInterval>(values[14]->literal).coordinate() ==
                -std::numeric_limits<std::int64_t>::max(),
            "negative day-time bound is admitted exactly");

    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    constexpr std::array<std::int64_t, 4> round_trip_coordinates{-maximum, -90'061'000'001, 0, maximum};
    for (const auto coordinate : round_trip_coordinates) {
        const auto months = YearMonthInterval::from_coordinate(coordinate);
        const auto duration = DayTimeInterval::from_coordinate(coordinate);
        require(months.has_value() && duration.has_value(), "interval coordinate must be admitted");
        const auto round_trip =
            parse("SELECT INTERVAL '" + months->to_string() + "' YEAR TO MONTH, INTERVAL '" +
                  duration->to_string() + "' DAY TO SECOND FROM interval");
        const auto& formatted = std::get<Select>(round_trip).projections;
        require(std::get<YearMonthInterval>(formatted[0]->literal) == *months &&
                    std::get<DayTimeInterval>(formatted[1]->literal) == *duration,
                "canonical interval bodies round trip through maximal SQL qualifiers");
    }

    rejects("CREATE TABLE a (x TIME WITH ZONE)");
    rejects("SELECT TIME '24:00:00' FROM a");
    rejects("SELECT TIME '00:00:00.0000001' FROM a");
    rejects("SELECT TIME '12:00:00+14:01' FROM a");
    rejects("SELECT TIME '12:00:00-05:60' FROM a");
    rejects("SELECT TIMESTAMP '0001-01-01 00:00:00+00:01' FROM a");
    rejects("SELECT TIMESTAMP '9999-12-31 23:59:59-00:01' FROM a");
    rejects("SELECT TIMESTAMP '2000-01-01T00:00:00+00:00' FROM a");
    rejects("SELECT INTERVAL '2' FROM a");
    rejects("SELECT INTERVAL - '-2' MONTH FROM a");
    rejects("SELECT INTERVAL '2-12' YEAR TO MONTH FROM a");
    rejects("SELECT INTERVAL '2-3' YEAR TO DAY FROM a");
    rejects("SELECT INTERVAL '2-3' MONTH TO YEAR FROM a");
    rejects("SELECT INTERVAL '2 24:00:00' DAY TO SECOND FROM a");
    rejects("SELECT INTERVAL '2:60' HOUR TO MINUTE FROM a");
    rejects("SELECT INTERVAL '2:60' MINUTE TO SECOND FROM a");
    rejects("SELECT INTERVAL '2:01.5' HOUR TO MINUTE FROM a");
    rejects("SELECT INTERVAL '2:01.0000001' MINUTE TO SECOND FROM a");
    rejects("SELECT INTERVAL '2:01.' MINUTE TO SECOND FROM a");
    rejects("SELECT INTERVAL '9223372036854775808' MONTH FROM a");
    rejects("SELECT INTERVAL '9223372036854.775808' SECOND FROM a");
    rejects("SELECT ROUND() FROM a");
    rejects("SELECT ROUND(a,) FROM a");
    rejects("SELECT ROUND(a,1,2) FROM a");
}

/// Checks that a multi-byte comparison symbol cannot start an expression.
void test_expressions() {
    const auto statement =
        parse("SELECT cliente, SUM(importo * 2 + 1) AS totale, COUNT(*) FROM fatture "
              "WHERE NOT importo <= ? AND cliente <> 2 OR importo IS NULL GROUP BY cliente");
    const auto& select = std::get<glifistore::sql::Select>(statement);
    require(select.projections.size() == 3 && select.aliases[1] == "totale", "projection metadata failed");
    const auto& arithmetic = select.projections[1]->children[0];
    require(arithmetic->name == "+" && arithmetic->children[0]->name == "*", "Pratt precedence failed");
    require(select.where->name == "or" && select.where->children[0]->name == "and",
            "boolean precedence failed");
    const auto& negation = select.where->children[0]->children[0];
    require(negation->name == "not" && negation->children[0]->name == "<=", "NOT precedence failed");
    require(select.where->children[1]->name == "is", "IS NULL lowering failed");
    require(select.group_by == std::vector<std::string>{"cliente"}, "GROUP BY failed");
    const auto parameters =
        parse("INSERT INTO a VALUES (?, ?), (?, 'Mario''s'), (-9223372036854775808, 1.5e2)");
    const auto& insert = std::get<glifistore::sql::Insert>(parameters);
    require(insert.rows[1][0]->parameter_index == 2, "parameter ordinal failed");
    require(std::get<std::string>(insert.rows[1][1]->literal) == "Mario's", "escaped literal failed");
    require(std::get<std::int64_t>(insert.rows[2][0]->literal) == std::numeric_limits<std::int64_t>::min(),
            "minimum BIGINT literal failed");
    require(std::get<double>(insert.rows[2][1]->literal) == 150.0, "exponent literal failed");
    rejects("INSERT INTO a VALUES (9223372036854775808)");
    rejects("INSERT INTO a VALUES (1e309)");
    rejects("INSERT INTO a VALUES (1e+)");
    rejects("SELECT id FROM a WHERE id =");
    rejects("SELECT id FROM a ORDER id");

    const auto comparison_prefix = glifistore::sql::parse("SELECT <> FROM a");
    require(!comparison_prefix && comparison_prefix.error().code == glifistore::ErrorCode::syntax &&
                comparison_prefix.error().offset == 7 &&
                comparison_prefix.error().message == "expected SQL expression",
            "a multi-byte comparison symbol cannot start an expression");
    const auto bare_aggregate = glifistore::sql::parse("SELECT CoUnT FROM a");
    require(!bare_aggregate && bare_aggregate.error().code == glifistore::ErrorCode::syntax &&
                bare_aggregate.error().offset == 13 && bare_aggregate.error().message == "expected '('",
            "a recognized aggregate still requires its opening delimiter");
}

/// Checks that comparison predicates bind inside NOT and the outer AND.
void test_comparison_predicates() {
    using glifistore::sql::Expression;
    using glifistore::sql::Select;
    const auto parsed = parse("SELECT between, symmetric, asymmetric, distinct FROM samples "
                              "WHERE NOT ? BETWEEN ? + 1 AND ? AND ? IS NOT DISTINCT FROM ?");
    const auto& query = std::get<Select>(parsed);
    require(query.projections[0]->name == "between" && query.projections[1]->name == "symmetric" &&
                query.projections[2]->name == "asymmetric" && query.projections[3]->name == "distinct",
            "predicate keywords remain contextual in identifier positions");
    const auto& conjunction = *query.where;
    require(conjunction.name == "and" && conjunction.children[0]->name == "not" &&
                conjunction.children[1]->name == "is not distinct from",
            "comparison predicates bind inside NOT and the outer AND");
    const auto& interval = *conjunction.children[0]->children[0];
    require(interval.kind == Expression::Kind::between && interval.children.size() == 3 &&
                interval.children[0]->parameter_index == 0 && interval.children[1]->name == "+" &&
                interval.children[1]->children[0]->parameter_index == 1 &&
                interval.children[2]->parameter_index == 2 &&
                conjunction.children[1]->children[0]->parameter_index == 3 &&
                conjunction.children[1]->children[1]->parameter_index == 4,
            "relational operands retain source order and the range delimiter stays inside the predicate");
    const auto modes = parse("SELECT a NOT BETWEEN SYMMETRIC b AND c, "
                             "a BETWEEN ASYMMETRIC b AND c, a BETWEEN (symmetric) AND asymmetric, "
                             "a IS DISTINCT FROM b, a IS NOT NULL FROM samples");
    const auto& projections = std::get<Select>(modes).projections;
    require(projections[0]->name == "not between symmetric" && projections[1]->name == "between" &&
                projections[2]->children[1]->name == "symmetric" &&
                projections[2]->children[2]->name == "asymmetric" &&
                projections[3]->name == "is distinct from" && projections[4]->name == "is not",
            "explicit modes, contextual bounds and existing null tests use the intended AST");
    rejects("SELECT a FROM samples WHERE a NOT BETWEEN b OR c");
    rejects("SELECT a FROM samples WHERE a BETWEEN SYMMETRIC b AND");
    rejects("SELECT a IS NOT DISTINCT b FROM samples");
    rejects("SELECT a IS DISTINCT FROM FROM samples");
}

/// Checks row constructors retain source order and use the existing predicate precedence.
void test_row_predicate_syntax() {
    using glifistore::sql::Expression;
    using glifistore::sql::Select;
    using Kind = Expression::Kind;
    const auto parsed = parse("SELECT (a + ?, b) < ROW(?, d), ROW(a, b) IS NOT NULL, "
                              "(a, b) IS DISTINCT FROM (?, ?), (a, b) NOT IN ((1, 2), ROW(3, 4)), "
                              "(a, b) BETWEEN SYMMETRIC (1, 2) AND ROW(3, 4), (a + b) FROM items "
                              "WHERE NOT (a, b) OVERLAPS ROW(?, ?) IS FALSE");
    const auto& query = std::get<Select>(parsed);
    const auto& comparison = *query.projections[0];
    require(comparison.kind == Kind::binary && comparison.name == "<" &&
                comparison.children[0]->kind == Kind::row_value &&
                comparison.children[0]->children.size() == 2 &&
                comparison.children[0]->children[0]->name == "+" &&
                comparison.children[0]->children[0]->children[1]->parameter_index == 0 &&
                comparison.children[1]->kind == Kind::row_value &&
                comparison.children[1]->children[0]->parameter_index == 1,
            "both row spellings own their scalar components and parameter order");
    require(query.projections[1]->name == "is not" &&
                query.projections[1]->children[0]->kind == Kind::row_value &&
                query.projections[2]->name == "is distinct from" &&
                query.projections[2]->children[1]->children[1]->parameter_index == 3 &&
                query.projections[3]->kind == Kind::in_list && query.projections[3]->name == "not in" &&
                query.projections[3]->children[2]->kind == Kind::row_value &&
                query.projections[4]->kind == Kind::between &&
                query.projections[4]->children[2]->kind == Kind::row_value &&
                query.projections[5]->kind == Kind::binary && query.projections[5]->name == "+",
            "row filters retain scalar predicate nodes and scalar parentheses keep their original shape");
    const auto& test = *query.where->children[0];
    const auto& period = *test.children[0];
    require(query.where->name == "not" && test.kind == Kind::truth_test && period.kind == Kind::overlaps &&
                period.children.size() == 2 && period.children[0]->children.size() == 2 &&
                period.children[1]->children[1]->parameter_index == 5,
            "OVERLAPS binds below scalar components and inside truth testing and NOT");

    const auto contextual = parse("SELECT DISTINCT overlaps, \"OVERLAPS\" FROM overlaps");
    const auto& columns = std::get<Select>(contextual);
    require(columns.distinct && columns.table == "overlaps" && columns.projections[0]->name == "overlaps" &&
                columns.projections[1]->name == "OVERLAPS",
            "OVERLAPS stays contextual in table and column positions");
    const auto simple_case = parse("SELECT CASE overlaps WHEN 1 THEN TRUE END FROM items");
    const auto& choice = *std::get<Select>(simple_case).projections[0];
    require(choice.kind == Kind::simple_case && choice.children[0]->name == "overlaps",
            "OVERLAPS remains a contextual column inside simple CASE");
    rejects("SELECT (a, b, c) OVERLAPS (a, b) FROM items");
    rejects("SELECT (a, b) OVERLAPS (a) FROM items");
    rejects("SELECT (a, b) OVERLAPS (a, b) = FALSE FROM items");
    rejects("SELECT (a, b,) = ROW(a, b) FROM items");
    rejects("SELECT ROW(a) IS NULL FROM items");
    rejects("SELECT (a, b) IN (1, 2) FROM items");

    constexpr auto generated =
        std::to_array<std::string_view>({"select", "(", "identifier", ",", "identifier", ")", "overlaps",
                                         "row", "(", "?", ",", "?", ")", "from", "identifier"});
    require(glifistore::sql::generated::recognize(generated),
            "generated grammar admits both row constructor spellings in OVERLAPS");

    std::string wide = "SELECT (0";
    for (std::size_t column = 1; column < 8189; ++column) {
        wide += ",0";
    }
    const auto admitted = parse(wide + ") IS NULL FROM items");
    require(std::get<Select>(admitted).projections[0]->children[0]->children.size() == 8189,
            "row constructors share the existing statement node budget");
    rejects(wide + ",0) IS NULL FROM items", glifistore::ErrorCode::limit);
}

/// Checks IN binds inside prefix NOT and outside its list element expressions.
void test_in_lists() {
    using glifistore::sql::Expression;
    using glifistore::sql::Select;
    const auto parsed = parse("SELECT in, ? NOT IN (1, ?, (1 = 1) IS TRUE) FROM t "
                              "WHERE NOT ? IN (4, ?) AND ? IN (3)");
    const auto& query = std::get<Select>(parsed);
    const auto& listed = *query.projections[1];
    require(query.projections[0]->name == "in" && listed.kind == Expression::Kind::in_list &&
                listed.name == "not in" && listed.children.size() == 4 &&
                listed.children[0]->parameter_index == 0 && listed.children[2]->parameter_index == 1 &&
                listed.children[3]->kind == Expression::Kind::truth_test,
            "IN is contextual and owns the search expression and list in parameter order");
    const auto& conjunction = *query.where;
    const auto& negated = *conjunction.children[0];
    const auto& membership = *negated.children[0];
    require(conjunction.name == "and" && negated.name == "not" && membership.name == "in" &&
                membership.children[0]->parameter_index == 2 &&
                membership.children[2]->parameter_index == 3 &&
                conjunction.children[1]->children[0]->parameter_index == 4,
            "IN binds inside prefix NOT and outside its list element expressions");
    rejects("SELECT id IN () FROM t");
    rejects("SELECT id IN (1,) FROM t");
    rejects("SELECT id FROM t WHERE id NOT IN");
    const auto nested = std::get<Select>(parse("SELECT ? FROM t WHERE id IN (SELECT ? FROM other)"));
    require(nested.subqueries.size() == 1 && nested.where->subquery == nested.subqueries.front() &&
                nested.where->subquery->projections.front()->parameter_index == 1,
            "membership owns the nested block and markers retain encounter order");
    rejects("SELECT id FROM t WHERE id IN (SELECT FROM other)");
    rejects("UPDATE t SET id = (SELECT id FROM other)", glifistore::ErrorCode::unsupported);
    std::string depth = "SELECT 1 FROM t";
    for (int level = 0; level < 4; ++level) {
        depth = "SELECT (" + depth + ") FROM t";
    }
    static_cast<void>(parse(depth));
    rejects("SELECT (" + depth + ") FROM t", glifistore::ErrorCode::limit);
    std::string tall = "1";
    for (int level = 1; level < 80; ++level) {
        tall += " + 1";
    }
    // Both expressions fit independently. Their left spines meet at the subquery.
    rejects("SELECT (SELECT " + tall + " FROM t) + " + tall + " FROM t", glifistore::ErrorCode::limit);
    std::string count = "SELECT (SELECT 1 FROM t)";
    for (int index = 1; index < 16; ++index) {
        count += ",(SELECT 1 FROM t)";
    }
    static_cast<void>(parse(count + " FROM t"));
    rejects(count + ",(SELECT 1 FROM t) FROM t", glifistore::ErrorCode::limit);
    rejects("SELECT id FROM t WHERE id IN ((1, 2))");

    constexpr std::size_t list_elements = 8190; // One predicate node and one search expression.
    std::string wide = "SELECT 0 IN (0";
    for (std::size_t index = 1; index < list_elements; ++index) {
        wide += ",0";
    }
    const auto largest = parse(wide + ") FROM t");
    require(std::get<Select>(largest).projections[0]->children.size() == list_elements + 1,
            "IN list accepts the existing statement node bound");
    rejects(wide + ",0) FROM t", glifistore::ErrorCode::limit);
}

/// Checks that UNKNOWN is contextual and a truth test sits inside conjunction.
void test_truth_predicates() {
    using glifistore::sql::Expression;
    using glifistore::sql::Select;
    const auto parsed = parse("SELECT unknown FROM samples WHERE a + 1 < ? * 2 IS NOT UNKNOWN "
                              "AND NOT a BETWEEN 1 AND 2 IS FALSE");
    const auto& query = std::get<Select>(parsed);
    require(query.projections[0]->name == "unknown" && query.where->name == "and",
            "UNKNOWN is contextual and a truth test sits inside conjunction");
    const auto& left = *query.where->children[0];
    const auto& right = *query.where->children[1];
    require(left.kind == Expression::Kind::truth_test && left.name == "is not" &&
                std::holds_alternative<std::monostate>(left.literal) && left.children.size() == 1 &&
                left.children[0]->name == "<" && left.children[0]->children[0]->name == "+" &&
                left.children[0]->children[1]->name == "*" && right.name == "not" &&
                right.children[0]->kind == Expression::Kind::truth_test &&
                !std::get<bool>(right.children[0]->literal) &&
                right.children[0]->children[0]->kind == Expression::Kind::between,
            "truth tests follow full comparisons and precede prefix NOT");
    const auto parentheses = parse("SELECT (a IS TRUE) IS NOT FALSE, a IS NULL IS FALSE FROM samples");
    const auto& projections = std::get<Select>(parentheses).projections;
    require(projections[0]->children[0]->kind == Expression::Kind::truth_test &&
                projections[1]->children[0]->kind == Expression::Kind::binary &&
                projections[1]->children[0]->children.size() == 2,
            "parentheses permit repeated tests and IS NULL keeps its ordinary AST");
    rejects("SELECT a IS TRUE IS FALSE FROM samples");
    rejects("SELECT a IS FALSE = TRUE FROM samples");
    constexpr std::array chains{
        std::pair{"SELECT 1=1=TRUE FROM samples", "=TRUE"},
        std::pair{"SELECT a IS NULL IS NULL FROM samples", "IS NULL FROM"},
        std::pair{"SELECT a BETWEEN 1 AND 2 LIKE 'a' FROM samples", "LIKE"},
        std::pair{"SELECT a IN (1) IS NULL FROM samples", "IS NULL"},
        std::pair{"SELECT a IS NULL + FROM samples", "+"},
        std::pair{"SELECT TRUE = NOT FALSE FROM samples", "NOT"},
        std::pair{"SELECT TRUE BETWEEN NOT FALSE AND TRUE FROM samples", "NOT"},
    };
    for (const auto& [text, prohibited] : chains) {
        const auto result = glifistore::sql::parse(text);
        require(!result && result.error().code == glifistore::ErrorCode::syntax &&
                    result.error().offset == std::string_view(text).find(prohibited),
                "an unparenthesized comparison ends before the first forbidden scalar operator");
    }
    const auto composed = parse("SELECT (1=1)=TRUE, (a IN (1)) IS NULL, a IN (1) IS TRUE, "
                                "a=1 AND a=2 OR a=3, TRUE = (NOT FALSE) FROM samples");
    const auto& operands = std::get<Select>(composed).projections;
    require(operands[0]->name == "=" && operands[0]->children[0]->name == "=" &&
                operands[1]->children[0]->kind == Expression::Kind::in_list &&
                operands[2]->kind == Expression::Kind::truth_test && operands[3]->name == "or" &&
                operands[4]->children[1]->kind == Expression::Kind::unary,
            "parentheses, truth tests and logical connectives compose independent comparisons");
}

/// Checks that CASE may reach the ordinary expression depth bound.
void test_case_expression() {
    using glifistore::sql::Expression;
    using glifistore::sql::Select;
    using Kind = Expression::Kind;
    const auto parsed = parse("SELECT CASE WHEN ? IS NULL THEN ? WHEN FALSE THEN CASE ? WHEN ? THEN ? END "
                              "ELSE ? END + ? FROM t");
    const auto& addition = *std::get<Select>(parsed).projections[0];
    const auto& searched = *addition.children[0];
    const auto& simple = *searched.children[3];
    require(addition.name == "+" && addition.children[1]->parameter_index == 6 &&
                searched.kind == Kind::searched_case && searched.children.size() == 5 &&
                searched.children[0]->children[0]->parameter_index == 0 &&
                searched.children[1]->parameter_index == 1 && searched.children[4]->parameter_index == 5 &&
                simple.kind == Kind::simple_case && simple.children.size() == 4 &&
                simple.children[0]->parameter_index == 2 && simple.children[1]->parameter_index == 3 &&
                simple.children[2]->parameter_index == 4 && simple.children[3]->kind == Kind::literal &&
                std::holds_alternative<std::monostate>(simple.children[3]->literal),
            "CASE owns nested arms, parameters in source order and an implicit NULL fallback");
    const auto contextual = parse("SELECT case, when, then, else, end, case * 2 FROM case");
    const auto& keywords = std::get<Select>(contextual).projections;
    require(keywords.size() == 6 && keywords[0]->name == "case" && keywords[1]->name == "when" &&
                keywords[2]->name == "then" && keywords[3]->name == "else" && keywords[4]->name == "end" &&
                keywords[5]->name == "*" && keywords[5]->children[0]->name == "case",
            "CASE words can remain names and preserve unambiguous arithmetic");
    const auto signed_operand = parse("SELECT CASE -n WHEN -1 THEN 2 END FROM t");
    require(std::get<Select>(signed_operand).projections.front()->kind == Kind::simple_case,
            "simple CASE accepts a signed operand");
    const auto booleans = parse("SELECT CASE NOT flag WHEN TRUE THEN 1 END, case NOT BETWEEN 1 AND 2 FROM t");
    const auto& boolean_forms = std::get<Select>(booleans).projections;
    require(boolean_forms[0]->kind == Kind::simple_case && boolean_forms[0]->children[0]->name == "not" &&
                boolean_forms[1]->kind == Kind::between && boolean_forms[1]->children[0]->name == "case",
            "simple CASE accepts prefix NOT and preserves a column named CASE before a negated predicate");
    const auto at_forms = parse("SELECT CASE at WHEN 1 THEN 2 END, CASE at + 1 WHEN 2 THEN 3 END, "
                                "case AT TIME ZONE 'UTC' FROM t");
    const auto& at = std::get<Select>(at_forms).projections;
    require(at[0]->kind == Kind::simple_case && at[0]->children[0]->kind == Kind::column &&
                at[0]->children[0]->name == "at" && at[1]->kind == Kind::simple_case &&
                at[1]->children[0]->name == "+" && at[1]->children[0]->children[0]->name == "at" &&
                at[2]->kind == Kind::at_time_zone && at[2]->name == "UTC" &&
                at[2]->children[0]->kind == Kind::column && at[2]->children[0]->name == "case",
            "AT can start the CASE operand or introduce a postfix conversion on a column named CASE");
    const auto nested_names = parse("SELECT CASE at WHEN 1 THEN CASE WHEN TRUE THEN case ELSE when END END "
                                    "FROM t");
    const auto& outer = *std::get<Select>(nested_names).projections[0];
    const auto& inner = *outer.children[2];
    require(outer.kind == Kind::simple_case && inner.kind == Kind::searched_case &&
                inner.children[1]->kind == Kind::column && inner.children[1]->name == "case" &&
                inner.children[2]->kind == Kind::column && inner.children[2]->name == "when",
            "nested simple and searched CASE preserve contextual column names in their arms");
    for (const std::string alias : {"in", "like", "between", "when", "end"}) {
        const auto suffix = ".id WHEN 1 THEN TRUE END FROM t AS " + alias;
        const auto query = parse("SELECT CASE " + alias + suffix);
        const auto quoted = parse("SELECT CASE \"" + alias + "\"" + suffix);
        const auto& simple_case = *std::get<Select>(query).projections[0];
        const auto& quoted_case = *std::get<Select>(quoted).projections[0];
        require(simple_case.kind == Kind::simple_case && simple_case.children.size() == 4 &&
                    quoted_case.kind == Kind::simple_case && quoted_case.children.size() == 4,
                "the period establishes a simple CASE with one arm");
        const auto& scope = *simple_case.children[0];
        const auto& quoted_scope = *quoted_case.children[0];
        require(scope.kind == Kind::column && scope.name == quoted_scope.name && scope.qualifier &&
                    quoted_scope.qualifier && *scope.qualifier == alias &&
                    *scope.qualifier == *quoted_scope.qualifier,
                "a qualifier disambiguates the CASE operand with or without quotes");
    }
    const auto predicates = parse("SELECT case IN (1), case LIKE 'a', case BETWEEN 1 AND 2 FROM t");
    const auto& tested = std::get<Select>(predicates).projections;
    require(tested[0]->kind == Kind::in_list && tested[1]->kind == Kind::like &&
                tested[2]->kind == Kind::between && tested[0]->children[0]->name == "case" &&
                tested[1]->children[0]->name == "case" && tested[2]->children[0]->name == "case",
            "actual predicates still accept a column named CASE");
    constexpr std::string_view reserved = "SELECT CASE FROM.t";
    const auto invalid_qualifier = glifistore::sql::parse(reserved);
    require(!invalid_qualifier && invalid_qualifier.error().code == glifistore::ErrorCode::syntax &&
                invalid_qualifier.error().offset == reserved.find('.'),
            "a reserved clause word retains its original diagnostic before a period");
    rejects("SELECT CASE n ELSE 2 END FROM t");
    rejects("SELECT CASE WHEN TRUE 2 END FROM t");
    rejects("SELECT CASE WHEN TRUE THEN 2 ELSE 3 ELSE 4 END FROM t");
    rejects("SELECT CASE WHEN TRUE THEN CASE WHEN TRUE THEN 2 END FROM t");
    rejects("SELECT CASE n WHEN 1, 2 THEN 3 END FROM t");

    std::string nested = "0";
    for (std::size_t depth = 1; depth < 128; ++depth) {
        nested = "CASE WHEN TRUE THEN " + nested + " END";
    }
    require(std::get<Select>(parse("SELECT " + nested + " FROM t")).projections[0]->kind ==
                Kind::searched_case,
            "CASE may reach the ordinary expression depth bound");
    rejects("SELECT CASE WHEN TRUE THEN " + nested + " END FROM t", glifistore::ErrorCode::limit);
}

/// Checks that LIKE words remain contextual and predicates bind inside NOT and AND.
void test_character_like() {
    using glifistore::sql::Expression;
    using glifistore::sql::Select;
    const auto parsed =
        parse("SELECT like, escape FROM patterns WHERE NOT subject LIKE ? ESCAPE ? AND other NOT LIKE ?");
    const auto& query = std::get<Select>(parsed);
    require(query.projections[0]->name == "like" && query.projections[1]->name == "escape" &&
                query.where->name == "and" && query.where->children[0]->name == "not",
            "LIKE words remain contextual and predicates bind inside NOT and AND");
    const auto& first = *query.where->children[0]->children[0];
    const auto& second = *query.where->children[1];
    require(first.kind == Expression::Kind::like && first.name == "like" && first.children.size() == 3 &&
                first.children[1]->parameter_index == 0 && first.children[2]->parameter_index == 1 &&
                second.kind == Expression::Kind::like && second.name == "not like" &&
                second.children.size() == 2 && second.children[1]->parameter_index == 2,
            "LIKE preserves the source order and arity of its operands");
    rejects("SELECT subject LIKE FROM patterns");
    rejects("SELECT subject NOT LIKE 'a%' ESCAPE FROM patterns");
    rejects("SELECT subject LIKE 'a%' ESCAPE '!' ESCAPE 'x' FROM patterns");
}

/// Checks that leading decimal zeroes preserve the exact BIGINT bounds.
void test_bigint_literal_boundaries() {
    using Kind = glifistore::sql::Expression::Kind;
    const auto statement = parse("INSERT INTO t VALUES (-0009223372036854775808, "
                                 "- /* sign */ 09223372036854775808, 09223372036854775807, "
                                 "-09223372036854775808.0, -09223372036854775808e0)");
    const auto& values = std::get<glifistore::sql::Insert>(statement).rows.front();
    require(std::get<std::int64_t>(values[0]->literal) == std::numeric_limits<std::int64_t>::min() &&
                std::get<std::int64_t>(values[1]->literal) == std::numeric_limits<std::int64_t>::min() &&
                std::get<std::int64_t>(values[2]->literal) == std::numeric_limits<std::int64_t>::max(),
            "leading decimal zeroes preserve the exact BIGINT bounds");
    require(values[3]->kind == Kind::unary && values[4]->kind == Kind::unary &&
                std::holds_alternative<double>(values[3]->children.front()->literal) &&
                std::holds_alternative<double>(values[4]->children.front()->literal),
            "decimal point and exponent preserve DOUBLE parsing");
    rejects("INSERT INTO t VALUES (09223372036854775808)");
    rejects("INSERT INTO t VALUES (+09223372036854775808)");
    rejects("INSERT INTO t VALUES (-09223372036854775809)");
    rejects("INSERT INTO t VALUES (-19223372036854775808)");
    const auto mixed = parse("INSERT INTO t VALUES (9223372036854775808e0, .5, 1.), (?), ('x', 7)");
    const auto& rows = std::get<glifistore::sql::Insert>(mixed).rows;
    require(rows.size() == 3 && rows[0].size() == 3 && rows[1].size() == 1 && rows[2].size() == 2 &&
                std::get<double>(rows[0][0]->literal) == 0x1p63 &&
                std::get<double>(rows[0][1]->literal) == 0.5 &&
                std::get<double>(rows[0][2]->literal) == 1.0 && rows[1][0]->kind == Kind::parameter &&
                rows[1][0]->parameter_index == 0 && std::get<std::string>(rows[2][0]->literal) == "x" &&
                std::get<std::int64_t>(rows[2][1]->literal) == 7,
            "numeric selection and reservations preserve every heterogeneous VALUES row");
}

/// Checks statement terminators, parameter positions and trailing-token rejection.
void test_statement_boundaries() {
    const auto updated = parse("UPDATE a SET x=x+1, y=? WHERE id=2");
    require(std::get<glifistore::sql::Update>(updated).assignments.size() == 2, "UPDATE failed");
    const auto removed = parse("DELETE FROM a WHERE id IS NOT NULL");
    require(std::get<glifistore::sql::Delete>(removed).where->name == "is not", "DELETE predicate failed");
    rejects("");
    rejects("SELECT * FROM a; DELETE FROM a");
    rejects("SELECT * FROM a garbage extra");
    rejects("SELECT 'unterminated FROM a");
    rejects("SELECT * FROM a /* open");
    rejects("SELECT @ FROM a");
    rejects(std::string(1024 * 1024 + 1, ' '), glifistore::ErrorCode::limit);
    std::string nested = "SELECT ";
    nested.append(140, '(');
    nested += '1';
    nested.append(140, ')');
    nested += " FROM a";
    rejects(nested, glifistore::ErrorCode::limit);
    const auto tokens = glifistore::sql::tokenize("SELECT id FROM a");
    require(tokens && tokens->at(1).offset == 7 && tokens->at(1).text == "id",
            "zero-copy lexer offsets failed");
}

/// Checks omitted mutation fields stay absent in the owning AST.
void test_mutation_ast_ownership() {
    using glifistore::sql::Delete;
    using glifistore::sql::Insert;
    using glifistore::sql::Update;
    using Kind = glifistore::sql::Expression::Kind;

    std::string sql = "INSERT INTO \"Stock Moves\" (\"A\"\"B\", ID) "
                      "VALUES (?, -?), (CAST('11.20' AS DECIMAL(4,2)), ?);";
    const auto inserted = parse(sql);
    sql.assign(sql.size(), 'x');
    const auto& insertion = std::get<Insert>(inserted);
    require(insertion.table == "Stock Moves" && insertion.columns == std::vector<std::string>{"A\"B", "id"} &&
                !insertion.query && insertion.rows.size() == 2 && insertion.rows[0].size() == 2 &&
                insertion.rows[1].size() == 2,
            "INSERT owns both named targets and every VALUES row after input mutation");
    const auto& signed_parameter = *insertion.rows[0][1];
    const auto& cast = *insertion.rows[1][0];
    require(insertion.rows[0][0]->parameter_index == 0 && signed_parameter.kind == Kind::unary &&
                signed_parameter.name == "-" && signed_parameter.children.front()->parameter_index == 1 &&
                cast.kind == Kind::cast_decimal && cast.decimal_precision == 4 && cast.decimal_scale == 2 &&
                std::get<std::string>(cast.children.front()->literal) == "11.20" &&
                insertion.rows[1][1]->parameter_index == 2,
            "INSERT retains unary binding, exact decimal text and marker ordinals across rows");

    const auto updated = parse("UPDATE \"Stock Moves\" SET \"A\"\"B\" = ROUND(?, ?), ID = id + ? "
                               "WHERE id IN (?, ?)");
    const auto& update = std::get<Update>(updated);
    const auto& round = *update.assignments[0].value;
    const auto& add = *update.assignments[1].value;
    require(update.table == insertion.table && update.assignments.size() == 2 &&
                update.assignments[0].column == insertion.columns[0] && round.kind == Kind::round_decimal &&
                round.children[0]->parameter_index == 0 && round.children[1]->parameter_index == 1 &&
                update.assignments[1].column == insertion.columns[1] && add.name == "+" &&
                add.children[0]->name == "id" && add.children[1]->parameter_index == 2 &&
                update.where->kind == Kind::in_list && update.where->children.size() == 3 &&
                update.where->children[1]->parameter_index == 3 &&
                update.where->children[2]->parameter_index == 4,
            "UPDATE keeps assignment order and numbers its WHERE parameters after SET");

    const auto removed = parse("DELETE FROM \"Stock Moves\" WHERE id NOT IN (?, NULL)");
    const auto& deletion = std::get<Delete>(removed);
    require(deletion.table == insertion.table && deletion.where->kind == Kind::in_list &&
                deletion.where->name == "not in" && deletion.where->children[0]->name == "id" &&
                deletion.where->children[1]->parameter_index == 0 &&
                std::holds_alternative<std::monostate>(deletion.where->children[2]->literal),
            "DELETE preserves target, negation, NULL and its independent parameter numbering");
    require(std::get<Insert>(parse("INSERT INTO t VALUES (1)")).columns.empty() &&
                !std::get<Update>(parse("UPDATE t SET id = 1")).where &&
                !std::get<Delete>(parse("DELETE FROM t")).where,
            "omitted mutation fields stay absent in the owning AST");
}

/// A query source shares SELECT parsing, ownership, marker order and nested block limits.
void test_insert_query_source() {
    using glifistore::sql::Insert;
    using glifistore::sql::parse_with_arity;
    std::size_t markers = 0;
    std::string input = "INSERT INTO Target(\"A?\", B) SELECT ?, '?' FROM \"Source\" /* ? */ "
                        "WHERE id IN (SELECT ? FROM refs) ORDER BY id OFFSET ? ROWS "
                        "FETCH FIRST ? ROWS ONLY;";
    const auto accepted = parse_with_arity(input, markers);
    input.assign(input.size(), 'x');
    require(accepted && markers == 4, "source markers exclude quoted text and comments");
    const auto& insertion = std::get<Insert>(*accepted);
    require(insertion.table == "target" && insertion.columns == std::vector<std::string>{"A?", "b"} &&
                insertion.rows.empty() && insertion.query && insertion.query->table == "Source",
            "INSERT retains its target and exactly one owned query source");
    const auto& block = *insertion.query;
    require(block.projections.size() == 2 && block.projections.front()->parameter_index == 0 &&
                std::get<std::string>(block.projections.back()->literal) == "?" &&
                block.subqueries.size() == 1 &&
                block.subqueries.front()->projections.front()->parameter_index == 1 && block.offset &&
                block.offset->parameter_index == 2 && block.fetch && block.fetch->parameter_index == 3,
            "one marker domain spans source projections, subqueries and pagination");
    const auto derived = std::get<Insert>(parse("INSERT INTO t SELECT d.* FROM (SELECT * FROM s) AS d"));
    require(derived.columns.empty() && derived.query && derived.query->from && derived.query->from->query &&
                derived.query->from->query->table == "s",
            "the ordinary derived SELECT source stays owned after statement release");
    const auto rejected = parse_with_arity("INSERT INTO t SELECT ? FROM s; SELECT ? FROM s", markers);
    require(!rejected && markers == 4, "trailing SQL leaves the preceding marker count intact");
    rejects("INSERT INTO t(a,) SELECT * FROM s");
    rejects("INSERT INTO t SELECT id");
    rejects("INSERT INTO t SELECT id FROM s VALUES (1)");
    rejects("INSERT INTO t VALUES (1) SELECT id FROM s");
    std::string source = "SELECT 1 FROM s";
    for (int level = 0; level < 4; ++level) {
        source = "SELECT (" + source + ") FROM s";
    }
    static_cast<void>(parse("INSERT INTO t " + source));
    rejects("INSERT INTO t SELECT (" + source + ") FROM s", glifistore::ErrorCode::limit);
}

/// A single-use name lowers to one ordinary, uncorrelated operand with no SQL replay.
void test_common_table_source() {
    using glifistore::ErrorCode;
    using glifistore::sql::Insert;
    using glifistore::sql::Select;
    using glifistore::sql::TableReference;
    std::size_t markers = 0;
    std::string input = "WITH Q(\"Key\",v) AS (SELECT id,? FROM base WHERE id>?) "
                        "SELECT ?,d.v FROM other o JOIN q AS d ON o.id=d.\"Key\" WHERE d.v=?";
    const auto parsed = glifistore::sql::parse_with_arity(input, markers);
    input.clear();
    require(parsed && markers == 4, "a query definition and its consumer share one positional domain");
    const auto& block = std::get<Select>(*parsed);
    require(block.from && block.from->kind == TableReference::Kind::joined && block.from->right &&
                block.from->left->table == "other" && block.projections.front()->parameter_index == 2 &&
                block.where->children.back()->parameter_index == 3,
            "FROM order and consumer ordinals survive lowering");
    const auto& source = *block.from->right;
    require(source.kind == TableReference::Kind::derived && source.alias == "d" && source.table.empty() &&
                source.column_aliases == std::vector<std::string>{"Key", "v"} && !source.lateral &&
                source.query && source.query->table == "base" &&
                source.query->projections.back()->parameter_index == 0 &&
                source.query->where->children.back()->parameter_index == 1,
            "the named operand owns the independent definition and aliases");
    const auto single = std::get<Select>(parse("WITH \"Q\" AS (SELECT * FROM q) SELECT \"Q\".* FROM \"Q\""));
    require(single.table.empty() && single.from && single.from->alias == "Q" && single.from->query &&
                single.from->query->table == "q",
            "an exact quoted name survives compact source selection");
    const auto insert =
        std::get<Insert>(parse("INSERT INTO dst(k) WITH q AS (SELECT id FROM src) SELECT d.k FROM q d(k)"));
    require(insert.query && insert.query->from && insert.query->from->alias == "d" &&
                insert.query->from->column_aliases == std::vector<std::string>{"k"},
            "INSERT retains the same single-use source and the reference column list");
    for (const auto text :
         {"WITH RECURSIVE q AS (SELECT * FROM s) SELECT * FROM q",
          "WITH q AS (SELECT * FROM q) SELECT * FROM q", "WITH q AS (SELECT * FROM t) SELECT * FROM s",
          "WITH q AS (SELECT * FROM s) SELECT * FROM q a CROSS JOIN q b",
          "WITH q AS (SELECT * FROM s) SELECT * FROM (SELECT * FROM q) AS t",
          "WITH q AS (SELECT * FROM s) SELECT * FROM q WHERE EXISTS (SELECT * FROM q)",
          "WITH q AS (SELECT * FROM s), r AS (SELECT * FROM z) SELECT * FROM q",
          "WITH q AS (SELECT * FROM s), Q AS (SELECT * FROM z) SELECT * FROM q",
          "WITH q AS (SELECT * FROM r), r AS (SELECT * FROM t) SELECT * FROM q,r",
          "WITH q AS (SELECT id FROM s WHERE id IN (SELECT id FROM r)), "
          "r AS (SELECT * FROM t) SELECT * FROM q,r",
          "WITH q AS (SELECT * FROM s), r AS (SELECT * FROM q) SELECT * FROM r,q",
          "WITH q AS (SELECT * FROM s), r AS (SELECT * FROM s WHERE EXISTS (SELECT * FROM q)) "
          "SELECT * FROM r",
          "WITH q AS (SELECT * FROM s) SELECT * FROM q UNION ALL SELECT * FROM q",
          "WITH q AS (SELECT * FROM s) SELECT * FROM t UNION ALL SELECT * FROM t",
          "WITH q AS (SELECT * FROM s) SELECT * FROM q ORDER BY id UNION ALL SELECT * FROM b",
          "WITH q(k) AS (SELECT id FROM s) SELECT * FROM q AS d(n)"}) {
        rejects(text, ErrorCode::unsupported);
    }
    const auto renamed = std::get<Select>(parse("WITH q AS (SELECT id FROM s) SELECT d.k FROM q AS d(k)"));
    require(renamed.from && renamed.from->alias == "d" &&
                renamed.from->column_aliases == std::vector<std::string>{"k"},
            "a written correlation name admits a use-site column list with AS");
    for (const std::string_view text :
         {"WITH q AS (SELECT id FROM s) SELECT q.k FROM q(k)",
          "WITH q(n) AS (SELECT id FROM s) SELECT q.k FROM q(k)",
          "WITH q AS (SELECT id FROM s), r AS (SELECT k FROM q(k)) SELECT * FROM r"}) {
        const auto result = glifistore::sql::parse(text);
        require(!result && result.error().code == ErrorCode::syntax &&
                    result.error().offset == text.find("(k)"),
                "a default qualifier never supplies a written alias for an operand column list");
    }
    rejects("WITH q() AS (SELECT * FROM s) SELECT * FROM q");
    rejects("WITH q AS (SELECT * FROM s) SELECT * FROM q; DELETE FROM s");
    std::string nested = "SELECT 1 FROM s";
    for (int level = 0; level < 3; ++level) {
        nested = "SELECT (" + nested + ") FROM s";
    }
    static_cast<void>(parse("WITH q AS (" + nested + ") SELECT * FROM q"));
    rejects("WITH q AS (SELECT (" + nested + ") FROM s) SELECT * FROM q", ErrorCode::limit);
}

/// A nested declaration is recognized before interpreting WITH as a contextual relation name.
void test_nested_common_table_boundary() {
    using glifistore::ErrorCode;
    for (const std::string_view text :
         {"SELECT * FROM (WITH q AS (SELECT * FROM s) SELECT * FROM q) AS t",
          "SELECT * FROM (WITH q(k) AS (SELECT * FROM s) SELECT * FROM q) AS t",
          "SELECT * FROM (WITH RECURSIVE q AS (SELECT * FROM q) SELECT * FROM q) AS t",
          "SELECT * FROM (WITH RECURSIVE left(k,v) AS (SELECT * FROM s) SELECT * FROM left) AS t",
          "SELECT * FROM (WITH right AS (SELECT * FROM s) SELECT * FROM right) AS t",
          "SELECT * FROM (WITH recursive(a) AS (SELECT * FROM s) SELECT * FROM recursive) AS t",
          "SELECT * FROM (WITH \"join\"(\"x\",y) AS (SELECT * FROM s) SELECT * FROM \"join\") AS t",
          "SELECT * FROM src RIGHT JOIN (WITH full AS (SELECT * FROM s) SELECT * FROM full) t ON TRUE"}) {
        const auto result = glifistore::sql::parse(text);
        require(!result && result.error().code == ErrorCode::unsupported &&
                    result.error().offset == text.find("WITH") &&
                    result.error().message == "nested WITH is unsupported",
                text);
    }
    for (const auto text : {"SELECT * FROM (with x(k) CROSS JOIN other AS y)",
                            "SELECT * FROM (src AS with INNER JOIN t ON with.id=t.id)",
                            "SELECT * FROM (with AS left(k) INNER JOIN src s ON left.k=s.id)",
                            "SELECT * FROM (with recursive(k) CROSS JOIN src s)",
                            "SELECT * FROM (\"with\" AS d CROSS JOIN s)"}) {
        static_cast<void>(parse(text));
    }
    for (const auto text : {"SELECT * FROM (with", "SELECT * FROM (with recursive", "SELECT * FROM (with x(",
                            "SELECT * FROM (with x(k,", "SELECT * FROM (with x(k) AS",
                            "SELECT * FROM (with x(k,) CROSS JOIN s)"}) {
        rejects(text);
    }
}

/// Definitions are consumed once in tree order while parameters retain lexical ordinals.
void test_common_table_list() {
    using glifistore::ErrorCode;
    using glifistore::sql::Insert;
    using glifistore::sql::parse_with_arity;
    std::size_t markers = 0;
    std::string input = "INSERT INTO dst WITH a(k,v) AS (SELECT id,? FROM src WHERE id>?), "
                        "b(k,v) AS (SELECT p.k,? FROM a p), c AS (SELECT ?,value FROM t) "
                        "SELECT ?,value FROM c UNION ALL SELECT k,? FROM b";
    const auto parsed = parse_with_arity(input, markers);
    input.clear();
    require(parsed && markers == 6, "markers span definitions and root consumers in lexical order");
    const auto& left = std::get<Insert>(*parsed).query;
    require(left && left->from && left->from->alias == "c" && left->from->query &&
                left->from->query->projections.front()->parameter_index == 3 &&
                left->projections.front()->parameter_index == 4 && left->union_all,
            "an earlier branch can consume the final declaration");
    const auto& right = *left->union_all;
    require(right.from && right.from->alias == "b" && right.from->query &&
                right.from->column_aliases == std::vector<std::string>{"k", "v"} &&
                right.projections.back()->parameter_index == 5,
            "an unconsumed predecessor is visible to the second branch");
    const auto& body = *right.from->query;
    require(body.from && body.from->alias == "p" && body.from->query && !body.from->lateral &&
                body.from->column_aliases == std::vector<std::string>{"k", "v"} &&
                body.projections.back()->parameter_index == 2 &&
                body.from->query->projections.back()->parameter_index == 0 &&
                body.from->query->where->children.back()->parameter_index == 1,
            "a qualified producer retains one predecessor, its columns and its own private marker scope");
    static_cast<void>(parse("WITH q AS (SELECT r.id FROM src r), r AS (SELECT * FROM t) SELECT * FROM q,r"));
    static_cast<void>(parse("WITH q AS (SELECT * FROM s) SELECT * FROM t UNION ALL SELECT * FROM q"));
    std::string chain = "WITH q1 AS (SELECT id FROM s)";
    for (int level = 2; level <= 4; ++level) {
        chain +=
            ", q" + std::to_string(level) + " AS (SELECT p.id FROM q" + std::to_string(level - 1) + " p)";
    }
    static_cast<void>(parse(chain + " SELECT * FROM q4"));
    rejects(chain + ", q5 AS (SELECT * FROM q4) SELECT * FROM q5", ErrorCode::limit);
    rejects("WITH a AS (SELECT (SELECT (SELECT (SELECT 1 FROM t) FROM t) FROM t) FROM s), "
            "b AS (SELECT * FROM a) SELECT * FROM b",
            ErrorCode::limit);
    std::string definitions = "WITH ";
    std::string sources;
    for (int index = 0; index < 16; ++index) {
        const auto name = "q" + std::to_string(index);
        if (index != 0) {
            definitions += ", ";
            sources += ", ";
        }
        definitions += name + " AS (SELECT * FROM src)";
        sources += name;
    }
    static_cast<void>(parse(definitions + " SELECT * FROM " + sources));
    for (const auto suffix : {",", ", more(", ", more(x,)", ", more AS", ", more(x) AS", ", more(x) ("}) {
        rejects(definitions + suffix);
    }
    rejects(definitions + ", Q0 AS (SELECT * FROM t)", ErrorCode::unsupported);
    rejects(definitions + ", src AS (SELECT * FROM t)", ErrorCode::unsupported);
    const auto overflow = definitions + ", more(k) AS (SELECT 1 FROM t)";
    const auto denied = glifistore::sql::parse(overflow);
    require(!denied && denied.error().code == ErrorCode::limit &&
                denied.error().offset == overflow.rfind("SELECT"),
            "the first excess definition reaches the shared limit at its body after a complete header");
    rejects(definitions + ", more AS (SELECT * FROM src) SELECT * FROM " + sources + ", more",
            ErrorCode::limit);
    rejects(definitions + " SELECT * FROM " + sources + " UNION ALL SELECT (SELECT 1 FROM t) FROM u",
            ErrorCode::limit);
}

/// Two root operands keep private scopes, one marker order and one nested-block budget.
void test_union_all_source() {
    using glifistore::ErrorCode;
    using glifistore::sql::Insert;
    using glifistore::sql::parse_with_arity;
    using glifistore::sql::Select;
    std::size_t markers = 0;
    std::string input = "SELECT ? AS x FROM a WHERE id=? UNION ALL "
                        "SELECT DISTINCT ? AS y FROM b WHERE id IN (SELECT ? FROM c);";
    const auto parsed = parse_with_arity(input, markers);
    input.assign(input.size(), '?');
    require(parsed && markers == 4, "one marker counter spans both ordered input blocks");
    const auto& left = std::get<Select>(*parsed);
    require(left.table == "a" && left.aliases.front() == "x" && !left.distinct && left.union_all &&
                left.projections.front()->parameter_index == 0 &&
                left.where->children.back()->parameter_index == 1,
            "the ordinary SELECT retains the left scope and owns a second operand");
    const auto& right = *left.union_all;
    require(right.table == "b" && right.aliases.front() == "y" && right.distinct && !right.union_all &&
                right.projections.front()->parameter_index == 2 && right.subqueries.size() == 1 &&
                right.subqueries.front()->projections.front()->parameter_index == 3,
            "the second operand preserves its aliases, quantifier and scalar dependencies");
    const auto mutation = std::get<Insert>(parse("INSERT INTO t SELECT * FROM a UNION ALL SELECT * FROM b"));
    require(mutation.query && mutation.query->union_all && mutation.query->union_all->table == "b",
            "INSERT keeps a complete union source");
    const auto names = std::get<Select>(parse("SELECT union FROM union"));
    require(names.table == "union" && !names.union_all, "ordinary identifiers retain the name union");
    const auto failed = parse_with_arity("SELECT ? FROM a UNION ALL SELECT ?", markers);
    require(!failed && markers == 4, "a rejected second operand cannot publish its partial arity");
    for (const auto text :
         {"SELECT * FROM a UNION SELECT * FROM b", "SELECT * FROM a UNION DISTINCT SELECT * FROM b",
          "SELECT * FROM a UNION ALL SELECT * FROM b UNION ALL SELECT * FROM c",
          "SELECT * FROM a ORDER BY id UNION ALL SELECT * FROM b",
          "SELECT * FROM a UNION ALL SELECT * FROM b OFFSET 1 ROW",
          "SELECT * FROM a UNION ALL SELECT * FROM b FETCH FIRST ROW ONLY",
          "SELECT * FROM (SELECT * FROM a UNION ALL SELECT * FROM b) AS d"}) {
        rejects(text, ErrorCode::unsupported);
    }
    std::string block = "SELECT (SELECT ? FROM s)";
    for (int index = 1; index < 8; ++index) {
        block += ", (SELECT ? FROM s)";
    }
    const auto complete = parse_with_arity(block + " FROM a UNION ALL " + block + " FROM b", markers);
    require(complete && markers == 16, "both branches fit the shared nested block budget exactly");
    rejects(block + " FROM a UNION ALL " + block + ", (SELECT ? FROM s) FROM b", ErrorCode::limit);
}

/// Checks that an exact 1 MiB statement admits a comment through EOF.
void test_statement_diagnostic_order() {
    using glifistore::ErrorCode;
    using glifistore::sql::tokenize;

    struct Rejection {
        std::string_view sql;
        std::string_view token;
        std::string_view message;
        ErrorCode code = ErrorCode::syntax;
    };

    constexpr std::array cases{
        Rejection{"CREATE TABLE t(x JSON)", "JSON", "unsupported SQL type", ErrorCode::unsupported},
        Rejection{"CREATE TABLE t(x INT NULL NOT NULL)", "NOT", "duplicate nullability clause"},
        Rejection{"INSERT INTO t(a,) VALUES (1)", ") VALUES", "expected identifier"},
        Rejection{"INSERT INTO t VALUES (1,)", ")", "expected SQL expression"},
        Rejection{"UPDATE t SET a 1 WHERE b =", "1", "expected '='"},
        Rejection{"DELETE t WHERE id = 1", "t", "expected 'from'"},
        Rejection{"DELETE FROM t WHERE", "", "expected SQL expression"},
        Rejection{"DELETE FROM t;;", ";", "only one SQL statement is accepted"},
        Rejection{"SELECT FROM t WHERE @", "@", "invalid SQL character"},
        Rejection{"UPDATE t SET = 1e+", "1e+", "missing numeric exponent"},
        Rejection{"DELETE t /*", "/*", "unterminated SQL comment"},
        Rejection{"SELECT v IS NOT", "", "expected 'null'"},
        Rejection{"SELECT v < ANY (ARRAY", "(", "expected 'from'"},
        Rejection{"SELECT CASE NOT SIMILAR", "", "expected 'when'"},
        Rejection{"SELECT source.", "", "expected identifier"},
        Rejection{"SELECT a FROM t JOIN LATERAL", "", "expected 'on'"},
    };
    for (const auto& test : cases) {
        const auto result = glifistore::sql::parse(test.sql);
        require(!result && result.error().code == test.code &&
                    result.error().offset == test.sql.rfind(test.token) &&
                    result.error().message.starts_with(test.message),
                test.sql);
    }

    constexpr std::size_t kSqlBytes = 1024 * 1024;
    std::string full = "SELECT id FROM t --";
    full.resize(kSqlBytes, 'x');
    const auto tokens = tokenize(full);
    require(tokens && tokens->size() == 5 && tokens->back().offset == kSqlBytes &&
                std::holds_alternative<glifistore::sql::Select>(parse(full)),
            "an exact 1 MiB statement admits a comment through EOF");
    full.front() = '@';
    full.push_back('x');
    const auto rejected = glifistore::sql::parse(full);
    require(!rejected && rejected.error().code == ErrorCode::limit && rejected.error().offset == 0 &&
                rejected.error().message == "SQL exceeds 1 MiB limit",
            "oversized SQL is rejected before the first invalid lexeme");
}

/// Checks one statement node budget counts independent projections, predicates and implicit FETCH.
void test_statement_expression_budget() {
    using glifistore::ErrorCode;
    using glifistore::sql::Select;
    constexpr std::size_t kMaximumExpressions = 8192;
    constexpr std::size_t kProjectionCount = kMaximumExpressions - 4;
    constexpr std::string_view kClauses = " FROM t WHERE ? HAVING ? OFFSET ? ROWS FETCH NEXT ROW ONLY";
    std::string sql = "SELECT ?";
    for (std::size_t index = 1; index < kProjectionCount; ++index) {
        sql += ",?";
    }
    const auto admitted = parse(sql + std::string{kClauses});
    const auto& select = std::get<Select>(admitted);
    require(select.projections.size() == kProjectionCount &&
                select.projections.back()->parameter_index == kProjectionCount - 1 &&
                select.where->parameter_index == kProjectionCount &&
                select.having->parameter_index == kProjectionCount + 1 &&
                select.offset->parameter_index == kProjectionCount + 2 &&
                std::get<std::int64_t>(select.fetch->literal) == 1,
            "one statement node budget counts independent projections, predicates and implicit FETCH");
    sql += ",?";
    sql += kClauses;
    const auto rejected = glifistore::sql::parse(sql);
    require(!rejected && rejected.error().code == ErrorCode::limit &&
                rejected.error().offset == sql.rfind("ROW ONLY") &&
                rejected.error().message == "SQL exceeds 8192 expression nodes",
            "synthetic FETCH is the first excessive node and reports its source position");
}

/// Checks that parser admits exactly 128 left-associated expression levels.
void test_expression_tree_height() {
    std::string expression = "1";
    for (std::size_t term = 1; term < 128; ++term) {
        expression += " + 1";
    }
    const auto admitted = parse("SELECT " + expression + " FROM t");
    auto node = std::get<glifistore::sql::Select>(admitted).projections.front();
    std::size_t levels = 1;
    while (node->kind == glifistore::sql::Expression::Kind::binary) {
        node = node->children.front();
        ++levels;
    }
    require(levels == 128, "parser admits exactly 128 left-associated expression levels");
    rejects("SELECT " + expression + " + 1 FROM t", glifistore::ErrorCode::limit);
    rejects("SELECT 1 + (" + expression + ") FROM t", glifistore::ErrorCode::limit);
    rejects("SELECT - (" + expression + ") FROM t", glifistore::ErrorCode::limit);
    rejects("SELECT SUM(" + expression + ") FROM t", glifistore::ErrorCode::limit);
    rejects("SELECT CAST(" + expression + " AS DECIMAL) FROM t", glifistore::ErrorCode::limit);
    rejects("SELECT " + expression + " IS NULL FROM t", glifistore::ErrorCode::limit);
}

/// Check infix spellings, precedence and the first diagnostic after a matched prefix.
void test_infix_token_admission() {
    using glifistore::ErrorCode;
    using glifistore::sql::Expression;
    using glifistore::sql::Select;
    for (const std::string_view operation : {"=", "!=", "<>", "<", "<=", ">", ">=", "+", "-", "*", "/"}) {
        const auto statement = parse("SELECT id " + std::string(operation) + " ? FROM t");
        const auto& expression = *std::get<Select>(statement).projections.front();
        require(expression.kind == Expression::Kind::binary && expression.name == operation &&
                    expression.children[0]->name == "id" &&
                    expression.children[1]->kind == Expression::Kind::parameter &&
                    expression.children[1]->parameter_index == 0,
                "symbolic infix operator owns its exact spelling and operands");
    }
    for (const std::string_view operation : {"=", "!=", "<>", "<", "<=", ">", ">="}) {
        for (const std::string_view quantifier : {"ANY", "SOME", "ALL"}) {
            const auto predicate =
                "SELECT ? " + std::string(operation) + " " + std::string(quantifier) + "(ARRAY[?, ?])";
            const auto statement = parse(predicate + " FROM t");
            const auto& expression = *std::get<Select>(statement).projections.front();
            const auto kind = quantifier == "ALL" ? Expression::Kind::array_all : Expression::Kind::array_any;
            require(expression.kind == kind && expression.name == operation &&
                        expression.children.size() == 3 && expression.children[0]->parameter_index == 0 &&
                        expression.children[1]->parameter_index == 1 &&
                        expression.children[2]->parameter_index == 2,
                    "quantified comparison retains exact spelling and parameter order");

            const auto chained = glifistore::sql::parse(predicate + " = ? FROM t");
            require(!chained && chained.error().code == ErrorCode::syntax &&
                        chained.error().offset == predicate.size() + 1 &&
                        chained.error().message ==
                            "a comparison result requires parentheses before another scalar operator",
                    "quantified comparison rejects chaining at the next operator");
        }
    }
    const auto quoted = parse("SELECT \"Or\" FROM t WhErE \"Or\" iS nOt nUlL AnD id > 0 oR id = 1");
    const auto& selection = std::get<Select>(quoted);
    require(selection.projections.front()->name == "Or" && selection.where->name == "or" &&
                selection.where->children.front()->name == "and" &&
                selection.where->children.front()->children.front()->name == "is not",
            "mixed-case keyword operators retain canonical spelling, precedence and quoted names");

    const auto compounded = parse("SELECT DISTINCT like AS pattern, ? NoT SiMiLaR To ? EsCaPe ?, "
                                  "? NoT BeTwEeN ? AnD ?, ? NoT In (?) FROM t");
    const auto& query = std::get<Select>(compounded);
    require(query.distinct && query.projections[0]->name == "like" && query.aliases[0] == "pattern" &&
                query.projections[1]->kind == Expression::Kind::like &&
                query.projections[1]->name == "not similar to" &&
                query.projections[1]->children[2]->parameter_index == 2 &&
                query.projections[2]->kind == Expression::Kind::between &&
                query.projections[2]->name == "not between" &&
                query.projections[2]->children[2]->parameter_index == 5 &&
                query.projections[3]->kind == Expression::Kind::in_list &&
                query.projections[3]->name == "not in" &&
                query.projections[3]->children[1]->parameter_index == 7,
            "compound operators preserve quantifier lookahead, spelling and source parameter order");
    const auto contextual = parse("SELECT DISTINCT LIKE 'x' FROM t");
    const auto& predicate = std::get<Select>(contextual);
    require(!predicate.distinct && predicate.projections.front()->kind == Expression::Kind::like &&
                predicate.projections.front()->children.front()->name == "distinct",
            "a LIKE operand preserves DISTINCT as the left column");

    struct InfixDiagnostic {
        std::string_view input;
        std::string_view unexpected;
        std::string_view message;
    };

    constexpr auto broken = std::to_array<InfixDiagnostic>({
        {"SELECT a NOT SIMILAR", "NOT", "expected 'from'"},
        {"SELECT a NOT SIMILAR TO", {}, "expected SQL expression"},
        {"SELECT a NOT BETWEEN ?", {}, "expected 'and'"},
        {"SELECT a NOT IN", {}, "expected '('"},
        {"SELECT a IS NOT", {}, "expected 'null'"},
        {"SELECT a = ? NOT SIMILAR TO ? FROM t", "NOT",
         "a comparison result requires parentheses before another scalar operator"},
    });
    for (const auto& witness : broken) {
        const auto rejected = glifistore::sql::parse(witness.input);
        const auto offset =
            witness.unexpected.empty() ? witness.input.size() : witness.input.find(witness.unexpected);
        require(!rejected && rejected.error().code == ErrorCode::syntax &&
                    rejected.error().offset == offset && rejected.error().message == witness.message,
                "infix rejects at the first unconsumed operator or missing operand");
    }

    std::string prefix = "INSERT INTO t VALUES (";
    prefix.append(127, '+');
    prefix += "1 ";
    for (const char quote : {'\'', '"'}) {
        const auto result = glifistore::sql::parse(prefix + quote + std::string(64 * 1024, 'x') + quote);
        require(!result && result.error().code == ErrorCode::syntax &&
                    result.error().offset == prefix.size() && result.error().message == "expected ')'",
                "a long nonoperator retains its exact diagnostic after every Pratt return");
    }
    const auto unquoted = glifistore::sql::parse(prefix + std::string(64 * 1024, 'x'));
    require(!unquoted && unquoted.error().code == ErrorCode::syntax &&
                unquoted.error().offset == prefix.size() && unquoted.error().message == "expected ')'",
            "a long unquoted nonoperator also leaves Pratt at the same token");
}

/// Compares native quote discovery with the scalar condition at buffer boundaries.
void test_quote_scan() {
    using glifistore::platform::find_sql_quote;
    using glifistore::platform::find_sql_quote_scalar;
    constexpr std::size_t kBlockBytes = 16;
    for (const char quote : {'\'', '"'}) {
        const char other_quote = quote == '\'' ? '"' : '\'';
        require(find_sql_quote({}, quote) == 0, "empty quote scan");
        for (std::size_t alignment = 0; alignment < kBlockBytes; ++alignment) {
            for (std::size_t length = 1; length <= 9 * kBlockBytes; ++length) {
                // The range ends at the allocation boundary for sanitizer builds.
                auto bytes = std::make_unique<char[]>(alignment + length);
                auto* begin = bytes.get() + alignment;
                std::fill_n(begin, length, other_quote);
                const std::string_view input(begin, length);
                require(find_sql_quote(input, quote) == length &&
                            find_sql_quote_scalar(input, quote) == length,
                        "absent quote scan");
                begin[length - 1] = quote;
                for (std::size_t first = 0; first < length; ++first) {
                    begin[first] = quote;
                    require(find_sql_quote(input, quote) == first &&
                                find_sql_quote_scalar(input, quote) == first,
                            "first quote across alignment, lane and tail");
                    begin[first] = other_quote;
                }
            }
        }
    }
}

/// Checks whitespace scan consumes exact-end tails.
void test_ascii_whitespace_scan() {
    using glifistore::platform::sql_ascii_space_prefix;
    constexpr std::string_view kWhitespace = " \t\n\v\f\r";
    constexpr std::size_t kWidth = 16;
    constexpr std::size_t kLength = 3 * kWidth + 7;
    require(sql_ascii_space_prefix({}) == 0, "empty whitespace scan");
    for (std::size_t alignment = 0; alignment < kWidth; ++alignment) {
        auto bytes = std::make_unique_for_overwrite<char[]>(alignment + kLength);
        auto* begin = bytes.get() + alignment;
        const std::string_view input(begin, kLength);
        for (std::size_t offset = 0; offset < kLength; ++offset) {
            begin[offset] = kWhitespace[offset % kWhitespace.size()];
        }
        for (std::size_t tail = 0; tail <= kLength; ++tail) {
            require(sql_ascii_space_prefix(input.substr(kLength - tail)) == tail,
                    "whitespace scan consumes exact-end tails");
        }
        for (std::size_t lane = 0; lane < kWidth; ++lane) {
            const auto offset = kWidth + lane;
            const auto saved = begin[offset];
            for (unsigned byte = 0; byte <= std::numeric_limits<std::uint8_t>::max(); ++byte) {
                begin[offset] = static_cast<char>(byte);
                const auto expected =
                    kWhitespace.find(begin[offset]) == std::string_view::npos ? offset : kLength;
                require(sql_ascii_space_prefix(input) == expected,
                        "every byte agrees with the ASCII whitespace class in every lane");
            }
            begin[offset] = saved;
        }
        for (const char stop : {'\0', '@'}) {
            begin[kLength - 1] = stop;
            require(sql_ascii_space_prefix(input) == kLength - 1,
                    "the last byte can terminate the scalar remainder");
        }
    }

    using glifistore::sql::tokenize;
    using glifistore::sql::TokenKind;
    std::string sql = "SELECT\n  ";
    for (std::size_t run = 0; run < 12; ++run) {
        sql += kWhitespace;
    }
    const auto offset = sql.size();
    sql += "id";
    sql.append(48, ' ');
    for (const auto tokenize_route : {tokenize, glifistore::sql::detail::tokenize_scalar_quotes}) {
        const auto tokens = tokenize_route(sql);
        require(tokens && tokens->size() == 3 && tokens->at(1).kind == TokenKind::identifier &&
                    tokens->at(1).text == "id" && tokens->at(1).text.data() == sql.data() + offset &&
                    tokens->at(1).offset == offset && tokens->back().kind == TokenKind::end &&
                    tokens->back().offset == sql.size(),
                "mixed whitespace preserves tokens, borrow and end offset");
    }
    sql[offset] = '\0';
    const auto invalid = tokenize(sql);
    require(!invalid && invalid.error().code == glifistore::ErrorCode::syntax &&
                invalid.error().offset == offset,
            "a nonwhitespace byte after a long prefix retains its diagnostic offset");

    constexpr std::size_t kTokenCap = 65'536;
    std::string capped(kTokenCap, '?');
    {
        const auto full = tokenize(capped);
        require(full && full->size() == kTokenCap + 1, "token limit admits an exact final token");
    }
    capped.append(64, ' ');
    const auto rejected = tokenize(capped);
    require(!rejected && rejected.error().code == glifistore::ErrorCode::limit &&
                rejected.error().offset == kTokenCap,
            "the token cap precedes scanning whitespace after the last admitted token");
}

/// Checks selected and reference quote tokens agree.
void test_quoted_tokens() {
    using glifistore::sql::tokenize;
    using glifistore::sql::TokenKind;
    using glifistore::sql::detail::tokenize_scalar_quotes;
    constexpr std::string_view prefix = "SELECT ";
    constexpr std::string_view suffix = " FROM t";
    for (const char quote : {'\'', '"'}) {
        const auto kind = quote == '\'' ? TokenKind::string : TokenKind::quoted_identifier;
        for (std::size_t length = 0; length < 64; ++length) {
            std::string quoted(1, quote);
            quoted.append(length, 'x');
            quoted.append(4, quote);
            quoted += "\xc3\xa8";
            quoted.push_back('\0');
            quoted.append(length, 'y');
            quoted.push_back(quote);
            const auto input = std::string(prefix) + quoted + std::string(suffix);
            const auto tokens = tokenize(input);
            const auto reference = tokenize_scalar_quotes(input);
            require(tokens && reference && tokens->size() == reference->size(), "quote tokenization");
            require(std::ranges::equal(
                        *tokens, *reference,
                        [](const glifistore::sql::Token& left, const glifistore::sql::Token& right) {
                            return left.kind == right.kind && left.text == right.text &&
                                   left.offset == right.offset;
                        }),
                    "selected and reference quote tokens agree");
            const auto& token = tokens->at(1);
            require(token.kind == kind && token.offset == prefix.size() && token.text == quoted &&
                        token.text.data() == input.data() + prefix.size(),
                    "quote token type, offset and original bytes");

            const auto unclosed = std::string_view(input).substr(0, prefix.size() + quoted.size() - 1);
            const auto unterminated = tokenize(unclosed);
            const auto reference_error = tokenize_scalar_quotes(unclosed);
            require(!unterminated && unterminated.error().code == glifistore::ErrorCode::syntax &&
                        unterminated.error().offset == prefix.size() && !reference_error &&
                        reference_error.error().code == unterminated.error().code &&
                        reference_error.error().offset == unterminated.error().offset &&
                        reference_error.error().message == unterminated.error().message,
                    "unterminated quote retains syntax error and opening offset");
        }
    }
}

/// Checks that generated grammar admits the new SELECT clauses.
void test_select_quantifiers() {
    using glifistore::sql::Select;
    using Kind = glifistore::sql::Expression::Kind;
    const auto selected = [](std::string_view text) { return std::get<Select>(parse(text)); };
    require(selected("SELECT DISTINCT -id FROM t").distinct, "DISTINCT permits signed projections");
    require(selected("SELECT DISTINCT * FROM t").distinct, "DISTINCT permits star");
    require(!selected("SELECT ALL id FROM t").distinct, "ALL preserves duplicate rows");
    const auto contextual = selected("SELECT distinct, all FROM all");
    require(!contextual.distinct && contextual.table == "all" &&
                contextual.projections[0]->name == "distinct",
            "quantifier names remain contextual");
    const auto multiply = selected("SELECT all * 2 FROM t");
    require(multiply.projections[0]->name == "*" && multiply.projections[0]->children[0]->name == "all",
            "ALL can remain the left operand of multiplication");
    require(selected("SELECT \"distinct\" - id FROM t").projections[0]->name == "-",
            "quoting disambiguates a quantifier name and a unary sign");
    const auto at_column = selected("SELECT DISTINCT AT FROM t ORDER BY at");
    require(at_column.distinct && at_column.projections[0]->kind == Kind::column &&
                at_column.projections[0]->name == "at",
            "AT without TIME denotes a column after DISTINCT");
    const auto at_arithmetic = selected("SELECT ALL at + 1 AS n FROM t ORDER BY n");
    require(!at_arithmetic.distinct && at_arithmetic.projections[0]->kind == Kind::binary &&
                at_arithmetic.projections[0]->name == "+" &&
                at_arithmetic.projections[0]->children[0]->name == "at",
            "AT can begin an arithmetic projection after ALL");
    const auto at_qualified = selected("SELECT DISTINCT at.at, at.* FROM t AS at ORDER BY at.at");
    require(at_qualified.distinct && at_qualified.table_alias == "at" &&
                at_qualified.projections[0]->kind == Kind::column && at_qualified.projections[0]->qualifier &&
                *at_qualified.projections[0]->qualifier == "at" &&
                at_qualified.projections[1]->kind == Kind::star && at_qualified.projections[1]->qualifier &&
                *at_qualified.projections[1]->qualifier == "at",
            "AT can qualify columns and stars after DISTINCT");
    const auto at_zone = selected("SELECT distinct AT TIME ZONE 'UTC', all AT TIME ZONE 'UTC' FROM t");
    require(!at_zone.distinct && at_zone.projections[0]->kind == Kind::at_time_zone &&
                at_zone.projections[0]->children[0]->name == "distinct" &&
                at_zone.projections[1]->kind == Kind::at_time_zone &&
                at_zone.projections[1]->children[0]->name == "all",
            "AT TIME ZONE still applies to columns named DISTINCT and ALL");
    for (const bool distinct : {false, true}) {
        const auto* prefix = distinct ? "SELECT DISTINCT " : "SELECT ALL ";
        for (const auto& [projection, kind] :
             {std::pair{"in IN (1)", Kind::in_list}, std::pair{"like LIKE 'x'", Kind::like},
              std::pair{"between BETWEEN 1 AND 2", Kind::between}, std::pair{"like LIKE ?", Kind::like},
              std::pair{"between BETWEEN ? AND ?", Kind::between}}) {
            const std::string_view expression{projection};
            const auto query = selected(std::string{prefix} + projection + " FROM t");
            require(query.distinct == distinct && query.projections[0]->kind == kind &&
                        query.projections[0]->children[0]->name == expression.substr(0, expression.find(' ')),
                    "a quantified contextual column can be the subject of its namesake predicate");
        }
        for (const std::string word : {"like", "in", "between"}) {
            const auto comparison = selected(prefix + word + " = ? FROM t");
            require(comparison.distinct == distinct && comparison.projections[0]->kind == Kind::binary &&
                        comparison.projections[0]->children[0]->name == word,
                    "a comparison symbol cannot introduce a predicate operand");
            for (const auto* suffix : {" FROM t", " AS label FROM t", ", id FROM t"}) {
                const auto query = selected(prefix + word + suffix);
                require(query.distinct == distinct && query.projections[0]->kind == Kind::column &&
                            query.projections[0]->name == word,
                        "a contextual predicate word can begin a quantified projection");
            }
            const auto qualified = selected(prefix + word + ".id, " + word + ".* FROM t AS " + word);
            require(qualified.distinct == distinct && qualified.projections[0]->qualifier &&
                        *qualified.projections[0]->qualifier == word &&
                        qualified.projections[1]->kind == Kind::star,
                    "a contextual predicate word can qualify a column after a set quantifier");
        }
    }
    for (const auto& [text, kind] : {std::pair{"SELECT ALL LIKE 'x' FROM t", Kind::like},
                                     std::pair{"SELECT DISTINCT IN (1) FROM t", Kind::in_list},
                                     std::pair{"SELECT DISTINCT BETWEEN 1 AND 2 FROM t", Kind::between}}) {
        const auto query = selected(text);
        require(!query.distinct && query.projections[0]->kind == kind &&
                    query.projections[0]->children[0]->kind == Kind::column,
                "the actual predicate still applies to a column named ALL or DISTINCT");
    }
    constexpr std::string_view bad_zone = "SELECT distinct AT TIME ZONE FROM t";
    const auto malformed = glifistore::sql::parse(bad_zone);
    require(!malformed && malformed.error().code == glifistore::ErrorCode::syntax &&
                malformed.error().offset == bad_zone.find("FROM") &&
                malformed.error().message == "AT TIME ZONE requires a quoted named zone",
            "the original time-zone diagnostic wins after AT TIME");
    rejects("SELECT DISTINCT at");
    constexpr std::array<std::string_view, 17> syntax{
        "select", "distinct",   "min",    "(",          "identifier", ")",      "from", "identifier", "group",
        "by",     "identifier", "having", "identifier", "between",    "number", "and",  "number"};
    require(glifistore::sql::generated::recognize(syntax), "generated grammar admits the new SELECT clauses");
}

/// Checks that qualified GROUP and ORDER syntax leaves parameter positions intact.
void test_select_relation_scope() {
    using glifistore::sql::Expression;
    using glifistore::sql::Select;
    const auto parsed = parse("SELECT Q.i AS label, Q.*, \"literal.dot\" FROM items AS Q "
                              "WHERE Q.i > ? GROUP BY i, Q.g ORDER BY Q.i");
    const auto& query = std::get<Select>(parsed);
    require(query.table == "items" && query.table_alias == "q" && !query.from &&
                query.projections[0]->qualifier && *query.projections[0]->qualifier == "q" &&
                query.projections[0]->name == "i" && query.aliases[0] == "label" &&
                query.projections[1]->kind == Expression::Kind::star && query.projections[1]->qualifier &&
                *query.projections[1]->qualifier == "q" && query.projections[2]->name == "literal.dot" &&
                !query.projections[2]->qualifier,
            "qualified references and quoted dots preserve separate spellings");
    require(query.group_by == std::vector<std::string>{"i", "g"} &&
                query.group_by_qualifiers == std::vector<std::string>{"", "q"} &&
                query.order_by[0].qualifier == "q" && query.where->children[1]->parameter_index == 0,
            "qualified GROUP and ORDER syntax leaves parameter positions intact");
    const auto implicit = parse("SELECT all.i FROM items all WHERE all.i = 1");
    const auto& implicit_query = std::get<Select>(implicit);
    require(!implicit_query.distinct && implicit_query.table_alias == "all" &&
                implicit_query.projections[0]->qualifier &&
                *implicit_query.projections[0]->qualifier == "all",
            "an implicit alias can be a contextual quantifier name");
    rejects("SELECT i FROM items INNER JOIN others");
    rejects("SELECT a.b.c FROM items");
    rejects("UPDATE items SET i = items.i");
    constexpr std::array<std::string_view, 19> grammar{
        "select", "identifier", ".",   "*",  "from", "identifier", "as", "identifier", "where", "identifier",
        ".",      "identifier", "not", "in", "(",    "number",     ",",  "number",     ")"};
    require(glifistore::sql::generated::recognize(grammar),
            "grammar admits a qualified projection and NOT IN");
}

/// Checks result-window parameters follow projection and WHERE parameters.
void test_result_windows() {
    const auto statement =
        parse("SELECT ? FROM t WHERE id > ? GROUP BY id OFFSET ? ROWS FETCH NEXT ? ROW ONLY;");
    const auto& select = std::get<glifistore::sql::Select>(statement);
    require(select.offset->kind == glifistore::sql::Expression::Kind::parameter &&
                select.offset->parameter_index == 2 && select.fetch->parameter_index == 3,
            "result-window parameters follow projection and WHERE parameters");
    const auto default_fetch = parse("SELECT next FROM offset FETCH FIRST ROWS ONLY");
    const auto& default_select = std::get<glifistore::sql::Select>(default_fetch);
    require(!default_select.offset && std::get<std::int64_t>(default_select.fetch->literal) == 1 &&
                default_select.table == "offset" && default_select.projections[0]->name == "next",
            "default FETCH and contextual identifiers");
    const auto large = parse("SELECT id FROM t OFFSET 9223372036854775807 ROW");
    require(std::get<std::int64_t>(std::get<glifistore::sql::Select>(large).offset->literal) ==
                std::numeric_limits<std::int64_t>::max(),
            "largest BIGINT offset is retained");
    const auto schema = parse("CREATE TABLE fetch (first BIGINT, only BIGINT, rows BIGINT)");
    require(std::get<glifistore::sql::CreateTable>(schema).columns.size() == 3,
            "contextual words retain previous identifier use");
    for (const auto sql :
         {"SELECT * FROM t OFFSET ROWS", "SELECT * FROM t OFFSET 1", "SELECT * FROM t OFFSET -1 ROWS",
          "SELECT * FROM t OFFSET 1.5 ROWS", "SELECT * FROM t OFFSET 9223372036854775808 ROWS",
          "SELECT * FROM t OFFSET x ROWS", "SELECT * FROM t FETCH NEXT 1 ROW",
          "SELECT * FROM t FETCH FIRST 1e0 ROWS ONLY", "SELECT * FROM t FETCH FIRST ROW ONLY OFFSET 1 ROW",
          "SELECT * FROM t OFFSET 0 ROWS OFFSET 1 ROWS",
          "SELECT * FROM t FETCH FIRST ROW ONLY FETCH NEXT ROW ONLY", "SELECT * FROM t LIMIT 1"}) {
        rejects(sql);
    }
    rejects("SELECT * FROM t FETCH FIRST 10 PERCENT ROWS ONLY", glifistore::ErrorCode::unsupported);
    rejects("SELECT * FROM t FETCH FIRST ROW WITH TIES", glifistore::ErrorCode::unsupported);
}

/// Checks that grouped SELECT retains quantifier, correlation name, aggregate operands and aliases.
void test_grouped_query_clause_composition() {
    using glifistore::sql::Select;
    using Kind = glifistore::sql::Expression::Kind;
    const auto statement =
        parse("SELECT DISTINCT q.bucket AS bucket, MIN(q.qty) AS lo, "
              "MAX(q.qty + ?) AS hi FROM \"Inventory\" AS q "
              "WHERE q.qty BETWEEN ? AND ? GROUP BY q.bucket HAVING COUNT(*) > ? "
              "ORDER BY q.bucket DESC NULLS LAST, hi OFFSET ? ROWS FETCH NEXT ? ROWS ONLY;");
    const auto& select = std::get<Select>(statement);
    require(select.distinct && select.table == "Inventory" && select.table_alias == "q" &&
                select.aliases == std::vector<std::string>{"bucket", "lo", "hi"} &&
                select.projections[1]->kind == Kind::call && select.projections[1]->name == "min" &&
                select.projections[1]->children[0]->name == "qty" &&
                select.projections[2]->kind == Kind::call && select.projections[2]->name == "max" &&
                select.projections[2]->children[0]->name == "+" &&
                select.projections[2]->children[0]->children[1]->parameter_index == 0,
            "grouped SELECT retains quantifier, correlation name, aggregate operands and aliases");
    require(select.where->kind == Kind::between && select.where->children[1]->parameter_index == 1 &&
                select.where->children[2]->parameter_index == 2 &&
                select.group_by == std::vector<std::string>{"bucket"} &&
                select.group_by_qualifiers == std::vector<std::string>{"q"} && select.having->name == ">" &&
                select.having->children[0]->name == "count" &&
                select.having->children[0]->children.front()->kind == Kind::star &&
                select.having->children[1]->parameter_index == 3 && select.order_by.size() == 2 &&
                select.order_by[0].name == "bucket" && select.order_by[0].qualifier == "q" &&
                select.order_by[0].descending && !select.order_by[0].nulls_first &&
                select.order_by[1].name == "hi" && select.order_by[1].qualifier.empty() &&
                select.offset->parameter_index == 4 && select.fetch->parameter_index == 5,
            "qualified grouping, HAVING, both sort keys and result windows compose in source order");
    rejects("SELECT id FROM t HAVING TRUE GROUP BY id");
    rejects("SELECT id FROM t ORDER BY id HAVING TRUE");
}

/// Checks that ORDER BY preserves key order, quoted names and modifiers before paging.
void test_order_by() {
    const auto statement = parse("SELECT id FROM items GROUP BY id ORDER BY \"Id\" DESC NULLS FIRST, "
                                 "id ASC NULLS LAST OFFSET 2 ROWS FETCH FIRST ROW ONLY");
    const auto& select = std::get<glifistore::sql::Select>(statement);
    require(select.order_by.size() == 2 && select.order_by[0].name == "Id" && select.order_by[0].descending &&
                select.order_by[0].nulls_first && select.order_by[1].name == "id" &&
                !select.order_by[1].descending && !select.order_by[1].nulls_first && select.offset &&
                select.fetch,
            "ORDER BY preserves key order, quoted names and modifiers before paging");
    const auto schema = parse("CREATE TABLE order (asc BIGINT, desc BIGINT, nulls BIGINT, last BIGINT)");
    require(std::get<glifistore::sql::CreateTable>(schema).columns.size() == 4,
            "new ordering words retain identifier use");
    const auto contextual = parse("SELECT asc FROM order ORDER BY asc DESC");
    const auto& key = std::get<glifistore::sql::Select>(contextual).order_by[0];
    require(key.name == "asc" && key.descending && !key.nulls_first,
            "context distinguishes an ordering key name from its modifiers");
    for (const auto sql :
         {"SELECT * FROM t ORDER BY", "SELECT * FROM t ORDER BY a,", "SELECT * FROM t ORDER BY 1",
          "SELECT * FROM t ORDER BY a + 1", "SELECT * FROM t ORDER BY t.a.b",
          "SELECT * FROM t ORDER BY a ASC DESC", "SELECT * FROM t ORDER BY a NULLS",
          "SELECT * FROM t ORDER BY a NULLS NEXT", "SELECT * FROM t ORDER BY a NULLS FIRST DESC",
          "SELECT * FROM t OFFSET 1 ROW ORDER BY a"}) {
        rejects(sql);
    }
}

/// Verify dense growth and a long sparse suffix retain exact lexical bounds.
void test_large_token_owner() {
    using glifistore::ErrorCode;
    using namespace glifistore::sql;
    constexpr std::size_t kTokenLimit = 65'536;
    std::string input(kTokenLimit, '?');
    const auto tokens = tokenize(input);
    require(tokens && tokens->size() == kTokenLimit + 1 && tokens->back().kind == TokenKind::end &&
                tokens->back().offset == kTokenLimit,
            "exact token limit retains the end sentinel through growth");
    for (std::size_t ordinal = 0; ordinal < kTokenLimit; ++ordinal) {
        const auto& token = (*tokens)[ordinal];
        require(token.kind == TokenKind::symbol && token.offset == ordinal && token.text == "?" &&
                    token.text.data() == input.data() + ordinal,
                "growth retains the original byte view of every token");
    }
    const auto capped = tokenize(input + '!');
    require(!capped && capped.error().code == ErrorCode::limit && capped.error().offset == kTokenLimit &&
                capped.error().message == "SQL exceeds token limit",
            "token limit still precedes a later malformed character");

    constexpr std::size_t kPrefix = 1'024;
    input.resize(kPrefix);
    input += '!';
    input.resize(1024 * 1024, ' ');
    const auto invalid = tokenize(input);
    require(!invalid && invalid.error().code == ErrorCode::syntax && invalid.error().offset == kPrefix &&
                invalid.error().message == "invalid SQL character",
            "a large malformed suffix reports the original lexical failure");
    input[kPrefix] = '?';
    const auto sparse = tokenize(input);
    require(sparse && sparse->size() == kPrefix + 2 && sparse->back().kind == TokenKind::end &&
                sparse->back().offset == input.size(),
            "a long trivia suffix admits the same small token sequence");
}

/// Checks that parser retains lowercase keywords and identifiers and exact quoted identifier text.
void test_parser_token_text() {
    const auto mixed = parse("SeLeCt MiXeD As Name, \"A\"\"b\" FrOm ReCoRds WhErE NoT FlAg");
    const auto& select = std::get<glifistore::sql::Select>(mixed);
    require(select.table == "records" && select.aliases.front() == "name" &&
                select.projections[0]->name == "mixed" && select.projections[1]->name == "A\"b" &&
                select.where->name == "not" && select.where->children.front()->name == "flag",
            "parser retains lowercase keywords and identifiers and exact quoted identifier text");

    auto expected = std::string(65536, '\x7f');
    expected[19] = '\0';
    expected[407] = '\xc3';
    expected[408] = '\xa9';
    const auto owned = [&] {
        const auto sql = "INSERT INTO records VALUES ('" + expected + "', '', '''')";
        return parse(sql);
    }();
    const auto& cells = std::get<glifistore::sql::Insert>(owned).rows.front();
    require(std::get<std::string>(cells[0]->literal) == expected &&
                std::get<std::string>(cells[1]->literal).empty() &&
                std::get<std::string>(cells[2]->literal) == "'",
            "parser owns exact bytes after bulk copies and doubled delimiters");
    const auto empty_quoted_identifier = glifistore::sql::parse("SELECT \"\" FROM t");
    require(!empty_quoted_identifier &&
                empty_quoted_identifier.error().code == glifistore::ErrorCode::syntax &&
                empty_quoted_identifier.error().offset == 7,
            "parser rejects empty quoted identifiers at their token offset");
}

/// Checks that a long literal prefix and final doubled delimiter preserve opaque bytes.
void test_doubled_delimiter_unescaping() {
    for (const std::size_t spacing : {1U, 2U, 17U, 1024U}) {
        std::string sql = "INSERT INTO bytes VALUES ('";
        std::string expected;
        for (std::size_t index = 0; index < 4097; ++index) {
            if (index % spacing == 0) {
                sql += "''";
                expected += '\'';
            } else {
                const auto byte = index % 2 == 0 ? '\0' : static_cast<char>(0xff);
                sql += byte;
                expected += byte;
            }
        }
        sql += "')";
        const auto decoded = parse(sql);
        const auto& cell = std::get<glifistore::sql::Insert>(decoded).rows.front().front();
        require(std::get<std::string>(cell->literal) == expected,
                "dense and sparse delimiter pairs preserve every unescaped byte");
    }

    std::string prefix(32'768, '\x7f');
    prefix[15] = '\0';
    prefix.back() = static_cast<char>(0xff);
    const auto literal = parse("INSERT INTO bytes VALUES ('" + prefix + "''')");
    const auto& cell = std::get<glifistore::sql::Insert>(literal).rows.front().front();
    require(std::get<std::string>(cell->literal) == prefix + '\'',
            "a long literal prefix and final doubled delimiter preserve opaque bytes");
    const auto select = parse("SELECT \"" + prefix + "\"\"\" FROM bytes");
    const auto& projection = std::get<glifistore::sql::Select>(select).projections.front();
    require(projection->name == prefix + '"',
            "the quoted identifier owns its copied prefix and final doubled delimiter");
    const auto sparse = parse("SELECT \"\"\"" + prefix + "\"\"\" FROM bytes");
    const auto& sparse_projection = std::get<glifistore::sql::Select>(sparse).projections.front();
    require(sparse_projection->name == '"' + prefix + '"',
            "sparse doubled delimiters preserve the complete quoted identifier");
}

/// Checks the composed grammar and existing column names that gained contextual meanings.
void test_relational_grammar() {
    using glifistore::sql::generated::recognize;
    constexpr auto query = std::to_array<std::string_view>({"select",
                                                            "row_number",
                                                            "(",
                                                            ")",
                                                            "over",
                                                            "(",
                                                            "partition",
                                                            "by",
                                                            "identifier",
                                                            "order",
                                                            "by",
                                                            "identifier",
                                                            ")",
                                                            "from",
                                                            "identifier",
                                                            "full",
                                                            "outer",
                                                            "join",
                                                            "identifier",
                                                            "on",
                                                            "identifier",
                                                            "=",
                                                            "identifier",
                                                            "where",
                                                            "exists",
                                                            "(",
                                                            "select",
                                                            "*",
                                                            "from",
                                                            "identifier",
                                                            ")",
                                                            "and",
                                                            "identifier",
                                                            "=",
                                                            "any",
                                                            "(",
                                                            "array",
                                                            "[",
                                                            "number",
                                                            ",",
                                                            "?",
                                                            "]",
                                                            ")",
                                                            "and",
                                                            "json_exists",
                                                            "(",
                                                            "identifier",
                                                            ",",
                                                            "string",
                                                            ")",
                                                            "and",
                                                            "fulltext_match",
                                                            "(",
                                                            "identifier",
                                                            ",",
                                                            "?",
                                                            ")"});
    require(recognize(query) && !recognize(std::span(query).first(query.size() - 1)),
            "generated grammar admits a complete multi-source query");
    const auto columns = std::get<glifistore::sql::Select>(
        parse("SELECT join,inner,left,right,full,outer,cross,on,exists,row_number,rank,dense_rank,over,"
              "partition,any,some,array,json,scalar,object,value,json_exists,fulltext_match FROM relation"));
    require(columns.projections.size() == 23 &&
                std::ranges::all_of(columns.projections,
                                    [](const auto& expression) {
                                        return expression->kind == glifistore::sql::Expression::Kind::column;
                                    }),
            "new contextual words remain column names");
}

/// Checks FROM ownership, operator precedence and the shared positional parameter sequence.
void test_join_sources() {
    using glifistore::ErrorCode;
    using glifistore::sql::Join;
    using glifistore::sql::Select;
    using glifistore::sql::TableReference;
    const auto select =
        std::get<Select>(parse("SELECT merged.k FROM a, (b NATURAL LEFT JOIN c) RIGHT OUTER JOIN "
                               "(SELECT ? AS k FROM d) AS x(k) USING (k) AS merged WHERE ? = ?"));
    require(select.from && select.from->join.kind == Join::Kind::cross && select.from->left->table == "a",
            "comma joins an entire explicitly joined operand");
    const auto& explicit_join = *select.from->right;
    require(explicit_join.join.kind == Join::Kind::right && explicit_join.join.using_alias == "merged" &&
                explicit_join.join.using_columns == std::vector<std::string>{"k"} &&
                explicit_join.left->join.natural && explicit_join.left->join.kind == Join::Kind::left,
            "USING, NATURAL and parenthesized binary joins preserve their own operator state");
    const auto& derived = *explicit_join.right;
    require(derived.kind == TableReference::Kind::derived && derived.alias == "x" &&
                derived.column_aliases == std::vector<std::string>{"k"} && derived.query->table == "d" &&
                derived.query->projections.front()->parameter_index == 0 &&
                select.where->children[0]->parameter_index == 1 &&
                select.where->children[1]->parameter_index == 2,
            "a derived source owns its SELECT and leaves later parameters in source order");

    const auto right_nested =
        std::get<Select>(parse("SELECT a.k FROM a LEFT JOIN b FULL JOIN c USING (k) ON a.k = k"));
    require(right_nested.from->join.kind == Join::Kind::left && right_nested.from->join.on &&
                right_nested.from->right->join.kind == Join::Kind::full &&
                right_nested.from->right->join.using_columns == std::vector<std::string>{"k"},
            "trailing conditions associate with their respective nested qualified operators");
    const auto renamed = std::get<Select>(parse("SELECT t.k FROM base t(k)"));
    require(renamed.from && renamed.from->kind == TableReference::Kind::named &&
                renamed.from->table == "base" && renamed.from->alias == "t" &&
                renamed.from->column_aliases == std::vector<std::string>{"k"},
            "a named operand may replace its source column names");
    const auto using_alias = std::get<Select>(parse("SELECT using.k FROM a JOIN b using ON TRUE"));
    require(using_alias.from->right->alias == "using" && using_alias.from->join.on,
            "a bare alias named USING still admits the ordinary ON condition");

    rejects("SELECT * FROM a JOIN b USING ()");
    rejects("SELECT * FROM a NATURAL CROSS JOIN b");
    rejects("SELECT * FROM (SELECT * FROM a) JOIN b ON TRUE");
    rejects("SELECT * FROM (a)");
    rejects("SELECT * FROM a AS t(k) PARTITION BY (k) LEFT JOIN b USING (k)", ErrorCode::unsupported);
    const std::string source = "a CROSS JOIN b";
    static_cast<void>(parse("SELECT * FROM " + std::string(16, '(') + source + std::string(16, ')')));
    rejects("SELECT * FROM " + std::string(17, '(') + source + std::string(17, ')'), ErrorCode::limit);

    constexpr auto grammar = std::to_array<std::string_view>(
        {"select", "*",     "from",       "identifier", ",",    "(",          "identifier", "natural",
         "full",   "join",  "identifier", ")",          "left", "join",       "(",          "select",
         "*",      "from",  "identifier", ")",          "as",   "identifier", "(",          "identifier",
         ")",      "using", "(",          "identifier", ")",    "as",         "identifier"});
    require(glifistore::sql::generated::recognize(grammar), "generated grammar admits composed join forms");
}

/// Checks LATERAL syntax ownership, contextual names and the nesting guard.
void test_lateral_sources() {
    using glifistore::ErrorCode;
    using glifistore::sql::Join;
    using glifistore::sql::Select;
    using glifistore::sql::TableReference;
    const auto select =
        std::get<Select>(parse("SELECT d.k FROM a, LATERAL (SELECT a.k AS k, ? AS v FROM b) AS d(k,v) "
                               "LEFT JOIN LATERAL (SELECT d.k AS k FROM c) e ON e.k = d.k WHERE ? = ?"));
    require(select.from && select.from->join.kind == Join::Kind::cross && select.from->left->table == "a" &&
                select.subqueries.empty(),
            "comma precedence keeps lateral operands in the FROM tree");
    const auto& joined = *select.from->right;
    const auto& lateral = *joined.left;
    const auto& first = lateral.query->projections.front();
    require(joined.join.kind == Join::Kind::left && joined.join.on &&
                lateral.kind == TableReference::Kind::derived && lateral.lateral && lateral.alias == "d" &&
                lateral.column_aliases == std::vector<std::string>{"k", "v"} && lateral.query->table == "b" &&
                first->kind == glifistore::sql::Expression::Kind::column && first->qualifier &&
                *first->qualifier == "a" && joined.right->lateral &&
                lateral.query->projections[1]->parameter_index == 0 &&
                select.where->children[0]->parameter_index == 1 &&
                select.where->children[1]->parameter_index == 2,
            "lateral inherits SELECT ownership and positional numbering while references stay unresolved");
    const auto named = std::get<Select>(parse("SELECT lateral FROM lateral"));
    require(!named.from && named.table == "lateral" && named.projections.front()->name == "lateral",
            "LATERAL stays an identifier outside the table-subquery prefix");
    const auto right =
        std::get<Select>(parse("SELECT d.k FROM a RIGHT JOIN LATERAL (SELECT b.k FROM b) d ON TRUE"));
    require(right.from->join.kind == Join::Kind::right && right.from->right->lateral,
            "the parser leaves right join correlation legality to binding");

    const auto has_using_alias = [](const TableReference& source) {
        return source.kind == TableReference::Kind::derived && source.lateral && source.alias == "using" &&
               source.column_aliases == std::vector<std::string>{"k"};
    };
    const auto top_level = std::get<Select>(parse("SELECT using.k FROM LATERAL (SELECT k FROM b) using(k)"));
    require(top_level.from && has_using_alias(*top_level.from), "top-level LATERAL admits contextual USING");
    for (const auto sql : {"SELECT using.k FROM a, LATERAL (SELECT k FROM b) using(k)",
                           "SELECT using.k FROM a CROSS JOIN LATERAL (SELECT k FROM b) using(k)",
                           "SELECT using.k FROM a NATURAL JOIN LATERAL (SELECT k FROM b) using(k)"}) {
        const auto aliased = std::get<Select>(parse(sql));
        require(aliased.from && aliased.from->right && has_using_alias(*aliased.from->right),
                "unqualified FROM operands admit contextual USING with a column list");
    }
    const auto enclosing_on = std::get<Select>(parse("SELECT a.k FROM a JOIN b CROSS JOIN c ON a.k = c.k"));
    require(enclosing_on.from->join.on && enclosing_on.from->right->join.kind == Join::Kind::cross &&
                enclosing_on.from->right->right->alias.empty(),
            "a CROSS factor still leaves ON for the enclosing qualified JOIN");
    const auto enclosing_using = std::get<Select>(parse("SELECT k FROM a JOIN b NATURAL JOIN c USING (k)"));
    require(enclosing_using.from->join.using_columns == std::vector<std::string>{"k"} &&
                enclosing_using.from->right->join.natural &&
                enclosing_using.from->right->right->alias.empty(),
            "a NATURAL factor still leaves USING for the enclosing qualified JOIN");
    const auto parenthesized = std::get<Select>(
        parse("SELECT using.k FROM a JOIN (b CROSS JOIN LATERAL (SELECT k FROM c) using(k)) ON TRUE"));
    require(parenthesized.from->join.on && has_using_alias(*parenthesized.from->right->right),
            "a parenthesized join resets the enclosing condition context");
    const auto quoted = std::get<Select>(
        parse("SELECT using.k FROM a JOIN LATERAL (SELECT k FROM b) \"using\"(k) USING (k)"));
    require(has_using_alias(*quoted.from->right) && quoted.from->join.using_columns.size() == 1,
            "a quoted contextual alias can precede a USING condition");
    const auto explicit_as =
        std::get<Select>(parse("SELECT on.k FROM a JOIN LATERAL (SELECT k FROM b) AS on(k) ON TRUE"));
    require(explicit_as.from->right->alias == "on" && explicit_as.from->join.on,
            "an explicit contextual alias can precede an ON condition");

    rejects("SELECT * FROM LATERAL (a CROSS JOIN b) d");
    rejects("SELECT * FROM LATERAL (SELECT * FROM b)");
    rejects("SELECT * FROM LATERAL (SELECT 1) d");
    std::string nested = "SELECT * FROM src";
    for (std::size_t depth = 0; depth < 4; ++depth) {
        nested = "SELECT * FROM LATERAL (" + nested + ") d";
    }
    static_cast<void>(parse(nested));
    rejects("SELECT * FROM LATERAL (" + nested + ") d", ErrorCode::limit);

    constexpr auto grammar =
        std::to_array<std::string_view>({"select", "*", "from", "identifier", "cross", "join", "lateral", "(",
                                         "select", "*", "from", "identifier", ")", "as", "identifier"});
    using glifistore::sql::generated::recognize;
    require(recognize(grammar) && !recognize(std::span(grammar).first(grammar.size() - 2)),
            "generated grammar requires an alias for a LATERAL table subquery");
}

/// Checks generated grammar recognizes zoned types, interval qualifiers and decimal ROUND.
void test_generated_parser() {
    constexpr std::array<std::string_view, 4> valid = {"select", "*", "from", "identifier"};
    constexpr std::array<std::string_view, 6> invalid = {"select",     "*",          "from",
                                                         "identifier", "identifier", "identifier"};
    require(glifistore::sql::generated::recognize(valid),
            "generated recursive descent rejected valid SQL categories");
    require(!glifistore::sql::generated::recognize(invalid),
            "generated recursive descent accepted trailing input");
    constexpr std::array<std::string_view, 11> window = {
        "select", "*", "from", "identifier", "offset", "?", "rows", "fetch", "next", "row", "only"};
    require(glifistore::sql::generated::recognize(window) &&
                !glifistore::sql::generated::recognize(std::span(window).first<10>()),
            "generated grammar distinguishes complete result-window syntax");
    constexpr std::array<std::string_view, 15> ordered = {
        "select", "*",    "from", "identifier", "order",  "by", "identifier", "desc",
        "nulls",  "last", ",",    "identifier", "offset", "?",  "rows"};
    require(glifistore::sql::generated::recognize(ordered),
            "generated grammar recognizes ordered result-window categories");
    constexpr std::array<std::string_view, 19> typed = {
        "select", "date",    "string", ",",      "timestamp", "string", ",",    "cast",       "(", "number",
        "as",     "decimal", "(",      "number", ")",         ")",      "from", "identifier", ";"};
    require(glifistore::sql::generated::recognize(typed),
            "generated grammar recognizes temporal literals and decimal casts");
    constexpr std::array<std::string_view, 16> completed_schema = {
        "create", "table", "identifier", "(",        "identifier", "time", "with",   "time",
        "zone",   ",",     "identifier", "interval", "day",        "to",   "second", ")"};
    constexpr std::array<std::string_view, 19> completed_values = {
        "select", "time", "string",     ",", "interval", "-", "string", "minute",    "to", "second", ",",
        "round",  "(",    "identifier", ",", "number",   ")", "from",   "identifier"};
    require(glifistore::sql::generated::recognize(completed_schema) &&
                glifistore::sql::generated::recognize(completed_values),
            "generated grammar recognizes zoned types, interval qualifiers and decimal ROUND");
    constexpr auto temporal_modifiers = std::to_array<std::string_view>(
        {"create", "table", "identifier", "(", "identifier", "time",     "(",   "number", ")",
         "with",   "time",  "zone",       ",", "identifier", "interval", "day", "(",      "number",
         ")",      "to",    "second",     "(", "number",     ")",        ")"});
    require(glifistore::sql::generated::recognize(temporal_modifiers),
            "generated grammar recognizes the ordered temporal modifier clauses");
    constexpr auto create =
        std::to_array<std::string_view>({"create", "table", "identifier", "(", "identifier", "integer",
                                         "primary", "key", ")", "storage", "column"});
    constexpr auto composite_key = std::to_array<std::string_view>(
        {"create", "table", "identifier", "(", "primary", "key", "(", "identifier", ",", "identifier", ")",
         ",", "identifier", "integer", ",", "identifier", "text", ")"});
    constexpr auto insert =
        std::to_array<std::string_view>({"insert", "into", "identifier", "(", "identifier", ")", "values",
                                         "(", "?", ")", ",", "(", "number", ")"});
    constexpr auto insert_query = std::to_array<std::string_view>(
        {"insert", "into", "identifier", "(", "identifier", ")", "select", "?", "from", "identifier"});
    constexpr auto common =
        std::to_array<std::string_view>({"with", "identifier", "as", "(", "select", "*", "from", "identifier",
                                         ")", "select", "*", "from", "identifier"});
    constexpr auto chained = std::to_array<std::string_view>(
        {"with",       "identifier", "as",         "(",          "select", "*",    "from",
         "identifier", ")",          ",",          "identifier", "as",     "(",    "select",
         "*",          "from",       "identifier", ")",          "select", "*",    "from",
         "identifier", "union",      "all",        "select",     "*",      "from", "identifier"});
    constexpr auto union_all =
        std::to_array<std::string_view>({"insert", "into", "identifier", "select", "?", "from", "identifier",
                                         "union", "all", "select", "?", "from", "identifier"});
    constexpr auto update = std::to_array<std::string_view>(
        {"update", "identifier", "set", "identifier", "=", "?", "where", "identifier", "=", "number"});
    constexpr auto remove = std::to_array<std::string_view>(
        {"delete", "from", "identifier", "where", "identifier", "is", "not", "null"});
    constexpr auto conditional = std::to_array<std::string_view>(
        {"select", "case", "when", "identifier", "like", "string", "escape", "string", "then", "identifier",
         "else", "null", "end", "from", "identifier"});
    for (const std::span<const std::string_view> tokens :
         {std::span<const std::string_view>{create}, std::span<const std::string_view>{insert},
          std::span<const std::string_view>{insert_query}, std::span<const std::string_view>{update},
          std::span<const std::string_view>{common}, std::span<const std::string_view>{chained},
          std::span<const std::string_view>{union_all}, std::span<const std::string_view>{remove},
          std::span<const std::string_view>{conditional}, std::span<const std::string_view>{composite_key}}) {
        require(glifistore::sql::generated::recognize(tokens) &&
                    !glifistore::sql::generated::recognize(tokens.first(tokens.size() - 1)),
                "the generated grammar admits each complete form and rejects its missing final term");
    }
    require(glifistore::sql::generated::is_reserved_keyword("select"), "generated keyword table failed");
    require(!glifistore::sql::generated::is_reserved_keyword("identifier"), "lexer category became reserved");
    require(!glifistore::sql::generated::rules.empty(), "generated FIRST/FOLLOW metadata missing");
}

/// Checks named zone conversion binds before arithmetic.
void test_named_zone_expression() {
    using Kind = glifistore::sql::Expression::Kind;
    const auto statement =
        parse("SELECT at AT TIME ZONE 'Europe/Rome' AT TIME ZONE 'America/New_York' AS converted, "
              "event AT TIME ZONE 'UTC' + INTERVAL '1' HOUR FROM at");
    const auto& select = std::get<glifistore::sql::Select>(statement);
    const auto& conversion = select.projections[0];
    require(select.table == "at" && conversion->kind == Kind::at_time_zone &&
                conversion->name == "America/New_York" && conversion->children.size() == 1 &&
                conversion->children[0]->kind == Kind::at_time_zone &&
                conversion->children[0]->name == "Europe/Rome" &&
                conversion->children[0]->children[0]->name == "at",
            "named zones preserve spelling and left-associative postfix structure");
    const auto& addition = select.projections[1];
    require(addition->kind == Kind::binary && addition->name == "+" &&
                addition->children[0]->kind == Kind::at_time_zone,
            "named zone conversion binds before arithmetic");
    rejects("SELECT t AT TIME ZONE FROM clocks");
    rejects("SELECT t AT TIME ZONE ? FROM clocks");
    rejects("SELECT t AT TIME ZONE \"Europe/Rome\" FROM clocks");
    constexpr std::array<std::string_view, 8> zones = {"select", "identifier", "at",   "time",
                                                       "zone",   "string",     "from", "identifier"};
    require(glifistore::sql::generated::recognize(zones), "generated grammar admits named zone syntax");
}

} // namespace

/// Runs parser acceptance, AST shape and malformed statement cases.
int main() {
    try {
        test_frontend_allocation_failures();
        test_schema();
        test_table_primary_key();
        test_table_primary_key_limit();
        test_scalar_types();
        test_temporal_modifiers();
        test_time_interval_and_round();
        test_expressions();
        test_comparison_predicates();
        test_row_predicate_syntax();
        test_in_lists();
        test_truth_predicates();
        test_case_expression();
        test_character_like();
        test_bigint_literal_boundaries();
        test_statement_boundaries();
        test_mutation_ast_ownership();
        test_insert_query_source();
        test_common_table_source();
        test_nested_common_table_boundary();
        test_common_table_list();
        test_union_all_source();
        test_statement_diagnostic_order();
        test_statement_expression_budget();
        test_expression_tree_height();
        test_infix_token_admission();
        test_quote_scan();
        test_ascii_whitespace_scan();
        test_quoted_tokens();
        test_select_quantifiers();
        test_select_relation_scope();
        test_result_windows();
        test_grouped_query_clause_composition();
        test_order_by();
        test_large_token_owner();
        test_parser_token_text();
        test_doubled_delimiter_unescaping();
        test_generated_parser();
        test_relational_grammar();
        test_join_sources();
        test_lateral_sources();
        test_named_zone_expression();
        std::cout << "SQL lexer, Pratt AST and generated grammar tests passed\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
