# ADR 0067 — Compact lossless BIGINT row records

Accepted on 2026-12-21 for GFS-STORAGE-001 and GFS-FINAL-PAGED-HTAP-001.

Keep the V3 page, record slot, RowId, WAL and recovery authorities. Extend
the `GRC3` record carrier with mode 2 for an admitted nonnullable BIGINT
row whose values all fit the signed 32-bit domain. In that mode the payload
is one little-endian 32-bit signed representation per schema ordinal.
Mode 0 and mode 1 remain readable, including records in existing V3 files.
The private fixed-width row packer may select mode 2 independently for each
row. An out-of-range value retains the tagged stream. Each carrier has one
canonical byte encoding for its admitted representation.

All logical SQL and catalog byte budgets retain the original nine-byte
BIGINT cell charges. A compressed carrier cannot expand the admitted
logical capacity. A point mutation witness comparing a canonical tagged
record may qualify the compact carrier by checked exact signed-cell equality.
The physical record still passes its page, table, row and version checks.

The [operational model](../spec/models/v3-compact-bigint-rows.md) defines
the admission and fallback, exact signed encoding, first failure, page
planning bounds and compatibility obligations. Existing V3 readers that
predate mode 2 reject that carrier when reached. Current readers accept the
two earlier carriers without rewriting them. No additional persistent
owner, page size, file or log format is introduced.
