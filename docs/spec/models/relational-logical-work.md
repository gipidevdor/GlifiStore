# Logical relational work independent of physical scheduling [P]

- Proposed refinement of `GFS-SQL-001`, `GFS-OPT-001` and
  `GFS-FINAL-PAGED-HTAP-001`.
- Composition [frontend and tooling](frontend-tooling.md),
  [system algebra](system-algebra.md), [relational joins](relational-joins.md),
  [borrowed SELECT input](borrowed-select-input.md) and
  [bounded parallel admission](default-parallel-admission.md).

The implemented work budget is an observable checked outcome. Some
physical strategies replay comparison charges of their ordinary reference
algorithm, including qualified native-library comparison schedules. Changing
that budget is a client-contract refinement. A future planner requires a
versioned relational accounting contract and independent equivalence
verification before its physical cost estimates can vary freely.

A bound logical operator establishes its types, source identities,
three-valued predicates, comparison domains, required encounter order,
output multiplicities and fallible expression evaluation order. Each
bounded logical stage identifies its charge points in terms of actual
admitted logical inputs, evaluations and emitted results. A physical
operator implements the same charge sequence, or proves that its complete
checked upper bound fits so charge placement cannot affect acceptance or
the first SQL diagnostic. Cardinality estimates may choose a strategy.
They do not grant skip authority or substitute for actual logical bounds.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Fully bound logical operator with exact input owners | Define its logical evaluations and charge points independently of array layout, index, sorting library or worker schedule. | One reference contract for the operator. |
| Physical strategy available | Admit it through checked types, resource bounds and the reference operator's semantic equivalence, including NULL, duplicates, encounter order and failure. | Same logical result and diagnostics, or ordinary route. |
| Total expression and bounded logical debit | Push down or fuse the proved work. Retain the original charge or prove all omitted charge points fit. | Identical statement acceptance and observed result. |
| Fallible expression or ambiguous budget boundary | Preserve the defined evaluation/charge order, or decline the transformation. | Exact first failing evaluation and statement state. |
| Physical memory, I/O or participant pressure | Admit or spill according to the independently specified resource ownership and cancellation contract. | Bounded execution, or its checked physical-resource outcome. |
| Completed or failed operator | Release all worker, cursor, buffer and spill ownership after outstanding work acknowledges completion. | Owning output or the ordinary ordered failure. |

For example, an equality join on total, checked key comparisons may charge
the admitted logical key work and produced pair sequence independently of
a balanced tree, a dense run table or a bounded hash representation. A hash
strategy still needs worst-case collision, memory, output and spill bounds.
Join reordering has separate multiplicity, encounter-order and first-error
obligations, particularly with outer joins, correlation and windows. A
short sorted output window may skip materialization only with the checked
logical evaluation and ordering witnesses. The logical charge is separate
from an actual physical work limit that protects against untrusted input,
skew, repeated fallback, spills and scheduling contention.

The transition must specify a compatible version of the public budget
contract. It must compare exact old and new results, rejection boundaries,
error precedence, cancelled paths and output ownership across scalar,
vector, index, merge, hash and parallel implementations. A larger declared
logical budget or different charge law cannot be inferred merely from
improved physical latency. Existing comparison-count qualifications remain
authoritative until that transition is accepted.
