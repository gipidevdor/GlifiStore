// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/sql/parser.hpp"

#include "glifistore/sql/generated_grammar.hpp"
#include "glifistore/sql/lexer.hpp"
#include "types/temporal_precision.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace glifistore::sql {
namespace {
struct ParseFailure {
    Error error;
};

constexpr auto kContextualKeywords = std::to_array<std::string_view>(
    {"join",       "on",        "inner",     "left",    "right",    "full",    "outer",
     "cross",      "natural",   "using",     "lateral", "exists",   "rank",    "dense_rank",
     "row_number", "partition", "over",      "offset",  "rows",     "fetch",   "first",
     "next",       "only",      "order",     "asc",     "desc",     "nulls",   "last",
     "date",       "timestamp", "without",   "time",    "zone",     "decimal", "dec",
     "numeric",    "cast",      "precision", "with",    "interval", "year",    "month",
     "day",        "hour",      "minute",    "second",  "to",       "round",   "at",
     "all",        "distinct",  "having",    "min",     "max",      "between", "asymmetric",
     "symmetric",  "unknown",   "case",      "when",    "then",     "else",    "any",
     "some",       "array",     "json",      "value",   "object",   "scalar",  "json_exists",
     "end",        "in",        "like",      "escape",  "overlaps", "similar", "fulltext_match"});
constexpr auto kKeywordLengthsByInitial = [] {
    std::array<std::uint32_t, 128> masks{};
    for (const auto word : generated::reserved_keywords) {
        const auto initial = static_cast<unsigned char>(word.front());
        if (initial < masks.size() && word.size() < std::numeric_limits<std::uint32_t>::digits) {
            masks[initial] |= std::uint32_t{1} << word.size();
        }
    }
    return masks;
}();
constexpr std::size_t kMaxExpressionDepth = 128;
constexpr std::size_t kMaxJoinSources = 64;
constexpr std::size_t kMaxJoinParentheses = 16;
constexpr std::size_t kMaxJoinColumnNames = 10'000;
constexpr std::uint8_t kMaxDecimalPrecision = 18;

constexpr std::array<std::string_view, 6> kIntervalFields{"year", "month", "day", "hour", "minute", "second"};
constexpr std::array<std::uint64_t, kIntervalFields.size()> kIntervalFieldRadices{0, 12, 0, 24, 60, 60};

struct DecimalType {
    std::uint8_t precision = kMaxDecimalPrecision;
    std::uint8_t scale = 0;
};

struct IntervalType {
    IntervalQualifier fields;
    std::uint8_t fractional_seconds_precision = detail::kMaximumFractionalSecondsPrecision;
};

struct ParsedExpression {
    Expr tree;
    std::size_t height = 1;
};

struct ScopedName {
    std::string name;
    std::string qualifier;
};

struct InfixOperation {
    std::string_view name;
    int power = 0;
};

constexpr int kTruthTestPower = 3;
constexpr int kComparisonPower = 4;
constexpr int kAdditivePower = 5;
constexpr int kMultiplicativePower = 6;
constexpr int kUnaryPower = 7;

/// Fold ASCII letters without locale-dependent character conversion.
constexpr char ascii_lower(char character) noexcept {
    return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
}

/// Own the folded identifier before releasing the token input.
std::string lower(std::string_view value) {
    std::string result(value);
    for (auto& character : result) {
        character = ascii_lower(character);
    }
    return result;
}

/// Reject impossible reserved words by the initial letter's length mask.
bool could_be_reserved(std::string_view name) noexcept {
    // The lexer admits a nonempty ASCII word on this path.
    return name.size() >= std::numeric_limits<std::uint32_t>::digits ||
           (kKeywordLengthsByInitial[static_cast<unsigned char>(name.front())] &
            (std::uint32_t{1} << name.size())) != 0;
}

/// Recognize the signed minimum magnitude after ignoring leading zeroes.
bool is_minimum_bigint_magnitude(std::string_view number) noexcept {
    constexpr std::string_view kMagnitude = "9223372036854775808";
    // A numeric token may carry extra leading zeroes, but no other prefix or suffix.
    return number.ends_with(kMagnitude) && number.find_first_not_of('0') == number.size() - kMagnitude.size();
}

/// Copy runs between sparse doubled delimiters and emit one byte per pair.
std::size_t copy_sparse_escaped_suffix(char* output, std::string_view suffix, char quote,
                                       std::size_t pairs) noexcept {
    std::size_t written = 0;
    for (std::size_t pair = 1; pair < pairs; ++pair) {
        output[written++] = quote;
        suffix.remove_prefix(2);
        const auto run = suffix.find(quote);
        if (run != 0) {
            std::memcpy(output + written, suffix.data(), run);
            written += run;
            suffix.remove_prefix(run);
        }
    }
    output[written++] = quote;
    suffix.remove_prefix(2);
    if (!suffix.empty()) {
        std::memcpy(output + written, suffix.data(), suffix.size());
    }
    return written + suffix.size();
}

/// Allocate the exact decoded extent and choose sparse or dense delimiter collapse.
std::string unquote(std::string_view input) {
    const auto body = input.substr(1, input.size() - 2);
    const char quote = input.front();
    const auto first_quote = body.find(quote);
    if (first_quote == std::string_view::npos) {
        return std::string(body);
    }
    // The lexer only returns a complete quoted token when interior delimiters are paired.
    const auto suffix = body.substr(first_quote);
    const auto pairs = static_cast<std::size_t>(std::ranges::count(suffix, quote)) / 2;
    std::string result;
    result.resize_and_overwrite(body.size() - pairs, [body, quote, first_quote, pairs](char* output,
                                                                                       std::size_t) noexcept {
        if (first_quote != 0) {
            std::memcpy(output, body.data(), first_quote);
        }
        constexpr std::size_t kMinimumBytesPerSparsePair = 128;
        if (pairs <= (body.size() - first_quote) / kMinimumBytesPerSparsePair) {
            return first_quote +
                   copy_sparse_escaped_suffix(output + first_quote, body.substr(first_quote), quote, pairs);
        }
        std::size_t written = first_quote;
        for (std::size_t index = first_quote; index < body.size();) {
            const char byte = body[index];
            output[written++] = byte;
            index += 1 + static_cast<std::size_t>(byte == quote);
        }
        return written;
    });
    return result;
}

class Parser {
  public:
    /// Borrow the token stream only for the lifetime of the parser.
    explicit Parser(const std::vector<Token>& tokens) : tokens_(tokens) {}

    /// Dispatch the leading verb and require the end marker after one statement.
    Statement run() {
        Statement statement;
        if (take("create")) {
            statement = create_table();
        } else if (take("insert")) {
            statement = insert();
        } else if (take("select")) {
            statement = select();
        } else if (take("update")) {
            statement = update();
        } else if (take("delete")) {
            statement = erase();
        } else {
            fail("expected CREATE, INSERT, SELECT, UPDATE or DELETE");
        }
        take(";");
        if (current().kind != TokenKind::end) {
            fail("only one SQL statement is accepted; unexpected trailing token");
        }
        return statement;
    }

  private:
    /// Borrow the cursor token from the end-terminated stream.
    const Token& current() const {
        return tokens_[cursor_];
    }

    /// Attach the current token's original byte offset to the diagnostic.
    [[noreturn]] void fail(std::string message, ErrorCode code = ErrorCode::syntax) const {
        throw ParseFailure{Error{code, std::move(message), current().offset}};
    }

