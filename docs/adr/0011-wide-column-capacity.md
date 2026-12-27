# ADR 0011: Admit 10,000-column schemas as a bounded capacity milestone

- Status: accepted for implementation after prior-model review on 2026-11-29.
  [scoped local verification retained](../../engineering/evidence/reference-baseline-local-2026-11-29/README.md).
- Date: 2026-11-29.
- Requirements: GFS-SQL-001, GFS-STORAGE-001, GFS-MODEL-001.
- Prior model: [Wide-column capacity admission](../spec/models/wide-column-capacity.md).
- Related direction: [Capacity and performance target](0010-capacity-performance-target.md).

## Context

The owner requires at least the external baseline capacity, with a fivefold
stretch target where feasible, and measured performance comparisons. At the
time of the decision, the engine admitted 256 columns per table and the CREATE
parser independently admitted 1,024.
The reference capacity profile specifies 2,000 columns by default and a
configurable maximum of 32,767. The [baseline specification](../spec/capacity-performance-targets.md)
records the target values.

## Decision

Set the common schema, V3 schema codec, projection and ORDER BY width ceiling to
10,000 and align CREATE parsing with it. This is five times the reference
profile's default column count. The parser admits at most 8,192 expression nodes
in explicitly written expressions. `SELECT *` can expand to a full admitted schema.

The current SQL catalog admits up to 128 tables, 1,000,000 rows per table and
30,000,000 cells across tables. NULL cells count toward that capacity. A
10,000-column table can hold at most 3,000 rows when it alone uses the cell
allowance. Other tables or the 320 MiB logical catalog charge may reduce its
capacity. Physical V3 page and WAL extents have separate admission checks.

Verify parser and execution boundaries, sparse wide rows, projection and
ordering, typed value roundtrip and persistent reopen. Exercise both wide and
ordinary narrow schemas. [Native capacity tests](../../tests/capacity_tests.cpp)

For SELECT tables wider than 256 columns, prepare a private
ordered name-to-ordinal map for that synchronous query. Borrow immutable schema
names and pass the lookup through binding, predicates, grouping and aggregate
evaluation. This avoids repeating a full schema scan per projected cell.

## Compatibility and failures

Oversized SQL schema creation returns `limit` before publishing a table.
The checked V3 decoder rejects invalid persisted dimensions as `corruption`.
The V3 envelope, schema stream and typed row contracts govern durable
admission and recovery.
[V3 storage](../spec/storage-v3.md) · [V3 schema stream](../spec/models/v3-schema-stream.md)

## Alternatives and consequences

Aligning parser, execution and codec admission keeps the schema ceiling
consistent across creation and reopen. Wider schemas increase metadata and
can increase quadratic projection-name and mutable-statement binding work.
A higher ceiling requires measurements and verification of those costs.

The initial format's bounds and compatibility decision are preserved in
[the published historical record](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0011-wide-column-capacity.md).
