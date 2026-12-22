# ADR 0070 — Pack complete V3 row-directory locations

Accepted on 2026-12-21 for GFS-STORAGE-001 and GFS-FINAL-PAGED-HTAP-001.

Use the reserved directory-prefix byte at offset 7 to identify compact
leaf mode 1. Its leaf entries use 33 bytes instead of 48. RowId and row
version keep their complete 64-bit domains. One location tag precedes two
64-bit fields. A record location encodes its physical page ID shifted
left by ten bits and the nonzero local slot in the low ten bits, followed
by the full birth generation. The V3 page-address and slot bounds prove
this composition injective. Segment locators retain both full 64-bit
coordinates. Tombstone fields are zero. Branch nodes retain mode 0 and
the existing format. Current readers validate and admit earlier mode-0
leaves with their original geometry.

The leaf capacity increases from 339 to 494 entries. The existing
bounded builder and path-copy algorithms use the larger capacity for new
leaves. A copied earlier leaf may be emitted in compact form while omitted
subtrees retain their original bytes. Page references, version checks,
fences, lookup identity and the V3 WAL and acknowledgment sequence remain
the same. An earlier reader rejects the explicitly identified compact leaf.

The [operational model](../spec/models/v3-compact-row-directory.md) defines
canonical encoding, bounded lookup, checked old and new leaf reconstruction,
mutation admission and failure obligations.
