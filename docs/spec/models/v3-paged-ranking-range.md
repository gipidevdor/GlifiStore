# V3 paged ranking on a dense primary-key interval

This refinement of the [paged relational SELECT](v3-paged-joins.md) model
replaces the full named-base input carrier of an ungrouped ranked SELECT with
its complete selected subsequence. It uses the
[existing native extent witness and exact seek](v3-paged-ordered-and-aggregate-select.md#dense-native-construction-witness).
Ranking follows WHERE and precedes projection, DISTINCT, final ordering and
slicing. The existing ranking implementation still defines partition equality,
peer equality, NULL placement, tie order, ROW_NUMBER, RANK and DENSE_RANK.

## Admission and transitions

The logical input operator is the stable subsequence of source rows whose
bound WHERE comparison is TRUE. A single direct nonnullable unary BIGINT
primary key compared with a literal or bound BIGINT parameter has a total
signed comparison over every admitted row. Normalize an exclusive endpoint
only when its successor or predecessor exists. Reflected operands reverse
their directional comparison. Unsupported operations and NULL arguments enter
the ordinary route, which retains the original three-valued comparison rules.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Prepared ranked, ungrouped SELECT over a single native base with a completely bound parameter set, no captures or subqueries, and a direct unary BIGINT key comparison | Borrow the fresh cursor from the named source owner. Do not retain or advance it. For equality propose one key. For an upper or lower bound propose the inclusive interval of at most 128 signed keys ending or starting at the normalized bound. Clamp its arithmetic at the signed extremes. | A tentative bounded range, or ordinary named materialization. |
| Exact dense owner and full-source admission | Require the existing construction/observed-extent validation, including a pure placement, complete nonnullable BIGINT schema, source rows, cells, bytes, visits and page-read bounds. For a directional comparison require a nonempty selected intersection and an exact prefix ending at the bound or suffix starting at the bound. Verify that the returned ordinal interval reaches the corresponding source edge. Equality selects its complete intersection. | A complete ordered subsequence, or decline when the bounded interval would omit even one matching row. |
| No admitted direct extent, fresh native cursor with an indexed unary BIGINT and complete nonnullable BIGINT schema of at most 32 columns | Require a pure placement and a high-water extent between 512 and the admitted full-source row/cell limits. Preflight that conservative extent's predicate debit. Open an independent cursor retaining the same pinned owner, binding and ordinary allowance. On each successful checked dense range step compare its verified key against the original unary predicate, including excluded rows. Decline immediately if its membership differs from the short interval or would exceed 128 selected rows. Copy complete rows only on selection. | Complete ordinary-storage checking without full relational row materialization, or abort with a fresh original cursor. A clean terminal scan can establish the existing observed exact-owner extent. |
| All predicate node visits and selected window cardinality are admissible | Preflight the full predicate charge (three original node visits per source row) against the shared budget. For a direct extent use the existing speculative independent read allowance to acquire the selected complete rows. Stage them privately in the existing bounded relational row owner. Check the original ranking row and cell bounds for the completed subsequence before the charge. | No SQL work or original cursor state changes during speculation. |
| Private selected input completed successfully | Charge three visits for each omitted row. Use the ordinary SELECT implementation to evaluate WHERE on the acquired rows, retain encounter ordinals, compute ranking, project, order and slice. All original comparison operands on omitted rows are nonnullable checked BIGINTs. No intervening evaluation can fail within the admitted simple WHERE or bounded ranking-member collection. | The original selected sequence, logical debit, ranking coordinates, SQL failure order and output. |
| Declined shape, invalidated or absent witness, unresolved or oversized interval, insufficient work, selected read or private staging failure | Discard all speculative rows without debiting SQL work. Use ordinary full materialization and ranked execution with the original cursor and shared budget. | The original first reached checked outcome. |

The direct witness belongs to the actual registered immutable native epoch and exact
table geometry. The already reviewed extent admission rules justify omission
of complete unchanged rows, including unrequested cells. A reopened owner
without a checked observation, mixed placement, sparse keys, a changed
snapshot or overlay and unproved external bytes are ineligible for direct
selection. The checked independent scan needs no dense-coordinate witness.
It incurs all the full-source row and page checks, including on range
exclusions and terminal traversal. It does not claim that a sparse key shape
can later be used for direct navigation. The physical
I/O caveat for untouched immutable pages is the same as the existing dense
construction witness. Reached pages are checked on the actual owner. The
private selected carrier is never published in the named table cache, since
it does not contain the full table and other uses must see the ordinary source.

## Bounds and refinement obligations

Let N be the full source row count, W its width (at most 32 for this witness),
K the selected rows (at most 128), H the checked directory height, S the
number of distinct window ordering specifications and T the maximum ordering
key count. The ordinary route reads and materializes O(NW) cells and scans N
predicates before ranking. The selected route needs a directory seek, the K
complete reached rows and their indexed record or segment pages. The existing
selected reader bounds its independent checked requests at 65,536 pages and
its entry visits at K. Its admitted seek and increasing traversal cost is
O(H + KW) with fixed-size pages and bounded segment navigation. For variable
page bytes B and L reached leaves, directory validation takes O(B(H + L))
byte checks under the existing row-directory bounds. Complete selected
record or segment tile validation retains the existing bounded decoding
scratch. The independent scan takes O(NW) complete cell/byte checks with
ordinary full-source I/O, O(N) scalar key comparisons and O(KW) selected
payload ownership. It adds no full-table private SQL spool. Both strategies'
private input ownership needs O(KW) cells and O(K) coordinates. Predicate settlement
adds O(1) work and no storage. The existing ranking and final output retain
their comparison, cell, SQL work and page limits, including O(SKT log K)
comparison work for ranking with a fixed key count. The required complete
selected row read and emitted result give a lower bound of Ω(KW) cell reads
for this complete-row carrier and Ω(output cells) writes. Without a trusted
extent, the required full-source validation is Ω(N) row visits and fixed-width
payload checking. Ineligible source shapes and oversized windows follow the
bounded ordinary route. A failed direct attempt adds only the fixed bounded
speculative read and row staging costs. A failed independent scan adds at most
one bounded full-source traversal and 128 privately staged rows before the
ordinary route. No new cache or persisted format is introduced.

Verification must compare all ranked values, tie order, partitions and final
ordering with the ordinary implementation. Exercise inclusive, exclusive,
reflected and signed-extreme parameter bounds, short versus inadmissibly wide
windows, both pure placements, changed owners and reopened checked traversal. Preserve
parameter and later projection errors. Native qualification must distinguish
reuse of a completed native extent from a cold owner without the witness.
