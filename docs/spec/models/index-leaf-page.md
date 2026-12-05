# Slotted index leaf page

- Status [I] implemented after prior model review
- Requirement GFS-INDEX-PAGES-001
- Authority [storage roadmap](../../roadmap.md), [Foundation pager](../pager-foundation.md), [storage v2](../storage-v2.md)
- Scope Internal page payload component for a future B+Tree. The Foundation pager can carry these bytes in isolated tests. The SQL catalog and its v2 WAL remain the database authority.
- Sources [leaf codec and operations](../../../src/storage/index/leaf_page.cpp), [shared page geometry and key ordering](../../../src/storage/index/page_keys.hpp), [native page tests](../../../tests/page_tests.cpp)

## State and modes

Let `M=(Q,D,Σ,→,Q0,Inv,Out)` follow the [operational model](../operational-model-v1.md).
`Q` includes `Unverified`, `Checked`, `Planning` and `Applying`.
`Q0 = {Unverified}`. Only `Unverified` and `Checked` allow a caller
to observe page bytes. `D` contains one or two complete page spans, an optional
borrowed search or insertion key, a proposed sibling id and the planned split
ordinal. The supported page geometry is 4, 8, 16 or 32 KiB. Two-page operations
require equal geometry and disjoint storage. Empty leaves and the last leaf
are supported. A split uses the second span as disposable output. Rebalancing
takes two existing adjacent leaves and either consolidates them into the left
leaf or redistributes their cells.

All access borrows live spans. Reads require immutable bytes for the lifetime
of the checked view and its returned keys. Writers require exclusive access.
Every modification invalidates existing views and keys on its affected pages.
The incoming insert key must be disjoint from the page buffers it modifies.
The component owns neither the backing file nor any page pins.

## Byte layout

| Offset | Bytes | Meaning |
| --- | ---: | --- |
| 0 | 4 | ASCII `GSL1` |
| 4 | 2 | Little-endian slot count |
| 6 | 2 | Little-endian start offset of packed cells |
| 8 | 8 | Little-endian id of the right sibling, with zero for end |
| 16 | 2 per slot | Little-endian start offset of each cell in logical order |
| after slots | variable | Zero-filled free space |
| at cell start | 2 + 8 + key length | Little-endian nonzero key length and nonzero record id, then uninterpreted key bytes |

Rows are represented by opaque record ids. Keys compare by lexicographic
unsigned byte value, with a proper prefix before longer keys. The caller
provides a key encoding that preserves its intended equality and ordering. SQL
collation, key normalization and ownership of records are outside this step.
Distinct keys can reference the same record id. The shared leaf and branch
key bound is `(page_bytes - 16) / 4 - 12` on admitted geometry. One encoded
entry occupies at most one quarter of the usable bytes. This keeps every leaf
key eligible for later branch separator promotion.

The directory is ordered by strictly increasing key. Its entries describe
adjacent, nonoverlapping cells which cover the page suffix exactly. The first
cell starts at the declared packed start. For an empty leaf, the packed start
is the exact page extent. All geometry fits unsigned 16-bit cell offsets and
lengths. Before making a fixed-width read or writing any cursor, the algorithm
checks its extent or derives it from a checked page or capacity plan.

## Guarded transitions

| From | Event, guard and effects | Outcome and successor |
| --- | --- | --- |
| Unverified | Initialize a writable page of supported size with a caller-provided next id. Clear the page and write the empty header. | `ok` → Checked. Unsupported extent gives `invalid_argument` with bytes unchanged. |
| Unverified | Plan a complete leaf in an exclusively owned output span from a disjoint, strictly ordered entry sequence. Check geometry, borrowing, key and record validity, order and remaining bytes before writing. | `ok` → Checked with canonical bytes and supplied next id. Invalid inputs give `invalid_argument` and excess extent gives `limit`. Rejection leaves the destination unchanged. |
| Unverified | Validate extent, tag, directory bounds, cells, unsigned key ordering and free-space zeroes. | Checked view or `corruption` with bytes unchanged. Unsupported extent gives `invalid_argument`. |
| Checked | Binary lower-bound on a key and optional exact-key lookup. A checked view also permits indexed entry borrows with an in-range ordinal precondition. | Ordinal or optional record id, no page mutation. |
| Unverified | Insert into a validated page. Admit nonempty disjoint key within the shared bound and nonzero id. Reject existing equal key, then check total cell and slot extent. Shift the private prefix and affected directory entries to install the ordered cell and update the header. | `ok` → Checked. Duplicate gives `constraint`, oversized keys and insufficient space give `limit`. Bad arguments or malformed page preserve every byte. |
| Unverified | Erase in a validated page. Locate the key, shift the prefix and affected slots if found, clear the reclaimed gap, and update the header. | `ok(found)` → Checked. A missing key keeps the exact prior bytes. Validation failures preserve every byte. |
| Unverified | Insert and split. Validate the left leaf and require a nonzero new right id which differs from the old successor. Check both spans' geometry/disjointness and insertion arguments. Plan the sorted sequence including the new entry. Find a split into two nonempty representable pages. | `limit` if no split fits. All planning errors preserve both spans. On success, assign the left successor to the new right id and the right successor to the old successor. The first right key supplies the parent separator. |
| Unverified | Rebalance. Validate both leaves and require the left successor to match the nonzero right id, the right successor to differ from that id, and both key sets in strict left-to-right order. Combine entries in key order. | If they fit in one page, install the combined cells and the former right successor in the left page, and clear the right page to an empty terminal leaf. Otherwise choose a split and retain both links. Geometry, adjacency and corruption errors preserve both spans. |

