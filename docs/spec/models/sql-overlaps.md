# Temporal OVERLAPS

- Requirements GFS-SQL-001, GFS-SCALAR-001 and GFS-DETERMINISM-001
- Authorities [SQL/Foundation grammar](../../../grammar/iso/sql-foundation-2023.bnf.xml),
  [row predicates](sql-comparison-predicates.md) and [temporal arithmetic](temporal-operations.md)

The states are Parsed, Bound, Evaluated, Normalized, Decided and Rejected.
Both operands are row constructors with two fields. The first field is a
datetime or an untyped NULL. The second field is a comparable datetime,
an admitted interval, or an untyped NULL. The checked datetime fields share
one domain. An interval uses the existing checked addition for that domain.
The admissible internal promotion of DATE plus a day-time interval produces
a civil timestamp on the same coordinate axis.

| State and guard | Transition and outcome |
| --- | --- |
| Parsed, two degree-two tuples | Bind fields in source order using the existing scalar, parameter, depth and aggregate checks. Then check their common datetime domain and the permitted addition for each interval. |
| Bound, predicate reached | Charge the node and tuple visits. Evaluate each of the four fields exactly once, in source order, preserving the lifetime of borrowed and computed operands. |
| Bound, root WHERE with only datetime columns, literals or parameters | Resolve column ordinals and constant coordinates once. Normalize each constant pair during preparation. On each visited row charge all seven visits before reading dynamic coordinates in source order. The admitted leaves have no intervening failure after binding. Use the same normalization and decision. |
| Evaluated, interval bound | Add it to the first field with the existing calendar and overflow checks. A NULL start or length yields a NULL end in this mode. Process the two additions in source order. |
| Evaluated, endpoint pair ready | Obtain the bounded integer coordinates. Swap the endpoints if the start is NULL or the known end precedes it. |
| Normalized, known starts equal | Return true if both ends are known. With an unknown end return unknown. A period with two equal known endpoints represents a single instant. |
| Normalized, strictly ordered starts | A later start before the earlier known end proves overlap. At or after that end, return false if the later end is known. Missing bounds otherwise make the result unknown. |
| Normalized, either start unknown | Return unknown. |
| Any state, checked error | Retain the first checked failure and discard the private statement result. A failed mutation leaves earlier successful statements intact. |

These decisions implement the three-valued overlap rule over normalized
endpoints. When the starts are ordered, the later known end is at least
its start, so an additional end-to-end comparison cannot change the
result. Touching nonempty periods therefore do not overlap. The executor
uses the same exact epoch and clock coordinates as scalar temporal
arithmetic, including normalized zoned values. Arithmetic computes
calendar months and clock wrap according to the existing type contract.
Computed fields and the duration form retain the ordinary evaluator.
The [prepared scan model](select-residual-predicate.md) accounts for the
full visit cost when a fixed predicate supplies a cardinality directly.

Per predicate, decoding and binding the tuple shape cost constant work
beyond the four scalar subexpressions. Evaluation needs at most two
interval additions, two endpoint normalizations and two comparisons
of signed coordinates. Local storage is constant and contains no owning
row arrays or text copies. The scalar evaluation boundaries retain the
statement's existing depth and work limits. No state persists after the
call and there is no I/O. Fixed scalar comparisons with per-row expression
checks do not require a separate SIMD or GPU kernel.

Verify inverted endpoints, touching periods, zero-length periods,
missing starts and ends, inconsistent domains, exact interval arithmetic,
overflow and failure order. Exercise projection, filtering and rollback.
