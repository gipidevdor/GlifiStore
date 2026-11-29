# ADR 0011: Admit 10,000-column schemas as a bounded capacity milestone

- Status: accepted for implementation after prior-model review on 2026-11-29;
  [scoped local verification retained](../../engineering/evidence/reference-baseline-local-2026-11-29/README.md).
- Date: 2026-11-29.
- Requirements: GFS-SQL-001, GFS-STORAGE-001, GFS-MODEL-001.
- Prior model: [Wide-column capacity admission](../spec/models/wide-column-capacity.md).
- Related direction: [Capacity and performance target](0010-capacity-performance-target.md).

## Context

The owner requires at least the external baseline capacity, with a fivefold
stretch target where feasible, and measured performance comparisons. The current engine admits only
256 columns per table, while its CREATE parser independently admits 1,024.
The reference capacity profile specifies 2,000 columns by default and a
configurable maximum of 32,767; the [baseline specification](../spec/capacity-performance-targets.md)
records the target values.

The existing GSCAT001 schema uses four-byte column counts and the table/result
representations use dynamically sized containers. A 10,000-column schema fits
those representations and the ordinary SQL input/token bounds without changing
the format layout. Raising other limits, especially the complete-catalog 64 MiB
bound, needs a separate storage/ownership design.

## Decision

Set the common engine/codec/projection/ORDER BY column ceiling to 10,000 and
align CREATE parsing with it. This is five times the reference profile's default
column count. It remains below the reference profile's configurable maximum and
establishes neither complete capacity parity nor a fivefold speed claim.

Keep every other current bound, in particular the global million-cell and 64 MiB
catalog ceilings. A 10,000-column table therefore has at most 100 rows if it alone
occupies the cell allowance. Explicit SQL expression lists remain subject to the
existing 8,192-node parser limit; `SELECT *` can expand to a full admitted schema.

Add a bounded native capacity suite for parser/execution boundaries, sparse wide
rows, projection/ordering, codec roundtrip and persistent reopen. Keep ordinary
narrow schema behavior covered. Do not populate the million-cell boundary merely
to exercise this width change.

For SELECT tables wider than the former 256-column bound, prepare a private
ordered name-to-ordinal map for that synchronous query. Borrow immutable schema
names and pass the lookup through binding, predicates, grouping and aggregate
evaluation. This avoids repeating a full schema scan per projected cell on the
newly admitted wide domain. Previously admitted narrow SELECTs retain the
existing lookup path. The prior-model extension was reviewed before this lookup
change; no prepared-statement, persistent-index or measured speed claim follows.

## Compatibility and failures

The byte layout, GSCAT001 catalog identifier and active snapshot-container version
remain unchanged. New readers accept prior narrow schemas with identical value
semantics and canonical bytes. Readers compiled with the older 256-column bound
reject a wider catalog as outside their admitted schema domain. Applications
must rebuild with a compatible revision before opening such files; downgrading
wide-schema databases is not supported. This is an experimental package and does
not promise format compatibility across arbitrary prototype revisions.

The accepted bounds broaden, so this ADR records the persistence-admission change
even though field representation is unchanged. Oversized SQL schema creation
returns `limit` without publishing a partial table. Invalid persisted dimensions
continue to follow the codec's `corruption` contract. All other commit, snapshot,
WAL/recovery and error-outcome contracts remain authoritative.

## Alternatives and consequences

Keeping 256 columns would defer an attainable first capacity improvement. Raising
only the parser would advertise schemas that execution cannot create. Raising to
32,767 now would increase the existing quadratic binding and allocation exposure
without the requested intermediate verification. A new format identifier solely
for a broadened checked bound is deferred; older readers already fail closed.

Wide schemas increase metadata; projection-name ordering and mutable-statement
name binding can remain quadratic. Current row
and text throughput, large databases, indexing, external-memory execution and
streamed values still need architectural work. Native measurements, malicious
wide-input campaigns, exhaustive allocation failures, formal refinement and other
platform evidence remain open. No assurance gate closes merely because this
decision and boundary suite exist.
