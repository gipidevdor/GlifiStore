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
| Global aggregate, WHERE present | Evaluate all WHERE predicates in encounter order and record live ordinals in a bounded membership bitmap. This is the only WHERE pass. | One checked group count and its exact admission order. |
| Global aggregate, WHERE absent | Count live directory locators. | One group count. Payload work begins when an evaluated aggregate needs its member cells. |
| Aggregate or HAVING demands values | Restart the checked cursor over the same epoch for that expression. Visit members in encounter order and use the ordinary scalar expression and aggregate fold. COUNT star and admitted nonnullable direct counts use group cardinality. | One aggregate result, NULL or the first required expression or storage error. |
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
