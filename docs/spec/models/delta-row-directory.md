# Copy-on-write delta row directory

- Status [I] implemented after prior review
- Requirements GFS-TX-001, GFS-CONC-PUB-001, GFS-HTAP-001 and GFS-PERF-RSS-001
- Authorities [shared rows](delta-row-ownership.md) and [operational models](../operational-model-v1.md)

The delta has states `Empty`, `Editable`, `Frozen` and `Preparing`.
Memory, file and parallel modes share the same private representation. A
directory holds the row geometry and visible row count. The visible ordinals
form the dense prefix from zero to that count. A bounded deletion map may
translate them to physical ordinals before indexing a block. Dividing the block ordinal
locates a group of 32 blocks and a section of eight groups. The directory
owns a vector of section references. A section and a group each hold their
child owners and a fixed-width bitmap of editable attachments.

| State and guard | Transition and outcome |
| --- | --- |
| `Empty`, reserve or first append | Prepare a directory of known width. Reservation can allocate section references. Append prepares the needed sections, groups and blocks. |
| `Editable` or `Frozen`, copy owner | Share and permanently freeze the directory. Copying allocates no directory metadata and keeps the visible row count. |
| `Frozen`, edit or append | Prepare a new directory with inherited section references. The inherited attachments have no write permission. |
| `Preparing`, a selected section or group is inherited | Allocate a private copy of that node with inherited children marked read-only. Reuse an editable attachment under a private ancestor. |
| `Preparing`, edit | Clone the touched block if inherited. After preparation succeeds, attach the prepared path and expose the existing mutable row span. |
| `Preparing`, point DELETE | Prepare at most one block and a bounded immutable ordinal map. Preserve other blocks and survivor order. See the [primary-key DELETE model](primary-key-delete.md). |
| `Preparing`, append | Prepare any inherited tail path, new section and group nodes, and row blocks. Reserve directory reference capacity. After all allocations succeed, attach the nodes, move the detached rows, and increase only this owner's visible count. |
| `Preparing`, allocation or admission failure | Discard staged owners and preserve the logical rows and detached input. |
| Any live state, read | Resolve a visible ordinal through the retained directory and borrow the corresponding cells. |
| Any live state, clear or destroy | Release the root owner. Other owners retain their paths and visible counts. |

A mutation has an editable path from its private root to the selected block.
A newly copied section or group shares all existing child owners with no
editable bits set. Installing a private child grants only that attachment's
bit. Releasing another owner cannot restore an attachment's write permission.
The enclosing publication and owner-transfer rules synchronize access. The
monotone freeze flag only forbids edits to a shared directory.

