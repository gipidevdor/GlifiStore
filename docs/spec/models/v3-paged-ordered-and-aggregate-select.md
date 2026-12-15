# Ordered and aggregate SELECT over V3 pages

- Status [I] implemented.
- Requirements GFS-SQL-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [checked V3 table source](v3-paged-table-read.md),
  [scalar SELECT](v3-paged-select-execution.md) and
  [ordered SELECT results](select-ordering.md).

The paged source supplies a single named table in live RowId order.
The existing SQL binder resolves aliases, scalar expressions, aggregates,
sort keys and pagination before the first row is requested. The same
cursor and owning epoch remain active through the operation, including
any restarted traversal.

| State and guard | Action | Result |
| --- | --- | --- |
| Bind an ordered or distinct scalar SELECT | Prepare names, predicates, projections, order and pagination. If FETCH is zero, return its prepared columns after the final parameter check. | Admitted shape or first SQL preparation error. |
| Streaming scalar, selected row | Preserve predicate, window and projection order. OFFSET skips eligible rows before projection. For DISTINCT, compare candidates before accepting a new owning row. | The ordinary checked row, cell, byte and work limits apply at each admission. |
| Ordered scalar, selected row | Evaluate and admit every projected candidate even when its position will fall outside OFFSET/FETCH. Use existing comparison and slicing on the bounded projection candidates. | The same reached projection failures, comparison work and ordered result as the ordinary scalar path. The source retains one row at a time. |
| Bound direct nonnullable BIGINT range with one ORDER BY on the same unary primary key | Reuse a completed small resident window only when the file owner, retained anchor, catalog, table identity, signed endpoints, direction, projection ordinals, OFFSET and FETCH agree. Charge the retained ordinary statement work and construct fresh result owners. | The exact original sequence with fresh labels. A miss takes the ordinary ordered scalar route. |
| Global aggregate, WHERE present | Evaluate all WHERE predicates in encounter order and record live ordinals in a bounded membership bitmap. This is the only WHERE pass. | One checked group count and its exact admission order. |
| Global aggregate, WHERE absent | Count live directory locators. | One group count. Payload work begins when an evaluated aggregate needs its member cells. |
| Bound scalar COUNT star, sole projection and no filter, grouping keys, HAVING, ranking, DISTINCT or ordering | Borrow a completed count only for the same file owner, retained anchor, catalog and table identity. On a miss, run the ordinary complete directory count. Evaluate the original aggregate and result window. | A freshly owned result, including zero and an empty sliced result. Only successful SQL completion can retain the checked cardinality. |
| Aggregate or HAVING demands values | Restart the checked cursor over the same epoch for that expression. Visit members in encounter order and use the ordinary scalar expression and aggregate fold. COUNT star and admitted nonnullable direct counts use group cardinality. | One aggregate result, NULL or the first required expression or storage error. |
| An evaluated direct BIGINT SUM first demands its column | Resolve the bound ordinal once. On the existing membership replay, charge both the member and expression steps before borrowing each cell. Ignore NULL and add only present integers in encounter order with checked addition. | The same read, NULL result, overflow prefix and exact work boundary as the ordinary fold. |
| A direct BIGINT SUM already succeeded for this group and source column | Reuse the exact typed value and charge the full original logical fold. The first fold must complete against the checked cursor and membership before its value enters the cache. | The same value or the ordinary logical work limit. A different column still performs its own checked fold in expression order. |
| ROW_NUMBER with an empty window specification | Admit all filtered ordinals against the ordinary window cap before evaluating projections. Charge one rank cell per selection. Replay the checked members and derive ROW_NUMBER from their sequential positions. An admitted global group uses position one. | Exact ordinary order and rank values without a retained ranking array. |
| Restart | Discard current traversal frames and counters. Keep the table, schema, epoch, page reader and remaining statement page allowance. A rejected cursor remains closed. | The next visit begins at the original directory root, with the original per-traversal locator cap. |
| Failure | Release the private cursor, bitmap and projected rows without publishing a prefix. | The first reached error. |

