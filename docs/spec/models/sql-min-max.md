# Scalar MIN and MAX aggregates

- Status [I] implemented refinement for GFS-SQL-001 and GFS-MODEL-001
- Authorities [client semantics](../client-semantics-v1.md), [bounded scalar types](sql-scalar-types.md) and [operational models](../operational-model-v1.md)

The local subset adds `MIN(value_expression)` and `MAX(value_expression)` from
the pinned grammar's general set functions. A bare or quoted identifier named
`min` or `max` retains its existing column interpretation. The aggregate
interpretation requires an unquoted function name followed by `(`. Aggregate
quantifiers and `FILTER` have separate binding and execution obligations.

`Q = {Recognize, Bind, Scan, Retain, Emit, Reject}`. The entry points are a
scalar expression in the parser and an aggregate expression in the binder.
The mode is minimum or maximum. The state carries the parsed operand, its
bound type, the immutable input and group, the statement work allowance and at
most one retained extremum. No transition changes catalog state or storage.

| State and guard | Transition and outcome |
| --- | --- |
| `Recognize`, unquoted name and opening parenthesis | Parse one argument under the existing expression depth and node limits. Preserve ordinary identifier handling in other contexts. |
| `Bind`, aggregate context with one scalar operand | Bind the operand with nested aggregates disabled. Accept each existing ordered scalar domain and an untyped NULL. The result uses the operand's type. |
| `Bind`, star, nesting, unknown column or nonaggregate context | Reject using the existing aggregate or expression diagnostic. |
| `Scan`, each admitted member in encounter order | Charge one member visit and evaluate the operand once using the existing expression allowance. Ignore NULL. Compare a non-NULL value against the retained extremum using the ordinary typed comparator and charged TEXT comparison. |
| `Retain`, first present argument or strict improvement | Retain a borrow while the immutable input, statement or parameters live. Move a scratch-owned or computed value into a local owner before its temporary expires. Equality retains the first encountered representation. |
| `Scan → Reject`, allowance or checked evaluation error | Return the first failure in the current group and discard the temporary selection. |
| `Emit`, scan complete | Return owned SQL NULL for an empty or all-NULL group. Otherwise copy the retained borrowed value into the result, or move the retained local owner. |

The scan for one aggregate takes linear member visits, plus expression work,
bytes visited by admitted TEXT comparisons and the bytes of its one returned
value. Auxiliary state holds only the current value and one retained value or
borrow, bounded by the two active scalar representations and ordinary
expression depth. Direct-column, literal and parameter operands borrow TEXT
until the final result copy. The reduction reads the query's existing input
in memory. Its retained state ends with the aggregate call. Group membership
and row order use the existing aggregate executor, with one scalar reduction
in encounter order across row, column and mixed layouts.

Refinement witnesses include single and grouped extrema, empty and all-NULL
input, INTEGER and bytewise TEXT order, exact typed DECIMAL and temporal
order, first equal representation, positional operands, previously admitted
column names, invalid contexts, checked operand failures, packed BIGINT scratch
and the exact TEXT work boundary. The engine fixture also compares results
across consolidation with an older snapshot pinned.
[Native engine tests](../../../tests/engine_tests.cpp)
