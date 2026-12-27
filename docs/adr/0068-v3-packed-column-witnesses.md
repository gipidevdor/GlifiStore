# ADR 0068 — Pack adjacent durable column witness tiles

Accepted on 2026-12-21 for GFS-FINAL-PAGED-HTAP-001 and GFS-STORAGE-001.

The V3 BIGINT segment's 256-lane value tiles remain unchanged. A
segment with more than 256 rows selects a new witness geometry in the
existing checksummed manifest. Each group of at most seven value tiles
keeps its witnesses ahead of the column pages. A witness page holds up
to three adjacent value tiles within that group, using the existing
owner tuple, first ordinal and exact RowId/version entries. The
manifest's previously zero field at offset four admits mode zero
(one value tile per witness page) and mode one (up to three).
Existing mode-zero segments remain readable with their original extent
and checks. A short new segment continues to emit mode zero.

The [operational model](../spec/models/v3-durable-column-segments.md)
defines geometry, checked whole-page admission, reader and writer
ownership, page-count admission and old/new compatibility. No page
header, column block, row locator, catalog descriptor, transaction or
WAL transition changes. Earlier software rejects the new manifest
mode through its existing reserved-field check.
