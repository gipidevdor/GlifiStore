# ADR 0060 — Stage fixed-width V3 updates through pages

Accepted on 2026-12-12 for GFS-SQL-001, GFS-TX-001 and
GFS-FINAL-PAGED-HTAP-001.

An admitted durable autocommit UPDATE evaluates the existing typed
predicate and assignments on one page-backed row at a time. Its private
spool owns only matching replacement rows. Publication retains the exact
record references of unaffected rows and the original physical key index.
The [operational model](../spec/models/v3-paged-update.md) defines the
bounds and failure ordering of this path and composes it with the
[paged DELETE authority](0059-v3-paged-delete.md).
