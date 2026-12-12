# Private SQL row paging

A statement can retain typed rows in an unlinked native scratch file. The
scratch owner is local to the statement. Opening it does not change a database
file, WAL, catalog, or snapshot. The SQL result continues to own the rows that
are returned to the caller.

| State | Guard and transition | Observable outcome |
| --- | --- | --- |
| Empty | An admitted unsigned byte ceiling fits the native offset domain | A private descriptor with extent zero is opened |
| Appending | The current row's degree, scalar widths and encoded size fit the remaining quota | A complete record publishes its start offset and advances the logical extent |
| Appending | Encoding, allocation, or positional I/O fails | No new offset or logical extent is published |
| Reading | An offset from this owner identifies a record entirely within the published extent | The checked record yields an independent row in column order |
| Reading | Length, tag, scalar domain, checksum or extent fails validation | The statement fails and exposes no partial result |
| Finished | The synchronous statement drops the owner | The descriptor closes and its blocks are reclaimable |

Each record uses an explicitly little-endian extent and width, a checksum, and
tagged scalar values. The maximum row degree, TEXT size and byte quota limit
decoding before addresses or allocations are derived from scratch bytes. The
quota is per owner, chosen by the admitted operator. Record offsets originate
only in a successful append on that owner. The checksum detects accidental
changes. The unlinked private descriptor and process boundary enforce access.
There is no helper thread, published scratch name, or durability dependency.

When a durable SELECT has ORDER BY, a strict subset of projected cells is
needed for comparisons. Above the resident staging threshold, SQL can move
the whole candidate payload to one scratch owner and keep the compared cells
and one bounded record offset per candidate. Full logical row, cell and byte
charges still occur before each row is staged. DISTINCT uses all cells in
membership comparisons and keeps its existing representation.

The transition happens at most once, after projection and before sorting.
The initial rows are replaced in encounter order. The ordinary comparison
routine, key sequence, NULL rules, input permutation, sort and comparison
budget are reused. The compact key remap preserves each compared value. The
ordinary slicer still decides when the comparison phase is unnecessary and
which rows survive. Only survivors are decoded. Optional scratch acquisition
failure before the transition keeps the ordinary representation. Failure
after acquisition and during a transition abandons the private statement,
with no prefix of the result exposed.

For N candidate rows, B encoded bytes, K retained key cells, S retained key
TEXT bytes and O returned bytes, staging uses O(B) writes, O(O) reads,
O(B) scratch extent and O(N + K + S + largest row) auxiliary memory after
the transition, plus the required output. The initial resident prefix uses
at most the configured allowance of logical result bytes plus the bounded
overhead of the corresponding rows and cells. Sorting retains the ordinary
O(N log N) comparison bound with independently bounded key count, TEXT work
and statement work budget. Input visitation, expression evaluation and
failure order are unchanged for ordinary SQL outcomes. Scratch allocation,
I/O and corruption are additional private physical failures.
