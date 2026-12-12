# Parallel row ranges in explicit consolidation

- Requirements GFS-PARALLEL-001, GFS-HTAP-001 and GFS-MODEL-001
- Authority [catalog-wide consolidation](catalog-wide-consolidation.md) and [concurrency contract](../concurrency-v1.md)
- Status contract reviewed before implementation

## States and modes

`Q = {Capture, Plan, PrepareRanges, Transform, Join, Install, Publish, Complete, Rejected}`
and `Q0 = {Capture}`. `Database::consolidate()` retains one pinned catalog and
the private candidate that the caller may publish by committing. Eligibility
remains a nonempty delta on a `COLUMN` or `HYBRID` table. A capture with no
eligible table completes without a candidate or commit.

Per-table and catalog-wide scheduling select the scope of each batch. Range
splitting is enabled by default within either scope. A worker count of one
uses the serial per-table schedule. Without range splitting, each admitted job
owns a complete output column. The per-table row admission threshold and the
catalog-wide cell admission threshold are positive database options. Catalog
wide scheduling still requires the total eligible cell count to reach its
threshold before it can build a parallel batch. A split also requires the
table to reach `consolidation_range_min_rows`. This separate threshold
defaults to 32,768 total rows and preserves the whole-column admission guard.

## Guarded transitions

| From | Guard and action | Outcome and successor |
| --- | --- | --- |
| `Capture` | Pin a snapshot, prepare a private catalog and record the existing dependencies when eligible work exists. | `Plan`, no-op `Complete`, or existing capture/preparation failure. |
| `Plan` | Validate each eligible table's combined row count and prepare its destination segment. Check the eligible cell count in catalog-wide mode. | `PrepareRanges` for an enabled parallel schedule or `Transform` for whole-column jobs. |
| `PrepareRanges` | For a column with `R` rows, `C` total columns in the planned batch, `W` workers and minimum grain `G`, use one range below the minimum total row threshold. Otherwise choose `max(1, min(R / G, ceil(W / C)))` ranges per column. When a split is possible, acquire the executor, partition the split columns into contiguous balanced ranges, resize their outputs and prepare independent range-local BIGINT summaries before dispatch. | `Transform`, or `Rejected` on preparation failure. Executor startup `busy` or `limit` selects the whole-column builder on the caller before resizing any outputs. |
| `Transform` | Whole-column jobs use the column builder. Each split-column job reads its source rows and assigns only its destination range, accumulating only its own optional summary. Batch admission `busy` precedes callbacks. The caller can clear the resized split outputs and run the whole-column builders serially. | `Join` after completion, or `Rejected` with the admitted batch or startup failure. |
| `Join` | Reduce completed range summaries into their column summaries in range order. All writes and borrowed accesses have quiesced. | `Install`, or discard the private result on failure. |
| `Install` | Move each completed segment to its private destination table and clear that table's delta. Per-table mode repeats preparation as needed. | `Publish` when every plan succeeded. |
| `Publish` | Commit once through the existing transaction authority. | `Complete` on acknowledged commit or `Rejected` with the existing commit result. |

## Invariants and refinement

- Every admitted split range is nonempty and contains at least `G` rows. The
  range count is at most 16. A batch with at least `W` columns keeps one job
  per column. A tall one-column table can admit multiple jobs. Eligibility
  implies `R >= 1` and validated schemas imply `C >= 1`.
- Source catalog objects, column bases and delta rows remain immutable for
  every worker borrow. Candidate destinations are private. Split-column jobs
  modify distinct preexisting elements of each destination vector and the
  private summary in each job record. The schema selects ordinary `Value`
  or [dense BIGINT storage](consolidated-bigint-columns.md) before dispatch.
  Dispatch cannot resize a shared vector. Whole-column jobs own and size
  their individual output vectors.
- Each job accounts for one or more distinct logical cells. Existing catalog
  validation bounds all jobs by the admitted catalog cell limit. Split outputs
  use the same storage and count of elements as whole-column outputs. A split
  batch has fewer than 32 jobs since `C < W <= 16` and
  `C * ceil(W / C) <= W + C - 1`.
- Logical ordinal `i` maps to base row `i` if present there, then to delta row
  `i - base_rows`. This mapping is independent of scheduler and completion
  order. Whole-column and split jobs use the same synchronous traversal of
  their admitted intervals. The callback consumes each cell during the visit;
  a compact delta cell may use traversal-local scratch. Whole-column builders
  append and split builders assign within their preallocated ranges.
  Range summaries combine minimum, maximum, existence of a BIGINT, presence
  of NULL and the modular sum from the
  [exact SUM refinement](consolidated-bigint-sum.md).
  For a reusable dense predecessor, the first range includes its complete
  verified summary and each range summarizes only its own delta cells.
  Their reduction in ascending range order equals the serial fold.
- Startup and callback outcomes follow the existing executor contract. A
  failed preparation or execution leaves only private work to discard. The
  synchronous executor ends every callback borrow before return, including
  on failure. Installation, generation validation, persistence and publication
  follow the existing consolidation and commit transitions.

The correspondence maps each successfully joined partition of the destination
to the whole-column output with the same cells and summaries. Dispatch,
private element assignments and reduction are internal steps. This requires
disjoint access, the executor completion ordering and live source and
destination owners. Installing and publishing retain the existing observable
success and failure transitions.

## Packed block traversal

For a packed BIGINT delta, a job starts at its first admitted logical
ordinal. It borrows the occupied run ending at the next deletion gap or
the physical block boundary. Clip that run to the job's remaining logical
extent, then consume the column by its checked schema stride. Advance to
the next logical run only after emitting every cell of this one. This
keeps range starts, gaps, unsigned bounds folding and logical encounter
order identical for whole-column and split jobs. Base and boxed sources
continue through their existing visitors.

For a job with R delta cells and S visited runs, work consists of R signed
loads and at most S bounded gap searches and directory lookups. A range
that starts or ends inside a run consumes only its assigned cells. Scratch
space is constant per job. Source owners, disjoint destination ownership,
participant limits and I/O remain governed by the preceding transitions.

## Verification obligations

Compare serial, whole-column and range schedules at the range boundary and
with a tall single-column table, a wider table, base-plus-delta input, NULL and
all-NULL ranges, and a pinned reader. Observe exact row order and filter results
through SQL. Exercise both per-table and catalog-wide modes and verify a
file-backed reopen. Run the existing executor admission and worker lifetime
tests alongside native address, undefined-behavior and race checks. Performance
and platform claims depend on separately retained native observations.
