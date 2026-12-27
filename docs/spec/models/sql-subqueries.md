# Uncorrelated SELECT subqueries

GFS-SQL-001 and GFS-MODEL-001 extend the SQL/Foundation scalar subquery,
EXISTS predicate and IN predicate productions in the
[pinned grammar](../../../grammar/iso/sql-foundation-2023.bnf.xml).
The [V3 paged relational path](v3-paged-joins.md) keeps the typed result
and its membership ordinals in statement-private staging.

## States, transitions and scope

The initial state is parsing an admitted SELECT in a single transaction view.
The parser owns each nested SELECT and records its immediate parent. Markers
retain SQL encounter order across query blocks. One occurrence has exactly one
mode (scalar, EXISTS, IN or NOT IN). Each nested SELECT binds names in its own
source scope. An unresolved outer reference fails binding. Subquery operands
of modifying statements and row-valued membership are outside this increment.

| From | Guard and action | Outcome |
| --- | --- | --- |
| Parse | Recognize a parenthesized SELECT, EXISTS (SELECT ...), or the SELECT branch of IN. Check nesting, count and the surrounding expression limits before descent. | The expression and its enclosing block share ownership of immutable nested syntax. |
| Observe | A transaction starts evaluating the outer query. | All source tables, including nested branches, enter its regular read dependency set. |
| Describe | Bind the complete inner block using the same parameters and catalog. Obtain result width and scalar domain from the bound projection, including stars. | No row or projection is evaluated. Scalar and membership modes require exactly one column. IN binds its tested operand first and checks type compatibility even for empty relations. EXISTS accepts any supported width. |
| Bound | The expression is skipped by CASE, row filtering, pagination or an empty outer source. | Its materialized result remains absent. |
| Bound | First demand under the same execution. Evaluate the described query against the same immutable view with a shared remaining-work counter. | Cache only a completed result for this occurrence and execution. Private nested state dies with the outer call. |
| Scalar | Zero, one or multiple result rows survive grouping, DISTINCT and pagination. | Produce NULL, the single cell, or a checked cardinality error respectively. |
| Exists | Any row survives grouping, HAVING, DISTINCT and pagination. | Return TRUE on existence, FALSE otherwise. Bind projection expressions. Evaluate their values only when DISTINCT and an effective nonzero OFFSET require cardinality of distinct rows. ORDER BY cannot change existence. |
| Membership | Evaluate the left expression, then demand the single-column inner result. | Search non-NULL keys with the ordinary exact scalar comparison. Equality wins. Empty RHS yields FALSE even for a NULL left value. A nonempty RHS with no match yields UNKNOWN if either operand can supply NULL, otherwise FALSE. NOT IN complements only known results. |
| Any | A syntax, binding, cardinality, work, allocation or size guard fails. | Return the first reached failure through the ordinary statement boundary and release private output. The catalog and earlier successful transaction statements retain their previous state. |

## Bounds and refinement obligations

At most 16 subqueries and four nested subquery levels are admitted per SQL
statement, in addition to the existing token, node and recursion bounds.
Each nested block propagates its maximum expression height to its parent, so
combining left-deep expressions across block boundaries retains the 128-level
bound between the outer expression and the deepest nested operand.
Description metadata is memoized by owned SELECT identity. Each reached
occurrence executes at most once. Binding the inner block again on first
execution does not require re-describing its descendants. Distinct scopes and
parameters of separate client calls never share materialized values. Ordinary
query work, comparisons and non-NULL membership indexing are charged to the
outer statement work counter. The scope has no retries, publication or worker
callbacks. Completion assumes the ordinary finite SELECT and allocation paths.

For a membership result with m rows and n probes the comparison-based index
needs O(m log(m+1) + n log(m+1)) comparisons. TEXT comparisons also inspect
the compared byte prefixes. The index permutes the privately owned result rows
in place and tracks NULL separately. The empty and all-NULL cases require
constant work per probe after indexing. Results have the existing per-query
row, cell and byte limits. Retained subquery rows and logical payload bytes
are additionally capped across the statement. In-flight queries have at most
four nested consumers with the existing result and workspace bounds each.
A scalar streaming query needs at most two surviving rows to identify excess
cardinality. Existence usually needs one. Sorting and duplicate elimination
can require larger intermediate results under the ordinary SELECT caps.

An indexed membership probe constructs the same existential equality verdict
as an `IN` list or `= ANY` array. The empty relation contributes the false
identity. A matching key contributes TRUE even if other rows carry NULL. With
no equality witness, a NULL encountered on either side of a nonempty
comparison contributes UNKNOWN. A completed verdict uses the same conversion
to a SQL value as an eager comparison fold, including `NOT IN`, which
exchanges TRUE and FALSE and fixes UNKNOWN. This step takes constant work and
space after the probe. It does not evaluate any operand or consume any work
allowance. Left evaluation, first demand, retention, sorting, probe comparison
and error order retain their existing accounting. List and array evaluation
still evaluates candidates in encounter order even after a decisive verdict.

Verification covers duplicate and NULL membership, empty relations, cardinality
after slicing, lazy CASE and EXISTS projections, correlation rejection, type
errors, group scope, shared parameter ordinals, nesting limits and snapshot
dependencies. No on-disk representation or publication transition changes.

## Reuse of a named source binding

Status [I] implemented refinement of Describe and Bound for an uncorrelated
expression subquery with an ordinary named source. Retain the checked SELECT
preparation and a borrow of its table until first demand or statement exit.
The enclosing call owns the syntax and immutable catalog view, and its
parameters remain available throughout. Joined and derived sources continue
using their existing description and demand transitions.

| From | Guard and action | Outcome |
| --- | --- | --- |
| Describe | Check the named table and bind its complete block in ordinary SQL order. Prepare offset, fetch and the usual scalar or EXISTS demand cap. Verify scalar and membership width. Release labels after their existing checks. | Retain only the checked preparation and its table borrow. |
| Bound | An enclosing branch skips the expression. | Release the preparation at statement exit without executing rows. |
| Bound | A scalar, existence or membership expression first demands this occurrence. The preparation belongs to the same AST, catalog and parameters. | Consume the preparation once, with the current shared execution work. Apply the existing result and indexing guards. |
| Any active state | Binding, demand or allocation fails. | Return the first reached checked failure and destroy the private state. No retry or partial result escapes. |

This removes one full preparation on each demanded named block. If the
first bind takes `B` work and holds `P` bytes of preparation, the removed
second bind saves `B` work. Describe retains `P` bytes until demand or exit.
At most 16 nested occurrences, with at most four active evaluation levels,
bound this retention under the existing token, schema and plan limits.
Completed and skipped queries perform no additional row traversals or I/O.
An admitted named zone remains bound to its checked rule handle through
demand under the [temporal model](temporal-operations.md). Execution does not
repeat the zone lookup. No logical SQL work charge belongs to preparation.

The [engine witnesses](../../../tests/engine_tests.cpp) cover parameterized
slicing, grouping, exact diagnostic precedence through a skipped branch, and
shared work across distinct subquery occurrences. A derived source exercises
the fallback.
