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

Identified transaction frames use the same checked record format with
bounded private transfer windows and a reversible logical extent.
[Transaction append checkpoints](v3-private-append-checkpoint.md)

## Checked BIGINT row borrow

One synchronous replacement planner can request the encoded cell stream of
an identified private row. Its table buffer owns the ordinal directory and
the spool; the borrowed stream expires before the next operation on that
owner. The ordinary frame admission is shared, including extent, checksum,
degree and RowId validation, even when only one key is required.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Admitted frame with the requested degree and exactly nine bytes per BIGINT cell | Validate every tag in the current checked byte image. | Lend the complete canonical BIGINT cell stream and the same RowId. |
| Degree, extent or tag differs from the specialized shape | Decode every cell from the same admitted image using the ordinary decoder. | The ordinary full row or its first decoding error. No repeated read or speculative output. |
| Checked stream in a dense replacement | Copy the canonical cell stream into the ordinary inline row record, decode the admitted key coordinate or transfer all signed cells into an admitted strided column group. | Identical row, key and segment bytes. |

The scalar tag and eight-byte little-endian BIGINT coordinate are identical
in the two codecs; their enclosing records retain their own framing. The
stream is never used outside the synchronous call chain. Check the owning
table's width and RowId bounds before handing a row to the planner. A
successful borrow retains no additional row owner and avoids allocation and
construction of `C` tagged scalar objects. Verification reads the same
`O(C)` cells and their checksum; row copying uses `O(C)` bytes and key
decoding uses `O(1)` work after the complete tag check. A strided group
transfer checks its exact destination extent before its `O(C)` signed
decodes. Each decoded cell is copied to the private group while the
borrow is valid. The fallback adds
at most one bounded tag scan and uses the ordinary full-row decoder on
the already checked bytes. Neither path changes the checkpoint, descriptor
extent, scratch format, or durable publication authority.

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

## Paged indexed coordinates

An intermediate that needs random row access records the start of each
successfully written row frame in encounter order. The first 4,096 frame
coordinates remain in a private prefix. Larger directories append whole
4 KiB pages to a separate unlinked descriptor and keep one partial page.
The directory opens its descriptor only when a whole coordinate page
needs a write. Forward-only result readers still step through the row
frames without a directory.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Append frame | The next ordinal fits the admitted row count. The frame transfer succeeds. | Append its checked coordinate. The admitted ordinal count advances only after the directory accepts the coordinate. |
| Seal coordinate page | The next coordinate fills a page. Its ordinal and byte extent fit the directory allowance. | Write the little-endian page with its logical page number, full coordinate count and checksum. A failed transfer publishes no new coordinate. |
| Find frame | The ordinal lies within the admitted prefix, sealed pages or active tail. | Use the resident prefix or tail directly. Otherwise validate the page identity and checksum while faulting into one of four private cached windows. |
| Lookup failure | The ordinal, page, or coordinate fails admission, or a checked transfer fails. | Return the first physical failure through the existing statement boundary. The row frame decoder still checks its own extent, shape and checksum. |

Let N be the admitted rows. An indexed lookup uses a fixed coordinate
calculation and at most one directory page read. The directory adds
O(N) scratch bytes and one sequential write per full coordinate page.
Its resident state is bounded by the fixed prefix, one tail page and
four windows, independent of N. The source row's locator or typed
payload remains under its existing owner. SQL work, accepted row order
and expression evaluation keep their original responsibilities. A failed
private directory write abandons the statement and releases both scratch
owners without publishing a result.
