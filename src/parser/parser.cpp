#include "glifistore/sql/parser.hpp"

#include "glifistore/sql/generated_grammar.hpp"
#include "glifistore/sql/lexer.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace glifistore::sql {
namespace {
struct ParseFailure {
    Error error;
};

constexpr std::array<std::string_view, 11> kContextualSelectKeywords{
    "offset", "rows", "fetch", "first", "next", "only", "order", "asc", "desc", "nulls", "last"};
constexpr std::size_t kMaxExpressionDepth = 128;

struct ParsedExpression {
    Expr tree;
    std::size_t height = 1;
};

struct InfixOperation {
    std::string_view name;
    int power = 0;
};

constexpr char ascii_lower(char character) noexcept {
    return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
}

std::string lower(std::string_view value) {
    std::string result(value);
    for (auto& character : result) {
        character = ascii_lower(character);
    }
    return result;
}

bool is_minimum_bigint_magnitude(std::string_view number) noexcept {
    constexpr std::string_view kMagnitude = "9223372036854775808";
    // A numeric token may carry extra leading zeroes, but no other prefix or suffix.
    return number.ends_with(kMagnitude) && number.find_first_not_of('0') == number.size() - kMagnitude.size();
}

std::string unquote(std::string_view input) {
    const auto body = input.substr(1, input.size() - 2);
    const char quote = input.front();
    const auto first_quote = body.find(quote);
    if (first_quote == std::string_view::npos) {
        return std::string(body);
    }
    // The lexer only returns a complete quoted token when interior delimiters are paired.
    const auto delimiters = static_cast<std::size_t>(std::ranges::count(body.substr(first_quote), quote));
    std::string result;
    result.resize_and_overwrite(body.size() - delimiters / 2,
                                [body, quote](char* output, std::size_t) noexcept {
                                    std::size_t written = 0;
                                    for (std::size_t index = 0; index < body.size();) {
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
    explicit Parser(const std::vector<Token>& tokens) : tokens_(tokens) {}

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
    const Token& current() const {
        return tokens_[cursor_];
    }

    [[noreturn]] void fail(std::string message, ErrorCode code = ErrorCode::syntax) const {
        throw ParseFailure{Error{code, std::move(message), current().offset}};
    }

    bool matches(std::string_view text) const {
        const auto& token = current();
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

    bool take(std::string_view text) {
        if (matches(text)) {
            ++cursor_;
            return true;
        }
        return false;
    }

    void expect(std::string_view text) {
        if (!take(text)) {
            fail("expected '" + std::string(text) + "'");
        }
    }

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
        if (generated::is_reserved_keyword(name) &&
            std::ranges::find(kContextualSelectKeywords, name) == kContextualSelectKeywords.end()) {
            fail("expected identifier");
        }
        ++cursor_;
        return name;
    }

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
            } else if (take("double") || take("real")) {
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
            } else {
                fail("unsupported SQL type; supported types are BIGINT, DOUBLE, TEXT, VARCHAR and BOOLEAN",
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
            std::vector<Expr> row;
            do {
                row.push_back(expression());
            } while (take(","));
            expect(")");
            result.rows.push_back(std::move(row));
        } while (take(","));
        return result;
    }

    Select select() {
        Select result;
        do {
            if (take("*")) {
                result.projections.push_back(node(Expression::Kind::star));
            } else {
                result.projections.push_back(expression());
            }
            result.aliases.push_back(take("as") ? identifier() : std::string{});
        } while (take(","));
        expect("from");
        result.table = identifier();
        if (take("where")) {
            result.where = expression();
        }
        if (take("group")) {
            expect("by");
            do {
                result.group_by.push_back(identifier());
            } while (take(","));
        }
        if (take("order")) {
            expect("by");
            do {
                SortKey key;
                key.name = identifier();
                key.descending = take("desc");
                if (!key.descending) {
                    take("asc");
                }
                if (take("nulls")) {
                    key.nulls_first = take("first");
                    if (!key.nulls_first) {
                        expect("last");
                    }
                }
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
        return result;
    }

    Expr row_count() {
        if (!matches("?") && (current().kind != TokenKind::number ||
                              current().text.find_first_of(".eE") != std::string_view::npos)) {
            fail("row count must be a nonnegative BIGINT literal or '?' parameter");
        }
        return prefix().tree;
    }

    void row_unit() {
        if (!take("row")) {
            expect("rows");
        }
    }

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

    Delete erase() {
        expect("from");
        Delete result;
        result.table = identifier();
        if (take("where")) {
            result.where = expression();
        }
        return result;
    }

    Expr node(Expression::Kind kind, std::string name = {}) {
        if (++node_count_ > 8192) {
            fail("SQL exceeds 8192 expression nodes", ErrorCode::limit);
        }
        auto value = std::make_shared<Expression>();
        value->kind = kind;
        value->name = std::move(name);
        return value;
    }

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
                return {"is", 3};
            }
            return {};
        }
        if (token.kind != TokenKind::symbol) {
            return {};
        }
        const auto operation = token.text;
        if (operation == "=" || operation == "!=" || operation == "<>" || operation == "<" ||
            operation == "<=" || operation == ">" || operation == ">=") {
            return {operation, 3};
        }
        if (operation == "+" || operation == "-") {
            return {operation, 4};
        }
        if (operation == "*" || operation == "/") {
            return {operation, 5};
        }
        return {};
    }

    std::size_t parent_height(std::size_t child_height) const {
        if (child_height >= kMaxExpressionDepth) {
            fail("SQL expression nesting exceeds 128", ErrorCode::limit);
        }
        return child_height + 1;
    }

    ParsedExpression with_child(Expr parent, ParsedExpression child) {
        const auto height = parent_height(child.height);
        parent->children.push_back(std::move(child.tree));
        return {std::move(parent), height};
    }

    Expr expression() {
        return expression(1).tree;
    }

    ParsedExpression expression(int minimum_power) {
        if (++expression_depth_ > kMaxExpressionDepth) {
            fail("SQL expression nesting exceeds 128", ErrorCode::limit);
        }
        auto left = prefix();
        while (true) {
            const auto operation = infix();
            if (operation.power < minimum_power) {
                break;
            }
            ++cursor_;
            auto combined = node(Expression::Kind::binary, std::string{operation.name});
            ParsedExpression right;
            if (operation.name == "is") {
                if (take("not")) {
                    combined->name = "is not";
                }
                expect("null");
                right.tree = node(Expression::Kind::literal);
            } else {
                right = expression(operation.power + 1);
            }
            const auto height = parent_height(std::max(left.height, right.height));
            combined->children.reserve(2);
            combined->children.push_back(std::move(left.tree));
            combined->children.push_back(std::move(right.tree));
            left = {std::move(combined), height};
        }
        --expression_depth_;
        return left;
    }

    ParsedExpression prefix() {
        if (take("(")) {
            auto result = expression(1);
            expect(")");
            return result;
        }
        if (matches("-") && cursor_ + 1 < tokens_.size() && tokens_[cursor_ + 1].kind == TokenKind::number &&
            is_minimum_bigint_magnitude(tokens_[cursor_ + 1].text)) {
            cursor_ += 2;
            auto result = node(Expression::Kind::literal);
            result->literal = std::numeric_limits<std::int64_t>::min();
            return {std::move(result)};
        }
        if (matches("+") || matches("-") || matches("not")) {
            auto operation = lower(current().text);
            ++cursor_;
            auto result = node(Expression::Kind::unary, operation);
            return with_child(std::move(result), expression(operation == "not" ? 3 : 6));
        }
        if (take("?")) {
            auto result = node(Expression::Kind::parameter);
            result->parameter_index = parameter_count_++;
            return {std::move(result)};
        }
        if (take("null")) {
            return {node(Expression::Kind::literal)};
        }
        if (matches("true") || matches("false")) {
            const bool value = take("true");
            if (!value) {
                expect("false");
            }
            auto result = node(Expression::Kind::literal);
            result->literal = value;
            return {std::move(result)};
        }
        if (current().kind == TokenKind::string) {
            auto result = node(Expression::Kind::literal);
            result->literal = unquote(current().text);
            ++cursor_;
            return {std::move(result)};
        }
        if (current().kind == TokenKind::number) {
            auto result = node(Expression::Kind::literal);
            const auto token = current();
            if (token.text.find_first_of(".eE") == std::string_view::npos) {
                std::int64_t value = 0;
                const auto conversion =
                    std::from_chars(token.text.data(), token.text.data() + token.text.size(), value);
                if (conversion.ec != std::errc{} || conversion.ptr != token.text.data() + token.text.size()) {
                    fail("integer literal outside BIGINT range");
                }
                result->literal = value;
            } else {
                double value = 0;
                const auto conversion =
                    std::from_chars(token.text.data(), token.text.data() + token.text.size(), value);
                if (conversion.ec != std::errc{} || conversion.ptr != token.text.data() + token.text.size() ||
                    !std::isfinite(value)) {
                    fail("invalid or non-finite DOUBLE literal");
                }
                result->literal = value;
            }
            ++cursor_;
            return {std::move(result)};
        }
        if (matches("sum") || matches("count")) {
            auto result = node(Expression::Kind::call, lower(current().text));
            ++cursor_;
            expect("(");
            auto child = take("*") ? ParsedExpression{node(Expression::Kind::star)} : expression(1);
            auto call = with_child(std::move(result), std::move(child));
            expect(")");
            return call;
        }
        if (current().kind == TokenKind::identifier || current().kind == TokenKind::quoted_identifier) {
            return {node(Expression::Kind::column, identifier())};
        }
        fail("expected SQL expression");
    }

    const std::vector<Token>& tokens_;
    std::size_t cursor_ = 0;
    std::size_t parameter_count_ = 0;
    std::size_t node_count_ = 0;
    std::size_t expression_depth_ = 0;
};
} // namespace

[[nodiscard]] Result<Statement> parse(std::string_view input) {
    auto tokens = tokenize(input);
    if (!tokens) {
        return std::unexpected(tokens.error());
    }
    try {
        return Parser(*tokens).run();
    } catch (const ParseFailure& failure) {
        return std::unexpected(failure.error);
    }
}

} // namespace glifistore::sql
