# ADR 0050 — Retain consolidated columns during exact point updates

Accepted on 2026-12-12 for GFS-SQL-001, GFS-TX-001 and GFS-STORAGE-001.

A non-key update proved by one ordered BIGINT primary-key equality can
edit a fully consolidated nonnullable BIGINT segment. Individual dense
columns have shared ownership. Each edited column is copied into private
storage, modified and summarized before installation. Pinning, rollback,
constraint outcomes and predicate work use the existing SQL authority.
The physical result retains the consolidated prefix. It can participate
in an eligible consolidated query without rebuilding the table into a
row delta.

The durable point operation keeps the existing typed row record and
ancestor copy-on-write geometry. Only the new record and ancestor
references change. The descriptor keeps its checked consolidated row
count. Page bytes and the WAL protocol remain V3. The general writer
continues to handle admitted shapes outside the sparse plan.

The [operational model](../spec/models/consolidated-bigint-point-update.md)
defines admission, bounds, observable ordering and required witnesses.
