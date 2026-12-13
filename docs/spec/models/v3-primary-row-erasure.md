# V3 primary row erasure

- Status [I] implemented and locally verified for the internal V3 scope.
- Requirement GFS-V3-ROW-OPS-001.
- Evidence [native checks](../../../engineering/evidence/native-v3-row-operations-local-2026-12-07/README.md).
- Decision [ADR 0048](../../adr/0048-v3-sql-cutover.md).
- Composition [V3 row replacement](v3-row-update.md),
  [signed BIGINT index insertion](v3-primary-index-insert.md) and
  [catalog row revision](paged-catalog-row-revision.md).

## Authority and guarded transitions

The caller retains one checked immutable base anchor and its serialized
owner. The private deletion uses a unary BIGINT index binding, exact key,
expected RowId and existing revision. The caller has bound these to the same
table and schema. A disagreement rejects the entire plan before publication.
This refinement uses the existing tombstone and index page encodings.

| State and guard | Action and result |
| --- | --- |
| Admit | Check a healthy positive generation, table, schema, expected row and version. Check all candidate destinations for the next generation, strict tail order, extent and disjointness. Reject invalid placement before traversing the source. |
| Witness directory | Route the expected stable RowId through exact lower fences. Require the exact live row version and verify its original record slot. A stale, absent or tombstoned row returns conflict. Require a row-record location. |
| Witness index | Follow the signed key through the checked index path. Require a matching key and exact RowId. The composing caller also decodes the original row's key cell and checks equality against the requested key. A missing key or changed mapping returns conflict. Reject aliased and off-anchor links before emitting replacements. |
| Stage directory | Copy the affected directory nodes and replace only the admitted leaf entry with a tombstone carrying the successor generation. Keep the same RowId, ordered fences and unchanged sibling links. No replacement row page is needed. |
| Stage index | Remove the matched leaf entry. Replace the changed node with its updated lower fence. Remove an empty leaf. If an interior branch would be a singleton, repair with an adjacent checked sibling at the same height by merging or borrowing a child. Propagate a removed edge up the path. Collapse a singleton root and use a null root for the final key. Preserve the existing minimum branch size and exact lower fences. |
| Stage catalog | Copy the bound table descriptor and affected name path with both successor roots. Advance the table revision. Leave RowId high water unchanged. The primary index may be null after removing its final live row. |
| Publish | Submit all checked page images and the target root set once to the existing V3 WAL under the same writer. Retain the old graphs for existing snapshots. Discard all private images on pre-arm rejection. A post-arm I/O failure inherits the file owner's indeterminate outcome. |

Every changed or borrowed sibling binds the expected role, owner, level,
exact lower fence and inherited exclusive upper fence. Root and child collapse preserve the inherited key
range. Unaffected key-to-RowId mappings remain identical. After a successful
delete the snapshot has the original tombstone identity and no index entry
for it. A later insert does not reuse this RowId. Durable reclamation of
obsolete pages follows its separate ownership model.

## Inline TEXT path copying

A row-backed unary TEXT equality on an inline row can carry the same
stable RowId into publication. The SQL transformer continues to scan and
stage survivors in RowId order under the ordinary work and error contract.
The current root, schema, descriptor and typed lookup must name the exact
row selected for deletion. Inspect the selected index leaf and branch path using
the checked TEXT ordering and inherited fences. Reject out-of-base
references and aliasing among copied pages and retained edges. Preserve
the predecessor's sibling references and key mappings.

The bounded TEXT path admits a root leaf or a leaf with a nonempty
successor, and copies each reached page at the same height. A one-entry
root leaf becomes a null root. A nonroot empty leaf, external key on a
copied page, or a longer replacement fence that exceeds packed capacity
declines this shape. The streamed V3 replacement remains available in
those cases and when the optional TEXT path exhausts its read or placement
allowance. This lets ordinary placement use its admitted reserve credits.
Shape admission issues no persistent writes. The row
tombstone, surviving fences, name path and new descriptor become durable
together under the existing WAL.

For height `H`, the TEXT refinement visits at most `H + 1` index pages
and retains bounded inline key bytes and child coordinates per level.
On a declined attempt, the ordinary successor is prepared after this
bounded path inspection. Verify variable-width first keys, exact byte
equality with embedded zeros, preserved sibling references, corruption
and reservation priority, empty-leaf fallback and root collapse.

## Bounds and verification

For directory height `D` and index height `H`, the operation follows one
directory path and one index path, with at most one sibling repair per index
level. Node fanout is bounded by the fixed page size. Reserve and retain
`O(D + H)` page images plus the affected name path. Carry checked work for
aliased, fragmented and minimally occupied nodes. The alias pass sorts
`E` affected retained physical edge IDs and at most `O(H)` displaced
index IDs, using `O(E log(E + 1) + E log(H + 1))` comparisons.
The composing key proof uses a bounded exact typed row decode. Rejected reservations
perform no I/O beyond the admitted source prefix. The complete publication
performs no scan over unaffected rows or their index entries.

### Point read admission under the SQL writer

The public sparse BIGINT UPDATE and DELETE use the same 65,536-request
point-read budget. The ordinary point reader keeps its caller-selected
budget. The SQL writer budget covers the whole admitted name path and
the chosen table's schema, index and row.

For at most 128 distinct live table names, the sum of omitted siblings
along one checked path plus the adjacent comparisons in the selected
leaf is at most 127. Each omitted sibling contains at least one separate
table. A schema-backed name consumes at most 65 chunks, so adjacent
comparisons take at most 16,510 name-chunk requests. With height at most
32, two inherited fences per non-root node cost at most 8,320 requests.
Binary search does at most one comparison per slot of each routed node,
with at most 160 slots in all, and the query itself is already inline.
That takes at most 10,400 name-chunk requests. A schema with at most
32 columns occupies fewer than 2,200 chunks. A row and its chunked
values occupy fewer than 2,200 requests under the same column cap.
Catalog nodes, descriptor, identity, BIGINT index and row directory add
at most 102 further page requests at the admitted heights. The combined
bound fits the SQL budget. The exact counter rejects an exhausted budget
before its next read, without any write preparation or publication.

The boundary witness uses full-length names that differ in their final
bytes. The ordinary 16,384-request probe stops during name comparisons.
The SQL erase planner finishes finding the same row, publishes one
tombstone and leaves the other catalog names reachable.

Verify a shortened leaf, a merge or draw from an interior sibling, a
collapsed root and a null index. Check earlier snapshot values after a
commit and reopen, exact returned errors for stale/nonmatching rows and
too few destinations, slot and child aliases, and unchanged file state
after a discarded plan.
