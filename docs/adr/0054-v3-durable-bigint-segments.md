# ADR 0054 — Bind durable BIGINT column segments to V3 row identities

Accepted on 2026-12-12 for GFS-FINAL-PAGED-HTAP-001 and GFS-STORAGE-001.

Consolidated BIGINT rows can occupy immutable column blocks under one V3
segment manifest. The same row directory chooses the visible version,
qualified by an independent ordinal witness containing the exact RowId
and version. Writers prepare and publish the directory and manifest
together under the existing WAL protocol. A table and schema generation
remain the authority for decoding all segment blocks.

The segment uses the reserved manifest, column-directory and column-block
page roles. One bounded radix tree names the exact ordinal intervals and
column pages. Each column page groups the existing canonical BIGINT
blocks under a checked owner and active row extent. Hybrid placements and
old snapshots use the same directory visibility rule.
Row-backed V3 graphs remain valid. A graph using a segment requires a
reader that understands these reserved roles.

The [operational model](../spec/models/v3-durable-column-segments.md)
defines the guarded transitions, wire shapes and checks. Other scalar
domains continue to use their existing typed row representation.
