# Scalar SQL comparison predicates

This model extends GFS-SQL-001 and the
[frontend and scalar execution model](frontend-tooling.md). The pinned
[SQL/Foundation grammar](../../../grammar/iso/sql-foundation-2023.bnf.xml)
defines `between predicate`, `distinct predicate`, `boolean test` and
`truth value`.

## Contract [I]

`Q = {Parsing, Parsed, Binding, Bound, Evaluating, Compared, Returned, Rejected}`.
The initial state is `Parsing` for SQL and `Binding` for an owning AST from
the parser. Data includes the scanner-admitted tokens, the owning expression,
parameters, a schema from the admitted transaction or read snapshot, row or
group context, occurrence depth and remaining statement work. Modes are
asymmetric interval, symmetric interval, null-safe pair comparison and Boolean
truth test. Each mode permits its positive or negated form.

| From / guard | Transition and outcome |
| --- | --- |
| `Parsing`, scalar `value [NOT] BETWEEN [ASYMMETRIC or SYMMETRIC] lower AND upper` | Own one range node with the value and two bounds in source order. The default is asymmetric. The predicate matches at comparison precedence. Parentheses are available within the bounds, and the delimiter AND belongs to the range. A column named `asymmetric` or `symmetric` can be quoted or parenthesized in the lower-bound position to distinguish it from a mode. |
| `Parsing`, scalar `left IS [NOT] DISTINCT FROM right` | Own a binary node with two operands at comparison precedence. The existing `IS [NOT] NULL` syntax retains its original node shape and semantics. |
| `Parsing`, one comparison tail has completed at this expression level | Allow a Boolean truth test, a logical connective or an expression delimiter. A second comparison, arithmetic operator or zone operator on that completed predicate requires parentheses around the predicate. Report a syntax error at the first prohibited operator. |
| `Parsing`, prefix NOT occurs where a scalar-only operand is required | Reject at NOT. Boolean negation is admitted at its logical precedence, or as the expression inside parentheses in a scalar position. |
| `Parsing`, `operand IS [NOT] TRUE`, `FALSE` or `UNKNOWN` | Own one truth-test node with a single operand and a fixed target. The test binds after ordinary comparisons and before prefix NOT, AND and OR. Additional comparisons or tests on its result require parentheses. |
| `Parsing`, existing depth, node, token or syntax limit fails | Return the parser's checked limit or syntax outcome. Discard its incomplete AST. The new words remain available in existing identifier positions. |
| `Binding`, all children bind in source order | Require the engine's existing scalar comparison compatibility for the pair or all three range operand pairs. Comparison during evaluation uses the value with its lower and upper bounds. A truth-test operand is Boolean or untyped NULL. The result type is nullable Boolean for an interval and non-NULL Boolean for the distinct predicate and truth test. |
| `Binding`, missing parameter, unknown column, invalid child or incompatible types | Return the first binding outcome. Discard private statement work and expose no database mutation. |
| `Evaluating`, node and occurrence are admitted | Charge the standard expression visit and check depth. Evaluate each source operand once from left to right with its ordinary checks. Keep each borrowed leaf or separately owned temporary alive through its final comparison. |
| `Evaluating`, pair or range operands resolved | Apply the canonical checked comparator to non-NULL pairs only. A distinct predicate uses one comparison. For an interval compare value to lower bound, then value to upper bound, and retain the two ordering signs. Use the existing TEXT work surcharge once per performed comparison. |
| `Compared`, scalar comparison outcomes available | For asymmetric mode combine `value >= lower` and `value <= upper` with SQL three-valued AND. In symmetric mode also derive `value <= lower AND value >= upper` from the same ordering signs and combine the two branches with SQL three-valued OR. The negated form maps true to false and false to true, retaining unknown. Distinct returns false for two NULLs, true for exactly one NULL, and the comparator's inequality for two values. Its negation is the Boolean complement. |
| `Evaluating`, truth-test operand resolves to true, false or NULL | Compare the single result against the fixed target. TRUE matches true, FALSE matches false and UNKNOWN matches NULL. The optional negation complements the match. The fixed target does not cause a second expression visit or value comparison charge. |
| `Evaluating` or `Compared`, arithmetic, value, depth or work check fails | Report the ordinary first checked expression error. Statement execution discards its candidate changes and output at the existing boundary. The owning transaction retains earlier successful statements under its usual contract. |

These scalar nodes execute against the same immutable read epoch or
statement-private candidate as the other expressions. They introduce no
publication authority, shared writable state, I/O, background work,
retries or additional recovery transitions. Their liveness depends on the
existing finite statement admission, allocation and evaluation contracts.

After binding all three BETWEEN operands in encounter order, the binder folds
their types through the same comparison-domain guard as IN. Untyped NULL
keeps the existing domain. The first determined type establishes it. Every
later type must belong to that class. BIGINT and DOUBLE share a comparison
class, and each other admitted type has its own class. Checking against the
class representative is equivalent to checking all three pairs. A child
binding error still precedes type incompatibility, and a NULL tested value
still requires the two bounds to be compatible. The fold uses fixed scratch
space and performs two compatibility checks.

## Bounds and refinement obligations

- Each new syntax node requires a fixed number of parser decisions and owns at
  most three traversable child links. Parsing and binding visit each admitted
  subtree once. The existing syntax-byte, token, node and depth limits govern
  arbitrarily nested predicates. No subtree is copied or duplicated.
- The comparison-tail guard is one Boolean in each Pratt invocation. Reading
  a parenthesized primary starts a new invocation, as do the right sides of
  AND and OR. The guard adds constant work per visited operator and rejects
  before parsing or allocating the next operand.
- Evaluation costs the admitted work of the children plus at most two
  comparisons. A compatible TEXT pair can cost linear time in the shorter
  byte length and consumes one extra work unit for each complete 64 bytes.
  The sign of each comparison is reused across both symmetric branches.
  Evaluating a null pair adds no text traversal. The local state per node
  consists of fixed-size references, comparison results and at most three
  `Value` temporaries under existing value size and expression depth bounds.
- Use the exact same comparison semantics as existing scalar comparisons
  across BIGINT, DOUBLE, DECIMAL and admitted temporal, Boolean and text
  values. A scalar NULL can bind against every otherwise admitted comparable
  type. The value in a symmetric interval is evaluated once even when both
  branches depend on it. Visitation follows source order before comparison
  charges, including on rejected statements and NULL outcomes.
- The [row predicate model](sql-row-predicates.md) extends comparison, range,
  membership and NULL tests to admitted constructors. Scalar subqueries
  have independent name scope under the [subquery model](sql-subqueries.md).
- Verification exercises all six truth tests over true, false and unknown,
  predicates with surrounding Boolean operators, checked rejection of
  incompatible operand types and propagation of a failing operand.
- Verification exercises parser precedence and delimiters, contextual names,
  parameter order, null truth tables, inclusive and reversed endpoints,
  exact mixed numeric comparison, error order, no partial write, and both
  row and consolidated inputs. The pinned grammar analysis and native SQL
  and engine suites provide the local source and test links.
