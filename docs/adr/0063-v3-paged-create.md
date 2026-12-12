# ADR 0063 — Prepare durable CREATE TABLE directly in V3

Accepted on 2026-12-12 for GFS-FINAL-PAGED-HTAP-001 and GFS-TX-001.

An admitted durable autocommit CREATE uses the shared SQL schema checks
and exact catalog accounting. The V3 planner assigns the next checked
TableId, carries existing table and schema references forward and stages
only the new empty schema and affected catalog metadata. The unchanged
V3 WAL publishes the schema and the identity high water together.

The [operational model](../spec/models/v3-paged-create.md) specifies
authority, failure ordering and the ordinary fallback.
