# Bound SELECT range predicates

- Status: [I] refinement of ordinary SELECT predicate evaluation.
- Requirements: GFS-SQL-001, GFS-OPT-001, GFS-PERF-RSS-001.
- Authorities: [executor](frontend-tooling.md), [borrowed input](borrowed-select-input.md).
- Source and oracle: `src/execution/executor.cpp`, `tests/engine_tests.cpp`.

Use the [operational model](../operational-model-v1.md) with states `Bound`,
`Admitted`, `Row`, `Charged`, `Decided`, `Rejected` and `Fallback`, and
`Q0={Bound}`. The statement owns the bound input lifetime. The refinement
borrows the original schema, AST literals and call arguments. It adds no
state retained after the statement and never skips ordinary binding.
It applies to published or private input in memory or file mode. The matcher
runs on the caller, including when a SELECT uses workers to materialize input.

| State and guard | Transition and outcome |
| --- | --- |
| `Bound`, root `AND` joins two direct inequalities against one column | Resolve the existing ordinal. Admit a lower and an upper bound with operands of the column's exact BIGINT or TEXT type. Normalize column-right comparisons and retain each inclusive or exclusive endpoint. |
| `Bound`, incompatible root, operands, domains or endpoints | Enter `Fallback` and keep the ordinary matcher. This covers computed leaves, NULL bounds and mixed numeric comparisons. |
| `Admitted`, next row in the existing scan | Enter `Row`. Charge the seven original node visits. Borrow one cell at the bound ordinal from base, delta or materialized input. |
| `Row`, cell is NULL | Enter `Decided` with no match. Both original inequalities are unknown and neither compares text bytes. |
| `Row`, TEXT cell | Charge the sum of the two shorter byte lengths, each divided by 64 separately. Each term is bounded by the maximum admitted text length. |
| `Row` or `Charged`, insufficient work | Enter `Rejected` with the original statement work error before projection, grouping or output. The original expression has no competing failure between these charges. |
| `Charged`, valid cell | Compare the signed integer or bytewise text to its bounds. The row matches precisely when both inequalities hold. A failed bound lets the physical comparison omit the other bound after both charges have been settled. |
| `Decided`, scan continues or stops | Keep encounter order, grouping, projection and result-window behavior. A short streaming request settles no predicate work after the existing stop point. |

Each admitted inequality is total over non-NULL cells and needs no dynamic
evaluation. Same-type signed and bytewise comparisons use the existing order.
Combining the charges preserves the first diagnostic because the original
visits and text comparisons are pure and the work counter is private to the
statement. Two empty or inverted bounds are evaluated without signed endpoint
arithmetic. Text comparisons preserve embedded NUL and non-UTF-8 bytes.
Rejection discards private result state and releases its borrows with the
statement. It changes no transaction or file state and requires no retry.

For `N` visited rows and `C` bytes inspected during the comparisons, runtime
is `O(N + C)` in the worst case, with `O(1)` matcher scratch and no auxiliary
scan buffer, retained index, I/O or participants. Root recognition is bounded
by the two children and schema lookup. Rejection of the shape adds only that
fixed recognition and lookup to the existing scan or failure. The row and
text size limits bound the work and resource use on skewed input.

Compare direct and deliberately generic forms, including reversed operands or
bounds, NULL cells and parameters, signed extrema, binary text, mixed input
representations, streaming windows and the text work limit before a possible
projection failure. Native Release observations pair matched rows, parameters
and exact outputs before comparing latency and memory.
