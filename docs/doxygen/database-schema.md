# Database schema {#database_schema}

@tableofcontents

A table has one logical schema and one visible sequence of rows in each
catalog generation. Storage mode controls which rows can move from the delta
to an immutable column base. Queries keep the same schema and constraints
across both layouts. See @ref usage_guide for a CLI and C++ first session and
@ref book_storage for the mathematical model of physical placement.

## What the catalog owns {#schema_catalog}

@image html catalog.svg "A SQL table owner combines its immutable column base and delta under one schema"

[Open diagram as SVG](catalog.svg)

| Component | What the reader can rely on |
| --- | --- |
| Catalog generation | A complete map from table names to table owners. A new database starts with an empty map. A transaction pins one generation and reads its own accepted writes over it. |
| Table owner | Carries storage mode, revision, key metadata, a shared column schema, a row delta and an optional column base. File-backed tables also track stable row identities. |
| Column schema | Gives the name, type, nullability and applicable bounds of each cell in declaration order. The inline single-column key uses one flag. A composite key uses ordered column ordinals on the table. |
| Row delta | Holds rows in schema order. An eligible all-non-null BIGINT schema can hold native signed cells. Snapshot owners can share unchanged row blocks and directory sections. |
| Column base | Holds immutable cells by column. Every column has the same row count, so values at the same ordinal form one logical base row. |

If a table has three base rows, its base ordinals are 0, 1 and 2. A
subsequent insert enters the delta and is read as the next logical row.
The uniqueness constraint applies across both parts. A query binds names
against the catalog it pinned, and the execution path can borrow cells from
either part while that owner is alive.

## Define a composite key and query it {#schema_composite_key}

Run these statements in order on a fresh database. Each statement is on a
single line for direct use in the CLI.

```sql
CREATE TABLE readings (sensor VARCHAR(16), tenant BIGINT, amount DECIMAL(8,2), PRIMARY KEY (tenant, sensor)) STORAGE HYBRID;
INSERT INTO readings VALUES ('north', 1, CAST('12.30' AS DECIMAL(8,2))), ('south', 1, NULL), ('north', 2, CAST('7.00' AS DECIMAL(8,2)));
SELECT tenant, sensor, amount FROM readings ORDER BY tenant, sensor;
SELECT tenant, sensor FROM readings WHERE amount IS NULL;
```

The ordered query yields the following rows.

| tenant | sensor | amount |
| --- | --- | --- |
| 1 | north | 12.30 |
| 1 | south | NULL |
| 2 | north | 7.00 |

The second query yields `1, south`. The expression `amount = NULL` yields
UNKNOWN. `IS NULL` tests for the missing value directly, and `WHERE`
retains only TRUE rows.

Here, the schema stores `sensor` before `tenant`, while the key compares
`tenant` before `sensor`. The two north readings belong to different
tenants, and tenant 1 can have both sensors. The entire pair must be
unique. Every key member excludes NULL, including a member whose declaration
omits `NOT NULL`. A key on just one column can use the inline form
`id BIGINT PRIMARY KEY`.

These are complete-key operations. The row-constructor SELECT pairs each
column with a value of its own type. The key declaration still controls
comparison order.

```sql
SELECT amount FROM readings WHERE (sensor, tenant) = ('north', 2);
UPDATE readings SET amount = CAST('9.25' AS DECIMAL(8,2)) WHERE (tenant, sensor) = (2, 'north');
SELECT tenant, sensor, amount FROM readings ORDER BY tenant, sensor;
```

The first SELECT yields `7.00`. The update affects one row. The second SELECT
returns the same three keys, with `9.25` for `(2, 'north')`.

Two failure cases show the boundary of the key constraint. Run them after
the preceding examples, then count the rows.

```sql
INSERT INTO readings VALUES ('east', 3, NULL), ('north', 1, NULL);
INSERT INTO readings VALUES (NULL, 4, NULL);
SELECT COUNT(*) FROM readings;
```

The CLI reports `duplicate PRIMARY KEY` because `(1, 'north')` already
exists. Rejection discards the entire insert, including the new east reading.
The second insert reports `NULL violates constraint on sensor`. Both failures
carry `ErrorCode::constraint` in C++. The count remains `3`. In an explicit
transaction, a failed statement preserves earlier accepted statements.

## Types, NULL and keys {#schema_scalar_types}

| SQL types | Representation and admission |
| --- | --- |
| `BIGINT`, `INTEGER` | Signed 64-bit integer. |
| `DECIMAL(p,s)`, `DEC`, `NUMERIC` | Exact decimal with precision 1 through 18 and scale 0 through the precision. An assignment must fit the declared scale exactly. Use a cast such as `CAST('12.30' AS DECIMAL(8,2))` to construct a decimal from text. |
| `DOUBLE PRECISION`, `DOUBLE`, `REAL` | Finite binary floating point. Both signs of zero compare equal in a key. Decimal-point and exponent literals use DOUBLE. |
| `TEXT`, `VARCHAR(n)` | Owned byte strings. The VARCHAR limit is measured in bytes. Primary-key equality for text uses its bytes. |
| `BOOLEAN` | TRUE or FALSE, with SQL NULL in a nullable column. |
| `DATE`, `TIME`, `TIMESTAMP` | Gregorian date or microsecond-based time value. TIME and TIMESTAMP accept declared fractional precision up to six. Types declared WITH TIME ZONE normalize to UTC. Equivalent normalized values compare equal. |
| `INTERVAL` | Signed months for the year–month family, or signed microseconds for the day–time family. Qualifiers constrain the accepted fields and precision. |

