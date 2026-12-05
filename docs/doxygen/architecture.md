# Runtime architecture {#runtime_architecture}

GlifiStore is an embedded database prototype for native macOS. The command-line
client and C++ applications use the same `glifistore::Database` entry points.
Each open database owns one published catalog and one serialized commit
authority. An owner opened at `:memory:` keeps its catalog in memory. A file
owner adds a v2 `glifistore::storage::SnapshotFile` with a main file and a redo
write-ahead log (WAL).

@image html runtime.svg "SQL execution and catalog ownership"

[Open diagram as SVG](runtime.svg)

## SQL admission and reads

`Database::query()` pins the current immutable catalog and accepts `SELECT`.
`Database::execute()` opens a single-statement transaction and commits it before
returning a successful result. A thread-confined `Transaction` retains its
original catalog generation and reads its private working catalog once it has
staged writes. A failed statement keeps earlier successful statements in that
transaction intact.

The lexer and parser produce an owning syntax tree. The SQL entry points can
reuse a single immutable syntax tree per thread for SQL of up to 1,024 bytes.
A cache hit requires an exact match of the SQL bytes. Execution binds names,
types and parameters against the catalog visible to the call. Results own the
returned values.

`SELECT` binds a single source relation, including an optional alias and qualified
references. It supports `WHERE` before grouping, `HAVING` on groups, and `DISTINCT`
on projected rows. Expressions include `CASE`, scalar and row predicates,
temporal `OVERLAPS`, `LIKE`, bounded `SIMILAR TO` and Boolean truth tests.
The SQL frontend types are described in @ref api_sql.

The executor can borrow shared row deltas and immutable column segments. Eligible
shapes use checked key probes, column bounds or bounded parallel scans. An
ordinary file snapshot with validated ascending BIGINT primary values can use an
ordered lookup. An ordered consolidated segment with no remaining delta can
also supply an eligible BIGINT primary-key probe. A complete consolidated BIGINT
column can answer an eligible `SUM` from metadata when the bounds establish safe
integer accumulation and the query accounts for the required work.

The v2 paged layout can serve an eligible point `SELECT` from its cached index
and record pages. That probe tries the commit mutex without waiting and verifies
that the pinned catalog is still current. Older snapshots, private writes and
unavailable probes use the corresponding immutable or private SQL row view.

## Catalog and commit authority

A catalog maps table names to schemas, row deltas and optional immutable column
segments. A committed generation shares unchanged backing data with older
snapshots where the representation permits it. Explicit `Database::consolidate()`
rebuilds the column base of eligible tables from their base and delta rows, then
commits the result through the same authority. See @ref database_schema for the
logical catalog and storage modes.

A write commit takes the commit mutex and checks the revisions of observed
tables if the published generation advanced. It merges changes to disjoint
tables when their dependencies still match. The writer validates the candidate
and allocates the publication node before crossing the persistence boundary.
In memory mode it publishes directly. In file mode it uses the appropriate
complete catalog, fixed-width point patch or sparse paged-image path, then
publishes the new immutable generation after storage acknowledges success.
Transactions that already pinned a generation can retain it.

The ordinary commit path still encodes the full candidate catalog when a
point patch or sparse paged update is ineligible. A small WAL can therefore
accompany a full catalog traversal. Eligible fixed-width updates prepare the
modified byte ranges and the new generation, while an eligible paged update
can replace same-size records on affected pages while keeping its index. File
open materializes a checked catalog before SQL execution in either layout.

@image html commit.svg "Normal write commit and its storage barriers"

[Open diagram as SVG](commit.svg)

A definite pre-arm storage rejection leaves the published generation intact.
A returned failure after WAL arm is `indeterminate`. The file-backed owner
rejects further reads and retries until close and reopen. A read-only commit
normally just ends the transaction.

## File open and recovery

`Database::open()` admits the v2 main file and its WAL, then decodes and checks
the complete catalog before making it available to SQL. A complete WAL can be
replayed only after validating the target payload. Recovery applies its frames
and completes root publication and WAL retirement. Darwin requests
`F_FULLFSYNC` for the file synchronizations in the diagram. See @ref storage_format
for the wire layout and recovery rules.

The default v2 writer uses an ordinary catalog payload. The opt-in
`DatabaseOptions::enable_paged_bigint_rows` enables a bounded alternative for
one nonempty `ROW` table with a nonnullable BIGINT primary key and no column
base. It admits up to 512 rows, subject to the inline record capacity of up to
eight pages, and uses one index leaf. Both layouts use the same v2 container and
WAL. Reopening an existing paged catalog keeps the write preference active for
that owner. The v3 file, page and offline-import components are internal. Live
SQL open, commit and recovery still use v2.

## Source map

| Responsibility | Source |
| --- | --- |
| SQL entry points, transaction state and commit | `src/core/database.cpp` |
| Tokenization, parsing and evaluation | `src/lexer/lexer.cpp`, `src/parser/parser.cpp`, `src/execution/executor.cpp` |
| Catalog owners and default codec | `src/core/state.hpp`, `src/catalog/catalog_codec.cpp` |
| Bounded paged catalog and record replacement | `src/catalog/paged_catalog.cpp`, `src/catalog/paged_row_replacements.cpp` |
| WAL write, replay and retirement | `src/storage/snapshot_file.cpp` |
| Native I/O and full synchronization | `src/platform/darwin_file.hpp` |
