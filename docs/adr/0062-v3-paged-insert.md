# ADR 0062 — Prepare keyless INSERT through the V3 pager

Accepted for GFS-SQL-001, GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.

A durable keyless autocommit INSERT evaluates the ordinary `VALUES` producer
against the checked schema, stages incoming rows privately and publishes one
successor through the current V3 WAL. Checked catalog accounting belongs to
the exact serialized file generation. The row directory can share its
unaffected branches or stream old locators into a successor when a larger
append needs a new directory. Existing data records and consolidated column
pages remain shared with the pinned epoch.

The [operational model](../spec/models/v3-paged-insert.md) defines admission,
resource bounds, diagnostic precedence and the recovery witnesses.
