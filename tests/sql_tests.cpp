#include "glifistore/sql/generated_grammar.hpp"
#include "glifistore/sql/lexer.hpp"
#include "glifistore/sql/parser.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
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
        test_statement_boundaries();
        test_result_windows();
        test_order_by();
        test_generated_parser();
        std::cout << "SQL lexer, Pratt AST and generated grammar tests passed\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
