# ADR 0014: transfer owned snapshot input into the storage cache

- Status: accepted
- Date: 2026-11-29
- Requirements: GFS-PAGE-WAL-001, GFS-STORAGE-001
- Model: [Incremental fixed-page redo WAL](../spec/models/incremental-page-wal.md)
- Format: [Snapshot container v2](../spec/storage-v2.md)

## Context

The SQL catalog encoder produces an owned byte vector during commit. The
borrowed storage entry point copies that vector so the file can retain a cached
snapshot after acknowledgement. Shared-page comparison also builds two padded
images per page even when the logical bytes can be compared in place.
The SQL reopen path decodes a copy of the storage cache while the freshly
opened file remains exclusively owned by its database factory.

## Decision

Keep the borrowed `SnapshotFile::commit` entry point and add `commit_owned`
for an exclusive `Snapshot` rvalue. The owner remains live for the synchronous
call. Both entry points validate the same bounds and successor generation,
then use the same v2 write path. The SQL commit authority supplies its encoded
vector through the owned entry point. Storage moves the vector into its cache
after successful WAL retirement. Every error leaves the caller's owned
snapshot intact.

Compare shared page bytes using their logical spans. Any excess logical bytes
must be zero for the two canonical padded images to match. New logical pages
always produce frames. Main writes use full logical spans directly and fill the
last partial image to its full page size before writing it.

During SQL reopen, permit the database factory to borrow the cached snapshot
from its unpublished storage owner for synchronous decoding. The decoder owns
the decoded catalog. The borrow ends before file ownership transfers into the
database state. Raw storage callers retain the public owning read.

The v2 encoding, native write and synchronization order, acknowledgement,
poisoning and recovery follow ADR 0008 and the existing WAL model. The merged
catalog remains under the existing serialized SQL commit authority.
