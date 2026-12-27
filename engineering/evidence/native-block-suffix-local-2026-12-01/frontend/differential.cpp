#include "glifistore/sql/parser.hpp"

#include <array>
#include <cstddef>
#include <iostream>
#include <string>
#include <string_view>
#include <variant>

namespace {

using glifistore::sql::Expression;
using glifistore::sql::Select;

void field(std::string_view text) {
    std::cout << text.size() << ':' << text;
}

void evaluate(std::string_view sql) {
    const auto parsed = glifistore::sql::parse(sql);
    if (!parsed) {
        const auto& error = parsed.error();
        std::cout << "error," << static_cast<int>(error.code) << ',' << error.offset << ',';
        field(error.message);
    } else {
        const auto& select = std::get<Select>(*parsed);
        const auto& expression = *select.projections.front();
        std::cout << "select," << static_cast<int>(expression.kind) << ',' << expression.literal.index()
                  << ',';
        field(select.table);
        field(select.aliases.front());
        field(expression.name);
        if (expression.kind == Expression::Kind::literal) {
            field(std::get<std::string>(expression.literal));
        }
    }
    std::cout << '\n';
}

void check(char quote, std::string_view body) {
    const auto token = quote + std::string(body) + quote;
    const auto prefix = "SELECT " + token;
    evaluate(prefix + " FROM records");
    evaluate(prefix + " FROM");
    evaluate(prefix + "FROM? records");
    evaluate(prefix + quote);
    evaluate("SELECT x AS " + token + " FROM records");
}

} // namespace

int main() {
    constexpr std::array<std::size_t, 17> extents{0,   1,   2,   3,   31,  63,  64,  125, 126,
                                                  127, 128, 129, 253, 254, 255, 256, 511};
    for (const char quote : {'\'', '"'}) {
        for (const auto extent : extents) {
            std::string run(extent, 'A');
            for (std::size_t index = 0; index < run.size(); index += 39) {
                run[index] = '\0';
            }
            const std::string pair(2, quote);
            check(quote, run);
            check(quote, pair + run);
            check(quote, run + pair);
            check(quote, pair + run + pair);
            check(quote, pair + pair + run);
            for (const auto inner : extents) {
                check(quote, pair + run + pair + std::string(inner, 'q') + pair);
            }
        }
        const std::string pair(2, quote);
        const std::string run(7'999, 'S');
        check(quote, pair + run + pair + run + pair);
    }
}
