# Contiguous COUNT over a bound column

- Status: [I] implemented refinement, reviewed before source changes
- Requirements: GFS-MACOS-KERNELS-001, GFS-SQL-001, GFS-PERF-RSS-001, GFS-OPT-001
- Authorities: [executor model](frontend-tooling.md), [borrowed SELECT input](borrowed-select-input.md), [borrowed operands](borrowed-expression-operands.md), [ADR 0007](../../adr/0007-macos-first-platform-boundary.md)
- Source and native tests: `src/execution/executor.cpp`, `tests/engine_tests.cpp`

The existing binder checks a `COUNT` argument and projection expression depth
before evaluation. The existing invocation checks aggregate context after its
one-unit expression charge. A nonempty group with an empty membership span
represents the entire contiguous input. A bound column in such a group can
count SQL NULL tags without invoking the general expression evaluator for every
member. Filtered groups, grouped queries, stars and computed operands retain
their existing modes.

## State and modes

`M = (Q, D, Σ, →, Q0, Inv, Out)` has
`Q = {Bound, Admitted, Charged, Scanning, Returned, Rejected}` and `Q0 = {Bound}`.
Data includes the admitted expression and operand depth, the group, the
remaining work counter, the bound column ordinal, and the select input. The
catalog or SELECT owns all rows throughout this synchronous invocation. The
scan borrows immutable shared base columns and delta blocks, or private
materialized rows. The base span borrows cells, and `DeltaRows::view()` yields
`const Row&` through the retained directory. The iteration copies no block
owner, makes no allocation and writes no row.

## Guarded transitions

| From | Guard and effect | Outcome and successor |
| --- | --- | --- |
| `Bound` | Enter an aggregate expression after ordinary evaluation prologue and the aggregate context check. | Use `Admitted` for `COUNT` with one column operand, a nonempty contiguous group within the admitted row bound and valid member depth. Otherwise continue the existing evaluator. |
| `Admitted` | Charge two units per row, one for the group member and one for the column leaf. The admitted row bound fits the doubled count. | On insufficient budget, return the ordinary step-limit failure and enter `Rejected`. Otherwise enter `Charged`. |
| `Charged` | Resolve the existing bound column. If its schema is non-nullable, every row in the admitted group has a present cell. | Return the group's exact BIGINT cardinality directly. This applies to every group already admitted to the direct-column path, including an indexed group under its existing admission guard. |
| `Charged` | Resolve the column ordinal once with the existing schema binding. Select the base-column range, if present, and either the delta blocks or private materialized rows. | Enter `Scanning` with an accumulator of zero. |
| `Scanning` | Observe the same `Value` as the ordinary row resolver for each logical ordinal, in order. Add zero for SQL NULL and one otherwise. | Enter `Returned` with the non-NULL cardinality as BIGINT. |

## Invariants and refinement

- The base prefix, then the delta or materialized suffix, cover the exact
  contiguous group. The bound ordinal applies to all represented rows. Bounds,
  ownership and publication remain those of the existing input resolver.
- The accumulator is the non-NULL count of the prefix visited so far. It fits
  BIGINT under the admitted row limit. The scan never copies text or computes
  a projected value per member.
- The non-nullable mode relies on the checked column constraint at catalog
  and mutation admission. Each represented row therefore contributes one.
  The caller settles the same charge before deciding whether a scan is needed.
  The ordinary lookup and nullable paths retain their existing outcomes.
- A successful aggregate leaves the same work counter and result at the
  synchronous expression boundary. Individual member visits have no other
  checked effects after binding and depth admission. An insufficient budget
  discards the query result under the same error code and message before any
  later expression can run. Binding failures and earlier expressions retain
  their precedence. For groups with zero members the general aggregate path
  still performs no member resolution or charge.

## Progress and verification

The native work is bounded by the represented rows and a single schema lookup.
No operation introduces a lock, system call, cancellation point or retry.
The engine suite exercises the empty, delta-only, consolidated and mixed modes,
plus the exact step limit and a budget one unit short. Existing engine cases
exercise parallel materialization, and computed, filtered and grouped fallbacks.
Check the nullable and non-nullable columns against the same group, including
the exact work bound. Measure direct non-nullable COUNT with a fixed admitted
geometry and the exact row-count oracle.
The matching `count_text` benchmark measures query latency on a native build.
Separate Instruments observations measure branch mispredictions at process
scope.
