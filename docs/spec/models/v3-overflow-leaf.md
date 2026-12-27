# V3 overflow values with a leaf index [I]

This profile refines inline and overflow record ownership in the
[v3 integration contract](../final-htap-integration.md#physical-row-and-column-owners).
The model applies to one out-of-line byte value of a stable table, row and
column owner. Binding determines its SQL type. The current index profile uses
one leaf. The [contiguous overflow model](v3-contiguous-overflow.md) extends
the checked chunk sequence with a derived consecutive run for admitted inline
TEXT descriptors. A multilevel chunk tree has a separate refinement obligation.

## States, guards and ownership

`Q = {Input, BoundIndex, Reading, CheckedChunk, Ready, Rejected}`, with
`Q0 = {Input}`. Modes are image encoding, checked borrowed views and owning
range reads. The owner descriptor contains positive table and row IDs, a
column ordinal and the exact nonzero logical length. An immutable index page
belongs to that descriptor. A borrowed view lives within the immutable page
owner. A chunk belongs to the same descriptor and exactly one ordinal.

| State and guard | Action and result |
| --- | --- |
| `Input`, encode valid descriptor and references or chunk data | Encode the canonical little-endian body under the v3 envelope. Return an owning page image. Invalid input returns `invalid_argument`, excess size returns `limit`. |
| `Input`, admit index | Check page CRC, identity, exact reference and kind, then body extent, descriptor equality, count, distinct references and child birth. Return `BoundIndex` or `corruption`. |
| `BoundIndex`, range fits within logical length and caller byte budget | Read each touched chunk in increasing order with one reusable scratch page. Check its envelope, owner, ordinal and exact expected chunk extent before copying selected bytes to private output. |
| `CheckedChunk`, final requested byte copied | Return the complete owned range in `Ready`. Zero length may complete without an I/O request after argument admission. |
| `Reading`, VFS or shape failure | Return the native error or `corruption` and release any private bytes. None of the range is published. |

The read callback borrows an already admitted immutable snapshot and validates
reference membership against its extent and generation before file I/O. It
fills exactly the given scratch page or rejects. The range reader does not
own the snapshot and never mutates the pages. Allocation failure returns
`limit` with optional diagnostic text.
Invalid expected owners or ordinals and invalid request coordinates return
`invalid_argument`. Exceeding the requested read budget returns `limit`.
The fill operation can also write directly into private caller staging after
range admission. On error the caller discards the staging bytes. This lets
the typed row reader fill its owned values without retaining a second value
buffer.

## Checked native overflow reads

An ordinary raw-page callback and a native snapshot callback implement the
same checked index and chunk operator. The native callback first debits the
cursor's existing page-read allowance, admits the exact retained epoch,
reference and role and reads directly into its private page scratch. The
typed file method validates the page envelope and CRC once and passes its
checked body to the index or chunk validator. Only the file authority can
invoke the body-only entry points. The validators retain all owner,
reference, extent, ordinal and distinct-child checks. Generic callbacks
continue to validate the complete supplied page and use the same body checks.

Both strategies use the same increasing logical chunk walk, requested
offset, output bounds, copy and error precedence. Rejected native reads may
change the private scratch, but return no borrowed body and expose no
partial SQL row. No additional read is performed after a rejected page or
exhausted allowance. Each returned body borrows the exact scratch until the
next transfer into that scratch. It cannot outlive the synchronous caller.
For `P` reached pages and `B` requested bytes the native path checks
O(P * page bytes) envelope bytes, O(P) owner coordinates and copies O(B)
bytes into the admitted value. Scratch remains one index and one chunk
page. It eliminates the intermediate complete-page copy and the duplicate
envelope CRC check while retaining the same positional file operations and
typed body checks. The immutable on-disk bytes and persistence semantics are
unchanged. Native evidence must compare complete TEXT values, bounds and
diagnostics with the generic route, including malformed body ownership,
short final chunks, page-read exhaustion and reopened owners.

## Bounded native read windows

[ADR 0072](../../adr/0072-v3-bounded-overflow-read-windows.md) keeps the
ordinary checked chunk loop and admits an optional private contiguous
native read. The caller retains the exact checked overflow index image
from its current snapshot and lends its existing synchronous page
admission callback and remaining allowance. A native file owner
may prepare at most eight adjacent physical pages at once. The
requested prefix, logical chunk order, checked page IDs, complete
qualified references and remaining allowance bound the window before
I/O. Each prospective reference passes the file's actual retained
snapshot/content admission, including Reserve and temporarily retired
addresses. A fragment, earlier admission refusal or short allowance
ends the planned prefix without reading the excluded address.

| State and guard | Action | Result |
| --- | --- | --- |
| Reached logical chunk | Invoke the caller's existing page admission callback exactly once, in encounter order. | An admitted logical chunk or its original rejection. |
| Admitted chunk, compatible retained private window | Check the epoch and reached reference, then validate the exact complete page envelope, role and original overflow body at that ordinal. | Only a checked borrowed chunk, or its original failure. |
| Admitted chunk, no window and at least two eligible consecutive references | Read the entire bounded physical extent into private scratch. | A complete private window, without exposing or logically charging later chunks yet. |
| Window transfer fails or optional admission declines | Discard the tentative window state. Invoke the original one-page native read at the current admitted ordinal without recharging it. | The original reached page result or first failure. |
| Checked chunk | Copy the same exact requested bytes using the existing loop before advancing to the next ordinal. | The same private prefix or complete value. A rejected chunk cannot expose a partial SQL row. |
| End or reject | Release the private window and its checked views. | No retained cross-value or cross-epoch witness. |

The speculative native read consumes only bytes within the requested
would-be logical prefix and admitted physical snapshot coordinates.
Future chunks are not decoded or charged until reached. A malformed
earlier page can therefore reject before a later malformed page or
read-budget exhaustion even if both bytes were fetched in one transfer.
A failed combined transfer may have partially modified private scratch,
so no bytes from it are used. Single-page replay preserves a possible
earlier successful prefix or corruption and the first reached native
failure. The ordinary callback path retains its exact callback sequence
and never batches externally supplied readers. Under the existing
shared file authority each eligible content address remains immutable
through both the optional transfer and any replay. No later physical
read starts after the reached logical operator rejects.

For `P` requested chunks and `B` copied bytes, work remains
`O(P * page bytes + B)`, with the same per-page checks and logical
debits. A fully contiguous native traversal needs at most
`ceil(P / 8)` successful chunk transfers. Fragmentation may require one
per chunk. A failed window attempt falls back to one-page reads and
disables further speculative transfer for that value. Optional
preflight inspects at most eight references per attempted window or
declined prefix. The synchronous owner adds at most 128 KiB of private
page scratch, independent of value length and with no retained
allocation after return. Native tests compare complete and prefix
bytes, exact page allowance, fragmented ordinals, stale authority,
malformed earlier and later chunks, and a short physical transfer
followed by original per-page rejection.

## Exact body bytes

Kinds `overflow_index` and `overflow_chunk` both use a 40-byte prefix, in order
`u16 version = 1`, `u16 reserved = 0`, `u32 count_or_ordinal`, `u64 table`,
`u64 row`, `u32 column`, `u32 reserved = 0` and `u64 logical_bytes`. Column
ordinals are zero-based. The index appends one `PageRef` per ordinal. The
count is the ceiling of logical length divided by chunk capacity. Child
physical IDs are distinct and differ from the index's ID. Each child has
positive birth at most the index's birth. The chunk appends raw bytes, with
capacity `16384 - 64 - 40` and a possibly short last chunk. A canonical
chunk body has exactly the bytes required at that ordinal. The header roles
carry the database identity and the exact reference with incarnation.

## Invariants and evidence

An admitted index covers all bytes exactly once. A chunk verified for one
owner, ordinal and extent cannot supply data for another position. At most
one index page, a bounded native window or one ordinary scratch chunk
and the admitted requested output remain live during reading. Strictly
increasing checked child addresses establish distinctness in the
original reference traversal. Other address orders use the original
bounded sort and duplicate test, preserving the rejection after the
same reference checks. For P references the increasing path costs O(P)
and the general path O(P log P) comparisons with fixed leaf scratch.
Checked partial reads invoke no callback for untouched
chunks. Reading does not grant allocation, retirement or reuse permissions.
The [native checks](../../../tests/paged_overflow_tests.cpp) cover exact byte
offsets, a final short chunk, request and owner bounds, changed incarnations,
duplicate child IDs, checked corruption and exact range reads crossing a
boundary. This profile covers all legacy individual TEXT extents.
[Typed row values](v3-row-values.md) use the same chunk role for wide rows and
TEXT values. Live SQL dispatch and complete graph verification remain
integration obligations.
