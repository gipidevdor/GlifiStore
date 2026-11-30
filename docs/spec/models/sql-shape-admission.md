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