    /// Compare equal-length unquoted tokens in ASCII without allocating a folded copy.
    static bool matches(const Token& token, std::string_view text) {
        if (token.kind == TokenKind::quoted_identifier || token.text.size() != text.size()) {
            return false;
        }
        unsigned difference = 0;
        for (std::size_t index = 0; index < text.size(); ++index) {
            difference |= static_cast<unsigned>(static_cast<unsigned char>(ascii_lower(token.text[index]))) ^
                          static_cast<unsigned char>(text[index]);
        }
        return difference == 0;
    }

    /// Compare the cursor token without advancing the stream.
    bool matches(std::string_view text) const {
        return matches(current(), text);
    }

    /// Advance exactly one token on a successful match.
    bool take(std::string_view text) {
        if (matches(text)) {
            ++cursor_;
            return true;
        }
        return false;
    }

    /// Require the token at the current cursor and retain its offset on failure.
    void expect(std::string_view text) {
        if (!take(text)) {
            fail("expected '" + std::string(text) + "'");
        }
    }

    /// Decode quoted names or fold unquoted names before the contextual keyword check.
    std::string identifier() {
        if (current().kind == TokenKind::quoted_identifier) {
            auto name = unquote(current().text);
            if (name.empty()) {
                fail("empty quoted identifier");
            }
            ++cursor_;
            return name;
        }
        if (current().kind != TokenKind::identifier) {
            fail("expected identifier");
        }
        auto name = lower(current().text);
        if (could_be_reserved(name) && generated::is_reserved_keyword(name) &&
            std::ranges::find(kContextualKeywords, name) == kContextualKeywords.end()) {
            fail("expected identifier");
        }
        ++cursor_;
        return name;
    }

    /// Split the optional leading qualifier from its identifier.
    ScopedName scoped_name() {
        auto name = identifier();
        if (take(".")) {
            return {identifier(), std::move(name)};
        }
        return {std::move(name), {}};
    }

    /// Retain a relation qualifier only in the SELECT column grammar.
    ParsedExpression column_prefix() {
        if (!select_columns_) {
            return {node(Expression::Kind::column, identifier())};
        }
        auto name = scoped_name();
        auto column = node(Expression::Kind::column, std::move(name.name));
        if (!name.qualifier.empty()) {
            column->qualifier = std::make_shared<const std::string>(std::move(name.qualifier));
        }
        return {std::move(column)};
    }

    /// Recognize the admitted aliases through the same DECIMAL type path.
    bool take_decimal_type_name() {
        return take("decimal") || take("dec") || take("numeric");
    }

    /// Consume an entire unsigned token before applying the declared precision bounds.
    [[nodiscard]] std::uint8_t type_precision(std::uint8_t minimum, std::uint8_t maximum,
                                              std::string_view diagnostic) {
        const auto token = current();
        if (token.kind != TokenKind::number) {
            fail(std::string(diagnostic));
        }
        unsigned value = 0;
        const auto end = token.text.data() + token.text.size();
        const auto conversion = std::from_chars(token.text.data(), end, value);
        if (conversion.ec != std::errc{} || conversion.ptr != end || value < minimum || value > maximum) {
            fail(std::string(diagnostic));
        }
        ++cursor_;
        return static_cast<std::uint8_t>(value);
    }

    /// Default to full precision and constrain an explicit scale by the parsed precision.
    [[nodiscard]] DecimalType decimal_type() {
        DecimalType type;
        if (take("(")) {
            type.precision = type_precision(1, kMaxDecimalPrecision, "DECIMAL precision must be 1..18");
            if (take(",")) {
                type.scale = type_precision(0, type.precision, "DECIMAL scale must be 0..precision");
            }
            expect(")");
        }
        return type;
    }

    /// Limit fractional precision to the microsecond representation.
    [[nodiscard]] std::uint8_t fractional_seconds_precision() {
        return type_precision(0, detail::kMaximumFractionalSecondsPrecision,
                              "fractional seconds precision must be 0..6");
    }

    /// Resolve optional fractional precision and zone spelling to the concrete clock type.
    void datetime_type(Column& column, bool time) {
        if (take("(")) {
            column.fractional_seconds_precision = fractional_seconds_precision();
            expect(")");
        }
        const bool with_zone = take("with");
        if (with_zone || take("without")) {
            expect("time");
            expect("zone");
        }
        if (time) {
            column.type = with_zone ? SqlType::time_with_zone : SqlType::time;
        } else {
            column.type = with_zone ? SqlType::timestamp_with_zone : SqlType::timestamp;
        }
    }

    /// Map admitted field names to the ordered interval field domain.
    [[nodiscard]] IntervalField interval_field() {
        for (std::size_t index = 0; index < kIntervalFields.size(); ++index) {
            if (take(kIntervalFields[index])) {
                return static_cast<IntervalField>(index);
            }
        }
        fail("expected INTERVAL field YEAR, MONTH, DAY, HOUR, MINUTE or SECOND");
    }

    /// Read leading precision before checking the optional same-family trailing field.
    [[nodiscard]] IntervalType interval_qualifier() {
        const auto first = interval_field();
        IntervalType type{.fields = {first, first}};
        if (take("(")) {
            type.fields.leading_precision = type_precision(1, detail::kMaximumIntervalLeadingPrecision,
                                                           "INTERVAL leading precision must be 1..19");
            if (first == IntervalField::second && take(",")) {
                type.fractional_seconds_precision = fractional_seconds_precision();
            }
            expect(")");
        }
        if (!take("to")) {
            return type;
        }
        const auto last = interval_field();
        if (first >= last || (first < IntervalField::day && last >= IntervalField::day)) {
            fail("invalid INTERVAL field range");
        }
        type.fields.last = last;
        if (last == IntervalField::second && take("(")) {
            type.fractional_seconds_precision = fractional_seconds_precision();
            expect(")");
        }
        return type;
    }

    /// Store the full interval span implicitly and keep explicit narrower endpoints.
    void interval_type(Column& column) {
        const auto [fields, fraction] = interval_qualifier();
        column.type =
            fields.first < IntervalField::day ? SqlType::year_month_interval : SqlType::day_time_interval;
        column.fractional_seconds_precision = fraction;
        column.interval_qualifier.leading_precision = fields.leading_precision;
        if (!detail::is_full_interval_qualifier(column.type, fields.first, fields.last)) {
            column.interval_qualifier.first = fields.first;
            column.interval_qualifier.last = fields.last;
        }
    }

