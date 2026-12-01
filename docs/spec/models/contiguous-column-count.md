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
member. This contiguous refinement applies to that representation. The
filtered cardinality refinement below defines its additional admitted shape.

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

## Filtered cardinality for a non-nullable column

The existing filtered count route can represent a group by cardinality
alone when the whole projection is one `COUNT` of a direct column with
checked non-nullability. Its WHERE must have the existing total BIGINT
matcher or the admitted [memory point witness](memory-point-select.md).
The table, ordinal bindings, predicate parameters and retained input
owners stay live until the synchronous result is complete.

| State and guard | Transition and outcome |
| --- | --- |
| Bound after predicate, aggregate, order and window validation | Resolve the direct operand's ordinal. Admit a cardinality-only group for a non-nullable column and an available matcher or key witness. A nullable column or an arbitrary expression or predicate retains its ordinary evaluator. |
| Admitted | Count the matching rows through the existing predicate branch, with the original logical WHERE charge before the aggregate. Base pruning and materialization follow the existing input guards. An available key witness represents zero or one matching rows. |
| Counted | Use the ordinary aggregate evaluator on that cardinality. A positive cardinality charges two units per matching row and yields its exact BIGINT count. An empty group yields zero with no member charge. No member ordinal or operand cell is read. |
| Counted or rejected | Apply the existing owning projection, ORDER BY and OFFSET/FETCH rules. Binding and work failures preserve their precedence. |

The non-nullable constraint and bound column depth prove that no successful
member leaf can contribute NULL or fail after binding other than by exceeding
the work budget. Replacing member ordinals by the cardinality retains the
same aggregate charge. The existing COUNT(*) work, input selection and
validation paths keep their guards. Reuse the exact matcher and witness
instead of introducing another predicate implementation. Confirm nullable
fallback, typed point and population range probes, empty results and window
rules with the native candidate and the previous implementation.

## Native BIGINT filtered cardinality

This refinement starts after the filtered-cardinality caller charges the
entire admitted BIGINT predicate. Its data includes the bound comparison,
logical interval, immutable input owner and optional scan workers. The
native mode applies to a delta-only integer input with one or two columns
and at least one nominal block of rows in the interval.

| State and guard | Transition and outcome |
| --- | --- |
| `Charged` and native mode is ineligible | Keep the existing `Value` scan and its ordinary scheduling and comparison rules. |
| `Charged` with a native input | Return the interval length for `IS NOT NULL` and zero for `IS NULL` or a comparison to NULL. Every checked cell in the native format is a present BIGINT. |
| `Charged` with a native signed comparison | Dispatch the comparison once. Execute the existing bounded count reduction, borrowing the integer cells of each covered block after clipping to the logical interval. |
| `Scanning` | For each logical row in the interval, start at its admitted column offset and step by the schema width. Add one exactly when the bound signed comparison is true. |
| `Scanning` with an incomplete batch | Retire the existing batch before retrying the complete interval synchronously. Discard its incomplete partial counts. |
| `Scanning` with a completed interval | Return the sum of the disjoint counts to the ordinary aggregate evaluator. |

Every block borrow starts at an admitted row and exposes only its occupied
logical suffix. Each clipped stripe has exactly one selected column cell per
row, including partial first and last blocks. The catalog retains every
block through worker acknowledgement. No scan writes shared cells or
changes work counters. The reference comparator's NULL rejection is
vacuous in this mode. Its six signed order tests are equal to the selected
integer operation without subtraction, including minimum and maximum
BIGINT. Every partial and the combined count are bounded by the admitted
interval length. Predicate work rejection retains its position before
the physical scan, and aggregate work, projection and window outcomes
retain their original order.

Compare the two strides against direct cardinality oracles across block
boundaries, negative and extreme values, nullable parameters, workers and
small or unsupported controls. Compare the native Release path against
the preceding source with equal fixtures, owner layout and participant
configuration.
