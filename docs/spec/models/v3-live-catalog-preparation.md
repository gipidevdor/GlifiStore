# V3 catalog admission and publication preparation

- Status [I] implemented and locally verified for the internal V3 scope.
- Requirement GFS-V3-CATALOG-ADMISSION-001.
- Evidence [native checks](../../../engineering/evidence/native-v3-catalog-admission-local-2026-12-07/README.md).
- Decision [ADR 0048](../../adr/0048-v3-sql-cutover.md).
- Composition [V3 file](v3-file-foundation.md), [schema stream](v3-schema-stream.md),
  [catalog identity](v3-catalog-identity.md) and [operational model](../operational-model-v1.md).

## Authority and guarded transitions

The future SQL database owner exclusively owns one healthy V3 file under the
writer authority. The caller serializes access to the file while opening,
reading a root, staging a candidate or publishing it. A plan includes the
admitted base anchor, complete ordered after-images and target anchor. It
borrows stable table values only during preparation. It owns every returned
after-image. Discarding a private plan performs no file I/O.

The retired offline conversion profile held source locks, copied and
recovered an old main/WAL pair, verified a staged target and installed it
by name. Its authorization and cleanup transitions belong to historical
source. The remaining V3 writer prepares native page images against an
already admitted V3 owner. Existing-file admission uses the ordinary file
decoder and returns `corruption` on a wrong envelope before opening its WAL.

The identity checkpoint is the only catalog root role. A null catalog has
issued no table identities. Nonempty catalogs carry an explicit checked
high water. A direct name-tree root is rejected as corrupt before visiting
any table. It supplies no witness for stable TableId allocation.

| State and guard | Transition and outcome |
| --- | --- |
| File admission | Open an existing path and validate the native anchors before opening or changing the WAL. Only a definitely absent main may select creation. A competing creator receives a checked contention or namespace rejection. Reuse the exclusive, non-clobbering V3 installation protocol. A fresh identity is nonzero and belongs to the new file. |
| Existing file or WAL invalid | Propagate the original checked failure. Existing non-V3 or locked files never authorize creation. Recovery and indeterminate results follow the existing V3 file protocol. |
| Schema encode | An empty tuple ordinal list selects the existing schema bytes. Admit an ordered tuple of 2 through the column count when members are distinct, in range, nonnullable and coexist with no unary key flag. Encode the tuple bit at bit 31 of the little-endian column count. After the last column, write a little-endian 16-bit member count followed by 16-bit ordinals in declared key order. All bytes count toward the schema budget. |
| Schema decode | Decode the column count with the tuple bit removed. Before allocating ordinals, require the exact trailer extent and the admitted member count. Validate the same member predicate before exposing the schema. Truncated, trailing or invalid metadata returns `corruption`. Old tuple-free schema bytes retain their interpretation. Earlier readers reject the new schema bit. Tuple metadata does not attest a physical tuple index. |
| Plan catalog additions | Match the healthy file and its current catalog identity root. Validate existing names, descriptors and schemas without reading their row and index subtrees. Resolve duplicate names before writing any table pages. Allocate new TableIds consecutively above the checked high water in name order. Use the native typed row packing on privately owned additions. Check page, WAL, generation, schema and extent arithmetic before admission. |
| Compose target | Emit new schema, record, directory, unary index and descriptor pages and the new checked catalog name/identity and root-set pages. Existing table descriptors and their reachable row and index pages retain their identities. Build only the changed paths or one bounded name tree for the admitted additions. The typed row profile checks the supported key and layout modes before emitting images. |
| Publish | Check base anchor equality again under the same exclusive owner and submit the ordered target once to the existing V3 WAL. On success the new root is durable and queryable. Pre-arm rejection preserves the committed state. A returned post-arm failure inherits the V3 `indeterminate` outcome and requires a reopen. No pending SQL state may be published before acknowledged commit. |
| Bind an indexed row read | Use one checked anchor/RootSet pair and a synchronous borrowed reader. Validate each reached reference against that anchor and charge the read before I/O, including cache hits and overflow comparisons. Resolve the name, table identity and schema in that order. The caller supplies an already typed unary key. A missing table returns an execution error. An unsupported key or segment layout returns a checked outcome. |
| Resolve a row | Follow the typed primary index. A miss returns an absent row without touching the row directory. A hit must name a live RowId in the bound table and a record with its exact slot, version and schema. Decode the typed row and compare the selected key to the requested key. A disagreement returns `corruption` with no published partial result. |

The directory path preserves row order and typed values for all tables it
emits. A directory row and its borrowed record page must agree on checked
table identity, schema, RowId and version. For a unary index hit, comparison
of the returned key with the checked row is the final equality witness.
Metadata admission precedes using ordinals. If a reader reports an I/O or
validation failure, the result owns no partial row.

## Work and retention

Schema effort is linear in encoded bytes and tuple width plus existing
bounded column-name comparisons. Tuple uniqueness uses a bit for each
admitted column. Only the exact checked count is allocated.

Table creation necessarily reads the new cells, writes the new pages and
verifies their key domain. Ordered input can avoid sorting when verified.
General typed key ordering uses the existing checked comparator and bounded
sort, including the cost of compared TEXT bytes. The table-count and schema
limits bound metadata ownership. A rebuild of the name tree is linear in
ordered catalog entries and emitted bytes after merging two checked ordered
name sequences. Existing table records, row directories and index subtrees
are borrowed by reference. Planning retains up to the admitted ordered page
images. WAL and file extent checks bound all admitted images, including the
root. The existing V3 file protocol bounds I/O and phase ordering.

A point read visits the catalog, index and row-directory paths, the bound
schema and the selected record with its overflow. It never traverses an
unrelated row. For `P` charged page visits, physical reads are at most
`P * 16 KiB`. The cost of validation includes each reached node's packed
cells and key bytes. Separate byte caps bound the decoded schema and row
owners. A file-backed call holds at most one cache pin at a time and
releases it before another traversal or return. A callback caller retains
the exact checkpoint for the duration. An index miss proves absence
from the admitted index and makes no assertion about unvisited pages.

This append-only profile has no reclamation claim. It does not change the
resident SQL engine, its statement limits or its default persistence. A
durable tuple index and an integrated segment reader have separate
refinement obligations. Exercise exact schema/trailer bytes, malformed
ordinals and earlier extents, duplicate catalog names, absent and existing
file admission, catalog identity preservation and typed V3 values after
commit and reopen.
