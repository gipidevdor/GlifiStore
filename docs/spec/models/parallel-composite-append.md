# Adaptive parallel composite append preparation

- Requirements GFS-PARALLEL-001, GFS-SQL-001 and GFS-TX-001
- Authorities [composite keys](composite-primary-key.md) and
  [default engine admission](default-parallel-admission.md)

The staging caller owns a private append, the typed incoming rows and a
borrow of the checked predecessor. One transaction retains the database
and its bounded executor. A batch reads the admitted keys and writes
only private output indices. The caller resumes mutation after all
started workers acknowledge completion.

| State and guard | Action and successor |
| --- | --- |
| `Bound`, the old encounter order ends below the first incoming key | Check the incoming sequence directly before acquiring workers. A strict sequence extends the order without allocating or starting a batch. An inversion can still use parallel sorting. |
| `Bound`, a short prefix in incoming encounter order already disproves strict order | Settle that prefix as the serial classifier would. Continue with the appropriate ordered or sorted route. |
| `Bound`, incoming key cells meet the configured append threshold and at least two ranges fit the grain | Check remaining adjacent pairs in contiguous disjoint ranges. Keep each range's earliest nonascending pair. Join and settle the first pair in encounter order. |
| `Sort`, the incoming order inverted and the checked range schedule is available | Sort disjoint contiguous ordinal runs, then merge adjacent runs in rounds between two private buffers. Only a completed round changes the source for the next round. Ordinal membership stays exact. |
| `Merge`, enough incoming work and a checked old order exist | Split the sorted incoming order into contiguous ranges. For each interior boundary lower-bound its first key in the old order. The monotone boundaries partition the old ranks and establish disjoint destination intervals. |
| `Merge`, some equality is found at a boundary or within a range | Discard private plans and enter ordinary DML. The ordinary route reports the checked diagnostic in its existing order. |
| `Merge`, every admitted range finishes | Install the exact merged ordinal vector in the private append plan. The caller admits byte extent, stages rows and publishes with the usual transaction protocol. |
| `Checking`, the scheduler is busy, unavailable or below threshold, or optional scratch cannot allocate | Use the serial ordered check and merge after quiescence. |

Let `A` be incoming rows, `R` old rows, `P` active ranges and `K`
components per key. A direct ordered append keeps the checked tail rule.
Each classification attempt reads at most `A-1` adjacent pairs. For a
merge candidate, a short serial prefix catches early inversions before
a parallel check. A failed batch can replay the suffix once. Interior
boundaries use at most `O(P log(1 + R))` tuple comparisons. Within each
partition the existing exponential and binary search skips verified runs.
Keys and ordinal coordinates are read at their checked owners. Auxiliary
partition information is bounded by the maximum participant count.
Parallel sorting uses at most one extra incoming-sized ordinal buffer.
It performs `O(A log(1 + A))` total comparisons. A scheduler rejection
replays the sort or the current merge round using its valid source.
An admitted merge allocates one destination of `R + A` ordinals.
The positions must be initialized before workers write their distinct
subspans. Presorted input avoids a sorted incoming ordinal array. Each
tuple comparison inspects at most `K` components and pays the compared
byte prefix for variable-length components. Failed optional work adds one
serial pass over its affected ranges before the caller settles the result.

A worker cannot edit rows, SQL work counters, the old order, shared file
state or a transaction's publication metadata. No extra input buffering
or I/O is required. Optional work retains no resource after fallback.
Terms and checked row limits are defined by the composite-key model.
Compare issued bytes, successful exact tuples, earliest rejected keys,
rollback and shared-snapshot results across both worker schedules.
