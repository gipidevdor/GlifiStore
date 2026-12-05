// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/// @file
/// @brief Owning syntax tree for GlifiStore SQL statements.
/// @ingroup api_sql

#pragma once

#include "glifistore/types.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace glifistore::sql {

/// @brief A parsed expression with fields selected by its kind.
/// @ingroup api_sql
///
/// A node owns its text and literal value. Child nodes are shared through
/// `std::shared_ptr`, so copying an expression can share its descendants.
struct Expression {
    /// Identifies the operation and the interpretation of the node's fields.
    enum class Kind {
        literal,       ///< A decoded SQL literal in literal.
        column,        ///< A column identifier and optional relation qualifier.
        parameter,     ///< A positional marker indexed by parameter_index.
        binary,        ///< An operator name with left and right children.
        unary,         ///< An operator name with one operand.
        call,          ///< An aggregate name with one argument.
        star,          ///< Projection wildcard or aggregate star, optionally relation-qualified in SELECT.
        cast_decimal,  ///< One operand and a DECIMAL precision and scale.
        round_decimal, ///< One operand followed by an optional scale expression.
        at_time_zone,  ///< One operand and a named time zone in name.
        between,       ///< Value, lower bound and upper bound in source order.
        in_list,       ///< Tested value followed by the nonempty list of candidates.
        truth_test,    ///< Operand tested against the Boolean or UNKNOWN in literal.
        searched_case, ///< Predicate/result pairs followed by the ELSE value or SQL NULL.
        simple_case,   ///< Operand, key/result pairs and the ELSE value or SQL NULL.
        like,          ///< Subject, pattern and optional ESCAPE expression.
        row_value,     ///< Predicate operand with at least two components in source order.
        overlaps       ///< Two row values, each containing exactly two period operands.
    };
    Kind kind = Kind::literal;       ///< Node operation.
    Value literal;                   ///< Literal value or truth-test target, including SQL NULL.
    std::string name;                ///< Identifier, operator, aggregate, or time-zone name.
    std::size_t parameter_index = 0; ///< Zero-based marker position in statement order.
    std::vector<std::shared_ptr<Expression>> children; ///< Operands in SQL order.
    std::uint8_t decimal_precision = 0;                ///< Target precision for Kind::cast_decimal.
    std::uint8_t decimal_scale = 0;                    ///< Target scale for Kind::cast_decimal.
    std::shared_ptr<const std::string> qualifier{};    ///< Optional relation name for a column or wildcard.
};

/// @brief Shared owner of an expression node. An empty handle represents an absent expression.
/// @ingroup api_sql
using Expr = std::shared_ptr<Expression>;

/// @brief CREATE TABLE with column declarations and storage intent.
/// @ingroup api_sql
struct CreateTable {
    std::string table;                         ///< New table name.
    std::vector<Column> columns;               ///< Declarations in table-column order.
    StorageMode storage = StorageMode::hybrid; ///< Declared storage intent, HYBRID by default.
};

/// @brief INSERT with one or more VALUES rows.
/// @ingroup api_sql
struct Insert {
    std::string table;                   ///< Target table name.
    std::vector<std::string> columns;    ///< Explicit target columns, empty when omitted.
    std::vector<std::vector<Expr>> rows; ///< Values in statement order within each row.
};

/// @brief An ORDER BY key naming a projected column or alias.
/// @ingroup api_sql
struct SortKey {
    std::string name;         ///< Unresolved projection name.
    bool descending = false;  ///< True for DESC, false for ascending order.
    bool nulls_first = false; ///< True for NULLS FIRST, false for NULLS LAST.
    std::string qualifier{};  ///< Optional relation qualifier for a directly projected source column.
};

/// @brief Single-table SELECT with projections, grouping, ordering and paging.
/// @ingroup api_sql
struct Select {
    std::string table;                 ///< Source table name.
    std::vector<Expr> projections;     ///< Projection expressions in result order.
    std::vector<std::string> aliases;  ///< One entry per projection, empty when no alias was supplied.
    Expr where;                        ///< Filter expression, empty when omitted.
    std::vector<std::string> group_by; ///< GROUP BY column names.
    std::vector<SortKey> order_by{};   ///< Sort keys in precedence order.
    Expr offset{};                     ///< Optional OFFSET count, a literal or positional marker.
    Expr fetch{};                      ///< Optional FETCH count. An omitted count within FETCH becomes one.
    bool distinct = false;             ///< Deduplicate complete projected rows when true.
    Expr having{};                     ///< Optional Boolean filter evaluated in group context.
    std::string table_alias{};         ///< Optional relation name used to qualify source columns.
    std::vector<std::string> group_by_qualifiers{}; ///< Empty or one optional qualifier per GROUP BY key.
};

/// @brief One target column and expression in an UPDATE SET list.
/// @ingroup api_sql
struct Assignment {
    std::string column; ///< Target column name.
    Expr value;         ///< Right-hand side of the assignment.
};

/// @brief UPDATE with assignments and an optional WHERE filter.
/// @ingroup api_sql
struct Update {
    std::string table;                   ///< Target table name.
    std::vector<Assignment> assignments; ///< Assignments in statement order.
    Expr where;                          ///< Filter expression, empty when omitted.
};

/// @brief DELETE with an optional WHERE filter.
/// @ingroup api_sql
struct Delete {
    std::string table; ///< Target table name.
    Expr where;        ///< Filter expression, empty when omitted.
};

/// @brief Owns the syntax of one statement supported by the frontend.
/// @ingroup api_sql
///
/// The result of parse() remains usable after the input SQL is released.
using Statement = std::variant<CreateTable, Insert, Select, Update, Delete>;

} // namespace glifistore::sql
