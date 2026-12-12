# Immutable BIGINT column bounds and base pruning

- Requirements: GFS-COLUMN-STATS-001, GFS-HTAP-001, GFS-PERF-RSS-001, GFS-PERF-BIGINT-SELECT-001, GFS-MODEL-001
- Status: implemented following prior review
- Composition: [consolidation](catalog-wide-consolidation.md), [borrowed SELECT](borrowed-select-input.md), [client semantics](../client-semantics-v1.md), [catalog bounds](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/catalog-codec-bounds.md)

## States and modes

A segment starts `Building` under one private catalog or consolidation plan.
It becomes `Ready` once its columns are complete and any admitted bounds have
been derived. It becomes `Retained` through the existing immutable table base
owner. Destruction follows that owner's lifetime. A discarded private segment
never becomes visible. A retained segment may omit bounds; this is the initial
state of manually constructed internal fixtures and is also valid for smaller
segments or segments with no BIGINT columns.

Each BIGINT column summary records whether NULL or a non-NULL value occurs, plus
the exact inclusive minimum and maximum of non-NULL values when present. A
segment of at least 256 rows with at least one BIGINT column may allocate one
column-indexed array of summaries while private. Non-BIGINT slots carry no
usable information. Summary fields come from validated cells and remain with
the in-memory segment. V3 stores typed rows and records the consolidated prefix.

A SELECT begins in `Bind`, then uses either `Scan` or `Skip Base` before the
existing result, grouping and ordering phases. The borrowed SELECT path can
skip a whole base segment. Explicit parallel SELECT materialization retains
its existing scan admission and ordering of outcomes. Rows in the delta use
the existing evaluation, independently of summary availability or base mode.

## Guarded transitions

| From | Guard and action | Outcome and successor |
| --- | --- | --- |
| `Building` | Decode validates each typed value; consolidation copies from admitted immutable rows. Each column job folds BIGINT values and NULL while producing its own column. | `Ready` after all columns complete. Decode failures or quiescent callback failures discard the private segment. Existing allocation and I/O outcomes govern rejected work. |
| `Ready` | Attach the segment to its private table; publish via the existing commit or open sequence. | `Retained` on success. Failed installation or publication follows the existing catalog contract. |
| `Bind` | Validate all projections, predicate operands, group keys, sort keys and row windows normally. A zero fetch retains its existing early return. | `Scan`, `Skip Base` or existing bound error. |
| `Bind` | In borrowed mode, the complete predicate is BIGINT column against BIGINT or NULL literal or parameter, with either operand order and one of `=`, `<>`, `!=`, `<`, `<=`, `>` or `>=`; or BIGINT column `IS [NOT] NULL`. Bounds certify no base row can evaluate TRUE. | `Skip Base`. Charge the existing per-row logical evaluation work for every omitted base row. The constant charge is three for comparisons and two for `IS [NOT] NULL`. |
| `Bind` | Any unsupported, uncertain or missing witness. | `Scan` with the original evaluator and work budget. |
| `Skip Base` | Start at the first delta ordinal. Keep original full-row numbering for column access, grouping and projections. | Evaluate every required delta row with the original evaluator. Empty grouped and ungrouped aggregate results use the existing rules. |

## Invariants and refinement

- **COLSTAT-1:** The in-memory witness belongs to exactly the immutable
  columns checked on construction. Parallel tasks own distinct columns
  and distinct summary elements. The owner outlives every reader, and job
  outputs are joined before installation. A write that materializes or
  replaces a base drops its previous summary with that owner. Pinned old
  snapshots retain their own columns and summaries.
- **COLSTAT-2:** For a standalone typed comparison the supported leaves
  cannot produce value errors after binding and parameter validation. A row
  with a NULL operand cannot satisfy ordinary comparison. For a non-NULL
  BIGINT `v`, a column's closed interval conservatively admits every possible
  qualifying value, including its endpoints. An empty non-NULL range excludes
  all comparisons. `IS NULL` uses the NULL-presence bit. `IS NOT NULL` uses the
  non-NULL-presence bit. Compound expressions, arithmetic, REAL coercion,
  text/collation and nonmatching syntax use the scalar evaluator.
- **COLSTAT-3:** Base rows precede delta rows. A fully excluded base emits no
  result and causes no projection evaluation in either mode. The work meter
  accounts for the same logical predicate evaluations before the first delta
  row, so subsequent limits, result windows, ordering and errors remain in
  the same order. Binding and typing happen before the pruning mode is chosen.
- **COLSTAT-4:** Codec validation and key checks remain authoritative.
  V3 recovery reconstructs the base prefix and folds bounds from checked typed cells.

Pruning records at most one summary per admitted base column. With at least
256 rows per such segment and one million total catalog cells, each catalog
retains at most 3,906 summary slots, excluding simultaneously pinned catalogs.
Construction folds during the corresponding column's existing traversal.
Predicate eligibility and range rejection take constant additional work once
the column has been resolved. A surviving base segment still needs the normal
row scan. Exclusion uses a constant amount of query state and delegates the
remaining rows to the existing execution schedule.

## Direct BIGINT predicate for ordinary SELECT [I]

