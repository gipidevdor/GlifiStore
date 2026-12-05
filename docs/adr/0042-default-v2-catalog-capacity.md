# ADR 0042 — Increase the default SQL catalog capacity

Accepted on 2026-12-05 for GFS-SQL-001, GFS-STORAGE-001 and GFS-MODEL-001.

The public SQL path needs to admit one million rows with 30 fixed-width
columns in a single database. The default V2 SQL path admits one million
rows per table, 30 million stored catalog cells, and a 320 MiB encoded
catalog. These are fixed admission limits applied on open and write.
Query materialization, statement work and retained TEXT staging keep their
own limits.

The catalog and snapshot formats retain their field layouts and sync
protocol. Existing small files remain readable. Expanding a database beyond
the previous byte or catalog shape bounds makes downgrade to a reader with
the earlier bounds unsupported. The payload geometry remains below the V2
checked file extent.

V2 retains a complete checked snapshot and applies catalog-wide byte
admission. The reference profile admits databases beyond that envelope.
Adopting a larger active persistence envelope requires a reviewed bounded
SQL-to-pager path and recovery qualification. The [operational model](../spec/models/default-v2-capacity.md)
records guard precedence, ownership and local capacity witnesses.
