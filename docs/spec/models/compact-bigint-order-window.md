# Compact BIGINT ordering windows

- Status [I] for unfiltered and predicate-admitted refinement of [SELECT ordering](select-ordering.md).
- Requirements GFS-SQL-001, GFS-OPT-001 and GFS-MODEL-001.

The ordinary reference projects every candidate into an owning row, sorts
the rows and slices the requested window. For a short window of direct,
fixed-width projections, a row ordinal and up to two signed BIGINT keys
suffice to sort before constructing the output. The optimization preserves
the original comparator calls and work charges on the qualified native
library. This route applies to unindexed inputs as well as indexed inputs.

| State and guard | Transition and outcome |
| --- | --- |
| Bound after ordinary predicate, projection, order and window validation and input selection | Admit ungrouped, non-distinct queries with positive FETCH up to 4,096 emitted rows, at least 64 input rows remaining, and one or two sort keys. Each projection is a direct fixed-width column and each sort key is a non-null BIGINT. The query has no predicate, one BOOLEAN or NULL literal, or an admitted direct BIGINT condition. The existing base pruning and ordered primary-key window run before this selection. A checked candidate row and cell extent and qualified sort implementation are required. Failed admission leaves ordinary evaluation in charge. |
| Admitted | Check the worst-case predicate and projection work before collection. Enumerate the same borrowed input in base-then-delta order and append keys and an input ordinal for each match. Map descending signed keys through bitwise complement, which reverses their order across the complete signed domain. |
| Admitted, OFFSET is at least the input row bound | Settle the ordinary presort charges and return an empty result without collecting keys. An unfiltered input has an exact match count from its extent. A typed predicate uses the checked count traversal to settle actual projected cell work. A rejected presort budget still declines to ordinary evaluation before this test. |
| Collected | Charge the reference work for visited predicates and each matching candidate projection. Skip sorting when OFFSET exhausts the matches. Otherwise sort the compact candidates by lexicographic keys, charging a unit for each examined key. Equal keys are equivalent, with the original relative-order contract. Insufficient comparison work rejects with the ordinary diagnostic. |
| Ordered | Narrow OFFSET only when it is below the actual matching count. Subtract the starting ordinal from that count and clamp FETCH to the resulting suffix before computing the final ordinal. Construct owning rows for the selected ordinals with the already bound projections. Only selected columns contribute owning output cells. |
| Complete or rejected | Release all temporary candidates. The input owner remains live and immutable during collection, comparison and output. |

All projections are direct and fixed-width, so the existing candidate cell
cap implies the accounted-byte cap. A projection therefore has no per-cell
diagnostic after the shape and work checks. Admission uses the number of input
rows as an upper bound on the candidate count, declining before traversal if
every row matching could exceed the result or presort work caps. If a column
base was excluded by its bounds, ordinary execution already charged those
predicates and the compact selection visits only the remaining rows. A
BOOLEAN or NULL literal consumes one unit per visited row and selects every
row only for TRUE. The typed predicate uses the existing BIGINT matcher and
its reference work for NULL, present and absent values. These bound
predicates have no data-dependent checked error. Both entry paths use one
shape admission, key binding, charged comparator and output gather.
Their collectors retain the appropriate matching and reservation strategy.
Literal TRUE uses the full collector with predicate work deducted from a
private budget.
An admission decline restores the original budget before ordinary
execution. Typed predicates collect separately and retain only matches.

The available work budget covers the sum of the checked projection cap
and the maximum predicate charge for admitted queries. Predicate and
projected cell charges can therefore be combined before sorting while
preserving diagnostics and the work count at the first possible failure.
This includes candidate cells omitted from the requested window. Admitted
snapshot cells remain borrowed through the synchronous call. Allocation
failures still take the existing exceptional path.

The code uses `ranges::sort` with the same iterator category and a custom
comparator on each route. The reviewed native implementation uses the same
non-branchless introsort, insertion, and depth fallback decisions for the two
non-arithmetic element types. Each comparator sees the same sequence of key
tuples because it returns the same boolean for the same tuple pair and
neither applies an ordinal tie-breaker. Each checked comparison sees the
same budget, including the first comparison rejected for insufficient work.
The [platform witness](ordered-bigint-range-select.md#exact-sort-work-on-the-qualified-native-library)
already identifies the reviewed compiler, headers, SDK and hardening mode.
Other combinations execute the original full owning row sort.

Reading the ordering keys and predicate needs a scan over `N` remaining
unindexed rows in the worst case. Collection takes `O(N)` time for the
one or two sort keys and at most one fixed-width predicate. Retaining the
reference comparison sequence keeps the `O(M log M)` worst-case sort for
`M` matches. Owning output construction takes `O(F P)` for the `F` emitted
rows and `P` projected columns. The emitted extent is bounded by the smaller
of FETCH (at most 4,096 rows) and the remaining matches after OFFSET. A deep
offset reduces only the emitted extent and does not add sort candidates.
Auxiliary space is `O(M)` compact triples
and an `O(log(1+M))` library sort stack, with `O(F P)` retained owning cells. Filtered
storage grows with the matching rows. The ordinary route can require
`O(M P)` owning cells before the window is applied. This path
performs no I/O or worker dispatch after input selection. Declined admission
checks at most `O(P)` metadata and performs no input scan.

A fully exhausted window needs only the presort work charges. After metadata
admission, the unfiltered case needs constant additional time and scratch.
The typed predicate counts in `O(N)` worst-case time with constant scratch
and no workers, including mixed column and row input. Both cases keep the
ordinary rule that an exhausted window makes no sort comparisons.

Bounded FETCH orders rows that can be discarded after comparison without
acquiring ownership of every projected cell. The 4,096-row cap limits
retained output on this path and also bounds the overlap of the two owned
buffers when a sparse predicate matches few rows and most matches are emitted.
The row, cell and work limits still apply to the presort candidate sequence,
including when OFFSET exhausts it. The comparison trace depends on that
sequence and the keys, independently of the size and position of the final
window.

Verify exact results against the ordinary full order, ties and secondary
keys, ascending and descending signed extrema, deep or exhausted offsets,
FETCH above 64 and explicit NULL options on
non-null columns, packed and consolidated input, unsupported nullable sort
columns and fallible expressions, candidate limits, and a small input control.
Predicate witnesses include empty and sparse matches, a parameter with NULL,
nullable predicate columns, a pruned base, and a rejected predicate with a
row-local failure outside the returned page. Native observations compare the
exact unindexed two-key 16-row window with the ordinary route. Any future
bounded selection algorithm requires a work witness or a revised ordering
budget contract.
