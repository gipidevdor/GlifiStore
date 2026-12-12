# Default admission for bounded parallel engine work

- Requirements GFS-PARALLEL-001, GFS-SQL-001, GFS-HTAP-001 and GFS-STORAGE-001
- Authorities [engine worker admission](parallel-engine-admission.md), [client options](../client-semantics-v1.md) and [ADR 0029](../../adr/0029-apple-only-product.md)

## State and modes

`Q = {Opening, Configured, Checking, Running, Joining, Returned, Rejected}`
and `Q0 = {Opening}` describe selection of a batch schedule. One database
owner retains fixed flags, thresholds, the resolved participant count and one
lazily owned executor. A transaction or committing caller retains that owner
and the operator's immutable inputs through synchronous completion.

The options for eligible SELECT projection, filters and exact reductions,
consolidation by row ranges and bulk write preparation default to enabled for
both `Database::open(path)` and value-initialized options. Explicit options
can select the serial implementation of each operator for equivalent execution
and comparison. `max_workers = 1` is available as a serial engine control.
Full SELECT input materialization and catalog-wide scheduling have independent
options and admission models.

Default eligibility for an aggregate or predicate scan begins at 32,768 inspected
rows. A direct projection requires at least 65,536 output cells. A
consolidation range split requires at least 32,768 total rows in its table,
in addition to the pre-existing per-range grain and spare-participant guards.
The total-row threshold for splitting is separate from the whole-column
admission threshold.
Bulk predicates start at the configured inspected-row threshold.
Composite appends use the incoming key-cell threshold and a minimum
number of rows per range.

| State and guard | Transition and outcome |
| --- | --- |
| `Opening`, options pass the existing validation | Retain flags and thresholds and resolve `max_workers` using the existing policy. Enter `Configured` without creating a pool. |
| `Opening`, invalid options | Reject with the existing validation result. |
| `Checking`, an operation is disabled, below its workload threshold, or has one participant | Run the existing serial implementation or the existing whole-column consolidation schedule. |
| `Checking`, the operator meets its guarded shape, size and worker conditions | Acquire the existing per-database executor as specified in the operator model. Attempt one bounded synchronous batch with its established ownership and error rules. |
| `Running` or `Joining`, the batch or acquisition fails | Apply the operator model's checked error or serial fallback. Exact counts can recompute their work after quiescence. Any busy admission precedes callbacks. All started callbacks join before reading outputs, discarding them, or reclaiming an input. |
| `Joining`, all tasks succeed | Consume disjoint outputs and exact counts in canonical order. Commit or return through the existing caller-owned sequence. |

## Invariants and refinement

- The [SELECT scan](parallel-select-scans.md), [SELECT output](parallel-select-output.md),
  [signed SUM](parallel-bigint-sum.md), [fixed-width extrema](sql-min-max.md),
  [packed keyed join counts](relational-joins.md#parallel-packed-key-cardinality),
  [consolidation range](parallel-consolidation-ranges.md),
  [bulk write preparation](parallel-write-preparation.md),
  and [composite append](parallel-composite-append.md) models govern callback
  lifetimes, memory, completion and ordered results. Their workload guards
  still determine which schedules can run.
- SELECT work charging, checked errors, NULL semantics and exact integer
  results refine the serial operator. Consolidation preserves snapshots and
  installed row order. The [V3 commit authority](v3-public-sql-publication.md)
  owns durable publication after successful private preparation.
- A configured participant bound applies to each admitted batch, including
  its caller. The schedule adds no executor to an idle database. Multiple
  database owners and simultaneous caller-side fallbacks still have separate
  resource bounds.
- The activating change requires exact differential witnesses and retained
  paired native measurements at workload sizes relevant to each selected
  default. Timing observations qualify the measured native hardware and
  workloads. They do not prove scheduler-independent improvement.

Compare default-open and explicit serial controls through public SELECT,
consolidation and file commit. Exercise eligibility, one worker, busy fallback,
first-error order and reopening. Include threshold and native timing
observations without weakening a SQL or durability guard.

The [native default-admission evidence](../../../engineering/evidence/native-default-parallel-local-2026-11-30/README.md)
records the tested controls, paired timing and first-use observations.
