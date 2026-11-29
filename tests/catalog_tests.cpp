#include "core/state.hpp"
#include "glifistore/sql/parser.hpp"

#include <array>
#include <cstddef>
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

glifistore::detail::CatalogState sample() {
    using namespace glifistore;
    detail::CatalogState state;
    state.generation = 42;
    detail::Table table;
    table.columns = {{"id", SqlType::bigint, true, false, 0},
                     {"name", SqlType::text, false, true, 100},
                     {"value", SqlType::real, false, true, 0},
                     {"enabled", SqlType::boolean, false, true, 0}};
    table.storage = StorageMode::hybrid;
    auto base = std::make_shared<detail::ColumnSegment>();
    base->row_count = 2;
    base->columns = {{std::int64_t{1}, std::int64_t{2}},
                     {std::string{"one"}, std::monostate{}},
                     {1.25, -2.5},
                     {true, false}};
    table.base = std::move(base);
    table.delta.push_back(Row{{std::numeric_limits<std::int64_t>::min(), std::string{"three"}, 3.5, true}});
    state.tables.emplace("sample", std::move(table));
    return state;
}

void round_trip() {
    using namespace glifistore::detail;
    const auto original = sample();
    auto encoded = encode_catalog(original);
    require(encoded.has_value(), "encode mixed base/delta catalog");
    const auto decoded = decode_catalog(*encoded);
    require(decoded && decoded->generation == original.generation, "catalog generation round trip");
    const auto& table = decoded->tables.at("sample");
    require(table.base && table.base->row_count == 2 && table.delta.size() == 1,
            "physical base/delta layout preserved");
    const auto rows = materialize(table);
    const auto expected = materialize(original.tables.at("sample"));
    require(rows.size() == expected.size(), "no record duplicated or omitted by codec");
    for (std::size_t index = 0; index < rows.size(); ++index) {
        require(rows[index].values == expected[index].values, "typed record bytes round trip");
    }
    for (std::size_t bytes = 0; bytes < encoded->size(); ++bytes) {
        require(!decode_catalog(std::span<const std::byte>(*encoded).first(bytes)),
                "truncated payload accepted");
    }
    auto trailing = *encoded;
    trailing.push_back(std::byte{0});
    require(!decode_catalog(trailing), "trailing payload bytes accepted");
    auto invalid_boolean = *encoded;
    invalid_boolean.back() = std::byte{2};
    require(!decode_catalog(invalid_boolean), "noncanonical BOOLEAN accepted");
    auto excessive_tables = *encoded;
    excessive_tables[16] = std::byte{0xff};
    require(!decode_catalog(excessive_tables), "oversized table count accepted");
    auto bad_magic = *encoded;
    bad_magic[0] = std::byte{0};
    require(!decode_catalog(bad_magic), "unknown catalog format accepted");
}

void malformed_state() {
    using namespace glifistore;
    auto state = sample();
    state.tables.at("sample").delta[0].values[0] = std::int64_t{1};
    require(!detail::encode_catalog(state), "duplicate PRIMARY KEY encoded");
    state = sample();
    state.tables.at("sample").delta[0].values[0] = std::monostate{};
    require(!detail::encode_catalog(state), "NULL PRIMARY KEY encoded");
    state = sample();
    state.tables.at("sample").delta[0].values[2] = std::numeric_limits<double>::infinity();
    require(!detail::encode_catalog(state), "infinite DOUBLE encoded");
    state = sample();
    state.tables.at("sample").delta[0].values[1] = std::string(101, 'a');
    require(!detail::encode_catalog(state), "VARCHAR constraint ignored by codec");
    state = sample();
    auto ragged = std::make_shared<detail::ColumnSegment>(*state.tables.at("sample").base);
    ragged->columns[0].pop_back();
    state.tables.at("sample").base = std::move(ragged);
    require(!detail::encode_catalog(state), "ragged column segment encoded");
}

glifistore::Result<glifistore::QueryResult> execute(glifistore::detail::CatalogState& state,
                                                    std::string_view input,
                                                    std::span<const glifistore::Value> parameters = {}) {
    const auto statement = glifistore::sql::parse(input);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    return glifistore::detail::run_statement(state, *statement, parameters);
}

