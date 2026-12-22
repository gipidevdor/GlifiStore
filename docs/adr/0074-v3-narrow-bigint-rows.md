# ADR 0074 — Narrow BIGINT rows with one exceptional lane

Accepted on 2026-12-22 for GFS-FINAL-PAGED-HTAP-001 and GFS-STORAGE-001.

Extend the existing V3 compact inline row role with mode three, admitted
for an exact nonnullable BIGINT schema of at least eight columns within
the established tagged inline width. A row whose values fit signed
16 bits except for at most one value stores one little-endian 16-bit word
per column, followed by the complete exceptional signed 64-bit value if
present. The common record prefix identifies the exceptional ordinal. The
ordinary 32-bit compact and full-width tagged carriers remain available
when this representation is declined. The logical BIGINT byte charge is
unchanged.

The fixed position of each narrow lane admits constant-time ordinal
projection. The decoder validates the exceptional lane and exact extent
before issuing either a native widening operation or an owning scalar
projection. The private tagged statement stream retains its canonical
encoding. The row directory, version, page envelope, WAL and acknowledgment
ordering remain the same.

The [operational model](../spec/models/v3-narrow-bigint-rows.md) defines
admission, canonicality, limits, fallback and native equivalence. Current
readers retain modes zero through two. Earlier software declines the new
mode when reached.
