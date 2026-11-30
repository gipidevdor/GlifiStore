# Parallel SELECT counts

- Requirements: GFS-SQL-001, GFS-PARALLEL-001 and GFS-MODEL-001
- Authorities: [borrowed SELECT input](borrowed-select-input.md), [parallel engine admission](parallel-engine-admission.md) and [concurrency v1](../concurrency-v1.md)

## States and modes

`Q = {Bound, Charged, Admitting, Scanning, Joined, Returning, Rejected}`
and `Q0 = {Bound}`. The SELECT caller owns its SQL state and borrows its
pinned base and transaction-visible delta. Each worker borrows const cells
and a total, non-allocating test. It owns one subtotal slot. The caller owns
the slots until the synchronous batch returns.

The mode is enabled by default through `enable_parallel_select_scans`. It covers a
single `COUNT(*)` with an already bound BIGINT comparison or NULL test, and
ungrouped, unfiltered projections consisting entirely of direct `COUNT(*)`
and `COUNT(column)` calls. `COUNT(*)` without a filter uses the known row
count. These SELECTs use borrowed input even when parallel input materialization
is also enabled. The scan starts only when its input interval meets
`parallel_thresholds.select_scan_min_rows` and `max_workers > 1`. The
default row threshold is 32,768.

The [SELECT output model](parallel-select-output.md) extends the same work
admission to ordinary predicates, fixed-width projection and exact counts in
already formed groups.

| From | Guard and action | Successor |
| --- | --- | --- |
| `Bound` | Bind and validate through ordinary SQL. A zero FETCH returns after binding. Use known BIGINT bounds to omit an excluded base, and charge its logical work on the caller. | `Charged`, `Returning` or `Rejected` |
| `Charged` | Charge the scan's logical work in the existing expression order. A checked limit is returned before admission. A never-matching predicate returns zero after its charge. | `Admitting`, `Returning` or `Rejected` |
| `Admitting` | Serial mode, small interval or unavailable executor. Count the original interval on the caller. | `Scanning` |
| `Admitting` | The shared executor admits the batch. Partition the interval into at most four nonempty ranges per worker, with a maximum of 64. | `Scanning` |
| `Scanning` | Each range counts matches without mutating its input, changing SQL work accounting, or allocating. On success join all ranges. If scheduling fails, or producing a scheduling diagnostic exhausts memory, discard any partials after quiescence and count the original interval on the caller. | `Joined` |
| `Joined` | Sum exact subtotals on the caller. Resume ordinary projection and pagination. | `Returning` or `Rejected` |

## Invariants and refinement

- The ranges cover each row in the admitted interval exactly once, in base
  then delta ordinal space. The caller's omitted prefix is either empty or
  the entire base. A subtotal is never read before synchronization, and
  callers with a busy batch read the same source through the serial path.
- The only worker test is a bound BIGINT comparison or a variant's NULL test.
  The sum fits both `size_t` and BIGINT by the admitted 100,000-row limit.
  Neither approximate arithmetic nor fallible SQL expressions are reduced.
- Transaction and result owners outlive source borrowing and joining. The
  callbacks cannot access the pool, commit mutex, SQL state or file.
- The same counted cardinality and logical work charges feed the original
  caller, preserving SQL limit precedence, result shape, ordering and checked
  SQL errors. The pre-existing materialization schedule remains available
  for other SELECTs.

Review the correspondence by intersecting each interval with the column base
and row suffix and applying the same predicate as the serial count. Compare
results with the serial engine across worker counts, uneven ranges, NULL and
TEXT values, excluded bases, row-only deltas, and pinned or concurrent readers.
The executor's controlled busy and completion tests cover the admission
boundary. Local witnesses leave scheduler fairness and performance across
workloads open.
