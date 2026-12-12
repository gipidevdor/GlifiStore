# ADR 0061 — Stage durable BIGINT consolidation in bounded tiles

Accepted on 2026-12-12 for GFS-FINAL-PAGED-HTAP-001 and GFS-TX-001.

An admitted durable consolidation can prepare typed values and RowIds in
unlinked private scratch and feed bounded groups to the existing V3 BIGINT
column encoder. Preparation keeps its root epoch. Actual page addresses
are assigned only after checking selected table revisions against the
live catalog, so an unrelated writer can advance the catalog without
discarding the prepared row order or its values.

All selected tables publish through the same V3 WAL, with unchanged key
and schema roots. The wire format and placement rule stay the same.
Unsupported layouts continue through the ordinary preparation path.
The [operational model](../spec/models/v3-paged-consolidation.md) defines
the scratch bounds, conflict and recovery obligations, and activation
conditions.
