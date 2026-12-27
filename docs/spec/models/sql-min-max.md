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

## Adaptive fixed-width column reduction

After binding and the existing depth guard, a direct non-TEXT column can
enter `Admitting` when the SELECT scan option, row threshold and bounded
executor permit it. The caller must be able to pay two work units per
group member at the original aggregate location. A column read, NULL
exclusion and a comparison within one fixed-width scalar domain incur no
other SQL charge and cannot produce a semantic error. TEXT and expression
operands retain their checked ordinary comparisons and work order.

`Admitting → Scanning` borrows the same immutable input and group order.
Each range retains one owning non-TEXT value or NULL, using strict
improvement in encounter order. `Scanning → Joined` waits for every
worker. The caller folds the range winners by the same strict comparison
in increasing range order. Both levels keep the earliest representation
when values compare equal, including signed DOUBLE zero and equal DECIMAL
representations. `Joined → Emit` charges the exact two visits per row and
returns the owning value. Any failed acquisition or callback has a serial
successor after acknowledgment with the original budget and input intact.

The batch takes `O(R)` comparisons plus existing input addressing and
`O(P)` fixed-size scratch for `R` group members and `P <= 64` tasks. It
adds no retained storage or I/O. Failed optional work adds at most one
reference traversal. Compare all-NULL, equal representations on opposite
partition sides, live group ordinals, native scratch and mixed layouts.
