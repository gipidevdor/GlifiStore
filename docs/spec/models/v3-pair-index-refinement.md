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
| Index miss with a matching admitted proof | Settle the prior directory read count when it fits the current remaining allowance. Require the exact row, byte and visit admission and either strict interval containment or exclusion by the second coordinate bounds below. Finish the terminal cursor with no further row traversal. |
| Failed guard, callback cursor, invalid epoch, tighter allowance, prior failed scan | Preserve the ordinary checked walk. Never reuse an earlier failed or incomplete traversal. No reused proof can suppress a reached index/row corruption; every hit still validates the current typed record or a complete exact hit witness of that owner. |

During a retained cold miss, also fold the signed second key coordinate into
its inclusive minimum and maximum, initialized to the greatest and least
representable integers respectively. Concatenation combines minima by minimum
and maxima by maximum. Each typed live tuple contributes after full admission,
including the last tuple regardless of encounter order. NULL is inadmissible
for either key. The empty fold excludes all coordinates. After a successful
directory end, a second coordinate strictly outside these bounds proves
absence even across different leading keys and different lexicographic gaps.
Equality to an extreme alone proves nothing. An omitted index entry can
still be a live tuple inside the bounds, so preserve the ordinary walk unless
the original open interval independently applies. Any failed prefix, including
a malformed final record, discards both observations. Publication and reuse
share the identical page debit, profile and owner guards. Mutation starts a
new owner. This adds two signed comparisons per retained cold tuple and two
integers per proof, with no second pass or extra I/O.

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

## Synchronous authoritative fixed-width absence [I]

A fresh native row-backed nonnullable BIGINT table that misses its checked
index probe still needs the entire authoritative directory traversal. With
no segment manifest, the checked directory rejects any segment locator before
the payload callback can run. This admits the existing synchronous directory
visitor and the existing checked row record reader. Every reached live
record keeps its exact slot RowId and version comparison and complete
typed carrier validation; only the declared key projection is retained.

| Guard | Action | Outcome |
| --- | --- | --- |
| Native row-only shape, admitted fixed BIGINT schema and existing miss path | Borrow the same checked locator through the synchronous visitor. Open the required record page through the ordinary per-cursor record reader and decode the admitted key coordinates, validating the complete carrier. | Settle the ordinary row, cell and canonical byte charge, then compare the key and tighten the same retained pair-gap observation before returning to the directory. |
| Typed carrier declines | Construct the ordinary located record from the already checked slot and decode it in the same encounter position. | Preserve unsupported/malformed bytes, row-budget, owning result and first-error outcomes. |
| Page, row, extent or payload rejection, or a matching live tuple | Stop the visitor on that locator and close through the existing cursor rejection boundary. | The same first checked error. A rejected or incomplete walk publishes no learned gap. |
| Entire directory completes | Apply the same complete locator witness and retain the interval only under the exact existing owner and allowance checks. | An authoritative absence under the original logical page and row debit. |
| Callback reader, segment-containing table or unsupported schema | Use the original step-based absence scanner. | Existing ordinary behavior. |

The synchronous visitor eliminates repeated cursor-return and optional
located-record materialization on the admitted route. It does not reduce
the information-theoretic lower bound: an independently reopened untrusted
relation can omit a matching key anywhere in the authoritative row directory,
so all reached locators and their required bytes must be checked. For `R`
rows and tombstones, `P` reached directory and record pages and width `C`,
the worst-case work remains `O(R C + P)` for fixed-width payload validation,
with `O(H)` directory frames, a single record page, and bounded key projection
scratch (constant pair coordinates). The native compact carrier requires
constant framing and selected-coordinate work, while tagged carriers retain
the complete tag check. A declined projection performs only its bounded
carrier attempt and the existing owning decode. No additional read or
allocation proportional to `R` is introduced. Preserve exact cold, retained
interval, reopened, malformed later row and tighter allowance observations.

The schema owner and its checked key ordinals, fixed row charge, and admitted
byte budget are immutable during the synchronous operation. Both unary and
ordered-pair queries use a projection of exactly one or two coordinates. The
ordinary generation and [row-cursor leaf guards](v3-row-cursor.md)
continue to govern every reached locator. The visitor borrows the projection
scratch and matcher only through its synchronous call. The file owner stays
under the same serialized lane or retained epoch, with all cursor state private
until completion. A record allocation error retains the ordinary point-lookup
diagnostic even though the underlying directory also has an allocation
failure boundary. Empty and all-tombstone leaves keep normal end admission.
A page-sized record scratch remains lazy, owned for one cursor, and released
at its ordinary terminal transition. The fixed key comparisons are signed,
complete and lexicographic in declaration order. Nullable carriers and mixed
schemata use ordinary typed equality and admission instead.

The [checked cursor implementation](../../../src/catalog/paged_catalog_reader.cpp)
applies this projection only after the index probe. Its native visitor takes
the same confirmed slot and complete extent outcome as the step-based control.
The [reader comparison](../../../tests/paged_catalog_reader_tests.cpp) exercises
one and two key coordinates, negative values, reversed column and encounter
order, compact and narrow exceptional records, an omitted index tuple and a
malformed later non-key carrier under competing page, visit and row budgets.
The terminal interval still requires a complete authoritative observation on
reopen. An exactly retained construction can independently admit its earlier
fast outcome under its own checked generation and allowance contract.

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

## Matched absence control [I]

Before timing, freeze the reopen fixture, successful reads, row counts, owners,
mutation oracles and order. The first absent tuple is always the old midpoint
probe. Follow it with three missing coordinates having different leading keys
at the first, third and fourth fifths of the populated row domain. All use
the same trailing key below the actual minimum. For R in {1000, 10000,
100000, 1000000}, floor(row/64) gives four distinct existing prefixes.
Every two probe gaps have an intervening live index tuple. A single ordinary
ordered gap cannot prove the other three absences. Retain the complete keyed
projection verification and the later durable mutation, delete and full
reopen oracles. Compare median and range of matched process ratios within
each scale. A valid cold scan remains linear in all live inputs. The later
probes on the same admitted epoch can skip that census with constant-size
range evidence, subject to the same lookup path and logical admission.
State transition to any unqualified generation restores the ordinary rule.
A malformed later locator, narrow budget or changed reader owner must never
acquire a partial witness. The timing ratio alone cannot demonstrate a
correct result or a bound on unrelated key distributions.