@ref glifistore::Column represents a definition. @ref glifistore::Value
owns a result value and uses `std::monostate` for SQL NULL. A nullable cell
still takes one logical slot in its row. Key columns may mix admitted scalar
types. Each component uses its own type's comparison after validation.

## Choose a storage mode {#schema_storage_modes}

| @ref glifistore::StorageMode "STORAGE mode" | Effect in the SQL engine |
| --- | --- |
| `STORAGE ROW` | Keeps the table's rows in the delta and skips it during column consolidation. |
| `STORAGE COLUMN` | Writes new rows to the delta. Explicit consolidation can move those rows into a column base. |
| `STORAGE HYBRID` | The default. Accepts new rows in the delta and supports the same explicit consolidation path as COLUMN. |
| `STORAGE AUTO` | Reserved spelling. Execution returns `unsupported`. |

For the readings example, the first insert creates three delta rows. Run
the following lines in the CLI outside an explicit transaction.

```text
.consolidate
INSERT INTO readings VALUES ('west', 2, NULL);
SELECT COUNT(*) FROM readings;
```

`.consolidate` calls @ref glifistore::Database::consolidate from the CLI.
The new logical consolidated prefix contains the three existing rows and its
delta is empty. The durable mixed-type schema retains its checked row and key
graph while advancing the consolidated prefix and table revision. Native
column segments have separate admission criteria.
The subsequent insert adds one delta row, and the count returns `4`.
A transaction that pinned the generation before consolidation retains
its earlier layout and three rows. See @ref runtime_write_publication for
how the change becomes visible.

## What the V3 file stores {#schema_v3_layout}

V3 stores each table's schema and uses a row directory to locate typed
records by stable row identity. An UPDATE or consolidation preserves that
identity. The table descriptor records the storage mode and the number of
live rows belonging to the consolidated prefix. An eligible BIGINT prefix
can be stored directly as immutable column blocks. The selected root and
descriptor define layout after reopen. Page-backed operations resolve the
reached values on demand, while a resident table owner materializes the
checked prefix and delta when needed. The @ref storage_format guide
describes the durable page graph.

New compact directory leaves retain complete row identity and version in
33-byte entries, increasing the checked capacity from 339 to 494 entries.
Older 48-byte entries remain readable. Eligible column segments can pack
adjacent witness tiles and column groups under one physical reference with
exact owner and ordinal checks. Logical cell charges, key constraints and
SQL visibility remain governed by the same catalog.

A populated table with a single-column primary key persists a checked
physical index. A composite key persists its declared ordinal order in the
schema. SQL enforces tuple uniqueness in that order during writes.
V3 also supports a [physical pair index](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bigint-pair-primary-index.md)
when the key has exactly two nonnullable BIGINT members. The mixed
`(tenant, sensor)` example uses the ordinary tuple checks.
Ordinary reopen checks catalog metadata and leaves row validation to paths
that read or verify those rows.
[V3 SQL catalog recovery model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-sql-catalog-recovery.md)

## Order, probes and result ownership {#schema_order_and_keys}

`ORDER BY tenant, sensor` determines delivery order in the example regardless
of storage layout or probe selection. Sort keys use projected columns or
explicit aliases. Use a unique combination of sort keys for stable
pagination within a snapshot.

An eligible delta-only table can retain a checked composite key order and
use a complete-key row equality as a point probe against the SQL catalog.
The shape, typed values and work budget determine whether the probe applies.
An eligible file-backed scalar SELECT can probe a persisted unary index
or both coordinates of a BIGINT pair. The cursor checks the row witness
before serving a hit. Both file and in-memory probes compare key members
in the declared order. See @ref runtime_read_paths for read strategy selection.

@ref glifistore::QueryResult owns the projected values and column labels.
@ref glifistore::Row::get borrows one cell of the requested type from its row.
The reference remains valid while the cell lives at the same address with
the same value.

## Capacity and query limits {#schema_capacity}

| Boundary | Current admission limits |
| --- | --- |
| Catalog | 128 tables, 10,000 columns per table, 1,000,000 rows per table, 30,000,000 stored cells across the catalog, and 320 MiB of accounted logical catalog extent. |
| TEXT value | 1 MiB per value or any tighter VARCHAR bound. |
| Statement | Up to 1 MiB of SQL input. Expression, token, source, join and evaluation bounds can reject a shape before output is produced. |
| SELECT output | 100,000 rows, 1,000,000 cells and 64 MiB of accounted result bytes. Blocking operators can reach a candidate or work limit before applying the output window. |
| Result batch | Up to 256 rows and 2 MiB of logical payload, or one admitted row above the batch payload allowance. |

A table with 1,000,000 rows and 30 columns consumes the entire shared cell
budget. The retained native capacity case used BIGINT. A workload can
reach the logical byte, result, work or WAL limit earlier, depending on
the values and transaction or query shape. Result batches still draw
from one admitted statement result.
[Native capacity witness](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-sql-capacity-local-2026-12-11/README.md) ·
[Client contract for shape-specific limits](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md)
