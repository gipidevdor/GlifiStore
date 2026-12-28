# INSERT query source syntax [I]

Refines the [SQL lifetime model](explicit-sql-preparation.md) for the
parser boundary. The query source is a root SELECT block owned by its
INSERT statement. Its visibility, target typing and atomic staging are
execution obligations.

| State and guard | Transition and outcome |
| --- | --- |
| INSERT INTO | Resolve the target spelling and optional nonempty column list in encounter order. Preserve existing identifier and delimiter failures. |
| Target complete, SELECT reached | Consume the keyword once. Invoke the ordinary root SELECT parser on the same tokens, expression limits and positional counter. Retain the completed block through one shared const owner with an empty VALUES sequence. |
| Target complete, other token | Require VALUES as before. Collect one or more ordered tuples with an absent query owner. Preserve the ordinary first diagnostic on a missing or malformed source. |
| Source complete | Admit the same optional semicolon and end marker as any top-level statement. Only then publish the marker count. |
| Lexical, grammar, limit or allocation failure | Discard partial syntax and retain the caller's previous count. Preserve checked byte offsets and ordinary allocation failure conversion. |

Exactly one source is present on every successful parse. INSERT keeps its
mutation identity even when its query has a single projection. Quoted and
commented markers are inert. Query markers retain the ordinary SELECT
order across projections, derived operands, expression blocks, filters
and pagination. The source root consumes no nested block allowance.
Every nested SELECT shares the existing count, depth and expression limits.
There is no SQL slicing, second lexer, retained caller buffer, catalog
lookup, parameter evaluation, allocation per result row or file operation.

For B statement bytes, T tokens and A owned syntax bytes the ordinary
lexer, target list and SELECT construction costs apply. Dispatch adds
constant time at the source token, one fixed-size query owner for a SELECT
and one handle per INSERT. Retained syntax is O(A), with O(T) transient
token storage and ordinary parser depth limits. A declined SELECT branch
continues directly to VALUES without speculative source allocation.
Check both forms, source ownership after input replacement, target order,
marker ordinals, nested bounds, checked allocation and trailing errors.
