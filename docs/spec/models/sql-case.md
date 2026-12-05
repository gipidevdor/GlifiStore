# Scalar CASE expressions

This model extends GFS-SQL-001 and GFS-MODEL-001. The pinned
[SQL/Foundation grammar](../../../grammar/iso/sql-foundation-2023.bnf.xml)
defines searched and simple CASE. The admitted simple form compares one scalar
operand against one scalar equality key in each WHEN. Row-valued operands and
predicate or list forms within a simple WHEN require separate binding.

## States and guards

`Q = {Recognize, Bind, EvaluateOperand, TestArm, SelectResult, EvaluateResult, Returned, Rejected}`.
The parser owns the expression tree. The binder and executor borrow that tree,
the current parameters and the row or group supplied by the existing snapshot
or statement-private candidate. The mode is searched or simple. Each mode has
one or more ordered WHEN/THEN arms and an optional ELSE.

| From | Guard | Action and outcome |
| --- | --- | --- |
| Recognize | CASE begins a searched expression | Parse each WHEN and THEN in source order. Each WHEN owns one predicate and each THEN owns one scalar result. |
| Recognize | CASE begins a simple expression | Parse the common value before the first WHEN, followed by ordered scalar key and result pairs. |
| Recognize | CASE is followed by the contextual word AT | Inspect the next token. `CASE AT TIME ZONE` is the column `case` followed by the time-zone operator. Otherwise `at` can begin the value of a simple CASE, including an unquoted column followed by WHEN or arithmetic. |
| Recognize | CASE begins a SELECT expression and a contextual identifier is immediately qualified by a period | If the name can delimit CASE or begin a predicate, the period identifies a qualified operand. Start simple CASE and let ordinary column reference parsing settle the name after the period. A qualified WHEN is a column operand in this mode. |
| Recognize | A valid identifier context uses a delimiter word | Keep its ordinary name and quoting rules. At expression start, a CASE word before a unary sign denotes a CASE expression. Quote an existing column name to select arithmetic interpretation there. |
| Recognize | ELSE omitted | Store an implicit NULL fallback. The ordinary limits count the CASE, its children and maximum depth. |
| Bind | The next syntactic occurrence is present | Bind it in source order. Searched WHEN requires nullable Boolean. Simple WHEN keys use the engine's existing exact comparison domains for the common value and keys. Bind all result arms and the fallback. Require a common non-NULL result domain, with NULL compatible with every admitted domain. |
| EvaluateOperand | Simple mode has a bound common expression | Evaluate it once, holding a borrow from the synchronous owner or a local temporary until the selected arm or fallback is reached. |
| TestArm | Searched WHEN yields TRUE, or simple WHEN compares equal on two non-NULL values | Select the corresponding result expression. Consume the ordinary child-visit and typed comparison charges. |
| TestArm | Searched WHEN yields FALSE or NULL, or simple equality yields FALSE or UNKNOWN | Continue with the next arm without evaluating the skipped THEN. |
| SelectResult | All arms have been tested without a match | Select the ELSE expression, using the existing SQL NULL leaf for an omitted fallback. |
| SelectResult | A branch has been selected | Retain a reference to its syntax under the statement owner. Release temporary CASE operands and key values before evaluating the selected expression. Enter EvaluateResult at the original child depth. |
| EvaluateResult | The caller only needs an operand and the row predicate TEXT allowance is inactive | Evaluate the selected expression through the ordinary borrowed operand path. Return a stable leaf or a value in the caller's scratch. A nested CASE uses the same caller ownership contract. |
| EvaluateResult | The caller needs an owning result or the row predicate TEXT allowance is active | Evaluate the selected expression once into an owning value. The row-predicate caller retains its existing charge for computed TEXT. Query results and assigned values own their returned cells. |
| Any active state | Syntax, binding, arithmetic, allocation or execution work fails | Return the existing first reached checked diagnostic. Discard local execution state and any private uncommitted statement mutation. |

## Refinement and bounds

The shared typed comparator preserves exact BIGINT/DOUBLE equality, DECIMAL
numeric identity, existing temporal comparison and charged TEXT prefix work.
Result arms use one existing scalar domain. Their evaluation therefore retains
the bound type without a lossy branch-dependent conversion. Static binding
checks all occurrences, including branches skipped at runtime. Runtime visits
the common value once, reached WHEN expressions in source order and exactly
one result expression. The ordinary group, transaction, catalog and checked
parameter contracts apply recursively to all children.

For `a` arms, parse storage is O(a) child links plus each operand's own tree.
Binding visits every syntactic operand and computes the result and comparison
domains in O(a) local decisions. Runtime visits at most `a` arms in linear
time plus their evaluated child work and admitted scalar comparison bytes.
Each reached node uses the existing statement work and depth guard. Auxiliary
state per active CASE is constant aside from one common value and the current
temporary, bounded by existing scalar and nesting limits. The CASE frame owns
no table rows, new I/O, retry, retained generation or publication transition.

Branch selection returns a reference to the owning syntax tree, independent of
the tested values. Every reached KEY, condition and result node keeps its
ordinary depth and logical charge. When the selected result is a stable TEXT
leaf of B bytes, borrowing avoids an O(B) copy and O(B) temporary ownership
per reached evaluation. The statement, parameters and input snapshot outlive
the operand visit. A genuinely computed result retains its scratch, and an
active row predicate retains the existing CASE materialization and 64 MiB
allowance. This changes neither row membership nor who owns a returned cell.
Verify nested CASE with a repeated long TEXT parameter, the exact logical work
limit, skipped and selected failures, computed values and projection ownership
after parameter release.

Verification checks source-order parameter numbering, nested branching,
FALSE/UNKNOWN, first match, skipped arithmetic errors, malformed forms,
incompatible types in unreachable arms, mixed layouts and pinned snapshots.
AT disambiguation reads at most two lookahead tokens without moving the cursor.
The first token must be an identifier before reading past it, so the end sentinel
bounds the second lookup. Verify simple CASE with `at`, a compound `at` operand,
and the ordinary time-zone operator on a column named `case` in the same query.
The qualified-operand test has the same two-token bound. The contextual keyword
set is fixed and only inspected after a period is seen. Keep qualification under
the SELECT scope guard. A predicate such as `case IN (...)` keeps its ordinary
left column. Begin searched CASE when WHEN has no qualifying period. Verification
compares both modes with the qualified `in`, `like`, `between` and `when` forms.
