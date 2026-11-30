#include "glifistore/sql/parser.hpp"

#include <chrono>
#include <cstddef>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <variant>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::sql::Statement;
static_assert(Clock::is_steady);

struct Fixture {
    std::string input;
    std::string expected_text;
    std::size_t iterations;
    std::size_t rows;
};

Fixture make_fixture(std::string_view name) {
    if (name == "mixed_select") {
        return {"SeLeCt CouNt(*) As ToTal FrOm ReCordS WhErE VaLue >= ? OR NoT EnaBleD "
                "OrDeR BY ToTaL DeSc NuLLs LaSt FeTch FiRsT 1 RoW OnLy",
                {},
                10'000,
                0};
    }
    if (name == "bulk_insert") {
        Fixture fixture{"InSeRt InTo ReCordS VaLuEs (3, 'a''b', .5e1, TrUE, NuLL)", "a'b", 200, 128};
        for (std::size_t row = 1; row < fixture.rows; ++row) {
            fixture.input += ", (3, 'a''b', .5e1, TrUE, NuLL)";
        }
        return fixture;
    }
    const bool doubled = name == "doubled_text";
    const std::size_t bytes = name == "short_text" ? 8 : doubled ? 4'096 : 65'536;
    Fixture fixture{"INSERT INTO records VALUES (0, '", {}, bytes < 16 ? 10'000U : 500U, 1};
    for (std::size_t index = 0; index < bytes; ++index) {
        if (doubled && index % 4 == 0) {
            fixture.input += "''";
            fixture.expected_text += '\'';
        } else {
            fixture.input += 'a';
            fixture.expected_text += 'a';
        }
    }
    fixture.input += "')";
    return fixture;
}

bool matches_fixture(const Statement& result, const Fixture& fixture) {
    if (fixture.rows == 0) {
        const auto* select = std::get_if<glifistore::sql::Select>(&result);
        return select && select->table == "records" && select->projections.size() == 1 &&
               select->projections.front()->name == "count" && select->aliases.front() == "total" &&
               select->where && select->where->name == "or" && select->order_by.size() == 1 && select->fetch;
    }
    const auto* insert = std::get_if<glifistore::sql::Insert>(&result);
    if (!insert || insert->table != "records" || insert->rows.size() != fixture.rows) {
        return false;
    }
    for (const auto& row : insert->rows) {
        if (row.size() < 2) {
            return false;
        }
        const auto* text = std::get_if<std::string>(&row[1]->literal);
        if (!text || *text != fixture.expected_text) {
            return false;
        }
    }
    return true;
}

bool run(std::string_view name) {
    const auto fixture = make_fixture(name);
    const auto warm = glifistore::sql::parse(fixture.input);
    if (!warm || !matches_fixture(*warm, fixture)) {
        if (!warm) {
            std::cerr << warm.error().message << '\n';
        }
        return false;
    }
    const auto start = Clock::now();
    for (std::size_t index = 0; index < fixture.iterations; ++index) {
        const auto parsed = glifistore::sql::parse(fixture.input);
        if (!parsed) {
            return false;
        }
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    std::cout << name << ',' << fixture.input.size() << ',' << fixture.iterations << ',' << elapsed.count()
              << '\n';
    return true;
}

} // namespace

int main(int argc, const char* const* argv) {
    try {
        if (argc == 2) {
            const std::string_view name = argv[1];
            if (name == "mixed_select" || name == "bulk_insert" || name == "short_text" ||
                name == "long_text" || name == "doubled_text") {
                return run(name) ? 0 : 1;
            }
        }
        std::cerr << "Expected mixed_select, bulk_insert, short_text, long_text, or doubled_text\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
    }
    return 1;
}