Bound rows, result cells and payload bytes using the ordinary result
contract. DISTINCT uses the ordinary index over admitted projected rows.
Sorting uses the same comparator and candidate container as the resident
operator. ORDER BY runs in O(N + K log K) row steps and comparisons before
accounting for per-row scalar work and compared text bytes, where N is the
input and K the admitted projected candidates. If OFFSET discards every
result, projection work still occurs and comparison is skipped. Inputs
remain page-backed. The owning output and ordered candidates are subject
to the existing result buffer limits. [Keyed counts](v3-paged-keyed-count.md)
retain each distinct grouping key and its cardinality. Paged
intermediates for sort, general keyed groups and windows, and joins
have separate acceptance obligations.

## Completed primary-key windows

The admitted predicate is the ordinary bound conjunction of one lower and
one upper limit on the same nonnullable unary BIGINT primary key.
Endpoint inclusivity and operand reversal follow its ordinary binder.
The ORDER BY slot resolves to a direct projection of that key. Its
direction matters and its NULL policy is immaterial for this shape.
Every projected value is a direct BIGINT NOT NULL cell, and all source
columns belong to the same fixed-width domain. DISTINCT, aggregation,
ranking and fallible projection expressions retain the ordinary route.
Neither encounter monotonicity nor a dense key space is assumed.

On a miss, the ordinary cursor completes the full checked read and the
ordinary comparison and slice. Capture the exact remaining work and
copy only the final resident window. No cache entry is published before
final output staging and the parameter-count check succeed. A spilled
ordered input or a window larger than 128 rows or 8192 values declines
retention. Allocation failure during optional retention is ignored.
A hit still requires ordinary parameter validation, checked catalog and
schema binding, a live epoch and ordinary SQL preparation. No storage
error on the initial scan or SQL rejection can publish an entry.
The reader contract treats checked pages under this file owner and
retained epoch as immutable. Closing the file discards all cache
entries. Publishing another generation cannot hit the predecessor's
entry, and a pinned predecessor can continue to use its exact entry.

When the ordinary reader selects every column, the admitted fixed BIGINT
shape can borrow typed scratch for one complete row in schema order.
The checked inline codec decodes all tags and cells. A declined packed
decode uses the ordinary full record decoder. The column segment reads
the same witness and all the same typed lanes in the same order. Check
the original row, cell and bytes bounds before evaluating the bound
predicate. Charge its seven units once per reached row, including a
nonmatching row. Only a matching row needs an owning SQL row for the
ordinary projector and sorter. This adds O(C) bounded scratch, avoids
per-row ownership of nonmatches and keeps the complete original input
read on a miss. A projected-lane cursor retains its own demand order.

For a source with at least eight fixed BIGINT columns, a nonempty interval
of at most 128 signed keys can settle rejection before copying every inline
payload value. Normalize admitted endpoints to inclusive
bounds only after checking signed extremes and the unsigned distance.
The selective inline decoder checks the complete record carrier, extent,
byte budget and every tag before reading the one key lane. All payload
words in this domain encode a valid signed integer. For a checked key
outside the interval, settle the same original full-width row, cell and
byte admissions and advance the same cursor. The caller charges the
original predicate work before advancing again. For a key inside the
interval, decode the complete row while the same record remains borrowed.
A declined selective decode uses the original complete reader, which
retains its first diagnostic. A failure closes the cursor and exposes no
partial output. The same admitted range can use the
[retained nonnullable segment tile](v3-durable-column-segments.md) for a
segment locator. The initial row in each such tile resolves every column
in the ordinary order. Later excluded rows in that tile settle their exact
locator witness and use the checked key without copying the other lanes.
Mixed placement chooses the segment or checked record path for each
locator. Wider intervals and empty normalized ranges retain the original
complete reader.

The selective route preserves the number and order of all storage reads.
For N rows, C source columns and K matching rows, it checks N × C tags,
decodes at most N + K × C payload words on fully inline input and adds
constant key scratch. The valid unary-key domain limits K to 128. Even
with duplicate keys in damaged content, the attempted decode and any
fallback together remain bounded by O(NC). Result admission, encounter
order, comparison count and slice stay with the ordinary operator.