Point edits detach at most one section, one group and one block after the
root. For `R` live rows, `B` rows per block and `G ≤ B` retained gaps, the
directory holds `ceil((R + G) / B)` blocks, grouped by 32 and sectioned by
eight groups. Physical lookup has constant depth. The gap search resolves a
visible row and the next gap boundary together. A typed block borrow ends
before that logical boundary even if more physical cells remain in the block.
When no deletions precede the row and its next gap is inline, the borrow
requires no search. Native point deletion installs logical gaps without
detaching cell storage. The decoder owns its
directory exclusively and retains existing cell addresses through appends.
The directory and retained key order use the same
[gap boundary law](memory-primary-key-lookup.md#bounded-deletion-coordinates).
Their coordinate spaces remain distinct. The directory uses encounter order,
and the key-order projection uses the sorted permutation. The empty and
inline directory cases keep their constant-time path.
The section and group bitmaps have no persisted fields. Catalog validation,
visible row order, SQL outcomes and encoded bytes refine the original dense
sequence. Generic DELETE and consolidation use the existing row replacement paths.

## Point edit refinement

Let `V(D)` be the visible row sequence obtained by reading a directory
`D` in visible ordinal order. At a checked hit, split that sequence into
`prefix ++ [old] ++ suffix`. A prepared UPDATE has the abstract result
`prefix ++ [edited] ++ suffix`, where each targeted column in `edited`
has its admitted replacement value and every other column retains its value
from `old`. The assignment evaluations use the original row in statement
order. A prepared DELETE has the abstract result `prefix ++ suffix`. The
deletion map supplies that survivor order even when packed cells remain at
their original physical positions.

Private in-place edits, complete inherited-block copies and selective boxed
copies refine these equations. In a selective copy, unselected cells retain
their values and omitted cells in the edited row become NULL inside the
private edit. An UPDATE fills every omitted cell from its admitted staged
owner. A DELETE masks the edited physical row as it installs the deletion
map. A pinned predecessor retains its original `V(D)`. Borrows follow
the lifetime of their checked owner and end at its declared edit boundary.
The replacement and deletion models specify the
[UPDATE checks](memory-point-update-transactions.md) and
[DELETE checks](primary-key-delete.md) before installation.

Allocation and admission complete before a private row edit becomes
observable. A failed preparation preserves the visible sequence, admitted
staged values and predecessor observations under the component's error
contract. Installation changes the transaction-private owner. Durable
visibility follows the enclosing commit transition. The
[catalog oracles](../../../tests/catalog_tests.cpp) check pinned owners,
the exact logical survivor order and allocation failure while cloning
retained boxed cells. These witnesses exercise the equations at concrete owner
boundaries.

## Page-backed packed append groups

An editable packed directory has a private, monotone block slot cursor.
Past the first 32 block ordinals, when 16 blocks of the directory's
fixed geometry require at least 32 KiB, try one native anonymous mapping for
the next 16 blocks. A failed mapping uses the ordinary allocator. Mixed
layouts, narrow packed blocks, the initial prefix, and ordinary point
detaches retain ordinary storage. Native block append and private catalog
decode use the same guarded slot preparation.

| State and guard | Transition and outcome |
| --- | --- |
| `Preparing`, mapped slot is available | Borrow the next unassigned extent and give the prepared block a shared owner. Write only that slot, either initializing it or using the existing full-overwrite contract. |
| `Preparing`, slot cursor is exhausted | Try the bounded mapping. A refused map selects the ordinary allocator for the next 16 blocks in this cursor. |
| `Preparing`, append attaches successfully | Advance the real cursor only after every allocation and child attachment succeeds. Existing cells retain their addresses and ownership bits. |
| `Preparing`, allocation fails | Discard the private cursor copy and staged block owners. Existing slots are unchanged. Any abandoned unassigned slots will be initialized or fully overwritten before reuse. |
| `Frozen`, detach | Start a new empty cursor in the private directory. Inherit block owners and editable bits according to the existing COW model. Point detachment copies the checked block into independent ordinary storage. |
| Last owner releases a mapping | Release the anonymous extent through the platform owner. A pinned directory, copied child owner or live borrow keeps the mapping alive. |

An ordinary packed block takes its array by converting and moving its unique
owner. A mapped block moves its shared mapping owner alongside its slot address.
Construction keeps both ownership paths intact, with array deletion reserved
for ordinary storage and mapping release governed by its last shared owner.

Mapping ownership does not confer write permission. The directory's private
cursor can grant only unassigned slots. Every accessible block retains its
mapping independently. No mapped byte supplies a persisted object or changes
the tagged encoding, logical row count, or validated key witnesses. The
cursor's only persistent effect is private memory ownership, and its update
does not allocate. The allocator failure boundary and reference validity are
the same as for an ordinary block.

For `D` appended blocks with fixed cell capacity `C`, preparation continues
to take `O(D C)` time with `O(D)` staged block owners. After the ordinary
prefix, every complete mapping serves 16 blocks. A mapping reserves a 64 KiB
typed extent and assigns at most `16 C * sizeof(BIGINT)` bytes of it. It does
not initialize unused slots. One pinned block can retain the entire extent.
The active cursor keeps at most one partially assigned extent. Detachment
copies at most one block for a point edit. Mixed and small operations retain
the original word allocation geometry. Verify shape boundaries, a failure
near a newly mapped group, a pinned older owner across mutation and
consolidation, exact reopen bytes and reclaiming large arrays after live
references end. Compare fresh-process RSS for packed durable loads,
consolidation and same-process reopen, with narrow and small controls.
Allocator-zone counters exclude mapped bytes and cannot estimate the
complete owned cell payload.

Verification covers edits on either side of a section boundary, a frozen
partial tail append across a new section, varied historical visible counts,
untouched cell identity and ordered serialization. Compare exact native
allocation volume for pinned point generations and check sequential and
nonsequential lookup costs in the same fixture.
