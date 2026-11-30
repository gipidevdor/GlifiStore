# Default admission for bounded parallel engine work

- Requirements GFS-PARALLEL-001, GFS-SQL-001, GFS-HTAP-001 and GFS-STORAGE-001
- Authorities [engine worker admission](parallel-engine-admission.md), [client options](../client-semantics-v1.md) and [ADR 0029](../../adr/0029-apple-only-product.md)

## State and modes

`Q = {Opening, Configured, Checking, Running, Joining, Returned, Rejected}`
and `Q0 = {Opening}` describe selection of a batch schedule. One database
owner retains fixed flags, thresholds, the resolved participant count and one
lazily owned executor. A transaction or committing caller retains that owner
and the operator's immutable inputs through synchronous completion.

The options for eligible SELECT projection, filters and exact counts,
consolidation by row ranges, snapshot page discovery, CRC32C and WAL frame
preparation default to enabled for
both `Database::open(path)` and value-initialized options. Explicit options
can select the serial implementation of each operator for equivalent execution
and comparison. `max_workers = 1` is available as a serial engine control.
Full SELECT input materialization and catalog-wide scheduling have independent
options and admission models.

Default eligibility for a count or predicate scan begins at 32,768 inspected
rows. A direct projection requires at least 65,536 output cells. A
consolidation range split requires at least 32,768 total rows in its table,
in addition to the pre-existing per-range grain and spare-participant guards.
The total-row threshold for splitting is separate from the whole-column
admission threshold. Snapshot preparation retains its existing shared-page
and logical-byte thresholds. WAL frame preparation requires at least 256
changed pages before acquiring its optional batch.

| State and guard | Transition and outcome |
| --- | --- |
| `Opening`, options pass the existing validation | Retain flags and thresholds and resolve `max_workers` using the existing policy. Enter `Configured` without creating a pool. |
| `Opening`, invalid options | Reject with the existing validation result. |
| `Checking`, an operation is disabled, below its workload threshold, or has one participant | Run the existing serial implementation or the existing whole-column consolidation schedule. |
| `Checking`, the operator meets its guarded shape, size and worker conditions | Acquire the existing per-database executor as specified in the operator model. Attempt one bounded synchronous batch with its established ownership and error rules. |
| `Running` or `Joining`, the batch or acquisition fails | Apply the operator model's checked error or serial fallback. Exact counts and snapshot preparation can recompute their read-only work in full after quiescence. Any busy admission precedes callbacks. All started callbacks join before reading outputs, discarding them, or reclaiming an input. |
| `Joining`, all tasks succeed | Consume disjoint outputs in canonical order, exact counts or the exact CRC32C as applicable. Commit or return through the existing caller-owned sequence. |

## Invariants and refinement

- The [SELECT scan](parallel-select-scans.md), [SELECT output](parallel-select-output.md),
  [consolidation range](parallel-consolidation-ranges.md),
  [page discovery](parallel-snapshot-page-discovery.md) and
  [snapshot checksum](parallel-snapshot-checksum.md), and
  [WAL frame preparation](parallel-wal-frame-preparation.md) models govern callback
  lifetimes, memory, completion and ordered results. Their workload guards
  still determine which schedules can run.
- SELECT work charging, checked errors, NULL semantics and exact integer
  results refine the serial operator. Consolidation preserves snapshots and
  installed row order. Snapshot preparation retains the frame ordinals, exact
  CRC32C, little-endian bytes and native write and sync order. These operations
  keep one persistence format and the original transaction authority.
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
fault cuts, exact CRC32C and reopening. Include threshold and native timing
observations without weakening a SQL or durability guard.

The [native default-admission evidence](../../../engineering/evidence/native-default-parallel-local-2026-11-30/README.md)
records the tested controls, paired timing and first-use observations.
