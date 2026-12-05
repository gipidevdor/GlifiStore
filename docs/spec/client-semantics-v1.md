# C++ API and transaction semantics v1

This specification covers the relational prototype. The old TCP protocol and client
SDK semantics are retired by [ADR 0001](../adr/0001-relational-htap-reset.md).

## Ownership and failures

The public include is `<glifistore/database.hpp>` and the namespace is `glifistore`.
Fallible operations return `Result<T>` (`std::expected<T, Error>`). Results own row
values; they do not borrow storage pages or the caller's SQL text. Standard memory
allocation failures can still throw; a Result API is not a blanket no-throw promise.

`Row::get<T>(index)` returns `Result<std::reference_wrapper<const T>>`, without
copying the stored value. An invalid index or mismatched type returns
`invalid_argument`; the accessor performs no conversion. Supported types are the
exact Value alternatives: `std::monostate` for SQL NULL, `std::int64_t`, `double`,
`std::string`, `bool`, `Date`, `Timestamp`, `Decimal`, `Time`, `TimeWithZone`,
`TimestampWithZone`, `YearMonthInterval` and `DayTimeInterval`.

After checking the Result, `cell->get()` accesses the borrowed const value. This
reference stays valid only while the owning row/value remains alive and unchanged
at the same location. Row/value mutation, relocation or destruction can invalidate
it. A reference wrapper does not extend a row or result lifetime; retain the owning
QueryResult before retaining a reference obtained from it.

Errors distinguish syntax, unsupported operations, invalid arguments, constraints,
write conflicts, I/O, corruption, busy files, bounds, closed transactions and
indeterminate outcomes. A conflict means the optimistic write snapshot cannot be
committed. An indeterminate persistence error requires reopen/reconciliation; retry
must not assume the first commit rolled back.

Allocation exhaustion during open, transaction creation, statement evaluation or
the private merge of disjoint writes returns `limit`. Statement rejection keeps
earlier private writes. A rejected merge keeps the transaction active for retry
or rollback. The diagnostic may be empty when memory for it is unavailable.
Once the authority observes an indeterminate commit, its reopen requirement
keeps the `indeterminate` code even when memory is exhausted.

