# ADR 0013: validate table dependencies for concurrent writers

Date: 2026-11-29. Status: accepted for this bounded prototype increment.

The previous whole-catalog generation check aborts every stale writer, including
transactions that prepared changes to unrelated tables. The project objective is
to admit concurrent write work under one transactional and persistence authority.

Track observed and written table names per transaction. Validate their existence
and transient revisions under the existing commit mutex. On success, merge only
the written tables into the latest catalog, validate the complete merged state,
then persist and publish through the unchanged storage interface. Track reads as
well as writes to reject cross-table dependency cycles in writing transactions.
Failed database-dependent observations are conservatively tracked as reads.

This changes the commit/snapshot conflict contract and is specified before code
in [the operational model](../spec/models/concurrent-table-writers.md). Runtime
table revisions are not persisted and reset on open, when no old authority's
transactions can survive. Catalog and storage bytes remain unchanged by this ADR.

Distinct-table writers may both commit from the same starting snapshot. Same-table
writers still conflict. WAL and main-file commit operations remain ordered;
this is not simultaneous file writing, per-record MVCC or a throughput claim.
Per-record conflict detection, version reclamation and group commit require their
own reviewed contracts and evidence. Automatic transaction replay is excluded.
