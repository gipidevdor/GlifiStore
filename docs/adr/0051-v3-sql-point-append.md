# ADR 0051 — Publish checked singleton appends through V3 paths

Accepted on 2026-12-12 for GFS-SQL-001, GFS-TX-001, GFS-STORAGE-001 and
GFS-V3-ROW-OPS-001.

The SQL writer can use a bounded page plan for the first successful
single-row append during a transaction to an existing nonempty row-only
BIGINT table with a checked increasing unary primary key. The plan is
private until the existing V3 WAL accepts the complete canonical page
images. It keeps existing checked row pages and copies only the affected
directory, primary index and catalog paths.

Ordinary SQL append validation and commit authority apply before the new
durable strategy. Shapes outside the admitted subset continue through
ordinary publication. Both strategies use the existing V3 encodings,
commit ordering, recovery checks and snapshot visibility contract.

The [operational model](../spec/models/v3-sql-point-append.md) specifies
eligibility, witness checks, bounds and verification.
