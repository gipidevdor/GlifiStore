# Shared delta-row ownership

- Status: implemented
- Requirements: GFS-TX-001, GFS-CONC-PUB-001, GFS-HTAP-001, GFS-PERF-RSS-001
- Decision: [ADR 0018](../../adr/0018-shared-delta-row-blocks.md)
- Composition: [engine and concurrency](engine-concurrency.md), [private row mutations](borrowed-select-input.md), [transaction append](transaction-append.md), [fixed-width commit integration](fixed-width-commit-integration.md), [snapshot v2](../storage-v2.md)

Each table's delta owns a shared directory of logical row blocks. A block
contains space for 64 rows. The directory records the logical
row count. Empty deltas can omit the directory. Active rows occupy a dense
prefix, so dividing a row ordinal by the block width locates its block and
the remainder locates its row within the block. Block and directory boundaries
are memory ownership details. The catalog encoder sees the same logical row
sequence, types and extent as the earlier contiguous representation.

Published catalog owners expose immutable tables. A private candidate can
acquire a shared directory by copying its table. Only its serialized owner
can request mutation. Extension and indexed edits detach shared state before
changing it. A table copy permanently freezes the shared directory with an
atomic marker and shares its row values. An indexed edit copies at most the
directory of block references and the single block containing the row. Later
edits can reuse the detached directory. Untouched blocks retain their owners, even
when their rows hold TEXT or other owning values.

| Transition | Guard, effect and outcome |
| --- | --- |
| published → private candidate | Copy the table, freeze and share its directory. Retain the published owner according to the transaction snapshot contract. |
| owner → borrowed read | Borrow the live owner's logical range or one row in bounds. Resolve ordinals in constant time. Release row and range borrows before mutating that owner. |
| private candidate → detached row | For an in-bounds edit, prepare any needed private directory and block. Publish the detached storage within the candidate only after allocation and copying succeed. Return the private row for the synchronous edit. |
| private candidate → extended delta | Admit the resulting row count and prepare any required private directory, partial tail copy, and additional blocks. Once preparation succeeds, move the detached rows into their slots, then increase the logical count. Append consumes row values on success. Logical rows and detached input remain intact if preparation fails. |
| private candidate → replaced delta | Construct the replacement from detached rows, then move its ownership into place. A clear releases the candidate's directory. Earlier owners keep their rows. |
| private candidate → published | Existing statement and commit checks publish one immutable table owner. Clear transient mutation borrows before handing off that owner. |

A serialized private owner cannot be copied or otherwise accessed while
it holds a mutable row reference. Different owners can share a directory
or block concurrently while it is immutable. A fresh directory is editable.
When a frozen directory is detached, every inherited slot in the new directory
is marked read-only. An edit of an inherited slot requires a block copy. Slots
with newly allocated or copied blocks permit private row mutation until sharing
freezes the directory. Frozen directories and inherited slots never become
editable when other owners release them. Reference counts only retain lifetimes.
The monotone atomic marker does not synchronize row reads and writes across
owners. Snapshot publication and the enclosing owner-transfer contract supply
that ordering. Every live access requires a retained catalog or container
owner, or a borrow from one. Parallel readers traverse stable owners.

The executor may hold a pointer to the live delta object across serialized
edits and resolve a fresh ordinal on each access. Row references and views
into the editable owner end before the edit. Consolidation workers borrow
immutable delta rows and construct independent output columns before the
candidate releases its delta.

The enclosing engine admits row, cell and encoded size bounds before publishing
any mutation. Block allocation preserves the logical append on
allocation failure. The engine prepares the written-table entry before
appending. It removes an entry newly installed for this statement if append
throws. Successful append changes the encoded extent and clears stale point
metadata after the no-throw row moves. A reservation changes only unobservable
private directory capacity and does not create row blocks. Capacity grows
geometrically where needed, so steady appends do not recopy the directory
after every block. Blocks have no disk addresses or serialized fields. Fault
ordering, catalog generation, statement diagnostics and the single commit
authority retain the enclosing contracts.

Verify dense logical ordering across block edges, ownership sharing of
untouched rows, selective row detachment, append to a shared partial tail,
permanent freezing after a copy drops ownership, and lifetime after a candidate
drops or replaces its directory. Use production entry points for pinned readers,
read-your-writes, failed statements, staged appends, consolidated base and delta,
and byte-exact v2 encoding and reopen.
Run the concurrent checks with native TSan and separately run ASan/UBSan.
Compare point staging and bulk insert with the matching native baseline.
