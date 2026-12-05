# Parallel SELECT input materialization

This prior contract extends the [relational execution model](frontend-tooling.md)
and the [bounded executor contract](../concurrency-v1.md). It applies to a SELECT
that converts a consolidated column segment and its row delta into the existing
executor's row input. GFS-SQL-001 and GFS-PARALLEL-001 govern result equivalence
and bounded participation. [ADR 0007](../../adr/0007-macos-first-platform-boundary.md)
sets the evidence required for an accelerated default.

## State, modes and ownership

`M = (Q, D, Σ, →, Q0, Inv, Out)` uses
`Q = {Bound, Borrowing, Acquiring, Preparing, Filling, Joining,
Ready, Failed}` and `Q0 = {Bound}`. `D` holds the const table, optional database
state and worker pool, checked base and delta row extents, private row vector,
and the block assignment. Outcomes are directly borrowed input, an owning
materialized input, or an error. The direct path is specified in the
[borrowed SELECT model](borrowed-select-input.md).

The SELECT owns any materialized rows and retains the catalog borrow until all
workers finish. The transaction owns a committed snapshot or its own working
catalog. Its thread-confined handle keeps the selected catalog and database
state alive through the call. The table, segment geometry and source cells are
read-only during materialization. The output vector is sized before workers
start, and each block exclusively owns a disjoint range of row slots. Each row
owns its own values after copying. The caller is the only consumer of the fused
input and starts that work after synchronous completion.

Modes are borrowed base and delta input and an explicitly enabled worker path.
`DatabaseOptions::enable_parallel_queries` is
false by default. A worker path also requires `max_workers > 1`, at least two
input rows, and the configured base row and cell cutoffs, which default to 256
and 4,096. The optional copy uses the [query materialization bounds](default-v2-capacity.md).
Before acquiring workers, prove its payload bound with a fixed-width allowance
per cell and the schema's admitted TEXT byte limits. If the schema bound cannot
prove admission, borrow the relevant TEXT lengths without copying their
payload. This pass visits at most the checked row and cell counts, uses constant
scratch and has no SQL evaluation effects. An unproven copy selects the
ordinary borrowed path. The single per-database executor is shared under
its established pool-owner mutex and single-batch admission. The mutex protects
discovery and allocation of the pool, with no wait for a batch under that lock.

## Guarded transitions

| From | Event and guard | Action and outcome | Successor |
| --- | --- | --- | --- |
| `Bound` | SELECT binding succeeded and has no further row input obligation | An explicit zero FETCH returns its already bound result before materialization. | `Ready` |
| `Bound` | Table has no column base | Borrow the existing delta span for evaluation. | `Borrowing`, then `Ready` |
| `Bound` | Column base exists and parallel configuration or size checks fail | Borrow from the base and delta directly. | `Borrowing`, then `Ready` or `Failed` |
| `Bound` | Column base exists and all opt-in and size guards pass | Acquire the database's executor. | `Acquiring` |
| `Acquiring` | Executor startup reports a busy or memory limit admission error | Borrow from the base and delta directly. No callbacks were submitted. | `Borrowing` |
| `Acquiring` | Executor is available | Size the private output, preserving checked catalog bounds, and establish bounded contiguous blocks. | `Preparing` |
| `Preparing` | Executor accepts the batch | Each task fills its ordered rows from the read-only base or delta. The task may allocate its row values. | `Filling`, then `Joining` |
| `Preparing` | Existing batch already owns the executor | `busy` means no callback ran. Discard private row descriptors and borrow directly from the original input. | `Borrowing` |
| `Preparing` or `Joining` | Allocation failure during parallel preparation or executor reports a non-busy failure | Translate the preparation allocation failure to `limit`. Propagate the applicable executor error after all started tasks have finished. Release partial output. | `Failed` |
| `Joining` | Every range finished and was acknowledged | Hand the fully owned row vector to the caller's existing SELECT traversal. | `Ready` |

The documented checked resource failures and uncovered standard allocation
exceptions remain distinct. Preparing error text may allocate. Callback errors
are handled by the executor's existing quiescence and error conversion contract.

## Invariants, progress and refinement

- **PSM-01:** index `i` in `[0, base_rows)` reads the corresponding cell in every
  base column. Index `i` in `[base_rows, total_rows)` copies delta row
  `i - base_rows`. The immutable catalog guarantees consistent geometry.
  Copy admission checks a total of at most 100,000 rows, 1,000,000 cells and
  64 MiB of accounted payload. Each row index belongs to one block, and each
  task writes only the elements assigned to it.
- **PSM-02:** start and completion of the batch follow the executor's release and
  acquire protocol. All lifetime-sensitive worker accesses finish before the row
  span is consumed or reclaimed. A failed operation leaves the source, transaction
  and published generation intact.
- **PSM-03:** success provides the same `base, delta` row sequence and Value
  contents as the serial materializer. The caller evaluates all SQL predicates,
  aggregate expressions, sorting, and pagination exactly through the existing
  traversal. Work accounting and the encounter order of SQL errors remain those
  of that traversal. Workers copy REAL values and carry out no reductions.
- **PSM-04:** at most four tasks per configured worker and at most 64 tasks are
  created. Blocking worker coordination and standard allocating copies follow
  the existing executor progress assumptions. Pool contention admits serial work.
  This bounds task allocation and participation. Wall time, fairness and memory
  allocated by other transactions require separate evidence.

The refinement relation maps each owned output slot to the corresponding checked
source row. Geometry and disjoint task extents establish the slot map. Completion
allows the caller to use the slots as an ordinary materialized row input. Compare
successful rows, shape, count and SQL errors across serial and opt-in modes. Native
tests should include an above-threshold mixed base and delta, uneven block tails,
NULL and text ownership, filters, grouping, paging, and retained old snapshots.
Cover the public SELECT entry points, a small serial-only branch and concurrency
with a writer or a second reader. Exercise the shared executor's explicit busy
and cancellation witnesses. Formal refinement, runtime fault matrices, performance
measurements across admitted Apple CPUs and workload families, and default activation remain
separate obligations.
