# ADR 0016: prepare fixed-width point updates through the v2 WAL

- Status: accepted
- Date: 2026-11-29
- Requirements: GFS-PAGE-WAL-001, GFS-STORAGE-001, GFS-TX-001, GFS-TX-TABLE-001
- Model: [Incremental fixed-page redo WAL](../spec/models/incremental-page-wal.md)
- SQL model: [Fixed-width point UPDATE](../spec/models/fixed-width-v2-point-update.md)
- Integration: [Transaction handoff](../spec/models/fixed-width-commit-integration.md)
- Format: [Snapshot container v2](../spec/storage-v2.md)

## Context

The current WAL records full after-images of changed logical pages. Preparing a
whole snapshot for a fixed-width point update incurs a full catalog re-encode,
page comparison and payload checksum. An equal-length change can be computed
from known encoded offsets and expected bytes while emitting the same v2 redo.

## Decision

Add bounded fixed-width patch preparation to the existing snapshot authority.
Require a successor generation and one or two sorted, disjoint eight-byte ranges
inside the cached payload. Check the expected bytes against the current cached
snapshot before any WAL mutation. The existing full-payload methods remain
available for changes that require re-encoding.

Prepare only affected page images and update the full logical CRC32C through
the same-length differential defined in the model. Both preparation methods
use one WAL, data-page, root and retirement write sequence. Publish the modified
cache bytes after retirement succeeds. Recovery verifies the same descriptors
and complete payload CRC32C and replays the same after-images.

For the first SQL slice, use row-only tables with all columns `BIGINT NOT NULL`
and strictly increasing primary keys. The codec derives table coordinates
while encoding or decoding. An eligible equality lookup and one non-key
assignment produce the catalog-generation and cell edits. A merge across a
newer catalog generation uses full encoding because unrelated changes can move
the stored cell offset. All writes pass through the existing commit mutex.

## Consequences

The wire representation and durable boundaries stay those of container v2.
The localized preparation keeps a complete base cache and recovery continues
to reconstruct and validate the full payload. SQL eligibility and benchmark
scope are separate from the storage API's byte-range checks.
Statement staging still clones the candidate catalog. Future page-backed row
ownership and lazy decoding need independent models and evidence.