An ordinary scalar TEXT range can use the same checked inline TEXT shape as
negative primary lookup. Prepare the range from the ordinary bound residual
and apply a pure binary comparison over the identified column, with the
ordinary inclusive or exclusive endpoints. The comparison borrows only a
checked record or a complete fallback row. Its results are private until the
ordinary row, cell and byte admissions succeed. A selected inline row is
materialized and admitted through the ordinary decoder on the same record.
An excluded inline row settles the same charges without allocation, then
returns its text length. A declined view uses the full decoder first.

Each successful step reports the length and either one owning selected row
or an exclusion. The executor debits the original seven units and the
combined two length charges before appending or making another read. The
same comparison and charge apply to the owning residual. The current sort,
slice, DISTINCT staging and early stop consume only the admitted rows. An
error rejects the scan before visiting any later record. Grouping and
ranking scans retain the ordinary ordinal-bearing path. All original page
requests and fallback diagnostics remain in order. With R rows, C columns,
L bytes examined by TEXT comparisons and M selected rows, the inline
strategy requires O(RC + L) validation and comparison work plus O(MC)
cell materialization and the checked matching payload bytes. Additional
strategy state is constant and does not retain record views between steps.
Actual allocation failure remains possible on paths that allocate.

The cache is serialized with the file under its commit mutex. It keeps
at most four sets of values and projection ordinals, with at most 64 KiB
of BIGINTs and 256 projection ordinals per entry. It does not pin roots
or borrow row or parameter memory. A hit takes the common binding cost
plus O(C + RC) time and O(RC) independent output space for C projection
columns and R returned rows. The hit reads only checked metadata and
avoids input data and private sort I/O. A miss adds a fixed number of
O(C) comparisons and at most one O(RC) retention copy to ordinary work.
Cache churn or unsupported queries retain the ordinary worst case.

Verify equivalent offset, fetch, direction and signed bounds on
delta and consolidated owners. Check crossed cache keys, narrow
queries over unsorted encounter order, repeated owning and paginated
outputs, retained predecessors, updated rows, and checked corruption
outside the requested interval on an uncached read.

## Aggregate replay

The scalar COUNT star path retains up to four completed cardinalities
under the file commit mutex. Each entry is constant size and does not
pin its root. The binder and cursor still check the actual table and
schema; a miss visits the entire directory under the ordinary locator,
page, row and cell guards. Only that checked traversal can establish the
count. It is never inferred from an issuance counter. An empty table
is a valid completed count. An unsuccessful traversal, final parameter
check or result staging cannot fill an entry. Zero FETCH does not demand
the directory or produce an entry.

On reuse the ordinary aggregate applies the current OFFSET, FETCH,
projection label and statement work to the retained count. Directory
visits are independent of SQL expression work. Same-owner immutable
pages and the exact retained epoch bound the proof as for completed
primary-key windows. A hit adds a bounded set of constant-size key
comparisons to common binding, without directory I/O. A miss adds
constant time and space to the ordinary live-locator traversal.
Verify zero, nonzero, changed and pinned predecessor counts, freshly
owned paged output, and a damaged uncached directory.

For N live rows, WHERE membership occupies at most ceil(N/64) words.
The initial scan ranges over all reached locators. A global scalar
aggregate retains a bounded row view and, when needed, one owning running
extremum or subtotal per active expression invocation. The statement
can also retain one fixed-size successful BIGINT SUM result and its work
charge per bound source column. An uncached aggregate replay visits each
selected ordinal in encounter order.
Total work accounts for all executed expression visits, page requests,
directory steps and decoded bytes across the initial scan and replays.
All page requests share the same decreasing allowance. Each replay has
the same bounded stack and row scratch as the original scan. Grouped keys,
keyed ranking and derived relations with shared or competing consumers
need separate execution contracts.

Verify ordered aliases, signed keys, NULLs, repeated keys, DISTINCT,
OFFSET, FETCH and zero FETCH. Verify errors in rows outside an ordered
window. Compare COUNT nullability, SUM arithmetic and MIN/MAX typed
ordering with the ordinary result. Verify keyless ranking across a
filter, an ordered result and an aggregate group. Verify WHERE error
precedence over aggregate arithmetic and a reached page failure without
a result prefix. A restart witness checks the exact page allowance and
the terminal outcome after an exhausted replay.
