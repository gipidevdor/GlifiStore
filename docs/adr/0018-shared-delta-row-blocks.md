# ADR 0018: share immutable delta row blocks across snapshots

- Status: accepted
- Date: 2026-11-29
- Requirements: GFS-TX-001, GFS-CONC-PUB-001, GFS-HTAP-001, GFS-PERF-RSS-001
- Prior model: [shared delta rows](../spec/models/delta-row-ownership.md)
- Composition: [transaction publication](../spec/models/engine-concurrency.md),
  [fixed-width point commits](0016-fixed-width-v2-point-update.md)

## Context

Preparing a statement clones the visible catalog. The previous contiguous
representation deep-copied every table's delta rows and their owned values.
Point UPDATE already uses fixed-width v2 patches at commit. Copying unrelated
rows dominated the variable CPU work during staging on the measured fixture.

## Decision

Represent delta rows by a shared directory with blocks of 64 logical rows.
Copying a table seals and shares its directory. Editing a private candidate
detaches a sealed directory and copies the selected block if it is inherited.
The new directory grants write permission to new, exclusively owned blocks.
Read borrows keep their owner alive through SQL traversal or encoding.

The transaction append path prepares all needed allocation before extending the
candidate's logical rows. If that preparation rejects after inserting a write
set entry, remove the newly inserted entry. Consolidation workers borrow the
row blocks and copy cells into separate output columns. Install a consolidated
segment only after all workers finish successfully.

## Consequences

A catalog copy retains the directory per table. The first edit of a shared
delta copies its block references and at most one block for a point update.
The v2 encoder consumes the same row order and value representation during
generic commit. Existing publication, fixed-width patch and recovery paths use
the same logical data. Disk reopen still decodes the full catalog.

Retain native measurements of point staging, ordinary inserts and reads.
Verify shared owners with pinned snapshots, append failures, parallel
consolidation and byte-exact encoding and reopen. The block model bounds local
editing work and leaves aggregate retention across live snapshots open.

## Packed cell storage

The block directory also supports arrays of contiguous cells. It uses 64
slots for narrow rows and limits wider blocks as defined by the delta row
model. Read and edit access borrow a span for one logical row. The decoder
fills private slots directly and keeps checked primary-key cells at stable
addresses. The original catalog, persistence and publication contracts
continue to govern this layout.

The [copy-on-write directory model](../spec/models/delta-row-directory.md)
groups the block references into shared sections. A point edit detaches
only the selected section and group after the root, with edit permissions
packed into fixed-width bitmaps. Each directory retains its own visible row
count.

For `BIGINT NOT NULL` schemas, each block can own contiguous signed
integers. This refinement originally applied to unkeyed tables. The
[delta row model](../spec/models/delta-row-ownership.md) specifies current
schema admission, typed reads and storage refinement.
