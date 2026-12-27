# ADR 0052 — Admit cold paged SQL reads on the current V3 root

Accepted on 2026-12-12 for GFS-FINAL-PAGED-HTAP-001 and GFS-STORAGE-001.

Public open of an append-only V3 file admits the checked root and catalog
metadata. A supported SELECT on a named table runs through a bounded row
cursor or checked index access. A transaction begun on the cold handle
retains that epoch before reading data. A faulting operation receives errors
from the descendants it reads. The existing redo validation remains part of
opening the file.

The same file and catalog epoch provide the input to checked full recovery
when a resident SQL operator needs that view. The owner serializes fault-in,
materialization and publication through the existing commit mutex. The cold
epoch shares the resulting owner with transactions that retain it, including
after a newer append-only commit. This transition changes the representation
of one logical generation. V3 bytes and the WAL protocol carry the existing
encodings and recovery order.

The [operational model](../spec/models/v3-paged-sql-read.md) gives the guards,
error order, scratch bounds and concrete acceptance witnesses. The
[integration contract](../spec/final-htap-integration.md) defines the next
paged ownership and SQL execution obligations.
