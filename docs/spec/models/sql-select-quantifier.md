# SELECT set quantifier

The pinned [SQL/Foundation BNF](../../../grammar/iso/sql-foundation-2023.bnf.xml)
admits a set quantifier in a query specification. This model covers the
single-table query admitted by GFS-SQL-001 and GFS-MODEL-001.

## States and guards

The states are parse, bind, project candidate, resolve membership, admit
representative, finish window and reject. The statement owns the optional
quantifier and the execution call borrows its snapshot, parameters and
bindings. The output rows and membership index have one synchronous owner.

| From | Guard | Action and outcome |
| --- | --- | --- |
| Parse | No quantifier, or explicit ALL | Use the existing duplicate-preserving SELECT path. ALL and DISTINCT remain contextual in name positions. After SELECT, an unquoted ALL or DISTINCT followed by a unary sign denotes a quantifier. Quoting the name selects the column interpretation. |
| Parse | Explicit DISTINCT | Admit the same projections, filtering, grouping and ordering inputs as SELECT ALL. |
| Parse | After SELECT, ALL or DISTINCT is followed by the contextual word AT | If TIME follows AT, retain ALL or DISTINCT as the column name and parse the time-zone suffix. Otherwise consume the quantifier and let AT begin a column or qualified projection. |
| Parse | After SELECT, ALL or DISTINCT is followed by the contextual identifier BETWEEN, IN or LIKE and then FROM, AS, comma or period | Consume the quantifier. The next identifier begins the projection and the boundary ends, aliases or qualifies it. These four tokens cannot start the predicate's right operand. |
| Bind | Projections, filters and window bind | Reuse the ordinary typed null/value checks, column resolution and projected sort keys. FETCH zero returns metadata without producing candidates. |
| Project candidate | A row or group qualifies | Evaluate the full projection in its existing expression order. Admit at most one temporary candidate up to the result byte bound, with [borrowing](borrowed-distinct-tuples.md) for eligible direct tuples. |
| Resolve membership | Every projected cell compares equal | Discard the candidate. A pair of NULL cells compares equal for this operation. Otherwise use the engine's exact scalar comparison, including signed zero and decimal numerical identity. |
| Admit representative | Candidate is distinct from every prior representative | Apply the row, cell and byte limits before admitting it. Keep the first encountered representation. The index borrows the result container by ordinal, including after vector growth. |
| Finish window | No ordering and the window is complete, or input is exhausted | Drop the distinct prefix selected by OFFSET. A positive FETCH can stop after its last distinct row. Skipped distinct rows still require projection and identity checking. |
| Finish window | ORDER BY is present | Release ordinal membership before permuting rows. Sort and slice the unique representatives, under the ordinary ordering and paging contract. |
| Reject | Any reached syntax, type, expression, resource or work failure | Discard private projection and membership state. Report the checked failure without changing the catalog. |

The membership comparator is lexicographic over fixed projection ordinals.
Only admitted finite numbers and checked scalar values reach it. Each examined
cell uses the existing key comparison charge, including a conservative charge
for possible common TEXT prefixes. Two NULL cells and numerically equal
representations have one membership identity. Encounter order remains the
observable output order for the admitted unordered query. Distinct membership
and evaluation run with the pinned read snapshot across row, column and mixed
input. A metadata shortcut that assumes all projection rows are retained cannot
skip membership or distinct OFFSET evaluation.

For `n` projected candidates, `u` representatives and `p` projected cells,
membership takes O(n log(u + 1)) comparisons, each at most `p` cell comparisons
plus the admitted scalar comparison cost. It adds O(u) ordinals and nodes, one
candidate row and no second retained copy of the value cells. The 100,000 row,
one million cell and 64 MiB retained result bounds apply before inserting a
representative. Candidate projection alone uses at most another result byte
bound. The statement work counter bounds reached projection, membership and
sorting operations. Ordered output uses the existing sort on at most `u` rows.
There is no new file I/O, retry, publication or worker ownership.

The AT rule adds one token of lookahead to quantifier recognition. A matched
AT token guarantees a following token or the end sentinel. Recognition keeps
ordinary time-zone suffix validation, including the first bad token after
`AT TIME`. The projection name, qualifier and numerical expression rules apply
normally when AT begins the projection.

The contextual predicate rule inspects the token immediately after a matched
identifier. This token is within the input or is the end sentinel. FROM and
AS are reserved in expression position and the comma and period cannot start
an expression. A token recognized as the start of an ordinary predicate
operand leaves ALL or DISTINCT available as the left column. The guard adds
constant work and no storage or cursor retreat beyond the existing tentative
quantifier advance. It leaves operand binding and expression work accounting
unchanged.

Refinement witnesses compare DISTINCT and ALL on repeated numbers, TEXT,
NULL and signed zero. They exercise grouped and filtered projections, contextual
identifiers, streaming OFFSET, ordered FETCH, first errors, work admission
and the same distinct rows on consolidated, mixed and pinned inputs.
