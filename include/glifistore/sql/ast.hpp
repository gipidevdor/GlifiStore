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

struct Select;

/// @brief Ordering options for one source column in a window specification.
struct WindowOrdering {
    bool descending = false;  ///< True for DESC.
    bool nulls_first = false; ///< True for NULLS FIRST.
};

/// @brief A parsed expression with fields selected by its kind.
/// @ingroup api_sql
///
/// A node owns its text and literal value. Child nodes are shared through
/// `std::shared_ptr`, so copying an expression can share its descendants.
struct Expression {
    /// Identifies the operation and the interpretation of the node's fields.
    enum class Kind {
        literal,        ///< A decoded SQL literal in literal.
        column,         ///< A column identifier and optional relation qualifier.
        parameter,      ///< A positional marker indexed by parameter_index.
        binary,         ///< An operator name with left and right children.
        unary,          ///< An operator name with one operand.
        call,           ///< An aggregate name with one argument.
        star,           ///< Projection wildcard or aggregate star, optionally relation-qualified in SELECT.
        cast_decimal,   ///< One operand and a DECIMAL precision and scale.
        round_decimal,  ///< One operand followed by an optional scale expression.
        at_time_zone,   ///< One operand and a named time zone in name.
        between,        ///< Value, lower bound and upper bound in source order.
        in_list,        ///< Tested value followed by the nonempty list of candidates.
        truth_test,     ///< Operand tested against the Boolean or UNKNOWN in literal.
        searched_case,  ///< Predicate/result pairs followed by the ELSE value or SQL NULL.
        simple_case,    ///< Operand, key/result pairs and the ELSE value or SQL NULL.
        like,           ///< Subject, pattern and optional ESCAPE expression.
        row_value,      ///< Predicate operand with at least two components in source order.
        overlaps,       ///< Two row values, each containing exactly two period operands.
        ranking_window, ///< Ranking function with partition columns followed by order columns.
        subquery,       ///< Nested scalar SELECT, EXISTS, IN or NOT IN, distinguished by name.
        fulltext_match, ///< Document and query for whole-term membership.
        array_any,      ///< An existential comparison over enumerated array elements.
        array_all,      ///< A universal comparison over enumerated array elements.
        json_test,      ///< TEXT syntax and optional root type, with negation in literal.
        json_exists,    ///< TEXT document and a strict literal SQL/JSON path in name.
        correlated_column, ///< Private execution node with a LATERAL capture index in parameter_index.
        bound_column       ///< Private scalar execution leaf indexing the prepared typed column descriptors.
    };
    Kind kind = Kind::literal;       ///< Node operation.
    Value literal;                   ///< Literal value or truth-test target, including SQL NULL.
    std::string name;                ///< Identifier, operator, aggregate, or time-zone name.
    std::size_t parameter_index = 0; ///< Marker position, bound ordinal or LATERAL capture position.
    std::vector<std::shared_ptr<Expression>> children; ///< Operands in SQL order.
    std::uint8_t decimal_precision = 0;                ///< Target precision for Kind::cast_decimal.
    std::uint8_t decimal_scale = 0;                    ///< Target scale for Kind::cast_decimal.
    std::shared_ptr<const std::string> qualifier{};    ///< Optional relation name for a column or wildcard.
    std::shared_ptr<const Select> subquery{};          ///< Owned query block for Kind::subquery.
    std::shared_ptr<const std::vector<WindowOrdering>>
        window_order{}; ///< Ordering suffix of a ranking window.
};

/// @brief Shared owner of an expression node. An empty handle represents an absent expression.
/// @ingroup api_sql
using Expr = std::shared_ptr<Expression>;

/// @brief CREATE TABLE with column declarations and storage intent.
/// @ingroup api_sql
struct CreateTable {
    std::string table;                              ///< New table name.
    std::vector<Column> columns;                    ///< Declarations in table-column order.
    StorageMode storage = StorageMode::hybrid;      ///< Declared storage intent, HYBRID by default.
    std::vector<std::size_t> primary_key_columns{}; ///< Declared ordinals for a composite primary key.
};

/// @brief INSERT from a SELECT block or one or more VALUES rows.
/// @ingroup api_sql
struct Insert {
    std::string table;                     ///< Target table name.
    std::vector<std::string> columns;      ///< Explicit target columns, empty when omitted.
    std::vector<std::vector<Expr>> rows;   ///< Ordered VALUES rows, empty for a query source.
    std::shared_ptr<const Select> query{}; ///< Source block, absent for VALUES.
};

/// @brief An ORDER BY key naming a projected column or alias.
/// @ingroup api_sql
struct SortKey {
    std::string name;         ///< Unresolved projection name.
    bool descending = false;  ///< True for DESC, false for ascending order.
    bool nulls_first = false; ///< True for NULLS FIRST, false for NULLS LAST.
    std::string qualifier{};  ///< Optional relation qualifier for a directly projected source column.
};

/// @brief The operator and condition of one binary joined table.
struct Join {
    /// @brief Determines which matched and unmatched operand rows to emit.
    enum class Kind {
        inner, ///< Emit matching pairs.
        left,  ///< Emit matching pairs and unmatched left rows.
        right, ///< Emit matching pairs and unmatched right rows.
        full,  ///< Emit matching pairs and unmatched rows from either operand.
        cross  ///< Emit every pair of operand rows.
    };
    Kind kind = Kind::inner;                ///< INNER unless an explicit join type is present.
    Expr on{};                              ///< Explicit Boolean condition when present.
    std::vector<std::string> using_columns; ///< Names merged in explicit USING order.
    std::string using_alias;                ///< Optional qualifier for only the merged columns.
    bool natural = false;                   ///< Derive the merged names from the two operand schemas.
};

/// @brief A catalog table, derived SELECT, or binary joined table.
struct TableReference {
    /// @brief Selects the source data represented by the reference.
    enum class Kind {
        named,   ///< A table resolved by its catalog name.
        derived, ///< A table produced by a SELECT.
        joined   ///< A table produced by joining two operands.
    };
    Kind kind = Kind::named;                       ///< Interpretation of the source fields.
    std::string table;                             ///< Catalog name for a named source.
    std::string alias;                             ///< Qualifier for a named or derived source.
    std::vector<std::string> column_aliases;       ///< Optional complete replacement of operand column names.
    std::shared_ptr<const Select> query{};         ///< The SELECT for a derived source.
    std::shared_ptr<const TableReference> left{};  ///< Left child of a joined table.
    std::shared_ptr<const TableReference> right{}; ///< Right child of a joined table.
    Join join{};                                   ///< Operator of a joined table.
    bool lateral = false;                          ///< Allows the derived SELECT to reference left sources.
};

/// @brief SELECT with source scope, projections, grouping, ordering and paging.
/// @ingroup api_sql
struct Select {
    std::string table;                 ///< Catalog name on the single unrenamed table path.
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
    std::shared_ptr<const TableReference> from{};   ///< FROM tree when a source requires relational binding.
    std::vector<std::shared_ptr<const Select>>
        subqueries{};                          ///< Immediate expression query blocks in SQL order.
    std::shared_ptr<const Select> union_all{}; ///< Optional second root operand of UNION ALL.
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
