# ADR 0006: Validate replacement reads before dirty writeback

- Status: accepted
- Date: 2026-11-29
- Requirements: GFS-PAGER-001, GFS-MODEL-001
- Prior contract: [Page reads and buffer-pool replacement](../spec/models/page-read-staging.md)

## Context

A cache miss previously wrote a dirty victim before reading the requested page.
An unallocated or corrupt requested page could fail the pin after the unrelated
dirty victim had already been written. Each successful miss also allocated a new
owning page payload.

## Decision

Hold the pool mutex across validation of a requested page, any victim writeback,
and frame replacement. Read the requested page into one reusable, pool-owned
staging buffer. If validation succeeds, write a dirty victim before swapping in
the verified payload. A rejected replacement read leaves existing frames dirty
or clean as they were and performs no writeback. If writeback itself fails,
retain the dirty frame and surface the pager's outcome. The attempted write may
already have affected the file.

The pager also exposes `read_into` for callers that supply an exact page-sized
buffer. Both read APIs share the record and payload checks. Each pool uses at
most one additional page for staging beyond its configured frame budget.

## Impact

The change orders operations within a cache miss. File layout, page allocation,
explicit `flush()` synchronization and recovery continue to follow the
[Foundation pager contract](../spec/pager-foundation.md). SQL commit and snapshot
publication continue through their existing authority. Verification exercises
dirty-victim preservation, successful eviction and reopen under the standalone
pager. Platform durability and transactional pager integration remain open.
