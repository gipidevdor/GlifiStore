// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "glifistore/scalars.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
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

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Checks the extent and first terminator of C-string arguments at both execute adapters.
void character_array_parameters() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:", {.max_workers = 1}));
    take(database.execute("CREATE TABLE bound_strings (label TEXT)"));
    char mutable_text[]{'a', 'b', '\0', 'z'};
    take(database.execute("INSERT INTO bound_strings VALUES (?)", mutable_text));
    constexpr std::string_view select = "SELECT ? FROM bound_strings";
    const char* null_text = nullptr;
    const auto null_result = take(database.execute(select, null_text));
    require(std::holds_alternative<std::monostate>(null_result.rows.front().values.front()),
            "null character pointers remain SQL NULL");
    const char* pointer = mutable_text;
    const auto pointer_result = take(database.execute(select, pointer));
    require(take(pointer_result.rows.front().get<std::string>(0)).get() == "ab",
            "a raw pointer binds its C-string prefix");

    const char unterminated[]{'u', 'v'};
    const auto invalid = database.execute(select, unterminated);
    require(!invalid && invalid.error().code == ErrorCode::invalid_argument,
            "a short character array requires an in-range terminator");
    const auto view_result = take(database.execute(select, std::string_view(unterminated, 2)));
    require(take(view_result.rows.front().get<std::string>(0)).get() == "uv",
            "an explicit byte view binds the full unterminated array");

    constexpr std::size_t kTextBytes = 1024 * 1024;

    struct BoundaryText {
        char bytes[kTextBytes + 1];
    };

    auto boundary = std::make_unique<BoundaryText>();
    std::fill_n(boundary->bytes, kTextBytes, 'x');
    auto transaction = take(database.begin_transaction());
    const auto at_limit = take(transaction.execute(select, boundary->bytes));
    require(take(at_limit.rows.front().get<std::string>(0)).get() ==
                std::string_view(boundary->bytes, kTextBytes),
            "an array can terminate just after the maximum TEXT length");
    constexpr std::string_view insert = "INSERT INTO bound_strings VALUES (?)";
    take(transaction.execute(insert, "private"));
    boundary->bytes[kTextBytes] = 'x';
    const auto excessive = transaction.execute(insert, boundary->bytes);
    require(!excessive && excessive.error().code == ErrorCode::limit,
            "an unterminated prefix beyond the TEXT limit is rejected");
    const auto missing_end = transaction.execute(insert, unterminated);
    require(!missing_end && missing_end.error().code == ErrorCode::invalid_argument,
            "a transaction rejects a short array without a terminator");
    require(transaction.commit().has_value(), "valid earlier TEXT write remains committable");
    const auto committed = take(database.query("SELECT label FROM bound_strings"));
    require(committed.rows.size() == 2 && take(committed.rows[0].get<std::string>(0)).get() == "ab" &&
                take(committed.rows[1].get<std::string>(0)).get() == "private",
            "binding failures preserve prior private and published rows");
}

