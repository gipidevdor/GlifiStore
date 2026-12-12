# V3 catalog graph reader [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0030](../../adr/0030-v3-typed-pages.md) · [V3 storage](../storage-v3.md) · [Final integration](../final-htap-integration.md)

## States and modes

`Q = {Input, Catalog, Table, Directory, Row, Index, Complete, Rejected}`.
The caller supplies one admitted immutable anchor, its root set and checked
page reads. The file adapter borrows one open owner and does not change the
behavior of root-only file open. The caller serializes access, retains the
snapshot through the last callback and keeps callbacks from changing it.
The [catalog identity checkpoint](v3-catalog-identity.md) binds the name
root and durable TableId counter. An empty initial generation has a known
counter of zero. Every nonnull catalog root must carry the checkpoint.
The verification mode visits checked catalog authorities in exact name order
and each table's live records in strictly increasing RowId order. Optional
primary-key proofs are enabled by default for a complete graph witness.

The traversal counts each requested page read before invoking the reader.
It checks physical extent, role admission and birth against its anchor at
every read. Table identity uniqueness has an explicit caller-supplied count
limit. Schema and row decoders have independent caller-supplied byte budgets.
Each tree keeps at most one page per admitted depth, allocated lazily and
reused across subtrees. Catalog and directory paths can coexist. Directory
and primary-index enumeration run sequentially within a table. A point key
proof can run while the row-directory path stays borrowed. The traversal
retains at most one schema, one materialized row and one checked row page
for repeated slots of the same physical incarnation. It accumulates no
materialized rows or whole catalog. Key decoding uses the corresponding
checked catalog and primary-index comparison contracts.

## Guarded transitions

- `Input → Catalog` requires a consistent anchor and root set, valid read
  callback, and an admitted catalog root. A null catalog ends an empty walk.
- Every catalog, directory and index child binds the expected role, owner,
  incarnation, exact lower fence, inherited exclusive upper fence and
  one-step height decrease. Keys are checked across complete visited nodes.
  Recursion is bounded by the codec height and the independent read budget.
- `Catalog → Table` requires a distinct stable TableId and exact descriptor,
  schema version and name bytes. An overflow name in a leaf binds that
  table's schema. The persisted catalog counter bounds the table identity.
  Logical table revision and row high water bound the
  records exposed through this descriptor.
- `Table → Directory → Row` visits every directory entry. Tombstones count
  without producing a live row. A live row's table, schema, identity, version
  and slot must agree with the checked row page. Typed text and row-stream
  overflow bind to the same snapshot with exact owner, extent and chunk
  ordinals. Requested ROW, COLUMN and HYBRID intents are preserved by this
  reader for row-backed images. A segment manifest or segment-row location
  yields `unsupported` until the checked column owner has a reader.
- In primary-key proof mode, every live row must locate its exact RowId
  through the primary index under the admitted typed key comparator. A full
  index walk verifies every edge and counts all leaf entries. Equality of
  those counts, together with the per-row proofs, rules out missing keys,
  extra keys and incorrect indexed row identities. A table with no primary
  key has no index root. Empty keyed tables have no index entries.
  Graph verification with key proofs rejects a composite declaration since
  it needs an owning SQL comparator. A traversal that omits key proofs can
  visit the checked typed rows of a composite-key table.
- `Table → Catalog` returns to the next catalog entry after all requested
  proofs and the table completion callback succeed. `Catalog → Complete`
  follows the last table and returns complete traversal counts.

## Outcomes and scope

Invalid caller admission returns `invalid_argument`. Contradictory stored
references, logical witnesses and proofs return `corruption`. Budget and
allocation rejection return `limit`. Callback errors propagate. Visitors
borrow ordered values for their invocation only and can observe a prefix
before a later rejection. A metadata-only scan validates catalog names,
descriptors and schemas without traversing row or index subtrees.

This verifies the reachable row-backed catalog, typed values and optional
index agreement. Allocation closure, retirement lists, unreachable pages
and column owners have independent verification obligations. The standalone
graph visitor grants no publication authority. [SQL catalog recovery](v3-sql-catalog-recovery.md)
uses the same checked graph, retains one private catalog and verifies unary
keys by resolving each index leaf's RowId in that owner. It validates composite
keys with the ordinary SQL comparator before publication.

## Refinement obligations

Native fixtures require canonical persisted branch and leaf geometry across
catalog, directory and key trees, stable observed order, exact typed row and
overflow bytes, sparse identities, tombstones and all three requested
layouts in the row-backed profile. Exercise DB/version mismatch, corrupt
fences and counts, duplicate table identities, missing or surplus keys,
page/schema/row budgets, unsupported segment ownership and visitor failure.
The [native checks](../../../tests/paged_catalog_reader_tests.cpp) cover the
reachable graph under an in-memory page callback and after file reopen.
