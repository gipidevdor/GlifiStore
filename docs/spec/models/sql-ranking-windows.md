# SQL ranking windows

GFS-SQL-001 and GFS-MODEL-001. This contract covers ROW_NUMBER, RANK and
DENSE_RANK in SELECT expressions. The SQL/Foundation productions are
`window function`, `rank function type`, `window partition clause` and
`window order clause` in the pinned 2023 BNF. Window keys are direct source
columns. An unnamed inline specification may include PARTITION BY and ORDER
BY. RANK and DENSE_RANK require ORDER BY. ROW_NUMBER also admits an empty
specification. Direction and NULL placement follow SELECT ordering defaults.
Named windows, explicit frames, aggregate windows and navigation functions
are outside this contract.

## States and outcomes

| State and guard | Transition and invariant |
| --- | --- |
| Parse a supported name with empty parentheses followed by OVER | Own the key references, retaining qualifiers, partition/order boundary and directions. Reject incomplete syntax. Bare contextual identifiers keep their previous meaning. |
| Bind within a SELECT projection | Resolve source ordinals against the current query relation. Reject windows in predicates, INSERT/UPDATE expressions or aggregate arguments. Grouped windows may name only grouping columns. Complete binding before zero FETCH or empty input. |
| Collect | Borrow the immutable query input and enumerate WHERE matches, or finish grouping and HAVING first. Preserve the encounter ordinal and any surviving group members until projection. Failed predicates discard all private state. |
| Rank | Before allocating rank arrays, bound the number of logical rows and rank cells by the statement limits. Order an ordinal vector by partition, then order keys, with encounter position as the final tie breaker. Equal partition values (including NULL) stay together. Peers ignore the encounter tie breaker. Restart row number, rank and dense rank at one at each partition. Advance rank to the new peer's one-based position, dense rank by one. |
| Project and finish | Use rank values by original encounter ordinal. Apply ordinary projection, DISTINCT, result ordering, OFFSET and FETCH. Only successful completion transfers owning rows to the caller. |
| Reject | Syntax, binding, work or resource rejection publishes no rows and has no catalog, file or transaction effects. The normal allocation failure boundary applies. |

The initial state owns only the parsed request or starts from admitted SQL
bytes. One synchronous query owns all arrays, borrows input until completion
and in the original in-memory route has no retries, locks, I/O or worker
callbacks in ranking. For paged inputs the [window handoff](v3-concurrent-select.md#settled-relational-window-ordinals)
can yield file access after an entire private ordering decision or all
ranks for a position are complete. Existing input
acquisition and output paths retain their existing accounting and authority.
A runtime error in a later WHERE row can precede projection of an earlier row
because complete window input is required.

### Shared ordered cell comparison

Window ranking and ordinary result ordering pass each already bound key pair
and its ordering options to the same scalar comparison. The helper borrows
both cells for the call. Charge the key visit and the existing TEXT byte
allowance before examining the values. A single NULL sorts by its explicit
placement, independent of direction. Two NULLs compare equal. For two
non-NULL values, use the existing byte comparison for TEXT or the ordinary
scalar comparison, then apply direction to the comparison sign. Normalizing
the sign before direction keeps the full range of the library's TEXT result
admissible.

The caller advances to the next key only when the current key compares
equal. Ranking retains its encounter-order tie breaker and compares only
the relevant partition or peer keys during boundary checks. Ordinary result
ordering preserves its existing behavior for ties, OFFSET and FETCH. The
helper adds no reads, retained state or allocations. Verify agreement
between window and result orders for mixed directions, explicit NULL
placement and typed values from both consolidated and delta rows.

## Bounds and review

Let N be source rows, M surviving logical rows, S distinct specifications, F
distinct requested function/specification pairs and K the maximum key width.
Rows and rank cells have the catalog row and cell caps. Reading input takes
at least N predicate visits in a full scan and returning ranks costs at least
M writes per requested output column. Each distinct nonempty specification
uses comparison sorting of M ordinals, O(M log(1+M) K) key visits, plus a
linear boundary/rank pass. Text comparisons add the examined byte lengths.
An empty specification needs only a linear pass. Identical bound
specifications share ordering and peer detection. Retained scalar ranks need
O(M F) space and each permutation O(M). Filtered ordinals and any retained
group members cost O(M + N). The grammar/token limits bound syntax storage.
Existing grouped output and final ordering, scalar evaluation, parameter
binding, work budget and result row/cell/byte caps apply separately.

Review obligations cover empty and one-row partitions, tied and NULL keys,
mixed directions, resetting gaps, multiple specifications, qualified keys,
group filtering, unchanged encounter order, rejection of misplaced windows,
metadata binding on zero FETCH, and budget exhaustion before publication.
The native engine test and SQL logic cross-feature fixture provide execution
witnesses. Full SQL conformance and formal verification remain open.