A mutation may return `limit` as soon as the remaining statement cannot fit the
admitted catalog. An INSERT checks its target cell count after column and row
admission and before allocating its VALUES rows. An UPDATE checks the bytes of
retained TEXT replacements in evaluation order and stops when those bytes alone
exceed the snapshot limit. Rejection preserves preceding successful statements.
[Mutation staging model](models/borrowed-select-input.md#private-mutation-staging-bounds-i)

A database file has a single live owning handle/process through the storage lock.
Applications needing concurrent work share one open database and use distinct
transactions. Transactions themselves are thread-confined unless documented otherwise.
The same handle must not be moved or destroyed concurrently with its use. Shared
database state and immutable snapshots retain their own lifetimes across distinct
transaction operations. See [concurrency v1](concurrency-v1.md) for exact ownership,
resource and progress bounds.

Database filenames conventionally use `.gsdb`; the separate WAL appends `.wal`.

The active persistence container is [version 2](storage-v2.md), with changed-page
redo images. An existing main outside the physical bounds or without a valid v2
root returns `corruption` before opening its WAL. The main and any existing WAL
are preserved byte-for-byte. The SQL catalog is encoded and compared as a
complete in-memory payload. Record-level incremental serialization remains open.
`:memory:` opens an independent nonpersistent database. File extension alone is not
authority: the versioned file magic and checksums determine whether a file is valid.

## Parameter binding

`execute` accepts typed scalar arguments or a range convertible to
`std::span<const Value>`, including `vector<Value>`, arrays and mutable/const spans.
`query` accepts the span form. The variadic overload is constrained to supported
scalar types so it cannot capture an entire parameter range as one value.
When `execute` receives a single `Value` lvalue, it borrows that cell until
the call completes. Keep the lvalue alive and unchanged during execution.
Exact decimal, calendar, clock and interval types retain their identities when
passed directly to `execute` or placed in a `Value` span for `query`.

Signed integer parameters map to BIGINT. Unsigned integers map to BIGINT only when
they fit in `int64_t`; larger values return `invalid_argument`, without Boolean
conversion or truncation. Boolean arguments remain Boolean. Floating arguments map
to DOUBLE and non-finite values are rejected by execution. Text parameters are
bounded to 1 MiB. Null C string pointers and `nullptr` bind SQL NULL. A non-null
pointer must designate valid null-terminated storage accessible through the
bounded scan. A character array is scanned only within its known extent and
the byte limit plus one. An array within the limit without a terminator returns
`invalid_argument`. An unterminated prefix beyond the limit returns `limit`.
Use an explicit `string_view` for TEXT with a provided byte length. A binding
error leaves the statement unapplied.

For a typed argument convertible to `std::string_view`, the variadic adapter
uses that view as TEXT. String lvalues are checked before copying and string
rvalues can transfer their storage after checking the byte limit.
The variadic adapter also checks TEXT inside a `Value` before copying that
cell. This check occurs in argument order before the statement starts and can
precede SQL syntax checks. A moved `Value` and cells borrowed through a span
retain the statement's ordinary validation order.

SQL parameter validation returns `invalid_argument` if a caller-supplied
`Value` has no active alternative after an exception. An active `monostate`
represents SQL NULL.
Allocation failure during variadic binding returns `limit`. Another exception
from a user conversion returns `execution` before the statement runs. If
allocating the error message fails, the adapter returns the same code with an
empty message. Earlier arguments passed by move can already have transferred
their storage.

## Snapshots and commits

A transaction pins the committed generation present when it begins. Its own changes
are visible to it. Other commits do not change its snapshot. Commit publishes one
new generation after the persistence boundary succeeds. An unfinished transaction
rolls back when destroyed; rollback discards private state and does not write a
compensating transaction.

The conflict unit is a table. Transactions track observed and written table names;
a writer rejects changed existence/revisions for its dependencies at commit. Writers
from the same snapshot may both commit when their table dependencies are disjoint:
their written tables are merged into the latest catalog. Reads inside either
transaction retain the original snapshot plus that transaction's own changes.
Failed database-dependent statements conservatively record observations as well.
At most 256 distinct table names may be observed per transaction; excess returns
`limit` before applying a new statement. Same-table writers still conflict, including
writes to different rows. Commit persistence/publication remains ordered under one
mutex. See [ADR 0013](../adr/0013-concurrent-table-writers.md) and the
[operational model](models/concurrent-table-writers.md). This is not per-record MVCC
or a general serializability/performance claim. Read-only transactions must not
manufacture a new write generation.
Explicit consolidation depends on the `COLUMN` and `HYBRID` tables with a
nonempty delta in its captured snapshot. It publishes their new layouts
together. Other tables retain their revisions, so disjoint writers can commit.
If allocation fails during consolidation preparation, it returns `limit` and
discards the private column segments before entering commit.
Successful commit, conflict rollback and explicit rollback release snapshot and
database ownership. Keeping an inactive transaction handle alive therefore does
not by itself retain an old generation or the file lock. Result rows remain owning
values independent of transaction lifetime.

Snapshot acquisition does not take the commit mutex. A transaction beginning while
another writer performs persistence I/O may pin the earlier committed generation.
The new generation becomes visible only after persistence succeeds and publication
occurs. At most 128 acquisitions can hold hazard slots simultaneously, with at most
16 pointer-validation attempts per acquisition; exhaustion returns `busy`. These
limits do not cap the number of already pinned transactions.

Indeterminate commit outcomes poison atomic database health. New snapshot acquisition
checks that state before and after pinning, and an operation observing poison fails
with the indeterminate outcome contract. Already running operations are not forcibly
cancelled. Open rejects targets without lock-free native publication/health metadata;
shared ownership, allocation and complete query operations have no lock-free promise.

## Paged file option

Set `DatabaseOptions::enable_paged_bigint_rows` when opening a file to prefer
the bounded paged catalog. It admits one nonempty ROW table with one BIGINT
primary key and up to 512 rows across at most eight record pages. Rows that
fit the original three-page layout keep that encoding. Same-length row
replacements with stable keys can update only metadata and touched record
pages. Tables outside the paged bounds use ordinary encoding and the existing
SQL limits.
Opening a paged file retains the preference for that owner. The reader
accepts ordinary and paged files with either option setting. Earlier readers
reject unsupported catalog versions. [Paged catalog contract](models/multipage-paged-commits.md)

## Parallel engine options

`Database::open(path, DatabaseOptions)` accepts `max_workers`, counting the caller.
The default zero selects at most eight participants from the reported hardware
concurrency, with a minimum of one; one is serial, and explicit bounds two through
sixteen are accepted. A greater value returns `invalid_argument`.

Explicit consolidation builds independent columns. The following modes are
enabled by `Database::open(path)` and by default-initialized options. They use
one lazy per-database executor.

- `enable_parallel_select_scans` builds eligible fixed-width projections,
  evaluates bound BIGINT comparisons and NULL tests, and counts present values
  for direct `COUNT(column)` expressions, including in large groups. The caller
  retains SQL work charging, pagination and expression error ordering.
- `enable_parallel_consolidation_ranges` splits tall columns into disjoint row
  ranges when there are spare worker slots, including on one-column tables.
- `enable_parallel_snapshot_pages` compares old and new logical pages before
  a full file commit. The caller collects changed pages in ascending order and
  performs the existing persistence sequence.
- `enable_parallel_snapshot_checksum` computes the CRC32C of a full file
  snapshot in byte ranges, including on the first commit. The caller combines
  the partial checksums in byte order to produce the exact snapshot CRC32C.
  When page comparison also qualifies, both operations share one batch.
- `enable_parallel_wal_frames` computes frame CRC32C for eligible full commits
  in bounded windows of changed pages. The caller encodes and writes each
  frame in order using one reusable buffer, then performs synchronization.

Two additional scheduling experiments use the same executor and require an
explicit flag.

- `enable_parallel_queries` copies ranges of consolidated SELECT input into
  owned rows. The caller evaluates predicates, aggregates, ordering and paging
  on the same row sequence used by serial execution.
- `enable_catalog_wide_consolidation` runs eligible `(table, column)` tasks in
  one explicit consolidation batch, including tasks from one-column tables.
  One commit publishes the finished candidate catalog.

`parallel_thresholds` accepts positive minimum workload sizes at open. Zero
returns `invalid_argument`.

| Field | Default | Unit |
| --- | ---: | --- |
| `select_materialization_min_rows` | 256 | Rows in the consolidated base |
| `select_materialization_min_cells` | 4,096 | Cells in the consolidated base |
| `select_scan_min_rows` | 32,768 | Rows requiring comparison or a NULL test, including members of one group |
| `consolidation_min_rows` | 256 | Rows for per-table consolidation, or rows per job when splitting a column |
| `catalog_consolidation_min_cells` | 512 | Cells across eligible tables |
| `snapshot_min_shared_pages` | 256 | Logical pages shared by the old and new extents |
| `snapshot_checksum_min_bytes` | 4 MiB | Logical bytes in the successor snapshot |
| `consolidation_range_min_rows` | 32,768 | Total rows in a table eligible to split its columns |
| `select_projection_min_cells` | 65,536 | Fixed-width SELECT result cells in the selected window |
| `snapshot_wal_min_frames` | 256 | Changed pages in a full snapshot commit |

Set an individual flag to `false` to disable its schedule, or set
`max_workers = 1` to use serial execution. A busy pool admits no callbacks
for the rejected batch, and that operation continues on its caller thread.
Commit and storage I/O use the existing writer authority. See
[concurrency v1](concurrency-v1.md#bounded-parallel-engine-batches) for the
admission, ownership and failure contracts.

```cpp
const glifistore::DatabaseOptions options{
    .max_workers = 4,
    .parallel_thresholds = {.snapshot_checksum_min_bytes = 8 * 1024 * 1024},
};
auto database = glifistore::Database::open("example.gsdb", options);
```

## SQL subset

The frontend accepts one CREATE TABLE, INSERT VALUES, SELECT, UPDATE or DELETE
statement per parse. Positional `?` parameters carry typed values. Binding checks
parameter count and type. Unquoted identifiers are case-folded and string
literals preserve their contents.

SELECT supports WHERE, GROUP BY and HAVING with COUNT, SUM, MIN
and MAX. HAVING evaluates a nullable Boolean over each group and emits only
groups for which it is TRUE. Without GROUP BY it tests one global group, also
when WHERE leaves no rows. Bare column references outside aggregates must use
grouping columns. MIN and MAX ignore NULL, preserve the first representation
of an equal extremum and return NULL on empty or all-NULL input.

Scalar comparisons include `[NOT] BETWEEN` with optional `ASYMMETRIC` or
`SYMMETRIC`, `IS [NOT] DISTINCT FROM` and Boolean tests
`IS [NOT] TRUE|FALSE|UNKNOWN`. BETWEEN includes its endpoints and follows
SQL's three-valued logic. The distinct predicate and Boolean tests always
return TRUE or FALSE, including on NULL. Use parentheses around a comparison
result to compare it again. A Boolean truth test can follow a comparison directly.
When using a logical NOT expression as a scalar operand, enclose it in
parentheses. See the [scalar comparison model](models/sql-comparison-predicates.md),
[HAVING model](models/sql-having.md) and [MIN/MAX model](models/sql-min-max.md).

Scalar expressions also admit searched `CASE WHEN predicate THEN value` and
simple equality `CASE operand WHEN key THEN value` with optional ELSE and
required END. The engine binds every arm, checks one common non-NULL result
type and evaluates only the selected result. A missing ELSE produces NULL.

`IN` and `NOT IN` admit nonempty parenthesized scalar lists. Each evaluated
operand is checked in source order. A match determines the Boolean result.
When no value matches, a comparison with NULL yields UNKNOWN for either form.
`LIKE` and `NOT LIKE` accept UTF-8 TEXT, with case-sensitive character matching.
Percent matches any sequence, underscore matches one Unicode scalar, and
ESCAPE recognizes one character used before percent, underscore or itself.
See the [CASE model](models/sql-case.md), [IN model](models/sql-in-list.md)
and [LIKE model](models/sql-like.md).

Use `(x, y)` or `ROW(x, y)` as operands of row predicates. Tuple comparisons,
BETWEEN, IN value lists and DISTINCT FROM require operands of the same degree
with comparable fields. Ordering is lexicographic. A mixed NULL and non-NULL
tuple satisfies neither IS NULL nor IS NOT NULL. Tuple fields stay scalar and
the result of a predicate is a scalar Boolean. [Row predicate model](models/sql-row-predicates.md)

`(start, end) OVERLAPS (start, end)` compares periods on a common datetime
axis. A pair may specify an admitted interval as its second field. Reversed
endpoints are ordered chronologically, equal endpoints represent an instant,
and two nonempty periods that only touch at an endpoint are disjoint. Missing
endpoints follow three-valued logic. [OVERLAPS model](models/sql-overlaps.md)

`SIMILAR TO` and `NOT SIMILAR TO` match the whole UTF-8 subject. They accept
Unicode literals, percent and underscore, alternation, grouping, repetition
with `*`, `+` or `?`, bounded bracket sets and one Unicode ESCAPE character.
Brace quantifiers and named character sets produce an unsupported diagnostic.
The pattern and automaton caps are specified in the [SIMILAR TO model](models/sql-similar.md).

SELECT accepts a table alias with optional AS. The alias supplies the qualifier
for source columns and `alias.*`. Without an alias the table name qualifies
columns. Qualified references can appear in projections, WHERE, GROUP BY,
HAVING and ORDER BY. The catalog still resolves the original FROM name.
See [SELECT relation scope](models/sql-select-relation-scope.md).

SELECT ALL is the default. SELECT DISTINCT compares the complete projected
row, treats NULLs as equivalent for duplicate elimination and keeps the first
representative. OFFSET and FETCH count distinct rows in a DISTINCT query.
When an unquoted column named `all` or `distinct` appears directly after SELECT
and before `+` or `-`, quote the name to select the column interpretation.
See the [SELECT quantifier model](models/sql-select-quantifier.md).

SELECT can sort by one or more projected column names or explicit aliases using
`ORDER BY name [ASC|DESC] [NULLS FIRST|LAST]`. Commas separate keys. Earlier keys
take priority, and a key must identify exactly one selected column or alias.
A qualified sort key identifies a directly projected source column, including
one with a projection alias.
Ascending direction and NULLS LAST are the defaults. TEXT uses bytewise ordering
and BOOLEAN sorts false before true in ascending order. Rows equivalent on every
key have unspecified relative positions. Include a distinguishing key for a
deterministic order within a snapshot.

SELECT accepts `OFFSET count ROW|ROWS` and `FETCH FIRST|NEXT [count] ROW|ROWS ONLY`
after WHERE, GROUP BY, HAVING and ORDER BY. Either clause may stand alone. When both
appear, OFFSET comes first. A count is an unsigned decimal token in BIGINT range or a
positional `?` bound to a nonnegative BIGINT. Omitted FETCH count means one.
Explicit zero FETCH returns empty rows with the selected columns. Wrong parameter
types, negative counts supplied as parameters and incorrect parameter arity
return `invalid_argument`.

Paging counts filtered result rows or completed groups. For example,
`SELECT client, COUNT(*) AS n FROM invoices GROUP BY client ORDER BY n DESC, client FETCH FIRST ROW ONLY`
returns one aggregate result while counting every row in its group. An ordered
query with positive FETCH evaluates and bounds all candidate projections before
applying OFFSET and FETCH. The candidate caps are 100,000 rows, 1,000,000 cells and
64 MiB of accounted result bytes. Table widths, expanded SELECT projections and
ORDER BY admit up to 10,000 columns/keys. The parser admits up to 8,192 expression
nodes and 128 levels in each expression tree. Each grouping, DISTINCT or ordering key
examined during comparison draws from the existing 10-million-unit statement
work budget. TEXT comparisons in expressions, grouping and ordering also charge
for potential shared-prefix comparisons. An unordered SELECT ALL skips
projections before its OFFSET. An unordered SELECT DISTINCT projects those
rows to resolve identities and can stop once its distinct FETCH is complete. See the
[ordering model](models/select-ordering.md) and
[paging model](models/frontend-tooling.md#select-result-window-contract-i).

Scalar types include BIGINT/INTEGER, DOUBLE PRECISION/DOUBLE/REAL, TEXT/VARCHAR,
BOOLEAN, DATE, TIME, TIMESTAMP, INTERVAL and DECIMAL/DEC/NUMERIC. The native API
accepts and returns owning typed values. NULL uses the existing three-valued expression
rules. Primary keys are non-null and unique. Explicit `NULL` conflicts with
`PRIMARY KEY` in either declaration order.

- DATE uses the proleptic Gregorian calendar in years 0001–9999. A typed
  literal uses `DATE '2000-02-29'`.
- TIME and TIMESTAMP use microseconds. The bare declarations and their
  WITHOUT TIME ZONE forms store civil values. Examples are `TIME '12:34:56'`
  and `TIMESTAMP '2000-02-29 12:34:56.123456'`. A declaration such as
  `TIMESTAMP(3)` sets the fractional seconds precision. The range is zero
  through six. Assignment requires exact representation at that precision.
- The WITH TIME ZONE declarations accept literals with numeric offsets
  through ±14:00, such as `TIME '01:00:00+01:00'`. They normalize to UTC
  and compare by normalized value. TIME wraps at midnight. TIMESTAMP checks
  years 0001–9999 after normalization. Output displays the normalized value
  with `+00:00`. `ts AT TIME ZONE 'Europe/Rome'` converts a civil TIMESTAMP
  to a zoned instant or an instant to a civil TIMESTAMP in the named zone.
  Binding uses the native macOS rule inventory. A nonexistent or ambiguous
  civil time returns an error. Reopened values retain their stored coordinates
  across platform rule updates.
- `INTERVAL YEAR TO MONTH` stores signed months. `INTERVAL DAY TO SECOND`
  stores signed microseconds. Literals can use individual or consecutive
  fields in either family, such as `INTERVAL '14' MONTH` and
  `INTERVAL '-1 02:03:04.5' DAY TO SECOND`. Column declarations admit the
  same qualifiers. `INTERVAL DAY(3) TO SECOND(2)` admits up to three
  leading digits and two fractional digits. An interval assignment must
  fit its declared leading field and resolve exactly at its last field.
- DECIMAL defaults to precision 18 and scale 0. Declarations accept
  precision 1–18 and scale 0–precision. `CAST('12.30' AS DECIMAL(8,2))`
  constructs an exact value. Casts accept decimal text, BIGINT, DECIMAL and
  NULL. DECIMAL columns accept DECIMAL and BIGINT and retain the declared
  scale. Exact conversions reject overflow and discarded nonzero digits.

These scalars support typed comparison, predicates, grouping, ordering, COUNT
and primary keys. DECIMAL supports unary sign, addition, subtraction, SUM,
multiplication, division and `ROUND(value[, scale])`. Addition, subtraction and
SUM align to the greatest operand scale. SUM follows encounter order.
Multiplication starts with the sum of operand scales, with eighteen fractional
places at most. It can remove redundant fractional zeros to fit the coefficient.
Division uses the greatest of six and the two operand scales.
ROUND uses scale zero by default and accepts BIGINT scales from 0 to 18.
When one of these three operations drops fractional digits, it rounds to
nearest with ties away from zero. The coefficient limit is eighteen digits.
Unadorned decimal-point and exponent literals retain DOUBLE semantics.

Intervals support same-family addition, subtraction and SUM, and exact
multiplication and division by BIGINT. A calendar month shift clamps to the
last day of the resulting month when needed. A day-time shift on DATE
produces a civil TIMESTAMP and a shift on a clock time wraps at midnight.
Subtracting two datetimes of the same type produces a day-time interval.
Zoned calendar arithmetic applies to the normalized UTC coordinate.
[Temporal operations model](models/temporal-operations.md)
[Decimal operations model](models/sql-scalar-completion.md)

### Relational queries and search

| SQL form | Observable behavior |
| --- | --- |
| `[INNER] JOIN`, `LEFT/RIGHT/FULL [OUTER] JOIN`, `CROSS JOIN` and comma-separated sources | Qualified joins accept `ON` or `USING`. Each TRUE match contributes one row per pair. Preserved unmatched rows receive NULLs for the absent side. Explicit joins bind before commas. Parentheses group joined operands. A SELECT block admits 64 named or derived sources. Each materialized join stage admits 100,000 rows, one million cells and 64 MiB of accounted payload. [Join model](models/relational-joins.md) |
| `JOIN … USING (column, …) [AS alias]` and `NATURAL [INNER\|LEFT\|RIGHT\|FULL] JOIN` | Compare named keys with ordinary typed equality. NATURAL uses common visible column names in left operand order. A bare `*` exposes merged keys once, followed by the remaining left and right columns. Qualified references and stars still expose the original operand keys. The optional USING alias qualifies only the merged keys. [Join model](models/relational-joins.md#visible-columns-and-matching) |
| Named tables and `(SELECT …) [AS] alias` as FROM operands | A derived SELECT binds independently against the same snapshot and parameter sequence. A table correlation name hides the base name. A named or derived table alias may supply a parenthesized column list with one distinct name per column. |
| `LATERAL (SELECT …) [AS] alias` | The SELECT can use columns supplied by earlier comma operands and by the left side of an enclosing join. Local names take precedence. Each supplying row runs the dependent SELECT with its own captured values. A LEFT join emits a NULL-extended row when no candidate satisfies the join condition. A RIGHT or FULL join rejects a lateral dependency on that join's left operand. [LATERAL model](models/sql-lateral.md) |
| Scalar `(SELECT …)`, `EXISTS`, `IN` and `NOT IN` subqueries | Each inner SELECT resolves its own FROM names on the same snapshot. A scalar subquery requires one result column and returns NULL on zero rows. Multiple rows cause a cardinality error. An empty IN result yields FALSE even for a NULL probe. A nonempty result with a NULL and no match yields UNKNOWN. A statement admits 16 nested SELECTs and four nested levels, including derived tables. [Subquery model](models/sql-subqueries.md) |
| `ROW_NUMBER()`, `RANK()`, `DENSE_RANK()` | An inline OVER clause accepts PARTITION BY and ORDER BY on source columns. Rank functions require ordering, preserve peer ties and restart at one per partition. ROW_NUMBER accepts an empty specification. Window ordering determines the calculation. An outer ORDER BY specifies delivery order. [Ranking model](models/sql-ranking-windows.md) |
| `op ANY/SOME/ALL (ARRAY[…])` | Compare a scalar or a ROW with enumerated values of matching degree. The empty array gives FALSE for ANY/SOME and TRUE for ALL. Elements and comparison results follow the ordinary typed NULL rules. [Structured predicates](models/structured-predicates.md) |
| `IS [NOT] JSON` and `JSON_EXISTS(document, path)` | Validate a TEXT document, optionally testing VALUE, OBJECT, ARRAY or SCALAR. Follow a literal strict path through named members and zero-based subscripts. SQL NULL produces UNKNOWN. A path reaching JSON null exists. [Structured predicates](models/structured-predicates.md) |
| `FULLTEXT_MATCH(document, query)` | Test whether every distinct search term occurs as a whole term in the document. Terms may appear in any order. For non-NULL inputs the scan validates UTF-8, folds ASCII case and preserves accents. An empty set of search terms yields FALSE. [Text search model](models/sql-fulltext-match.md) |

```sql
SELECT c.id, o.order_id,
       ROW_NUMBER() OVER (PARTITION BY c.id ORDER BY o.order_id) AS position
FROM clients AS c
LEFT JOIN (SELECT client_id, id FROM orders) AS o (id, order_id) USING (id)
WHERE c.id IN (SELECT client_id FROM subscribers)
ORDER BY c.id, order_id;
```

A LEFT join can select the greatest order ID for each client and retain a row
for clients with no orders.

```sql
SELECT c.id, o.order_id
FROM clients AS c
LEFT JOIN LATERAL (
    SELECT id AS order_id FROM orders
    WHERE client_id = c.id
    ORDER BY order_id DESC FETCH FIRST ROW ONLY
) AS o ON TRUE
ORDER BY c.id;
```

Within a lateral SELECT, direct `GROUP BY` and qualified `ORDER BY` keys and
the column keys of ranking windows refer to local sources. A projected
correlation can be sorted by its output name or alias. Expression subqueries
bind independently, including inside the lateral SELECT.

Every syntactically referenced source table counts toward a writing
transaction's existing read dependencies, including a table inside a skipped
branch. See [ADR 0041](../adr/0041-relational-read-dependencies.md).
Partitioned joins, correlated expression subqueries, named windows, explicit
window frames, foreign keys, stored ARRAY/JSON/ROW columns and full-text indexes
remain open.

ROW, COLUMN and HYBRID are physical intent metadata. AUTO must return unsupported
until the policy and migration protocol are implemented. A single statement is
atomic: a validation error on a later row cannot retain earlier rows from that
statement inside the transaction.

## Scope limits

The engine uses bounded input, catalog/snapshot sizes and parser recursion. These
bounds are prototype resource controls, not a multi-tenant admission system.
The independent [Foundation pager](pager-foundation.md) and its buffer pool are
verified separately; the SQL engine does not yet use them as its persistence path.
Result ordering is unspecified without ORDER BY. An ordered query currently
sorts its bounded projected rows in memory.
