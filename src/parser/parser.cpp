// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/sql/parser.hpp"

#include "core/sql_order_relation.hpp"
#include "glifistore/sql/generated_grammar.hpp"
#include "glifistore/sql/lexer.hpp"
#include "types/temporal_precision.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <charconv>
#include <cmath>
#include <compare>
#include <concepts>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <numeric>
#include <span>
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
    {"join",      "on",      "inner",    "left",     "right",   "full",          "outer",      "cross",
     "natural",   "using",   "lateral",  "exists",   "rank",    "dense_rank",    "row_number", "partition",
     "over",      "offset",  "rows",     "fetch",    "first",   "next",          "only",       "order",
     "asc",       "desc",    "nulls",    "last",     "date",    "timestamp",     "without",    "time",
     "zone",      "decimal", "dec",      "numeric",  "cast",    "precision",     "with",       "interval",
     "year",      "month",   "day",      "hour",     "minute",  "second",        "to",         "round",
     "at",        "all",     "distinct", "having",   "min",     "max",           "between",    "asymmetric",
     "symmetric", "unknown", "case",     "when",     "then",    "else",          "any",        "some",
     "array",     "json",    "value",    "object",   "scalar",  "json_exists",   "union",      "end",
     "in",        "like",    "escape",   "overlaps", "similar", "fulltext_match"});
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
constexpr std::size_t kMaxNestedSelects = 16;
constexpr std::size_t kMaxSelectDepth = 4;
constexpr std::size_t kMaxJoinParentheses = 16;
constexpr std::size_t kMaxJoinColumnNames = 10'000;
constexpr std::size_t kMaxTableColumns = 10'000;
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

struct TableKeyColumn {
    std::size_t offset;
    std::string name;
};

enum class InfixSyntax : std::uint8_t {
    binary,
    comparison,
    is,
    truth_test,
    time_zone,
    between,
    membership,
    overlaps,
    pattern
};