Implemented after review, this refinement composes with the [borrowed and materialized SELECT
input](borrowed-select-input.md) and the [filtered count](filtered-bigint-count.md)
leaf binder. Its scope is SELECT without GROUP BY or aggregate projections.
The states are `Bound`, `InputReady`, `Visit`, `Emit`, `Done` and `Rejected`,
with `Q0={Bound}`. Data includes the chosen row view, its checked logical
extent, the next row ordinal, remaining work, a candidate BIGINT leaf predicate,
and the existing owning result and window. The modes are the ordinary
evaluator and the bound BIGINT predicate. Both borrow their inputs only for the
duration of the synchronous call.

| Transition | Guard, action and outcome |
| --- | --- |
| `Bound → Done` | Complete the existing binding and validation. A zero fetch returns before choosing input or reading cells. |
| `Bound → InputReady` | Choose borrowed or optional private materialized input as before. Resolve the ordinary predicate after its full type and parameter binding. The direct mode requires an eligible complete leaf under the existing binder. Other shapes use the ordinary evaluator. |
| `InputReady → Visit` | Start with the existing whole-base exclusion rules and logical charge. A borrowed eligible base may be skipped only when its bounds prove rejection for all its rows. Retain original ordinals. |
| `Visit → Visit/Emit` | In direct mode, charge the predicate's full two or three logical steps for the current ordinal before reading its value. Resolve the bound column in base, delta or materialized input. A signed comparison accepts only matching non-NULL BIGINTs. A NULL test accepts by tag. A comparison with a NULL constant yields no match. Only TRUE proceeds to `Emit`. |
| `Emit → Visit/Done` | Run the existing offset, projection, result-limit and result-ownership behavior. Streaming fetch can stop traversal after the last requested emission. Ordered results traverse all eligible rows before the existing sort and slice. |
| Active state → `Rejected` | Preserve binding, input, statement-work and projection failure order. No later row is charged before the current row's potential projection error or streaming termination. Release all private output. |

The current row ordinal and charged work map to the corresponding state of the
ordinary evaluator. Whole-base exclusion keeps its existing reference proof.
For each visited row the admitted predicate has no fallible expression work
after binding apart from budget consumption. If there is insufficient work
for all leaf steps, both modes reject before a projection or another row can
be visited. The difference in the private discarded counter is unobservable.
Signed comparisons check the variant alternative before accessing the payload
and use no subtraction or floating representation. Comparison ordering,
reversed operands and NULL behavior are identical to the evaluator.

The bound mode adds constant temporary state and no allocation or concurrent
work. Query projections, delta order, allocation and sorting stay in their
existing phases. Compound, arithmetic and type-incompatible predicates retain
the ordinary evaluator. SELECT result limits and visibility remain authoritative.
Witnesses compare equivalent ordinary queries for direct and reversed operators,
NULL tests and constants, signed extremes, mixed and excluded base rows, ordered
and early fetch windows, limit outcomes, and projection failures. A matched
native campaign compared the same parsed SELECT queries and fixtures through
both executors before accepting direct evaluation as the default.
[Native results](../../../engineering/evidence/bigint-select-packed-metal-local-2026-11-30/README.md)

## Verification and remaining obligations

Compare borrowed queries with the ordinary evaluator on the same consolidated
values. Exercise inclusive boundaries, operand reversal, the supported
comparisons and NULL checks, all-NULL columns, mixed inputs, empty grouping,
offset/fetch, and complex predicates that must still raise execution errors.
Check pinned snapshots, parallel consolidation and V3 close and reopen
and ordinary SQL. Verify logical work accounting and run native sanitizers.
Retain native, bounded measurements of excluded and surviving comparisons
before claiming an optimization benefit. Multi-segment pruning, persistent
indexes, approximate values and formal proofs remain separate obligations.

### Empty match traversal

An ordinary SELECT with an admitted BIGINT comparison and NULL constant has
no matching input ordinal. After input admission and any whole-base exclusion,
the caller can charge the remaining fixed predicate work with a checked
product and bypass cell reads and row visits. No projection, offset decrement,
fetch termination or result allocation can occur in that remaining range.
If the charge exhausts the budget, both traversal modes return the same
checked limit without exposing a partial result. The ordered empty result
continues through its existing slice phase. Binding errors, materialization
outcomes and an already charged base remain earlier in the schedule.

## Summary of an admitted range

For an admitted nullable BIGINT sequence, keep NULL presence, and, for the
present cells, minimum, maximum and the sum modulo `2^64`. The empty
sequence is the identity with both presence flags false and zero sum.
If one operand has no present cell, its extrema are ignored. Combining two
summaries takes the OR of the presence flags, the extrema over present
operands, and unsigned addition of their modular sums. This operation is
associative and commutative. Thus the summary of a concatenation equals the
merge of its summaries, even across a tile or worker boundary. Each input
must be included exactly once. Summary metadata still belongs to the exact
immutable segment and column that produced it.

A dense tile contains only present cells. Its reducer can initialize both
extrema from the first value and update them without checking presence. The
ordinary nullable reducer includes cells individually. Both representations
produce the same summary on their common domain, including the empty tile
and signed extremes. Each construction takes time proportional to the cells
it visits, constant temporary state and no I/O. Merging uses constant time
and space. These laws describe metadata. SQL SUM must separately discharge
the ordered overflow and failure obligations of its evaluation mode.
