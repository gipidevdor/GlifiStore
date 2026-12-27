# Borrowed direct-column DISTINCT tuples

- Status: implemented
- Requirements: GFS-SQL-001, GFS-PERF-RSS-001
- Authorities: [set quantifiers](sql-select-quantifier.md), [borrowed SELECT input](borrowed-select-input.md)

The states are Bound, Visit, Probe, Retain, Emit, Fallback and Reject.
The statement retains its catalog, chosen input rows, bound projections,
result vector, DISTINCT index and logical work budget until completion.
The borrowed mode applies to one through sixteen direct bound projections
from an input with stable cell addresses. An input backed by native packed
delta cells may require a temporary `Value`; such input and computed or
wider projections use the existing owning candidate. Output rows always
own their values.

| State and guard | Action and outcome |
| --- | --- |
| Bound, eligible projections and input | Enter Visit with a scratch array of cell addresses. |
| Visit, selected row | Charge each projection step and its result bytes in the original order. Resolve each checked ordinal to a borrowed cell and store its address in the scratch array. Reject any row exceeding the existing per-candidate bound before probing. |
| Probe, candidate tuple complete | Use the existing result-ordinal tree. Compare the same typed cells in the same lexicographic order and charge exactly the same per-cell comparisons, including shorter TEXT lengths. A duplicate releases its borrows and resumes Visit. |
| Probe, candidate is novel | Check the retained result's row, cell and byte limits, then copy the tuple into one owning row. Retain the iterator hint until the result ordinal is installed. |
| Retain | Emplace the result ordinal using the same index and hint as the owning path. Advance the streaming window only for an admitted distinct result row. |
| Bound, unsupported tuple or owner | Enter Fallback and execute the owning path. |
| Emit or Reject | Release all synchronous borrows before returning the existing result or diagnostic. |

The scratch array never becomes an index key. Stored ordinals refer to
owned result rows and retain their meaning if the result vector grows.
The admitted comparator receives the same values, answers and work
charges as on owning candidates. A duplicate avoids copying all projected
cells, including heap-backed TEXT. Removing those allocations can change
exceptional allocation failure outcomes.

For `N` visited rows, `P` direct projections, `U` unique output tuples
and `B` copied TEXT bytes across those tuples, the traversal takes
`O(N P)` cell lookups, `O(N log(U + 1))` tree comparisons under the
qualified native lookup and insertion hint, and `O(U P + B)` owning work.
Each comparison examines at most `P` values and their bounded shorter TEXT
prefixes. Retained space and optional sort costs keep their existing bounds.
Temporary candidate ownership is at most `P <= 16` borrowed addresses
before a novel tuple is admitted. No I/O or new worker scheduling occurs.
Unsupported shapes add one bound projection inspection at most and never
start a borrowed candidate.

Verify duplicate and distinct values, stable base and delta cells, packed
fallback, heap-backed TEXT and NULLs, repeated source ordinals, retained
result lifetime, and both ordered and streaming OFFSET and FETCH windows.
Paired read observations report result equality, timing and whole-process
peak RSS separately, with small and high-cardinality controls.
