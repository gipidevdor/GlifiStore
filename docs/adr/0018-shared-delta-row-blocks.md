# ADR 0018: share immutable delta row blocks across snapshots

- Status: accepted
- Date: 2026-11-29
- Requirements: GFS-TX-001, GFS-CONC-PUB-001, GFS-HTAP-001, GFS-PERF-RSS-001
- Prior model: [shared delta rows](../spec/models/delta-row-ownership.md)
- Composition: [transaction publication](../spec/models/engine-concurrency.md),
  [V3 SQL publication](../spec/models/v3-public-sql-publication.md)

## Context

Before this decision, copying a catalog for statement preparation deep-copied
every table's delta rows and their owned values. On the measured fixture,
copying unrelated rows dominated the variable CPU work during staging.

## Decision

Represent delta rows in a shared directory with up to 64 rows per block.
Copying a table freezes and shares its directory. An edit detaches shared
nodes on the path to the selected block and copies that block when it is
inherited. A private path grants write permission to its exclusively owned
block. Retain the checked owner for the duration of a SQL or encoding borrow.

The transaction append path prepares all needed allocation before extending the
candidate's logical rows. If that preparation rejects after inserting a write
set entry, remove the newly inserted entry. Consolidation workers borrow the
row blocks and copy cells into separate output columns. Install a consolidated
segment only after all workers finish successfully.

## Consequences

A catalog copy retains the directory per table. A point edit of an inherited
row copies the root directory of section references and at most one section,
group and block. Other blocks retain their owners.

V3 publication consumes the logical row sequence and typed values, then
persists checked page images under the file commit authority. Reopen rebuilds
the SQL catalog from the admitted V3 root, including the consolidated prefix
where present. Block geometry and edit permissions are private memory metadata.
[V3 storage](../spec/storage-v3.md) · [V3 SQL recovery](../spec/models/v3-sql-catalog-recovery.md)

Retain native measurements of point staging, ordinary inserts and reads.
Verify shared owners with pinned snapshots, append failures, parallel
consolidation, canonical V3 bytes and exact typed values after reopen.
The block model bounds local
editing work and leaves aggregate retention across live snapshots open.

## Packed cell storage

Each block owns a contiguous cell array. Narrow rows use 64 slots. Wider
rows use the largest power of two up to 64 that fits within 512 cells, with
one slot for a row wider than 512 cells. Read and edit access borrow one
logical row under the retained owner. Recovery fills private slots directly
and keeps already-filled cells at stable addresses while appending.

The [copy-on-write directory model](../spec/models/delta-row-directory.md)
groups the block references into shared sections. A point edit detaches
only the selected section and group after the root, with edit permissions
packed into fixed-width bitmaps. Each directory retains its own visible row
count.

Schemas consisting entirely of `BIGINT NOT NULL` columns can use contiguous
signed cells, including schemas with an admitted primary key. The
[delta row model](../spec/models/delta-row-ownership.md) specifies schema
admission, typed reads and storage refinement.