/// Checks DECIMAL precision, scale, rounding and signed coordinate boundaries.
void decimals() {
    using glifistore::Decimal;
    const auto maximum = take(Decimal::parse("999999999999999999"));
    require(maximum.coefficient() == 999999999999999999 && maximum.scale() == 0, "18-digit coefficient");
    require(take(Decimal::parse("-999999999999999999")).coefficient() == -999999999999999999,
            "negative coefficient");
    for (std::int64_t digit = 0; digit < 10; ++digit) {
        constexpr std::int64_t kCoefficientAtPrefixLimit = 999999999999999990;
        const auto suffix = static_cast<char>('0' + digit);
        const auto value = take(Decimal::parse(std::string{"99999999999999999."} + suffix));
        require(value.coefficient() == kCoefficientAtPrefixLimit + digit && value.scale() == 1,
                "every last digit is admitted at the maximum coefficient prefix");
        const auto exceeded = Decimal::parse(std::string{"999999999999999999."} + suffix);
        require(!exceeded && exceeded.error().code == glifistore::ErrorCode::limit,
                "every last digit is rejected above the coefficient prefix limit");
    }
    require(take(Decimal::parse("0.000000000000000001")).scale() == 18, "18-digit fraction");
    require(take(Decimal::parse("001.20")).to_string() == "1.20", "scale preservation");
    require(take(Decimal::parse("-0.000")).to_string() == "0.000", "signed zero canonicalization");
    require(take(Decimal::parse("+12.300")).to_string() == "12.300", "explicit positive sign");
    require(take(Decimal::parse("1.20")) == take(Decimal::parse("1.2")), "numeric equality across scales");
    require(take(Decimal::parse("0.000")) == Decimal{}, "zero equality across scales");
    const std::hash<Decimal> hash;
    require(hash(take(Decimal::parse("-1.20"))) == hash(take(Decimal::parse("-1.2"))) &&
                hash(take(Decimal::parse("0.000"))) == hash(Decimal{}),
            "numeric DECIMAL identity has a common hash across scales");
    const std::array<std::string_view, 12> ordered = {"-999999999999999999",
                                                      "-100",
                                                      "-1.001",
                                                      "-1.000",
                                                      "-0.000000000000000001",
                                                      "0",
                                                      "0.000000000000000001",
                                                      "0.999",
                                                      "1",
                                                      "1.001",
                                                      "100",
                                                      "999999999999999999"};
    for (std::size_t left = 0; left < ordered.size(); ++left) {
        const auto value = take(Decimal::parse(ordered[left]));
        require(take(Decimal::parse(value.to_string())) == value, "decimal roundtrip");
        for (std::size_t right = 0; right < ordered.size(); ++right) {
            const auto other = take(Decimal::parse(ordered[right]));
            require((value < other) == (left < right), "exact decimal ordering");
        }
    }
    for (const auto input : {"", "+", "-", ".1", "1.", "1..2", "1e2", " 1", "1 ", "1,2", "NaN",
                             "1000000000000000000", "-1000000000000000000", "0.0000000000000000001"}) {
        require(!Decimal::parse(input), "reject invalid or overflowing decimal");
    }
    require(!Decimal::from_parts(std::numeric_limits<std::int64_t>::min(), 0),
            "INT64_MIN is checked without overflow");
    require(!Decimal::from_parts(std::numeric_limits<std::int64_t>::max(), 0), "INT64_MAX exceeds precision");
    require(!Decimal::from_parts(1, 19), "reject excessive scale");
    require(!Decimal::parse(std::string(65, '0')), "bound decimal input");
}

/// Checks all-scale signed decimal ordering oracle.
void decimal_ordering_oracle() {
    using glifistore::Decimal;

    struct Sample {
        Decimal value;
        std::string padded_digits;
    };

    constexpr std::array<std::int64_t, 23> coefficients{-999999999999999999,
                                                        -100000000000000001,
                                                        -100000000000000000,
                                                        -999999999,
                                                        -1001,
                                                        -1000,
                                                        -101,
                                                        -100,
                                                        -99,
                                                        -10,
                                                        -1,
                                                        0,
                                                        1,
                                                        10,
                                                        99,
                                                        100,
                                                        101,
                                                        1000,
                                                        1001,
                                                        999999999,
                                                        100000000000000000,
                                                        100000000000000001,
                                                        999999999999999999};
    std::vector<Sample> samples;
    for (std::uint8_t scale = 0; scale <= 18; ++scale) {
        for (const auto coefficient : coefficients) {
            // The independent oracle scales via decimal text. Equal-width magnitude
            // strings have exact lexicographic order up to all 36 scaled digits.
            auto digits = std::to_string(coefficient < 0 ? -coefficient : coefficient);
            digits.append(static_cast<std::size_t>(18 - scale), '0');
            digits.insert(0, 36 - digits.size(), '0');
            samples.push_back({take(Decimal::from_parts(coefficient, scale)), std::move(digits)});
        }
    }
    for (const auto& left : samples) {
        for (const auto& right : samples) {
            const bool left_negative = left.value.coefficient() < 0;
            const bool right_negative = right.value.coefficient() < 0;
            const auto expected = left_negative != right_negative ? right_negative <=> left_negative
                                  : left_negative                 ? right.padded_digits <=> left.padded_digits
                                                  : left.padded_digits <=> right.padded_digits;
            require((left.value <=> right.value) == expected, "all-scale signed decimal ordering oracle");
            require((left.value == right.value) == (expected == 0), "all-scale decimal equality oracle");
        }
    }
}

