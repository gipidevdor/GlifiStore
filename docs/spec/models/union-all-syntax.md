# Two SELECT operands of UNION ALL [I]

Refines the [owning program](explicit-sql-preparation.md) and
[mutation source](insert-select-syntax.md). This admission rule concerns
the root source of a SELECT statement or the query of an INSERT after its
target. Apply the ordinary syntax and single-statement limits first.

| State and guard | Transition and outcome |
| --- | --- |
| Ordinary SELECT complete, no UNION | Keep the ordinary block and an absent second owner. |
| UNION encountered at the root | Require ALL. Refuse an ordered or paginated first root. A [statement-wide WITH list](single-use-common-table.md) may supply either side. Require every name to be consumed exactly once after both blocks. |
| ALL admitted | Require a second ordinary SELECT. Keep its aliases, sources, expression subqueries and projections independent of the first. Preserve the same lexical marker counter, token budget, nested block count and expression budget. |
| Second block complete | Refuse ordering or pagination at the second root, further set operators and chained or nested unions. Transfer the one completed right block into a shared const handle owned by the left block. |
| End marker after optional semicolon | Publish arity only after complete acceptance. Preserve SELECT or INSERT identity, checked diagnostic offsets and ordinary allocation failure conversion. |

UNION ALL has bag concatenation semantics. SQL encounter order of markers
continues across the operands. Preserve identifiers named union in ordinary
identifier contexts, using the existing FROM boundary for the operator.
No new scope binds names across roots. An inner query may keep its own
ordering and pagination. The ordinary SELECT depth and node counters never
reset between operands. The second operand is a sibling, so it consumes no
nested depth. It cannot itself own another UNION ALL.

Binding, type and result degree, first failures, work sharing, result
admission, table dependencies and source snapshot identity belong to the
execution model. In particular every statement consumer must process both
blocks or reject the combination before evaluation. No interface may
execute only a prefix.

For T tokens, B SQL bytes and A owning syntax bytes, add a constant guard
to the ordinary SELECT path and parse the right operand once on demand.
No token copying, SQL slicing, recursive union parsing, schema reads,
publication or side effects. Keep O(T) transient token space, O(A) total
syntax and one fixed-size query owner in addition to the child contents.
Failure drops both private blocks without reparsing, retaining the reached
parser cost under the B byte and ordinary depth bounds. Check ownership
after byte replacement, lexical and positional markers, combined limits,
optional INSERT targets, competing set operators and unsupported windows.
