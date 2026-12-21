# V3 overflow values with a leaf index [I]

This profile refines inline and overflow record ownership in the
[v3 integration contract](../final-htap-integration.md#physical-row-and-column-owners).
The model applies to one out-of-line byte value of a stable table, row and
column owner. Binding determines its SQL type. The current index profile uses
one leaf. A multilevel chunk tree has a separate refinement obligation.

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
one index page, one scratch chunk and the admitted requested output remain
live during reading. Checked partial reads invoke no callback for untouched
chunks. Reading does not grant allocation, retirement or reuse permissions.
The [native checks](../../../tests/paged_overflow_tests.cpp) cover exact byte
offsets, a final short chunk, request and owner bounds, changed incarnations,
duplicate child IDs, checked corruption and exact range reads crossing a
boundary. This profile covers all legacy individual TEXT extents.
[Typed row values](v3-row-values.md) use the same chunk role for wide rows and
TEXT values. Live SQL dispatch and complete graph verification remain
integration obligations.