    /// Build columns in declaration order and check the table's optional storage clause.
    CreateTable create_table() {
        expect("table");
        CreateTable result;
        result.table = identifier();
        expect("(");
        do {
            Column column;
            column.name = identifier();
            if (take("bigint") || take("integer") || take("int")) {
                column.type = SqlType::bigint;
            } else if (take("double")) {
                take("precision");
                column.type = SqlType::real;
            } else if (take("real")) {
                column.type = SqlType::real;
            } else if (take("text")) {
                column.type = SqlType::text;
            } else if (take("varchar")) {
                column.type = SqlType::text;
                expect("(");
                std::uint32_t length = 0;
                const auto token = current();
                const auto conversion =
                    std::from_chars(token.text.data(), token.text.data() + token.text.size(), length);
                if (token.kind != TokenKind::number || conversion.ec != std::errc{} ||
                    conversion.ptr != token.text.data() + token.text.size() || length == 0) {
                    fail("VARCHAR length must be a positive 32-bit integer");
                }
                column.max_length = length;
                ++cursor_;
                expect(")");
            } else if (take("boolean") || take("bool")) {
                column.type = SqlType::boolean;
            } else if (take("date")) {
                column.type = SqlType::date;
            } else if (take("time")) {
                datetime_type(column, true);
            } else if (take("timestamp")) {
                datetime_type(column, false);
            } else if (take("interval")) {
                interval_type(column);
            } else if (take_decimal_type_name()) {
                const auto type = decimal_type();
                column.type = SqlType::decimal;
                column.decimal_precision = type.precision;
                column.decimal_scale = type.scale;
            } else {
                fail("unsupported SQL type; supported types are BIGINT, DOUBLE, TEXT, VARCHAR, BOOLEAN, "
                     "DATE, TIME, TIMESTAMP, INTERVAL and DECIMAL",
                     ErrorCode::unsupported);
            }
            bool has_nullability = false;
            while (matches("primary") || matches("not") || matches("null")) {
                if (take("primary")) {
                    expect("key");
                    if (column.primary_key) {
                        fail("duplicate PRIMARY KEY clause");
                    }
                    if (has_nullability && column.nullable) {
                        fail("PRIMARY KEY cannot be nullable");
                    }
                    column.primary_key = true;
                    column.nullable = false;
                } else {
                    if (has_nullability) {
                        fail("duplicate nullability clause");
                    }
                    has_nullability = true;
                    const bool not_null = take("not");
                    expect("null");
                    if (!not_null && column.primary_key) {
                        fail("PRIMARY KEY cannot be nullable");
                    }
                    column.nullable = !not_null;
                }
            }
            result.columns.push_back(std::move(column));
            if (result.columns.size() > 10000) {
                fail("table exceeds 10000 columns", ErrorCode::limit);
            }
        } while (take(","));
        expect(")");
        if (take("storage")) {
            if (take("row")) {
                result.storage = StorageMode::row;
            } else if (take("column")) {
                result.storage = StorageMode::column;
            } else if (take("hybrid")) {
                result.storage = StorageMode::hybrid;
            } else if (take("auto")) {
                fail("STORAGE AUTO is deferred until workload adaptation is implemented",
                     ErrorCode::unsupported);
            } else {
                fail("expected ROW, COLUMN or HYBRID storage mode");
            }
        }
        return result;
    }

    /// Transfer the checked scalar into the AST or attach its diagnostic to the cursor.
    template <typename T>
        requires std::constructible_from<Value, T>
    [[nodiscard]] Value scalar_value(Result<T> value) {
        if (!value) {
            fail(std::move(value.error().message));
        }
        return std::move(*value);
    }

    /// Distinguish civil and zoned forms from the suffix beyond the fixed fields.
    [[nodiscard]] Value temporal_value(bool date, bool time, std::string_view body) {
        if (date) {
            return scalar_value(Date::parse(body));
        }
        if (time) {
            if (body.find_first_of("+-", 8) != std::string_view::npos) {
                return scalar_value(TimeWithZone::parse(body));
            }
            return scalar_value(Time::parse(body));
        }
        if (body.size() < 19 || body[10] != ' ' || body.ends_with('Z')) {
            fail("TIMESTAMP literal requires YYYY-MM-DD HH:MM:SS[.ffffff][+/-HH:MM]");
        }
        if (body.find_first_of("+-", 19) != std::string_view::npos) {
            return scalar_value(TimestampWithZone::parse(body));
        }
        return scalar_value(Timestamp::parse(body));
    }

    /// Parse the borrowed token body as a typed literal and then advance the cursor.
    [[nodiscard]] ParsedExpression temporal_literal() {
        const bool date = take("date");
        const bool time = !date && take("time");
        if (!date && !time) {
            expect("timestamp");
        }
        // The accepted scalar formats contain no quote characters.
        const auto token = current().text;
        auto result = node(Expression::Kind::literal);
        result->literal = temporal_value(date, time, token.substr(1, token.size() - 2));
        ++cursor_;
        return {std::move(result)};
    }

    /// Require a quoted body after the contextual INTERVAL token and optional sign.
    [[nodiscard]] bool interval_literal_ahead() const {
        const auto& next = tokens_[cursor_ + 1];
        return next.kind == TokenKind::string ||
               (next.kind == TokenKind::symbol && (next.text == "+" || next.text == "-") &&
                tokens_[cursor_ + 2].kind == TokenKind::string);
    }

    /// Consume the leading unsigned field without copying its suffix.
    [[nodiscard]] std::uint64_t interval_digits(std::string_view& body) {
        std::uint64_t value = 0;
        const auto conversion = std::from_chars(body.data(), body.data() + body.size(), value);
        if (conversion.ec != std::errc{}) {
            fail("INTERVAL field requires an unsigned integer in range");
        }
        body.remove_prefix(static_cast<std::size_t>(conversion.ptr - body.data()));
        return value;
    }

    /// Accumulate checked field units in order and scale the admitted fractional tail.
    [[nodiscard]] std::int64_t interval_coordinate(std::string_view body, IntervalField first,
                                                   IntervalField last, bool negative) {
        constexpr auto kMaxMagnitude = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
        std::uint64_t magnitude = 0;
        for (auto index = std::to_underlying(first); index <= std::to_underlying(last); ++index) {
            if (index != std::to_underlying(first)) {
                constexpr std::array<char, kIntervalFields.size()> kSeparators{'\0', '-', '\0',
                                                                               ' ',  ':', ':'};
                if (!body.starts_with(kSeparators[index])) {
                    fail("INTERVAL literal does not match the field separators for its qualifier");
                }
                body.remove_prefix(1);
            }
            const auto part = interval_digits(body);
            if (index != std::to_underlying(first) && part >= kIntervalFieldRadices[index]) {
                fail("INTERVAL subordinate field exceeds its radix");
            }
            const auto unit = detail::kIntervalFieldUnits[index];
            if (part > (kMaxMagnitude - magnitude) / unit) {
                fail("INTERVAL literal exceeds the 64-bit coordinate range");
            }
            magnitude += part * unit;
        }
        if (last == IntervalField::second && body.starts_with('.')) {
            body.remove_prefix(1);
            const auto digits = body.size();
            if (digits == 0 || digits > 6) {
                fail("INTERVAL fractional seconds require one to six digits");
            }
            auto fraction = interval_digits(body);
            if (!body.empty()) {
                fail("invalid INTERVAL fractional seconds");
            }
            for (auto position = digits; position < 6; ++position) {
                fraction *= 10;
            }
            if (fraction > kMaxMagnitude - magnitude) {
                fail("INTERVAL literal exceeds the 64-bit coordinate range");
            }
            magnitude += fraction;
        }
        if (!body.empty()) {
            fail("INTERVAL literal contains fields outside its qualifier");
        }
        const auto coordinate = static_cast<std::int64_t>(magnitude);
        return negative ? -coordinate : coordinate;
    }

    /// Accept one sign, then validate the qualifier and coordinate before storing the typed literal.
    [[nodiscard]] ParsedExpression interval_literal() {
        expect("interval");
        bool negative = take("-");
        const bool outer_sign = negative || take("+");
        const auto token = current().text;
        auto body = token.substr(1, token.size() - 2);
        if (body.starts_with('+') || body.starts_with('-')) {
            if (outer_sign) {
                fail("INTERVAL literal accepts a single sign");
            }
            negative = body.front() == '-';
            body.remove_prefix(1);
        }
        ++cursor_;
        const auto [fields, fraction] = interval_qualifier();
        const auto coordinate = interval_coordinate(body, fields.first, fields.last, negative);
        if (!detail::interval_coordinate_matches(coordinate, fields, fraction)) {
            fail("INTERVAL literal exceeds its declared precision");
        }
        auto result = node(Expression::Kind::literal);
        if (fields.first < IntervalField::day) {
            result->literal = scalar_value(YearMonthInterval::from_coordinate(coordinate));
        } else {
            result->literal = scalar_value(DayTimeInterval::from_coordinate(coordinate));
        }
        return {std::move(result)};
    }

