# Immutable BIGINT column bounds and base pruning

- Requirements: GFS-COLUMN-STATS-001, GFS-HTAP-001, GFS-PERF-RSS-001, GFS-MODEL-001
- Status: implemented following prior review
- Composition: [consolidation](catalog-wide-consolidation.md), [borrowed SELECT](borrowed-select-input.md), [client semantics](../client-semantics-v1.md), [catalog bounds](catalog-codec-bounds.md)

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
the in-memory segment. The v2 catalog encoder writes its original typed cells.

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
  Reopen rebuilds bounds during normal cell decode. The base follows the v2
  catalog representation and the existing commit authority and recovery sequence.

Pruning records at most one summary per admitted base column. With at least
256 rows per such segment and one million total catalog cells, each catalog
retains at most 3,906 summary slots, excluding simultaneously pinned catalogs.
Construction folds during the corresponding column's existing traversal.
Predicate eligibility and range rejection take constant additional work once
the column has been resolved. A surviving base segment still needs the normal
row scan. Exclusion uses a constant amount of query state and delegates the
remaining rows to the existing execution schedule.

## Verification and remaining obligations

Compare borrowed queries with the ordinary evaluator on the same consolidated
values. Exercise inclusive boundaries, operand reversal, the supported
comparisons and NULL checks, all-NULL columns, mixed inputs, empty grouping,
offset/fetch, and complex predicates that must still raise execution errors.
Check pinned snapshots, parallel consolidation and close/reopen with v2 bytes
and ordinary SQL. Verify logical work accounting and run native sanitizers.
Retain native, bounded measurements of excluded and surviving comparisons
before claiming an optimization benefit. Multi-segment pruning, persistent
indexes, approximate values and formal proofs remain separate obligations.