Planning considers only the two leaves and the optional proposed entry. A cut
minimizes the absolute difference in occupied cell-plus-slot bytes, subject to
both fitting; ties choose the first feasible ordinal among equal minima.
Two-page operations assemble two private leaf images before copying either one
back. Applying uses bounded nonthrowing byte operations. This strong in-memory
boundary assumes serialized exclusive access and says nothing about interruption
or durability across two physical writes. A merged right frame remains allocated
until its owner unlinks references, invalidates pins and deallocates it.

## Invariants and composition

| Invariant | Predicate and boundary | Refinement obligation |
| --- | --- | --- |
| LEAF-01 | Checked pages have one canonical layout for their logical ordered entries and next id. Slot and cell offsets stay within the admitted geometry. | Exact byte golden, duplicate/overlap/reversal rejection, checked directory and length boundaries. |
| LEAF-02 | Successful insert/erase adds or removes only its intended key/value. Errors preserve the complete input page. | Check binary search against an ordered oracle, position at every edge, exact-fit and full-page rejection. |
| LEAF-03 | Successful split or rebalance preserves the ordered union, plus the proposed key for split, across new left/right ranges. | Compare by encoded occupied sizes, force deterministic ties and reject impossible cuts without modifying either span. |
| LEAF-04 | Links move only according to the split/merge table. | Page ids are supplied by a caller that checks allocation, distinctness from the left page id, global acyclicity and parent separator updates. |

## Progress and verification scope

Validation is linear in the page extent. Lookup on a retained checked view
has logarithmic comparisons in the slot count. Single-leaf writes use one
linear page validation, bounded movement, and constant auxiliary storage.
Whole-leaf encoding uses one entry admission traversal and one output write,
including the zero-filled free space. For output extent `P` and admitted key
bytes `K`, work is `O(P + K)` and auxiliary space is constant. The encoder
borrows stable entries and keys throughout the synchronous call. The write
phase starts only after every entry and the full extent have been admitted,
and produces the same bytes as incremental insertion into an initialized leaf
with the same successor.
Two-leaf planning and output each use linear work and fixed scratch bounded
by two maximum-size pages. There is no wait, background operation, retry or
native I/O in the component. Result error diagnostics can allocate. These
failures occur before Applying. The caller owns publication and any recovery.

### Ordered key comparison and binary routing refinement

In state `Checked`, the routing interval starts with the complete admitted
directory. Each step probes an in-range middle ordinal and partitions the
interval. The leaf discards entries whose keys are strictly below the probe.
The branch discards entries whose keys are at or below the probe and selects
the child on the left of the resulting separator ordinal. Equal separators
therefore continue to select their right child. Moving the interval bounds
through conditional selection preserves these comparisons and the terminating
empty interval. The choice depends only on the compare result. Exact leaf
lookup checks its resulting ordinal before loading the cell, then keeps the
record id engaged only when the keys compare equal.

For two keys of the same width of two or eight bytes, unsigned big-endian
integer comparison gives the same relation as unsigned lexicographic byte
order. The conversion reads exactly those bytes, requires no
alignment and inspects no bytes past either borrowed key. Other sizes keep
the general comparison, including empty arguments, mixed lengths and proper
prefixes. This changes neither the page encoding nor the permitted input
spans. Compare admission and routing with an independent ordering oracle
and with the previous implementation on retained checked views.

Native tests cover all admitted geometries, truncation and malformed
metadata, strict unsigned ordering, reference-model insertion and erasure,
empty-source split rejection, maximum-width separators, variable-byte split
balance, redistribution/merge link changes, page reopening through the
independent pager and exact rejection snapshots.
[Branch routing and bounded lookup](index-branch-page.md) compose with this
payload. Recursive tree mutations, SQL index selection, online maintenance,
atomic persistence, crash recovery and page reclamation remain open.
