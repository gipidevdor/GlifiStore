# Catalog-wide explicit consolidation

- Requirements: GFS-PARALLEL-001, GFS-HTAP-001 and GFS-MODEL-001
- Authority: [concurrency contract](../concurrency-v1.md) and [concurrency models](engine-concurrency.md)
- Status: prior contract reviewed before implementation

## States and modes

`Q = {Capture, Plan, Transform, Join, Install, Publish, Complete, Rejected}` and
`Q0 = {Capture}` for `Database::consolidate()`. The call acquires one transaction
and retains its catalog snapshot through completion. The transaction's private
candidate owns copies of delta rows and shares existing immutable bases. Each plan
borrows its candidate table and owns one new segment. Each job stores the index
of one plan and one column. The transaction and plans outlive all jobs.

The default per-table schedule keeps its existing admission guard and processing
order. Catalog-wide scheduling is explicit opt-in, and a worker setting of one
uses the existing serial schedule. The opt-in mode builds one batch from all
eligible tables, including one-column tables. A table is eligible when it has a
nonempty delta and uses `COLUMN` or `HYBRID`. Background work occurs only within
the synchronous API call. Worker count includes the caller and uses the existing
limits and one database-owned executor.

## Guarded transitions

| From | Guard and action | Outcome and successor |
| --- | --- | --- |
| `Capture` | Begin a transaction and copy its snapshot privately. | `Plan` or the existing begin/allocation failure. |
| `Plan` | For each eligible table, check combined base and delta row count, allocate a private segment and prepare one job per column. The per-table mode prepares one table at a time. | `Transform`. An empty plan finishes without a commit. Invalid bounds or allocation failures discard the private candidate. |
| `Transform` | In catalog-wide mode admit parallel work only with at least two jobs and at least 512 combined cells, equivalent to the smallest existing parallel per-table batch. Use checked arithmetic to sum work from known table dimensions. Smaller workloads run on the caller. | An acquired executor runs the batch or returns a startup error. Batch admission `busy` runs the same jobs on the caller because it precedes callbacks. |
| `Transform -> Join` | A job copies the existing base column and moves the corresponding private delta cells, in row order, into its own output column. Container shapes stay fixed except for the job's output vector. | A joined success allows installation. A callback error is quiescent before the private candidate is destroyed. Existing executor errors and serial allocation exception behavior apply. |
| `Join -> Install` | All required jobs succeeded. Move the produced segment owner to each table and clear its delta. The per-table mode repeats planning as needed. | `Publish` after all tables are ready. |
| `Publish` | Commit the candidate once using the same generation check, write order and error mapping as other writes. | `Complete` on acknowledged commit or `Rejected` with the original commit result. |

## Invariants and refinement

- **CATPAR-1:** Every job has a unique `(plan, column)` pair. It is the only job
  permitted to modify its output vector and the associated source delta cells.
  Jobs borrow the catalog's immutable base and never access the database file.
- **CATPAR-2:** Every new segment keeps the logical sequence of the existing base
  followed by the current delta. Serial and parallel jobs use the same column
  transformation. Each job's output remains private until its batch is joined.
- **CATPAR-3:** The caller installs catalog-wide outputs only after all work
  succeeds. A failed transformation or conflict discards the candidate. An
  indeterminate commit follows the existing database health and reopen contract.
  Readers keep their pinned generations throughout transformation and commit.
- **CATPAR-4:** Validated catalog limits bound plans to 128. With the
  [wide-column bound](sqlite-column-capacity.md), jobs are bounded by the smaller
  of `128 * 10000` and the existing one-million-cell catalog bound: every eligible
  table has at least one delta row, so each planned column accounts for at least
  one admitted input cell. Thus the joined batch has at most 1,000,000 jobs and
  remains within the parallel executor's item bound. Output cells follow that
  same one-million-cell catalog bound. Plans and
  staged outputs can retain every eligible table's copied delta until join.
  This describes admitted data sizes. Actual memory use depends on value sizes,
  allocation and the number of concurrently retained snapshots.

Correspondence requires matching catalog state, eligibility, work dimensions,
base/delta order and failure successors between both schedules. The executor
provides wake and completion ordering. The authorizing commit sequence acquires
no new authority and uses the same encoded catalog and persisted format.
The [consolidation entry point](../../../src/core/database.cpp) prepares each
segment, dispatches unique column jobs and installs joined results. The shared
[engine admission model](parallel-engine-admission.md) describes executor lifetime.

## Verification obligations

Compare the default, explicit serial and opt-in schedules on multiple eligible
one-column tables, a wider table, an ineligible row table, existing bases with
new deltas and an older pinned snapshot. A concurrent consolidation case may
produce a generation conflict, and must preserve complete rows and snapshot
ownership. Existing executor tests witness busy rejection and quiescent callback
failure. Observe results through ordinary SQL and preserve native sanitizer and
any performance evidence separately. Scheduler fairness, physical durability,
and whole-operation lock-free behavior remain outside this contract.