/// Checks calendar parsing, leap-day boundaries and checked day arithmetic.
void dates() {
    using glifistore::Date;
    require(take(Date::parse("1970-01-01")).days_since_epoch() == 0, "date epoch");
    require(take(Date::parse("1969-12-31")).days_since_epoch() == -1, "negative date epoch");
    require(take(Date::parse("2000-02-29")).to_string() == "2000-02-29", "Gregorian 400-year leap rule");
    const auto first = take(Date::parse("0001-01-01"));
    const auto last = take(Date::parse("9999-12-31"));
    require(take(Date::from_days(first.days_since_epoch())).to_string() == "0001-01-01", "first date");
    require(take(Date::from_days(last.days_since_epoch())).to_string() == "9999-12-31", "last date");
    require(!Date::from_days(first.days_since_epoch() - 1), "reject prior calendar year");
    require(!Date::from_days(last.days_since_epoch() + 1), "reject next calendar year");
    require(!Date::from_days(std::numeric_limits<std::int32_t>::min()), "reject extreme negative days");
    require(!Date::from_days(std::numeric_limits<std::int32_t>::max()), "reject extreme positive days");
    for (const auto input :
         {"", "0000-01-01", "1900-02-29", "2100-02-29", "2023-02-29", "2024-04-31", "2024-00-01",
          "2024-13-01", "2024-01-00", "2024-01-32", "2024-1-01", "2024/01/01", "2024-01-01Z", "abcd-ef-gh"}) {
        require(!Date::parse(input), "reject invalid date");
    }
    const auto cycle_start = take(Date::parse("2000-01-01")).days_since_epoch();
    // One complete Gregorian cycle covers every leap-year rule and month boundary.
    for (std::int32_t offset = 0; offset < 146097; ++offset) {
        const auto value = take(Date::from_days(cycle_start + offset));
        require(take(Date::parse(value.to_string())) == value, "400-year date roundtrip");
    }
}

/// Checks pre-epoch, fractional and boundary timestamp coordinates.
void timestamps() {
    using glifistore::Timestamp;
    require(take(Timestamp::parse("1970-01-01 00:00:00")).microseconds_since_epoch() == 0, "timestamp epoch");
    require(take(Timestamp::parse("1969-12-31T23:59:59.999999Z")).microseconds_since_epoch() == -1,
            "negative microseconds use floor-day conversion");
    require(take(Timestamp::from_microseconds(-1)).to_string() == "1969-12-31T23:59:59.999999Z",
            "negative timestamp formatting");
    require(take(Timestamp::parse("2024-02-29 12:34:56.1Z")).to_string() == "2024-02-29T12:34:56.100000Z",
            "fractional timestamp padding");
    const auto first = take(Timestamp::parse("0001-01-01T00:00:00Z"));
    const auto last = take(Timestamp::parse("9999-12-31T23:59:59.999999Z"));
    require(!Timestamp::from_microseconds(first.microseconds_since_epoch() - 1), "timestamp lower bound");
    require(!Timestamp::from_microseconds(last.microseconds_since_epoch() + 1), "timestamp upper bound");
    require(!Timestamp::from_microseconds(std::numeric_limits<std::int64_t>::min()),
            "timestamp int64 lower bound");
    require(!Timestamp::from_microseconds(std::numeric_limits<std::int64_t>::max()),
            "timestamp int64 upper bound");
    for (const auto input : {"0001-01-01T00:00:00Z", "9999-12-31T23:59:59.999999Z", "1970-01-01T00:00:00Z",
                             "1900-03-01T00:00:00.000001Z", "2000-02-29T23:59:59.012345Z"}) {
        const auto value = take(Timestamp::parse(input));
        require(take(Timestamp::parse(value.to_string())) == value, "timestamp exact roundtrip");
    }
    for (const auto input : {"", "2024-01-01", "2024-01-01T24:00:00", "2024-01-01T00:60:00",
                             "2024-01-01T00:00:60", "2024-01-01T00:00:00.", "2024-01-01T00:00:00.1234567",
                             "2024-01-01T00:00:00+01:00", "2024-01-01T00:00:00z", "2024-01-01T00:00:00ZZ",
                             "2023-02-29T00:00:00Z", "2024-01-01X00:00:00", "2024-01-01Taa:00:00Z"}) {
        require(!Timestamp::parse(input), "reject invalid timestamp");
    }
}