    /// Parse the operand before reading the destination precision and scale.
    [[nodiscard]] ParsedExpression cast_decimal() {
        expect("cast");
        expect("(");
        auto cast = node(Expression::Kind::cast_decimal);
        auto child = expression(1);
        expect("as");
        if (!take_decimal_type_name()) {
            fail("only CAST to DECIMAL is supported", ErrorCode::unsupported);
        }
        const auto type = decimal_type();
        cast->decimal_precision = type.precision;
        cast->decimal_scale = type.scale;
        expect(")");
        return with_child(std::move(cast), std::move(child));
    }

    /// Preserve the value and optional scale as children of one checked expression.
    [[nodiscard]] ParsedExpression round_decimal() {
        expect("round");
        expect("(");
        auto round = node(Expression::Kind::round_decimal);
        auto child = expression(1);
        if (!take(",")) {
            expect(")");
            return with_child(std::move(round), std::move(child));
        }
        auto scale = expression(1);
        expect(")");
        const auto height = parent_height(std::max(child.height, scale.height));
        round->children.reserve(2);
        round->children.push_back(std::move(child.tree));
        round->children.push_back(std::move(scale.tree));
        return {std::move(round), height};
    }

    /// Collect supplied VALUES rows in order and bound reservations by the preceding row width.
    Insert insert() {
        expect("into");
        Insert result;
        result.table = identifier();
        if (take("(")) {
            do {
                result.columns.push_back(identifier());
            } while (take(","));
            expect(")");
        }
        expect("values");
        do {
            expect("(");
            auto first = expression();
            std::vector<Expr> row;
            if (!result.rows.empty() && result.rows.back().size() > 1) {
                constexpr std::size_t kMaxRowReservation = 16;
                row.reserve(std::min(result.rows.back().size(), kMaxRowReservation));
            }
            row.push_back(std::move(first));
            while (take(",")) {
                row.push_back(expression());
            }
            expect(")");
            result.rows.push_back(std::move(row));
        } while (take(","));
        return result;
    }

    /// Consume a quantifier only when lookahead rules out using its word as a projection.
    bool distinct_projection() {
        const bool distinct = matches("distinct");
        if (!distinct && !matches("all")) {
            return false;
        }
        ++cursor_;
        const auto operation = infix();
        if (operation.name == "between" || operation.name == "in" || operation.name == "like") {
            // A projection boundary cannot begin the right operand of these predicates.
            const auto& next = tokens_[cursor_ + 1];
            if (matches(next, "from") || matches(next, "as") || matches(next, ",") || matches(next, ".")) {
                return distinct;
            }
        }
        const bool explicit_column =
            matches("from") || matches("as") || matches(",") || matches(".") ||
            (operation.power > 0 && !matches("+") && !matches("-") && !matches("*") && !matches("overlaps") &&
             (!matches("at") || matches(tokens_[cursor_ + 1], "time")));
        bool multiplication = false;
        if (take("*")) {
            multiplication = !matches("from") && !matches("as") && !matches(",");
            --cursor_;
        }
        if (explicit_column || multiplication) {
            --cursor_;
            return false;
        }
        return distinct;
    }

    /// Recognize the three-token qualified wildcard without consuming it.
    bool qualified_star_ahead() const {
        return (current().kind == TokenKind::identifier || current().kind == TokenKind::quoted_identifier) &&
               matches(tokens_[cursor_ + 1], ".") && matches(tokens_[cursor_ + 2], "*");
    }

    /// Recognize the optional partitioned join operand suffix before alias parsing.
    bool partitioned_operand_ahead() const {
        return matches("partition") && matches(tokens_[cursor_ + 1], "by");
    }

    /// Distinguish a bare alias from recognized clause and relation boundaries.
    bool implicit_table_alias(bool join_condition_pending) const {
        if (current().kind == TokenKind::quoted_identifier) {
            return true;
        }
        if (current().kind != TokenKind::identifier || partitioned_operand_ahead()) {
            return false;
        }
        if (join_condition_pending &&
            (matches("on") || (matches("using") && matches(tokens_[cursor_ + 1], "(")))) {
            return false;
        }
        constexpr std::array<std::string_view, 19> clause_starts{
            "where",     "group",  "having", "order",       "offset", "fetch",   "join",
            "inner",     "left",   "right",  "full",        "cross",  "natural", "union",
            "intersect", "except", "window", "tablesample", "limit"};
        return std::ranges::none_of(clause_starts, [&](std::string_view word) { return matches(word); });
    }

    /// Charge each leaf before parsing an independent operand or allocating its names.
    void admit_join_source(std::size_t& sources) const {
        if (sources == kMaxJoinSources) {
            fail("JOIN exceeds " + std::to_string(kMaxJoinSources) + " sources", ErrorCode::limit);
        }
        ++sources;
    }

    /// Parse a nonempty column list in encounter order, with binding left to the operand schema.
    std::vector<std::string> join_column_names() {
        std::vector<std::string> names;
        do {
            if (names.size() == kMaxJoinColumnNames) {
                fail("JOIN column list exceeds 10000 names", ErrorCode::limit);
            }
            names.push_back(identifier());
        } while (take(","));
        expect(")");
        return names;
    }

    /// Parse one named, derived or parenthesized joined operand before admitting its siblings.
    TableReference table_factor(std::size_t& sources, std::size_t depth, bool join_condition_pending) {
        const bool lateral = matches("lateral") && matches(tokens_[cursor_ + 1], "(");
        if (lateral) {
            ++cursor_;
        }
        TableReference result;
        if (!take("(")) {
            admit_join_source(sources);
            result.table = identifier();
            if (take("as") || implicit_table_alias(join_condition_pending)) {
                result.alias = identifier();
            }
        } else if (lateral || matches("select")) {
            admit_join_source(sources);
            begin_nested_select();
            result.kind = TableReference::Kind::derived;
            result.lateral = lateral;
            result.query = std::make_shared<const Select>(select());
            expect(")");
            --subquery_depth_;
            if (!take("as") && !implicit_table_alias(join_condition_pending)) {
                fail("derived table requires a correlation name");
            }
            result.alias = identifier();
        } else {
            if (depth == kMaxJoinParentheses) {
                fail("JOIN exceeds 16 levels of table parentheses", ErrorCode::limit);
            }
            result = table_reference(sources, depth + 1);
            if (result.kind != TableReference::Kind::joined) {
                fail("expected joined table inside parentheses");
            }
            expect(")");
        }
        if (!result.alias.empty() && take("(")) {
            result.column_aliases = join_column_names();
        }
        if (partitioned_operand_ahead()) {
            fail("partitioned join operands are unsupported", ErrorCode::unsupported);
        }
        return result;
    }

    /// Create a binary tree node, preserving both operands' namespaces for execution.
    static TableReference joined(TableReference&& left, Join&& join, TableReference&& right) {
        return {.kind = TableReference::Kind::joined,
                .left = std::make_shared<const TableReference>(std::move(left)),
                .right = std::make_shared<const TableReference>(std::move(right)),
                .join = std::move(join)};
    }

