# ADR 0069 — Pack adjacent durable column groups

Accepted on 2026-12-21 for GFS-FINAL-PAGED-HTAP-001 and GFS-STORAGE-001.

The V3 segment manifest admits mode two for the nonnullable BIGINT
group shape of at least four groups and eight through 32 columns.
Its witness geometry and logical
directory coordinates match mode one. A terminal column slot names
either its ordinary checked column group page or a checked carrier
containing consecutive groups for adjacent columns at the same row
coordinate. All directory slots for a carrier's declared extent name
its exact qualified reference. A carrier never crosses a radix leaf,
row group or segment owner. It borrows no authority from another
incarnation.

The writer packs canonical group payloads in schema order. Parallel
preparation uses its completed per-column results. Scalar preparation
uses the original tile callbacks and retains at most one encoded
lookahead column at a private carrier cut. Both schedules produce the
same geometry and canonical bytes for successful equivalent inputs.
It retains the previous conservative frame admission.
Modes zero and one retain
their original interpretation. Mode-two readers validate each reached
physical carrier, exact directory mapping and requested logical group
before admitting its tile. Storage verification visits all logical
columns, including overridden values. No row identity, page envelope,
WAL, recovery or publication transition changes.

The [operational model](../spec/models/v3-durable-column-segments.md)
defines geometry, callback and error order, bounds, caching and
compatibility. Earlier software rejects the new manifest mode.
