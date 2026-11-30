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
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

glifistore::sql::Statement parse(std::string_view text) {
    auto result = glifistore::sql::parse(text);
    if (!result) {
        throw std::runtime_error("unexpected parse error: " + result.error().message);
    }
    return std::move(*result);
}

void rejects(std::string_view text, glifistore::ErrorCode code = glifistore::ErrorCode::syntax) {
    const auto result = glifistore::sql::parse(text);
    require(!result, "invalid SQL was accepted");
    require(result.error().code == code, "incorrect parser error code");
}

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
    rejects("CREATE TABLE a (id DECIMAL(18,2))", glifistore::ErrorCode::unsupported);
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
}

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
}

void test_statement_boundaries() {
    const auto updated = parse("UPDATE a SET x=x+1, y=? WHERE id=2");
    require(std::get<glifistore::sql::Update>(updated).assignments.size() == 2, "UPDATE failed");
    const auto removed = parse("DELETE FROM a WHERE id IS NOT NULL");
    require(std::get<glifistore::sql::Delete>(removed).where->name == "is not", "DELETE predicate failed");
    rejects("");
    rejects("SELECT * FROM a; DELETE FROM a");
    rejects("SELECT * FROM a garbage");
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
    rejects("SELECT " + expression + " IS NULL FROM t", glifistore::ErrorCode::limit);
}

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
    const auto quoted = parse("SELECT \"Or\" FROM t WhErE \"Or\" iS nOt nUlL AnD id > 0 oR id = 1");
    const auto& selection = std::get<Select>(quoted);
    require(selection.projections.front()->name == "Or" && selection.where->name == "or" &&
                selection.where->children.front()->name == "and" &&
                selection.where->children.front()->children.front()->name == "is not",
            "mixed-case keyword operators retain canonical spelling, precedence and quoted names");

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
          "SELECT * FROM t ORDER BY a + 1", "SELECT * FROM t ORDER BY t.a",
          "SELECT * FROM t ORDER BY a ASC DESC", "SELECT * FROM t ORDER BY a NULLS",
          "SELECT * FROM t ORDER BY a NULLS NEXT", "SELECT * FROM t ORDER BY a NULLS FIRST DESC",
          "SELECT * FROM t OFFSET 1 ROW ORDER BY a"}) {
        rejects(sql);
    }
}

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
}

void test_generated_parser() {
    constexpr std::array<std::string_view, 4> valid = {"select", "*", "from", "identifier"};
    constexpr std::array<std::string_view, 5> invalid = {"select", "*", "from", "identifier", "identifier"};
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
    require(glifistore::sql::generated::is_reserved_keyword("select"), "generated keyword table failed");
    require(!glifistore::sql::generated::is_reserved_keyword("identifier"), "lexer category became reserved");
    require(!glifistore::sql::generated::rules.empty(), "generated FIRST/FOLLOW metadata missing");
}
} // namespace

int main() {
    try {
        test_schema();
        test_expressions();
        test_bigint_literal_boundaries();
        test_statement_boundaries();
        test_expression_tree_height();
        test_infix_token_admission();
        test_quote_scan();
        test_ascii_whitespace_scan();
        test_quoted_tokens();
        test_result_windows();
        test_order_by();
        test_parser_token_text();
        test_doubled_delimiter_unescaping();
        test_generated_parser();
        std::cout << "SQL lexer, Pratt AST and generated grammar tests passed\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