    /// Read each explicit operator without treating the comma list as one of its operands.
    Join join_operator() {
        Join result;
        result.natural = take("natural");
        if (!result.natural && take("cross")) {
            result.kind = Join::Kind::cross;
        } else if (take("left")) {
            result.kind = Join::Kind::left;
        } else if (take("right")) {
            result.kind = Join::Kind::right;
        } else if (take("full")) {
            result.kind = Join::Kind::full;
        } else {
            take("inner");
        }
        if (result.kind == Join::Kind::left || result.kind == Join::Kind::right ||
            result.kind == Join::Kind::full) {
            take("outer");
        }
        expect("join");
        return result;
    }

    /// Delay each qualified operator until its right operand and trailing condition are read.
    TableReference table_reference(std::size_t& sources, std::size_t depth) {
        struct PendingJoin {
            TableReference left;
            Join join;
        };

        std::vector<PendingJoin> pending;
        auto left = table_factor(sources, depth, false);
        for (;;) {
            if (matches("join") || matches("inner") || matches("left") || matches("right") ||
                matches("full") || matches("cross") || matches("natural")) {
                auto join = join_operator();
                if (join.kind != Join::Kind::cross && !join.natural) {
                    pending.emplace_back(std::move(left), std::move(join));
                    left = table_factor(sources, depth, true);
                } else {
                    auto right = table_factor(sources, depth, !pending.empty());
                    left = joined(std::move(left), std::move(join), std::move(right));
                }
                continue;
            }
            if (pending.empty()) {
                return left;
            }
            auto& parent = pending.back();
            if (take("using")) {
                expect("(");
                parent.join.using_columns = join_column_names();
                if (take("as")) {
                    parent.join.using_alias = identifier();
                }
            } else {
                expect("on");
                parent.join.on = expression();
            }
            left = joined(std::move(parent.left), std::move(parent.join), std::move(left));
            pending.pop_back();
        }
    }

    /// Commas cross complete explicit joined operands and therefore have lower precedence.
    void select_sources(Select& result) {
        std::size_t sources = 0;
        auto source = table_reference(sources, 0);
        while (take(",")) {
            auto right = table_reference(sources, 0);
            source = joined(std::move(source), {.kind = Join::Kind::cross}, std::move(right));
        }
        if (source.kind == TableReference::Kind::named && source.column_aliases.empty()) {
            result.table = std::move(source.table);
            result.table_alias = std::move(source.alias);
        } else {
            result.from = std::make_shared<const TableReference>(std::move(source));
        }
    }

    /// Parse projections and subsequent clauses in SQL order while preserving aliases.
    Select select() {
        Select result;
        auto* const parent = std::exchange(select_block_, &result);
        const auto parent_expression_height = std::exchange(block_expression_height_, 1);
        select_columns_ = true;
        result.distinct = distinct_projection();
        do {
            if (take("*")) {
                result.projections.push_back(node(Expression::Kind::star));
            } else if (qualified_star_ahead()) {
                auto qualifier = identifier();
                expect(".");
                expect("*");
                auto star = node(Expression::Kind::star);
                star->qualifier = std::make_shared<const std::string>(std::move(qualifier));
                result.projections.push_back(std::move(star));
            } else {
                result.projections.push_back(expression());
            }
            result.aliases.push_back(take("as") ? identifier() : std::string{});
        } while (take(","));
        expect("from");
        select_sources(result);
        if (take("where")) {
            result.where = expression();
        }
        if (take("group")) {
            expect("by");
            do {
                auto column = scoped_name();
                if (!column.qualifier.empty() && result.group_by_qualifiers.empty()) {
                    result.group_by_qualifiers.resize(result.group_by.size());
                }
                if (!result.group_by_qualifiers.empty() || !column.qualifier.empty()) {
                    result.group_by_qualifiers.push_back(std::move(column.qualifier));
                }
                result.group_by.push_back(std::move(column.name));
            } while (take(","));
        }
        if (take("having")) {
            result.having = expression();
        }
        if (take("order")) {
            expect("by");
            do {
                auto column = scoped_name();
                SortKey key;
                key.name = std::move(column.name);
                key.qualifier = std::move(column.qualifier);
                const auto options = ordering_options();
                key.descending = options.descending;
                key.nulls_first = options.nulls_first;
                result.order_by.push_back(std::move(key));
            } while (take(","));
        }
        if (take("offset")) {
            result.offset = row_count();
            row_unit();
        }
        if (take("fetch")) {
            if (!take("first")) {
                expect("next");
            }
            if (matches("row") || matches("rows")) {
                result.fetch = node(Expression::Kind::literal);
                result.fetch->literal = std::int64_t{1};
            } else {
                result.fetch = row_count();
            }
            const bool percentage = take("percent");
            row_unit();
            if (take("with")) {
                expect("ties");
                fail("FETCH WITH TIES is unsupported", ErrorCode::unsupported);
            }
            expect("only");
            if (percentage) {
                fail("FETCH PERCENT is unsupported", ErrorCode::unsupported);
            }
        }
        select_block_ = parent;
        completed_block_height_ = std::exchange(block_expression_height_, parent_expression_height);
        return result;
    }

    /// Share the count and depth budget between expression and derived SELECT blocks.
    void begin_nested_select() {
        if (!select_block_) {
            fail("subqueries are supported in SELECT", ErrorCode::unsupported);
        }
        if (subquery_count_ >= 16 || subquery_depth_ >= 4) {
            fail("SELECT exceeds subquery count or nesting limit", ErrorCode::limit);
        }
        ++subquery_count_;
        ++subquery_depth_;
        expect("select");
    }

    /// Admit a nested SELECT before descending and retain its direct source dependency.
    ParsedExpression nested_select(std::string mode) {
        begin_nested_select();
        auto expression = node(Expression::Kind::subquery, std::move(mode));
        expression->subquery = std::make_shared<const Select>(select());
        expect(")");
        --subquery_depth_;
        select_block_->subqueries.push_back(expression->subquery);
        return {std::move(expression), parent_height(completed_block_height_)};
    }

    /// Admit only an integral token or placeholder as a pagination count.
    Expr row_count() {
        if (!matches("?") && (current().kind != TokenKind::number ||
                              current().text.find_first_of(".eE") != std::string_view::npos)) {
            fail("row count must be a nonnegative BIGINT literal or '?' parameter");
        }
        return prefix(kUnaryPower).tree;
    }

    /// Accept either standard spelling of the row unit.
    void row_unit() {
        if (!take("row")) {
            expect("rows");
        }
    }

    /// Retain target assignments and the optional predicate in encounter order.
    Update update() {
        Update result;
        result.table = identifier();
        expect("set");
        do {
            auto name = identifier();
            expect("=");
            result.assignments.push_back({std::move(name), expression()});
        } while (take(","));
        if (take("where")) {
            result.where = expression();
        }
        return result;
    }

    /// Parse the source relation name before the optional predicate.
    Delete erase() {
        expect("from");
        Delete result;
        result.table = identifier();
        if (take("where")) {
            result.where = expression();
        }
        return result;
    }

    /// Charge the global expression node cap before allocating each node.
    Expr node(Expression::Kind kind, std::string name = {}) {
        if (++node_count_ > 8192) {
            fail("SQL exceeds 8192 expression nodes", ErrorCode::limit);
        }
        auto value = std::make_shared<Expression>();
        value->kind = kind;
        value->name = std::move(name);
        return value;
    }

