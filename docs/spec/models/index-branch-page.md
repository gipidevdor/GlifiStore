# B+Tree branch page routing and split

- Status [I] reviewed implementation
- Requirements GFS-INDEX-PAGES-001 and GFS-PAGER-001 and phase 02 of the [roadmap](../../roadmap.md)
- Composition [slotted leaves](index-leaf-page.md) and the [Foundation pager](../pager-foundation.md)

This internal payload component encodes routing for one level of a future
B+Tree. The production SQL catalog, v2 snapshot and WAL retain their authority.
The Foundation pager can carry the opaque branch payload in bounded tests.

## Owners, states and modes

The caller owns page spans and the submitted ordered separator descriptors.
A checked view borrows an immutable live page. Its indexed separator keys
borrow the same bytes. A write requires exclusive access and cannot overlap
its submitted keys, descriptor storage or another write destination.
The writer checks those exclusions before Applying. Applying
a write ends every view on the previous page. The codec owns no pins, files
or heap-backed state.

The initial view state is `Unverified`. It becomes `Checked` after validating
the requested 4, 8, 16 or 32 KiB extent, metadata, separator keys and canonical
layout. Build and split progress through `Planning` and then `Applying`.
Stable outcomes are a checked encoding or rejection with the prior destination
bytes. Build and split take caller-supplied destination pages. There is no
hidden page allocation or I/O.

## Layout

| Offset | Bytes | Value |
| --- | ---: | --- |
| 0 | 4 | ASCII `GSB1` |
| 4 | 2 | LE separator count |
| 6 | 2 | LE start of the contiguous packed suffix |
| 8 | 8 | LE nonzero leftmost PageId |
| 16 | 12 per slot | LE key offset and length (u16 each), followed by the nonzero LE right PageId |
| after slots | variable | Canonical zero bytes until the packed suffix |
| at packed suffix | variable | Separator keys stored consecutively in ascending order |

Keys use the [leaf's](index-leaf-page.md) unsigned lexicographic order and shared
geometry-dependent key bound. The directory grows toward the suffix. Empty
separator sequences are admitted and route to the leftmost child. A separator
is a lower fence of its right child. Given strictly increasing separators,
lookup chooses the child after the last separator less than or equal to the
probe, or the leftmost child if there is none. A parent can use the first key
of a split leaf, or the promoted key of a split branch. Child allocation,
uniqueness, reachability, acyclicity and consistency with child fence keys
belong to the future tree authority.

## Guarded transitions and failure outcomes

| Input state and event | Guard and outcome |
| --- | --- |
| `Unverified`, open | Supported extent or `invalid_argument`. Validate tag, nonzero child ids, directory extent, dense ascending suffix with valid lengths, strict key ordering and zero gap. Malformed layout gives `corruption`. Bytes stay unchanged. |
| `Checked`, route | Binary-search the ordered separators using upper-bound semantics and return the selected PageId. A probe may be empty. No page mutation. |
| `Checked`, inspect | Borrow indexed key and read right PageId. Caller must supply an ordinal less than the checked separator count and retain immutable page bytes. |
| `Planning`, build | Check extent, nonzero ids, ordered nonempty bounded keys, descriptor count and total payload size. Bad geometry/keys/ids give `invalid_argument`; insufficient capacity gives `limit`. Apply one canonical page after all guards. |
| `Planning`, split | Require equal geometry, independent writable destinations, and at least three ordered separators. Select a promoted separator whose removal leaves at least one separator in each branch and both outputs fit. Minimize the absolute occupancy difference, with ties resolved by the first eligible separator. If no candidate fits, reject with `limit`. |
| `Applying`, split | Write the left page with the submitted leftmost child and all separators preceding the promotion. Write the right page with the promoted separator's right child and all following separators. Return the promoted ordinal in the originally submitted sequence. |

Output overlap with another destination, a key or descriptor storage gives
`invalid_argument` before a write. Applying clears unused
space and encodes fixed-width values only after bounds and fit are known. The
16-bit offsets safely represent the largest admitted extent. The maximum
submitted separator count is bounded by two available output extents plus a
promoted entry. Occupied-byte sums are checked by that bound and the maximum
key width. Split scans a prefix sum once after validating the input. Validation
and serialization require linear work within the admitted page or pair of
pages. Retained checked views route in logarithmic comparisons. Both encoders
use constant scalar auxiliary state. Diagnostic allocation can occur only
before Applying. No operation waits, retries, synchronizes a page or recovers
from loss of a device write.

## Refinement and verification

An exact byte golden checks widths, order, padding and a two-child split
boundary. Independent witnesses compare routing with a linear ordered
reference, test lowest/highest and equal probes, and check all four page
sizes. A deterministic reference split checks promotion and right-child
transfer on variable-width keys. Corrupt or rejected pages retain complete
prior bytes. Compose an encoded branch with two split leaves through actual
pager pins and reopen to check routing and the record oracle.

The [insertion planner](index-insert-planning.md) composes these pages and
prepares recursive split images. Durable root publication, deletion across
levels, page reclamation, coherent SQL index ownership,
transaction atomicity across pages and power-loss durability remain open.

## Bounded tree lookup

The lookup composes checked branch and leaf views. The caller supplies a
root PageId, exact height in pages and a live externally serialized BufferPool.
It also owns the key and ensures pages are retained, readable and immutable for
the lookup. A search admits heights 1 through 16. At each internal level it
pins the current id, opens a checked branch and computes the next id. It
releases that pin before the next level. At the final level it pins and opens a
checked leaf and returns its optional record id. A successful lookup borrows
at most one frame at a time and transfers no pin or page bytes to its caller.
A pool miss can write back a previously dirty unpinned victim under the
existing cache contract.

Zero root or inadmissible height gives `invalid_argument`. An invalid root pin
retains the pool's diagnostic. An invalid child pin for an out-of-range or
unallocated id is corruption. Malformed branch/leaf payloads give corruption.
Busy, failed I/O and poisoned pool outcomes retain their existing error
classes. The first such outcome ends the operation and releases any pin.
The [v2 read adapter](same-extent-page-commit.md#point-lookup-from-a-v2-generation) uses the same routing.
Finite descent rejects a branch cycle at the required leaf boundary because
a page reached repeatedly along a stable path remains a branch. The lookup
validates one path. Split installation, fences on unvisited paths, global
reachability and index completeness remain the caller's obligations.

Verify hits and misses for root leaves and for a split leaf pair under a
branch, using a one-frame pool. Exercise malformed tags, incorrect height,
an unallocated child, a branch cycle, and pool exhaustion from a separate
active pin. Reopen the independent pager before searching the split pair.
