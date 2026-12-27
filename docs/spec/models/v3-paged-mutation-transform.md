# Paged SQL mutation transformation

- Status **[I]**
- Requirements `GFS-FINAL-PAGED-HTAP-001`, `GFS-TX-001` and `GFS-REFERENCE-WIDE-001`
- Decision [ADR 0064](../../adr/0064-v3-private-paged-sql.md)
- Composition [V3 paged INSERT](v3-paged-insert.md), [canonical extent](catalog-size-reuse.md)
  and [compound key comparison](composite-primary-key.md)

## Authority and state

A statement borrows one checked schema, count, layout and RowId high
water from its visible table. A synchronous source delivers exactly that
many stable RowIds and typed rows in encounter order. The source may
borrow the current private candidate or the transaction's earlier file
epoch. A synchronous sink owns a separate private candidate. Rejection
discards it together with any privately staged key order. All callbacks
finish before the corresponding borrowed owner can be released.

The candidate retains existing RowIds for surviving or replaced rows.
Append adds assigned successors of the stored high water and keeps the
existing consolidated prefix. General UPDATE and DELETE move their
surviving output to the delta as the ordinary evaluator does. Canonical
old and successor cell bytes and row counts use the same checked types
as catalog admission. CREATE uses the ordinary shared schema preparer.
When the RowId domain runs out, the doomed candidate uses private dense
identities while the earlier statement checks settle. It cannot cross
the identity admission boundary.

An exact unary BIGINT equality can carry a point effect through the
ordinary transformation. A TEXT equality with a fixed comparison charge
can also carry an UPDATE effect for a row-only owner. The predicate
must resolve to the declared non-null primary column and an exactly
typed constant or parameter, in either operand order. UPDATE targets
exclude the key. A matched update requires an inline old and new record
and either a row-only owner or an exact, fully consolidated BIGINT NOT
NULL segment. A DELETE point effect requires a row-only owner.
The effect owns the original stable RowId, typed key and live ordinal.
An exact NULL or absent key carries no point effect and keeps the
admitted UPDATE placement. The writer checks the physical point witness
before publishing an ancestor path. Point admission adds no SQL charge
and does not bypass the ordinary predicate, assignment or key
validation phases.

## Guarded transitions and outcomes

| State and event | Guard and action | Successor and outcome |
| --- | --- | --- |
| Ready, prepare | Check statement parameters, schema and operation shape. Bind ordinary destination columns, predicate and assignments. | Prepared syntax and one logical work budget. |
| Evaluating, source row | Check the next RowId and exact width. Charge the ordinary predicate, evaluate all selected RHS values against the unchanged input row and coerce them in assignment order. | The private sink receives a stable survivor or replacement. DELETE drops selected rows. |
| Evaluating, incoming VALUES | Use the ordinary INSERT column binding, expression, text and coercion rules. | The private sink receives appended RowIds and typed rows. |
| Candidate complete | Validate the complete candidate key uniqueness in the established phase before surplus parameter count and final identity checks. | A checked candidate and its exact counts, or an ordinary logical rejection. |
| Private transfer fails | Remember the first sink error and finish independent statement evaluation. | A later reached expression, binding or surplus parameter error keeps its ordinary priority. Otherwise report the private failure. No partial candidate is installed. |

Key comparison uses the resident typed comparison and declared constraint
order. Decimal, date, time and other scalar keys use their admitted
`Value` ordering without a scratch-specific cast or comparison. A strictly increasing encounter prefix needs neither a retained
permutation nor a scratch file. An inversion replays the immutable
source into bounded sorted runs. Equal adjacent keys in the sorted merge
reject. The accepted order is a private ordinal tape or the proven
identity permutation. It can supply physical unary index emission without
sorting again.

## Extension of a checked private append

The append route borrows the exact prior row count, canonical cell
charge, consolidated prefix and RowId high water from the same
unchanged candidate table. It applies the ordinary VALUES evaluation
only to incoming rows and emits only the admitted successor identities.
The prior rows need no traversal or re-emission. The route requires
that the upcoming RowId interval fits. The full mutation route remains
the authority when identity exhaustion may compete with earlier errors.

An accepted encounter-order key proof can be extended from the actual
last prior tuple through the first and successive appended tuples. Each
comparison uses the same admitted scalar order as a complete key check.
A strict sequence proves the combined order. Equality or inversion
requests the complete key proof, which owns the duplicate diagnostic.
Only a caller holding the prior table, count and exact key-order witness
can apply the extension. The key phase, surplus parameter guard and
deferred scratch failure stay in ordinary order.

## Bounds and witnesses

The source is bounded by the existing SQL column, logical row, cell, text
and expression-work limits. Output bytes are checked separately from
source bytes and physical scratch. Transformation retains one source row,
one set of evaluated replacements and its bounded binding state. The key
proof retains a previous key or a bounded sort run plus two merge keys.
Immutable source rereads are limited to the failed ordered probe and one
ordinary run formation. The merge has logarithmically many passes over
the candidate key bytes. The final ordinal tape has one fixed-width value
per admitted row. Scratch ownership ends on definite rejection or after
the writer consumes the accepted candidate.

Verify typed assignments and predicates, parameter and duplicate error
priority, RowId stability, limits and variable-width equality, strict and
inverted compound keys, duplicate runs, failure of a private transfer,
both layouts and an unchanged previous successful statement. Verify
that append reads only the old tail and incoming tuples when reusing
the prior key witness, with a complete check after equality or inversion.
For TEXT point effects verify inline admission, unchanged primary
keys, a rejected assignment, preserved snapshots and fallback when a
replacement needs overflow.
