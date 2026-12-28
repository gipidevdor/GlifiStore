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

## Indexed relational transfer

An indexed private relational stage can also select the existing transfer
windows without identifying its frames by RowId. Its completed frame
extent has two contiguous regions: transferred bytes and at most 16 KiB
of admitted encoded tail. A second 16 KiB window caches checked-position
reads of transferred bytes. Both windows and the coordinate directory belong
to the same synchronous statement stage. A forward-only result owner keeps
its direct transfer path.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Admit a complete ordinary encoded frame | Append it to the tail if it fits. Otherwise transfer the earlier tail before accepting the next frame, and transfer an oversized frame directly. | The logical frame boundary advances only after the reached transfer succeeds or the encoded bytes belong to the tail. |
| Lookup within the admitted stage | Take bytes from the matching transferred window, fault a checked native position into that window, or take bytes from the admitted tail. A frame crossing a region boundary takes exactly the covered bytes from each region. | The ordinary frame decoder checks the complete extent, degree, checksum and typed cells before lending the row. |
| Reached transfer fails | Reject the enclosing stage before admitting the failed frame or row read. | Release both windows, the coordinate owner and the private descriptor. No result or database mutation is exposed. |
| Completed synchronous consumption or rejection | Drop the owner. Its last resident tail need not be transferred. | The statement retains no deferred transfer or persistent bytes. |

Use the ordinary frame quota, offset directory admission, decoder and row
order. Physical transfer batching contributes no SQL steps. Logical SQL
admission and first SQL failure remain unchanged in the absence of private
resource failures. Scratch errors are returned at the reached transfer;
only successful transfers and bytes owned by the tail can supply later
reads. For encoded extent `B` and window width `W = 16 KiB`, forward appends
take `O(B)` byte encoding and copying and `O(1 + B/W)` positional transfers.
Sequential frame reads have the same transfer bound. Random reads can miss
on every reached frame and can transfer one full window per miss, or all
covered windows for an oversized frame. The total scratch extent is at
most B bytes, and auxiliary storage adds exactly two fixed windows per
active indexed spool, independent of row count and encoded size.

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

## Checked dense input to the private row owner

An ordinary consolidation of a complete nonnullable BIGINT table within the
inline codec width may borrow verified canonical cells directly from the
current row record. The cursor first performs the same locator, envelope,
record prefix, byte budget, degree, complete tag and logical admission
checks used by its dense decoder. The borrowed cells expire at the next
cursor operation. A segment row or an inline stream that declines binding
uses the existing checked dense decoder, including its ordinary complete
decode on a declined row record. Cells from that decoder belong to the
fixed caller scratch until its next use.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Reached dense row, validated inline carrier | Lend its exact canonical cell bytes after complete row admission. | Same admitted RowId and signed cells. |
| Reached segment or declined carrier | Decode the full selected row through the existing dense and ordinary fallback paths. | Same admitted RowId and values, or first checked diagnostic. |
| Checked input and private table append admission | Copy the verified cell stream or encode the signed lanes into the same scratch frame. Write the ordinary header, RowId, degree and CRC, and settle the ordinary transfer and locator append. | Identical canonical private frame bytes; acknowledge the same extent only after the existing append succeeds. |

The scratch record encoding and checksum are shared with arbitrary typed
rows. The private table retains no input borrow. The resource and logical
limits apply in the existing order, including owner and width before the
row quota, extent checks before allocation, and successful frame write
before publishing its locator. A failed stage discards its candidate.
A stream borrowed from the destination spool itself is rejected before
resizing that spool's frame buffer.
For `C` cells in the inline row, verification and copying cost `O(C)`
bytes using bounded cursor and frame scratch; the native-value route adds
`O(C)` signed encoding work. Both avoid constructing boxed rows on their
admitted shape and preserve the ordinary decoder on a declined carrier.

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

### Window-backed frame bodies [I]

After checking owner, header and body bounds, use the exact body slice if
it fits completely inside the valid read cache or pending tail. Subtract
the base only after checking position and bound the relative position
before subtracting from the live length. A rejected slice falls through
to ordinary scratch assembly, including split records and direct owners.
Both paths check the same metadata and payload checksum before decoding.
No refill, append, rewind, move or destruction may occur until the synchronous
consumer releases its view. Rewind invalidates the cache and clips the tail.
No parallel borrower is admitted. This removes one copy on a hit with O(1)
admission, O(B) validation for B body bytes, unchanged worst-case scratch
and transfers, and identical first errors. Exercise tail, transferred,
split and oversized frames, reverse reads and interrupted transfer.

For checked stream appends, reject a source intersecting the same owner's
body buffer, live cache or pending tail before frame preparation. The
existing quota and degree checks precede this rejection. An independent
owner can still consume the borrow. Check both transferred and pending
self-appends with unchanged extent and separately owned successful copies.