glifistore::QueryResult take(glifistore::Result<glifistore::QueryResult> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void execution_semantics() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (id BIGINT PRIMARY KEY, n BIGINT, flag BOOLEAN, description TEXT)"));
    take(execute(state, "INSERT INTO a VALUES (1, 9007199254740993, NULL, 'x'), (2, NULL, TRUE, 'y')"));
    const auto nulls =
        take(execute(state, "SELECT flag AND FALSE, flag OR TRUE, NOT flag, n = NULL FROM a WHERE id = 1"));
    require(!nulls.rows[0].get<bool>(0) && nulls.rows[0].get<bool>(1),
            "SQL three-valued logic annihilators failed");
    require(std::holds_alternative<std::monostate>(nulls.rows[0].values[2]) &&
                std::holds_alternative<std::monostate>(nulls.rows[0].values[3]),
            "SQL NULL propagation failed");
    const auto exact =
        take(execute(state, "SELECT n > 9007199254740992.0, n = 9007199254740992.0 FROM a WHERE id=1"));
    require(exact.rows[0].get<bool>(0) && !exact.rows[0].get<bool>(1),
            "mixed numeric comparison rounded BIGINT");
    const auto grouped = take(execute(state, "SELECT flag, COUNT(n), COUNT(*), SUM(n) FROM a GROUP BY flag"));
    require(grouped.rows.size() == 2, "NULL grouping failed");
    require(!execute(state, "SELECT SUM(description) FROM a WHERE FALSE"),
            "binder accepted invalid aggregate hidden by filter");
    require(!execute(state, "SELECT id, SUM(n) FROM a"), "ungrouped projection accepted");
    require(!execute(state, "SELECT COUNT(SUM(n)) FROM a"), "nested aggregate accepted");
    require(!execute(state, "SELECT n FROM a WHERE n"), "non-BOOLEAN predicate accepted");
    require(!execute(state, "SELECT id + 9223372036854775807 FROM a"), "BIGINT addition overflow accepted");
    require(!execute(state, "SELECT -9223372036854775808 / -1 FROM a"), "BIGINT division overflow accepted");
    require(!execute(state, "SELECT -9223372036854775808 * -1 FROM a"),
            "BIGINT multiplication overflow accepted");
    require(!execute(state, "SELECT 9223372036854775807 - -1 FROM a"),
            "BIGINT subtraction overflow accepted");
    require(!execute(state, "SELECT 1 / 0 FROM a"), "division by zero accepted");
    take(execute(state, "UPDATE a SET n = id, id = n WHERE id=1"));
    const auto simultaneous = take(execute(state, "SELECT id, n FROM a WHERE n=1"));
    require(simultaneous.rows[0].get<std::int64_t>(0) == 9007199254740993 &&
                simultaneous.rows[0].get<std::int64_t>(1) == 1,
            "UPDATE assignments were sequential");
}

void bounded_aggregation() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (n BIGINT)"));
    state.tables.at("a").delta.resize(100000, Row{{std::int64_t{1}}});
    std::string input = "SELECT COUNT(*)";
    for (int index = 1; index < 128; ++index) {
        input += ", COUNT(*)";
    }
    input += " FROM a";
    const auto result = execute(state, input);
    require(!result && result.error().code == ErrorCode::limit,
            "aggregate execution budget was not enforced");
}

void parameter_binding() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (id BIGINT PRIMARY KEY, name TEXT)"));
    const std::array<Value, 2> values = {std::int64_t{42}, std::string{"Mario"}};
    take(execute(state, "INSERT INTO a VALUES (?, ?)", values));
    const auto selected =
        take(execute(state, "SELECT name FROM a WHERE id = ?", std::span<const Value>(values).first(1)));
    require(selected.rows.size() == 1 && selected.rows[0].get<std::string>(0) == "Mario",
            "parameterized INSERT and SELECT binding failed");
    require(!execute(state, "SELECT name FROM a WHERE id = ?"), "missing parameter accepted");
    require(!execute(state, "SELECT name FROM a", values), "extra parameters accepted");
}
} // namespace

int main() {
    try {
        round_trip();
        malformed_state();
        execution_semantics();
        bounded_aggregation();
        parameter_binding();
        std::cout << "catalog codec layout, truncation and constraint tests passed\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
