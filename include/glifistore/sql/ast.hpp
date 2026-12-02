#pragma once

#include "glifistore/types.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace glifistore::sql {

struct Expression {
    enum class Kind {
        literal,
        column,
        parameter,
        binary,
        unary,
        call,
        star,
        cast_decimal,
        round_decimal,
        at_time_zone,
        between,
        in_list,
        truth_test,
        searched_case,
        simple_case,
        like
    };
    Kind kind = Kind::literal;
    Value literal;
    std::string name;
    std::size_t parameter_index = 0;
    std::vector<std::shared_ptr<Expression>> children;
    std::uint8_t decimal_precision = 0;
    std::uint8_t decimal_scale = 0;
    std::shared_ptr<const std::string> qualifier{};
};

using Expr = std::shared_ptr<Expression>;

struct CreateTable {
    std::string table;
    std::vector<Column> columns;
    StorageMode storage = StorageMode::hybrid;
};

struct Insert {
    std::string table;
    std::vector<std::string> columns;
    std::vector<std::vector<Expr>> rows;
};

struct SortKey {
    std::string name;
    bool descending = false;
    bool nulls_first = false;
    std::string qualifier{};
};

struct Select {
    std::string table;
    std::vector<Expr> projections;
    std::vector<std::string> aliases;
    Expr where;
    std::vector<std::string> group_by;
    std::vector<SortKey> order_by{};
    Expr offset{};
    Expr fetch{};
    bool distinct = false;
    Expr having{};
    std::string table_alias{};
    std::vector<std::string> group_by_qualifiers{};
};

struct Assignment {
    std::string column;
    Expr value;
};

struct Update {
    std::string table;
    std::vector<Assignment> assignments;
    Expr where;
};

struct Delete {
    std::string table;
    Expr where;
};

using Statement = std::variant<CreateTable, Insert, Select, Update, Delete>;

} // namespace glifistore::sql
