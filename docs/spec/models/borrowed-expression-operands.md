# Borrowed SQL expression operands

Prior model for GFS-SQL-001 and GFS-PERF-RSS-001. This refines scalar
[execution](frontend-tooling.md) and [borrowed SELECT input](borrowed-select-input.md).
[ADR 0007](../../adr/0007-macos-first-platform-boundary.md) requires native
equivalence and measurements before an accelerated path becomes the default.

## States and ownership

`M = (Q, D, Σ, →, Q0, Inv, Out)` has
`Q = {Admitted, Charged, Borrowed, Computed, Consumed, Rejected}` and
`Q0 = {Admitted}` for each expression visit. Data includes the bound expression,
depth, statement work budget, retained catalog or private rows, parameter span,
current logical row and optional group. The caller retains inputs through the
synchronous evaluation. A recursive consumer may use a borrowed leaf or an
owned computed temporary. The top-level evaluator continues returning owning
`Value` objects for projections, predicates, bounds and mutation expressions.

| From / guard | Transition and outcome |
| --- | --- |
| `Admitted` for any visit | Charge the existing expression work unit, then check depth, in that order. Fail with the existing `limit` outcome before resolving data if either guard fails. Otherwise enter `Charged`. |
| `Charged` for literal, parameter or column | Resolve the same stable `Value` in the AST, parameter span or input row. Retain the column-context guard and use the same schema lookup. Supply a read-only borrow for recursive use, or copy the value at an owning boundary. |
| `Charged` for a computed expression | Evaluate the same children and return an owned computed value. When used as an operand, the immediate caller retains that temporary until the consumer finishes. |
| `Borrowed` or `Computed` for unary, comparison, arithmetic or Boolean consumption | Apply the existing type, NULL, conversion and operation rules. Resolve the left operand first. `IS` uses only its left operand. `AND` and `OR` still evaluate both operands in order. |
| `Borrowed` or `Computed` in `COUNT` or `SUM` | Charge the existing group-member step before resolving the member expression. Observe its value within that iteration. Retain NULL behavior and the order of numeric accumulation. |
| Any checked error | Retain the error code and diagnostic from the existing evaluation point. Release private temporaries and borrows. |

## Invariants and refinement

- A borrowed operand represents exactly the value copied by the reference
  evaluator. Separate local destinations keep computed left and right operands
  alive through their consumer. A result, a prepared assignment or a candidate
  row receives an owning value before its input can be released or mutated.
- Each visit has the same work charge and depth check. Aggregate member charging
  stays in addition to its expression's charge. `COUNT(*)` keeps its existing
  bulk charge. Expression visitation, error precedence, numeric operations and
  SQL three-valued logic follow the reference evaluator.
- Only evaluated literal, parameter and column leaves qualify for a borrow.
  Each such borrow allocates no separate TEXT payload. Computed values and
  output values retain their ordinary allocation and result bounds. Allocation
  failures from the eliminated leaf copies can disappear. Other allocation failure
  cases retain the existing exceptional-resource contract.
- The bound depth limits simultaneous recursive operand temporaries. They do not
  survive a row visit, mutation staging, result construction, or snapshot release.
  Workers and persistent layout are outside this synchronous operand refinement.

Witnesses should compare nullable TEXT filtering, `COUNT` over TEXT columns,
parameters and literals, mixed base and delta, and owning result lifetime. Exercise
error order on eager Boolean operands and the left-only `IS NULL` path.
Measure text predicates and counts against the same native reference inputs and
retain step and result bounds. Confirm existing numeric, projection and mutation
workloads still return the same answers and report any measured regression.

`checked_expression` performs the common work and depth guards. `borrow_leaf`
supplies the stable reference. `evaluate_operand` lends the borrowed value or
stores a computed result in local scratch, and `evaluate` returns an owning
result to its callers. The general aggregate evaluator consumes a member step
before the operand prologue. The [contiguous column count](contiguous-column-count.md)
refinement charges both steps together for every row of its admitted group.

## TEXT comparison work [I]

With both comparison operands resolved to non-NULL TEXT, charge one additional
unit for each complete 64 bytes in the shorter operand before examining its byte
contents. This is the same conservative shared-prefix allowance as grouping and
ordering. The expression node and operands keep their existing charges. NULL,
numeric, and BOOLEAN comparisons have no TEXT surcharge. Both operands are
still evaluated in their existing order, and the TEXT charge is drawn from the
same statement budget as the other visited expressions and aggregate members.

If the budget cannot cover the allowance, the comparison returns the existing
`limit` outcome and the statement discards any private output or candidate
changes. Otherwise the two borrowed strings are compared once by their bytes,
and each relational operator applies the same ordering sign as scalar
comparison. Verify equal and unequal long operands, NULL, operand error
precedence, the aggregate work limit, and late failure before mutation
publication.
