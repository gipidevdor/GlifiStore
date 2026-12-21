# Scalar SELECT over a checked V3 cursor

- Status [I] implemented for the synchronous cursor.
- Requirements GFS-SQL-001 and GFS-STORAGE-001.
- Composition [checked V3 table read](v3-paged-table-read.md),
  [borrowed SELECT input](borrowed-select-input.md) and
  [ordered SELECT results](select-ordering.md).

The logical operator binds one named table and evaluates visible rows
in encounter order. Its projection names, constraints, scalar
comparison and NULL behavior follow the ordinary prepared SELECT.
The admitting SQL authority provides a privately admitted V3
cursor with checked schema under [shared file access](v3-concurrent-select.md).
It keeps the file and selected generation alive
until the SELECT returns.

| State and guard | Action and result |
| --- | --- |
| Admit | Select an ordinary named source with scalar projections and optional scalar WHERE, OFFSET and FETCH. Also admit one plain COUNT star with the same clauses. Nested sources, subqueries, DISTINCT, grouping, HAVING, ordering and ranking use the existing authority. |
| Bind | Admit parameter values before opening the cursor's source. Reuse the ordinary projection, predicate and pagination binding. Finish each earlier bind check before requesting a live row. Effective zero FETCH checks the final parameter count and returns the prepared names immediately. |
| Seek | For a bound unary BIGINT or TEXT primary-key equality, zero OFFSET and direct column projections, obtain the cursor's checked identity high water. The argument must be a non-NULL literal or parameter of the exact bound type. Admit TEXT only if the argument or the checked column length bound is shorter than one text work unit. Admit the seek only when the high water is within the SQL row cap and the maximum predicate work plus one row's column visits fits the statement work allowance. Read the checked index path and the exact matched row if present. Return zero rows after a miss only if checked directory traversal confirms absence. |
| Visit | Advance the checked cursor for one owning row. Borrow it as a one-row input only through that iteration. Evaluate the original typed predicate or its checked bound matcher and charge one ordinary visited-row predicate. NULL and FALSE skip projection. |
| Stream | Debit the offset only for a selected row. On an emitted row, use the same result extent guard and ordered per-cell work and byte checks as the resident SELECT. Stop before asking the cursor for another row once FETCH is satisfied. |
| Count | Accumulate the selected live-row count during filtered scans. An unfiltered COUNT star uses the fresh cursor's checked live-directory count and leaves record payloads unread. After traversal, evaluate the ordinary COUNT star projection through its group descriptor if OFFSET admits the single group. |
| Return | Check the final parameter count at the ordinary statement boundary and return the owned names and rows. A cursor failure, evaluation error or limit discards the private result and releases its row. |

Projection may keep a scratch value inside an expression or copy a
cell from the owning row. No such borrow reaches the next cursor step.
For unfiltered reads, OFFSET still advances the cursor through live
locators. A sequential lookup with a predicate may visit the complete
directory. COUNT star traverses the visible locators under the same
bound. A filter also reads each reached record.

The indexed case uses the ordinary signed BIGINT comparison or the
exact TEXT byte comparison and the unique key contract on the checked
index owner. TEXT comparison charges one extra unit per complete unit of
the shorter operand's bytes. The argument or column bound proves this
extra charge is zero for every value the row decoder admits, so the common
predicate budget is three visits per live row. The identity high water is an
upper bound on the number of live identities, including after any
holes from erasures. It therefore admits all work that the ordinary
predicate visits and direct projection could consume, including work
past a match when FETCH leaves the scan active. The admitted statement
has its own budget. No later operator or invocation observes its
remaining work. A hit checks the exact index path and reached record. A
miss also checks the directory and its reached records in order, and
rejects an unindexed matching key. The standard result shape,
byte and final parameter checks keep their usual order. If any seek
guard fails, use the same sequential cursor at its original position.

For `N` reached rows, `P` reached pages, `C` projected slots, and
`M` emitted rows, the cursor reads `O(P)` pages and the executor
visits `N` predicates and `MC` output slots in the reference order.
The owning result keeps its ordinary fixed row, cell and byte limits.
Additional live value storage is one decoded row and expression
scratch. The cursor owns its bounded traversal state. I/O failures
occur at the first page needed, before that row can contribute SQL
work. An indexed hit uses one bound path per key and row tree plus the
checked payload. A miss adds up to one complete checked directory traversal.

Verify paired ordered values, aliases, NULL and overflow TEXT,
expression and binding errors, malformed needed pages, zero and
short FETCH, OFFSET and COUNT across stable-identity gaps. Check that
the rejected statement exposes no prefix and that any skipped source
stays outside the cursor's visited prefix.

Check a non-first unary TEXT key in both operand orders, a short key with
an overflow projection and the work-unit boundary for unconstrained
keys. Exercise a cold hit that leaves an unrelated row page unread and a
miss that requires the same page. Confirm that accepted parameter counts,
the ordinary long-key route and the owning and paged result boundaries
keep their existing diagnostic order.
