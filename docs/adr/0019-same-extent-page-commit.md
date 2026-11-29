# ADR 0019 — Admit same-extent page batches through snapshot v2

- Status accepted
- Requirements GFS-PAGE-WAL-001, GFS-STORAGE-001
- Prior model [same-extent page access and commit](../spec/models/same-extent-page-commit.md)
- Composes with [incremental page WAL](0008-incremental-page-wal.md) and [root synchronization](0017-v2-main-sync-coalescing.md)

## Context

The SQL catalog still uses a complete encoded payload. Future page-backed
components need to read and replace individual page images through the same
recovery authority. The complete-snapshot API requires a caller to assemble
and submit the whole payload even when its extent is unchanged.

## Decision

Expose generation-checked cached page reads and a same-extent batch
submission to SnapshotFile. Validate the entire submitted list and final
padding before arm, discover changed images only among those supplied,
and derive the target CRC from page differences. Use the existing v2
page writer and recovery sequence. Copy the acknowledged logical bytes
into the existing payload cache only after success. Checked index lookup
can consume cached full pages with a caller-supplied root and generation.

## Consequences

Work for a sparse submission covers the supplied images and bounded
checksum suffix transforms. The interface keeps full-page after-images
borrowed for the synchronous call and publishes the same bytes as the
complete encoder. The existing cache still retains the complete payload
and reopen still validates it. Page allocation, variable extents and a
paged SQL catalog remain separate implementation work.
