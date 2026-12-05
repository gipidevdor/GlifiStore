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
The section and group bitmaps have no persisted fields. Catalog validation,
visible row order, SQL outcomes and encoded bytes refine the original dense
sequence. Generic DELETE and consolidation use the existing row replacement paths.

Verification covers edits on either side of a section boundary, a frozen
partial tail append across a new section, varied historical visible counts,
untouched cell identity and ordered serialization. Compare exact native
allocation volume for pinned point generations and check sequential and
nonsequential lookup costs in the same fixture.