/// Checks fixed offsets have a single modulo-day identity.
void fixed_offset_times() {
    using glifistore::Time;
    using glifistore::TimestampWithZone;
    using glifistore::TimeWithZone;

    constexpr std::int64_t day = 86400000000;
    require(take(Time::parse("23:59:59.999999")).coordinate() == day - 1 &&
                take(Time::from_coordinate(0)).to_string() == "00:00:00" &&
                take(Time::parse("12:34:56.1")).to_string() == "12:34:56.100000",
            "civil clock uses exact microsecond coordinates");
    for (const auto input : {"", "0:00:00", "24:00:00", "00:60:00", "00:00:60", "00:00:00.",
                             "00:00:00.1234567", "00:00:00-03:00"}) {
        require(!Time::parse(input), "reject malformed civil clock");
    }
    require(!Time::from_coordinate(-1) && !Time::from_coordinate(day), "checked civil clock range");
    const auto midnight = take(TimeWithZone::parse("14:00:00+14:00"));
    const auto crossing = take(TimeWithZone::parse("10:00:00-14:00"));
    require(midnight == crossing &&
                std::hash<TimeWithZone>{}(midnight) == std::hash<TimeWithZone>{}(crossing) &&
                crossing.to_string() == "00:00:00+00:00",
            "fixed offsets have a single modulo-day identity");
    require(take(TimeWithZone::parse("00:00:00.1+00:01")).to_string() == "23:59:00.100000+00:00",
            "positive offset can roll back through midnight");
    for (const auto input : {"00:00:00Z", "00:00:00+14:01", "00:00:00-15:00", "00:00:00+12:60",
                             "00:00:00+1:00", "00:00:00+01:00:00", "00:00:00Europe/Rome"}) {
        require(!TimeWithZone::parse(input), "reject unsupported or invalid offset");
    }
    const auto epoch = take(TimestampWithZone::parse("1969-12-31 10:00:00-14:00"));
    const auto before_epoch = take(TimestampWithZone::parse("1970-01-01 01:29:59.999999+01:30"));
    require(epoch.coordinate() == 0 && epoch.to_string() == "1970-01-01 00:00:00+00:00" &&
                take(TimestampWithZone::parse(epoch.to_string())) == epoch &&
                before_epoch.coordinate() == -1 && before_epoch < epoch,
            "timestamp normalization crosses the civil date boundary");
    require(!TimestampWithZone::parse("0001-01-01 00:00:00+00:01") &&
                !TimestampWithZone::parse("9999-12-31 23:59:59.999999-00:01") &&
                !TimestampWithZone::parse("1970-01-01T00:00:00+00:00") &&
                !TimestampWithZone::parse("1970-01-01 00:00:00Z+00:00"),
            "timestamp zone and normalized calendar are checked");
}

