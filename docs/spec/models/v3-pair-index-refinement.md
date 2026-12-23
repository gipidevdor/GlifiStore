# V3 pair index path and observed absence [I]

- Requirements GFS-V3-ROW-OPS-001, GFS-FINAL-PAGED-HTAP-001, GFS-OPT-001.
- Authority [pair index](v3-bigint-pair-primary-index.md), [primary row erasure](v3-primary-row-erasure.md), [primary index insertion](v3-primary-index-insert.md), [checked table source](v3-paged-table-read.md), [composition](system-algebra.md).

The fixed-key operation compares the admitted scalar signed key or two signed
coordinates in declared tuple order. Equal keys have equal complete coordinates.
Both domains are nonnull and fixed-width. A tuple entry represents exactly one
live RowId. Canonical encoding, child qualification and node occupancy follow the
existing physical mode, including the narrower pair fanout. The base epoch remains
owned by the caller until every private image and read finishes.

## Copy one path

| State and guard | Action and result |
| --- | --- |
| Bind a retained base, typed index binding, exact key and RowId, valid fresh destinations | Trace the checked path. Reject stale bindings, invalid node fences, malformed or aliased links. |
| Insert a distinct key, or erase the exact key-to-RowId mapping | Apply the same sorted sequence operation to the admitted leaf. Split with the domain's actual page capacity, or remove an empty leaf and repair interior branch occupancy using a checked sibling. |
| Prepare | Emit a bounded fresh prefix in bottom-up order. Retain all other index links. Root collapse or erasure of the final tuple retains the ordinary null/root convention. Capacity or read failure rejects the private plan. |
| SQL ordered or privately transformed row-backed DELETE with exactly one selected pair and a checked predecessor census | The ordinary predicate pass records the selected RowId and ordered coordinates. After completing that pass, prove the exact selected live directory mapping and row version. Stage only its tombstone and copied pair-index path. If fresh-tail admission cannot use the bounded planner, the existing survivor rebuild remains available. |
| Publish | The existing writer binds the descriptor and both roots, preserving the original snapshot, key order, all survivor identities and versions. Advance logical revision once and keep RowId high water. Failure before durable arm leaves the predecessor; later failure uses the existing indeterminate outcome. |

Only physical preparation changes. Complete predicate evaluation and ordered-key
uniqueness admission retain their current logical work and error sequence. A
nonempty index must agree with the exact selected mapping. Verify both cohorts of
bytes through common typed parsers. The same primitive performs both fixed-key
mutations using the mode-specific encoders and maximum leaf/branch occupancy.
Each sibling merge or borrow uses the original minimum-size and height invariants.
No change to the format or transactional authority is needed. Explicit transactions retain the selected pair only after the ordinary full private
transformation succeeds, when the first mutation of this table has a single
selected row. Planning binds the exact table and measured predecessor cardinality.
An admitted selected pair UPDATE now shares the fixed-width path writer under
the [checked pair publication witness](v3-pair-publication-witness.md).
General multi-row tuple updates and public pair append admission remain
independent work.

With H index edges, F maximum slots for the selected mode and B page bytes, a
single mutation reads O(H+1) pages and at most one sibling per internal level.
It spends O((H+1) F log((H+1) F+1)) worst-case comparison work checking local
and retained aliases, O((H+1) F) temporary key/child entries, and O(H+1) fresh
images. Its page transfer and retained new image extent are O((H+1) B). The row tombstone copies O(D) directory
pages for directory height D. The SQL ordered delete still needs its complete ordinary scan, predecessor
census, survivor selection and work debit; only the physical directory/index
staging changes from O(N) materialization and O(N/F) pages to bounded copied
paths. Explicit transactions without an admitted exact predecessor capability
retain the independent catalog census before staging the bounded erasure.
The [checked publication witness](v3-pair-publication-witness.md) transfers
validated checkpoint authority to a selected mutation and admits fresh-tail
capacity before this optional census. No skipped predicate
evaluation or unchecked result is introduced. Include split, merge, empty root, retained
snapshot and exact stale mapping witnesses for both signed domains.

## Certified repeated absence

| State and guard | Action and result |
| --- | --- |
| Fresh native cursor with an exact registered metadata binding | Probe the physical tuple index under the original page budget. Reuse an inline checked node only with matching retained binding and owner. |
| Successful hit | Check exact typed coordinates on the live record. Complete the original extent admission. Allow a bounded native memo only after success, with the original physical read debit and row budget. |
| Index miss without an admitted interval witness | Traverse every live locator in encounter order and check the same complete record. An all-BIGINT inline row may use the existing complete checked native decoder and original catalog extent admission. Decode all other reached records, including mixed or segment-backed layouts, through the owning route. A complete successful owning scan can also establish the interval because it checks every live tuple and full row admission. Tighten the closest lower and upper tuple bounds. A matching live row rejects as corruption. |
| Directory end under the same retained native owner | Record the open interval and the consumed page count, row-visit allowance and row byte allowance. The previous scan saw every live tuple and established absence for every tuple strictly between the retained bounds. Missing unbounded sides cover the respective signed domain extreme. Bound the number of retained intervals. |
| Index miss with a matching admitted interval | Settle the prior directory read count when it fits the current remaining allowance. Require the exact row, byte and visit admission and strict containment. Finish the terminal cursor with no further row traversal. |
| Failed guard, callback cursor, invalid epoch, tighter allowance, prior failed scan | Preserve the ordinary checked walk. Never reuse an earlier failed or incomplete traversal. No reused proof can suppress a reached index/row corruption; every hit still validates the current typed record or a complete exact hit witness of that owner. |

Each binding retains at most four pair intervals and shares two bounded native
point witnesses with the existing unary mechanism. An exact native hit witness
records both key members and at most 32 nonnullable BIGINT cells. A new lane memo
becomes eligible after two distinct completed retained point hits. The existing
fixed four inline-index-node slots and epoch checks govern page reuse.
The binding owner serializes its mutable witnesses through one SELECT lane. Its
weak reference does not extend the epoch lifetime. A new generation or file has
no authority to reuse these bounds. Already validated immutable pages follow the
existing native checked-interval I/O failure boundary. Callback readers do not
retain proofs or change their visit sequence. A cold negative query costs O(N)
complete row checks plus payload and overflow I/O; deriving the interval adds
O(1) work and space per live tuple. A repeated admitted miss costs O(H F) checked
index work at worst, with O(1) gap metadata admission and no directory I/O. The
number of intervals does not grow with N or query count. A subsequent lower
budget follows the ordinary scan at the same first failure, and every index
probe retains the existing admission and error sequence.

## Implemented witnesses

[Primary index tests](../../../tests/paged_primary_index_tests.cpp) verify the
pair-specific capacity boundary, split root, exact stale mapping, signed extremes,
all surviving and pinned mappings, and erasure of the final tuple. The common
scalar witnesses still exercise sibling borrowing and root repair through the
same fixed-domain implementation. [Catalog reader tests](../../../tests/paged_catalog_reader_tests.cpp)
compare cold and retained pair hits, strict gap endpoints, both missing coordinates,
and exact and competing read, row and visit budgets. [Catalog writer tests](../../../tests/paged_catalog_writer_tests.cpp)
exercise both direct and explicit SQL pair DELETE routes, bound file growth,
inspect reopened tombstone count and verify every survivor plus the pinned pair.
The earlier [paired native measurements](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/pair-results.md)
record 27 accepted observations, including the cold/retained miss separation,
explicit DELETE storage gains and the then-required additional commit census
latency. Full release qualification remains subject to its independent
registered gates.
