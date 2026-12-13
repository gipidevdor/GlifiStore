# ADR 0065 — Publish streamed V3 table replacements

Accepted for GFS-FINAL-PAGED-HTAP-001, GFS-SQL-001 and GFS-TX-001.

A checked successor can publish a sorted set of changed tables from
private typed row sources under the existing V3 writer. The writer
revalidates the current owner, reads one bounded row or column group
at a time, and publishes one WAL plan. The file, descriptor, row,
index and WAL formats keep their existing encodings.

The [operational model](../spec/models/v3-streamed-table-replacement.md)
defines the transferred logical proofs, physical placement, ownership,
resource bounds, and failure and recovery obligations.
