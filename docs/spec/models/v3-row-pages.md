# V3 row pages and row directory

- Status **[I]** private row codecs and bounded point traversal implemented.
- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0024](../../adr/0024-final-paged-htap.md), [storage v3](../storage-v3.md) and [row identity](../final-htap-integration.md#row-identity-and-indexes)

## State and outcomes

`Q = {Input, Envelope, Body, RowView, DirectoryView, Rejected}`.
Encode builds a private role body from complete immutable inputs, wraps it in an
ordinary v3 envelope and returns one page image. Decode first checks that
envelope and matches the expected role, database identity and incarnation. It
then matches the expected table owner and, for row pages, the schema version.
A checked body admits a read-only view over the caller's immutable page. The
view and any returned record spans expire with the owner. Successful lookups
return a copied directory entry, a copied child descriptor or a borrowed record
span. An out-of-range slot, missing key or request for an inapplicable node shape
returns an empty result from an admitted view.

An invalid encode descriptor or input ordering returns `invalid_argument`.
Requests whose inputs exceed a page extent return `limit`. Invalid expected
identities and versions return `invalid_argument`. Invalid encoded envelope,
identity, incarnation, owner, role, body extent or ordering returns `corruption`.
The codecs construct no visible catalog state and perform no file I/O. They
enforce local invariants. The consumer checks cross-page links as it traverses.

A native file owner may fill private directory scratch under its registered
retained epoch. Snapshot admission precedes physical read and envelope
validation. Once the actual page identity, incarnation, role, padding and
checksum pass, only the file owner can invoke the shared private directory
body validator. Invalid expected table identity follows the envelope read,
matching the copying snapshot path. The file returns the same checked view
or error as copying the page and opening the copy. Its scratch may have been
overwritten on failure, and no view is published on that outcome. External
reader callbacks still undergo full envelope and body validation. No evidence
from an earlier fault or different page can authorize a body-only open.
For `B` page bytes and `E` entries this removes one bounded page copy and
one `O(B)` envelope pass from each native directory read, retaining `O(B + E)`
work, one private page of scratch and the same page read count. The admitted
view borrows that exact image until its owner retires it before reuse.

All role fields are explicit little-endian integers. Offsets below are relative
to the role body following the 64-byte v3 page header. The envelope declares
the exact role length and checks its reserved bytes, padding and checksum.
Roles share fixed-width wire field and qualified-reference primitives after
checking their own span geometry. The primitives borrow only the admitted
bytes and perform constant work with no allocation. They take no role or
owner authority. Each codec keeps its own envelope, identity and extent
checks in the same order.

Row and directory builders stage only the occupied body prefix. Each
successful header, slot or entry initializes its complete extent, including
the reserved bytes of each location tag. An invalid entry discards the
private body before sealing. The unused buffer suffix is never read. With
`B` page bytes, `E` slots or entries and `R` record bytes, encoding takes
`O(B + E + R)` time including envelope assembly and checksumming, and one
bounded body buffer beyond the output image. It initializes only the role
header, `E` entries and `R` record bytes before the envelope copy. Encoding
performs no I/O or allocation and retains no shared staging state.

## Row role

The body begins with `GVR3`, then a positive slot count (`u16`), a mode `u16`,
the positive table ID (`u64`) and the positive schema version (`u64`). The
mode-zero 24-byte header is followed by 20 bytes per slot, in one-based slot order.

| Field | Bytes |
| --- | ---: |
| Positive RowId | 8 |
| Positive logical row version | 8 |
| Record offset within the role body | 2 |
| Positive record length | 2 |

Rows in a page have strictly increasing RowIds. Logical row versions are the
generations that last changed their values and are at most the page birth.
Records are tightly packed in slot order beginning immediately after the final
slot. The last record ends at the exact body extent. Slot coordinates belong
to one physical incarnation. Moving a row can preserve its logical identity
and version while assigning another page and slot. The logical reader matches
the directory witness to the row's table, RowId and version before decoding
its [typed cell bytes](v3-row-values.md) using the retained schema.

Mode one adds the first RowId to the header and stores each checked relative
RowId, record offset and length in six bytes. Every record version is the
exact page birth. The [compact slot model](v3-compact-row-page-slots.md) and
[ADR 0077](../../adr/0077-v3-compact-row-page-slots.md) retain the original
slot and record bounds and define the ordinary fallback for wide sparse
identity spans.

## Row-directory role

The body begins with `GVD3`, a positive entry count (`u16`), a height (`u8`),
a leaf mode (`u8`), and a positive table ID (`u64`). The 16-byte header is followed
by exactly the declared entries. A null directory root in the table descriptor
represents an empty tree. Height zero identifies a leaf. Heights 1 through 32 identify an internal
node with at least two children.

Mode-0 leaf entries are 48 bytes and use strictly increasing positive RowIds.

| Body entry offset | Bytes | Field |
| ---: | ---: | --- |
| 0 | 8 | RowId |
| 8 | 8 | Positive logical version, at most the leaf birth |
| 16 | 1 | Location tag |
| 17 | 7 | Reserved zero |
| 24 | 24 | Location fields |

Tag 0 is a tombstone with 24 zero bytes. Tag 1 holds a row-page reference
(`u64` ID and `u64` birth), a positive one-based slot (`u16`), and six zero
bytes. Tag 2 holds a positive immutable segment identity (`u64`), an ordinal
(`u64`, zero admitted), and eight zero bytes. The target page reference has
positive ID and birth, a distinct physical ID from this directory page, and
birth at most the containing page's birth. A row slot fits the maximum number
of records in a page and the referenced incarnation is at least the logical
row version. The checked reader enforces
extent, page role and snapshot admission before following the reference.

Mode 1 admits compact 33-byte leaf entries under
[ADR 0070](../../adr/0070-v3-compact-row-directory.md) and its
[operational model](v3-compact-row-directory.md). It retains RowId and
version at offsets 0 and 8, the tag at 16, and two 64-bit fields at 17 and
25. The record's first field combines its bounded page ID and ten-bit
slot, with the full birth in the other field. Segment and tombstone
coordinates retain their complete meaning. New builders emit compact
leaves of at most 494 entries. Mode-0 leaves of at most 339 entries remain
readable. Branches admit mode 0 only.

A checked leaf view retains its admission for the entire exact immutable
role body. Opening it validates every location, including padding,
reference fields, slot bounds, and the logical version relative to the
containing leaf. An entry lookup on that same borrowed body checks the
leaf shape and requested ordinal, then decodes the already validated
location through the same tagged codec without repeating those content
checks. Reusing the view never relaxes validation of a subsequent page
body. A caller must retire the view before replacing its bytes; cross-page
ownership, RowId fences, table revision, visit allowance and locator
witnesses still belong to ordinary traversal in the same encounter order.
For `E` leaf entries and `T` reached entries after opening, this performs
`O(E)` content validation and `O(T)` coordinate decoding, with constant
auxiliary space. The opening error and its precedence are unchanged.

Branch entries are 24 bytes each. The positive inclusive minimum RowId (`u64`)
is followed by a positive child page reference (`u64` ID and `u64` birth).
Minimums strictly increase. Child IDs differ from the parent and their births
are at most the parent birth. The branch routes a key to the greatest minimum
at most that key. The consumer verifies the exact child minimum, the enclosing
upper fence when present, the table witness and the height decrement before
using the child. These bounds allow ordered search through one immutable
root. Full graph checks can verify all links and owner compatibility.

A slot search exposes the position of an exact leaf key, or the branch
predecessor position when routing a key. Both use the checked monotone
sequence and perform `O(log(E + 1))` comparisons with constant scratch.
No returned slot establishes any new child or locator authority. The
consumer still checks the corresponding edge and reached entry.

A lookup borrows a reader admitted for one snapshot and reuses one scratch
page. A null root or a key below the root minimum returns a miss. Each visited
edge must meet its exact minimum, exclusive upper fence when present, and
expected height before the next route. The decreasing height bounds lookup
to 33 reads. A reader error propagates without exposing partial state. Record
resolution borrows caller scratch storage, checks the directory location,
loads the expected page incarnation and schema, and returns a borrowed record
only after comparing RowId and version. The reader may modify scratch storage
before a checked rejection. The content of scratch has no visibility authority.

## Invariants and refinement obligations

Encoding checks body capacity before advancing any offset, with record and
entry counts bounded by the 16,320-byte extent and slot fields representable
in `u16`. Decoding checks extents before forming spans or reading entries. A
body view refers to stable immutable page bytes, whose lifetime is kept by the
calling page owner. The canonical definition admits an exact round trip for
role bytes including reserved fields and binds physical incarnations to
logical table and row witnesses. A complete migration additionally needs a
SQL-visible catalog, overflow and index semantics, and committed ownership
and allocation under the same root.

The [native checks](../../../tests/paged_rows_tests.cpp) cover independent byte
construction, round trips, limits, ordering and slot admission, tombstones,
row and segment locations, branch fences and edge admission, identity and
incarnation errors, and malformed role bodies inside correctly sealed
envelopes. The point checks verify bounded reads for a two-level tree and
failure propagation from the supplied reader.
