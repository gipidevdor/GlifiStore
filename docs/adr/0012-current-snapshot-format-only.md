# ADR 0012: admit only the current snapshot format

- Status: accepted
- Date: 2026-11-29
- Requirements: GFS-PAGE-WAL-001, GFS-STORAGE-001
- Amends: existing-container admission in [ADR 0008](0008-incremental-page-wal.md)
- Contract: [incremental page WAL model](../spec/models/incremental-page-wal.md),
  [snapshot container v2](../spec/storage-v2.md)

## Context

Pre-milestone builds use the current snapshot format. The first v2 implementation
probes both main root positions for the v1 signature before checking the v2
roots. The separate probe adds native reads to v2 reopen and can reject a valid
v2 root solely because its peer contains bytes resembling the retired format.

## Decision

Use the existing v2 decoder as the sole authority for admitting an existing
main file. After exclusive locking, check the physical size and decode the two
root slots. An existing main file outside the declared size bounds or without a
valid v2 root returns `corruption` before opening its WAL. The factory returns
no owner, preserves the main and any existing WAL byte-for-byte, and leaves a
missing WAL absent. Native open, lock, size and read failures keep their existing
outcomes. A newly created main alone admits initialization with empty v2 roots.

A valid v2 root admits a peer with invalid bytes. Two valid roots still require
identity and same-generation descriptor agreement before selecting the highest
generation. Only an admitted main can reach its sidecar. For that main, WAL
validity, retirement of incomplete WAL, reconstruction, replay order and commit
acknowledgement continue to follow the v2 protocol.

## Compatibility and evidence

An input using the retired wire format follows ordinary main-file rejection.
The current runtime offers no conversion path. Historical specifications and
recorded verification remain attributable to their original sources.

Verify a rejected non-v2 main with both a present and an absent WAL, v2 recovery
with one valid root and one invalid peer, and preservation of files when a v2
main accompanies a header-sized WAL with invalid magic. The existing native
storage and fault tests cover normal commit, complete and incomplete replay,
and recovery interruption separately from the admission transition. Physical
durability and universal refinement remain open.
