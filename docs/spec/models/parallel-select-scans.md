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

## Filtered nullable column count

| State and guard | Action and successor |
| --- | --- |
| `Bound`, local single bound BIGINT comparison or NULL test, one direct `COUNT(nullable column)`, no GROUP BY, HAVING, ranking, DISTINCT, ordering, positive OFFSET or existence check | Bind both column ordinals and retain the original catalog input. Return zero FETCH at the existing boundary. Other shapes keep the ordinary filter and aggregate path. |
| `Bound → Charged` | Charge the complete WHERE traversal in the caller, including a base proven excluded by its bounds. A bound comparison is total and does not allocate or call SQL. Incomplete work rejects before any aggregate work. Settle the one aggregate expression visit before attempting a scan. |
| `Charged`, independently count each admitted range | Count WHERE matches and the subset whose aggregate cell is present. If both ordinals coincide, reuse the existing filtered cardinality because the total comparison determines whether its matches are NULL. An always-false bound comparison visits no cells. |
| `Charged → Scanning`, scan is enabled and meets the threshold | Each task owns two counters in at most 64 private slots. Borrow cells from the pinned input. Acquire, join, and fall back after unsuccessful admission or scheduling through the existing SELECT scan boundary. A small or one-participant scan computes the same counters on the caller. |
| `Joined → Returning`, counts complete | Sum the counters, charge two steps for each matching row, including matching NULLs, and own the exact BIGINT result. The admitted output has one cell. |
| Active → `Rejected`, insufficient work or another checked error | Discard private counts and output. A failed whole aggregate charge has the same diagnostic as its first insufficient member budget because every selected column read is total, with no checked effect before the next unit. |

Each worker visits a disjoint immutable interval in base-then-delta ordinal
space. No worker owns a row, retains a cell reference, touches SQL work state,
or uses the executor recursively. The input owner is retained through task
acknowledgment. SQL can observe only a reached COUNT expression, the same
predicate and member work, and the final exact cardinality. A NULL selection
may have nonzero predicate matches and a zero result. Bounds, computed
ordinals and the checked table extent keep both `size_t` counts, their sum,
and the BIGINT output in range. For `R` rows, the caller route and all
admitted tasks together take `O(R)` work, plus ordinary input addressing
and at most one serial replay after failed admission. Scratch is `O(P)`
single counters or counter pairs for `P ≤ 64` tasks. No result or temporary
memory grows with matching rows. The caller publishes only the owning result;
I/O and overall transaction authority are unchanged. Verify exact shared
work boundaries, exclusion of a base, nullable presence and NULL-only
selection, non-integer nullable count columns, mixed generations, and
agreement with one participant and the ordinary member path.
