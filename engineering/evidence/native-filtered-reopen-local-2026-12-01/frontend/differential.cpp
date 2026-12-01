#include "glifistore/sql/generated_grammar.hpp"
#include "glifistore/sql/parser.hpp"

#include <cstddef>
#include <iostream>
#include <string>
#include <string_view>
#include <variant>

namespace {

using glifistore::sql::CreateTable;
using glifistore::sql::Expression;
using glifistore::sql::Insert;
using glifistore::sql::Select;

void field(std::string_view text) {
    std::cout << text.size() << ':' << text;
}

void emit_node(const Expression& expression) {
    std::cout << static_cast<int>(expression.kind) << ',' << expression.parameter_index << ','
              << expression.literal.index() << ',' << expression.children.size() << ',';
    field(expression.name);
    for (const auto& child : expression.children) {
        emit_node(*child);
    }
}

void evaluate(std::string_view sql) {
    const auto result = glifistore::sql::parse(sql);
    if (!result) {
        const auto& error = result.error();
        std::cout << "error," << static_cast<int>(error.code) << ',' << error.offset << ',';
        field(error.message);
    } else if (const auto* select = std::get_if<Select>(&*result)) {
        field(select->table);
        for (const auto& projection : select->projections) {
            emit_node(*projection);
        }
        for (const auto& alias : select->aliases) {
            field(alias);
        }
    } else if (const auto* create = std::get_if<CreateTable>(&*result)) {
        field(create->table);
        for (const auto& column : create->columns) {
            field(column.name);
            std::cout << static_cast<int>(column.type) << ',';
        }
    } else if (const auto* insert = std::get_if<Insert>(&*result)) {
        field(insert->table);
        for (const auto& column : insert->columns) {
            field(column);
        }
        for (const auto& row : insert->rows) {
            for (const auto& expression : row) {
                emit_node(*expression);
            }
        }
    } else {
        std::cout << result->index();
    }
    std::cout << '\n';
}

void check(const std::string& word) {
    evaluate("SELECT " + word + " FROM records");
    evaluate("SELECT a FROM " + word);
    evaluate("SELECT a AS " + word + " FROM records");
    evaluate("CREATE TABLE " + word + " (value bigint)");
    evaluate("CREATE TABLE records (" + word + " bigint)");
    evaluate("INSERT INTO records (" + word + ") VALUES (?)");
    evaluate("SELECT \"" + word + "\" FROM records");
}

} // namespace

int main() {
    for (const auto word : glifistore::sql::generated::reserved_keywords) {
        check(std::string(word));
        auto upper = std::string(word);
        for (auto& ch : upper) {
            if (ch >= 'a' && ch <= 'z') {
                ch = static_cast<char>(ch - 'a' + 'A');
            }
        }
        check(upper);
    }
    constexpr std::string_view initials = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_";
    for (const auto first : initials) {
        for (std::size_t length = 1; length <= 38; ++length) {
            auto name = std::string(length, '_');
            name.front() = first;
            if (length > 1) {
                name.back() = '9';
            }
            check(name);
        }
    }
}
