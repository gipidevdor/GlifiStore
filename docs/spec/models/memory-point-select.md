# In-memory primary-key SELECT

- Status [I] implemented after prior review.
- Requirements GFS-SQL-001, GFS-TX-001 and GFS-MODEL-001.
- Authorities [memory key witness](memory-point-update.md),
  [borrowed SELECT input](borrowed-select-input.md) and
  [SELECT ordering and paging](select-ordering.md).

States are `Bound`, `Located`, `Projecting`, `Returning`, `Rejected`
and `Scanning`. The caller borrows its already admitted SELECT input,
parameters and primary-key witness from the same pinned or private catalog
owner until the synchronous query finishes. The witness represents a
strictly unique sequence in physical or indexed ordinal order. Each hit
locates the physical ordinal of the one matching row.

| State and guard | Transition and outcome |
| --- | --- |
| Bound after ordinary SELECT validation, row extent and FETCH admission | An ordinary streaming projection or one filtered count of a star or direct non-nullable column may use the witness. Admit either operand order of primary-key equality with a same-type or NULL literal or bound parameter. Apply the same work guard for TEXT as the point UPDATE. A NULL probe has no hit. |
| Bound, absent or rejected witness, different domain, unbounded TEXT charge, other predicate or other result shape | Keep the ordinary scan, group, sort and result paths. File and paged query ownership are unchanged. |
| Located, ordinary streaming hit | Charge three steps per row through the matching ordinal. Use ordinary projection and pagination at that ordinal. If FETCH completes on the match, return. Otherwise charge the remaining physical suffix. |
| Located, ordinary streaming miss | Charge three steps per row and return the bound result shape without evaluating projections. |
| Located, filtered COUNT | Charge three steps per row before evaluating the already bound aggregate. Use the existing group shape with cardinality zero or one, ordinary result order and pagination. Charge the bound star or column argument according to the [count model](contiguous-column-count.md). |
| Projecting or charging, checked failure | Return the same first encountered checked error. Retain the original query parameter-count check at its existing outer boundary. |

Admitted comparisons require two leaf visits and the equality operation.
The nullable operand and restricted TEXT domain contribute zero additional
byte work. Finite, same-type scalar equality agrees with the key witness
for signed zero, exact decimal scale variants and normalized temporal values.
No new index is constructed and no row is copied for the probe. Result rows
continue to own projected values. Consolidated inputs, unavailable witnesses
and longer key comparisons retain their existing traversal and work.

Refinement witnesses cover ordered and unordered physical keys, typed and
NULL arguments, a miss with fallible projections, reversed equality, OFFSET
suppressing a projection, FETCH ending the traversal, filtered COUNT(*),
unbound parameters and older pinned snapshots. Compare released and candidate
native timings on hit, miss and aggregate paths with a small-table and a
shape fallback control.
