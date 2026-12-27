# ADR 0055 — Use the V3 pager throughout the durable SQL handle lifetime

Accepted on 2026-12-12 for GFS-FINAL-PAGED-HTAP-001 and GFS-TX-001.

A durable SQL handle obtains its snapshots from the open file's root
owner. Eligible reads start at the pinned root after open, after SQL
publication and after checked recovery for an operator that needs a
resident table. The choice of query implementation does not change
the selected SQL generation.

An explicit transaction retains the root for its entire life. A resident
transaction operation can use an already checked SQL view of that
generation or verify and reconstruct it from its pinned pages. A writer
still checks dependencies against the current published generation and
uses the one V3 WAL authority. A private write takes precedence for
subsequent statements in that transaction.

The [operational model](../spec/models/v3-durable-sql-snapshots.md)
specifies the read and writer transitions. [ADR 0053](0053-v3-file-root-ownership.md)
specifies the file-scoped root authority and admission capacity.
