# Parallel SELECT projections, filters and grouped counts

- Status [I] default-enabled for eligible SELECTs
- Requirements GFS-SQL-001, GFS-PARALLEL-001 and GFS-MODEL-001
- Authorities [borrowed SELECT input](borrowed-select-input.md), [parallel count scans](parallel-select-scans.md), [SQL ordering and slicing](select-ordering.md), and [executor completion](../concurrency-v1.md)

## State and modes

`Q = {Bound, Preparing, Batching, Joined, Returning, Rejected}` with
`Q0 = {Bound}` describes private work after ordinary SELECT binding. The
caller owns the result, offset, fetch, execution budget and database borrow.
It retains the immutable base and transaction-visible delta until all jobs
join. Each job borrows fixed input extents and exclusively owns its result
rows, predicate marks or one count subtotal. The caller collects completed
work through the existing per-database synchronous executor.

The modes are direct fixed-width result projection, ordinary bound BIGINT
predicate marking, and exact counts over already formed groups. The existing
scan option and participant limit govern all three modes. Predicate marks and
group counts use the configured minimum row threshold. Projection also
requires at least two selected rows and a configured minimum number of
result cells. An explicit request for the legacy materialization schedule
selects its existing input route before ordinary traversal.

| State and guard | Transition and outcome |
| --- | --- |
| `Bound`, no WHERE, GROUP BY or ORDER BY and every projection is a direct fixed-width scalar column or fixed-width star expansion | Borrow already resolved projection ordinals and clamp the requested window using checked row counts. Use the existing serial path if row, cell, byte or work budgets would fail, or the batch falls below its threshold. Bind aliases and pagination expressions before this step. |
| `Bound`, an ordinary SELECT has a bound total BIGINT comparison or NULL test | Preserve the paged point route and existing base pruning. Admit a bounded mask over remaining source rows when the minimum row count and pagination guard permit it. An always-false comparison charges the remaining predicate steps in one checked operation. Small FETCH windows with potentially matching rows use the scalar route. |
| `Bound`, evaluation reaches a depth-checked direct `COUNT(column)` over a sufficiently large, already formed group | Charge two logical steps per group member at the original aggregate expression, then partition its immutable member ordinals. Budget rejection remains at this expression. |
| `Preparing`, acquire or scheduling fails, or private scratch cannot be allocated | Join any started work and discard its output. Retry the original serial copy, reference predicate traversal or exact ordered count with the original logical data and applicable work charges. |
| `Batching`, direct projection | Each range fills indexed, independently owning result rows with the original fixed-width or NULL scalar cells. Workers copy cells directly. |
| `Batching`, predicate marks or grouped count | A mark byte records the same total comparison at its source ordinal. A group subtotal counts non-NULL cells at disjoint positions in the member-ordinal span. These worker operations perform no SQL work charging or externally visible state mutation. |
| `Joined`, direct projection or grouped count succeeded | Return the joined owning row vector with the existing column labels and fixed logical work, or reduce bounded subtotals to the exact BIGINT count and continue evaluating the expression on the caller. |
| `Joined`, predicate marking succeeded | Visit marks in original encounter order. Charge the predicates from the last charged ordinal through the next match before projecting it. Charge a trailing run of misses only if traversal reaches it. Stop at the existing FETCH boundary and preserve projection evaluation, byte/cell limits and sorting as in serial execution. |

## Invariants and refinement

- Every admitted partition covers its bounded input once. Jobs publish only
  to disjoint private locations and finish before the caller reads outputs
  or releases borrowed memory. The scheduler cannot expose a partial result.
- For a direct projection the serial executor visits exactly the selected
  window in base-then-delta order. Each copied fixed-width or NULL value
  incurs one logical step and at most ten result bytes. Bounds are proven before
  parallel work. Shapes that cannot be proven run through the serial path
  and preserve its checked diagnostic order. Text and arbitrary expressions
  use ordinary evaluation. DOUBLE values are copied unchanged.
- A mask does speculative work only on a bound, total, non-allocating test.
  The caller preserves the serial ordering of work charging, skipped rows,
  result-size limits, projection errors, sorting and pagination. Work after
  the last requested row cannot add an error or budget charge. A run of misses
  contains no independently observable action. Accumulating its fixed charges
  before the next projection preserves the same checked work-limit diagnostic.
- Group membership and its encounter order are determined by the ordinary
  grouping traversal. The bound leaf test needs exactly one additional step
  per member after the normal loop charge. With the existing depth guard it
  has no semantic failure after binding. Subtotals and their sum are bounded
  by the admitted table row limit and produce the same integer. `SUM` and
  other expression operands retain their original evaluation order.

Compare direct projection labels and cells, signed-zero DOUBLE, BOOLEAN and
NULL, duplicate source columns, and `OFFSET`/`FETCH` across base and delta.
Compare bound BIGINT comparisons, NULL tests, paged point lookup, base pruning,
early FETCH and projected errors. Compare grouped results for skewed group
sizes, NULL/TEXT values, ordinary depth and work diagnostics, and unchanged
floating reductions. Exercise a one-worker reference and concurrent queries
with the shared executor. These witnesses support local equivalence and do
not establish whole-operation liveness or performance on every workload.
