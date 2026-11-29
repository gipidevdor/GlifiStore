# ADR 0017: coalesce the data and first-root synchronization

- Status: implemented
- Date: 2026-11-29
- Requirements: GFS-STORAGE-001, GFS-PAGE-WAL-001, GFS-FAULT-001
- Prior contract: [incremental page WAL model](../spec/models/incremental-page-wal.md#main-sync-coalescing-i)
- Verification: [coalesced main synchronization](../spec/models/incremental-page-wal-verification.md#coalesced-main-synchronization-i)
- Wire contract: [snapshot container v2](../spec/storage-v2.md)
- Amends: [ADR 0008](0008-incremental-page-wal.md) main-file publication order

## Context

A normal v2 commit requests five file synchronizations. The main data sync
occurs while the complete synchronized WAL already retains all affected page
images. Recovery can reconstruct the target when a valid target root survives
with incomplete main application. This permits sharing the first root's sync
with the preceding data writes.

## Decision

Retain the synchronized WAL. Write the changed pages and the first target root,
then request one main-file sync covering both. When the two prior roots match
the selected descriptor, the first slot is `target_generation % 2`. When only
one slot matches the selected descriptor, write its peer first and preserve the
selected slot through the shared sync. Write and sync the remaining root only
after the shared sync succeeds. Finally truncate and synchronize the WAL.
Commit and recovery use the same main publication sequence. While reopening,
a readable complete WAL may have been interrupted before its original sync.
After reconstruction validates every target byte, request a WAL sync before
writing main. Failure returns no owner and leaves main untouched. Poison,
borrow, and acknowledgement boundaries continue to use the existing authority.

A failure before the shared sync succeeds preserves an untouched root that
matches the WAL base or target descriptor. A visible first target root needs
the retained WAL if some data writes are missing or partial. Successful shared
sync makes a target root and the corresponding data durable under the model's
sync semantics. This root remains available while the second root is written.
Successful peer sync permits WAL retirement. Recovery still validates both the
retained transaction and reconstructed payload before writing any data.

## Consequences

The WAL, page addresses, both final roots and their encodings use the existing
v2 representation. A successful commit requests four sync operations, as does
complete recovery. The two root barriers preserve a usable root through the
declared fault schedule,
and the retirement barrier makes the empty WAL durable before acknowledgement
and reuse. Physical power-loss qualification remains a separate obligation.
