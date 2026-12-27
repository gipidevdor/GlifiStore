# SQL expression and projection shape admission

- Status [I] implemented refinement for GFS-SQL-001 and GFS-MODEL-001
- Authorities [frontend](frontend-tooling.md), [wide columns](wide-column-capacity.md), [SELECT ownership](borrowed-select-input.md)
- Local witnesses [native code quality](../../../engineering/evidence/native-code-quality-local-2026-11-30/README.md)

The parser's recursion depth describes active calls. A sequence of left-associative
operators can build a tall tree while retaining only a few parser calls. Track tree
height when joining nodes so the owning AST and any partially constructed statement
can be traversed or destroyed within the same existing 128-level expression bound.
The expanded SELECT projection width is a separate admission dimension. A short
list of stars can otherwise request many more than the 10,000 projected slots.

`Q = {Parse, Combine, Parsed, AdmitProjectionShape, PrepareProjections, Bound,
Emit, Done, Reject}`. Entry states are `Parse` and `AdmitProjectionShape`. Mode is
parser construction or SELECT execution over ordinary, grouped or aggregate input.
Data includes the existing recursion and node counters, each completed subtree's
height, the stable parsed projection list and schema, expanded width, and scalar
evaluation/work context. Outcomes are the existing owning AST or result and the
typed parser/executor errors.

| Transition | Guard and effect |
| --- | --- |
| `Parse → Combine` | A leaf has height one. Parentheses retain the height of their contained expression. A unary operator or aggregate has one child and a binary operator has two, including the literal child of `IS [NOT] NULL`. |
| `Combine → Parse` | Its height is one plus the maximum child height. Check it before attaching children to a new parent. Existing parser call-depth, token and node limits still apply. |
| `Combine → Reject` | A subtree of height greater than 128 returns `limit` at the current token offset. All already assembled subtrees stay at most 128 levels tall. |
| `AdmitProjectionShape → PrepareProjections` | Count each explicit projection as one and each unaliased star as the checked schema width. Check star-alias rejection in statement order. Accumulate at most 10,000 slots before allocating expanded output metadata. |
| `AdmitProjectionShape → Reject` | After checking alias legality, a zero or excessive expanded width returns `limit`. No expanded projection or result metadata is built. |
| `PrepareProjections → Bound` | Borrow explicit expression owners from the stable AST and represent star columns directly by schema ordinal. Preserve projected names, ORDER BY name/alias binding and ambiguity, explicit expression binding, and the existing GROUP BY column guard for either representation. |
| `Bound → Emit` | Both forms visit projections in written and schema order. Each direct column read charges one expression work step and copies the active row's value into the owning result. Apply the same candidate limits and paging behavior. |
| `Emit → Done/Reject` | Publish the existing owning result or discard all temporary projection and row state on a checked error. No projection owner outlives its stable statement, table or input. |

Each ordinal introduced by star expansion is in schema bounds. The existing
grouping guard excludes an ungrouped star from a global aggregate, so a direct
projection always has an admitted logical row. Explicit AST binding and evaluation
retain their existing type rules, traversal, NULL outcomes and parameter checks.
For previously accepted execution, expand each ordinal in the reference to the
equivalent column leaf and compare metadata, work charges and owned row values.
Wide star-only queries without a predicate or grouping need no schema name map.
The parser no longer accepts an operator chain that exceeds the execution depth
budget. This refinement does not change SQL grammar, the AST representation or
storage. It imposes a bound on projection preparation and AST height, not total
query time or process memory.

Witnesses cover the exact left-associated height limit, excessive left and mixed
precedence trees, repeated stars above the expanded width limit, exact-boundary
star SELECT, and mixed star/explicit ordering, grouping and diagnostics.
[SQL parser tests](../../../tests/sql_tests.cpp) · [Capacity tests](../../../tests/capacity_tests.cpp)

## Table-level primary-key admission

The [pinned SQL:2023 grammar](../../../grammar/iso/sql-foundation-2023.bnf.xml)
uses a column-name list for a table constraint. This frontend admits a
bare `PRIMARY KEY (column[, ...])` among the column declarations. The schema
is assembled privately before binding references, allowing references to
later declarations and retaining the order written in the constraint.

| Transition | Guard and effect |
| --- | --- |
| `ParseColumn → Collect` | Read a column using ordinary identifier folding and quoting. Record an explicit `NULL` separately from the nullable default. Permit at most 10,000 column declarations. |
| `ParseKey → Collect` | Collect one to 10,000 names and their token offsets. A repeated table key or a combination of table and inline key declarations rejects with the duplicate-clause diagnostic. Inline-only declarations keep their current route. |
| `Collect → Bind` | The table contains at least one column, and the complete table key has been parsed. Sort the first 32 references by name and written position. A duplicate in this prefix is the earliest possible failure. For longer valid prefixes, sort the complete compact index. Among equal names, use the earliest repeated reference in written order for the duplicate diagnostic. |
| `Bind → Admit` | Resolve every listed name to a unique in-scope column. Visit references in key order for unresolved names and explicit `NULL`. Valid components become non-nullable. A unary constraint uses the existing column flag. A composite constraint owns its ordered, distinct schema ordinals and leaves every unary flag clear. |
| `Bind → Reject` | An ambiguous column declaration, duplicate key name, missing column or conflicting explicit `NULL` returns the checked diagnostic before any AST is handed to execution. The affected key token supplies its original byte offset. |

With `C` columns, `K` key names, `A` explicit `NULL` declarations and
maximum identifier length `L` in bytes, sorting and name binding take
`O((C + K) (1 + log(K + 1)) (1 + L))` worst-case work. Explicit-null
metadata follows column order, supporting bounded binary search by
ordinal in `O(K (1 + log(A + 1)))` work. Auxiliary storage is linear in
the key list and the explicit nullability declarations, including owned
key spelling. The name lookup uses 32 inline 16-bit indices and, after
a longer prefix passes, one contiguous allocation of `K` indices. The
bounded prefix sort adds constant work in the key count, with each name
comparison still bounded by `L`. The 10,000-name admission bound fits an
index. The owning AST retains at most `K`
additional ordinal words. Statements without a table key skip its
deferred binding. The parser performs no catalog access or I/O. Witnesses
cover mixed scalar types, forward and quoted references, key order,
unary lowering, exact limits and error precedence between multiple
duplicate spellings in both the inline and wide modes.
