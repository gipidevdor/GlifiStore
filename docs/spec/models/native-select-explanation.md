# Native SELECT explanation [I]

Refines GFS-SQL-001 and the [frontend model](explicit-sql-preparation.md).
The public operation is `Database::explain(input, parameters)`, accepting text
or immutable syntax. It shares the ordinary autocommit read health and root
selection, parameter admission and first binder failure. It admits SELECT
only. A moved caller or moved program retains its ordinary closed result.
There is no SQL grammar or file format addition.

| Guard | Transition and outcome |
| --- | --- |
| Memory catalog pinned | Borrow the catalog and run the actual statement binder under its normal work guard. | Bound block and source tree or first checked rejection. |
| File owner and ordinary scalar admission | Use one lane, shared file exclusion and a checked snapshot. Open the reached schema and invoke ordinary scalar binding. | Scalar root and table with guards for execution-time choices. |
| Relational or nested paged source | Use the reached source authority and ordinary relational binding through the existing root plan. | One bound tree under the ordinary schema and parameter guards. |
| Valid plan before executing its root | Verify the completed positional domain. Emit deterministic owning rows in preorder, assigning zero-based step ordinals and parent edges. | Logical planning observations only, or an ordinary count or checked output error. |
| Declined plan, capacity or allocation failure | Drop the entire private answer under normal owner cleanup. Preserve the first reached failure. | No row effects or SQL publication. |

The five columns are `step`, `parent`, `operator`, `keys`, `detail`.
Use BIGINT for step, parent and count of direct equality keys. A root has
NULL parent. The two labels are bounded native TEXT. Use only a small
fixed vocabulary independent of caller text. Report direct and derived
operands, the bound join family, admitted keys and dependency. Explicitly
label guarded alternatives. Actual cardinality, NULL positions, cache
contents, file health, spill, work and retained resources can change the
chosen route. Do not invent estimated rows, costs, selectivity or a
promised physical algorithm. Visit the root and its bound FROM operands,
descending into derived blocks, left before right. Expression subqueries
undergo their ordinary binding checks. This version excludes their private
plans from the output, including blocks whose descriptions survive without
a retained plan in the memory binder.

| Operator | Detail at the binding frontier |
| --- | --- |
| UNION ALL | `append` with zero keys. Both bound SELECT branches are children, even when one produces no rows. |
| SELECT | `empty` when the bound remaining count is zero. Otherwise `cardinality only` for a join counted without storing rows or a relational paged table counted without materializing its cells. Use `guarded pair fold` for the paged terminal fold candidate. All other roots use `runtime guarded`. |
| TABLE | `guarded primary probe` or `guarded pair probe` when the ordinary scalar paged binder admits that lookup. Otherwise `access guarded`. |
| DERIVED | `independent` or `correlated` from the actual dependency set. Its single child is the bound SELECT. |
| INNER JOIN, LEFT JOIN, RIGHT JOIN, FULL JOIN, CROSS JOIN | `dependent right` if right binding captures the left operand, otherwise `ordered keys` for the bound key matcher, `guarded equality, fallback pairs` or `guarded equality plus range, fallback pairs` for the signed conjunction preview, `predicate pairs` for a general predicate, or `product` when there is no condition or key. |

Count only admitted equality components, excluding the optional range
lane. A dependent right side still tests admitted keys on individual
pairs, without an independent ordered matcher. Binding keeps
both source nodes even when FETCH suppresses all visits. Guarded previews
can decline on work, size, NULL, representation or storage limits. The
ordinary pair evaluator retains the original predicate and error order.
The root parameter count check follows all binding and precedes any
output allocation. Apply the ordinary row, cell and value byte accounting
to every emitted row. A paged explanation needs no shared operator row
credit. Scope, cursor and epoch borrows end before the owning answer escapes.

### Scalar paged point admission

After ordinary parameter validation, schema resolution, scalar binding and
the exact argument count, skip access binding for zero remaining rows.
For other scalar paged plans reuse the execution probe guard with the
initial work allowance. Exclude grouped, windowed, duplicate-eliminating,
nonstreaming, offset and computed projection cases. A direct equality can
borrow a checked, non-NULL operand of the indexed column type. The pair
alternative requires a registered two-BIGINT index, both checked operands
in schema order and a complete marker domain. Both guards check the high
water mark, projection width and worst predicate work before any lookup.
The test uses metadata and bound constants only. Retain no keys in the
answer. The keys field still counts join equalities only.

Ordinary execution reaches the shared guard at the original point after
earlier range alternatives, with the remaining work, preserving the
single-column lookup even before an excess-argument error. A decline keeps
ordinary range and scan processing. A positive description says nothing
about key presence or proof availability. Missing arguments and type errors
retain binder precedence. Additional probe inspection takes O(P + B + K)
time for P projections, B bounded operand bytes and K key components, with
O(K) temporary key metadata and no row or index I/O. A declined attempt
followed by execution pays that ordinary check once plus the fallback.

Opening the ordinary schema can read metadata. Stop after binding. Never
execute an index range, consume rows, create a result spool, enlist a
writer or modify transaction dependencies. A statement that would fail
while evaluating reached data can therefore still explain successfully.
The output is separate from row production and any cursor or catalog
borrows. Exclude executor-only failures such as arithmetic on a reached
row. Time includes the ordinary binder plus O(V + K + L) to describe V
visited nodes with K keys and L output bytes. Extra memory is O(V + L)
plus bounded recursive depth. The ordinary statement limits and first
error order still constrain the binding attempt. If projection cannot be
admitted, discard private rows and return the checked limit. Each caller
owns its result, with no global registry, runtime counters or retained root.

Compare durable and memory cases. Include unsupported DML, syntax and
missing bindings, typed arguments, missing and additional markers, row
arithmetic failures, supported compound keys plus a residual predicate,
derived inputs, repeated execution, outer joins and LATERAL. Check that
SELECT itself still produces the expected rows and the same reached
errors. Keep native scheduling and concurrency observations independent.