/// Exercise structured predicates through binding, execution and failed private mutation.
void structured_predicates() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:", {.max_workers = 1}));
    take(database.execute("CREATE TABLE sample (n BIGINT, doc TEXT)"));
    take(database.execute("INSERT INTO sample VALUES (1, ?) ", R"({"key":[null,0]})"));
    const auto values = [&](std::string_view expressions) {
        return take(database.query("SELECT " + std::string(expressions) + " FROM sample")).rows.at(0).values;
    };
    require(values("n = ANY(ARRAY[2, NULL, 1]), n <> ALL(ARRAY[2, NULL]), "
                   "NULL < SOME(ARRAY[]), NULL > ALL(ARRAY[]), 4 >= ALL(ARRAY[4,3]), "
                   "2 <= ANY(ARRAY[NULL,1]), 2 > ALL(ARRAY[NULL,3])") ==
                std::vector<Value>{true, Value{}, false, true, true, Value{}, false},
            "quantification obeys three-valued folds including empty operands");
    require(values("ROW(NULL, 2) = ANY(ARRAY[ROW(NULL,3)]), (NULL,2) <> ALL(ARRAY[(NULL,3)]), "
                   "ROW(1,NULL) < ALL(ARRAY[(2,NULL),(1,3)]), (1,NULL) < ANY(ARRAY[(2,NULL),(1,1)])") ==
                std::vector<Value>{false, true, Value{}, true},
            "row arrays preserve component equality and ordering");
    for (const auto* sql :
         {"SELECT n = ANY(ARRAY[TRUE]) FROM sample WHERE FALSE",
          "SELECT (n,n) = ANY(ARRAY[(n,n,n)]) FROM sample", "SELECT (n,n) = ANY(ARRAY[n]) FROM sample",
          "SELECT n = ANY(ARRAY[(n,n)]) FROM sample", "SELECT n = ANY(ARRAY[1, 1/0]) FROM sample",
          "SELECT (1/0) = ANY(ARRAY[]) FROM sample"}) {
        require(!database.query(sql), "quantified array rejects invalid shapes and checked operand failures");
    }
    require(
        values("doc IS JSON OBJECT, doc IS JSON ARRAY, doc IS NOT JSON SCALAR, "
               "NULL IS NOT JSON, 'null' IS JSON SCALAR, '[]' IS JSON VALUE, '{}' IS JSON, "
               "'{}1' IS NOT JSON, JSON_EXISTS(doc,'strict $.key[0]'), JSON_EXISTS(doc,'strict $.key[2]'), "
               "JSON_EXISTS(doc,'strict $.key[0].x'), JSON_EXISTS(NULL,'strict $')") ==
            std::vector<Value>{true, false, true, Value{}, true, true, true, true, true, false, false,
                               Value{}},
        "JSON tests distinguish syntax, path existence, SQL NULL and JSON null");
    const auto valid = [&](std::string_view document) {
        return take(database.execute("SELECT ? IS JSON FROM sample", document)).rows.at(0).values.at(0);
    };
    for (const auto* document : {R"({"a":[], "a":{}, "b":[0,-1.25e+20000,true,false,null]})",
                                 R"("a\u0000\uD83D\uDE00\t\n\b")", " \r\n\t 0  "}) {
        require(valid(document) == Value{true},
                "JSON admits complete finite syntax without numeric conversion");
    }
    for (const auto* document :
         {"", "[", "[1,]", "01", "1e", "1.", "0x1", ".9", R"("\uDFFF")", R"("\uD800\u0040")",
          R"("\uDC00\uD800")", R"("\u12Aq")", R"("\v")", R"({"a":true,})", R"({1:2})"}) {
        require(valid(document) == Value{false}, "malformed JSON syntax returns false");
    }
    for (const auto* truncated : {R"("open)", R"("trailing\)", R"("\u12)", R"("\uD800\u12)", "\"\xc2",
                                  "\"\xe2\x82", "\"\xf0\x9f\x98"}) {
        require(valid(truncated) == Value{false}, "incomplete JSON strings, escapes and UTF-8 return false");
    }
    const auto escaped_key = take(database.execute(
        R"(SELECT JSON_EXISTS(?, 'strict $."\u0022\u005c\u002f\u0008\u000c\u000a\u000d\u0009"') FROM sample)",
        R"({"\"\\\/\b\f\n\r\t":0})"));
    require(escaped_key.rows.at(0).values.at(0) == Value{true},
            "all short JSON escapes match their decoded Unicode path scalars");
    for (const auto& malformed : {std::string("\"a\0b\"", 5), std::string("\"\xf0\x80\x80\x80\""),
                                  std::string("\"\xed\xa0\x80\""), std::string("\"\xc2\"")}) {
        require(valid(malformed) == Value{false}, "JSON validates raw control and multibyte encodings");
    }
    const auto exists = [&](std::string_view document) {
        return take(database.execute(R"(SELECT JSON_EXISTS(?, 'strict $."a.b"."😀"[1]') FROM sample)",
                                     document))
            .rows.at(0)
            .values.at(0);
    };
    require(exists(R"({"a\u002Eb":{"\uD83D\uDE00":[1,null]}})") == Value{true} &&
                exists(R"({"a.b":{"😀":[3,4]},"late":tru})") == Value{false} &&
                exists(R"({"A.b":{"😀":[1,null]}})") == Value{false},
            "decoded member identity is case-sensitive and late malformed input invalidates a match");
    constexpr std::string_view nested_sql = "SELECT ? IS JSON FROM sample";
    const auto nested = [](std::size_t depth) { return std::string(depth, '[') + std::string(depth, ']'); };
    require(valid(nested(64)) == Value{true}, "maximum JSON nesting is admitted");
    const auto depth_limit = database.execute(nested_sql, nested(65));
    require(!depth_limit && depth_limit.error().code == ErrorCode::limit,
            "JSON nesting overflow returns limit");
    require(!database.query(
                "SELECT JSON_EXISTS(doc,'strict $[9999999999999999999999]') FROM sample WHERE FALSE") &&
                !database.query("SELECT JSON_EXISTS(doc,'strict $.') FROM sample WHERE FALSE") &&
                !database.query("SELECT JSON_EXISTS(doc,'lax $') FROM sample WHERE FALSE") &&
                !database.query("SELECT n IS JSON FROM sample WHERE FALSE"),
            "path syntax and document type are bound on empty input");
    const auto query_path = [&](std::string_view path) {
        return database.query("SELECT JSON_EXISTS(doc,'" + std::string(path) + "') FROM sample");
    };
    for (const auto* malformed_path :
         {"strict .missing", R"(strict $."unfinished)", R"(strict $."\v")", "strict $[23"}) {
        const auto rejected_path = query_path(malformed_path);
        require(!rejected_path && rejected_path.error().code == ErrorCode::invalid_argument,
                "malformed strict path rejects with invalid_argument");
    }
    const auto unsupported_step = query_path("strict $**");
    require(!unsupported_step && unsupported_step.error().code == ErrorCode::unsupported,
            "unsupported path step rejects with unsupported");
    std::string bounded_path = "strict $.";
    bounded_path.resize(4096, 'z');
    require(take(query_path(bounded_path)).rows.at(0).values.at(0) == Value{false},
            "4096-byte path admitted");
    bounded_path.push_back('z');
    const auto over_bytes = query_path(bounded_path);
    require(!over_bytes && over_bytes.error().code == ErrorCode::limit, "4097-byte path rejected");
    bounded_path = "strict $";
    for (std::size_t step = 0; step < 64; ++step) {
        bounded_path += "[0]";
    }
    require(take(query_path(bounded_path)).rows.at(0).values.at(0) == Value{false}, "64-step path admitted");
    const auto over_steps = query_path(bounded_path + "[0]");
    require(!over_steps && over_steps.error().code == ErrorCode::limit, "65-step path rejected");
    take(database.execute("UPDATE sample SET n = CASE WHEN JSON_EXISTS(doc, 'strict $.key[0]') "
                          "THEN 11 ELSE 0 END"));
    require(values("n") == std::vector<Value>{std::int64_t{11}}, "UPDATE evaluates its bound path");
    const auto insert = database.execute("INSERT INTO sample VALUES (2,'[]'), (3, CASE WHEN "
                                         "1 = ANY(ARRAY[1,1/0]) THEN 'a' ELSE 'b' END)");
    require(!insert && values("COUNT(*)") == std::vector<Value>{std::int64_t{1}},
            "failed multirow insert preserves existing rows");
    take(database.execute("INSERT INTO sample VALUES (2,?)", nested(65)));
    const auto mutation = database.execute("UPDATE sample SET n = n+1 WHERE doc IS JSON");
    require(!mutation && mutation.error().code == ErrorCode::limit &&
                values("SUM(n)") == std::vector<Value>{std::int64_t{13}},
            "late JSON failure rolls back the private mutation");
}

/// Checks year-month interval canonical string and symmetric range.
void interval_coordinates() {
    using glifistore::DayTimeInterval;
    using glifistore::YearMonthInterval;
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    require(take(YearMonthInterval::from_coordinate(-14)).to_string() == "-1-02" &&
                take(YearMonthInterval::from_coordinate(maximum)).coordinate() == maximum &&
                !YearMonthInterval::from_coordinate(minimum),
            "year-month interval canonical string and symmetric range");
    require(take(DayTimeInterval::from_coordinate(-90061000001)).to_string() == "-1 01:01:01.000001" &&
                take(DayTimeInterval::from_coordinate(-maximum)).coordinate() == -maximum &&
                !DayTimeInterval::from_coordinate(minimum),
            "day-time interval canonical string and symmetric range");
}

} // namespace

/// Runs typed value construction, comparison, coercion and ordering cases.
int main() {
    try {
        character_array_parameters();
        decimals();
        decimal_ordering_oracle();
        dates();
        timestamps();
        fixed_offset_times();
        interval_coordinates();
        structured_predicates();
        std::cout << "Scalar type regressions passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "scalar tests: " << error.what() << '\n';
        return 1;
    }
}
