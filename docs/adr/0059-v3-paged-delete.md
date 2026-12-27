# ADR 0059 — Publish a paged DELETE

Accepted on 2026-12-12 for GFS-SQL-001, GFS-TX-001 and
GFS-FINAL-PAGED-HTAP-001.

A durable autocommit DELETE binds and evaluates the ordinary predicate
over the pinned page cursor. A filtered DELETE without a unary key
retains one bit per reached row and builds a successor directory
from surviving locations. Composite row-backed tables require a strict
key-order proof over the complete target. A keyless column segment is
demoted to row records for its surviving rows. An unconditional DELETE reads the
checked rows of any admitted layout and publishes empty directory,
index and segment roots. Both use the existing WAL. A
successful page-only publication drops the current resident catalog
from the authority. Any holder already owning an older resident view or
file epoch retains its original data.

The [operational model](../spec/models/v3-paged-delete.md) defines
admission, bounds and first-error order. Explicit transactions with
private writes use the existing transaction authority. Durable file,
page and WAL encodings retain their existing formats.
