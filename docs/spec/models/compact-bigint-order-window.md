# Compact BIGINT ordering windows

- Status [I] refinement of [SELECT ordering](select-ordering.md).
- Requirements GFS-SQL-001, GFS-OPT-001 and GFS-MODEL-001.

The ordinary reference projects every candidate into an owning row, sorts
the rows and slices the requested window. For a short window of direct,
fixed-width projections, a row ordinal and up to two signed BIGINT keys
suffice to sort before constructing the output. The optimization preserves
the original comparator calls and work charges on the qualified native
library. This route applies to unindexed inputs as well as indexed inputs.

| State and guard | Transition and outcome |
| --- | --- |
| Bound after ordinary predicate, projection, order and window validation and input selection | Admit unfiltered, ungrouped, non-distinct queries with positive FETCH, at most 64 rows in OFFSET plus FETCH, at least 64 input rows, and one or two sort keys. Each projection is a direct fixed-width column and each sort key is a non-null BIGINT. A checked candidate row and cell extent and qualified sort implementation are required. Failed admission leaves ordinary evaluation in charge. |
| Admitted | Charge one unit for each candidate projection as in ordinary evaluation. Enumerate the same borrowed input in base-then-delta order. Store the BIGINT sort keys and input ordinal. Map descending signed keys through bitwise complement, which reverses their order across the complete signed domain. |
| Collected | Sort the compact candidates by lexicographic keys, charging a unit for each examined key. Equal keys are equivalent, with the original relative-order contract. Insufficient comparison work rejects with the ordinary diagnostic. |
| Ordered | Clamp FETCH to the available ordered suffix. Construct owning rows for the selected ordinals with the already bound projections. Only selected columns contribute owning output cells. |
| Complete or rejected | Release all temporary candidates. The input owner remains live and immutable during collection, comparison and output. |

All projections are direct and fixed-width, so the existing candidate cell
cap implies the accounted-byte cap. A projection therefore has no per-cell
diagnostic after the shape and work checks. The budget for every candidate
cell is deducted before sorting, including cells omitted from the requested
window. For materialization, admitted snapshot cells remain borrowed through
the synchronous call. Allocation failures still take the existing exceptional
path. Missing predicates mean that a skipped projected cell cannot introduce
an earlier evaluation diagnostic.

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

Reading the ordering keys requires `Ω(N)` time over `N` unindexed rows.
Retaining the reference comparison sequence keeps the `O(N log N)` worst
case of that library's sort. Collection is `O(N)` for the one or two keys,
and owning output construction is `O(F P)` for at most 64 rows `F` and
`P` projected columns. Auxiliary space is `O(N)` compact triples and the
library sort stack, with `O(F P)` retained owning cells. The ordinary route
can require `O(N P)` owning cells before the window is applied. This path
performs no I/O or worker dispatch after input selection. Declined admission
checks at most `O(P)` metadata and performs no input scan.

Verify exact results against the ordinary full order, ties and secondary
keys, ascending and descending signed extrema, explicit NULL options on
non-null columns, packed and consolidated input, unsupported nullable and
fallible expressions, candidate limits, and a small input control. Native
observations compare the exact unindexed two-key 16-row window with the
ordinary route. Any future bounded selection algorithm requires a work
witness or a revised ordering budget contract.
