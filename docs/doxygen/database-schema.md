# Database schema {#database_schema}

The database catalog describes the tables created through SQL. A new database
starts with an empty catalog. The catalog belongs to a generation, and a
transaction reads a pinned generation plus any accepted private changes.

## Catalog and table ownership

@image html catalog.svg "The catalog describes logical tables and their current owners."

[Open diagram as SVG](catalog.svg)

| Component | What it contains |
| --- | --- |
| Catalog generation | Generation number and a map from table names to table owners. |
| Table | Ordered column schema, storage mode, current row delta and optional column base. |
| Column | Name, SQL type, nullability and primary-key flag. The type can also carry a byte limit, decimal precision and scale, or a temporal precision or interval qualifier. |
| Row delta | Rows outside the column base, with cells in schema order. Unchanged blocks and directory sections can be shared by snapshots. A schema of non-null BIGINT columns uses native signed backing, including for its primary key. |
| Column base | An immutable set of columns sharing one row count. Explicit consolidation can build this representation for eligible tables. |
| Live metadata | Table revisions for writer dependencies and layout or key witnesses for eligible paths. These belong to their checked owners. |

A table supports at most one primary-key column. The primary key is non-null
and unique across its visible rows. Each logical row has one cell per schema
column, including any NULL cells. @ref glifistore::Column describes a field and
@ref glifistore::Value owns a cell returned through the public API.

The current engine caps a catalog at 128 tables and 30,000,000 cells. A table
may have up to 10,000 columns and 1,000,000 rows, subject to that shared cell
budget. A text value is limited to 1 MiB and any tighter column limit. A
file-backed catalog must also fit the extent in @ref storage_format.

## Define a table

```sql
CREATE TABLE readings (
    id BIGINT PRIMARY KEY,
    sensor TEXT NOT NULL,
    amount BIGINT
) STORAGE HYBRID;

INSERT INTO readings VALUES (1, 'north', 42), (2, 'south', NULL);

SELECT id, sensor, amount FROM readings WHERE id = 1;
```

The query returns `1`, `north` and `42`. The table has one primary key
and two ordinary attributes. The second row's `amount` is SQL NULL.

| Placement | Current behavior |
| --- | --- |
| `STORAGE ROW` | Keeps rows in the delta and excludes the table from column consolidation. |
| `STORAGE COLUMN` or `STORAGE HYBRID` | Accepts writes into the delta. Explicit `Database::consolidate()` can install a column base for eligible data. `HYBRID` is the default when the clause is omitted. |
| `STORAGE AUTO` | Reserved and rejected by the current engine. |

## Read a snapshot

The executor resolves table and column references against the visible catalog.
It reads the base and delta belonging to that generation. Consolidation
builds a successor table owner and uses the same commit authority as writes.
A reader that pinned the predecessor retains its schema and values.

Results own the projected rows and column names. A typed lookup through
@ref glifistore::Row::get borrows from its result row.

The default binary catalog serializes column descriptions and cells in an
explicit format. See @ref storage_format for the sequence on disk and
@ref runtime_architecture for the path from SQL to publication.