    /// Select binding powers with bounded lookahead for compound predicates.
    InfixOperation infix() const {
        const auto& token = current();
        if (token.kind == TokenKind::identifier) {
            if (matches("or")) {
                return {"or", 1};
            }
            if (matches("and")) {
                return {"and", 2};
            }
            if (matches("is")) {
                const auto& next = tokens_[cursor_ + 1];
                const auto& target = matches(next, "not") ? tokens_[cursor_ + 2] : next;
                if (matches(target, "true") || matches(target, "false") || matches(target, "unknown")) {
                    return {"truth test", kTruthTestPower};
                }
                return {"is", kComparisonPower};
            }
            if (matches("at")) {
                return {"at", kUnaryPower};
            }
            if (matches("between")) {
                return {"between", kComparisonPower};
            }
            if (matches("in")) {
                return {"in", kComparisonPower};
            }
            if (matches("overlaps")) {
                return {"overlaps", kComparisonPower};
            }
            if (matches("like")) {
                return {"like", kComparisonPower};
            }
            if (matches("similar") && matches(tokens_[cursor_ + 1], "to")) {
                return {"similar to", kComparisonPower};
            }
            if (matches("not")) {
                const auto& next = tokens_[cursor_ + 1];
                if (matches(next, "between")) {
                    return {"not between", kComparisonPower};
                }
                if (matches(next, "in")) {
                    return {"not in", kComparisonPower};
                }
                if (matches(next, "like")) {
                    return {"not like", kComparisonPower};
                }
                if (matches(next, "similar") && matches(tokens_[cursor_ + 2], "to")) {
                    return {"not similar to", kComparisonPower};
                }
            }
            return {};
        }
        if (token.kind != TokenKind::symbol) {
            return {};
        }
        const auto operation = token.text;
        if (operation == "=" || operation == "!=" || operation == "<>" || operation == "<" ||
            operation == "<=" || operation == ">" || operation == ">=") {
            return {operation, kComparisonPower};
        }
        if (operation == "+" || operation == "-") {
            return {operation, kAdditivePower};
        }
        if (operation == "*" || operation == "/") {
            return {operation, kMultiplicativePower};
        }
        return {};
    }

    /// Reject an overheight child before constructing the parent height.
    std::size_t parent_height(std::size_t child_height) const {
        if (child_height >= kMaxExpressionDepth) {
            fail("SQL expression nesting exceeds 128", ErrorCode::limit);
        }
        return child_height + 1;
    }

    /// Move one child into the parent and carry its checked height.
    ParsedExpression with_child(Expr parent, ParsedExpression child) {
        const auto height = parent_height(child.height);
        parent->children.push_back(std::move(child.tree));
        return {std::move(parent), height};
    }

    /// Retain the two operands and their maximum checked height.
    ParsedExpression with_operands(Expr parent, ParsedExpression left, ParsedExpression right) {
        const auto height = parent_height(std::max(left.height, right.height));
        parent->children.reserve(2);
        parent->children.push_back(std::move(left.tree));
        parent->children.push_back(std::move(right.tree));
        return {std::move(parent), height};
    }

    /// Start precedence climbing at the weakest supported binding power.
    Expr expression() {
        auto parsed = expression(1);
        block_expression_height_ = std::max(block_expression_height_, parsed.height);
        return std::move(parsed.tree);
    }

    /// Canonicalize the truth literal and guard unparenthesized predicate chaining.
    ParsedExpression truth_test(ParsedExpression operand) {
        auto test = node(Expression::Kind::truth_test, take("not") ? "is not" : "is");
        if (take("true")) {
            test->literal = true;
        } else if (take("false")) {
            test->literal = false;
        } else {
            expect("unknown");
        }
        if (infix().power >= kTruthTestPower) {
            fail("a truth test result requires parentheses before another predicate");
        }
        return with_child(std::move(test), std::move(operand));
    }

    /// Retain the tested value and candidates in order while bounding the combined AST height.
    ParsedExpression in_list_expression(ParsedExpression value, InfixOperation operation) {
        if (operation.name == "not in") {
            expect("in");
        }
        expect("(");
        if (matches("select")) {
            if (value.tree->kind == Expression::Kind::row_value) {
                fail("IN subquery requires a scalar left operand", ErrorCode::unsupported);
            }
            auto nested = nested_select(std::string(operation.name));
            nested.height = std::max(nested.height, parent_height(value.height));
            nested.tree->children.push_back(std::move(value.tree));
            return nested;
        }
        auto predicate = node(Expression::Kind::in_list, std::string{operation.name});
        auto height = parent_height(value.height);
        const bool row_value = value.tree->kind == Expression::Kind::row_value;
        predicate->children.push_back(std::move(value.tree));
        do {
            auto candidate = expression(1);
            if (row_value != (candidate.tree->kind == Expression::Kind::row_value)) {
                fail("IN requires consistently scalar or row operands");
            }
            height = std::max(height, parent_height(candidate.height));
            predicate->children.push_back(std::move(candidate.tree));
        } while (take(","));
        expect(")");
        return {std::move(predicate), height};
    }

    /// Recognize a quantified array only after a comparison symbol and the complete opening prefix.
    bool array_quantifier_ahead() const {
        return (matches("any") || matches("some") || matches("all")) && matches(tokens_[cursor_ + 1], "(") &&
               matches(tokens_[cursor_ + 2], "array") && matches(tokens_[cursor_ + 3], "[");
    }

    /// Retain the tested value and candidates in encounter order, including the empty-array case.
    ParsedExpression array_comparison(ParsedExpression left, std::string_view operation) {
        const auto kind = matches("all") ? Expression::Kind::array_all : Expression::Kind::array_any;
        cursor_ += 4;
        auto predicate = node(kind, std::string(operation));
        auto height = parent_height(left.height);
        predicate->children.push_back(std::move(left.tree));
        if (!take("]")) {
            do {
                auto element = expression(1);
                height = std::max(height, parent_height(element.height));
                predicate->children.push_back(std::move(element.tree));
            } while (take(","));
            expect("]");
        }
        expect(")");
        return {std::move(predicate), height};
    }

    /// Admit only two-element period operands at comparison precedence.
    ParsedExpression overlaps_expression(ParsedExpression left, int power) {
        const auto is_pair = [](const ParsedExpression& operand) {
            return operand.tree->kind == Expression::Kind::row_value && operand.tree->children.size() == 2;
        };
        if (!is_pair(left)) {
            fail("OVERLAPS requires a two-element left row");
        }
        auto right = expression(power + 1);
        if (!is_pair(right)) {
            fail("OVERLAPS requires a two-element right row");
        }
        return with_operands(node(Expression::Kind::overlaps, "overlaps"), std::move(left), std::move(right));
    }

    /// Bind each range bound above comparison precedence to reserve AND as the separator.
    ParsedExpression between_expression(ParsedExpression value, InfixOperation operation) {
        const bool negated = operation.name == "not between";
        if (negated) {
            expect("between");
        }
        const bool symmetric = take("symmetric");
        if (!symmetric) {
            static_cast<void>(take("asymmetric"));
        }
        auto range = node(Expression::Kind::between, std::string{operation.name});
        if (symmetric) {
            range->name += " symmetric";
        }
        auto lower = expression(operation.power + 1);
        expect("and");
        auto upper = expression(operation.power + 1);
        const auto height = parent_height(std::max({value.height, lower.height, upper.height}));
        range->children.reserve(3);
        range->children.push_back(std::move(value.tree));
        range->children.push_back(std::move(lower.tree));
        range->children.push_back(std::move(upper.tree));
        return {std::move(range), height};
    }

