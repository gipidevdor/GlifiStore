# ADR 0037: scope consolidation dependencies to transformed tables

Date: 2026-12-05. Status: accepted for this bounded prototype increment.

Explicit consolidation selects the tables with nonempty deltas and `COLUMN` or
`HYBRID` intent in one pinned catalog. Previously, a nonempty selection assigned
a new revision to every table, so a pending writer to a `ROW` table could lose
its transaction when another table was consolidated.

Use the captured selection as both the observed and written table set under
[ADR 0013](0013-concurrent-table-writers.md). Every selected revision must still
match at commit. A disjoint publication is merged by copying only the selected
tables into the latest catalog. A delta first added to a skipped table after
capture remains available for the next consolidation. An empty selection uses
the existing no-op path.

The [consolidation model](../spec/models/catalog-wide-consolidation.md) defines
eligibility, ownership and the required interleavings. The commit validator
still checks the complete merged catalog. File encoding derives its offset
witnesses from that catalog and persistence uses the existing WAL and
publication order. The persisted format and logical row values stay the same.