struct InfixOperation {
    std::string_view name;
    int power = 0;
    InfixSyntax syntax = InfixSyntax::binary;
    std::uint8_t suffix_tokens = 0;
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
std::size_t copy_sparse_escaped_suffix(std::span<char> output, std::string_view suffix, char quote,
                                       std::size_t pairs) noexcept {
    assert(pairs > 0 && pairs <= suffix.size() / 2 && output.size() == suffix.size() - pairs);
    std::size_t written = 0;
    for (std::size_t pair = 1; pair < pairs; ++pair) {
        assert(written < output.size() && suffix.starts_with(quote) && suffix.size() >= 2 &&
               suffix[1] == quote);
        output[written++] = quote;
        suffix.remove_prefix(2);
        const auto run = suffix.find(quote);
        assert(run != std::string_view::npos && run < output.size() - written);
        if (run != 0) {
            std::memcpy(output.subspan(written, run).data(), suffix.data(), run);
            written += run;
            suffix.remove_prefix(run);
        }
    }
    assert(written < output.size() && suffix.starts_with(quote) && suffix.size() >= 2 && suffix[1] == quote);
    output[written++] = quote;
    suffix.remove_prefix(2);
    assert(suffix.size() == output.size() - written);
    if (!suffix.empty()) {
        std::memcpy(output.subspan(written).data(), suffix.data(), suffix.size());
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
    result.resize_and_overwrite(
        body.size() - pairs, [body, quote, first_quote, pairs](char* bytes, std::size_t size) noexcept {
            std::span<char> output(bytes, size);
            if (first_quote != 0) {
                std::memcpy(output.first(first_quote).data(), body.data(), first_quote);
            }
            constexpr std::size_t kMinimumBytesPerSparsePair = 128;
            if (pairs <= (body.size() - first_quote) / kMinimumBytesPerSparsePair) {
                return first_quote + copy_sparse_escaped_suffix(output.subspan(first_quote),
                                                                body.substr(first_quote), quote, pairs);
            }
            std::size_t written = first_quote;
            for (std::size_t index = first_quote; index < body.size();) {
                const char byte = body[index];
                assert(written < output.size());
                output[written++] = byte;
                index += 1 + static_cast<std::size_t>(byte == quote);
            }
            assert(written == output.size());
            return written;
        });
    return result;
}

class Parser {
  public:
    /// Borrow the token stream only for the lifetime of the parser.
    explicit Parser(std::span<const Token> tokens) noexcept : tokens_(tokens) {
        assert(!tokens_.empty() && tokens_.back().kind == TokenKind::end);
    }

    /// Read the statement-wide marker sequence after successful end-of-input admission.
    [[nodiscard]] std::size_t arity() const noexcept {
        return parameter_count_;
    }

    /// Dispatch the leading verb and require the end marker after one statement.
    Statement run() {
        Statement statement;
        if (take("create")) {
            statement = create_table();
        } else if (take("insert")) {
            statement = insert();
        } else if (matches("select") || matches("with")) {
            statement = root_query();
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
    /// Borrow a token in the checked suffix including its end sentinel.
    [[nodiscard]] const Token& lookahead(std::size_t distance) const noexcept {
        assert(cursor_ < tokens_.size() && distance < tokens_.size() - cursor_);
        return tokens_[cursor_ + distance];
    }

    /// Borrow the cursor token from the end-terminated stream.
    [[nodiscard]] const Token& current() const noexcept {
        return lookahead(0);
    }

    /// Attach the current token's original byte offset to the diagnostic.
    [[noreturn]] void fail(std::string message, ErrorCode code = ErrorCode::syntax) const {
        fail_at(std::move(message), current().offset, code);
    }

    /// Report a failure at a token retained for deferred binding.
    [[noreturn]] static void fail_at(std::string message, std::size_t offset,
                                     ErrorCode code = ErrorCode::syntax) {
        throw ParseFailure{Error{code, std::move(message), offset}};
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

    /// Collect a bounded table key before the schema ordinals are available.
    std::vector<TableKeyColumn> table_primary_key() {
        expect("key");
        expect("(");
        std::vector<TableKeyColumn> names;
        do {
            if (names.size() == kMaxTableColumns) {
                fail("PRIMARY KEY exceeds 10000 columns", ErrorCode::limit);
            }
            names.push_back({current().offset, identifier()});
        } while (take(","));
        expect(")");
        return names;
    }

    /// Bind listed names in the complete schema and emit ordinals in written key order.
    static void bind_table_primary_key(CreateTable& table, std::span<const TableKeyColumn> names,
                                       std::span<const std::size_t> explicit_nulls) {
        using KeyIndex = std::uint16_t;
        static_assert(kMaxTableColumns < std::numeric_limits<KeyIndex>::max());
        std::array<KeyIndex, 32> local_order;
        std::vector<KeyIndex> wide_order;
        auto key_order = std::span(local_order).first(std::min(names.size(), local_order.size()));
        const auto key_name = [names](KeyIndex part) { return std::string_view(names[part].name); };
        const auto sort_distinct_names = [&](std::span<KeyIndex> positions) {
            std::iota(positions.begin(), positions.end(), KeyIndex{});
            std::ranges::sort(positions, [&](KeyIndex left, KeyIndex right) {
                const auto order = key_name(left) <=> key_name(right);
                return order < 0 || (order == 0 && left < right);
            });

            auto first_duplicate = names.size();
            for (std::size_t index = 1; index < positions.size(); ++index) {
                if (key_name(positions[index - 1]) == key_name(positions[index])) {
                    first_duplicate = std::min(first_duplicate, static_cast<std::size_t>(positions[index]));
                }
            }
            if (first_duplicate != names.size()) {
                fail_at("duplicate PRIMARY KEY column", names[first_duplicate].offset);
            }
        };
        // A duplicate in the written prefix precedes every duplicate in the remainder.
        sort_distinct_names(key_order);
        if (names.size() > local_order.size()) {
            wide_order.resize(names.size());
            key_order = wide_order;
            sort_distinct_names(key_order);
        }

        const auto missing = table.columns.size();
        std::vector<std::size_t> ordinals(names.size(), missing);
        for (std::size_t column = 0; column < table.columns.size(); ++column) {
            const std::string_view name = table.columns[column].name;
            const auto key = std::ranges::lower_bound(key_order, name, {}, key_name);
            if (key == key_order.end() || key_name(*key) != name) {
                continue;
            }
            auto& ordinal = ordinals[*key];
            if (ordinal != missing) {
                fail_at("duplicate column name", names[*key].offset, ErrorCode::constraint);
            }
            ordinal = column;
        }
        for (std::size_t part = 0; part < names.size(); ++part) {
            const auto ordinal = ordinals[part];
            if (ordinal == missing) {
                fail_at("unknown PRIMARY KEY column", names[part].offset);
            }
            if (std::ranges::binary_search(explicit_nulls, ordinal)) {
                fail_at("PRIMARY KEY cannot be nullable", names[part].offset);
            }
            table.columns[ordinal].nullable = false;
        }
        if (ordinals.size() == 1) {
            table.columns[ordinals.front()].primary_key = true;
        } else {
            table.primary_key_columns = std::move(ordinals);
        }
    }

    /// Build the complete schema before binding table-level constraints.
    CreateTable create_table() {
        expect("table");
        CreateTable result;
        result.table = identifier();
        expect("(");
        std::vector<TableKeyColumn> key_names;
        std::vector<std::size_t> explicit_nulls;
        bool has_inline_primary_key = false;
        do {
            const auto element_offset = current().offset;
            if (take("primary")) {
                if (has_inline_primary_key || !key_names.empty()) {
                    fail_at("duplicate PRIMARY KEY clause", element_offset);
                }
                key_names = table_primary_key();
                continue;
            }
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
                    if (column.primary_key || !key_names.empty()) {
                        fail("duplicate PRIMARY KEY clause");
                    }
                    if (has_nullability && column.nullable) {
                        fail("PRIMARY KEY cannot be nullable");
                    }
                    column.primary_key = true;
                    column.nullable = false;
                    has_inline_primary_key = true;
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
            if (has_nullability && column.nullable) {
                explicit_nulls.push_back(result.columns.size());
            }
            result.columns.push_back(std::move(column));
            if (result.columns.size() > kMaxTableColumns) {
                fail("table exceeds 10000 columns", ErrorCode::limit);
            }
        } while (take(","));
        expect(")");
        if (result.columns.empty()) {
            fail("CREATE TABLE requires a column declaration");
        }
        if (!key_names.empty()) {
            bind_table_primary_key(result, key_names, explicit_nulls);
        }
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
        const auto& next = lookahead(1);
        return next.kind == TokenKind::string ||
               (next.kind == TokenKind::symbol && (next.text == "+" || next.text == "-") &&
                lookahead(2).kind == TokenKind::string);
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

    /// Bind one source syntax to the target, sharing the statement-wide marker sequence.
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
        if (matches("select") || matches("with")) {
            result.query = std::make_shared<const Select>(root_query());
            return result;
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
        if (operation.suffix_tokens == 0 &&
            (operation.syntax == InfixSyntax::between || operation.syntax == InfixSyntax::membership ||
             operation.syntax == InfixSyntax::pattern)) {
            const auto& next = lookahead(1);
            if (operation.syntax == InfixSyntax::membership && !matches(next, "(")) {
                return distinct;
            }
            // Neither a projection boundary nor a comparison can start the right operand.
            if (matches(next, "from") || matches(next, "as") || matches(next, ",") || matches(next, ".") ||
                (next.kind == TokenKind::symbol && detail::read_order_relation(next.text))) {
                return distinct;
            }
            // A repeated predicate word followed by a literal or marker has its own left column.
            if (next.kind == TokenKind::identifier && matches(next, operation.name)) {
                const auto& operand = lookahead(2);
                if (operand.kind == TokenKind::number || operand.kind == TokenKind::string ||
                    matches(operand, "?")) {
                    return distinct;
                }
            }
        }
        const bool explicit_column =
            matches("from") || matches("as") || matches(",") || matches(".") ||
            (operation.power > 0 && !matches("+") && !matches("-") && !matches("*") &&
             operation.syntax != InfixSyntax::overlaps &&
             (operation.syntax != InfixSyntax::time_zone || matches(lookahead(1), "time")));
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
               matches(lookahead(1), ".") && matches(lookahead(2), "*");
    }

    /// Recognize the optional partitioned join operand suffix before alias parsing.
    bool partitioned_operand_ahead() const {
        return matches("partition") && matches(lookahead(1), "by");
    }

    /// Distinguish a bare alias from recognized clause and relation boundaries.
    bool implicit_table_alias(bool join_condition_pending) const {
        if (current().kind == TokenKind::quoted_identifier) {
            return true;
        }
        if (current().kind != TokenKind::identifier || partitioned_operand_ahead()) {
            return false;
        }
        if (join_condition_pending && (matches("on") || (matches("using") && matches(lookahead(1), "(")))) {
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

    struct CommonTable {
        std::string name;
        std::vector<std::string> columns;
        std::shared_ptr<const Select> query;
        std::size_t height = 1;
        bool used = false;
    };

    /// Only the last definition can be under construction. No body admits another WITH.
    [[nodiscard]] CommonTable* pending_definition() noexcept {
        return !common_tables_.empty() && !common_tables_.back().query ? &common_tables_.back() : nullptr;
    }

    /// Resolve each earlier owner once before compacting a named source. Remember physical
    /// spellings reached in definitions so a future declaration cannot capture one silently.
    void resolve_common_table(TableReference& source) {
        if (common_tables_.empty()) {
            return;
        }
        auto* const consumer = pending_definition();
        const auto found = std::ranges::find(common_tables_, source.table, &CommonTable::name);
        if (found == common_tables_.end()) {
            if (consumer) {
                definition_tables_.push_back(source.table);
            }
            return;
        }
        auto& definition = *found;
        if (!definition.query) {
            fail("recursive common table reference is unsupported", ErrorCode::unsupported);
        }
        if (subquery_depth_ != (consumer ? 1U : 0U) || definition.used) {
            fail("WITH requires a single direct FROM reference", ErrorCode::unsupported);
        }
        if (definition.height > kMaxSelectDepth - subquery_depth_) {
            fail("WITH expansion exceeds SELECT nesting limit", ErrorCode::limit);
        }
        // The implicit qualifier supplied below cannot introduce a reference column list.
        if (source.alias.empty() && matches("(")) {
            fail("WITH reference column list requires a correlation name");
        }
        if (consumer) {
            consumer->height = std::max(consumer->height, definition.height + 1);
        }
        definition.used = true;
        source.kind = TableReference::Kind::derived;
        source.query = definition.query;
        source.column_aliases = std::move(definition.columns);
        if (source.alias.empty()) {
            source.alias = std::move(source.table);
        }
        source.table.clear();
    }

    /// RECURSIVE immediately before AS or a column list is itself the contextual name.
    [[nodiscard]] bool recursive_modifier(std::size_t distance) const {
        return matches(lookahead(distance), "recursive") && !matches(lookahead(distance + 1), "as") &&
               !matches(lookahead(distance + 1), "(");
    }

    /// Distinguish a nested definition from an ordinary joined table named with.
    /// Every advance passes a checked non-end token, including the bounded alias list.
    [[nodiscard]] bool nested_common_table_ahead() const {
        if (!matches("with")) {
            return false;
        }
        std::size_t next = recursive_modifier(1) ? 2 : 1;
        const auto name_at = [&](std::size_t index) {
            const auto kind = lookahead(index).kind;
            return kind == TokenKind::identifier || kind == TokenKind::quoted_identifier;
        };
        if (!name_at(next)) {
            return false;
        }
        ++next;
        if (matches(lookahead(next), "(")) {
            ++next;
            for (std::size_t names = 0;; ++names) {
                if (names == kMaxJoinColumnNames || !name_at(next)) {
                    return false;
                }
                ++next;
                if (!matches(lookahead(next), ",")) {
                    break;
                }
                ++next;
            }
            if (!matches(lookahead(next), ")")) {
                return false;
            }
            ++next;
        }
        return matches(lookahead(next), "as") && matches(lookahead(next + 1), "(");
    }

    /// Parse one named, derived or parenthesized joined operand before admitting its siblings.
    TableReference table_factor(std::size_t& sources, std::size_t depth, bool join_condition_pending) {
        const bool lateral = matches("lateral") && matches(lookahead(1), "(");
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
            resolve_common_table(result);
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
            if (nested_common_table_ahead()) {
                fail("nested WITH is unsupported", ErrorCode::unsupported);
            }
            result = table_reference(sources, depth + 1);
            if (result.kind != TableReference::Kind::joined) {
                fail("expected joined table inside parentheses");
            }
            expect(")");
        }
        if (!result.alias.empty() && take("(")) {
            if (!result.column_aliases.empty()) {
                fail("two WITH column alias lists are unsupported", ErrorCode::unsupported);
            }
            result.column_aliases = join_column_names();
        }
        if (partitioned_operand_ahead()) {
            fail("partitioned join operands are unsupported", ErrorCode::unsupported);
        }
        return result;
    }

    /// Create a binary tree node, preserving both operands' namespaces for execution.
    static TableReference joined(TableReference&& left, Join&& join, TableReference&& right) {
        TableReference result;
        result.kind = TableReference::Kind::joined;
        result.left = std::make_shared<const TableReference>(std::move(left));
        result.right = std::make_shared<const TableReference>(std::move(right));
        result.join = std::move(join);
        return result;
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
            Join cross;
            cross.kind = Join::Kind::cross;
            source = joined(std::move(source), std::move(cross), std::move(right));
        }
        if (source.kind == TableReference::Kind::named && source.column_aliases.empty()) {
            result.table = std::move(source.table);
            result.table_alias = std::move(source.alias);
        } else {
            result.from = std::make_shared<const TableReference>(std::move(source));
        }
    }

    /// Validate the complete header before charging its block. Publish the name for recursion checks
    /// only after admission, so the pending owner also fits the statement-wide count.
    void common_table_definition() {
        auto name = identifier();
        if (std::ranges::find(common_tables_, name, &CommonTable::name) != common_tables_.end()) {
            fail("duplicate WITH definition", ErrorCode::unsupported);
        }
        if (std::ranges::find(definition_tables_, name) != definition_tables_.end()) {
            fail("forward common table reference is unsupported", ErrorCode::unsupported);
        }
        std::vector<std::string> columns;
        if (take("(")) {
            columns = join_column_names();
        }
        expect("as");
        expect("(");
        begin_nested_select();
        auto& definition = common_tables_.emplace_back();
        definition.name = std::move(name);
        definition.columns = std::move(columns);
        definition.query = std::make_shared<const Select>(select());
        expect(")");
        --subquery_depth_;
    }

    /// Consume an independent block with the existing statement-wide budgets.
    Select root_query() {
        if (take("with")) {
            if (recursive_modifier(0)) {
                fail("WITH RECURSIVE is unsupported", ErrorCode::unsupported);
            }
            do {
                common_table_definition();
            } while (take(","));
        }
        expect("select");
        auto first = select();
        if (take("union")) {
            if (!take("all")) {
                fail("only two ordinary SELECT blocks with UNION ALL are supported", ErrorCode::unsupported);
            }
            const auto check_operand = [&](const Select& operand) {
                if (!operand.order_by.empty() || operand.offset || operand.fetch) {
                    fail("ordered or paginated UNION ALL is unsupported", ErrorCode::unsupported);
                }
            };
            check_operand(first);
            expect("select");
            auto second = select();
            check_operand(second);
            if (matches("union")) {
                fail("UNION ALL supports two SELECT blocks", ErrorCode::unsupported);
            }
            first.union_all = std::make_shared<const Select>(std::move(second));
        }
        if (std::ranges::any_of(common_tables_, [](const CommonTable& entry) { return !entry.used; })) {
            fail("WITH requires a single direct FROM reference", ErrorCode::unsupported);
        }
        return first;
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
        if (subquery_depth_ != 0 && matches("union")) {
            fail("nested UNION is unsupported", ErrorCode::unsupported);
        }
        select_block_ = parent;
        completed_block_height_ = std::exchange(block_expression_height_, parent_expression_height);
        return result;
    }

    /// Share the count and depth budget between expression and derived SELECT blocks.
    void begin_nested_select() {
        if (matches("with")) {
            fail("nested WITH is unsupported", ErrorCode::unsupported);
        }
        if (subquery_count_ >= kMaxNestedSelects || subquery_depth_ >= kMaxSelectDepth) {
            fail("SELECT exceeds subquery count or nesting limit", ErrorCode::limit);
        }
        ++subquery_count_;
        ++subquery_depth_;
        if (auto* definition = pending_definition()) {
            definition->height = std::max(definition->height, subquery_depth_);
        }
        expect("select");
    }

    /// Admit a nested SELECT before descending and retain its direct source dependency.
    ParsedExpression nested_select(std::string mode) {
        if (!select_block_) {
            fail("subqueries are supported in SELECT", ErrorCode::unsupported);
        }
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

    /// Classify the infix and record any suffix already matched by bounded lookahead.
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
                const auto& next = lookahead(1);
                const auto& target = matches(next, "not") ? lookahead(2) : next;
                if (matches(target, "true") || matches(target, "false") || matches(target, "unknown")) {
                    return {{}, kTruthTestPower, InfixSyntax::truth_test};
                }
                return {"is", kComparisonPower, InfixSyntax::is};
            }
            if (matches("at")) {
                return {{}, kUnaryPower, InfixSyntax::time_zone};
            }
            if (matches("between")) {
                return {"between", kComparisonPower, InfixSyntax::between};
            }
            if (matches("in")) {
                return {"in", kComparisonPower, InfixSyntax::membership};
            }
            if (matches("overlaps")) {
                return {{}, kComparisonPower, InfixSyntax::overlaps};
            }
            if (matches("like")) {
                return {"like", kComparisonPower, InfixSyntax::pattern};
            }
            if (matches("similar") && matches(lookahead(1), "to")) {
                return {"similar to", kComparisonPower, InfixSyntax::pattern, 1};
            }
            if (matches("not")) {
                const auto& next = lookahead(1);
                if (matches(next, "between")) {
                    return {"not between", kComparisonPower, InfixSyntax::between, 1};
                }
                if (matches(next, "in")) {
                    return {"not in", kComparisonPower, InfixSyntax::membership, 1};
                }
                if (matches(next, "like")) {
                    return {"not like", kComparisonPower, InfixSyntax::pattern, 1};
                }
                if (matches(next, "similar") && matches(lookahead(2), "to")) {
                    return {"not similar to", kComparisonPower, InfixSyntax::pattern, 2};
                }
            }
            return {};
        }
        if (token.kind != TokenKind::symbol) {
            return {};
        }
        const auto operation = token.text;
        if (detail::read_order_relation(operation)) {
            return {operation, kComparisonPower, InfixSyntax::comparison};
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
    ParsedExpression in_list_expression(ParsedExpression value, std::string_view operation) {
        expect("(");
        if (matches("select")) {
            if (value.tree->kind == Expression::Kind::row_value) {
                fail("IN subquery requires a scalar left operand", ErrorCode::unsupported);
            }
            auto nested = nested_select(std::string(operation));
            nested.height = std::max(nested.height, parent_height(value.height));
            nested.tree->children.push_back(std::move(value.tree));
            return nested;
        }
        auto predicate = node(Expression::Kind::in_list, std::string{operation});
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
        return (matches("any") || matches("some") || matches("all")) && matches(lookahead(1), "(") &&
               matches(lookahead(2), "array") && matches(lookahead(3), "[");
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

    /// Resolve the remaining ordinary IS syntax at the existing node admission point.
    ParsedExpression is_predicate(ParsedExpression left, InfixOperation operation) {
        auto predicate = node(Expression::Kind::binary, std::string{operation.name});
        const bool negated = take("not");
        if (negated) {
            predicate->name = "is not";
        }
        if (take("json")) {
            predicate->kind = Expression::Kind::json_test;
            predicate->literal = negated;
            predicate->name = "value";
            if (matches("object") || matches("array") || matches("scalar") || matches("value")) {
                predicate->name = lower(current().text);
                ++cursor_;
            }
            return with_child(std::move(predicate), std::move(left));
        }
        if (take("distinct")) {
            expect("from");
            predicate->name += " distinct from";
            auto right = expression(operation.power + 1);
            return with_operands(std::move(predicate), std::move(left), std::move(right));
        }
        expect("null");
        auto right = node(Expression::Kind::literal);
        return with_operands(std::move(predicate), std::move(left), {std::move(right)});
    }

    /// Parse the remaining syntax after consuming the head and its matched suffix.
    ParsedExpression infix_tail(ParsedExpression left, InfixOperation operation) {
        switch (operation.syntax) {
        case InfixSyntax::comparison:
            if (array_quantifier_ahead()) {
                return array_comparison(std::move(left), operation.name);
            }
            [[fallthrough]];
        case InfixSyntax::binary: {
            auto combined = node(Expression::Kind::binary, std::string{operation.name});
            auto right = expression(operation.power + 1);
            return with_operands(std::move(combined), std::move(left), std::move(right));
        }
        case InfixSyntax::is:
            return is_predicate(std::move(left), operation);
        case InfixSyntax::truth_test:
            return truth_test(std::move(left));
        case InfixSyntax::time_zone: {
            expect("time");
            expect("zone");
            if (current().kind != TokenKind::string) {
                fail("AT TIME ZONE requires a quoted named zone");
            }
            auto converted = node(Expression::Kind::at_time_zone, unquote(current().text));
            ++cursor_;
            return with_child(std::move(converted), std::move(left));
        }
        case InfixSyntax::between:
            return between_expression(std::move(left), operation);
        case InfixSyntax::membership:
            return in_list_expression(std::move(left), operation.name);
        case InfixSyntax::overlaps:
            return overlaps_expression(std::move(left), operation.power);
        case InfixSyntax::pattern:
            return pattern_expression(std::move(left), operation);
        }
        std::unreachable();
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
            const auto consumed = std::size_t{1} + operation.suffix_tokens;
            assert(consumed < tokens_.size() - cursor_);
            cursor_ += consumed;
            left = infix_tail(std::move(left), operation);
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
                const auto& next = lookahead(1);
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
            const auto& predicate = lookahead(2);
            return !matches(predicate, "between") && !matches(predicate, "in") &&
                   !matches(predicate, "like") &&
                   !(matches(predicate, "similar") && matches(lookahead(3), "to"));
        }
        if (matches(next, "similar")) {
            return !matches(lookahead(2), "to");
        }
        if (matches(next, "at")) {
            return !matches(lookahead(2), "time");
        }
        constexpr std::array<std::string_view, 17> delimiters{
            "as",   "from", "where", "group", "having", "order",   "offset", "fetch", "then",
            "else", "end",  "and",   "or",    "is",     "between", "in",     "like"};
        if (std::ranges::none_of(delimiters, [&](std::string_view word) { return matches(next, word); })) {
            return true;
        }
        // A period selects a qualified operand only when the delimiter is also an admitted name.
        return select_columns_ && matches(lookahead(2), ".") &&
               std::ranges::any_of(kContextualKeywords,
                                   [&](std::string_view word) { return matches(next, word); });
    }

    /// Select simple or searched CASE and preserve arm order with an implicit NULL fallback.
    ParsedExpression case_expression() {
        expect("case");
        const bool searched = matches("when") && (!select_columns_ || !matches(lookahead(1), "."));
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
        const auto& next = lookahead(1);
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

    std::span<const Token> tokens_;
    std::size_t cursor_ = 0;
    std::size_t parameter_count_ = 0;
    std::size_t node_count_ = 0;
    std::size_t expression_depth_ = 0;
    std::vector<CommonTable> common_tables_;
    std::vector<std::string> definition_tables_;
    Select* select_block_ = nullptr;
    std::size_t block_expression_height_ = 1;
    std::size_t completed_block_height_ = 1;
    std::size_t subquery_count_ = 0;
    std::size_t subquery_depth_ = 0;
    bool select_columns_ = false;
};
} // namespace

/// Keep borrowed tokens live through AST construction and return the first diagnostic.
[[nodiscard]] Result<Statement> parse(std::string_view input) {
    std::size_t ignored = 0;
    return parse_with_arity(input, ignored);
}

[[nodiscard]] Result<Statement> parse_with_arity(std::string_view input, std::size_t& markers) try {
    auto tokens = tokenize(input);
    if (!tokens) {
        return std::unexpected(std::move(tokens.error()));
    }
    Parser parser(*tokens);
    auto statement = parser.run();
    markers = parser.arity();
    return statement;
} catch (ParseFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {
    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore::sql