    /// Bind the pattern and optional ESCAPE above comparison precedence.
    ParsedExpression pattern_expression(ParsedExpression subject, InfixOperation operation) {
        if (operation.name == "not like") {
            expect("like");
        } else if (operation.name.ends_with("similar to")) {
            if (operation.name.starts_with("not ")) {
                expect("similar");
            }
            expect("to");
        }
        auto predicate = node(Expression::Kind::like, std::string{operation.name});
        auto pattern = expression(operation.power + 1);
        auto height = std::max(subject.height, pattern.height);
        predicate->children.reserve(3);
        predicate->children.push_back(std::move(subject.tree));
        predicate->children.push_back(std::move(pattern.tree));
        if (take("escape")) {
            auto escape = expression(operation.power + 1);
            height = std::max(height, escape.height);
            predicate->children.push_back(std::move(escape.tree));
        }
        return {std::move(predicate), parent_height(height)};
    }

    /// Climb precedence while separately bounding recursive depth, AST height and predicate chains.
    ParsedExpression expression(int minimum_power) {
        if (++expression_depth_ > kMaxExpressionDepth) {
            fail("SQL expression nesting exceeds 128", ErrorCode::limit);
        }
        auto left = prefix(minimum_power);
        bool comparison_complete = false;
        while (true) {
            const auto operation = infix();
            if (operation.power < minimum_power) {
                break;
            }
            if (comparison_complete && operation.power >= kComparisonPower) {
                fail("a comparison result requires parentheses before another scalar operator");
            }
            comparison_complete = operation.power == kComparisonPower;
            ++cursor_;
            if (operation.name == "at") {
                expect("time");
                expect("zone");
                if (current().kind != TokenKind::string) {
                    fail("AT TIME ZONE requires a quoted named zone");
                }
                auto converted = node(Expression::Kind::at_time_zone, unquote(current().text));
                ++cursor_;
                left = with_child(std::move(converted), std::move(left));
                continue;
            }
            if (operation.name == "in" || operation.name == "not in") {
                left = in_list_expression(std::move(left), operation);
                continue;
            }
            if (comparison_complete && tokens_[cursor_ - 1].kind == TokenKind::symbol &&
                array_quantifier_ahead()) {
                left = array_comparison(std::move(left), operation.name);
                continue;
            }
            if (operation.name == "overlaps") {
                left = overlaps_expression(std::move(left), operation.power);
                continue;
            }
            if (operation.name == "between" || operation.name == "not between") {
                left = between_expression(std::move(left), operation);
                continue;
            }
            if (operation.name.ends_with("like") || operation.name.ends_with("similar to")) {
                left = pattern_expression(std::move(left), operation);
                continue;
            }
            if (operation.name == "truth test") {
                left = truth_test(std::move(left));
                continue;
            }
            auto combined = node(Expression::Kind::binary, std::string{operation.name});
            ParsedExpression right;
            if (operation.name == "is") {
                if (take("not")) {
                    combined->name = "is not";
                }
                if (take("json")) {
                    combined->kind = Expression::Kind::json_test;
                    combined->literal = combined->name == "is not";
                    combined->name = "value";
                    if (matches("object") || matches("array") || matches("scalar") || matches("value")) {
                        combined->name = lower(current().text);
                        ++cursor_;
                    }
                    left = with_child(std::move(combined), std::move(left));
                    continue;
                }
                if (take("distinct")) {
                    expect("from");
                    combined->name += " distinct from";
                    right = expression(operation.power + 1);
                } else {
                    expect("null");
                    right.tree = node(Expression::Kind::literal);
                }
            } else {
                right = expression(operation.power + 1);
            }
            left = with_operands(std::move(combined), std::move(left), std::move(right));
        }
        --expression_depth_;
        return left;
    }

    /// Prefer a complete BIGINT token and otherwise admit only a finite complete DOUBLE.
    ParsedExpression number_literal() {
        auto result = node(Expression::Kind::literal);
        const auto text = current().text;
        const auto* const end = text.data() + text.size();
        std::int64_t integer = 0;
        const auto integer_result = std::from_chars(text.data(), end, integer);
        if (integer_result.ptr == end) {
            if (integer_result.ec != std::errc{}) {
                fail("integer literal outside BIGINT range");
            }
            result->literal = integer;
        } else {
            // The lexer already admitted a numeric token. A decimal point or exponent may
            // follow an integer prefix too large for BIGINT and still form a finite DOUBLE.
            double real = 0;
            const auto real_result = std::from_chars(text.data(), end, real);
            if (real_result.ec != std::errc{} || real_result.ptr != end || !std::isfinite(real)) {
                fail("invalid or non-finite DOUBLE literal");
            }
            result->literal = real;
        }
        ++cursor_;
        return {std::move(result)};
    }

    /// Parse one operand at the unary binding power before constructing the parent.
    ParsedExpression unary_prefix(std::string_view operation, int power) {
        ++cursor_;
        auto result = node(Expression::Kind::unary, std::string(operation));
        return with_child(std::move(result), expression(power));
    }

    /// Consume the recognized opening parenthesis and allocate a row only after a comma.
    ParsedExpression parenthesized_expression(bool explicit_row) {
        ++cursor_;
        if (!explicit_row && matches("select")) {
            return nested_select("scalar");
        }
        auto first = expression(1);
        if (!take(",")) {
            if (explicit_row) {
                fail("ROW constructor requires at least two elements");
            }
            expect(")");
            return first;
        }

        auto row = node(Expression::Kind::row_value);
        auto height = parent_height(first.height);
        row->children.reserve(2);
        row->children.push_back(std::move(first.tree));
        do {
            auto element = expression(1);
            height = std::max(height, parent_height(element.height));
            row->children.push_back(std::move(element.tree));
        } while (take(","));
        expect(")");
        return {std::move(row), height};
    }

    /// Resolve groups, row constructors, positional parameters and the signed minimum.
    ParsedExpression symbol_prefix() {
        const auto symbol = current().text;
        if (symbol.size() == 1) {
            switch (symbol.front()) {
            case '(':
                return parenthesized_expression(false);
            case '?': {
                ++cursor_;
                auto result = node(Expression::Kind::parameter);
                result->parameter_index = parameter_count_++;
                return {std::move(result)};
            }
            case '-': {
                const auto& next = tokens_[cursor_ + 1];
                if (next.kind == TokenKind::number && is_minimum_bigint_magnitude(next.text)) {
                    cursor_ += 2;
                    auto result = node(Expression::Kind::literal);
                    result->literal = std::numeric_limits<std::int64_t>::min();
                    return {std::move(result)};
                }
                [[fallthrough]];
            }
            case '+':
                return unary_prefix(symbol, kUnaryPower);
            default:
                break;
            }
        }
        fail("expected SQL expression");
    }

    /// Consume the direction and explicit NULL placement shared by result and window ordering.
    WindowOrdering ordering_options() {
        WindowOrdering order;
        order.descending = take("desc");
        if (!order.descending) {
            take("asc");
        }
        if (take("nulls")) {
            order.nulls_first = take("first");
            if (!order.nulls_first) {
                expect("last");
            }
        }
        return order;
    }

    /// Retain the partition prefix and ordering suffix as ordinary scoped column references.
    ParsedExpression ranking_window() {
        auto result = node(Expression::Kind::ranking_window, identifier());
        expect("(");
        expect(")");
        expect("over");
        expect("(");
        if (take("partition")) {
            expect("by");
            do {
                result->children.push_back(column_prefix().tree);
            } while (take(","));
        }
        std::vector<WindowOrdering> order;
        if (take("order")) {
            expect("by");
            do {
                result->children.push_back(column_prefix().tree);
                order.push_back(ordering_options());
            } while (take(","));
        }
        expect(")");
        const auto height = result->children.empty() ? std::size_t{1} : std::size_t{2};
        result->window_order = std::make_shared<const std::vector<WindowOrdering>>(std::move(order));
        return {std::move(result), height};
    }

