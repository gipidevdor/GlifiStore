# SELECT HAVING model

- Requirements: GFS-SQL-001 and GFS-MODEL-001 under [ADR 0004](../../adr/0004-operational-models.md).
- Composition: [borrowed SELECT input](borrowed-select-input.md), [SELECT ordering](select-ordering.md) and [frontend evaluation](frontend-tooling.md).
- Syntax authority: the pinned SQL/Foundation BNF defines `table expression` and `having clause`. This model covers the admitted single-table SELECT and its expression and aggregate subset.

## States and modes

`M = (Q, D, Σ, →, Q0, Inv, Out)` has states parse, bind, form groups,
test group, emit, complete and reject. Parsing sets the optional owning
HAVING expression. Binding and execution borrow the parsed statement, the
call's parameters and the transaction's immutable catalog. The caller owns
the grouping indices, logical work counter and any result rows.

An explicit GROUP BY forms one group per distinct key among rows satisfying
WHERE. HAVING without GROUP BY uses one group over all qualifying rows,
including an empty group when none qualify. Existing queries without HAVING
retain their original binding and selection paths. The selected grouping mode
does not authorize new aggregate types, and physical input and scan modes
retain their existing guards.

## Guarded transitions and outcomes

| From | Guard | Action and outcome |
| --- | --- | --- |
| Parse | HAVING occurs after the table, optional WHERE and optional GROUP BY, and before ORDER BY and pagination | Parse one expression with the existing node, depth and parameter bounds. HAVING is contextual, preserving existing unquoted and quoted identifiers. A missing expression, repeated clause or invalid clause order is a syntax error. |
| Bind | Projections, WHERE and grouping keys bind | Bind HAVING as a nullable BOOLEAN expression with permission for currently implemented aggregates. Outside aggregate operands, its column references must name grouping columns in the input schema. Projection aliases do not enter that schema. Grouped projection validation applies when HAVING alone implies grouping. |
| Bind | HAVING and grouping bind | Resolve ordering and pagination under their existing rules. A zero FETCH returns empty rows with metadata after ordinary binding, without evaluating HAVING or projecting rows. |
| Form groups | Execution reaches a nonempty or empty aggregate bucket | Establish the same group members and existing deterministic aggregate order as SELECT without HAVING. A non-grouped row never supplies an operand for an empty bucket. |
| Test group | HAVING evaluates to TRUE | Send the group to the usual projection and result window. For an unordered window the tested group can count toward OFFSET or FETCH. |
| Test group | HAVING evaluates to FALSE or NULL | Skip the group without evaluating its projection or advancing the output window. Ordered windows sort and slice only surviving groups. An exhausted unordered FETCH can finish without testing later groups. |
| Any active state | Syntax, binding, arithmetic, work, or result admission fails | Return the ordinary checked diagnostic for the first reached failure. Discard local execution state and preserve the catalog and transaction. |

## Invariants and refinement

- Grouping validates each qualifier and resolves each column in written order
  before checking for duplicate membership. The membership set borrows the
  names from the immutable SELECT being prepared. Grouped projections and
  HAVING check this same set. The set retires when binding finishes, and the
  execution plan retains only the checked ordinals in written key order.
  Each insertion or lookup takes logarithmic name comparisons, with byte
  cost determined by the names compared. The set owns one fixed-size view
  per distinct grouping column and makes no second copy of its text.
- WHERE evaluates in row context. HAVING evaluates in group context before
  examining that group's output window or projecting its expressions.
- Positional bindings belong to this call. HAVING cannot read a non-grouped
  input value outside an aggregate, including when input is empty. SUM and
  COUNT retain their numeric, NULL, overflow and ordered-prefix contracts.
- A group filter draws from the same statement work counter as grouping,
  projection and sorting. Every reached aggregate occurrence retains its
  own checked evaluation and work charge. Existing shortcuts that only
  establish cardinality cannot supply arbitrary HAVING operands.
- The refinement associates the accepted typed expression with each admitted
  group and then feeds precisely the groups for which that expression is TRUE
  into the existing output path. Input and member indices remain valid through
  synchronous completion or worker acknowledgement. No persistence or
  publication transition is introduced.

For `n` input rows, `g` groups and `m` qualifying members, existing keyed
group formation uses O(n log(g + 1)) comparisons in the worst case, with
independently bounded key width and charged potential text-prefix bytes.
An unfiltered global group uses constant extra grouping storage. Filtered
and keyed groups retain O(m + g) member and representative storage.
Each aggregate occurrence in HAVING visits at most its group's members,
so member evaluations total O(a*m) for `a` admitted occurrences, plus
the checked scalar work for each visited group. Reusing the existing
expression limits bounds `a`, scalar depth, and the total statement work.
HAVING retains no per-group state beyond existing traversal, expression
scratch and projection results. The existing candidate and result limits
bound materialization and final sorting. The refinement requires no new
I/O and reads from the already pinned table owner.

Native checks exercise TRUE, FALSE and NULL, non-grouped references,
malformed syntax, parameter positions and arity, zero FETCH, ordered and
streaming pagination, empty input, discarded projections, and the same
query against delta, consolidated, mixed and pinned snapshots.
