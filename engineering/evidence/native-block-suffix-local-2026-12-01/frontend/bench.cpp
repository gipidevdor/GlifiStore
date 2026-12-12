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
    if (name == "parameter_insert") {
        Fixture fixture{"INSERT INTO records VALUES (?, ?, ?, ?)", {}, 500, 128};
        for (std::size_t row = 1; row < fixture.rows; ++row) {
            fixture.input += ", (?, ?, ?, ?)";
        }
        return fixture;
    }
    if (name == "wide_names" || name == "colliding_names") {
        Fixture fixture{"SELECT ", {}, 2000, 0};
        for (std::size_t column = 0; column < 128; ++column) {
            if (column != 0) {
                fixture.input += ", ";
            }
            if (name == "wide_names") {
                fixture.input += "business_column_" + std::to_string(column);
            } else {
                fixture.input += "so" + std::to_string(column % 10);
            }
        }
        fixture.input += " FROM records";
        return fixture;
    }
    if (name == "simple_select") {
        return {R"(SELECT business_number, "Owner", created_at FROM records WHERE active = ?)", {}, 20000, 0};
    }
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
    if (name == "typed_values") {
        constexpr std::string_view row =
            "(DATE '2000-02-29', 'event', TIME '12:34:56.123456', TIMESTAMP "
            "'1969-12-31 "
            "23:59:59.999999', "
            "TIMESTAMP '1970-01-01 05:30:00.000001+05:30', TIME '00:00:00-14:00')";
        Fixture fixture{"INSERT INTO records VALUES ", "event", 400, 64};
        fixture.input += row;
        for (std::size_t index = 1; index < fixture.rows; ++index) {
            fixture.input += ", ";
            fixture.input += row;
        }
        return fixture;
    }
    if (name == "early_escape" || name == "sparse_escapes" || name == "sparse_small") {
        const std::size_t extent = name == "sparse_small" ? 256 : 65'536;
        Fixture fixture{"INSERT INTO records VALUES (0, '", {}, extent < 1024 ? 10'000U : 500U, 1};
        for (std::size_t index = 0; index < extent; ++index) {
            if (index == 0 || (name == "sparse_escapes" && index % 512 == 0)) {
                fixture.input += "''";
                fixture.expected_text += '\'';
            } else {
                const char byte = index % 32 == 0 ? '\0' : 'a';
                fixture.input += byte;
                fixture.expected_text += byte;
            }
        }
        fixture.input += "')";
        return fixture;
    }
    if (name == "late_escape") {
        const std::string prefix(32'768, 'a');
        return {"INSERT INTO records VALUES (0, '" + prefix + "''tail')", prefix + "'tail", 500, 1};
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

bool matches_fixture(const Statement& result, const Fixture& fixture, std::string_view name) {
    if (fixture.rows == 0) {
        const auto* select = std::get_if<glifistore::sql::Select>(&result);
        if (name == "wide_names" || name == "colliding_names") {
            if (!select || select->table != "records" || select->projections.size() != 128) {
                return false;
            }
            for (std::size_t column = 0; column < select->projections.size(); ++column) {
                const auto expected = name == "wide_names" ? "business_column_" + std::to_string(column)
                                                           : "so" + std::to_string(column % 10);
                const auto& projection = *select->projections[column];
                if (projection.kind != glifistore::sql::Expression::Kind::column ||
                    projection.name != expected) {
                    return false;
                }
            }
            return true;
        }
        if (name == "simple_select") {
            using Kind = glifistore::sql::Expression::Kind;
            return select && select->table == "records" && select->projections.size() == 3 &&
                   select->projections[0]->kind == Kind::column &&
                   select->projections[0]->name == "business_number" &&
                   select->projections[1]->kind == Kind::column && select->projections[1]->name == "Owner" &&
                   select->projections[2]->kind == Kind::column &&
                   select->projections[2]->name == "created_at" && select->where &&
                   select->where->name == "=" && select->where->children.size() == 2 &&
                   select->where->children[1]->kind == Kind::parameter &&
                   select->where->children[1]->parameter_index == 0;
        }
        return select && select->table == "records" && select->projections.size() == 1 &&
               select->projections.front()->name == "count" && select->aliases.front() == "total" &&
               select->where && select->where->name == "or" && select->order_by.size() == 1 && select->fetch;
    }
    const auto* insert = std::get_if<glifistore::sql::Insert>(&result);
    if (!insert || insert->table != "records" || insert->rows.size() != fixture.rows) {
        return false;
    }
    if (name == "parameter_insert") {
        using Kind = glifistore::sql::Expression::Kind;
        std::size_t parameter = 0;
        for (const auto& row : insert->rows) {
            if (row.size() != 4) {
                return false;
            }
            for (const auto& cell : row) {
                if (cell->kind != Kind::parameter || cell->parameter_index != parameter++) {
                    return false;
                }
            }
        }
        return true;
    }
    for (const auto& row : insert->rows) {
        if (row.size() < 2) {
            return false;
        }
        const auto* text = std::get_if<std::string>(&row[1]->literal);
        if (!text || *text != fixture.expected_text) {
            return false;
        }
        if (name == "typed_values" &&
            (row.size() != 6 || std::get<glifistore::Date>(row[0]->literal).days_since_epoch() != 11'016 ||
             std::get<glifistore::Time>(row[2]->literal).coordinate() != 45'296'123'456 ||
             std::get<glifistore::Timestamp>(row[3]->literal).microseconds_since_epoch() != -1 ||
             std::get<glifistore::TimestampWithZone>(row[4]->literal).coordinate() != 1 ||
             std::get<glifistore::TimeWithZone>(row[5]->literal).coordinate() != 50'400'000'000)) {
            return false;
        }
    }
    return true;
}

bool run(std::string_view name) {
    const auto fixture = make_fixture(name);
    const auto warm = glifistore::sql::parse(fixture.input);
    if (!warm || !matches_fixture(*warm, fixture, name)) {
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
            if (name == "parameter_insert" || name == "simple_select" || name == "mixed_select" ||
                name == "bulk_insert" || name == "typed_values" || name == "short_text" ||
                name == "long_text" || name == "doubled_text" || name == "late_escape" ||
                name == "wide_names" || name == "colliding_names" || name == "early_escape" ||
                name == "sparse_escapes" || name == "sparse_small") {
                return run(name) ? 0 : 1;
            }
        }
        std::cerr << "Expected a supported frontend fixture name\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
    }
    return 1;
}