    /// Distinguish the star operand from a scalar expression inside the call.
    ParsedExpression aggregate_prefix(std::string_view operation) {
        auto result = node(Expression::Kind::call, std::string(operation));
        ++cursor_;
        expect("(");
        auto child = take("*") ? ParsedExpression{node(Expression::Kind::star)} : expression(1);
        auto call = with_child(std::move(result), std::move(child));
        expect(")");
        return call;
    }

    /// Rule out delimiters and compound predicates before treating CASE as a construct.
    bool case_expression_ahead(const Token& next) const {
        if (next.kind == TokenKind::symbol) {
            return next.text == "(" || next.text == "?" || next.text == "+" || next.text == "-";
        }
        if (next.kind != TokenKind::identifier) {
            return next.kind != TokenKind::end;
        }
        if (matches(next, "not")) {
            const auto& predicate = tokens_[cursor_ + 2];
            return !matches(predicate, "between") && !matches(predicate, "in") &&
                   !matches(predicate, "like") &&
                   !(matches(predicate, "similar") && matches(tokens_[cursor_ + 3], "to"));
        }
        if (matches(next, "similar")) {
            return !matches(tokens_[cursor_ + 2], "to");
        }
        if (matches(next, "at")) {
            return !matches(tokens_[cursor_ + 2], "time");
        }
        constexpr std::array<std::string_view, 17> delimiters{
            "as",   "from", "where", "group", "having", "order",   "offset", "fetch", "then",
            "else", "end",  "and",   "or",    "is",     "between", "in",     "like"};
        if (std::ranges::none_of(delimiters, [&](std::string_view word) { return matches(next, word); })) {
            return true;
        }
        // A period selects a qualified operand only when the delimiter is also an admitted name.
        return select_columns_ && matches(tokens_[cursor_ + 2], ".") &&
               std::ranges::any_of(kContextualKeywords,
                                   [&](std::string_view word) { return matches(next, word); });
    }

    /// Select simple or searched CASE and preserve arm order with an implicit NULL fallback.
    ParsedExpression case_expression() {
        expect("case");
        const bool searched = matches("when") && (!select_columns_ || !matches(tokens_[cursor_ + 1], "."));
        auto result = node(searched ? Expression::Kind::searched_case : Expression::Kind::simple_case);
        std::size_t longest_child = 0;
        const auto append_expression = [&] {
            auto child = expression(1);
            longest_child = std::max(longest_child, child.height);
            result->children.push_back(std::move(child.tree));
        };
        if (!searched) {
            append_expression();
        }
        expect("when");
        do {
            append_expression();
            expect("then");
            append_expression();
        } while (take("when"));
        if (take("else")) {
            append_expression();
        } else {
            result->children.push_back(node(Expression::Kind::literal));
        }
        expect("end");
        return {std::move(result), parent_height(longest_child)};
    }

    /// Dispatch contextual prefixes by lookahead and fall back to a column reference.
    ParsedExpression word_prefix(int minimum_power) {
        const auto& next = tokens_[cursor_ + 1];
        if (matches("exists") && matches(next, "(")) {
            cursor_ += 2;
            return nested_select("exists");
        }
        switch (ascii_lower(current().text.front())) {
        case 'c':
            if (matches("case") && case_expression_ahead(next)) {
                return case_expression();
            }
            if (next.kind == TokenKind::symbol && next.text == "(" && matches("cast")) {
                return cast_decimal();
            }
            if (matches("count")) {
                return aggregate_prefix("count");
            }
            break;
        case 'd':
            if (matches(next, "(") && matches("dense_rank")) {
                return ranking_window();
            }
            if (next.kind == TokenKind::string && matches("date")) {
                return temporal_literal();
            }
            break;
        case 'f':
        case 't': {
            if (next.kind == TokenKind::symbol && next.text == "(" && take("fulltext_match")) {
                ++cursor_;
                auto predicate = node(Expression::Kind::fulltext_match);
                auto document = expression(1);
                expect(",");
                auto query = expression(1);
                expect(")");
                return with_operands(std::move(predicate), std::move(document), std::move(query));
            }
            const bool value = take("true");
            if (value || take("false")) {
                auto result = node(Expression::Kind::literal);
                result->literal = value;
                return {std::move(result)};
            }
            if (next.kind == TokenKind::string && (matches("time") || matches("timestamp"))) {
                return temporal_literal();
            }
            break;
        }
        case 'i':
            if (matches("interval") && interval_literal_ahead()) {
                return interval_literal();
            }
            break;
        case 'j':
            if (matches("json_exists") && matches(next, "(")) {
                cursor_ += 2;
                auto document = expression(1);
                expect(",");
                if (current().kind != TokenKind::string) {
                    fail("JSON_EXISTS requires a literal path");
                }
                auto predicate = node(Expression::Kind::json_exists, unquote(current().text));
                ++cursor_;
                expect(")");
                return with_child(std::move(predicate), std::move(document));
            }
            break;
        case 'm':
            if (next.kind == TokenKind::symbol && next.text == "(") {
                if (matches("min")) {
                    return aggregate_prefix("min");
                }
                if (matches("max")) {
                    return aggregate_prefix("max");
                }
            }
            break;
        case 'n':
            if (take("null")) {
                return {node(Expression::Kind::literal)};
            }
            if (matches("not")) {
                if (minimum_power > kTruthTestPower) {
                    fail("a NOT expression requires parentheses in a scalar operand");
                }
                return unary_prefix("not", kTruthTestPower);
            }
            break;
        case 'r':
            if (next.kind == TokenKind::symbol && next.text == "(") {
                if (matches("rank") || matches("row_number")) {
                    return ranking_window();
                }
                if (take("row")) {
                    return parenthesized_expression(true);
                }
                if (matches("round")) {
                    return round_decimal();
                }
            }
            break;
        case 's':
            if (matches("sum")) {
                return aggregate_prefix("sum");
            }
            break;
        default:
            break;
        }
        return column_prefix();
    }

    /// Dispatch the next token by kind before consuming its typed leaf or nested expression.
    ParsedExpression prefix(int minimum_power) {
        switch (current().kind) {
        case TokenKind::number:
            return number_literal();
        case TokenKind::string: {
            auto result = node(Expression::Kind::literal);
            result->literal = unquote(current().text);
            ++cursor_;
            return {std::move(result)};
        }
        case TokenKind::identifier:
            return word_prefix(minimum_power);
        case TokenKind::quoted_identifier:
            return column_prefix();
        case TokenKind::symbol:
            return symbol_prefix();
        case TokenKind::end:
            fail("expected SQL expression");
        }
        std::unreachable();
    }

    const std::vector<Token>& tokens_;
    std::size_t cursor_ = 0;
    std::size_t parameter_count_ = 0;
    std::size_t node_count_ = 0;
    std::size_t expression_depth_ = 0;
    Select* select_block_ = nullptr;
    std::size_t block_expression_height_ = 1;
    std::size_t completed_block_height_ = 1;
    std::size_t subquery_count_ = 0;
    std::size_t subquery_depth_ = 0;
    bool select_columns_ = false;
};
} // namespace

/// Keep borrowed tokens live through AST construction and return the first diagnostic.
[[nodiscard]] Result<Statement> parse(std::string_view input) try {
    auto tokens = tokenize(input);
    if (!tokens) {
        return std::unexpected(std::move(tokens.error()));
    }
    return Parser(*tokens).run();
} catch (ParseFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {
    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore::sql
